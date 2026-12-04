// Smoke-test the exact source bytes that ship in firmware, not copies.
#include "runtime/GameCatalog.h"
#include "runtime/LuaGameRuntime.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace arcade::runtime;
namespace {
class EmptyCatalog final : public IInstalledCatalog {
  PackageEntry empty_{};
public:
  bool mounted() const override { return true; }
  size_t freeBytes() const override { return 0; }
  const PackageEntry& entry(uint8_t) const override { return empty_; }
};
struct Source final : ISource {
  const uint8_t* data; size_t left;
  explicit Source(const GameChoice& c):data(c.start),left(size_t(c.end-c.start)){}
  Result read(uint8_t* out,size_t capacity,size_t& count) override {
    count=std::min(capacity,left);std::memcpy(out,data,count);data+=count;left-=count;return Result::Ok;
  }
};
struct Graphics final : IGraphics {
  unsigned draws=0;
  Result clear(Color) override { ++draws;return Result::Ok; }
  Result fillRect(Rect,Color) override { ++draws;return Result::Ok; }
  Result drawRect(Rect,Color) override { ++draws;return Result::Ok; }
  Result line(int16_t,int16_t,int16_t,int16_t,Color) override { ++draws;return Result::Ok; }
  Result circle(int16_t,int16_t,int16_t,Color,bool) override { ++draws;return Result::Ok; }
  Result pixel(int16_t,int16_t,Color) override { ++draws;return Result::Ok; }
  Result text(int16_t,int16_t,uint8_t,uint8_t,Color,Color,const char*,size_t) override { ++draws;return Result::Ok; }
};
void checkRender(LuaGameRuntime& vm,Graphics& g) {
  Snapshot a{},b{}; Session before{},after{};
  assert(vm.snapshot(a)==Result::Ok);
  assert(vm.exportSession(before)==Result::Ok);
  g.draws=0;assert(vm.render(g)==Result::Ok&&g.draws>0);
  assert(vm.snapshot(b)==Result::Ok&&a.state==b.state&&a.score==b.score&&a.best==b.best);
  assert(vm.exportSession(after)==Result::Ok&&before.size==after.size);
  assert(std::memcmp(before.bytes,after.bytes,before.size)==0);
}
}
int main() {
  EmptyCatalog empty;GameCatalog catalog(empty);LuaGameRuntime vm(80*1024);Graphics g;
  for(uint8_t i=0;i<GameCatalog::BuiltinWorlds;++i) {
    GameChoice c{};assert(catalog.get(i,c)&&c.isBuiltin());
    std::printf("Testing built-in %s / %s\n",c.packageId,c.worldId);std::fflush(stdout);
    Source source(c);assert(vm.load(source)==Result::Ok);
    StartContext ctx{};std::strcpy(ctx.world.id,c.worldId);ctx.world.variant=c.variant;
    ctx.world.orientation=c.orientation;ctx.world.controls=c.controls;ctx.best=123;ctx.seed=42;
    assert(vm.initialize(ctx)==Result::Ok);checkRender(vm,g);
    assert(vm.input(Event::Action,0)==Result::Ok);
    for(int t=0;t<3600;++t) {
      if(t%60==0) {
        if(c.controls==ControlProfile::Rhythm) {
          assert(vm.input(Event::Buttons,1)==Result::Ok);
          assert(vm.input(Event::Buttons,0)==Result::Ok);
          assert(vm.input(Event::Buttons,2)==Result::Ok);
          assert(vm.input(Event::Buttons,0)==Result::Ok);
        } else {
          assert(vm.input(Event::Left,1)==Result::Ok);
          assert(vm.input(Event::Right,2)==Result::Ok);
        }
      }
      assert(vm.tick()==Result::Ok);
      if(t%120==0)checkRender(vm,g);
      Record rec{};assert(vm.takeRecord(rec)==Result::Ok);
      if(rec.dirty) { Record consumed{};assert(vm.takeRecord(consumed)==Result::Ok&&!consumed.dirty); }
    }
    Snapshot final{};assert(vm.snapshot(final)==Result::Ok&&final.best>=ctx.best);
    std::printf("PASS %s / %s, VM peak %zu bytes\n",c.packageId,c.worldId,vm.memory().peak());
    vm.unload();assert(vm.memory().used()==0);
  }
}
