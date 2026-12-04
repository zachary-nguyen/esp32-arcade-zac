#include "runtime/GameCatalog.h"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace arcade::runtime;
class EmptyCatalog final : public IInstalledCatalog {
  PackageEntry empty_{};
public:
  bool mounted() const override { return true; }
  size_t freeBytes() const override { return 0; }
  const PackageEntry& entry(uint8_t) const override { return empty_; }
};
int main() {
  EmptyCatalog empty;
  GameCatalog catalog(empty);
  const char* titles[]={"TCG TRACKER"};
  const char* keys[]={"points"};
  const char* ids[]={"points"};
  const char* packages[]={"tcg_tracker"};
  const uint8_t groups[]={0};
  const uint8_t icons[]={6};
  const uint32_t colors[]={0x57CFF7};
  const ControlProfile profiles[]={ControlProfile::Tetris};
  assert(catalog.count()==1&&GameCatalog::BuiltinPackages==1);
  for(uint8_t i=0;i<catalog.count();++i) {
    GameChoice c{};
    assert(catalog.get(i,c)&&c.isBuiltin()&&c.builtin==groups[i]&&c.icon==icons[i]);
    assert(std::strcmp(c.title,titles[i])==0&&std::strcmp(c.scoreKey,keys[i])==0);
    assert(std::strcmp(c.worldId,ids[i])==0&&std::strcmp(c.packageId,packages[i])==0);
    assert(c.variant==0);
    assert(c.orientation==Orientation::Landscape);
    assert(c.controls==profiles[i]);
    assert(c.legacyScores==false);
    assert(package::reserved(c.packageId));
    const auto color=colors[i];
    assert(c.accent==uint16_t((((color>>19)&31)<<11)|(((color>>10)&63)<<5)|((color>>3)&31)));
    assert(c.start&&c.end>c.start&&c.end-c.start<=32768);
    assert(catalog.find(c.packageId,c.worldId)==i);
  }
  std::cout<<"PASS generated built-in metadata retains the TCG Tracker menu entry\n";
}
