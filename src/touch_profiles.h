#pragma once

#include "touch_controls.h"
#include "touch_layout.h"
#include "touch_world.h"
#include <memory>
#include <string>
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
constexpr bool EpisodeButton(Action a) { return a>=Deploy && a<=Cannon; }
constexpr bool ShowSpecial(Layout l,Action a,uint32_t hud,bool expanded,bool save) {
  if ((hud&Disabled) || save || !SpecialSlot(l,a)) return false;
  if (l==Parachute) return (hud&Ballad) && ((a>=Deploy && a<=AirMode) || a==ClickLeft);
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
  if (a==Nav) return true;
  switch (type) {
    case ActivityType::Climbing: case ActivityType::Truck: return a==Accept;
    case ActivityType::DeckAim: return a==Brake || a==Gas || a==Prev;
    case ActivityType::Interview: return a==Cancel || a==Jump || a==Use;
    case ActivityType::CageEntry: return a==Jump || a==Cancel || a==Prev;
    case ActivityType::CageContinue: return a==Accept || a==Cancel || a==Prev;
    case ActivityType::CageBet: return a==Accept || a==Prev;
    case ActivityType::CageSide: return a==Jump || a==Cancel;
    case ActivityType::PlatformLeft: case ActivityType::PlatformRight: return a==Prev;
    default: break;
  }
  if (a==Prev || a==Accept || a==Cancel) return true;
  if (type==ActivityType::Darts && a==Next) return true;
  if (type==ActivityType::Hockey) return a==Camera;
  if (type==ActivityType::Cards) return a==Jump;
  if (type==ActivityType::Golf) return a==Gas;
  if (type==ActivityType::Wrestling) return a==Jump;
  if (type==ActivityType::Puzzle) return a==Jump || a==Use;
  return a==Jump || a==Use || a==Gas || a==Brake;
}
constexpr Action EpisodeKey(Action a) {
  switch (a) {
    case Deploy: return Accept;
    case CutAway: return Use;
    case BatLeft: return Jump;
    case AirCamera: case BatRight: case Nitro: return Cancel;
    case Close: case Detonate: return Down;
    case Cannon: return Prev;
    default: return a;
  }
}
constexpr bool PassengerFire(Layout mode,Action a) {
  return mode==Passenger && (a==Gas || a==DriveByRight);
}
constexpr bool RideShot(Layout mode,Action a) {
  return PassengerFire(mode,a) || (Driver(mode) && (a==DriveBy || a==DriveByRight));
}
// Resolve aliases before looking up physical slots, including analog triggers.
constexpr Action PanelKey(Layout mode,Action a,Cue cue,uint32_t hud) {
  if (PassengerFire(mode,a)) return Gas;
  if (mode==Bike && a==BatRight && (hud&Lost) && cue==Cue::BatTrigger) return RawTrigger;
  return a;
}
struct AirBrakes { bool left,right; };
constexpr AirBrakes Brakes(bool left,bool right,bool both) { return {left||both,right||both}; }

// The scripted descent can consume the equipped pack before landing.
// Keep the last inventory observation briefly through vehicle exit, never
// infer a jump from a high road, rooftop, single step or swimming.
struct JumpState {
  bool flying=false, canopy=false;
  int recentPack=0;
  bool sample(bool pack,bool air,float height,bool cue) {
    if (!std::isfinite(height)) { *this={}; return false; }
    recentPack=pack ? 12 : std::max(0,recentPack-1);
    if (flying) {
      if (height<1.65f && !air) { *this={}; return false; }
    } else if (height>3.5f && (cue || (recentPack && air))) flying=true;
    return flying;
  }
};
inline bool CanopyCue(std::u16string_view s) {
  auto has=[&](auto t){return s.find(t)!=s.npos;};
  return has(u"~INPUT_ENTER~") && ((has(u"~PAD_LT~") && has(u"~PAD_RT~")) ||
      (has(u"~PAD_LB~") && has(u"~PAD_RB~")) ||
      (has(u"~PAD_LSTICK_ALL~") && ((has(u"~INPUT_ATTACK~") && has(u"~INPUT_AIM~")) ||
       (has(u"~INPUT_MOUSE_LMB~") && has(u"~INPUT_MOUSE_RMB~")))) ||
      (has(u"~INPUT_NEXT_CAMERA~") && s.find(u"~INPUT_ENTER~")!=s.rfind(u"~INPUT_ENTER~")));
}
inline ActivityType EpisodePrompt(ActivityType current,std::u16string_view s) {
  if (current!=ActivityType::Generic) return current;
  auto has=[&](auto t){return s.find(t)!=s.npos;};
  if (has(u"~INPUT_FRONTEND_X~") && has(u"~INPUT_FRONTEND_CANCEL~") && has(u"~a~"))
    return ActivityType::Cards;
  if (has(u"~PAD_RSTICK_DOWN~") && has(u"~PAD_RSTICK_UP~") && (has(u"~PAD_LSTICK_ALL~") || has(u"~PAD_RSTICK_ALL~")))
    return ActivityType::Golf;
  if ((has(u"~INPUT_PICKUP~") || has(u"~PAD_LB~")) && has(u"~PAD_A~") && has(u"~PAD_B~") && has(u"~PAD_X~") && has(u"~PAD_Y~"))
    return ActivityType::Dancing;
  return current;
}
inline bool BatCue(std::u16string_view s) {
  return s.find(u"~INPUT_VEH_HEADLIGHT~")!=s.npos &&
         (s.find(u"~INPUT_VEH_CIN_CAM~")!=s.npos || s.find(u"~INPUT_FRONTEND_RT~")!=s.npos);
}
inline bool FreeFallCue(std::u16string_view s) {
  auto has=[&](auto t){return s.find(t)!=s.npos;};
  return !has(u"~INPUT_ENTER~") && has(u"~PAD_LSTICK_ALL~") &&
         (has(u"~INPUT_MELEE_ATTACK1~") || has(u"~INPUT_NEXT_CAMERA~")) &&
         (has(u"~INPUT_SPRINT~") || has(u"~INPUT_MOUSE_LMB~"));
}
inline bool ChuteCue(std::u16string_view s) {
  auto has=[&](auto t){return s.find(t)!=s.npos;};
  return FreeFallCue(s) || CanopyCue(s) || (has(u"~PAD_LSTICK_ALL~") && (has(u"~INPUT_MELEE_ATTACK1~") || has(u"~INPUT_NEXT_CAMERA~")) &&
         (has(u"~INPUT_SPRINT~") || has(u"~INPUT_ENTER~")));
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
  double linger=0, lostAt=-1;
  uint32_t previous=noHandle;
  bool allow(double now,bool pressed,TargetState t) {
    if (!pressed) { lostAt=-1; intent=Unknown; previous=noHandle; return false; }
    // The weapon callback and HUD sample can straddle a kill. Keep the
    // trigger released while waiting for the replacement, never fire blind.
    if (intent==Threats && t.id==noHandle) {
      if (lostAt<0) lostAt=now;
      if (now-lostAt<.095) return false;
    }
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
      linger=(lostAt<0 ? now : lostAt)+.7;
      return false;
    }
    lostAt=-1;
    return !t.blocked;
  }
};
struct SoftPull {
  uint32_t id=noHandle;
  double since=0, detachedUntil=0, adjustedUntil=0;
  Stick sample(double now,Stick pan,ScreenPoint error,float aspect,TargetState t,bool scope,
               bool breakAway) {
    const double r=std::hypot(error.x*aspect,error.y);
    const double drag=std::hypot(pan.x,pan.y);
    if (breakAway) detachedUntil=now+.24;
    if (t.id==noHandle || t.blocked || !std::isfinite(r) ||
        (r>=(id==t.id ? .125 : .085) && !t.manual) || now<detachedUntil) {
      id=noHandle;
      return pan;
    }
    if (id!=t.id) { since=now; id=t.id; adjustedUntil=0; }
    const double ramp=std::clamp((now-since)/.15,0.,1.);
    const double slow=1.-(scope?.16:.35)*ramp;
    if (drag>0) {
      // Reduce speed above the controller dead zone. Never oppose a drag.
      const double gain=drag>.27 ? (.27+(drag-.27)*slow)/drag : 1.;
      if (drag>0) adjustedUntil=now+.25;
      return {pan.x*gain,pan.y*gain};
    }
    if (now<adjustedUntil) return pan;
    auto nudge=[&](double d) {
      return std::abs(d)<.002 || ramp==0 ? 0. :
          std::copysign(.28+(scope?.18:.36)*std::min(1.,std::abs(d)/.10)*ramp,d);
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
    offset.x=float(std::clamp(offset.x+dx*.62/(height*aspect),-.065/aspect,.065/aspect));
    offset.y=float(std::clamp(offset.y+dy*.62/height,-.085,.085));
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
// The two cab prompts differ by the ordering of their controller tokens.
struct TaxiPanel {
  bool choosing=false, skip=false, hurry=false, cancel=false, known=false;
  bool operator==(const TaxiPanel&) const = default;
};
inline TaxiPanel TaxiHints(std::u16string_view s) {
  const auto has=[&](auto tag){return s.find(tag)!=s.npos;};
  if (!has(u"~INPUT_VEH_EXIT~") || !has(u"~PAD_LSTICK_UPDOWN~")) return {};
  const bool accept=has(u"~INPUT_FRONTEND_ACCEPT~");
  const bool choosing=accept && s.find(u"~PAD_LSTICK_UPDOWN~")<s.find(u"~INPUT_FRONTEND_ACCEPT~");
  return {choosing,accept && !choosing,has(u"~PAD_X~"),has(u"~INPUT_FRONTEND_CANCEL~"),true};
}
// Only immutable text crosses from the game thread to UIKit.
struct HelpMessage {
  std::u16string text;
  uint64_t serial;
  float y;
  bool russian;
};
struct Context {
  Layout layout=Menu;
  Weapon weapon=Weapon::Other;
  bool hose=false,canopy=false,taxiRide=false;
  bool save=false,phone=false,call=false,melee=false,phoneSignal=false;
  uint32_t hud=0, vehicle=noHandle,slot=0;
  ActivityType activity=ActivityType::Generic;
  CarHint car{};
  Layout boarding=Road;
  bool trainerAvailable=false;
  FootFocus focus{};
  ScreenPoint enemy{};
  ScreenPoint cover{}; // Unit bearing in screen space, zero when unavailable.
  uint64_t frame=0;
  bool optic=false, climb=false, photo=false, computer=false, computerUse=false;
  TaxiPanel cab{};
  Cue cue=Cue::None;
  bool falling=false;
  std::shared_ptr<const HelpMessage> help;
  bool helpReplaced=false;
  bool watercraft=false,retained=false;
  bool phoneMenu=false,web=false;
  float webScale=1;
  uint32_t session=0;
};
// The ride script can also put the player in a nonstandard taxi model.
// Only promote a passenger with the full cab prompt, never a driver or train.
struct CabPassenger {
  uint32_t vehicle=noHandle;
  void update(Context& c,uint32_t& flags,std::u16string_view help) {
    if (c.vehicle!=vehicle) vehicle=noHandle;
    if (!c.taxiRide && c.layout!=Passenger) { vehicle=noHandle; return; }
    const auto panel=TaxiHints(help);
    if (c.layout==Passenger && c.vehicle!=noHandle &&
        (panel.known || vehicle==c.vehicle)) {
      vehicle=c.vehicle;
      c.layout=Transit;
      c.taxiRide=true;
      flags&=~(GunReady|ThrowReady);
    }
    if (c.taxiRide) c.cab=panel;
  }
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
// A help label starts a phase, but does not own the controls indefinitely.
// Only bridge a silent interval within the same game task. In particular,
// never bring back a confirmation, money choice, exit or detonation.
// A script name identifies the activity. A translated prompt only refines
// its phase. Identical replay/continue strings occur in several activities.
constexpr ActivityType PromptActivity(Cue cue) {
  using T=ActivityType;
  switch (cue) {
    case Cue::BowlLength: case Cue::BowlReady: case Cue::BowlRelease: case Cue::BowlSpin: return T::Bowling;
    case Cue::DartAim: case Cue::DartThrow: case Cue::DartSkip: case Cue::DartScore:
    case Cue::DartSteady: case Cue::DartSpeed: return T::Darts;
    case Cue::PoolStart: case Cue::PoolAim: case Cue::PoolShot: return T::Pool;
    case Cue::WrestleRound: case Cue::WrestleStart: case Cue::WrestleBack: case Cue::WrestlePlay: return T::Wrestling;
    case Cue::HockeyPlay: return T::Hockey;
    case Cue::GolfButton: case Cue::GolfSwing: case Cue::GolfZoom: return T::Golf;
    case Cue::DanceStart: case Cue::DanceBeat: case Cue::DanceMove: return T::Dancing;
    case Cue::Drink: return T::Drinking;
    case Cue::Shake: case Cue::Spray: return T::Champagne;
    case Cue::HiLo: return T::Cards;
    case Cue::PuzzlePower: return T::Puzzle;
    default: return T::Generic;
  }
}
struct PhaseMemory {
  uint32_t player=0,ride=noHandle,episode=0,session=0,last=0,slot=0;
  Layout seat=Menu;
  Cue prior=Cue::None;
  ActivityType script=ActivityType::Generic;
  bool controlled=false;

  static uint32_t lifetime(Cue cue,bool scripted,bool launcher) {
    switch (cue) {
      case Cue::Nitro: return 8000;
      case Cue::Hotwire: return 450;
      case Cue::Focus: case Cue::TrainDuck: return 650;
      case Cue::Truck: case Cue::PullUp: case Cue::PlatformLeft: case Cue::PlatformRight:
        return scripted ? 3000 : 750;
      case Cue::DeckFocus: case Cue::DeckAim: return launcher ? 4000 : 750;
      case Cue::BatTrigger: case Cue::BatCamera: return 3000;
      case Cue::HiLo: case Cue::PuzzlePower: case Cue::DanceMove: case Cue::Spray:
      case Cue::DartAim: case Cue::DartThrow: case Cue::PoolAim: case Cue::PoolShot:
        return scripted ? 1500 : 0;
      default: return 0;
    }
  }
  void update(Context& c,uint32_t flags,uint32_t ped,uint32_t now,bool hasText) {
    c.retained=false;
    if (!ped || c.save || c.phone || c.computer || c.computerUse || c.taxiRide ||
        c.layout==Scene || c.layout==Menu || c.layout==Parachute || (flags&Disabled)) {
      *this={}; return;
    }
    const auto pack=flags&(Lost|Ballad);
    const bool same=player==ped && seat==c.layout && ride==c.vehicle && episode==pack &&
        session==c.session && controlled==bool(flags&CanAct) && slot==c.slot;
    if (!same) *this={};
    const bool driver=c.layout==Road || c.layout==Bike;
    const bool boat=c.layout==Boat || (c.layout==Passenger && c.watercraft);
    auto valid=[&](Cue cue) {
      switch (cue) {
        case Cue::Hotwire: return driver && !(flags&(Fast|SpecialRide));
        case Cue::Nitro: return c.layout==Road && (flags&Ballad) && !(flags&SpecialRide);
        case Cue::StandDeck: return boat;
        case Cue::DeckAim: case Cue::DeckFocus:
          return boat || c.layout==Foot || MiniPanel(c.layout);
        case Cue::BatTrigger: case Cue::BatCamera: return c.layout==Bike && (flags&Lost);
        case Cue::HiLo: return (flags&Lost) && MiniPanel(c.layout);
        default: return true;
      }
    };
    if (c.cue!=Cue::None && !valid(c.cue)) { *this={}; c.cue=Cue::None; return; }
    const bool scriptActive=c.session && MiniPanel(c.layout);
    const auto expected=PromptActivity(c.cue);
    if (MiniPanel(c.layout) && expected!=ActivityType::Generic) {
      if (c.activity==ActivityType::Generic) c.activity=expected;
      else if (c.activity!=expected && !(c.activity==ActivityType::Drinking && expected==ActivityType::Champagne))
        c.cue=Cue::None;
    }
    if (c.cue!=Cue::None || hasText) {
      prior=c.cue;
      last=now;
    } else if (prior!=Cue::None) {
      const auto ttl=lifetime(prior,scriptActive,c.slot==7);
      const auto required=PromptActivity(prior);
      if (ttl && valid(prior) && uint32_t(now-last)<=ttl &&
          (required==ActivityType::Generic || c.activity==ActivityType::Generic || c.activity==required)) {
        c.cue=prior;
        c.retained=true;
      } else prior=Cue::None;
    }
    // The active minigame counter and script generation are stronger
    // evidence than a fading tutorial. Never carry a stage through a new task.
    if (scriptActive) {
      if (c.activity!=ActivityType::Generic) script=c.activity;
      else if (script!=ActivityType::Generic) {
        c.activity=script;
        c.retained=true;
      }
    }
    player=ped; seat=c.layout; ride=c.vehicle; episode=pack; slot=c.slot;
    session=c.session; controlled=flags&CanAct;
  }
};
// Exact localized prompts may temporarily own the face buttons even if
// the game still reports a vehicle seat. Do not infer a scene from B/X/Y.
inline void ScriptControls(Context& c,uint32_t flags) {
  if (c.computer || c.phone || c.save || (flags&Disabled) || c.layout==Menu ||
      c.layout==Scene || c.layout==Parachute) return;
  using T=ActivityType;
  if (c.layout==Foot && c.cue==Cue::BowlLength) {
    c.activity=T::Bowling;
    c.layout=Activity;
    return;
  }
  if (MiniPanel(c.layout) && PromptActivity(c.cue)!=T::Generic) {
    if (c.activity==T::Generic) c.activity=PromptActivity(c.cue);
    if (c.activity==T::Bowling || c.activity==T::Pool) c.layout=Activity;
    return;
  }
  if (c.cue==Cue::CableRide && !c.taxiRide) {
    c.layout=Transit;
    return;
  }
  if (c.cue==Cue::DeckAim || c.cue==Cue::DeckFocus) {
    c.activity=T::DeckAim;
  } else if (c.cue==Cue::HiLo && (flags&Lost)) {
    c.activity=T::Cards;
  } else if (c.cue==Cue::PullUp || c.cue==Cue::Truck) {
    c.activity=c.cue==Cue::PullUp ? T::Climbing : T::Truck;
  } else if (c.cue==Cue::PlatformLeft) {
    c.activity=T::PlatformLeft;
  } else if (c.cue==Cue::PuzzlePower && MiniPanel(c.layout)) {
    c.activity=T::Puzzle;
  } else {
    if (!(flags&Ballad)) return;
    switch (c.cue) {
      case Cue::Interview: c.activity=T::Interview; break;
      case Cue::CageEntry: c.activity=T::CageEntry; break;
      case Cue::CageContinue: c.activity=T::CageContinue; break;
      case Cue::CageBet: c.activity=T::CageBet; break;
      case Cue::CageSide: c.activity=T::CageSide; break;
      case Cue::PlatformRight: c.activity=T::PlatformRight; break;
      case Cue::DanceMove: c.activity=T::Dancing; break;
      case Cue::Spray: c.activity=T::Champagne; break;
      default: return;
    }
  }
  c.layout=EpisodeActivity;
}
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
  return (mode==Foot || mode==Swim || mode==Pilot || mode==Passenger || mode==Transit || Driver(mode) ||
          mode==Vehicle || PhoneView(mode)) && x>=0 && x<=.33 && y>=.61 && y<=1;
}
inline bool CanTapCrouch(Layout mode,uint32_t hud,Cue cue) {
  return mode==Foot && !(hud&(Disabled|InCover|InFight)) &&
      ((hud&CanAct) || cue==Cue::TrainDuck) && cue!=Cue::Ladder && !StandCue(cue);
}
struct StickTaps {
  double last=-1,x=0,y=0;
  bool release(double began,double now,double px,double py,bool moved) {
    if (moved || now<began || now-began>.21) { *this={}; return false; }
    if (last>=0 && began>=last && began-last<=.30 && std::hypot(x-px,y-py)<=38) {
      *this={};
      return true;
    }
    last=now; x=px; y=py;
    return false;
  }
};
inline int VerticalStep(double x,double y) {
  return std::abs(y)>=26 && std::abs(y)>1.35*std::abs(x) ? (y<0 ? -1 : 1) : 0;
}
inline bool SharedCamera(Layout l) { return l==Foot || Riding(l); }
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
  if ((Chasing(l) || l==Vehicle) && (hud&CarWeapons)) return VehicleWeapon;
  return Count;
}
// Fast is the transport exit guard. A hovering helicopter is not safe
// to leave even when GET_CAR_SPEED reports zero.
inline bool UnsafeExit(float speed,bool airborne) {
  return airborne || !std::isfinite(speed) || speed>3.f;
}
constexpr bool GuardExit(Layout mode,uint32_t flags) {
  return Riding(mode) && (flags&Fast);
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
// A touch-only permutation. The manual panel always exposes physical
// buttons. Apply remaps at the very end, before SDL consumes the sample.
struct PadMap {
  static constexpr int count=12; // A B X Y LB RB LS RS BACK START LT RT
  std::array<uint8_t,count> order{0,1,2,3,4,5,6,7,8,9,10,11};
  bool valid() const {
    unsigned seen=0;
    for (auto i:order) {
      if (i>=count || (seen&(1u<<i))) return false;
      seen|=1u<<i;
    }
    return true;
  }
  std::array<double,count> apply(const std::array<double,count>& in) const {
    std::array<double,count> out{};
    if (!valid()) return in;
    for (int i=0;i<count;++i) out[order[i]]=in[i];
    return out;
  }
};
// Phone face buttons are native, but any pedals held across the
// handover must keep their *mapped* slot, including a digital slot.
inline unsigned KeptPadSlots(const PadMap& map,unsigned flight,bool gas,bool brake) {
  const unsigned keep=flight | (unsigned(gas)<<11) | (unsigned(brake)<<10);
  unsigned slots=0;
  const bool valid=map.valid();
  for (int i=0;i<PadMap::count;++i)
    if (keep&(1u<<i)) slots|=1u<<(valid ? map.order[i] : i);
  return slots;
}
inline std::array<double,PadMap::count> PhonePedals(const PadMap& map,double lt,double rt) {
  std::array<double,PadMap::count> in{};
  in[10]=lt;
  in[11]=rt;
  return map.apply(in);
}
constexpr double TaxiAxis(bool up,bool down) { return int(down)-int(up); }
constexpr bool RadarHeld(double age,bool moved,bool phone) {
  return age>=.4 && !moved && !phone;
}
constexpr bool WorldBindings(Layout l) {
  return l==Foot || l==Swim || Driver(l) || l==Passenger || l==Pilot || l==Vehicle;
}
// FIN2: Annihilator guns use VEH_ATTACK2 (X). YUSUF1: Buzzard
// rockets take X, its guns use VEH_HANDBRAKE_ALT (A).
constexpr int FlightWeaponSlot(Action a,uint32_t hud) {
  if (!(hud&ArmedPilot) || (hud&Disabled)) return -1;
  if (a!=FlightSource(a) && !(hud&SecondFire)) return -1;
  a=FlightSource(a);
  if (a==FlightFire) return (hud&Secondary) ? 0 : 2;
  return a==AuxFire && (hud&Secondary) ? 2 : -1;
}
// Signed lift drives exactly one trigger. Base the ramp on elapsed time,
// independent of display refresh. Opposing inputs cancel on their own axis.
struct FlightAxes {
  int direction=0;
  double since=0;
  static constexpr double impulse=.38, ramp=.45;
  double sample(double now,bool up,bool down) {
    const int next=int(up)-int(down);
    if (next!=direction) { since=now; direction=next; }
    if (!next) return 0.;
    const double t=std::clamp((now-since)/ramp,0.,1.);
    return direction*(impulse+(1.-impulse)*t*t*(3.-2.*t));
  }
  // Flight controls use the vehicle mapping even while the phone owns
  // the face buttons. Never remap the handset itself.
  std::array<double,PadMap::count> pad(double now,const bool (&held)[Count],const PadMap& map,
                                      uint32_t weapons=0) {
    std::array<double,PadMap::count> input{};
    const int yaw=int(held[YawRight])-int(held[YawLeft]);
    const double lift=sample(now,held[FlyUp],held[FlyDown]);
    input[4]=yaw<0; input[5]=yaw>0;
    input[10]=std::max(0.,-lift); input[11]=std::max(0.,lift);
    for (Action a:flightWeapons) {
      const int slot=FlightWeaponSlot(a,weapons);
      if (slot>=0 && held[a]) input[slot]=1.;
    }
    return map.apply(input);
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
  void finish(AimOrder old,Guide g,bool held=false) {
    std::lock_guard lock(m);
    if (order.serial!=old.serial) return;
    g.serial=old.serial;
    result=g;
    // Do not end a held burst on the single frame between two targets.
    if (!g.active && held && (old.threatsOnly || old.manual || old.fromFire)) {
      order.kind=AimOrder::Fire;
      order.fromFire=order.threatsOnly=true;
      order.manual=order.car=false;
      order.target=noHandle;
      order.part=Zone::Torso;
      return;
    }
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
// Camera movement starts sooner than a general HUD gesture. Never
// lower the drag threshold of map, phone, stick or target-selection keys.
constexpr double LookSlop(bool aiming,bool scope) {
  return scope ? .8 : aiming ? 2. : 6.;
}
struct LookMotion { double x=0,y=0; bool breakAway=false; };
inline LookMotion Pan(double dx,double dy,double dt,double height,bool aiming,bool scope,double travel=0,bool walking=false) {
  const double length=std::hypot(dx,dy);
  if (!(length>.015 && dt>0 && height>0) || !std::isfinite(length)) return {};
  const double speed=scope ? 1080. : aiming ? 680. : 415.;
  // A long sweep accelerates only while the finger is still moving
  // quickly. Slow adjustments at the end of the same stroke stay precise.
  const double velocity=length*756./(height*dt*speed);
  const double sweep=std::clamp((travel/height-.025)/.20,0.,1.);
  const double rate=std::clamp((velocity-.09)/.42,0.,1.);
  const double boost=scope ? 0. : aiming ? .16+.38*sweep : .42+1.25*sweep;
  // Extra gain only on fast strokes longer than 7% of the display.
  const double wide=std::clamp((travel/height-.07)/.14,0.,1.);
  const double extra=scope ? 0. : (aiming ? .60 : 1.55)*wide*std::clamp((velocity-.13)/.20,0.,1.);
  const double fraction=std::clamp(velocity*(1.+(boost+extra)*rate),0.,1.);
  // Compute release intent before sensitivity. A fine scope adjustment
  // should not detach a target merely because it now turns faster.
  const double original=std::sqrt(fraction);
  const bool release=length>.08 && .27+.73*original>.82;
  // Increase free look only on foot. Keep the same release threshold,
  // dead zone, maximum stick deflection and scoped input.
  const double scale=scope ? 2.25 : aiming ? 2.05 : walking ? 2.65 : 1.90;
  // Roll off as the virtual stick approaches full deflection, keeping
  // room for acceleration on wide sweeps without extending the gesture.
  const double response=1.-std::pow(1.-original,scale);
  const double gain=(.27+.73*response)/length;
  return {dx*gain,dy*gain,release};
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
