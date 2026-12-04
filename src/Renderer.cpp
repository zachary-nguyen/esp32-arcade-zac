#include "Renderer.h"
#include "OscarMotion.h"
#include "ArcadeSelection.h"
#include "MenuLayout.h"
#include "Config.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace game {
namespace {
constexpr uint16_t rgb(unsigned long c) {
  return uint16_t((((c >> 19) & 31) << 11) | (((c >> 10) & 63) << 5) | ((c >> 3) & 31));
}
constexpr uint16_t col(unsigned long c) { return rgb(c); }
constexpr uint16_t White = col(0xF8F4DF);
constexpr uint16_t Black = col(0x101321);
constexpr uint16_t Yellow = col(0xFFE36A);
int wrap(int x, int width) { int a=x%width; return a<0?a+width:a; }
void chunky(TFT_eSprite &s,int x,int y,int w,int h,uint16_t body,uint16_t top,uint16_t shadow){
  if(w<=0||h<=0)return;
  s.fillRect(x,y,w,h,body);
  s.drawFastHLine(x,y,w,top);
  s.drawFastVLine(x,y,h,top);
  s.drawFastHLine(x,y+h-1,w,shadow);
  s.drawFastVLine(x+w-1,y,h,shadow);
}

// Dedicated menu lettering: original 5x7 glyphs scaled 2x in each axis.
// At 14 pixels tall, five options remain legible at the native 240x135 resolution.
// This bitmap font is original project artwork; it needs no font assets or SPIFFS.
static constexpr uint8_t MenuAlphabet[26][7]={
 {14,17,17,31,17,17,17}, // A
 {30,17,17,30,17,17,30}, // B
 {15,16,16,16,16,16,15}, // C
 {30,17,17,17,17,17,30}, // D
 {31,16,16,30,16,16,31}, // E
 {31,16,16,30,16,16,16}, // F
 {15,16,16,23,17,17,15}, // G
 {17,17,17,31,17,17,17}, // H
 {31,4,4,4,4,4,31}, // I
 {7,2,2,2,18,18,12}, // J
 {17,18,20,24,20,18,17}, // K
 {16,16,16,16,16,16,31}, // L
 {17,27,21,21,17,17,17}, // M
 {17,25,21,19,17,17,17}, // N
 {14,17,17,17,17,17,14}, // O
 {30,17,17,30,16,16,16}, // P
 {14,17,17,17,21,18,13}, // Q
 {30,17,17,30,20,18,17}, // R
 {15,16,16,14,1,1,30}, // S
 {31,4,4,4,4,4,4}, // T
 {17,17,17,17,17,17,14}, // U
 {17,17,17,17,17,10,4}, // V
 {17,17,17,21,21,21,10}, // W
 {17,17,10,4,10,17,17}, // X
 {17,17,10,4,4,4,4}, // Y
 {31,1,2,4,8,16,31} // Z
};
static constexpr uint8_t MenuDigits[10][7]={
 {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
 {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
 {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
 {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14}
};

const uint8_t* menuGlyph(unsigned char character){
 static constexpr uint8_t question[7]={14,17,1,2,4,0,4};
 static constexpr uint8_t dot[7]={0,0,0,0,0,0,4};
 static constexpr uint8_t colon[7]={0,4,4,0,4,4,0};
 static constexpr uint8_t percent[7]={17,2,4,4,8,17,0};
 static constexpr uint8_t dash[7]={0,0,0,31,0,0,0};
 static constexpr uint8_t underscore[7]={0,0,0,0,0,0,31};
 static constexpr uint8_t slash[7]={1,2,2,4,8,8,16};
 static constexpr uint8_t plus[7]={0,4,4,31,4,4,0};
 static constexpr uint8_t ampersand[7]={12,18,20,8,21,18,13};
 static constexpr uint8_t apostrophe[7]={4,4,8,0,0,0,0};
 static constexpr uint8_t leftParen[7]={2,4,8,8,8,4,2};
 static constexpr uint8_t rightParen[7]={8,4,2,2,2,4,8};
 if(character>='a'&&character<='z')character-=('a'-'A');
 if(character>='A'&&character<='Z')return MenuAlphabet[character-'A'];
 if(character>='0'&&character<='9')return MenuDigits[character-'0'];
 switch(character){
  case ' ':return nullptr;
  case '.':return dot;
  case ':':return colon;
  case '%':return percent;
  case '-':return dash;
  case '_':return underscore;
  case '/':return slash;
  case '+':return plus;
  case '&':return ampersand;
  case '\'':return apostrophe;
  case '(':return leftParen;
  case ')':return rightParen;
  default:return question;
 }
}


void menuPixelText(TFT_eSprite& sprite, const char* text,int x,int y,uint16_t ink){
 for(const char* it=text;*it&&x<218;++it,x+=11){
  const uint8_t* glyph=menuGlyph(static_cast<unsigned char>(*it));
  if(!glyph)continue;
  for(int row=0;row<7;++row){
   for(int bit=0;bit<5;++bit){
    if(glyph[row]&(1u<<(4-bit)))sprite.fillRect(x+bit*2,y+row*2,2,2,ink);
   }
  }
 }
}

// Distinct silhouettes provide immediate recognition even at 1.14-inch size.
// Codes 0-5 mirror game::GameId (native menu); 6 is the TCG tracker; 255 and
// anything else render the generic add-box used by portal and uploads.
void menuGameIcon(TFT_eSprite& sprite, uint8_t icon,int x,int y,uint16_t color){
 switch(icon){
  case 0: // GameId::Bird
   sprite.fillRect(x+2,y+6,11,7,color);
   sprite.fillRect(x+5,y+3,6,3,color);
   sprite.fillRect(x,y+7,5,5,col(0xE1F5FF));
   sprite.fillRect(x+13,y+8,3,3,col(0xFFD775));
   sprite.drawPixel(x+10,y+5,col(0x17243A));break;
  case 1: // GameId::Dino
   sprite.fillRect(x+5,y+2,9,8,color);
   sprite.fillRect(x+3,y+8,8,6,color);
   sprite.fillRect(x,y+10,4,2,color);
   sprite.fillRect(x+5,y+14,2,2,color);
   sprite.fillRect(x+10,y+14,2,2,color);
   sprite.drawPixel(x+11,y+4,col(0x15223A));break;
  case 2: // GameId::Stack
   sprite.fillRect(x+2,y+12,12,4,color);
   sprite.fillRect(x+4,y+8,10,4,col(0xF6E0FF));
   sprite.fillRect(x+5,y+4,8,4,color);
   sprite.fillRect(x+7,y,5,4,col(0xF6E0FF));break;
  case 3: // GameId::Tetris
   sprite.fillRect(x,y+5,5,5,color);
   sprite.fillRect(x+5,y+5,5,5,color);
   sprite.fillRect(x+10,y+5,5,5,color);
   sprite.fillRect(x+5,y,5,5,color);break;
  case 4: // GameId::Shooter
   sprite.fillRect(x+6,y,4,6,color);
   sprite.fillRect(x+3,y+6,10,6,color);
   sprite.fillRect(x,y+10,4,5,color);
   sprite.fillRect(x+12,y+10,4,5,color);
   sprite.fillRect(x+6,y+13,4,3,col(0xFFF0A9));break;
  case 5: // GameId::Racing
   sprite.fillRect(x+5,y,6,16,color);
   sprite.fillRect(x+3,y+3,10,10,color);
   sprite.fillRect(x+5,y+5,6,4,col(0x192A40));
   sprite.fillRect(x,y+3,3,4,col(0xF6F1D5));
   sprite.fillRect(x+13,y+10,3,4,col(0xF6F1D5));break;
  case 6: // TCG point tracker: two counters, blue left / red right.
   sprite.drawRect(x+2,y+3,5,10,color);
   sprite.drawRect(x+9,y+3,5,10,col(0xFF5A5A));
   sprite.fillRect(x+7,y+7,2,2,col(0x8EA5C2));break;
  case 7: // First-pick duels: a die.
   sprite.drawRect(x+2,y+2,12,12,color);
   sprite.fillRect(x+5,y+5,2,2,color);
   sprite.fillRect(x+8,y+8,2,2,color);
   sprite.fillRect(x+11,y+11,2,2,color);break;
  default:
   sprite.drawRect(x+1,y+2,14,12,color); sprite.fillRect(x+4,y+7,8,2,color); sprite.fillRect(x+7,y+4,2,8,color); break;
 }
}

}

void Renderer::cloud(int x,int y,uint16_t bright,uint16_t shadow){
  g.fillRect(x+5,y+6,32,5,shadow);
  g.fillRect(x+12,y,16,7,bright);
  g.fillRect(x+1,y+7,40,4,bright);
  g.fillRect(x+9,y+10,24,3,shadow);
}
void Renderer::trees(int x,int y,uint16_t leaves){
  g.fillRect(x+11,y-8,5,32,col(0x67452E));
  g.fillRect(x+12,y-7,2,28,col(0xA87648));
  g.fillRect(x+3,y-17,22,13,leaves);
  g.fillRect(x+8,y-23,14,9,leaves);
  g.fillRect(x,y-12,29,8,leaves);
  g.fillRect(x+9,y-19,8,3,col(0x7CD27A));
}

void Renderer::birdBackground(const BirdGame &b){
  int s=int(b.scroll);
  if(b.biome==0){
    g.fillSprite(col(0x68BFF5));
    g.fillRect(0,14,240,44,col(0x76C7F5));
    g.fillRect(0,58,240,66,col(0xACDFDC));
    for(int i=-1;i<5;i++)cloud(12+i*87-wrap(s/9,87),25+(i%2?12:0),col(0xFFFFFF),col(0xDAF4F8));
    for(int i=-1;i<5;i++){
      int x=14+i*95-wrap(s/7,95);
      g.fillRect(x+12,90,70,34,col(0x8EBFC0));
      g.fillRect(x+27,76,37,15,col(0xA5CECF));
      g.fillRect(x+38,65,19,12,col(0xBADCDC));
    }
    for(int i=-1;i<6;i++){
      int x=8+i*62-wrap(s/3,62);
      trees(x,105+(i%2?6:0),col(0x387D59));
      g.fillRect(x+37,119,3,4,White);
      g.fillRect(x+35,121,7,2,White);
      g.drawPixel(x+38,121,col(0xF3B34E));
    }
  }else if(b.biome==1){
    g.fillSprite(col(0x29111D));
    g.fillRect(0,14,240,38,col(0x431721));
    g.fillRect(0,52,240,51,col(0x71232C));
    g.fillRect(0,103,240,21,col(0xBA3928));
    for(int i=-1;i<6;i++){
      int x=11+i*53-wrap(s/7,53);
      g.fillRect(x,14,21,32+i%3*9,col(0x231A27));
      g.fillRect(x+4,61+i%3*12,30,64,col(0x4D2632));
      g.fillRect(x+27,48,5,75,col(0xF06928));
      g.fillRect(x+28,57,2,64,col(0xFFC150));
    }
    for(int i=0;i<21;i++){
      int x=wrap(i*61+17-s/3,240),y=20+((i*31+int(b.elapsed*17))%98);
      g.fillRect(x,y,2,2,(i%2)?col(0xF0A34D):col(0xAC3D36));
    }
  }else{
    g.fillSprite(col(0x151126));
    g.fillRect(0,14,240,31,col(0x21183B));
    g.fillRect(0,45,240,40,col(0x382450));
    g.fillRect(0,85,240,39,col(0x694278));
    for(int i=0;i<30;i++){
      int x=wrap(i*67+3-s/12,240),y=16+i*23%94;
      g.fillRect(x,y,i%8?1:2,1,(i%3)?col(0x9876BE):col(0xF2BDFF));
    }
    for(int i=-1;i<6;i++){
      int x=23+i*69-wrap(s/5,69),y=91+i%3*8;
      g.fillRect(x,y,34,6,col(0xD5D0A4));
      g.fillRect(x+4,y+6,26,7,col(0xABA58B));
      g.fillRect(x+13,y+13,9,4,col(0x777080));
      if(i%2==0){g.fillRect(x+20,y-21,5,21,col(0x28243F));g.fillRect(x+20,y-23,5,3,col(0xE497EF));}
    }
  }
}

void Renderer::birdGround(const BirdGame &b){
  int shift=wrap(int(b.scroll),14);
  uint16_t a=col(0x945A37),edge=col(0x60B54C),speck=col(0xAC7949);
  if(b.biome==1){a=col(0x401F2A);edge=col(0xEF6C27);speck=col(0xF2A64D);}
  if(b.biome==2){a=col(0x827C75);edge=col(0xD0C99F);speck=col(0xB7AFA1);}
  g.fillRect(0,124,240,11,a);
  g.fillRect(0,124,240,3,edge);
  for(int x=-14-shift;x<240;x+=14){g.fillRect(x+2,129,6,3,speck);g.fillRect(x+10,132,3,3,col(0x383041));}
}
void Renderer::birdPipe(const BirdGame &b,const BirdPipe &p){
  int x=int(p.x),w=b.level().width;
  if(x+w<-3||x>243)return;
  int opening=p.opening>0?p.opening:b.currentOpening();
  int t=p.gapY-opening/2,bt=t+opening;
  uint16_t a=col(0x93603A),hi=col(0xC38B53),edge=col(0x70402D),cap=col(0x5CAD42);
  if(b.biome==1){a=col(0x51404B);hi=col(0x8B6671);edge=col(0x261F2D);cap=col(0xA74743);}
  if(b.biome==2){a=col(0x474056);hi=col(0x6D5B8C);edge=col(0x282039);cap=col(0xD0B995);}
  auto drawPart=[&](int y0,int y1,bool topPart){
    if(y1<=y0)return;
    chunky(g,x,y0,w,y1-y0,a,hi,edge);
    g.fillRect(x+3,y0,2,y1-y0,hi);
    for(int y=y0+4;y+3<y1;y+=9){g.fillRect(x+7,y,6,3,hi);g.fillRect(x+13,y+4,4,3,edge);}
    chunky(g,x-2,topPart?y1-5:y0,w+4,5,cap,hi,edge);
    if(b.biome==0){g.fillRect(x+2,topPart?y1-5:y0,7,2,col(0xA1DC63));}
    if(b.biome==1){g.fillRect(x+3,topPart?y1-3:y0+2,4,2,col(0xFA7A35));}
    if(b.biome==2){g.fillRect(x+3,topPart?y1-3:y0+2,3,2,col(0xC97FE8));}
  };
  drawPart(cfg::Hud,t,true);
  drawPart(bt,cfg::Ground,false);
}
void Renderer::birdSprite(int x,int y,bool wingUp,bool crash){
  int bx=x-6,by=y-5;
  g.fillRect(bx+2,by+1,9,8,Black);g.fillRect(bx+4,by,6,2,Black);
  g.fillRect(bx+4,by+2,6,6,col(0xFBF9F0));
  g.fillRect(bx+2,by+4,3,4,col(0xE3EFFF));
  g.fillRect(bx+9,by+3,2,2,Black);g.drawPixel(bx+9,by+3,White);
  g.fillRect(bx+9,by+5,4,3,col(0xF8B13B));g.fillRect(bx+10,by+7,3,1,col(0xD86C26));
  if(wingUp){g.fillRect(bx+1,by,4,3,White);g.fillRect(bx,by-2,3,3,col(0xDAEAF8));}
  else{g.fillRect(bx,by+5,5,4,col(0xDEE9F3));g.fillRect(bx+2,by+8,3,2,White);}
  g.fillRect(bx+4,by+9,2,2,col(0xE97328));g.fillRect(bx+8,by+9,2,2,col(0xE97328));
  if(crash){g.drawPixel(bx+8,by+4,col(0xE8454F));g.fillRect(bx-5,by-4,2,2,Yellow);}
}

void Renderer::dinoBackground(const DinoGame &d){
  int s=int(d.scroll);
  if(d.biome==0){
    // Fossil Badlands: sand and terracotta mesas, warm sun, fossil outlines.
    g.fillSprite(col(0xF7C57C));
    g.fillRect(0,14,240,39,col(0xF9D18E));g.fillRect(0,53,240,71,col(0xF3B575));
    g.fillRect(184,25,18,18,col(0xFFF1B3));
    for(int i=-1;i<6;i++){
      int x=i*70+10-wrap(s/8,70);
      g.fillRect(x+8,68,43,56,col(0xB25B40));
      g.fillRect(x+15,55,29,13,col(0xC97648));
      g.fillRect(x+20,45,18,12,col(0xE29A61));
      g.fillRect(x+8,79,43,5,col(0xE2945D));
      g.fillRect(x+10,96,38,4,col(0x8C463D));
    }
    for(int i=-1;i<7;i++){
      int x=i*49+18-wrap(s/3,49);
      g.fillRect(x+5,104,3,20,col(0x356A50));
      g.fillRect(x+1,109,5,3,col(0x4B8755));g.fillRect(x+1,103,3,11,col(0x4B8755));
      g.fillRect(x+10,107,4,3,col(0x4B8755));g.fillRect(x+11,101,3,10,col(0x4B8755));
      if(i%3==0){
        g.fillRect(x+25,115,17,3,col(0xF6E2BD));g.fillRect(x+27,108,4,8,col(0xF6E2BD));
        g.fillRect(x+36,108,4,8,col(0xF6E2BD));
      }
    }
    for(int i=0;i<8;i++){int x=wrap(i*43+5-s/2,240),y=91+(i*7)%27;g.drawPixel(x,y,col(0xFADEAC));}
  }else{
    // Moonbase Siege: alien moon, technological structures, cyan and acidic lime.
    g.fillSprite(col(0x0B102A));
    g.fillRect(0,14,240,40,col(0x12183C));g.fillRect(0,54,240,70,col(0x22294B));
    g.fillRect(195,23,17,17,col(0xB1DBDD));g.fillRect(200,26,5,5,col(0x6D9AA5));
    for(int i=0;i<29;i++){
      int x=wrap(i*53+13-s/14,240),y=16+(i*29)%88;
      g.fillRect(x,y,(i%6)?1:2,1,(i%3)?col(0x8FBAE0):col(0xE8FFE2));
    }
    for(int i=-1;i<7;i++){
      int x=i*61+15-wrap(s/6,61);
      g.fillRect(x+12,82,37,42,col(0x303A58));
      g.fillRect(x+17,67,27,15,col(0x3F4B68));
      g.fillRect(x+23,59,14,10,col(0x688296));
      g.fillRect(x+21,84,6,5,col(0x6ED8EA));
      g.fillRect(x+34,84,6,5,col(0xA6EA65));
      g.fillRect(x+16,102,28,3,col(0x6278A2));
      g.fillRect(x+28,52,3,8,col(0xB5FC9E));
      g.fillRect(x+26,50,7,3,col(0xB5FC9E));
    }
    for(int i=-1;i<6;i++){
      int x=i*51+10-wrap(s/3,51);
      g.fillRect(x,114,43,10,col(0x5A7184));
      g.fillRect(x+9,111,17,4,col(0x84A7A9));
      g.fillRect(x+34,113,3,2,col(0x8EEFEA));
    }
  }
}
void Renderer::dinoGround(const DinoGame &d){
  int s=wrap(int(d.scroll),16);
  uint16_t ground=col(0x9B5E3C),rim=col(0xE7AD68),accent=col(0x6B4538);
  if(d.biome==1){ground=col(0x38455F);rim=col(0x8FE8EC);accent=col(0x617999);}
  g.fillRect(0,124,240,11,ground);g.fillRect(0,124,240,2,rim);
  for(int x=-16-s;x<240;x+=16){
    g.fillRect(x+2,129,7,2,accent);
    g.fillRect(x+11,132,3,2,rim);
  }
}
void Renderer::rock(const DinoGame &d,const Rock &r){
  if(!r.active)return;
  int x=int(r.x),h=r.height,w=r.width,y=cfg::Ground-h;
  if(x+w<0||x>240)return;
  if(d.biome==0){
    // Layered stone/bone obstacles, rectangular not pipes.
    chunky(g,x,y+2,w,h-2,col(0x9F513E),col(0xCB7C54),col(0x6B392F));
    g.fillRect(x+2,y,4,7,col(0xDDA16C));
    g.fillRect(x+6,y+4,7,3,col(0xE9BA81));
    g.fillRect(x+w-4,y+8,2,3,col(0x6C4338));
  }else{
    // Metal hazard crates and laser pylons.
    chunky(g,x,y,w,h,col(0x46526A),col(0x7AA0B9),col(0x192438));
    g.fillRect(x+3,y+4,w-6,3,col(0x94F0BD));
    g.fillRect(x+3,y+9,w-6,2,col(0x214A67));
    g.fillRect(x+1,y+2,2,2,col(0xA9EBF1));
    g.fillRect(x+w-4,y+2,2,2,col(0xA9EBF1));
  }
}
void Renderer::dinoSprite(int x,int foot,bool running,bool crash){
  // New ~23 x 21 sprite, roughly 25% larger than the first release.
  // Game collisions use dinoCfg::HitLeft/HitRight/HitHeight to match.
  const int y=foot-dinoCfg::SpriteHeight;
  const uint16_t body=col(0x77CB5A),light=col(0xB8ED71),shade=col(0x396E51);
  // Main outline, larger head/body and distinctive square snout.
  g.fillRect(x+4,y+8,14,11,Black);
  g.fillRect(x+10,y+1,10,15,Black);
  g.fillRect(x+11,y+2,8,12,body);
  g.fillRect(x+13,y+2,6,3,light);
  g.fillRect(x+5,y+9,12,9,body);
  g.fillRect(x+2,y+12,5,5,shade);       // stepped tail
  g.fillRect(x,y+14,5,3,shade);
  g.fillRect(x+5,y+10,3,5,shade);       // near-side arm
  g.fillRect(x+18,y+8,5,4,body);       // snout
  g.fillRect(x+18,y+11,5,2,Black);     // mouth
  g.fillRect(x+17,y+5,3,3,Black);      // eye
  g.drawPixel(x+18,y+5,White);
  g.fillRect(x+12,y+15,3,2,shade);     // torso detail
  if(running){
    g.fillRect(x+6,y+18,4,3,Black);
    g.fillRect(x+15,y+16,4,5,shade);
  }else{
    g.fillRect(x+6,y+16,4,5,shade);
    g.fillRect(x+15,y+18,4,3,Black);
  }
  if(crash){g.fillRect(x+17,y+5,3,3,col(0xEE544A));g.fillRect(x-3,y+1,3,3,Yellow);}
}


void Renderer::threat(const DinoGame &d){
 const Threat &t=d.threat;
 if(t.stage==ThreatStage::Idle||t.stage==ThreatStage::Done)return;
 const bool warning=t.stage==ThreatStage::Warning;
 const uint16_t accent=t.type==ThreatType::Alien?col(0xFB95BC):col(0xFFC17D);
 // Show the trajectory before firing; the attack never changes its target midflight.
 if(warning){
  for(int i=0;i<=24;i+=2){
   float x=0,y=0;
   DinoGame::shotPosition(t,float(i)/24.0f,x,y);
   g.fillRect(int(x)-1,int(y)-1,3,2,accent);
  }
  g.fillRect(int(t.endX)-6,cfg::Ground-3,12,3,
             (int(d.elapsed*8)%2)?accent:White);
  g.setTextColor(accent,col(0x182035));
  g.drawString("!",int(t.startX)-11,17,2);
 }else{
  float prevX=0,prevY=0;
  DinoGame::shotPosition(t,std::max(0.0f,t.progress-.045f),prevX,prevY);
  if(t.type==ThreatType::Meteor){
   g.fillRect(int(prevX)-3,int(prevY)-3,6,6,col(0xFF9F59));
   g.fillRect(int(t.x)-6,int(t.y)-5,12,10,col(0xC36D4B));
   g.fillRect(int(t.x)-4,int(t.y)-7,8,4,col(0xFFC778));
   g.fillRect(int(t.x)-2,int(t.y)-2,4,4,col(0x833A36));
  }else{
   g.fillRect(int(prevX)-3,int(prevY)-1,6,3,col(0xF9E4FF));
   g.fillRect(int(t.x)-7,int(t.y)-2,14,5,col(0xFB81A7));
   g.fillRect(int(t.x)-5,int(t.y)-1,10,2,col(0xFFF5CC));
  }
 }
 if(t.type==ThreatType::Alien){
  const int x=int(t.startX),y=int(t.startY);
  g.fillRect(x-12,y-8,23,6,col(0x557D98));
  g.fillRect(x-7,y-12,13,5,col(0x8CDAEB));
  g.fillRect(x-5,y-5,4,2,col(0xB9FF8A));
  g.fillRect(x+3,y-5,4,2,col(0xB9FF8A));
 }
}

void Renderer::batteryIcon(uint16_t background,int x) {
  // Compact status: x=88..145, y=2..11. Distinct from score/best fields.
  const int y = 3;
  const uint16_t fg = !battery_.available ? col(0xA7B1BA) :
      battery_.percent <= 20 ? col(0xFF6D67) :
      battery_.percent <= 45 ? col(0xF5BE62) : col(0x8EF0A0);
  g.drawRect(x, y, 15, 9, fg);
  g.fillRect(x + 15, y + 2, 2, 5, fg); // battery terminal
  if (battery_.available) {
    const int filled = (int(battery_.percent) * 11 + 50) / 100;
    if (filled > 0) g.fillRect(x + 2, y + 2, filled, 5, fg);
  } else {
    g.fillRect(x + 6, y + 3, 2, 3, fg);
  }
  char label[8];
  if (battery_.available) {
    snprintf(label, sizeof(label), "%u%%", unsigned(battery_.percent));
  } else {
    snprintf(label, sizeof(label), "--");
  }
  g.setTextColor(fg, background);
  g.drawString(label, x + 19, 4, 1);
}

void Renderer::hud(uint8_t selection,const char* shortTitle,
                   uint32_t score,uint32_t best,bool bonus){
 uint16_t accent=col(0x8DE873),bg=col(0x193C4A);
 if(selection==1){accent=col(0xFF8658);bg=col(0x31151E);}
 if(selection==2){accent=col(0xF9B56A);bg=col(0x554038);}
 if(selection==3){accent=col(0x95ECB6);bg=col(0x152138);}
 if(selection==4){accent=col(0xF781E6);bg=col(0x2C164A);}
 if(selection==5){accent=col(0x74B7FF);bg=col(0x19283F);}
 if(selection==6){accent=col(0x53E3DB);bg=col(0x14233B);}
 if(selection==7){accent=col(0xFFD45B);bg=col(0x163D36);}
 g.fillRect(0,0,cfg::W,14,bg);g.fillRect(0,13,cfg::W,1,accent);
 g.fillRect(3,3,16,9,accent);
 g.setTextColor(Black,accent);
 char n[8];snprintf(n,sizeof(n),"%u",unsigned(selection+1));
 g.drawString(n,7,4,1);
 g.setTextColor(White,bg);g.drawString(shortTitle,24,4,1);
 batteryIcon(bg);
 g.drawRightString("BEST",209,4,1);
 char record[12],value[12];
 snprintf(record,sizeof(record),"%lu",(unsigned long)best);
 snprintf(value,sizeof(value),"%lu",(unsigned long)score);
 g.setTextColor(Yellow,bg);g.drawRightString(record,237,4,1);
 g.setTextColor(bonus?Yellow:White,bg);g.drawRightString(value,174,4,1);
}

void Renderer::panel(const char* gameName,const char* lvl,const char* hint,
                     uint32_t score,uint32_t best,State state,uint8_t selection){
 uint16_t trim=col(0x8DE873);
 switch(selection){
 case 1:trim=col(0xFF8658);break;
 case 2:trim=col(0xF9B56A);break;
 case 3:trim=col(0x95ECB6);break;
 case 4:trim=col(0xF781E6);break;
 case 5:trim=col(0x74B7FF);break;
 case 6:trim=col(0x53E3DB);break;
 case 7:trim=col(0xFFD45B);break;
 }
 g.fillRect(23,26,198,92,col(0x101420));
 chunky(g,20,24,200,92,col(0x111827),trim,col(0x44516C));
 g.fillRect(24,28,192,3,trim);
 g.setTextColor(White,col(0x111827));
 g.drawCentreString(state==State::GameOver?"GAME OVER":"BLOCKY ARCADE",120,35,2);
 g.setTextColor(trim,col(0x111827));g.drawCentreString(gameName,120,57,2);
 g.setTextColor(White,col(0x111827));
 if(state==State::GameOver){
  char record[48];snprintf(record,sizeof(record),"SCORE %lu  BEST %lu",(unsigned long)score,(unsigned long)best);
  g.drawCentreString(record,120,76,1);
  g.setTextColor(Yellow,col(0x111827));g.drawCentreString("LOWER: RETRY",120,90,1);
 }else{
  g.drawCentreString(lvl,120,74,1);
  g.setTextColor(Yellow,col(0x111827));g.drawCentreString(hint,120,89,1);
 }
 g.setTextColor(White,col(0x111827));g.drawCentreString("RESET: MENU",120,103,1);
 g.fillRect(24,112,192,2,trim);
}
void Renderer::deathBanner(const char* text){
 chunky(g,77,52,86,27,col(0x3C1B2A),col(0xF18A62),col(0x3B1B23));
 g.setTextColor(White,col(0x3C1B2A));g.drawCentreString(text,120,59,2);
}
void Renderer::bird(const BirdGame& b){
 birdBackground(b);
 if(b.state==State::Ready){BirdPipe p;p.x=208;p.gapY=74;p.active=true;p.opening=b.currentOpening();birdPipe(b,p);}
 else for(const auto& p:b.pipes)if(p.active)birdPipe(b,p);
 birdGround(b);
 birdSprite(55,int(b.birdY),b.velocity<0||int(b.elapsed*9)%2==0,b.state==State::Dying);
 hud(b.biome,b.level().shortTitle,b.score,b.best[b.biome],b.flash>0);
 if(b.state==State::Ready)panel("BLOCKY BIRD",b.level().title,"LOWER: FLAP / START",b.score,b.best[b.biome],b.state,b.biome);
 else if(b.state==State::GameOver)panel("BLOCKY BIRD",b.level().title,"",b.score,b.best[b.biome],b.state,b.biome);
 else if(b.state==State::Dying)deathBanner("CRASH!");
}
void Renderer::dino(const DinoGame& d){
 dinoBackground(d);
 if(d.state==State::Ready){Rock r;r.x=205;r.height=d.level().gapOrHeight;r.width=d.level().width;r.active=true;rock(d,r);}
 else for(const auto& r:d.rocks)if(r.active)rock(d,r);
 if(d.state==State::Playing||d.state==State::Dying)threat(d);
 dinoGround(d);
 float feet=d.state==State::Ready?cfg::Ground-1.5f+1.5f*std::sin(d.elapsed*3.5f):d.feet;
 dinoSprite(dinoCfg::SpriteX,int(feet),d.grounded()&&int(d.elapsed*11)%2==0,d.state==State::Dying);
 if(d.state==State::Playing&&d.jumpsUsed()==2&&d.vy<0){
  g.fillRect(37,int(feet)+1,3,2,Yellow);g.fillRect(44,int(feet)+3,2,2,White);
 }
 hud(d.biome+2,d.level().shortTitle,d.score,d.best[d.biome],d.flash>0);
 if(d.state==State::Ready)panel("DINO DASH",d.level().title,"LOWER: JUMP x2",d.score,d.best[d.biome],d.state,d.biome+2);
 else if(d.state==State::GameOver)panel("DINO DASH",d.level().title,"",d.score,d.best[d.biome],d.state,d.biome+2);
 else if(d.state==State::Dying)deathBanner("OUCH!");
}

void Renderer::stackBackground(const StackGame& s){
 const int shift=int(s.scroll);
 // CLOCKWORK FOUNDRY: neon violet + hot pink on plum, distinct from Bird/Dino.
 g.fillSprite(col(0x120927));g.fillRect(0,14,240,33,col(0x211040));
 g.fillRect(0,47,240,48,col(0x3A2062));g.fillRect(0,95,240,29,col(0x4C2466));
 for(int i=-1;i<7;i++){
  const int x=i*48+3-wrap(shift/14,48);
  g.fillRect(x+3,62,28,62,col(0x201238));
  g.fillRect(x+7,56,20,8,col(0x74419D));
  g.fillRect(x+11,73,5,13,col(0xF45BC4));g.fillRect(x+21,84,4,7,col(0x9D5EC4));
  g.fillRect(x+16,25,4,35,col(0x351953));g.fillRect(x+13,22,11,5,col(0xBD68E5));
 }
 for(int i=0;i<8;i++){
  const int x=wrap(i*53+22-shift/4,240);
  g.fillRect(x,109,10,10,col(0xC54DE7));g.fillRect(x+3,110,3,8,col(0xFFA7E1));
 }
}
void Renderer::stackBlock(int x,int y,int w,int h,bool placed,int level){
 const uint16_t body=col(level%2?0xAB64D7:0x8242B9);
 chunky(g,x,y,w,h,body,col(0xF98FE5),col(0x392151));
 for(int k=4;k<w-2;k+=11)g.fillRect(x+k,y+3,3,2,col(0xD68DFA));
 if(!placed)g.fillRect(x,y-2,w,2,col(0xFFB2F3));
}
void Renderer::stack(const StackGame& s){
 stackBackground(s);
 const int height=8,base=116;
 const int cam=std::max(0,(s.count-9)*height);
 g.fillRect(0,121,240,14,col(0x251238));g.fillRect(0,121,240,2,col(0xFF73D5));
 for(int i=0;i<s.count;i++){
  const StackBlock& b=s.blocks[i];
  const int y=base-i*height+cam;
  if(y>=14&&y<=132)stackBlock(int(b.x),y,int(b.width),height,true,i);
 }
 const int movingY=base-s.count*height+cam;
 if(movingY>=14&&movingY<=132)
  stackBlock(int(s.moving.x),movingY,int(s.moving.width),height,false,s.count);
 if(s.state==State::Playing){
  g.fillRect(5,18,111,10,col(0x21182C));g.setTextColor(White,col(0x21182C));
  g.drawString("DROP WHEN ALIGNED",8,19,1);
 }
 hud(4,s.level().shortTitle,s.score,s.best[0],s.flash>0);
 if(s.state==State::Ready)panel("TOWER STACK",s.level().title,"LOWER: DROP",s.score,s.best[0],s.state,4);
 else if(s.state==State::GameOver)panel("TOWER STACK",s.level().title,"",s.score,s.best[0],s.state,4);
 else if(s.state==State::Dying)deathBanner("MISSED!");
}

void Renderer::tetris(const TetrisGame& t){
 // Portrait 135x240, with the physical two-button edge at the bottom.
 constexpr int x0=7,y0=22,cell=10;
 static constexpr uint16_t pieceColors[7]={
  col(0x30D8F0),col(0xFFE477),col(0xBC79F5),col(0x69EAA9),
  col(0xFB7898),col(0x7799FF),col(0xFFA85C)
 };
 const uint16_t bg=col(0x101525),grid=col(0x202C40);
 g.fillSprite(bg);
 g.fillRect(0,0,135,20,col(0x19283F));
 g.fillRect(0,19,135,2,col(0x5E9DF9));
 g.setTextColor(col(0xE3F3FF),col(0x19283F));g.drawString("TETRIS",4,5,2);
 batteryIcon(col(0x19283F),78);
 g.fillRect(x0-2,y0-2,104,204,col(0x4F6E9B));
 g.fillRect(x0,y0,100,200,col(0x0B1221));
 for(int r=1;r<TetrisGame::Rows;r++)g.drawFastHLine(x0,y0+r*cell,100,grid);
 for(int c=1;c<TetrisGame::Columns;c++)g.drawFastVLine(x0+c*cell,y0,200,grid);
 for(int y=0;y<TetrisGame::Rows;y++)for(int x=0;x<TetrisGame::Columns;x++){
  uint8_t id=t.cells[y][x];
  if(!id)continue;
  const int sx=x0+x*cell,sy=y0+y*cell;
  chunky(g,sx+1,sy+1,9,9,pieceColors[id-1],col(0xF2F6FF),col(0x24314A));
 }
 if(t.state!=State::GameOver){
  const uint16_t mask=TetrisGame::shape(t.falling.kind,t.falling.rotation);
  const int gy=t.ghostY();
  for(int y=0;y<4;y++)for(int x=0;x<4;x++)if(mask&(uint16_t(1)<<(4*y+x))){
   const int gx=t.falling.x+x;
   const int ghostY=gy+y;
   if(gx>=0&&gx<TetrisGame::Columns&&ghostY>=0&&ghostY<TetrisGame::Rows)
    g.drawRect(x0+gx*cell+2,y0+ghostY*cell+2,7,7,col(0x42566F));
   const int py=t.falling.y+y;
   if(gx>=0&&gx<TetrisGame::Columns&&py>=0&&py<TetrisGame::Rows)
    chunky(g,x0+gx*cell+1,y0+py*cell+1,9,9,pieceColors[t.falling.kind],col(0xF6F8FF),col(0x1C2742));
  }
 }
 // Narrow side panel: upcoming shape and level/line progress.
 g.fillRect(110,22,24,200,col(0x1A253A));
 g.setTextColor(col(0xB0D8F6),col(0x1A253A));g.drawString("NEXT",110,26,1);
 uint16_t next=TetrisGame::shape(t.nextKind,0);
 for(int y=0;y<4;y++)for(int x=0;x<4;x++)if(next&(uint16_t(1)<<(4*y+x)))
  g.fillRect(111+5*x,40+5*y,4,4,pieceColors[t.nextKind]);
 g.setTextColor(col(0x90A9C6),col(0x1A253A));g.drawString("LV",113,79,1);
 char label[12];snprintf(label,sizeof(label),"%u",unsigned(t.level()));
 g.setTextColor(col(0xFFFFFF),col(0x1A253A));g.drawString(label,114,91,2);
 g.setTextColor(col(0x90A9C6),col(0x1A253A));g.drawString("LN",113,121,1);
 snprintf(label,sizeof(label),"%lu",static_cast<unsigned long>(t.lines));
 g.setTextColor(col(0xFFFFFF),col(0x1A253A));g.drawString(label,111,135,1);
 g.setTextColor(col(0x9BC8F7),col(0x1A253A));g.drawString("A<",112,183,1);
 g.drawString("B>",112,194,1);
 g.fillRect(0,224,135,16,col(0x19283F));
 char scoreLine[24];snprintf(scoreLine,sizeof(scoreLine),"S:%lu",static_cast<unsigned long>(t.score));
 g.setTextColor(col(0xFFE785),col(0x19283F));g.drawString(scoreLine,3,229,1);
 char bestLine[24];snprintf(bestLine,sizeof(bestLine),"B:%lu",static_cast<unsigned long>(t.best));
 g.setTextColor(col(0xA2F7D2),col(0x19283F));g.drawRightString(bestLine,133,229,1);
 if(t.state==State::Ready||t.state==State::GameOver){
  const uint16_t overlay=col(0x17243B),trim=col(0x74B7FF);
  g.fillRect(16,67,103,111,overlay);g.drawRect(16,67,103,111,trim);
  g.setTextColor(White,overlay);
  g.drawCentreString(t.state==State::GameOver?"GAME OVER":"BLOCKY ARCADE",67,77,1);
  g.setTextColor(col(0xFFE085),overlay);g.drawCentreString("TETRIS",67,93,2);
  if(t.state==State::GameOver){
   char endScore[26];snprintf(endScore,sizeof(endScore),"SCORE %lu",static_cast<unsigned long>(t.score));
   g.setTextColor(White,overlay);g.drawCentreString(endScore,67,114,1);
   g.setTextColor(col(0x8AE4C6),overlay);g.drawCentreString("TAP A/B: RETRY",67,141,1);
  }else{
   g.setTextColor(White,overlay);g.drawCentreString("A: LEFT  B: RIGHT",67,118,1);
   g.drawCentreString("BOTH TAP: ROTATE",67,132,1);
  g.drawCentreString("BOTH HOLD: DROP",67,141,1);
   g.setTextColor(col(0x8AE4C6),overlay);g.drawCentreString("TAP A/B: START",67,151,1);
  }
 }else if(t.flash>0){
  g.drawRect(x0-2,y0-2,104,204,col(0xFFE28A));
 }
}

void Renderer::shooter(const ShooterGame& s){
 // Portrait 135x240. The ship moves across the bottom of a tall playfield.
 const uint16_t ink=col(0xEAF9FF),space=col(0x0A1025),dark=col(0x15253D),cyan=col(0x53E3DB);
 g.fillSprite(space);
 g.fillRect(0,28,ShooterGame::Width,198,col(0x0C1832));
 for(int i=0;i<47;i++){
  const int x=wrap(11+i*71+int(s.elapsed*(6+i%3*5)),ShooterGame::Width);
  const int y=29+(i*37)%193;
  g.fillRect(x,y,i%8?1:2,i%6?1:2,(i%3)?col(0x5C789F):col(0xA7D7F5));
 }
 static constexpr uint16_t enemyColors[ShooterGame::EnemyRows]={
   col(0xE8789C),col(0xFFCE69),col(0x88E2A2),col(0xA5A6F8)
 };
 for(int row=0;row<ShooterGame::EnemyRows;row++)
  for(int i=0;i<ShooterGame::EnemyCols;i++){
   if(!s.enemies[row][i])continue;
   const int x=int(s.enemyX(i)),y=int(s.enemyY(row));
   const uint16_t c=enemyColors[row];
   g.fillRect(x+3,y,7,2,c);
   g.fillRect(x+1,y+2,11,5,c);
   g.fillRect(x,y+4,13,3,c);
   g.fillRect(x+1,y+8,3,3,c);g.fillRect(x+9,y+8,3,3,c);
   g.fillRect(x+3,y+4,2,2,col(0x16213D));
   g.fillRect(x+8,y+4,2,2,col(0x16213D));
  }
 for(const auto& shot:s.playerShots)if(shot.active){
  const int x=int(shot.x),y=int(shot.y);
  g.fillRect(x-1,y-5,3,7,col(0x5ED5F1));
  g.fillRect(x,y-5,1,4,ink);
 }
 for(const auto& shot:s.enemyShots)if(shot.active){
  const int x=int(shot.x),y=int(shot.y);
  g.fillRect(x-2,y-1,5,5,col(0xF18E62));
  g.fillRect(x,y,1,3,col(0xFFEB9B));
 }
 if(s.state!=State::GameOver || s.lives){
  const int x=int(s.playerX),y=ShooterGame::PlayerY;
  const bool blinking=s.invulnerable>0&&int(s.elapsed*12)%2;
  if(!blinking){
   g.fillRect(x-3,y-10,7,11,col(0xA9F8F2));
   g.fillRect(x-1,y-12,3,6,ink);
   g.fillRect(x-9,y-4,19,6,cyan);
   g.fillRect(x-8,y-5,5,3,col(0x267EA2));
   g.fillRect(x+4,y-5,5,3,col(0x267EA2));
   g.fillRect(x-2,y-6,5,4,col(0x164C7C));
   g.fillRect(x-5,y+1,3,3,col(0xFFAF62));
   g.fillRect(x+3,y+1,3,3,col(0xFFAF62));
  }
 }
 // Portrait HUD: title/battery/scores at top, lives and wave at bottom.
 g.fillRect(0,0,135,28,dark);
 g.fillRect(0,27,135,1,cyan);
 g.setTextColor(ink,dark);g.drawString("SHOOTER",4,1,2);
 batteryIcon(dark,78);
 char label[32];snprintf(label,sizeof(label),"S:%lu",static_cast<unsigned long>(s.score));
 g.setTextColor(col(0xFFDF9E),dark);g.drawString(label,4,18,1);
 snprintf(label,sizeof(label),"B:%lu",static_cast<unsigned long>(s.best));
 g.setTextColor(col(0xACF7E3),dark);g.drawRightString(label,132,18,1);
 g.fillRect(0,226,135,14,dark);
 g.setTextColor(col(0xFFD9AA),dark);
 snprintf(label,sizeof(label),"HP %u",unsigned(s.lives));
 g.drawString(label,4,230,1);
 snprintf(label,sizeof(label),"WAVE %u",unsigned(s.wave));
 g.setTextColor(cyan,dark);g.drawRightString(label,132,230,1);
 if(s.state==State::Ready||s.state==State::GameOver){
  const uint16_t pane=col(0x14243C),edge=col(0x56DACC);
  g.fillRect(8,98,119,68,pane);g.drawRect(8,98,119,68,edge);
  g.setTextColor(ink,pane);
  g.drawCentreString(s.state==State::Ready?"SPACE":"GAME OVER",67,105,2);
  if(s.state==State::Ready){
   g.drawCentreString("SHOOTER",67,120,2);
   g.setTextColor(col(0xFFDB9C),pane);g.drawCentreString("AUTO FIRE",67,140,1);
   g.setTextColor(col(0x9EEDE0),pane);g.drawCentreString("A LEFT / B RIGHT",67,152,1);
  }else{
   snprintf(label,sizeof(label),"SCORE %lu",static_cast<unsigned long>(s.score));
   g.setTextColor(col(0xFFDB9C),pane);g.drawCentreString(label,67,134,1);
   g.setTextColor(col(0x9EEDE0),pane);g.drawCentreString("A/B: RETRY",67,148,1);
  }
 }
}

// Portrait traffic racer: both board buttons sit below the LCD. Each press
// changes lane, road/traffic scroll automatically, and no accelerator exists.
void Renderer::racing(const RacingGame& r){
 const uint16_t grass=col(0x0A423E),road=col(0x253547),border=col(0xF2DCA1);
 const uint16_t stripe=col(0x94D9CB),dark=col(0x10252E),accent=col(0xFFD45B);
 const int laneX[3]={36,68,100};
 g.fillSprite(grass);
 // Animated roadside reflectors and checkerboard grass, distinct from all other games.
 const int scroll=int(r.travel*2.0f)%48;
 for(int i=-1;i<7;i++){
  const int y=20+i*48+scroll;
  g.fillRect(2,y,7,17,col(0x0C6560));
  g.fillRect(126,y+12,7,17,col(0x0C6560));
  g.fillRect(8,y+7,5,5,col(0x96E6C1));
  g.fillRect(122,y+18,5,5,col(0x96E6C1));
 }
 g.fillRect(17,20,102,205,road);
 g.fillRect(18,20,3,205,border);
 g.fillRect(115,20,3,205,border);
 g.drawFastVLine(23,20,205,col(0x667B80));
 g.drawFastVLine(112,20,205,col(0x667B80));
 for(int y=20+(scroll%30)-30;y<224;y+=30){
  if(y+14>=21){
   const int sy=std::max(y,21);
   const int len=std::min(14-(sy-y),224-sy);
   if(len>0){g.fillRect(52,sy,2,len,stripe);g.fillRect(84,sy,2,len,stripe);}
  }
 }
 // Traffic cars have different colored bodies and a contrasting windshield.
 static constexpr uint16_t trafficColors[5]={
  col(0xF07B77),col(0xF3B95C),col(0x9A85F2),col(0xDAB2D6),col(0x79B9EB)
 };
 for(const auto& car:r.cars){
  if(!car.active)continue;
  const int x=laneX[car.lane]-10,y=int(car.y);
  if(y>226||y+RacingGame::CarHeight<20)continue;
  const uint16_t paint=trafficColors[car.paint%5];
  g.fillRect(x+2,y,16,21,col(0x122532));
  g.fillRect(x+3,y+2,14,17,paint);
  g.fillRect(x+5,y+5,10,5,col(0x28435F));
  g.fillRect(x+5,y+12,10,4,col(0xF7E5CD));
  g.fillRect(x+1,y+3,2,5,col(0x152639));
  g.fillRect(x+17,y+3,2,5,col(0x152639));
  g.fillRect(x+4,y+18,4,2,col(0xFEE7A4));
  g.fillRect(x+12,y+18,4,2,col(0xFEE7A4));
 }
 // Player car, larger than the traffic cars with signature cyan body.
 const int x=laneX[r.lane]-10,y=RacingGame::PlayerTop;
 g.fillRect(x+1,y+1,18,22,col(0x101B2E));
 g.fillRect(x+3,y,14,22,col(0x42E0C6));
 g.fillRect(x+5,y+3,10,6,col(0x1C5B78));
 g.fillRect(x+5,y+12,10,5,col(0xE8FFFF));
 g.fillRect(x+2,y+3,3,6,col(0x092C40));
 g.fillRect(x+15,y+3,3,6,col(0x092C40));
 g.fillRect(x+4,y+19,4,3,col(0xFF776F));
 g.fillRect(x+12,y+19,4,3,col(0xFF776F));
 g.fillRect(x+8,y-1,4,3,accent);
 // Compact portrait HUD: show the persistent record and distance travelled.
 g.fillRect(0,0,135,20,dark);
 g.fillRect(0,19,135,2,accent);
 g.setTextColor(col(0xFFF3D1),dark);g.drawString("RACER",4,4,2);
 batteryIcon(dark,78);
 g.fillRect(0,225,135,15,dark);
 char value[32];snprintf(value,sizeof(value),"DIST %lu",(unsigned long)r.score);
 g.setTextColor(accent,dark);g.drawString(value,4,228,1);
 snprintf(value,sizeof(value),"BEST %lu",(unsigned long)r.best);
 g.setTextColor(col(0xAFEEDB),dark);g.drawRightString(value,132,228,1);
 if(r.state==State::Ready||r.state==State::GameOver){
  const uint16_t pane=col(0x14253A);
  g.fillRect(6,77,123,99,pane);
  g.drawRect(6,77,123,99,accent);
  g.fillRect(8,79,119,3,col(0x3AC8BA));
  g.setTextColor(accent,pane);
  g.drawCentreString(r.state==State::Ready?"TRAFFIC RACER":"CRASH!",67,87,2);
  g.setTextColor(col(0xEDF9EF),pane);
  if(r.state==State::Ready){
   g.drawCentreString("AUTO DRIVING",67,111,1);
   g.drawCentreString("TOP LEFT / LOW RIGHT",67,125,1);
   g.setTextColor(col(0x8DE9D6),pane);g.drawCentreString("A/B: START",67,146,1);
  }else{
   char result[36];snprintf(result,sizeof(result),"SCORE %lu BEST %lu",(unsigned long)r.score,(unsigned long)r.best);
   g.drawCentreString(result,67,114,1);
   g.setTextColor(col(0x8DE9D6),pane);g.drawCentreString("A/B: RETRY",67,146,1);
  }
  g.setTextColor(col(0xC6D9E6),pane);
  g.drawCentreString("RESET: MENU",67,164,1);
 }
}

void Renderer::selectionMenu(uint8_t cursor) {
 // Five compact 18px cards per page, with 14px custom pixel lettering.
 // HUD: 22px title, 5*18px rows starting at y=23, 20px footer (y=115).
 static const char* titles[MenuLayout::EntryCount]={
   "BIRD MEADOW", "BIRD NETHER", "DINO BADLANDS", "DINO MOONBASE",
   "TOWER FOUNDRY", "TETRIS", "SPACE SHOOTER", "TRAFFIC RACER"
 };
 static const uint16_t accents[MenuLayout::EntryCount]={
   col(0x8DE873), col(0xFF8658), col(0xF9B56A),
   col(0x95ECB6), col(0xF781E6), col(0x74B7FF), col(0x53E3DB), col(0xFFD45B)
 };
 if(cursor>=MenuLayout::EntryCount) cursor=0;
 const uint8_t start=MenuLayout::firstOnPage(cursor);
 MenuItem items[MenuLayout::PerPage]{};
 for(uint8_t offset=0;offset<MenuLayout::PerPage&&start+offset<MenuLayout::EntryCount;++offset) {
  const auto i=uint8_t(start+offset);
  items[offset]={titles[i],accents[i],uint8_t(Worlds[i].game)};
 }
 selectionMenu(cursor,MenuLayout::EntryCount,items);
}
void Renderer::selectionMenu(uint8_t cursor,uint8_t count,const MenuItem* pageItems) {
 if(!count||!pageItems||cursor>=count)return;
 const uint8_t page=cursor/MenuLayout::PerPage;
 const uint8_t start=page*MenuLayout::PerPage;
 const uint8_t pages=uint8_t((count+MenuLayout::PerPage-1)/MenuLayout::PerPage);
 const uint16_t bg=col(0x101A2C), dark=col(0x0C1323), ink=col(0xE6F0F8);
 g.fillSprite(bg);
 // Branded navigation header; battery is visible on all menu pages.
 g.fillRect(0,0,240,20,dark);
 g.fillRect(0,0,3,20,col(0x4AE0D5));
 g.fillRect(9,5,4,4,col(0x60E4D6));
 g.fillRect(9,11,4,4,col(0xF9D477));
 g.setTextColor(col(0xF4F7FA),dark);g.drawString("TCG",18,1,2);
 g.setTextColor(col(0x90ADCD),dark);g.drawString("TRACKER",57,6,1);
 batteryIcon(dark,181);
 // Slim, continuous progress track with one illuminated half.
 g.fillRect(0,20,240,2,col(0x263B55));
 const int barStart=page*240/pages;
 g.fillRect(barStart,20,(page+1)*240/pages-barStart,2,col(0x52DCCF));
 for(uint8_t offset=0;offset<MenuLayout::PerPage;++offset){
  const uint8_t i=uint8_t(start+offset);
  if(i>=count)break;
  const auto& item=pageItems[offset];
  const int y=23+offset*18;
  const bool chosen=(i==cursor);
  const uint16_t fill=chosen?col(0x293A55):(offset&1?col(0x18263C):col(0x1B2B43));
  g.fillRect(4,y,232,18,fill);
  if(chosen){
   g.drawRect(4,y,232,18,item.accent);
   g.fillRect(4,y,4,18,item.accent);
   g.fillRect(6,y+1,1,16,col(0xFFFFFF));
   // Highlighted selection has a brighter lane and a visible action chevron.
   g.fillRect(212,y+2,18,14,col(0x344764));
   g.fillRect(221,y+5,3,8,item.accent);
   g.fillRect(224,y+7,3,4,item.accent);
  }else{
   g.fillRect(4,y,2,18,col(0x334A61));
   g.fillRect(225,y+7,5,3,col(0x475A74));
  }
  // Number + small family icon + oversized original pixel label.
  const uint16_t digit=chosen?item.accent:col(0x8EA5C2);
  g.setTextColor(digit,fill);
  char number[4];snprintf(number,sizeof(number),"%u",unsigned(i+1));
  g.drawString(number,10,y+5,1);
  menuGameIcon(g,item.icon,25,y+1,item.accent);
  menuPixelText(g,item.title,47,y+2,chosen?col(0xFFFFFF):ink);
 }
 // Compact control hints, two page lights, unambiguous current-page number.
 g.fillRect(0,115,240,20,dark);
 g.fillRect(0,115,240,1,col(0x334660));
 g.fillRect(7,120,14,12,col(0x2E7D82));
 g.setTextColor(col(0xF5FFFB),col(0x2E7D82));g.drawCentreString("A",14,122,1);
 g.setTextColor(ink,dark);g.drawString("NEXT",26,122,1);
 g.fillRect(69,120,14,12,col(0xB07456));
 g.setTextColor(col(0xFFF7E6),col(0xB07456));g.drawCentreString("B",76,122,1);
 g.setTextColor(ink,dark);g.drawString("PLAY",89,122,1);
 for(uint8_t p=0;pages<=4&&p<pages;++p)
  g.fillRect(172+p*12,124,7,5,p==page?col(0x5DE0D8):col(0x435A78));
 char pageText[8];snprintf(pageText,sizeof(pageText),"%u/%u",unsigned(page+1),unsigned(pages));
 g.setTextColor(col(0xB7CDE4),dark);g.drawRightString(pageText,234,122,1);
}

void Renderer::screensaver(uint32_t elapsedMs,bool portrait){
 // Animate Oscar as a bouncing word panel, reflecting off all four edges
 // of the currently active 135x240 or 240x135 framebuffer.
 const oscar::Position p=oscar::position(elapsedMs,portrait);
 const uint16_t bg=col(0x070717),pane=col(0x1C1535);
 const uint16_t violet=col(0xAB73E3),pink=col(0xF0A8EC),dim=col(0x3C285B);
 g.fillSprite(bg);
 const int width=portrait?cfg::PortraitW:cfg::W;
 const int height=portrait?cfg::PortraitH:cfg::H;
 for(int i=0;i<21;i++){
  const int x=(i*37+11)%width,y=(i*53+7)%height;
  g.fillRect(x,y,1+(i%5==0),1+(i%7==0),i%2?dim:violet);
 }
 g.fillRect(p.x,p.y,oscar::BoxWidth,oscar::BoxHeight,pane);
 g.drawRect(p.x,p.y,oscar::BoxWidth,oscar::BoxHeight,dim);
 g.fillRect(p.x+5,p.y+4,oscar::BoxWidth-10,2,violet);
 g.setTextColor(pink,pane);
 g.drawCentreString("Oscar",p.x+oscar::BoxWidth/2,p.y+9,4);
}
} // namespace game
