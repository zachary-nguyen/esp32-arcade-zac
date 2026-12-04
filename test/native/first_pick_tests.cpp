// First-pick duels: run the exact shipped source bytes through the
// production Lua runtime and the vendored interpreter. Covers every
// world's ready/start/tick/render/result/replay lifecycle, chord
// immunity, session export round-trip, incompatible-session rejection,
// Hold'em winner/score consistency, and a 120-seed fairness sweep per
// world with balanced win counts.
#include "runtime/LuaGameRuntime.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
using namespace arcade::runtime;

namespace {
class FileSource final : public ISource {
public:
  explicit FileSource(const char* path) {
    std::ifstream file(path,std::ios::binary);
    assert(file);
    data_={std::istreambuf_iterator<char>(file),std::istreambuf_iterator<char>()};
    assert(!data_.empty()&&data_.size()<=32768);
  }
  Result read(uint8_t* out,size_t capacity,size_t& count) override {
    count=std::min(capacity,data_.size()-position_);
    if(count) { std::memcpy(out,data_.data()+position_,count); position_+=count; }
    return Result::Ok;
  }
private:
  std::vector<uint8_t> data_;
  size_t position_=0;
};
struct Graphics final : IGraphics {
  unsigned draws=0;
  bool batteryAvailable=false;
  uint8_t batteryPercent=0;
  void battery(bool& available,uint8_t& percent) const override {
    available=batteryAvailable; percent=batteryPercent;
  }
  Result clear(Color) override { ++draws; return Result::Ok; }
  Result fillRect(Rect,Color) override { ++draws; return Result::Ok; }
  Result drawRect(Rect,Color) override { ++draws; return Result::Ok; }
  Result line(int16_t,int16_t,int16_t,int16_t,Color) override { ++draws; return Result::Ok; }
  Result circle(int16_t,int16_t,int16_t,Color,bool) override { ++draws; return Result::Ok; }
  Result pixel(int16_t,int16_t,Color) override { ++draws; return Result::Ok; }
  Result text(int16_t,int16_t,uint8_t,uint8_t,Color,Color,const char*,size_t) override { ++draws; return Result::Ok; }
};
StartContext makeContext(const char* world,uint32_t seed,Session previous={}) {
  StartContext ctx{};
  std::strcpy(ctx.world.id,world);
  ctx.world.variant=0;
  ctx.world.orientation=Orientation::Landscape;
  ctx.world.controls=ControlProfile::Tetris;
  ctx.seed=seed;
  ctx.best=77;
  ctx.previous=previous;
  return ctx;
}
// Tick until the duel reaches its result (nonempty session export).
bool runDuel(LuaGameRuntime& vm,Graphics& g,int cap=4000) {
  for(int t=0;t<cap;++t) {
    if(vm.tick()!=Result::Ok) return false;
    if(t%120==0) { g.draws=0; if(vm.render(g)!=Result::Ok||g.draws==0) return false; }
    Session s{};
    if(vm.exportSession(s)==Result::Ok&&s.size>0) return true;
  }
  return false;
}
uint32_t le32(const Session& s,uint16_t off) {
  return uint32_t(s.bytes[off])|(uint32_t(s.bytes[off+1])<<8)|
    (uint32_t(s.bytes[off+2])<<16)|(uint32_t(s.bytes[off+3])<<24);
}
}

int main(int argc,char** argv) {
  assert(argc==2);
  const char* worlds[]{"high_card","coin_clash","hot_potato","holdem"};
  Graphics g;
  LuaGameRuntime vm(80*1024);
  size_t peak=0;

  for(int w=0;w<4;++w) {
    FileSource source(argv[1]);
    assert(vm.load(source)==Result::Ok);
    assert(vm.initialize(makeContext(worlds[w],99))==Result::Ok);
    Snapshot snap{};
    assert(vm.snapshot(snap)==Result::Ok&&snap.state==State::Ready&&snap.best==77);
    // Chords never matter: Rotate and SoftDrop must not disturb the ready card.
    assert(vm.input(Event::Rotate,UpperHeld|LowerHeld)==Result::Ok);
    assert(vm.input(Event::SoftDrop,UpperHeld|LowerHeld)==Result::Ok);
    assert(vm.snapshot(snap)==Result::Ok&&snap.state==State::Ready);
    // Either single button also starts (left player's button here).
    assert(vm.input(Event::Left,UpperHeld)==Result::Ok);
    assert(vm.snapshot(snap)==Result::Ok&&snap.state==State::Playing);
    // Render twice without ticks: no state or session drift.
    Session before{}; assert(vm.exportSession(before)==Result::Ok&&before.size==0);
    g.draws=0; assert(vm.render(g)==Result::Ok&&g.draws>0);
    assert(vm.render(g)==Result::Ok);
    assert(vm.snapshot(snap)==Result::Ok&&snap.state==State::Playing);
    Session after{}; assert(vm.exportSession(after)==Result::Ok&&after.size==0);
    // Run the duel to its result banner.
    assert(runDuel(vm,g));
    Session result{};
    assert(vm.exportSession(result)==Result::Ok);
    assert(result.size==(w==3?10u:2u));
    assert(result.bytes[0]==uint8_t(w+1)&&(result.bytes[1]==1||result.bytes[1]==2));
    if(w==3) {
      // Hold'em: the winner's packed score must strictly exceed the loser's,
      // and both scores must be legal category+rank encodings.
      const uint32_t blue=le32(result,2),red=le32(result,6);
      assert(blue<(1u<<24)&&red<(1u<<24));
      assert((blue>>20)<=8&&(red>>20)<=8);
      if(result.bytes[1]==1) assert(blue>red); else assert(red>blue);
    }
    Record record{};
    assert(vm.takeRecord(record)==Result::Ok&&!record.dirty);
    // Rematch from the result screen replays cleanly.
    assert(vm.input(Event::Right,LowerHeld)==Result::Ok);
    assert(runDuel(vm,g));
    assert(vm.exportSession(result)==Result::Ok&&result.bytes[1]>=1&&result.bytes[1]<=2);
    peak=std::max(peak,vm.memory().peak());
    vm.unload(); assert(vm.memory().used()==0);
    std::printf("PASS %s: lifecycle, chords, result session%s\n",worlds[w],
      w==3?", Hold'em score consistency":"");
  }

  // Session round-trip: a Hold'em result exports, reloads, and an
  // incompatible one-byte session is rejected instead of loading garbage.
  {
    FileSource source(argv[1]);
    assert(vm.load(source)==Result::Ok);
    assert(vm.initialize(makeContext("holdem",7))==Result::Ok);
    assert(vm.input(Event::Action,0)==Result::Ok);
    assert(runDuel(vm,g));
    Session exported{}; assert(vm.exportSession(exported)==Result::Ok&&exported.size==10);
    vm.unload(); assert(vm.memory().used()==0);
    FileSource again(argv[1]);
    assert(vm.load(again)==Result::Ok);
    assert(vm.initialize(makeContext("holdem",8,exported))==Result::Ok);
    Session junk{}; junk.bytes[0]='x'; junk.size=1;
    vm.unload();
    FileSource third(argv[1]);
    assert(vm.load(third)==Result::Ok);
    assert(vm.initialize(makeContext("high_card",9,junk))!=Result::Ok);
    vm.unload();
    FileSource fourth(argv[1]);
    assert(vm.load(fourth)==Result::Ok);
    assert(vm.initialize(makeContext("high_card",10))==Result::Ok);
    peak=std::max(peak,vm.memory().peak());
    vm.unload(); assert(vm.memory().used()==0);
    std::cout<<"PASS session: Hold'em export round-trip, incompatible session rejected\n";
  }

  // Fairness sweep: 120 fixed seeds per world; wins must stay balanced.
  // The loser/winner is decided by the first RNG draws of each duel, so
  // this is a deterministic check, not a flaky statistical one.
  for(int w=0;w<4;++w) {
    int blueWins=0;
    for(uint32_t seed=1;seed<=120;++seed) {
      FileSource source(argv[1]);
      assert(vm.load(source)==Result::Ok);
      assert(vm.initialize(makeContext(worlds[w],seed))==Result::Ok);
      assert(vm.input(Event::Action,0)==Result::Ok);
      assert(runDuel(vm,g));
      Session result{};
      assert(vm.exportSession(result)==Result::Ok&&result.size==(w==3?10u:2u));
      assert(result.bytes[0]==uint8_t(w+1));
      if(result.bytes[1]==1) ++blueWins;
      else assert(result.bytes[1]==2);
      vm.unload();
    }
    // 120 fair trials: mean 60, four-sigma band 38..82.
    assert(blueWins>=38&&blueWins<=82);
    std::printf("PASS %s fairness: %d/120 blue wins\n",worlds[w],blueWins);
    peak=std::max(peak,vm.memory().peak());
  }
  assert(vm.memory().used()==0);

  std::printf("PASS first_pick, VM peak %zu bytes\n",peak);
  return 0;
}
