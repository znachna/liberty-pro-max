#pragma once

#include "touch_controls.h"
#include "touch_layout.h"
#include "touch_world.h"
#include <mutex>
#include <numbers>

namespace touch {
inline constexpr uint32_t
  Fast=1u<<10, GunReady=1u<<11, ArmedPilot=1u<<12, PromptY=1u<<13,
  PromptX=1u<<14, PromptA=1u<<15, PromptB=1u<<16, Scope=1u<<17,
  NoAssist=1u<<18, SecondFire=1u<<19, ThrowReady=1u<<20, InFight=1u<<21,
  PromptLB=1u<<22, PromptRB=1u<<23, CopCar=1u<<24, Secondary=1u<<25, Taxi=1u<<26, Disabled=1u<<27;

inline uint32_t Hints(const char16_t* text) {
  size_t n=0;
  while (n<600 && text[n]) ++n;
  const std::u16string_view s(text,n);
  auto has=[&](auto t){return s.find(t)!=s.npos;};
  uint32_t flags=0;
  if (has(u"~PAD_Y~") || has(u"~INPUT_ENTER~")) flags|=PromptY;
  if (has(u"~PAD_X~") || has(u"~INPUT_JUMP~")) flags|=PromptX;
  if (has(u"~PAD_A~")) flags|=PromptA;
  if (has(u"~PAD_B~")) flags|=PromptB;
  if (has(u"~PAD_LB~")) flags|=PromptLB;
  if (has(u"~PAD_RB~")) flags|=PromptRB;
  return flags;
}
inline bool OneOf(uint32_t hash,std::initializer_list<const char*> names) {
  for (auto n:names) if (ModelHash(n)==hash) return true;
  return false;
}
inline Layout VehicleRole(uint32_t model,bool driver,bool heli,bool bike,bool train) {
  if (train || (!driver && OneOf(model,{"taxi","taxi2","cabby","rom"}))) return Transit;
  if (!driver) return Passenger;
  if (heli) return Pilot;
  if (bike) return Bike;
  if (OneOf(model,{"dinghy","jetmax","marquis","predator","reefer","squalo",
                   "tropic","tuga","tug","blade","floater","smuggler"})) return Boat;
  return Road;
}
struct Context {
  Layout layout=Menu;
  Weapon weapon=Weapon::Other;
  bool save=false,phone=false,call=false,melee=false;
  uint32_t hud=0, vehicle=noHandle,slot=0;
  ActivityType activity=ActivityType::Generic;
  CarHint car{};
  uint64_t frame=0;
};
// Publish role, slot, world prompt and flags together. No guest addresses.
class State {
  std::mutex m;
  Context value{};
 public:
  void publish(Context v) {
    std::lock_guard lock(m);
    v.frame=value.frame+1;
    value=v;
  }
  Context read() { std::lock_guard lock(m); return value; }
};
inline State sceneState;
inline std::atomic<bool> rolesEnabled{true};
inline Layout PlayMode(const Context& c,bool roles) {
  if (roles) return c.layout;
  if (Riding(c.layout)) return Vehicle;
  if (c.layout==Menu) return Menu;
  return Foot;
}
inline bool GuardExit(Layout mode,uint32_t flags) {
  return mode==Pilot || ((Chasing(mode)||mode==Transit) && (flags&Fast));
}
inline bool PhoneDriving(Layout l) { return l==Road || l==Bike; }
inline bool KeepPedal(Action a) {
  return a==Gas || a==Brake || a==SteerLeft || a==SteerRight;
}
inline double AxisDead(double v) {
  return std::copysign(std::clamp((std::abs(v)-.11)/.89,0.,1.),v);
}
struct FlightAxes {
  double lift=0;
  int yaw=0;
  // LB/RB are digital. Different entry/exit thresholds prevent chatter.
  void move(double x,double y) {
    lift=AxisDead(-y);
    yaw=x>.38 ? 1 : x<-.38 ? -1 : std::abs(x)<.22 ? 0 : yaw;
  }
};
inline bool CombatRole(Layout mode,uint32_t hud) {
  return (Chasing(mode) && (hud&GunReady)) || (mode==Pilot && (hud&ArmedPilot));
}
inline bool WeaponHit(double x,double y) {
  return x>=.85 && x<=.985 && y>=.045 && y<=.18;
}
struct Pedal {
  bool armed=false,fire=false;
  void move(Action& key,Action hit,bool locked,bool allowed) {
    if (!locked || !allowed) armed=fire=false;
    if (hit==Brake) { key=Brake; armed=fire=false; }
    else if (hit==Gas) { key=Gas; armed=locked&&allowed; fire=false; }
    else fire=key==Gas && hit==DriveBy && armed && locked && allowed;
  }
  // Fire must be entered intentionally. Only the return trip has hysteresis.
  static bool inside(double distance,double radius,bool held) {
    return distance<=radius+(held ? 12. : 0.);
  }
  bool sample(bool ok) {
    if (!ok) armed=fire=false;
    return fire;
  }
};

constexpr float pi=std::numbers::pi_v<float>;
inline float Wrap(float a) { return std::remainder(a,2*pi); }
inline float Bearing(float dx,float dy) { return std::atan2(dx,dy); }
struct AimOrder {
  enum Kind { Idle, Tap, View, Sector, Follow } kind=Idle;
  uint64_t serial=0;
  uint32_t vehicle=noHandle, target=noHandle;
  bool car=false;
  float angle=0,aspect=1;
  bool acquired=false;
  unsigned turningFrames=0;
  ScreenPoint point{};
};
struct Guide {
  bool active=false,visible=false,aligned=false;
  float yaw=0,pitch=0,direction=0;
  ScreenPoint point{};
  uint64_t serial=0;
  uint32_t target=noHandle;
  bool car=false;
};
class Chase {
  std::mutex m;
  AimOrder order{};
  Guide result{};
 public:
  void issue(AimOrder next={}) {
    std::lock_guard lock(m);
    next.serial=order.serial+1;
    order=next;
    result={};
  }
  AimOrder read() { std::lock_guard lock(m); return order; }
  Guide guide() { std::lock_guard lock(m); return result; }
  void finish(AimOrder old,Guide g) {
    std::lock_guard lock(m);
    if (order.serial!=old.serial) return;
    g.serial=old.serial;
    result=g;
    order.kind=g.active ? AimOrder::Follow : AimOrder::Idle;
    order.acquired|=g.visible;
    order.turningFrames=g.visible ? 0 : order.turningFrames+1;
    order.target=g.target;
    order.car=g.car;
  }
};
inline Chase chase;
struct ChasePick {
  Guide guide{};
  float score=1e9f;
};
using Candidates=std::array<ChasePick,6>;
inline double Correction(double error,double deadZone,double limit) {
  if (std::abs(error)<=deadZone) return 0;
  return std::copysign(std::min(limit,.17+std::abs(error)*1.2),error);
}
} // namespace touch
