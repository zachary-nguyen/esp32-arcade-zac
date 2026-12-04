#ifdef ARCADE_LUA_ARCADE
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include <esp_heap_caps.h>
#include <qrcode.h>
#include "Config.h"
#include "Input.h"
#include "ArcadeControls.h"
#include "IdlePower.h"
#include "BatteryMonitor.h"
#include "Renderer.h"
#include "runtime/GameCatalog.h"
#include "runtime/GameLauncher.h"
#include "runtime/TftGraphics.h"
#include "runtime/WifiPortal.h"
#include "runtime/WifiQr.h"
#include "runtime/RhythmButtons.h"

namespace {
namespace rt=arcade::runtime;
constexpr uint8_t DefaultSelection=0, PageSize=5; // Cold boot highlights option 1 at the top of page 1.
constexpr uint32_t SelectionMagic=0x4C554131; // LUA1
struct SavedSelection {
  uint32_t magic=0;
  char package[rt::package::MaxPackageId+1]{};
  char world[rt::MaxWorldId+1]{};
};
RTC_DATA_ATTR SavedSelection wakeSelection{};
TFT_eSPI display;
TFT_eSprite framebuffer(&display);
game::Renderer renderer(framebuffer);
rt::TftGraphics graphics(framebuffer);
rt::PackageStore store;
rt::GameCatalog catalog(store);
rt::RhythmButtons rhythmButtons;
rt::LuaGameRuntime runtime(80*1024); // cap only; allocation is lazy and preserves internal heap headroom
rt::GameLauncher launcher(store,runtime);
rt::WifiPortal portal(store,store,runtime);
battery::Monitor batteryMonitor;
power::IdlePower idle(cfg::ScreensaverAfterMs,cfg::DeepSleepAfterMs);
control::ArcadeControls controls;
Button topButton,bottomButton;
enum class Screen { Normal, Error, FormatConfirm, Portal };
Screen screen=Screen::Normal;
bool portrait=false,modalWait=false;
uint8_t selection=DefaultSelection,cursor=DefaultSelection;
uint32_t guardUntil=0,lastTick=0,lastFrame=0,reportedAt=0,frames=0,modalAt=0;
float accumulator=0;

void fatal(const char* message) {
  Serial.println(message);
  display.fillScreen(TFT_BLACK);
  display.setTextColor(TFT_WHITE,TFT_BLACK);
  display.drawCentreString(message,120,52,2);
  for(;;) delay(1000);
}
void clockReset(uint32_t now) {
  lastTick=micros(); lastFrame=now; accumulator=0;
}
void allocateFrame(bool wanted) {
  framebuffer.deleteSprite();
  display.setRotation(wanted?cfg::TetrisRotation:cfg::Rotation);
  const int w=wanted?cfg::PortraitW:cfg::W,h=wanted?cfg::PortraitH:cfg::H;
  if(display.width()!=w||display.height()!=h) fatal("LCD rotation error");
  framebuffer.setColorDepth(16);
  if(!framebuffer.createSprite(w,h)) {
    Serial.println("16-bit framebuffer unavailable; using 8-bit");
    framebuffer.setColorDepth(8);
    if(!framebuffer.createSprite(w,h)) fatal("Framebuffer unavailable");
  }
  portrait=wanted;
}
void orient(bool wanted) { if(portrait!=wanted) allocateFrame(wanted); }

void textScreen(const char* title,const char* line1,const char* line2,const char* line3) {
  // Direct LCD drawing allows the framebuffer to remain released during Wi-Fi.
  display.setRotation(cfg::Rotation);
  display.fillScreen(TFT_BLACK);
  display.setTextColor(0x67DB,TFT_BLACK); display.drawCentreString(title,120,12,2);
  display.setTextColor(TFT_WHITE,TFT_BLACK);
  display.drawCentreString(line1,120,42,2);
  display.drawCentreString(line2,120,67,2);
  display.drawCentreString(line3,120,98,1);
}

bool wifiQrDrawn=false;
void drawWifiQr(esp_qrcode_handle_t qr) {
  const int modules=esp_qrcode_get_size(qr);
  if(modules<=0 || modules>rt::WifiQrMaxModules) return;
  const int scale=rt::WifiQrScale;
  const int side=rt::wifiQrPixels(modules);
  const int left=4,top=(cfg::H-side)/2;
  display.fillRect(left,top,side,side,TFT_WHITE);
  const int originX=left+rt::WifiQrQuietModules*scale;
  const int originY=top+rt::WifiQrQuietModules*scale;
  for(int y=0;y<modules;++y)
    for(int x=0;x<modules;++x)
      if(esp_qrcode_get_module(qr,x,y))
        display.fillRect(originX+x*scale,originY+y*scale,scale,scale,TFT_BLACK);
  wifiQrDrawn=true;
}
void wifiScreen() {
  // The portal releases the sprite to leave RAM available for Wi-Fi and Lua.
  display.setRotation(cfg::Rotation);
  display.fillScreen(TFT_BLACK);
  char payload[128];
  wifiQrDrawn=false;
  esp_qrcode_config_t config{drawWifiQr,4,ESP_QRCODE_ECC_MED};
  const bool encoded=rt::wifiQrPayload(payload,sizeof(payload),portal.ssid(),portal.password()) &&
                     esp_qrcode_generate(&config,payload)==ESP_OK && wifiQrDrawn;
  if(!encoded) {
    char pass[28]; snprintf(pass,sizeof(pass),"Password: %s",portal.password());
    textScreen("INSTALL LUA GAMES",portal.ssid(),pass,"192.168.4.1  |  A/B: exit");
    display.setTextColor(0xF7E0,TFT_BLACK);
    display.drawCentreString("Unsigned packages / local session",120,116,1);
    return;
  }
  display.setTextColor(0x67DB,TFT_BLACK);
  display.drawString("SCAN TO JOIN",136,8,1);
  display.setTextColor(TFT_WHITE,TFT_BLACK);
  display.drawString(portal.ssid(),136,26,1);
  display.drawString("Password:",136,43,1);
  display.drawString(portal.password(),136,54,2);
  display.drawString("Open browser:",136,76,1);
  display.drawString("192.168.4.1",136,87,1);
  display.setTextColor(0xF7E0,TFT_BLACK);
  display.drawString("Unsigned games",136,100,1);
  display.setTextColor(TFT_WHITE,TFT_BLACK);
  display.drawString("A/B: exit",136,113,1);
}
void setModal(Screen next) {
  screen=next; modalWait=true; modalAt=millis();
}
void errorScreen(const char* message) {
  launcher.stop();
  orient(false);
  char detail[40];
  snprintf(detail,sizeof(detail),"Lua status %u - see serial",unsigned(launcher.error()));
  textScreen("GAME UNAVAILABLE",message,detail,"A or B: return to menu");
  setModal(Screen::Error);
}
void drawMenu() {
  orient(false);
  const uint8_t count=catalog.count()+1;
  if(cursor>=count) cursor=DefaultSelection;
  const uint8_t start=(cursor/PageSize)*PageSize;
  game::MenuItem items[PageSize]{};
  for(uint8_t off=0;off<PageSize&&start+off<count;++off) {
    rt::GameChoice choice{};
    if(catalog.get(start+off,choice)) items[off]={choice.title,choice.accent,choice.icon};
    else items[off]={"INSTALL GAMES",0x67DB,255};
  }
  renderer.setBattery(batteryMonitor.status());
  renderer.selectionMenu(cursor,count,items);
  framebuffer.pushSprite(0,0);
}
void drawFrame() {
  if(screen!=Screen::Normal) return;
  if(controls.menuOpen()) { drawMenu(); return; }
  rt::GameChoice choice{};
  if(!catalog.get(selection,choice)||!launcher.active()) { errorScreen("Game not loaded"); return; }
  orient(choice.orientation==rt::Orientation::Portrait);
  graphics.setBattery(batteryMonitor.status());
  if(!launcher.render(graphics)) { errorScreen("Render failed"); return; }
  framebuffer.pushSprite(0,0);
}
void showMenu(uint32_t now) {
  launcher.stop();
  screen=Screen::Normal;
  controls.begin(true,true);
  cursor=selection<catalog.count()?selection:DefaultSelection;
  idle.activity(now); guardUntil=now+cfg::InputGuardMs;
  clockReset(now); drawMenu();
}
bool loadChoice(uint8_t index,bool start) {
  rt::GameChoice choice{};
  if(!catalog.get(index,choice)) return false;
  launcher.stop();
  selection=index;
  rhythmButtons.reset();
  orient(choice.orientation==rt::Orientation::Portrait);
  if(!launcher.load(choice)) { errorScreen("Could not load game"); return false; }
  if(start&&!launcher.input(rt::Event::Action,0)) { errorScreen("Could not start game"); return false; }
  return true;
}
void rememberSelection() {
  wakeSelection=SavedSelection{};
  rt::GameChoice choice{};
  if(!catalog.get(selection,choice)) return;
  std::strncpy(wakeSelection.package,choice.packageId,sizeof(wakeSelection.package)-1);
  std::strncpy(wakeSelection.world,choice.worldId,sizeof(wakeSelection.world)-1);
  wakeSelection.magic=SelectionMagic;
}
uint8_t restoredSelection() {
  if(wakeSelection.magic!=SelectionMagic) return DefaultSelection;
  // RTC data is not trusted to contain terminated strings after an invalid wake.
  wakeSelection.package[sizeof(wakeSelection.package)-1]=0;
  wakeSelection.world[sizeof(wakeSelection.world)-1]=0;
  const auto index=catalog.find(wakeSelection.package,wakeSelection.world);
  return index<catalog.count()?index:DefaultSelection;
}
void startPortal() {
  launcher.stop(); rememberSelection(); orient(false);
  framebuffer.deleteSprite();
  if(!portal.start()) {
    allocateFrame(false); errorScreen("Wi-Fi could not start"); return;
  }
  wifiScreen();
  setModal(Screen::Portal);
  Serial.printf("Installer active: heap=%lu largest=%u\n",static_cast<unsigned long>(ESP.getFreeHeap()),
    unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL)));
}
void requestPortal() {
  if(store.mounted()) { startPortal(); return; }
  launcher.stop(); orient(false);
  textScreen("INITIALIZE STORAGE","Format game storage?","This erases storage data","A: cancel   B: format");
  setModal(Screen::FormatConfirm);
}
void endPortal(uint32_t now) {
  portal.stop();
  launcher.resetUserSessions();
  selection=restoredSelection();
  allocateFrame(false); showMenu(now);
}
void modalLoop(uint32_t now,bool top,bool bottom,bool topDown,bool bottomDown) {
  if(modalWait) {
    if(!topDown&&!bottomDown) modalWait=false;
    top=bottom=false;
  }
  if(screen==Screen::Portal) {
    if(top||bottom||!portal.poll()) endPortal(millis());
  } else if(screen==Screen::FormatConfirm) {
    if(top||uint32_t(now-modalAt)>=30000) showMenu(now);
    else if(bottom) {
      if(store.initializeStorage()) startPortal();
      else errorScreen("Storage format failed");
    }
  } else if(screen==Screen::Error) {
    if(top||bottom||uint32_t(now-modalAt)>=30000) showMenu(now);
  }
  delay(2);
}
void deepSleep() {
  if(!cfg::DeepSleepEnabled||digitalRead(cfg::PinUpper)==LOW) return;
  const auto pin=static_cast<gpio_num_t>(cfg::PinUpper);
  if(esp_sleep_enable_ext0_wakeup(pin,0)!=ESP_OK) return;
  launcher.stop(); launcher.flushScoresBeforeSleep(); rememberSelection();
  Serial.flush();
  display.writecommand(0x28); delay(15); display.writecommand(0x10);
  digitalWrite(cfg::PinBL,LOW);
  if(cfg::BatterySenseEnabled) digitalWrite(cfg::PinBatteryEnable,LOW);
  if(cfg::PinUpper==0) { rtc_gpio_pullup_en(GPIO_NUM_0); rtc_gpio_pulldown_dis(GPIO_NUM_0); }
  esp_deep_sleep_start();
}
rt::Event gameEvent(control::Event event) {
  switch(event) {
    case control::Event::Action:return rt::Event::Action;
    case control::Event::Left:return rt::Event::Left;
    case control::Event::Right:return rt::Event::Right;
    case control::Event::Rotate:return rt::Event::Rotate;
    case control::Event::SoftDrop:return rt::Event::SoftDrop;
    default:return rt::Event::None;
  }
}
void handleControl(uint32_t now,bool upperEdge,bool lowerEdge,bool upperDown,bool lowerDown) {
  rt::GameChoice choice{}; catalog.get(selection,choice);
  const auto profile=choice.controls;
  if(!controls.menuOpen()&&profile==rt::ControlProfile::Rhythm) {
    const bool paused=controls.gameplayPaused();
    if(paused) controls.update(now,upperEdge,lowerEdge,upperDown,lowerDown);
    const uint8_t held=(upperDown?rt::UpperHeld:0)|(lowerDown?rt::LowerHeld:0);
    uint8_t mask=0;
    if(rhythmButtons.update(held,!paused&&int32_t(now-guardUntil)>=0,mask)) {
      if(!launcher.input(rt::Event::Buttons,mask)||!launcher.saveRecord()) errorScreen("Game input failed");
    }
    return;
  }
  const auto event=controls.update(now,upperEdge,lowerEdge,upperDown,lowerDown,
    profile==rt::ControlProfile::Tetris,profile==rt::ControlProfile::Shooter,profile==rt::ControlProfile::Racing);
  switch(event) {
    case control::Event::Next:
      cursor=uint8_t((cursor+1)%(catalog.count()+1)); drawMenu(); return;
    case control::Event::Select:
      if(cursor==catalog.count()) { requestPortal(); return; }
      if(loadChoice(cursor,true)) {
        const uint32_t started=millis(); guardUntil=started+cfg::InputGuardMs;
        idle.activity(started); clockReset(started); drawFrame();
      }
      return;
    default:break;
  }
  const auto action=gameEvent(event);
  if(action!=rt::Event::None&&int32_t(now-guardUntil)>=0) {
    const uint8_t held=(upperDown?rt::UpperHeld:0)|(lowerDown?rt::LowerHeld:0);
    if(!launcher.input(action,held)||!launcher.saveRecord()) errorScreen("Game input failed");
  }
}
void report(uint32_t now) {
  if(uint32_t(now-reportedAt)<5000) return;
  rt::Snapshot snapshot{};
  if(launcher.active()&&!launcher.snapshot(snapshot)) { errorScreen("Game state failed"); return; }
  Serial.printf("Lua FPS=%lu heap=%lu min=%lu largest=%u VM=%u peak=%u stackHWM=%u score=%lu\n",
    static_cast<unsigned long>(frames/5),static_cast<unsigned long>(ESP.getFreeHeap()),
    static_cast<unsigned long>(ESP.getMinFreeHeap()),unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT|MALLOC_CAP_INTERNAL)),
    unsigned(runtime.memory().used()),unsigned(runtime.memory().peak()),unsigned(uxTaskGetStackHighWaterMark(nullptr)),static_cast<unsigned long>(snapshot.score));
  frames=0; reportedAt=now;
}
}

void setup() {
  Serial.begin(115200); delay(30);
  const bool woke=esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_EXT0;
  if(woke) rtc_gpio_deinit(static_cast<gpio_num_t>(cfg::PinUpper));
  batteryMonitor.begin();
  pinMode(cfg::PinUpper,cfg::PinUpper==0?INPUT_PULLUP:INPUT);
  pinMode(cfg::PinLower,cfg::PinLower==0?INPUT_PULLUP:INPUT);
  topButton.begin(digitalRead(cfg::PinUpper)==LOW,millis());
  bottomButton.begin(digitalRead(cfg::PinLower)==LOW,millis());
  pinMode(cfg::PinBL,OUTPUT); digitalWrite(cfg::PinBL,LOW);
  display.init(); display.invertDisplay(true); allocateFrame(false);
  display.fillScreen(TFT_BLACK); digitalWrite(cfg::PinBL,HIGH);
  if(!store.begin()) Serial.println(store.error());
  launcher.begin();
  selection=woke?restoredSelection():DefaultSelection; cursor=selection;
  controls.begin(!woke,woke);
  batteryMonitor.update(millis());
  if(woke&&!loadChoice(selection,false)) { controls.begin(true,true); }
  if(screen==Screen::Normal) drawFrame();
  const uint32_t now=millis();
  idle.begin(now); guardUntil=now+cfg::InputGuardMs; reportedAt=now; clockReset(now);
  Serial.println("BLOCKY ARCADE / LUA - TCG point tracker + local Wi-Fi packages; no Bluetooth");
}
void loop() {
  uint32_t now=millis();
  launcher.retryScores(now);
  topButton.poll(digitalRead(cfg::PinUpper)==LOW,now,cfg::DebounceMs);
  bottomButton.poll(digitalRead(cfg::PinLower)==LOW,now,cfg::DebounceMs);
  const bool upperEdge=topButton.press(),lowerEdge=bottomButton.press();
  const bool upperDown=topButton.down(),lowerDown=bottomButton.down();
  if(screen!=Screen::Normal) { modalLoop(now,upperEdge,lowerEdge,upperDown,lowerDown); return; }

  // No screensaver stage: games run uninterrupted until deep sleep is due.
  if(upperEdge||lowerEdge||upperDown||lowerDown) idle.activity(now);
  handleControl(now,upperEdge,lowerEdge,upperDown,lowerDown);
  if(screen!=Screen::Normal) return;

  now=millis();
  if(idle.update(now)==power::Phase::DeepSleepDue) deepSleep();
  batteryMonitor.update(now);
  if(controls.gameplayPaused()) {
    lastTick=micros(); accumulator=0;
    if(uint32_t(now-lastFrame)>=100) { lastFrame=now; drawFrame(); }
    delay(1); return;
  }
  const uint32_t stamp=micros();
  float dt=float(uint32_t(stamp-lastTick))*.000001f; lastTick=stamp;
  if(dt>.1f) dt=.1f;
  accumulator+=dt;
  unsigned updates=0;
  while(accumulator>=cfg::Step&&updates<6) {
    if(!launcher.tick()) { errorScreen("Game update failed"); return; }
    accumulator-=cfg::Step; ++updates;
  }
  if(updates==6) accumulator=0;
  if(updates&&!launcher.saveRecord()) { errorScreen("Record update failed"); return; }
  if(uint32_t(now-lastFrame)>=cfg::FrameMs) { lastFrame=now; drawFrame(); ++frames; }
  if(screen==Screen::Normal) report(now);
  delay(1);
}
#endif
