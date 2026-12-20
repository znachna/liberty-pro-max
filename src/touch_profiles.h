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
  PromptLB=1u<<22, PromptRB=1u<<23, CopCar=1u<<24, Secondary=1u<<25, Taxi=1u<<26, Disabled=1u<<27,
  Lost=1u<<28, Ballad=1u<<29, Sticky=1u<<30, SpecialRide=1u<<31;

constexpr uint32_t EpisodeFlags(uint32_t episode,bool modern,bool online) {
  return !modern || online ? 0u : episode==1 ? Lost : episode==2 ? Ballad : 0u;
}
constexpr bool SpecialSlot(Layout l,Action a) {
  if (a==BatLeft || a==BatRight) return l==Bike;
  if (a==Nitro || a==Cannon) return l==Road;
  return true;
}
constexpr double HoldTime(Action a) { return a==CutAway ? .60 : .45; }
constexpr bool MiniPanel(Layout l) { return l==Activity || l==EpisodeActivity; }
constexpr Layout ScriptPanel(uint32_t hud,ActivityType a) {
  if (!(hud&(Lost|Ballad)) || a==ActivityType::Pool || a==ActivityType::Bowling) return Activity;
  return EpisodeActivity;
}
constexpr bool EpisodeButton(Action a) { return a>=Deploy && a<Count; }
constexpr bool ShowSpecial(Layout l,Action a,uint32_t hud,bool expanded,bool save) {
  if ((hud&Disabled) || save || !SpecialSlot(l,a)) return false;
  if (l==Parachute) return (hud&Ballad) && a>=Deploy && a<=AirMode;
  if (a==AirMode) return l==Foot && (hud&Ballad) && expanded;
  if (!(hud&CanAct)) return false;
  switch (a) {
    case BatLeft: case BatRight: return l==Bike && (hud&Lost) && (expanded || (hud&SpecialRide));
    case Nitro: return l==Road && (hud&Ballad) && !(hud&SpecialRide) && expanded;
    case Detonate: return (l==Foot || Chasing(l)) && (hud&Ballad) &&
                          !(l==Road && (hud&SpecialRide)) && (expanded || (hud&Sticky));
    case Cannon: return l==Road && (hud&Ballad) && (hud&SpecialRide);
    default: return false;
  }
}
constexpr bool MiniButton(ActivityType type,Action a) {
  if (a==Prev || a==Accept || a==Cancel || a==Nav) return true;
  if (type==ActivityType::Hockey) return a==Camera;
  if (type==ActivityType::Cards) return a==Jump;
  if (type==ActivityType::Golf || type==ActivityType::Wrestling) return false;
  return a==Jump || a==Use || a==Gas || a==Brake;
}
constexpr Action EpisodeKey(Action a) {
  switch (a) {
    case Deploy: return Accept;
    case CutAway: return Use;
    case BatLeft: return Jump;
    case AirCamera: case BatRight: case Nitro: return Cancel;
    case Detonate: return Down;
    case Cannon: return Prev;
    default: return a;
  }
}
struct AirBrakes { bool left,right; };
constexpr AirBrakes Brakes(bool left,bool right,bool both) { return {left||both,right||both}; }

// The scripted descent can consume the equipped pack before landing.
// Keep the last inventory observation briefly through vehicle exit, never
// infer a jump from a high road, rooftop, single step or swimming.
struct JumpState {
  bool flying=false;
  int recentPack=0;
  bool sample(bool pack,bool air,float height,bool cue) {
    if (!std::isfinite(height)) { *this={}; return false; }
    recentPack=pack ? 12 : std::max(0,recentPack-1);
    if (flying) {
      if (height<1.65f && !air) flying=false;
    } else if (height>3.5f && (cue || (recentPack && air))) flying=true;
    return flying;
  }
};
inline ActivityType EpisodePrompt(ActivityType current,std::u16string_view s) {
  if (current!=ActivityType::Generic) return current;
  auto has=[&](auto t){return s.find(t)!=s.npos;};
  if (has(u"~INPUT_FRONTEND_X~") && has(u"~INPUT_FRONTEND_CANCEL~") && has(u"~a~"))
    return ActivityType::Cards;
  if (has(u"~PAD_RSTICK_DOWN~") && has(u"~PAD_RSTICK_UP~") && has(u"~PAD_LSTICK_ALL~"))
    return ActivityType::Golf;
  if (has(u"~PAD_A~") && has(u"~PAD_B~") && has(u"~PAD_X~") && has(u"~PAD_Y~"))
    return ActivityType::Dancing;
  return current;
}
inline bool BatCue(std::u16string_view s) {
  return s.find(u"~INPUT_VEH_HEADLIGHT~")!=s.npos &&
         (s.find(u"~INPUT_VEH_CIN_CAM~")!=s.npos || s.find(u"~INPUT_FRONTEND_RT~")!=s.npos);
}
inline bool ChuteCue(std::u16string_view s) {
  auto has=[&](auto t){return s.find(t)!=s.npos;};
  return has(u"~PAD_LSTICK_ALL~") && (has(u"~INPUT_MELEE_ATTACK1~") || has(u"~INPUT_NEXT_CAMERA~")) &&
         (has(u"~INPUT_SPRINT~") || has(u"~INPUT_ENTER~"));
}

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
struct TargetState {
  uint32_t id=noHandle;
  bool hostile=false, manual=false, blocked=false, hit=false;
};

// One physical press, independent of weapon cadence and trigger pulses.
// A temporarily occluded target is still alive. A lost one ends the burst.
struct Burst {
  enum Intent { Unknown, Threats, Open, Stopped } intent=Unknown;
  double linger=0;
  uint32_t previous=noHandle;
  bool allow(double now,bool pressed,TargetState t) {
    if (!pressed) { intent=Unknown; previous=noHandle; return false; }
    if (t.id!=noHandle && t.id!=previous && t.manual && !t.hostile) {
      intent=Open;
      linger=0;
    }
    if (t.id==previous && intent==Threats && previous!=noHandle) t.hostile=true;
    previous=t.id;
    if (intent==Stopped) return false;
    if (intent==Unknown && t.id!=noHandle) intent=t.hostile ? Threats : Open;
    if (intent==Threats && (t.id==noHandle || !t.hostile)) {
      intent=Stopped;
      linger=now+.7;
      return false;
    }
    return !t.blocked;
  }
};
struct SoftPull {
  uint32_t id=noHandle;
  double since=0, detachedUntil=0, adjustedUntil=0;
  Stick sample(double now,Stick pan,ScreenPoint error,float aspect,TargetState t,bool scope) {
    const double r=std::hypot(error.x*aspect,error.y);
    const double drag=std::hypot(pan.x,pan.y);
    if (drag>.82) detachedUntil=now+.24;
    if (t.id==noHandle || t.blocked || !std::isfinite(r) ||
        (r>=(id==t.id ? .125 : .085) && !t.manual) || now<detachedUntil) {
      id=noHandle;
      return pan;
    }
    if (id!=t.id) { since=now; id=t.id; adjustedUntil=0; }
    const double ramp=std::clamp((now-since)/.15,0.,1.);
    const double slow=1.-(scope?.16:.35)*ramp;
    if (scope || drag>0) {
      // Reduce speed above the controller dead zone. Never oppose a drag.
      const double gain=drag>.27 ? (.27+(drag-.27)*slow)/drag : 1.;
      if (drag>0) adjustedUntil=now+.25;
      return {pan.x*gain,pan.y*gain};
    }
    if (now<adjustedUntil) return pan;
    auto nudge=[&](double d) {
      return std::abs(d)<.002 || ramp==0 ? 0. :
          std::copysign(.28+.36*std::min(1.,std::abs(d)/.10)*ramp,d);
    };
    return {nudge(error.x*aspect),nudge(error.y)};
  }
};
// The same offset drives both the point drawn on screen and stick feedback.
// Keep small manual changes relative to the moving subject until selection changes.
struct AimTrim {
  uint32_t id=noHandle;
  Zone part=Zone::Torso;
  ScreenPoint offset{};
  bool moved=false;
  void select(uint32_t h,Zone z) {
    if (id!=h || part!=z) { *this={}; id=h; part=z; }
  }
  void move(double dx,double dy,double height,double aspect) {
    if (id==noHandle || !(height>0 && aspect>0) || std::hypot(dx,dy)<.08) return;
    moved=true;
    offset.x=float(std::clamp(offset.x+dx*.36/(height*aspect),-.065/aspect,.065/aspect));
    offset.y=float(std::clamp(offset.y+dy*.36/height,-.085,.085));
  }
  ScreenPoint apply(ScreenPoint p) const { return {p.x+offset.x,p.y+offset.y}; }
  bool precision() const { return id!=noHandle && (moved || part!=Zone::Torso); }
};
inline double PrecisionAxis(double delta) {
  const double magnitude=std::abs(delta);
  if (!(magnitude>.0018) || !std::isfinite(magnitude)) return 0;
  return std::copysign(.285+std::min(.39,3.25*(magnitude-.0018)),delta);
}

struct FootFocus {
  TargetState state{};
  bool visible=false;
  ScreenPoint point{}, error{};
  Zone part=Zone::Torso;
};
struct Context {
  Layout layout=Menu;
  Weapon weapon=Weapon::Other;
  bool save=false,phone=false,call=false,melee=false,phoneSignal=false;
  uint32_t hud=0, vehicle=noHandle,slot=0;
  ActivityType activity=ActivityType::Generic;
  CarHint car{};
  FootFocus focus{};
  ScreenPoint cover{}; // Unit bearing in screen space, zero when unavailable.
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
inline bool StickStart(Layout mode,double x,double y) {
  // Reference 2316 x 1512, boundary about x=760, y=930. Test once at
  // touch-down so a running thumb can travel well beyond the rectangle.
  if (MiniPanel(mode)) return x<.5;
  if (mode==Parachute) return x<.45 && y>.30;
  return (mode==Foot || mode==Swim || mode==Pilot || Driver(mode) ||
          mode==Vehicle || PhoneView(mode)) && x>=0 && x<=.33 && y>=.61 && y<=1;
}
inline int VerticalStep(double x,double y) {
  return std::abs(y)>=26 && std::abs(y)>1.35*std::abs(x) ? (y<0 ? -1 : 1) : 0;
}
inline bool SharedCamera(Layout l) { return Riding(l); }
inline constexpr double rearDelay=.28, exitDelay=HoldTime(Use), radioDelay=.38;
inline bool RearView(double duration) { return duration>=rearDelay; }
inline bool RadioStrip(Layout mode,uint32_t flags,double x,double y) {
  return Riding(mode) && (flags&CanAct) && !(flags&Disabled) &&
         x>=.40 && x<=.83 && y>=.025 && y<=.155;
}
// Reserve only a short horizontal stroke. Taps still pick a target and
// vertical/diagonal drags hand control back to the camera.
struct StationSwipe {
  bool tracking=false;
  Action step=Count;
  bool update(double dx,double dy,double age) {
    if (!tracking) return false;
    if (step!=Count) return true;
    if (age>.55 || (std::abs(dy)>10 && std::abs(dx)<1.65*std::abs(dy))) {
      tracking=false;
      return false;
    }
    if (std::abs(dx)>=36) step=dx<0 ? Left : Right;
    return true;
  }
};
inline Action RadioStep(double dx) { return dx < -22 ? Left : Right; }
inline Action WeaponAction(Layout l,uint32_t hud) {
  if (!(hud&CanAct) || (hud&Disabled)) return Count;
  if (l==Foot && (hud&Weapons)) return WeaponCycle;
  if ((Chasing(l) || l==Vehicle || l==Transit) && (hud&CarWeapons)) return VehicleWeapon;
  return Count;
}
inline bool GuardExit(Layout mode,uint32_t flags) {
  return mode==Pilot || (Riding(mode) && (flags&Fast));
}
inline bool PhoneDriving(Layout l) { return Driver(l) || l==Vehicle; }
inline Layout PhonePanel(Layout base) {
  return PhoneDriving(base) ? DrivingPhone : base==Pilot ? FlightPhone : Phone;
}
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
inline bool ReloadSwipe(double dx,double dy) {
  return dy>=30. && dy>1.35*std::abs(dx);
}
inline bool CanSpread(Layout mode,uint32_t hud,Weapon weapon) {
  return mode==Foot && (hud&CanAct) && !(hud&Disabled) &&
         (weapon==Weapon::Gun || (hud&Scope));
}
struct AimPinch {
  double start=0;
  bool used=false;
  int update(double distance) {
    if (used || start<24) return 0;
    if (std::abs(distance-start)<std::clamp(start*.14,18.,38.)) return 0;
    used=true;
    return distance>start ? 1 : -1;
  }
};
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
  enum Kind { Idle, Tap, View, Sector, Follow, Fire } kind=Idle;
  uint64_t serial=0;
  uint32_t vehicle=noHandle, target=noHandle;
  bool car=false;
  float angle=0,aspect=1;
  bool acquired=false;
  bool fromFire=false,manual=false,threatsOnly=false;
  unsigned turningFrames=0;
  ScreenPoint point{};
  Zone part=Zone::Torso;
  std::optional<ScreenPoint> reticle; // Current frame only, supplied by GTA's HUD.
};
struct Guide {
  bool active=false,visible=false,aligned=false;
  float yaw=0,pitch=0,direction=0;
  ScreenPoint point{};
  uint64_t serial=0;
  uint32_t target=noHandle;
  bool car=false;
  Zone part=Zone::Torso;
  TargetState state{};
};
class Chase {
  std::mutex m;
  AimOrder order{};
  Guide result{};
 public:
  void issue(AimOrder next={}) {
    std::lock_guard lock(m);
    next.serial=order.serial+1;
    next.fromFire=next.kind==AimOrder::Fire;
    next.manual=next.kind==AimOrder::Tap;
    order=next;
    result={};
  }
  bool stepZone(int step) {
    std::lock_guard lock(m);
    if (!result.active || result.car || order.kind!=AimOrder::Follow) return false;
    ++order.serial;
    order.part=StepZone(order.part,step);
    result.aligned=false;
    return true;
  }
  void endFire() {
    std::lock_guard lock(m);
    if (!order.fromFire) return;
    const auto serial=order.serial+1;
    order={};
    order.serial=serial;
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
    order.part=g.part;
    order.manual=g.state.manual;
    order.threatsOnly=g.state.hostile;
  }
};
inline Chase chase;
struct ChasePick {
  Guide guide{};
  float score=1e9f;
};
using Candidates=std::array<ChasePick,6>;
// A touch drag already describes the requested camera speed. Map to
// the usable stick range directly, with a neutral input on release.
inline Stick Pan(double dx,double dy,double dt,double height,bool aiming,bool scope,double travel=0) {
  const double length=std::hypot(dx,dy);
  if (!(length>.08 && dt>0 && height>0)) return {};
  const double speed=scope ? 1080. : aiming ? 680. : 415.;
  // A long sweep accelerates only while the finger is still moving
  // quickly. Slow adjustments at the end of the same stroke stay precise.
  const double velocity=length*756./(height*dt*speed);
  const double sweep=std::clamp((travel/height-.025)/.20,0.,1.);
  const double rate=std::clamp((velocity-.09)/.42,0.,1.);
  const double boost=scope ? 0. : aiming ? .16+.38*sweep : .42+1.25*sweep;
  const double fraction=std::clamp(velocity*(1.+boost*rate),0.,1.);
  const double gain=(.27+.73*std::sqrt(fraction))/length;
  return {dx*gain,dy*gain};
}
inline bool AimAligned(float yaw,float pitch,bool visible,bool seen) {
  return visible && seen && std::hypot(yaw,pitch)<.019f;
}
// Apply once to a fresh game snapshot, never to the previous adjusted copy.
inline void AdjustGuide(Guide& g,const AimTrim& trim,float aspect) {
  if (!trim.moved || !g.visible || !g.active || g.car || g.state.blocked ||
      g.target!=trim.id || g.part!=trim.part) return;
  g.point=trim.apply(g.point);
  g.yaw+=trim.offset.x*aspect;
  g.pitch+=trim.offset.y;
  g.aligned=AimAligned(g.yaw,g.pitch,true,true);
}
inline double Correction(double error,double deadZone,double limit) {
  if (std::abs(error)<=deadZone) return 0;
  return std::copysign(std::min(limit,.29+std::abs(error)*1.3),error);
}
} // namespace touch
