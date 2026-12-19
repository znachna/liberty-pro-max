// Read the same pools and viewport the game uses. Called on the game
// thread only. All addresses refer to the 1.0.8.0 build in the manifest.
#include "touch_world.h"
#include "touch_controls.h"
#include "hook_util.h"
#include "runtime/runtime.h"
#include <vector>
#include <cstdio>
#include "option.h"

namespace recomp::gen {
namespace {
using namespace touch;
using hook::Bits;
constexpr uint32_t pedPool = 0x018CB03C; // GET_CHAR_COORDINATES, 00B3FD19
constexpr uint32_t carPool = 0x01252CD0; // IS_VEH_DRIVEABLE, 00B21062

struct Entity {
  uint32_t addr, handle;
  WorldPoint pos;
};
WorldPoint Position(uint32_t entity) {
  const auto matrix = Rd32(entity+0x20);
  const auto at = matrix ? matrix+0x30 : entity+0x10;
  return {hook::RdF32(at),hook::RdF32(at+4),hook::RdF32(at+8)};
}
template<class Visitor>
void Walk(uint32_t address, Visitor visit) {
  const auto pool = Rd32(address);
  if (!pool) return;
  const uint32_t base = Rd32(pool), flags = Rd32(pool+4), n = Rd32(pool+8), stride = Rd32(pool+12);
  const uint32_t minimum = address==pedPool ? 0xBB8 : 0x1358;
  if (!base || !flags || stride<minimum || n>8192 ||
      uint64_t(n)*stride+base>UINT32_MAX || uint64_t(flags)+n>UINT32_MAX) return;
  for (uint32_t i=0; i<n; ++i) {
    const uint8_t tag = Rd8(flags+i);
    if (tag & 0x80) continue;
    const uint32_t e = base+i*stride;
    if (!Rd32(e) || !Rd32(e+0x20)) continue;
    visit(Entity{e,(i<<8)|tag,Position(e)});
  }
}

// 00414270 builds the clip matrix (+100) then applies a pixel viewport
// (+240) to form +200. 00415410 returns pixels, even though the script
// wrapper compares them with 1. Use clip space before the viewport. This
// is independent of Metal render scale, UIKit points and the display DPI.
struct Camera {
  float m[4][4]{};
  Camera() {
    const auto view = Rd32(0x011F8290);
    if (!view) return;
    for (int i=0;i<4;++i)
      for (int j=0;j<4;++j)
        m[i][j] = hook::RdF32(view+0x10+0x100+i*16+j*4);
  }
  float component(WorldPoint p, int j) const {
    return p.x*m[0][j]+p.y*m[1][j]+p.z*m[2][j]+m[3][j];
  }
  bool project(WorldPoint p, ScreenPoint& out) const {
    const float w = component(p,3);
    if (!(w>.03f)) return false;
    out = {.5f+.5f*component(p,0)/w, .5f-.5f*component(p,1)/w};
    return out.x>=0 && out.x<=1 && out.y>=0 && out.y<=1;
  }
  CarHint marker(WorldPoint player, WorldPoint car) const {
    // Ground-plane bearing relative to the camera, including offscreen cars.
    const float dx=car.x-player.x, dy=car.y-player.y;
    const float length=std::hypot(dx,dy)*std::hypot(m[0][3],m[1][3]);
    if (!(length>1e-5f)) return {true};
    return {true,true,{(dx*m[1][3]-dy*m[0][3])/length,
                       -(dx*m[0][3]+dy*m[1][3])/length}};
  }
};

// Optional one-shot device check. Compare a visible point on the player
// with the game's independent pixel transform. No target or pad writes.
void CheckCamera(WorldPoint origin) {
  static const bool enabled = OptionOn("GTAIV_TOUCH_CHECK",false);
  static bool done = false;
  if (!enabled || done) return;
  const auto view = Rd32(0x011F8290);
  if (!view) return;
  const uint32_t vp = view+0x10;
  ScreenPoint point{};
  const Camera camera;
  if (!camera.project(origin,point)) return;
  const float width = 2*hook::RdF32(vp+0x240);
  const float height = -2*hook::RdF32(vp+0x254);
  if (!(width>1 && height>1)) return;
  const auto pixel = [origin,vp](int j) {
    const auto m=vp+0x200+4*j;
    return origin.x*hook::RdF32(m)+origin.y*hook::RdF32(m+16)+
           origin.z*hook::RdF32(m+32)+hook::RdF32(m+48);
  };
  const float w=pixel(3);
  if (!(w>.03f)) return;
  const float error=std::hypot(point.x*width-pixel(0)/w,point.y*height-pixel(1)/w);
  std::fprintf(stderr,"touch: camera %.0fx%.0f player %.3f,%.3f pixel error %.3f\n",
               width,height,point.x,point.y,error);
  done=true;
}

CarHint FindCar(Ctx& c, WorldPoint origin) {
  static uint32_t previous = noHandle;
  float best = 26;
  Entity chosen{};
  Walk(carPool,[&](const Entity& car) {
    const bool current = car.handle == previous;
    if (!NearCar(origin,car.pos,current)) return;
    const float score = Distance2(origin,car.pos) - (current ? .6f : 0.f);
    if (score>=best || Rd32(car.addr+0x1354)==3) return; // train
    const uint32_t lock = Rd32(car.addr+0x1320); // GET_CAR_DOOR_LOCK_STATUS
    if (lock>1 && lock!=7) return;
    if (!uint8_t(CallGuest(c,0x00B21050,{car.handle}))) return;
    chosen = car;
    best = score;
  });
  previous = chosen.addr ? chosen.handle : noHandle;
  if (!chosen.addr) return {};
  return Camera{}.marker(origin,chosen.pos);
}

bool LiveOther(uint32_t player, uint32_t p) {
  if (p==player || (Rd32(p+0x28)&0x3C0)!=0xC0 || !(Rd8(p+0x24)&0x20)) return false;
  const uint32_t state = Rd32(p+0xA84);
  return state!=1 && state!=2 && !(Rd32(p+0x260)&0x100);
}

// A lock can span more than one input poll. Check the pool generation
// before dereferencing an entity again, including after guest callbacks.
bool Current(uint32_t player, const Entity& e) {
  const auto pool=Rd32(pedPool), i=e.handle>>8;
  if (!pool || i>=Rd32(pool+8)) return false;
  const auto flags=Rd32(pool+4), base=Rd32(pool), stride=Rd32(pool+12);
  return flags && base && Rd8(flags+i)==uint8_t(e.handle) &&
         uint64_t(base)+uint64_t(i)*stride==e.addr && Rd32(e.addr) &&
         Rd32(e.addr+0x20) && Rd32(e.addr+0x224) && LiveOther(player,e.addr);
}

// SET_CHAR_AS_ENEMY (00B458D0 -> 00B40290) and the same weapon
// target slot used by the player. Fighting someone else isn't enough.
bool Threat(uint32_t player,uint32_t ped) {
  return (Rd32(ped+0x264)&0x80000)!=0 || Rd32(ped+0x3A8)==player;
}

struct Candidate { Entity entity; float distance, score; int priority; };

// 00999DB6 checks eligibility and range before scoring by angle. Reuse
// that check and 0099A126's obstruction test, with our own ranking.
uint32_t Choose(Ctx& c, uint32_t player, uint32_t wanted, const Pick* tap, uint32_t* handle, bool retry=false) {
  const auto slot = Rd32(player+0x2C8);
  if (Classify(slot)!=Weapon::Gun || !Rd32(player+0x20) || Rd8(0x018CB4D5)) return 0;
  const auto type = Rd32(player+0x2B0+12*(slot+5));
  if (type>=0x3C) return 0;
  // Same bounded weapon table lookup as 008DDEB0. A screen tap only
  // does read-only work here, never invokes combat/physics during render.
  const uint32_t info = 0x0124A600+type*0x110;
  const float range = hook::RdF32(info+0x14);
  if (!(range>0 && range<=1000)) return 0;
  const WorldPoint origin = Position(player);
  const bool center = !retry && !tap && wanted==noHandle;
  const Camera camera;
  std::vector<Candidate> list;
  Walk(pedPool,[&](const Entity& ped) {
    if (wanted!=noHandle && ped.handle!=wanted) return;
    if (!LiveOther(player,ped.addr) || !Rd32(ped.addr+0x224)) return;
    const float d = Distance2(origin,ped.pos);
    if (!(d<=range*range)) return;
    float score = d;
    int priority=0;
    if (!tap && wanted==noHandle) priority=Threat(player,ped.addr) ? 1 : 2;
    if (tap || center) {
      // Use a capsule spanning the visible torso and legs, including
      // partial views at the top/bottom of the display.
      ScreenPoint top{}, bottom{};
      bool found = false;
      for (float offset : {.72f,.25f,-.25f,-.78f}) {
        auto pos = ped.pos;
        pos.z += offset;
        ScreenPoint point;
        if (!camera.project(pos,point)) continue;
        if (!found) top = point;
        bottom = point;
        found = true;
      }
      if (tap) {
        if (!found) return;
        score = BodyHit(tap->point,bottom,top,tap->aspect);
        if (!(score>=0)) return;
      } else if (found) {
        // A deliberate crosshair hit is tighter than a finger tap.
        const float hit = BodyHit({.5f,.5f},bottom,top,1.5f);
        if (hit>=0 && hit<=.014f*.014f) priority=0;
      }
    }
    list.push_back({ped,d,score,priority});
  });
  std::sort(list.begin(),list.end(),[](const auto& a,const auto& b) {
    if (a.priority!=b.priority) return a.priority<b.priority;
    return a.score==b.score ? a.distance<b.distance : a.score<b.score;
  });
  for (const auto& candidate : list) {
    if (!Current(player,candidate.entity)) continue;
    const auto p = candidate.entity.addr;
    if (tap) {
      *handle=candidate.entity.handle;
      return p;
    }
    // Only the game's own weapon update may perform live combat calls.
    // 00998D90 dereferences the owning ped through this subobject.
    if (Rd32(player+0xE7C)!=player || !Rd32(player+0x20)) return 0;
    const uint32_t scratch=uint32_t(c.esp);
    Wr8(scratch,0);
    c.ecx = player+0xE7C;
    if (!uint8_t(CallGuest(c,0x00998D90,{0x26E3,p,Bits(range),scratch,1})) ||
        !Current(player,candidate.entity)) continue;
    c.ecx = player+0xE7C;
    if (uint8_t(CallGuest(c,0x00999010,{p,0,0})) ||
        !Current(player,candidate.entity)) continue;
    return p;
  }
  return 0;
}
} // namespace

// Same CPedWeapons slot lookup as 0099A918. The held model at +2DC
// exists for regular guns too. It must never override the selected slot.
touch::Equipment GtaivTouchEquipment(uint32_t player) {
  if (!player) return {};
  const auto slot=Rd32(player+0x2C8);
  const auto type=[player](uint32_t i) { return Rd32(player+0x2B0+12*(i+5)); };
  const auto kind=touch::Classify(slot,slot==9 ? type(slot) : 0);
  // Keep the control during the short interval before the inventory
  // catches up with drawing a new gun.
  bool available=slot>=1 && slot<=8;
  for (unsigned i=1;!available && i<=8;++i) {
    const auto id=type(i);
    available=id && id<0x3c && id!=touch::objectType;
  }
  return {kind,available};
}

void GtaivTouchScene(const Ctx& live, uint32_t player, bool canAim) {
  auto pick = touch::world.takeTap();
  if (!player || !touch::overlayActive.load()) {
    touch::world.nearby({});
    return;
  }
  Ctx c = live;
  c.esp = (uint32_t(c.esp)-32u)&~15u;
  const auto origin=Position(player);
  CheckCamera(origin);
  touch::world.nearby(FindCar(c,origin));
  if (pick && canAim) {
    std::fprintf(stderr,"touch: screen pick started\n");
    uint32_t handle = touch::noHandle;
    Choose(c,player,touch::noHandle,&*pick,&handle);
    touch::world.resolve(*pick,handle);
    std::fprintf(stderr,"touch: tap %s\n",handle==touch::noHandle ? "miss" : "selected");
  }
}

void GtaivTouchAcquire(const Ctx& live, uint32_t player, bool retry) {
  uint32_t handle = touch::noHandle;
  if (!touch::world.takeTarget(handle) && !retry) return;
  Ctx c = live;
  c.esp = (uint32_t(c.esp)-32u)&~15u;
  if (!player || !touch::overlayActive.load() || touch::loading.load() ||
      Rd8(0x018CB06C) || Rd8(0x010FC63F) || Rd8(player+0x26C)&4) return;
  const uint32_t target = Choose(c,player,handle,nullptr,nullptr,retry);
  if (handle!=touch::noHandle && !target)
    std::fprintf(stderr,"touch: tapped target no longer eligible\n");
  if (!target || target==Rd32(player+0x3A8)) return;
  // The engine's own setter releases the old entity reference and
  // registers the new one (0099AAB9). Never write a raw target pointer.
  c.ecx = player+0x2B0;
  CallGuest(c,0x009CBE30,{target});
  if (handle!=touch::noHandle)
    std::fprintf(stderr,"touch: tap lock %s\n",Rd32(player+0x3A8)==target ? "applied" : "released");
  const auto info = Rd32(player+0x228);
  if (info && Rd32(player+0x3A8)==target) Wr8(info+0x475,1);
}
} // namespace recomp::gen
