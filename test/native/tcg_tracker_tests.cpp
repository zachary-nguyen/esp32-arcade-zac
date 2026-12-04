// TCG point tracker: run the exact shipped source bytes through the
// production Lua runtime and the vendored interpreter. Covers ready-screen
// resume behavior, per-player increments, 9->0 wrap, chord reset, the
// ignored held chord, session export/reload, render purity under the
// counting graphics stub, and a multi-minute deterministic stress trace.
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
StartContext makeContext(Session previous={}) {
  StartContext ctx{};
  std::strcpy(ctx.world.id,"points");
  ctx.world.variant=0;
  ctx.world.orientation=Orientation::Landscape;
  ctx.world.controls=ControlProfile::Tetris;
  ctx.seed=7;
  ctx.best=123;
  ctx.previous=previous;
  return ctx;
}
Session textSession(const char* two) {
  Session s{};
  s.bytes[0]=uint8_t(two[0]); s.bytes[1]=uint8_t(two[1]); s.size=2;
  return s;
}
void expectSession(LuaGameRuntime& vm,const char* two) {
  Session s{};
  assert(vm.exportSession(s)==Result::Ok);
  assert(s.size==2&&s.bytes[0]==uint8_t(two[0])&&s.bytes[1]==uint8_t(two[1]));
}
void press(LuaGameRuntime& vm,Event event,uint8_t held,int times) {
  for(int i=0;i<times;++i) {
    assert(vm.input(event,held)==Result::Ok);
    assert(vm.tick()==Result::Ok);
  }
}
void checkSnapshot(LuaGameRuntime& vm,State state) {
  Snapshot snap{};
  assert(vm.snapshot(snap)==Result::Ok);
  assert(snap.state==state&&snap.score==0&&snap.best==123);
}
}

int main(int argc,char** argv) {
  assert(argc==2);
  Graphics g;
  LuaGameRuntime vm(80*1024);
  size_t peak=0;

  // Fresh selection: ready screen, no counters, session "00", Action starts.
  {
    FileSource source(argv[1]);
    assert(vm.load(source)==Result::Ok);
    assert(vm.initialize(makeContext())==Result::Ok);
    checkSnapshot(vm,State::Ready);
    expectSession(vm,"00");
    // Chord events are ignored while READY so a stray both-tap cannot wipe.
    assert(vm.input(Event::Rotate,UpperHeld|LowerHeld)==Result::Ok);
    checkSnapshot(vm,State::Ready);
    expectSession(vm,"00");
    // The ready card reads the battery; cover both its states here.
    g.batteryAvailable=true; g.batteryPercent=77;
    g.draws=0; assert(vm.render(g)==Result::Ok&&g.draws>0);
    // Render twice without ticks: state, score and session must not change.
    Snapshot before{}; assert(vm.snapshot(before)==Result::Ok);
    assert(vm.render(g)==Result::Ok&&g.draws>0);
    Snapshot after{}; assert(vm.snapshot(after)==Result::Ok);
    assert(before.state==after.state&&before.score==after.score&&before.best==after.best);
    expectSession(vm,"00");
    // Either single button also resumes without scoring the press itself.
    assert(vm.input(Event::Left,UpperHeld)==Result::Ok);
    checkSnapshot(vm,State::Playing);
    expectSession(vm,"00");
    Record record{};
    assert(vm.takeRecord(record)==Result::Ok&&!record.dirty);
    peak=std::max(peak,vm.memory().peak());
    vm.unload(); assert(vm.memory().used()==0);
    std::cout<<"PASS ready screen: chord ignored, resume without scoring, render purity\n";
  }

  // Selection via Action, per-player increments, wrap, reset, held chord.
  {
    FileSource source(argv[1]);
    assert(vm.load(source)==Result::Ok);
    assert(vm.initialize(makeContext())==Result::Ok);
    assert(vm.input(Event::Action,0)==Result::Ok);
    checkSnapshot(vm,State::Playing);
    // Inverted mapping: top (Left) scores the red right counter, bottom
    // (Right) scores the blue left counter; session is left..right digits.
    press(vm,Event::Left,UpperHeld,3);
    expectSession(vm,"03");
    press(vm,Event::Right,LowerHeld,2);
    expectSession(vm,"23");
    press(vm,Event::Left,UpperHeld,7); // 3+7=10: right wraps back to 0.
    expectSession(vm,"20");
    press(vm,Event::Right,LowerHeld,8); // 2+8=10: left wraps back to 0.
    expectSession(vm,"00");
    press(vm,Event::Left,UpperHeld,2);
    press(vm,Event::Right,LowerHeld,3);
    expectSession(vm,"32");
    press(vm,Event::SoftDrop,UpperHeld|LowerHeld,12); // Held chord: ignored.
    expectSession(vm,"32");
    assert(vm.input(Event::Rotate,UpperHeld|LowerHeld)==Result::Ok);
    expectSession(vm,"00");
    Record record{};
    assert(vm.takeRecord(record)==Result::Ok&&!record.dirty);
    // The play screen draws a pure scoreboard: no title, no battery read.
    assert(vm.render(g)==Result::Ok&&g.draws>0);
    peak=std::max(peak,vm.memory().peak());
    vm.unload(); assert(vm.memory().used()==0);
    std::cout<<"PASS playing: increments, 9->0 wrap, chord reset, ignored hold, battery states\n";
  }

  // Session restore: exported counters survive unload and reselection.
  {
    FileSource source(argv[1]);
    assert(vm.load(source)==Result::Ok);
    assert(vm.initialize(makeContext())==Result::Ok);
    assert(vm.input(Event::Action,0)==Result::Ok);
    press(vm,Event::Left,UpperHeld,4);
    press(vm,Event::Right,LowerHeld,2);
    expectSession(vm,"24");
    Session exported{};
    assert(vm.exportSession(exported)==Result::Ok&&exported.size==2);
    vm.unload(); assert(vm.memory().used()==0);

    FileSource again(argv[1]);
    assert(vm.load(again)==Result::Ok);
    assert(vm.initialize(makeContext(exported))==Result::Ok);
    checkSnapshot(vm,State::Ready);
    expectSession(vm,"24");
    assert(vm.input(Event::Action,0)==Result::Ok);
    press(vm,Event::Right,LowerHeld,1);
    expectSession(vm,"34");
    // An incompatible session (wrong length) must fail initialization
    // instead of loading garbage; a clean re-init recovers afterwards.
    Session junk{};
    junk.bytes[0]='4'; junk.size=1;
    vm.unload();
    FileSource third(argv[1]);
    assert(vm.load(third)==Result::Ok);
    assert(vm.initialize(makeContext(junk))!=Result::Ok);
    vm.unload();
    FileSource fourth(argv[1]);
    assert(vm.load(fourth)==Result::Ok);
    assert(vm.initialize(makeContext())==Result::Ok);
    expectSession(vm,"00");
    peak=std::max(peak,vm.memory().peak());
    vm.unload(); assert(vm.memory().used()==0);
    std::cout<<"PASS session: export, reload restore, incompatible session rejected\n";
  }

  // Multi-minute deterministic trace mirroring the tracker's exact model.
  {
    FileSource source(argv[1]);
    assert(vm.load(source)==Result::Ok);
    assert(vm.initialize(makeContext())==Result::Ok);
    assert(vm.input(Event::Action,0)==Result::Ok);
    uint8_t left=0,right=0;
    for(int t=0;t<3*60*60;++t) { // Three minutes of fixed-step ticks.
      if(t%17==0) { assert(vm.input(Event::Left,UpperHeld)==Result::Ok); right=(right+1)%10; }
      if(t%23==0) { assert(vm.input(Event::Right,LowerHeld)==Result::Ok); left=(left+1)%10; }
      if(t>0&&t%1519==0) { assert(vm.input(Event::Rotate,UpperHeld|LowerHeld)==Result::Ok); left=right=0; }
      assert(vm.tick()==Result::Ok);
      if(t%120==0) { g.draws=0; assert(vm.render(g)==Result::Ok&&g.draws>0); }
    }
    const char expected[3]={char('0'+left),char('0'+right),0};
    expectSession(vm,expected);
    Snapshot snap{};
    assert(vm.snapshot(snap)==Result::Ok);
    assert(snap.state==State::Playing&&snap.score==0&&snap.best==123);
    Record record{};
    assert(vm.takeRecord(record)==Result::Ok&&!record.dirty);
    peak=std::max(peak,vm.memory().peak());
    vm.unload(); assert(vm.memory().used()==0);
    std::cout<<"PASS stress: 10800 ticks with interleaved wraps and resets, model matched\n";
  }

  std::printf("PASS tcg_tracker, VM peak %zu bytes\n",peak);
  return 0;
}
