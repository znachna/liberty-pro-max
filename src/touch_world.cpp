// Read the same pools and viewport the game uses. Called on the game
// thread only. All addresses refer to the 1.0.8.0 build in the manifest.
#include "touch_world.h"
#include "touch_controls.h"
#include "touch_profiles.h"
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
WorldPoint EntityPosition(uint32_t entity) {
  const auto matrix = Rd32(entity+0x20);
  const auto at = matrix ? matrix+0x30 : entity+0x10;
  return {hook::RdF32(at),hook::RdF32(at+4),hook::RdF32(at+8)};
}
template<class Visitor>
void Walk(uint32_t address, Visitor visit, uint32_t wanted=noHandle) {
  const auto pool = Rd32(address);
  if (!pool) return;
  const uint32_t base = Rd32(pool), flags = Rd32(pool+4), n = Rd32(pool+8), stride = Rd32(pool+12);
  const uint32_t minimum = address==pedPool ? 0xBB8 : 0x1358;
  if (!base || !flags || stride<minimum || n>8192 ||
      uint64_t(n)*stride+base>UINT32_MAX || uint64_t(flags)+n>UINT32_MAX) return;
  const uint32_t first=wanted==noHandle ? 0 : wanted>>8;
  const uint32_t end=wanted==noHandle ? n : std::min(n,first+1);
  for (uint32_t i=first; i<end; ++i) {
    const uint8_t tag = Rd8(flags+i);
    if ((tag & 0x80) || (wanted!=noHandle && tag!=uint8_t(wanted))) continue;
    const uint32_t e = base+i*stride;
    if (!Rd32(e) || !Rd32(e+0x20)) continue;
    visit(Entity{e,(i<<8)|tag,EntityPosition(e)});
  }
}

// 00414270 builds the clip matrix (+100) then applies a pixel viewport
// (+240) to form +200. 00415410 returns pixels, even though the script
// wrapper compares them with 1. Use clip space before the viewport. This
// is independent of Metal render scale, UIKit points and the display DPI.
struct TouchViewMatrix {
  float m[4][4]{};
  TouchViewMatrix() {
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
  const TouchViewMatrix camera;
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
  auto hint=TouchViewMatrix{}.marker(origin,chosen.pos);
  hint.handle=chosen.handle;
  return hint;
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

constexpr float fightRange=6.f, retainRange=7.5f;

// Resolve pointers read from the current frame to generation-tagged slots
// before examining a vehicle, occupant or the native on-foot lock.
uint32_t PoolHandle(uint32_t address,uint32_t ptr) {
  const auto pool=Rd32(address);
  if (!pool || !ptr) return noHandle;
  const auto base=Rd32(pool),flags=Rd32(pool+4),stride=Rd32(pool+12);
  if (!base || !flags || !stride || ptr<base || (ptr-base)%stride) return noHandle;
  const auto i=(ptr-base)/stride;
  if (i>=8192 || i>=Rd32(pool+8) || flags>UINT32_MAX-i) return noHandle;
  const auto tag=Rd8(flags+i);
  return tag&128 ? noHandle : (i<<8)|tag;
}

struct Seat {
  Entity car{};
  bool driver=false;
};
Seat Occupant(const Entity& ped) {
  Seat seat;
  if (!(Rd8(ped.addr+0x26C)&4)) return seat;
  const auto vehicle=Rd32(ped.addr+0xB40);
  const auto h=PoolHandle(carPool,vehicle);
  if (h!=noHandle) Walk(carPool,[&](const Entity& car) {
    if (car.addr==vehicle && Rd32(car.addr+0x1354)!=3)
      seat={car,Rd32(car.addr+0xFA0)==ped.addr};
  },h);
  return seat;
}

float CarHit(const TouchViewMatrix& camera,WorldPoint car,float d,ScreenPoint p,float aspect) {
  car.z+=.25f;
  ScreenPoint pixel;
  if (!camera.project(car,pixel)) return -1;
  const float r=std::clamp(1.35f/std::sqrt(std::max(d,.01f)),.046f,.17f);
  const float hit=std::hypot((pixel.x-p.x)*aspect,1.5f*(pixel.y-p.y));
  return hit<=r ? hit : -1.f;
}

float PersonHit(const TouchViewMatrix& camera,WorldPoint pos,bool seated,ScreenPoint p,float aspect,Zone& part) {
  ScreenPoint top{},bottom{};
  bool found=false;
  const float head=seated ? .55f : .76f, feet=seated ? -.34f : -.78f;
  for (float offset : {head,.25f,0.f,-.22f,feet}) {
    auto w=pos;
    w.z+=offset;
    ScreenPoint s;
    if (!camera.project(w,s)) continue;
    if (!found) top=s;
    bottom=s;
    found=true;
  }
  if (!found) return -1;
  part=TapZone(p.y,top.y,bottom.y);
  return BodyHit(p,bottom,top,aspect);
}

struct Candidate { Entity entity; float distance, score; int priority; Zone part; };

// 00999DB6 checks eligibility and range before scoring by angle. Reuse
// that check and 0099A126's obstruction test, with our own ranking.
uint32_t Choose(Ctx& c, uint32_t player, uint32_t wanted, const Pick* tap, uint32_t* handle, bool retry=false, Zone* picked=nullptr) {
  const auto slot = Rd32(player+0x2C8);
  const bool melee=Classify(slot)==Weapon::Melee && handle;
  if ((!melee && Classify(slot)!=Weapon::Gun) || !Rd32(player+0x20) || Rd8(0x018CB4D5)) return 0;
  const auto type = Rd32(player+0x2B0+12*(slot+5));
  if (!melee && type>=0x3C) return 0;
  // Same bounded weapon table lookup as 008DDEB0. A screen tap only
  // does read-only work here, never invokes combat/physics during render.
  const uint32_t info = 0x0124A600+type*0x110;
  const float range = melee ? (wanted!=noHandle && !tap ? retainRange : fightRange)
                            : hook::RdF32(info+0x14);
  if (!(range>0 && range<=1000)) return 0;
  const WorldPoint origin = EntityPosition(player);
  const bool center = !melee && !retry && !tap && wanted==noHandle;
  const TouchViewMatrix camera;
  std::vector<Candidate> list;
  Walk(pedPool,[&](const Entity& ped) {
    if (wanted!=noHandle && ped.handle!=wanted) return;
    if (!LiveOther(player,ped.addr) || !Rd32(ped.addr+0x224)) return;
    const float d = Distance2(origin,ped.pos);
    if (!(d<=range*range)) return;
    const auto seat=Occupant(ped);
    if ((Rd8(ped.addr+0x26C)&4) && (melee || !seat.car.addr)) return;
    Zone part=Zone::Torso;
    float score = d;
    int priority=0;
    if (!tap && wanted==noHandle) {
      if (melee) {
        // A mission enemy flag by itself does not mean this person is fighting us.
        const bool attacking=Rd32(ped.addr+0x3A8)==player;
        if (retry && !attacking) return;
        priority=attacking ? 0 : 1;
      } else {
        const bool threat=Threat(player,ped.addr);
        if (retry && !threat && rolesEnabled.load()) return;
        priority=threat ? 1 : seat.driver ? 2 : 3;
      }
    }
    if (tap || center) {
      const float hit=PersonHit(camera,ped.pos,seat.car.addr!=0,
          tap ? tap->point : ScreenPoint{.5f,.5f},tap ? tap->aspect : 1.5f,part);
      if (tap) {
        score=hit;
        if (score<0) {
          if (!seat.car.addr || (!Threat(player,ped.addr) && !seat.driver)) return;
          score=CarHit(camera,seat.car.pos,d,tap->point,tap->aspect);
          if (score<0) return;
          priority=Threat(player,ped.addr) ? 1 : 2;
          part=Zone::Torso;
        }
      } else if (hit>=0 && hit<=.014f*.014f) priority=0;
    }
    list.push_back({ped,d,score,priority,part});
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
      if (picked && !melee) *picked=candidate.part;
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
    if (handle) *handle=candidate.entity.handle;
    return p;
  }
  return 0;
}
} // namespace

// 0089E3B0 stores the HUD count immediately after the pointer table.
uint32_t TouchHudItem(uint32_t id) {
  const auto index=Rd32(id);
  if (index>=68 || index>=Rd32(0x011F8830)) return 0;
  return Rd32(0x011F8720+4*index);
}

// 004AB10A can override the area Y on narrow screens after hud.dat is
// loaded. Reuse the street baseline. Only touch our own two anchors.
void TouchPlaceNames() {
  constexpr uint32_t area=0x011F8C60, street=0x011F8C7C;
  const auto a=TouchHudItem(area), b=TouchHudItem(street);
  if (!a || !b || a==b || hook::RdF32(a+0x18)!=.468f ||
      hook::RdF32(b+0x18)!=.738f || hook::RdF32(b+0x1C)!=.804f) return;
  if (Rd32(a+0x1C)!=Rd32(b+0x1C)) Wr32(a+0x1C,Rd32(b+0x1C));
  // 0089C1C0 copies the UTF-16 label to +6C. Estimate advance for long
  // localizations and always scale from the original HUD width, never
  // the previously fitted value. Keep the game font, height and fade.
  for (auto id : {area,street}) {
    const auto item=id==area ? a : b;
    const float original=hook::RdF32(id+0xC);
    if (!(original>0 && original<=2.f) || !Rd8(item+0x11)) continue;
    float units=0;
    for (unsigned i=0;i<64;++i) {
      const auto ch=Rd16(item+0x6C+i*2);
      if (!ch) break;
      units+=ch==' ' ? .48f : ch>=0x2E80 ? 1.7f :
             (ch=='I' || ch=='i' || ch=='l') ? .55f : 1.f;
    }
    const float width=std::min(original,6.2f/std::max(1.f,units));
    if (hook::RdF32(item+0x20)!=width) Wr32(item+0x20,Bits(width));
  }
}

// 004A9A31..98 and 004AA2D4..325 publish the drive-by reticle.
std::optional<touch::ScreenPoint> TouchDriveSight() {
  for (auto id : {0x011F8D94u,0x011F8D40u}) {
    const auto item=TouchHudItem(id);
    if (!item || !Rd8(item+0x11) || !Rd8(item+0x58)) continue;
    const auto x=hook::RdF32(item+0x18), y=hook::RdF32(item+0x1c);
    if (x>0 && x<1 && y>0 && y<1) return touch::ScreenPoint{x,y};
  }
  return {};
}

touch::ScreenPoint TouchCoverDirection(touch::ScreenPoint side) {
  return TouchViewMatrix{}.marker({},{side.x,side.y,0}).direction;
}

bool TouchVehicleExists(uint32_t handle) {
  if (handle==noHandle) return false;
  bool found=false;
  Walk(carPool,[&](const Entity&){ found=true; },handle);
  return found;
}

// A vehicle lock is a camera request. Never enter the on-foot combat
// tasks or write an entity pointer to the player's target slot.
touch::Candidates TouchCandidates(uint32_t player,const touch::AimOrder& request) {
  using namespace touch;
  Candidates out{};
  if (!player || request.kind==AimOrder::Idle || Rd8(0x018CB4D5)) return out;
  if (request.vehicle==noHandle || (request.kind==AimOrder::Follow && request.target==noHandle)) return out;
  Entity own{};
  Walk(carPool,[&](const Entity& e) { own=e; },request.vehicle);
  if (!own.addr) return out;
  const TouchViewMatrix camera;
  const auto slot=Rd32(player+0x2C8);
  float maxRange=90.f;
  if (Classify(slot)==Weapon::Gun) {
    const auto type=Rd32(player+0x2B0+12*(slot+5));
    if (type>=0x3C) return out;
    const auto meters=hook::RdF32(0x0124A600+type*0x110+0x14);
    if (!(meters>0 && meters<=1000)) return out;
    maxRange=std::min(meters,maxRange);
  }
  const auto matrix=Rd32(own.addr+0x20);
  const float forwardX=hook::RdF32(matrix+0x10),forwardY=hook::RdF32(matrix+0x14);
  if (std::hypot(camera.m[0][3],camera.m[1][3])<.001f) return out;
  const float facing=Bearing(forwardX,forwardY);
  const float cameraAngle=Bearing(camera.m[0][3],camera.m[1][3]);
  const bool follow=request.kind==AimOrder::Follow, tap=request.kind==AimOrder::Tap;
  const bool firing=request.kind==AimOrder::Fire || request.fromFire;
  const auto sight=request.reticle.value_or(ScreenPoint{.5f,.5f});
  auto consider=[&](const Entity& e,bool car) {
    Seat seat;
    bool threat=false;
    Zone part=follow ? request.part : Zone::Torso;
    if (follow && (request.car!=car || e.handle!=request.target)) return;
    if (car) {
      if (e.handle==own.handle || Rd32(e.addr+0x1354)==3) return;
    } else {
      if (!LiveOther(player,e.addr) || !Rd32(e.addr+0x224)) return;
      seat=Occupant(e);
      if ((Rd8(e.addr+0x26C)&4) && (!seat.car.addr || seat.car.handle==own.handle)) return;
      threat=Threat(player,e.addr);
      if (!tap && !follow && !firing && !threat && !seat.driver) return;
    }
    const auto d=Distance2(own.pos,e.pos);
    if (!(d>1.6f && d<maxRange*maxRange)) return;
    const float bearing=Bearing(e.pos.x-own.pos.x,e.pos.y-own.pos.y);
    const float relative=Wrap(bearing-cameraAngle);
    const float error=request.kind==AimOrder::Sector ? Wrap(bearing-facing-request.angle) : relative;
    if (!tap && !follow && std::abs(error)>.83f) return;
    auto center=e.pos;
    center.z+=car ? .25f : seat.car.addr ? .18f : .24f;
    ScreenPoint pixel{};
    const bool visible=camera.project(center,pixel);
    if (firing && !visible) return;
    const bool deliberate=visible && std::hypot((pixel.x-sight.x)*request.aspect,pixel.y-sight.y)<.055f;
    if (firing && !follow && !deliberate && !threat && !seat.driver) return;
    float score=d;
    if (tap) {
      if (!visible) return;
      if (car) {
        const float hit=CarHit(camera,e.pos,d,request.point,request.aspect);
        if (hit<0) return;
        score=3+hit;
      } else {
        score=PersonHit(camera,e.pos,seat.car.addr!=0,request.point,request.aspect,part);
        if (score<0) {
          if (!seat.car.addr || (!threat && !seat.driver)) return;
          const float hit=CarHit(camera,seat.car.pos,d,request.point,request.aspect);
          if (hit<0) return;
          score=(threat ? 1.f : 2.f)+hit;
          part=Zone::Torso;
        }
      }
    } else if (!follow) {
      score=std::abs(error)*40+std::sqrt(d);
      if (threat) score-=150.f;
      if (firing && deliberate && !seat.car.addr) score-=300.f;
    }
    Guide guide{};
    guide.active=true;
    guide.visible=visible;
    guide.point=pixel;
    guide.target=e.handle;
    guide.car=car;
    guide.part=part;
    guide.direction=relative;
    // Match the screen projection to the engine's live drive-by reticle.
    // Heading is used only to turn towards an off-screen target.
    guide.yaw=visible ? (pixel.x-sight.x)*request.aspect : relative;
    guide.pitch=visible ? pixel.y-sight.y : 0;
    if (!std::isfinite(score) || !std::isfinite(guide.yaw) || !std::isfinite(guide.pitch)) return;
    auto it=std::find_if(out.begin(),out.end(),[&](const auto& v){return v.score>score;});
    if (it!=out.end()) {
      std::move_backward(it,out.end()-1,out.end());
      *it={guide,score};
    }
  };
  // Scan once on acquisition. Tracking reads just two generation-checked slots.
  const auto wanted=follow ? request.target : noHandle;
  if (!follow || !request.car) Walk(pedPool,[&](const Entity& e){ consider(e,false); },wanted);
  if (tap || (follow && request.car)) Walk(carPool,[&](const Entity& e){ consider(e,true); },wanted);
  return out;
}

// Query only a validated final target. The script wrapper at 00B4A760
// passes six arguments to 00B42060, including an output vector.
static bool AimPoint(const Ctx& live,uint32_t player,uint32_t handle,Zone zone,ScreenPoint& point) {
  if (!player || handle==noHandle || Rd8(0x018CB4D5)) return false;
  Entity ped{};
  Walk(pedPool,[&](const Entity& e){ if (Current(player,e)) ped=e; },handle);
  if (!ped.addr) return false;
  const bool seated=(Rd8(ped.addr+0x26C)&4)!=0;
  WorldPoint aim=ped.pos;
  aim.z+=zone==Zone::Head ? (seated ? .55f : .74f) :
         zone==Zone::Legs ? (seated ? -.18f : -.44f) : (seated ? .18f : .24f);
  if (Rd32(ped.addr+0x100)) {
    Ctx c=live;
    const auto out=(uint32_t(c.esp)-32u)&~15u;
    c.esp=out;
    auto bone=[&](uint32_t id) {
      Wr32(out,0); Wr32(out+4,0); Wr32(out+8,0);
      CallGuest(c,0x00B42060,{handle,id,0,0,0,out});
      return WorldPoint{hook::RdF32(out),hook::RdF32(out+4),hook::RdF32(out+8)};
    };
    const auto head=bone(0x4B5);
    if (!Current(player,ped)) return false;
    const auto pelvis=bone(0x1A1);
    if (!Current(player,ped)) return false;
    const float span=Distance2(head,pelvis);
    if (span>.06f && span<1.5f && Distance2(head,ped.pos)<3.f &&
        Distance2(pelvis,ped.pos)<2.f) {
      const float t=zone==Zone::Head ? 1.f : zone==Zone::Torso ? .43f : 0.f;
      aim={pelvis.x+t*(head.x-pelvis.x),pelvis.y+t*(head.y-pelvis.y),
           pelvis.z+t*(head.z-pelvis.z)};
      if (zone==Zone::Legs) aim.z-=seated ? .14f : .38f;
    }
  }
  return TouchViewMatrix{}.project(aim,point);
}

bool TouchRefineGuide(const Ctx& c,uint32_t player,const AimOrder& request,Guide& guide) {
  if (guide.car || !guide.visible) return true;
  ScreenPoint point;
  if (!AimPoint(c,player,guide.target,guide.part,point)) return false;
  const auto sight=request.reticle.value_or(ScreenPoint{.5f,.5f});
  guide.point=point;
  guide.yaw=(point.x-sight.x)*request.aspect;
  guide.pitch=point.y-sight.y;
  return true;
}

FootFocus TouchFootFocus(const Ctx& c,uint32_t player,bool gun) {
  FootFocus out{};
  if (!player || !overlayActive.load() || loading.load() || Rd8(0x018CB4D5)) return out;
  const auto target=PoolHandle(pedPool,Rd32(player+0x3A8));
  if (target==noHandle) return out;
  out.part=gun ? world.zoneFor(target) : Zone::Torso;
  out.visible=AimPoint(c,player,target,out.part,out.point);
  if (out.visible) {
    const auto sight=TouchDriveSight().value_or(ScreenPoint{.5f,.5f});
    out.error={out.point.x-sight.x,out.point.y-sight.y};
  }
  return out;
}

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
    if (pick) touch::world.resolve(*pick,touch::noHandle);
    touch::world.nearby({});
    return;
  }
  Ctx c = live;
  c.esp = (uint32_t(c.esp)-32u)&~15u;
  const auto origin=EntityPosition(player);
  CheckCamera(origin);
  touch::world.nearby(FindCar(c,origin));
  if (pick && !canAim) touch::world.resolve(*pick,touch::noHandle);
  if (pick && canAim) {
    std::fprintf(stderr,"touch: screen pick started\n");
    uint32_t handle = touch::noHandle;
    Zone part=Zone::Torso;
    Choose(c,player,touch::noHandle,&*pick,&handle,false,&part);
    touch::world.resolve(*pick,handle,part);
    std::fprintf(stderr,"touch: tap %s\n",handle==touch::noHandle ? "miss" : "selected");
  }
}

// Read the current lock without trusting a cached entity pointer. Only
// fists with a live lock may send X, which otherwise makes the player jump.
bool TouchCanKick(uint32_t player) {
  if (!player || Rd32(player+0x2C8)!=0 || !Rd32(player+0x20)) return false;
  const auto target=Rd32(player+0x3A8);
  const auto handle=PoolHandle(pedPool,target);
  if (handle==noHandle) return false;
  bool valid=false;
  Walk(pedPool,[&](const Entity& e) {
    if (e.addr==target && Current(player,e) && !(Rd8(e.addr+0x26C)&4))
      valid=Distance2(EntityPosition(player),e.pos)<=retainRange*retainRange;
  },handle);
  return valid;
}

static bool SetTouchTarget(Ctx& c,uint32_t player,uint32_t target) {
  if (!target) return false;
  if (target==Rd32(player+0x3A8)) return true;
  // Use the engine's reference-counted setter for both guns and fists.
  c.ecx=player+0x2B0;
  CallGuest(c,0x009CBE30,{target});
  if (Rd32(player+0x3A8)!=target) return false;
  const auto info=Rd32(player+0x228);
  if (info) Wr8(info+0x475,1);
  return true;
}

// Called only from the local player's weapon update, never from rendering.
void GtaivTouchMelee(const Ctx& live,uint32_t player) {
  if (!player || !touch::overlayActive.load() || !touch::meleeHeld.load() ||
      touch::loading.load() || Rd8(0x018CB06C) || touch::Busted(Rd32(0x0112D778)) ||
      Rd8(0x010FC63F) || Rd8(0x018CB4D5) || (Rd8(player+0x26C)&4) ||
      !Rd32(player+0x20) || Rd32(player+0x2C8)>1) return;
  const auto order=touch::world.fight();
  if (!order) return;
  Ctx c=live;
  c.esp=(uint32_t(c.esp)-32u)&~15u;
  uint32_t selected=noHandle, target=0;
  if (order->following) {
    Walk(pedPool,[&](const Entity& e) {
      if (Current(player,e) && !(Rd8(e.addr+0x26C)&4) && Distance2(EntityPosition(player),e.pos)<=retainRange*retainRange)
        target=e.addr;
    },order->handle);
    if (target && target==Rd32(player+0x3A8)) return;
    // Revalidate a dropped lock, never silently take a recycled slot.
    if (target) target=Choose(c,player,order->handle,nullptr,&selected);
    if (!target) target=Choose(c,player,noHandle,nullptr,&selected,true);
  } else {
    target=Choose(c,player,order->handle,nullptr,&selected);
  }
  if (!touch::world.finishFight(*order,selected) || !target) return;
  if (!SetTouchTarget(c,player,target)) touch::world.finishFight(*order,noHandle);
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
  if (target) SetTouchTarget(c,player,target);
}
} // namespace recomp::gen
