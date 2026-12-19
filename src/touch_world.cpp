// Read the same pools and viewport the game uses. Called on the game
// thread only. All addresses refer to the 1.0.8.0 build in the manifest.
#include "touch_world.h"
#include "touch_controls.h"
#include "hook_util.h"
#include "runtime/runtime.h"
#include <vector>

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
  if (!base || !flags || !stride || n > 8192 || uint64_t(n)*stride + base > UINT32_MAX) return;
  for (uint32_t i=0; i<n; ++i) {
    const uint8_t tag = Rd8(flags+i);
    if (tag & 0x80) continue;
    const uint32_t e = base+i*stride;
    if (!Rd32(e) || !Rd32(e+0x20)) continue;
    visit(Entity{e,(i<<8)|tag,Position(e)});
  }
}

// GET_GAME_VIEWPORT_ID (00B5CDA0) and GET_VIEWPORT_POSITION_OF_COORD
// (00B5C9E0). Use guest scratch space below the live stack frame.
bool Project(Ctx& c, WorldPoint p, ScreenPoint& out) {
  const auto view = Rd32(0x011F8290);
  if (!view || !Rd32(0x011F8280) || !Rd16(0x011F8284)) return false;
  const auto id = Rd32(view+0x53C);
  if (uint32_t(CallGuest(c,0x00847CC0,{id})) != view) return false;
  const uint32_t x = c.esp, y = x+4;
  if (!uint8_t(CallGuest(c,0x00B5C9E0,{Bits(p.x),Bits(p.y),Bits(p.z),id,x,y}))) return false;
  out = {hook::RdF32(x),hook::RdF32(y)};
  return out.x>=0 && out.x<=1 && out.y>=0 && out.y<=1;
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
  chosen.pos.z += .55f;
  CarHint result{true};
  result.visible = Project(c,chosen.pos,result.point);
  return result;
}

bool LiveOther(uint32_t player, uint32_t p) {
  if (p==player || (Rd32(p+0x28)&0x3C0)!=0xC0 || !(Rd8(p+0x24)&0x20)) return false;
  const uint32_t state = Rd32(p+0xA84);
  return state!=1 && state!=2 && !(Rd32(p+0x260)&0x100);
}

struct Candidate { Entity entity; float distance, score; };

// 00999DB6 checks eligibility and range before scoring by angle. Reuse
// that check and 0099A126's obstruction test, with our own ranking.
uint32_t Choose(Ctx& c, uint32_t player, uint32_t wanted, const Pick* tap, uint32_t* handle) {
  const auto slot = Rd32(player+0x2C8);
  if (Classify(slot)!=Weapon::Gun || !Rd32(player+0x20) || Rd8(0x018CB4D5)) return 0;
  const auto type = Rd32(player+0x2B0+12*(slot+5));
  if (type>=0x3C) return 0;
  const uint32_t info = uint32_t(CallGuest(c,0x008DDEB0,{type}));
  if (!info) return 0;
  const float range = hook::RdF32(info+0x14);
  if (!(range>0 && range<=1000)) return 0;
  const WorldPoint origin = Position(player);
  std::vector<Candidate> list;
  Walk(pedPool,[&](const Entity& ped) {
    if (wanted!=noHandle && ped.handle!=wanted) return;
    if (!LiveOther(player,ped.addr)) return;
    const float d = Distance2(origin,ped.pos);
    if (!(d<=range*range)) return;
    float score = d;
    if (tap) {
      // Use a capsule spanning the visible torso and legs, including
      // partial views at the top/bottom of the display.
      ScreenPoint top{}, bottom{};
      bool found = false;
      for (float offset : {.72f,.25f,-.25f,-.78f}) {
        auto pos = ped.pos;
        pos.z += offset;
        ScreenPoint point;
        if (!Project(c,pos,point)) continue;
        if (!found) top = point;
        bottom = point;
        found = true;
      }
      if (!found) return;
      score = BodyHit(tap->point,bottom,top,tap->aspect);
      if (!(score>=0)) return;
    }
    list.push_back({ped,d,score});
  });
  std::sort(list.begin(),list.end(),[](const auto& a,const auto& b) {
    return a.score==b.score ? a.distance<b.distance : a.score<b.score;
  });
  for (const auto& candidate : list) {
    const auto p = candidate.entity.addr;
    c.ecx = player+0xE7C;
    if (!uint8_t(CallGuest(c,0x00998D90,{0x26E3,p,Bits(range),0,1}))) continue;
    c.ecx = player+0xE7C;
    if (uint8_t(CallGuest(c,0x00999010,{p,0,0}))) continue;
    if (handle) *handle = candidate.entity.handle;
    return p;
  }
  return 0;
}
} // namespace

void GtaivTouchScene(const Ctx& live, uint32_t player, bool canAim) {
  auto pick = touch::world.takeTap();
  if (!player || !touch::overlayActive.load()) {
    touch::world.nearby({});
    return;
  }
  Ctx c = live;
  c.esp = (uint32_t(c.esp)-32u)&~15u;
  touch::world.nearby(FindCar(c,Position(player)));
  if (pick && canAim) {
    uint32_t handle = touch::noHandle;
    Choose(c,player,touch::noHandle,&*pick,&handle);
    touch::world.resolve(*pick,handle);
  }
}

void GtaivTouchAcquire(const Ctx& live, uint32_t player, bool retry) {
  uint32_t handle = touch::noHandle;
  if (!touch::world.takeTarget(handle) && !retry) return;
  Ctx c = live;
  c.esp = (uint32_t(c.esp)-32u)&~15u;
  const uint32_t target = Choose(c,player,handle,nullptr,nullptr);
  if (!target || target==Rd32(player+0x3A8)) return;
  // The engine's own setter releases the old entity reference and
  // registers the new one (0099AAB9). Never write a raw target pointer.
  c.ecx = player+0x2B0;
  CallGuest(c,0x009CBE30,{target});
  const auto info = Rd32(player+0x228);
  if (info && Rd32(player+0x3A8)==target) Wr8(info+0x475,1);
}
} // namespace recomp::gen
