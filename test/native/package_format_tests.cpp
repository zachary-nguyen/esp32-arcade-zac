#include "runtime/PackageFormat.h"
#include <cassert>
#include <iostream>
#include <cstring>
using namespace arcade::runtime;
namespace p=package;
int main() {
  uint8_t header[p::HeaderBytes]{};
  std::memcpy(header,p::Magic,8);
  header[8]=ApiVersion; header[10]=1; header[14]=10; header[18]=1;
  std::memcpy(header+19,"test-game",9);
  auto* w=header+p::WorldsOffset;
  std::memcpy(w,"first",5); std::memcpy(w+16,"First world",11);
  p::Manifest m{};
  auto valid=[&]{return p::decode(header,sizeof(header),sizeof(header)+10,m);};
  assert(valid()&&m.version==1&&m.count==1&&m.sourceBytes==10);
  assert(std::strcmp(m.id,"test-game")==0&&std::strcmp(m.worlds[0].title,"First world")==0);
  assert(!p::decode(header,sizeof(header)-1,sizeof(header)+10,m));
  assert(!p::decode(header,sizeof(header),sizeof(header)+9,m));
  header[0]='X'; assert(!valid()); header[0]='A';
  header[8]=2; assert(!valid()); header[8]=1;
  header[10]=0; assert(!valid()); header[10]=1;
  header[18]=0; assert(!valid()); header[18]=5; assert(!valid()); header[18]=1;
  w[42]=2; assert(!valid()); w[42]=0;
  w[43]=4; assert(valid()&&m.worlds[0].controls==ControlProfile::Rhythm);
  w[43]=5; assert(!valid()); w[43]=0;
  w[16]=10; assert(!valid()); w[16]='F';
  header[19]='/'; assert(!valid()); header[19]='t';
  header[32]='x'; assert(!valid()); header[32]=0;
  w[p::WorldBytes]=1; assert(!valid()); w[p::WorldBytes]=0;
  header[18]=2; std::memcpy(w+p::WorldBytes,w,p::WorldBytes); assert(!valid());
  w[p::WorldBytes]='s'; assert(valid()&&m.count==2);
  std::memset(header+19,0,14); std::memcpy(header+19,"tcg_tracker",11); assert(!valid());
  // Former built-ins are freed IDs now: an upload may claim brick_blaster.
  std::memset(header+19,0,14); std::memcpy(header+19,"brick_blaster",13); assert(valid()&&!p::reserved(m.id));
  std::memset(header+19,0,14); std::memcpy(header+19,"tcg_tracker",11);
  assert(p::decode(header,sizeof(header),sizeof(header)+10,m,true)&&p::reserved(m.id));
  std::cout<<"PASS package envelope: bounds, IDs, reserved names, variants, duplicate worlds, exact sizes\n";
}
