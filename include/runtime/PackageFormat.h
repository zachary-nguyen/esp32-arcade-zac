#pragma once
#include "GameRuntime.h"
#include <cstring>

namespace arcade::runtime::package {
// Fixed little-endian envelope. The digest covers every byte except its own
// 32-byte field. No ZIP decompression, JSON parser, paths or native payloads.
inline constexpr size_t MaxPackageId=13, MaxUserWorldId=15, MaxTitle=24, MaxWorlds=4;
inline constexpr size_t MaxSource=32*1024, DigestOffset=33, DigestBytes=32;
inline constexpr size_t WorldsOffset=65, WorldBytes=44;
inline constexpr size_t HeaderBytes=WorldsOffset+MaxWorlds*WorldBytes;
inline constexpr size_t MaxBytes=HeaderBytes+MaxSource;
inline constexpr uint8_t Magic[8]={'A','R','C','A','D','E','1',0};

struct WorldInfo {
  char id[MaxUserWorldId+1]{};
  char title[MaxTitle+1]{};
  uint8_t variant=0;
  Orientation orientation=Orientation::Landscape;
  ControlProfile controls=ControlProfile::ActionOnly;
};
struct Manifest {
  char id[MaxPackageId+1]{};
  uint32_t version=0, sourceBytes=0;
  uint8_t count=0;
  WorldInfo worlds[MaxWorlds]{};
};

inline uint32_t u32(const uint8_t* bytes) {
  return uint32_t(bytes[0])|(uint32_t(bytes[1])<<8)|(uint32_t(bytes[2])<<16)|(uint32_t(bytes[3])<<24);
}
inline bool zero(const uint8_t* bytes,size_t count) {
  for(size_t i=0;i<count;++i) if(bytes[i]) return false;
  return true;
}
inline bool field(const uint8_t* bytes,size_t width,char* out,bool title=false) {
  size_t n=0;
  while(n<width&&bytes[n]) ++n;
  if(n==0||n==width||!zero(bytes+n,width-n)) return false;
  if(title) {
    // Printable labels, not markup or control characters.
    for(size_t i=0;i<n;++i) if(bytes[i]<32||bytes[i]>126) return false;
  } else if(!validWorldId(reinterpret_cast<const char*>(bytes),n)) return false;
  std::memcpy(out,bytes,width);
  return true;
}
inline bool reserved(const char* id) {
  static constexpr const char* ids[]={"tcg_tracker"};
  for(const char* value:ids) if(std::strcmp(id,value)==0) return true;
  return false;
}
// Decode only after the caller has read exactly HeaderBytes. No partial
// result escapes on failure; digest verification is a separate streaming step.
inline bool decode(const uint8_t* bytes,size_t size,size_t fileSize,Manifest& out,bool allowReserved=false) {
  if(!bytes||size!=HeaderBytes||std::memcmp(bytes,Magic,sizeof(Magic))!=0) return false;
  if(bytes[8]!=ApiVersion||bytes[9]!=0) return false;
  Manifest m{};
  m.version=u32(bytes+10); m.sourceBytes=u32(bytes+14); m.count=bytes[18];
  if(!m.version||!m.sourceBytes||m.sourceBytes>MaxSource||
     fileSize!=HeaderBytes+m.sourceBytes||!m.count||m.count>MaxWorlds) return false;
  if(!field(bytes+19,MaxPackageId+1,m.id)||(!allowReserved&&reserved(m.id))) return false;
  for(size_t i=0;i<MaxWorlds;++i) {
    const uint8_t* w=bytes+WorldsOffset+i*WorldBytes;
    if(i>=m.count) { if(!zero(w,WorldBytes)) return false; continue; }
    auto& item=m.worlds[i];
    if(!field(w,MaxUserWorldId+1,item.id)||!field(w+16,MaxTitle+1,item.title,true)) return false;
    if(w[42]>uint8_t(Orientation::Portrait)||w[43]>uint8_t(ControlProfile::Rhythm)) return false;
    item.variant=w[41]; item.orientation=static_cast<Orientation>(w[42]); item.controls=static_cast<ControlProfile>(w[43]);
    for(size_t j=0;j<i;++j) if(std::strcmp(m.worlds[j].id,item.id)==0) return false;
  }
  out=m; return true;
}
} // namespace arcade::runtime::package
