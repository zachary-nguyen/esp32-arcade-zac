#ifdef ARCADE_LUA_ARCADE
#include "runtime/GameLauncher.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <algorithm>
#include <cstring>
#include <cstdio>
namespace arcade::runtime {
namespace {
class MemorySource final : public ISource {
public:
  MemorySource(const uint8_t* data,size_t size):data_(data),remaining_(size){}
  Result read(uint8_t* out,size_t capacity,size_t& count) override {
    count=std::min(remaining_,capacity);
    if(count) { std::memcpy(out,data_,count); data_+=count; remaining_-=count; }
    return Result::Ok;
  }
private:
  const uint8_t* data_;
  size_t remaining_;
};
void scoreNamespace(const GameChoice& choice,char (&name)[16]) {
  if(choice.legacyScores) std::strcpy(name,"blockyarcade");
  else snprintf(name,sizeof(name),"u_%s",choice.packageId);
}
bool writeScore(const char* name,const char* key,uint32_t value) {
  Preferences prefs;
  if(!prefs.begin(name,false)) return false;
  const bool ok=prefs.getUInt(key,0)>=value||prefs.putUInt(key,value)==sizeof(uint32_t);
  prefs.end(); return ok;
}
}
void GameLauncher::begin() {
  // No legacy-score built-ins ship anymore; seed priming is unnecessary.
}
Session& GameLauncher::session() {
  return choice_.isBuiltin()?builtins_[choice_.builtin]:users_[choice_.slot];
}
void GameLauncher::resetUserSessions() {
  for(auto& item:users_) item=Session{};
}
uint32_t GameLauncher::readBest() {
  char name[16]; scoreNamespace(choice_,name);
  Preferences prefs;
  uint32_t stored=0;
  if(prefs.begin(name,true)) { stored=prefs.getUInt(choice_.scoreKey,0); prefs.end(); }
  return std::max(stored,pending_.best(name,choice_.scoreKey));
}
void GameLauncher::close() {
  active_=false; runtime_.unload();
}
bool GameLauncher::check(Result result) {
  if(result==Result::Ok) return true;
  error_=result;
  Serial.printf("Lua error=%u game=%s VM peak=%u heap=%lu\n",unsigned(result),
    choice_.title?choice_.title:"unknown",unsigned(runtime_.memory().peak()),
    static_cast<unsigned long>(ESP.getFreeHeap()));
  close(); return false;
}
bool GameLauncher::load(const GameChoice& choice) {
  // The caller stops before allocating the next framebuffer.
  if(active_) { error_=Result::InvalidState; return false; }
  choice_=choice; error_=Result::Ok;
  if(!choice.worldId||!choice.packageId||!choice.scoreKey||
     (choice.isBuiltin()?choice.builtin>=GameCatalog::BuiltinPackages:choice.slot>=PackageStore::Slots)) return check(Result::InvalidArgument);
  best_=readBest();
  Result loaded=Result::IoError;
  if(choice.isBuiltin()) {
    const uintptr_t first=reinterpret_cast<uintptr_t>(choice.start),last=reinterpret_cast<uintptr_t>(choice.end);
    if(last>first) {
      MemorySource source(choice.start,size_t(last-first));
      loaded=runtime_.load(source);
    }
  } else {
    auto file=store_.openSource(choice.slot);
    if(file) {
      FileSource source(file,store_.entry(choice.slot).manifest.sourceBytes);
      loaded=runtime_.load(source);
      file.close();
    }
  }
  if(!check(loaded)) return false;
  StartContext context{};
  if(std::strlen(choice.worldId)>MaxWorldId) return check(Result::InvalidArgument);
  std::strcpy(context.world.id,choice.worldId);
  context.world.variant=choice.variant;
  context.world.orientation=choice.orientation; context.world.controls=choice.controls;
  context.best=best_; context.previous=session();
  context.seed=choice.legacyScores?seeds_[choice.builtin]:esp_random();
  // The native cold boot called ready() once for each game before selection.
  // Lazy priming reproduces that RNG/bag consumption without simultaneous live VMs.
  if(choice.legacyScores&&context.previous.size==0) {
    if(!check(runtime_.initialize(context))||!check(runtime_.exportSession(context.previous))) return false;
  }
  if(!check(runtime_.initialize(context))) return false;
  active_=true;
  Serial.printf("Lua loaded %s VM=%u peak=%u heap=%lu\n",choice.title,unsigned(runtime_.memory().used()),
    unsigned(runtime_.memory().peak()),static_cast<unsigned long>(ESP.getFreeHeap()));
  return true;
}
void GameLauncher::stop() {
  if(active_&&saveRecord()) {
    Session next{};
    if(runtime_.exportSession(next)==Result::Ok) session()=next;
    char name[16]; scoreNamespace(choice_,name);
    if(!pending_.flush(name,choice_.scoreKey,writeScore)) Serial.println("Score write pending");
  }
  close();
}
bool GameLauncher::input(Event event,uint8_t held) { return active_&&check(runtime_.input(event,held)); }
bool GameLauncher::tick() { return active_&&check(runtime_.tick()); }
bool GameLauncher::render(IGraphics& graphics) { return active_&&check(runtime_.render(graphics)); }
bool GameLauncher::snapshot(Snapshot& out) { return active_&&check(runtime_.snapshot(out)); }
bool GameLauncher::saveRecord() {
  if(!active_) return true;
  Record record{};
  if(!check(runtime_.takeRecord(record))) return false;
  if(!record.dirty||record.best<=best_) return true;
  char name[16]; scoreNamespace(choice_,name);
  if(!pending_.remember(name,choice_.scoreKey,record.best)) {
    Serial.println("Score retry buffer full");
    return check(Result::IoError);
  }
  best_=record.best;
  return true;
}
void GameLauncher::retryScores(uint32_t now) {
  if(uint32_t(now-lastScoreRetry_)<1000) return;
  lastScoreRetry_=now;
  if(!pending_.flushOne(writeScore)) Serial.println("Score write pending");
}
void GameLauncher::flushScoresBeforeSleep() {
  if(!pending_.flushAll(writeScore)) Serial.println("Unpersisted scores may be lost during deep sleep");
}
}
#endif
