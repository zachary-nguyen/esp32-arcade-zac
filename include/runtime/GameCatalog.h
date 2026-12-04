#pragma once
#ifdef ARCADE_LUA_ARCADE
#include "InstallContracts.h"
namespace arcade::runtime {
struct GameChoice {
  const char* packageId=nullptr;
  const char* title=nullptr;
  const char* scoreKey=nullptr;
  const char* worldId=nullptr;
  uint8_t variant=0;
  Orientation orientation=Orientation::Landscape;
  ControlProfile controls=ControlProfile::ActionOnly;
  uint8_t icon=255;
  uint16_t accent=0x67DB;
  uint8_t builtin=255,slot=255;
  const uint8_t* start=nullptr;
  const uint8_t* end=nullptr;
  bool legacyScores=false;
  bool isBuiltin() const { return builtin!=255; }
};
class GameCatalog {
public:
  static constexpr uint8_t BuiltinWorlds=5, BuiltinPackages=2;
  explicit GameCatalog(const IInstalledCatalog& store):store_(store){}
  uint8_t count() const;
  bool get(uint8_t index,GameChoice& choice) const;
  uint8_t find(const char* packageId,const char* worldId) const;
private:
  const IInstalledCatalog& store_;
};
}
#endif
