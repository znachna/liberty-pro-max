#pragma once

#include "touch_layout.h"
#include "touch_profiles.h"
#include "touch_phone.h"
#include <cstdint>
#include <deque>
#include <mutex>

namespace touch {

// UIKit reports points in the whole game view. The frontend uses pixels in
// the game's own display mode, even when the launcher chose 2/3 resolution.
struct Point {
  double x, y;
  static Point normalize(double x, double y, double w, double h) {
    return {std::clamp(x / std::max(1.,w),0.,1.), std::clamp(y / std::max(1.,h),0.,1.)};
  }
  static int pixel(double v, int extent) {
    return std::clamp(int(v * extent + .5),0,std::max(0,extent-1));
  }
};

// A tap can begin and end between input polls. Hover for one game poll so
// the frontend selects the row under the finger before it sees the edge.
struct MenuPointer {
  struct Event { Point point; bool down; bool waypoint=false; int wheel=0; bool scroll=false; };
  std::mutex mutex;
  std::deque<Event> pending;
  bool tracking = false, pressed = false;

  // Only the in-world browser requests a persistent absolute cursor.
  // A stationary pointer must never replay a click or a wheel tick.
  void hover(Point p) {
    std::lock_guard lock(mutex);
    // A new finger supersedes any remaining wheel pairs from the last
    // swipe. Preserve actual clicks and their releases in order.
    if (!tracking) {
      while (!pending.empty() && pending.back().scroll) pending.pop_back();
      preview=p;
      hovering=true;
    }
  }
  bool position(Point& out,bool activeOnly=false) {
    std::lock_guard lock(mutex);
    if (!positioned || (activeOnly && !activeSample)) return false;
    out=last.point;
    return true;
  }
  void mark(Point p) {
    std::lock_guard lock(mutex);
    if (tracking || pending.size()>9) return;
    pending.push_back({p,false});
    pending.push_back({p,false,true});
    pending.push_back({p,false});
  }
  void zoom(Point p,int steps) {
    std::lock_guard lock(mutex);
    hovering=false;
    while (steps && pending.size()<6) {
      const int sign=steps>0 ? 1 : -1;
      pending.push_back({p,false,false,sign,true});
      pending.push_back({p,false,false,0,true});
      steps-=sign;
    }
  }
  void begin(Point p) {
    std::lock_guard lock(mutex);
    if (tracking || pending.size() > 9) return;
    hovering=false;
    pending.push_back({p,false});
    pending.push_back({p,true});
    tracking = true;
  }
  void move(Point p) {
    std::lock_guard lock(mutex);
    if (!tracking) return;
    // Keep the initial press even if the entire drag fits between two polls.
    if (!pending.empty() && pending.back().down &&
        (pending.size()==1 ? pressed : pending[pending.size()-2].down)) pending.back().point = p;
    else pending.push_back({p,true});
  }
  void end(Point p) {
    std::lock_guard lock(mutex);
    if (tracking) pending.push_back({p,false});
    tracking = false;
  }
  void cancel(bool keepPosition=false) {
    std::lock_guard lock(mutex);
    if (!keepPosition) positioned=false;
    activeSample = hovering = tracking = pressed = false;
    pending.clear();
  }
  enum class Press { Send, Wait, Drop };
  bool poll(bool menu, Event& out, bool retain=false) {
    return pollWhen(menu,out,retain,[](Point){ return Press::Send; });
  }
  template<class Gate>
  bool pollWhen(bool menu, Event& out, bool retain,Gate gate) {
    std::lock_guard lock(mutex);
    activeSample=false;
    if (!menu) {
      pending.clear();
      hovering = positioned = tracking = pressed = false;
      return false;
    }
    activeSample=retain && (hovering || !pending.empty() || (pressed && tracking));
    if (hovering && retain && pending.empty()) {
      last={preview,false};
      positioned=true;
      hovering=false;
    }
    if (pending.empty()) {
      if (pressed && tracking) out=last;
      else {
        pressed=false;
        if (!retain || !positioned) return false;
        out={last.point,false};
      }
    } else {
      positioned=true;
      if (!pressed && pending.front().down) {
        const auto decision=gate(pending.front().point);
        if (decision!=Press::Send) {
          if (decision==Press::Drop) {
            // Discard this press through its release, preserving later taps.
            while (!pending.empty() && pending.front().down) pending.pop_front();
            if (!pending.empty()) pending.pop_front();
            else tracking=false;
          }
          out={last.point,false};
          return true;
        }
      }
      out = last = pending.front();
      pending.pop_front();
    }
    pressed = out.down;
    return true;
  }
 private:
  Point preview{};
  bool hovering=false, positioned=false, activeSample=false;
  Event last{};
};
inline MenuPointer menuPointer;

struct MapZoom {
  double span=0, y=0, remainder=0;
  int update(double distance,double centerY) {
    if (span>0) remainder+=(distance-span)/26. + (y-centerY)/38.;
    span=distance;
    y=centerY;
    const int steps=std::clamp(int(remainder),-3,3);
    remainder-=steps;
    return steps;
  }
};
inline bool MapContent(Point p) {
  return p.y>=.17 && p.y<=.81 && p.x>=.045 && p.x<=.955;
}
inline bool MessageHit(Point p) {
  return (p.x<=.186 && p.y<=.066) || (p.x<=.062 && p.y>=.222 && p.y<=.284);
}
// Radio uses its own short queue, independent of handset state.
struct StationKeys {
  std::deque<Action> pending;
  double next=0;
  Action key=Count;
  void push(Action a) { if (pending.size()<5) pending.push_back(a); }
  Action sample(double now) {
    if (now>=next) {
      if (key!=Count) { key=Count; next=now+.050; }
      else if (!pending.empty()) {
        key=pending.front(); pending.pop_front(); next=now+.085;
      }
    }
    return key;
  }
};

// HUD_RADAR is drawn relative to the whole display. Keep its tap area
// circular in points, independent of render resolution and safe insets.
inline bool RadarHit(Layout mode, double x, double y, double w, double h) {
  return (mode!=Menu && !PhoneView(mode) && mode!=Scene) && w>0 && h>0 &&
         std::hypot(x-.083*w,y-.164*h) <= .107*h;
}
inline bool Visible(Layout l, Action a, bool expanded, bool gun, bool aiming, bool save, bool car = false, uint32_t hud = Weapons|CarWeapons|CanAct,
                    bool hose=false, bool taxiRide=false, bool optic=false, bool photo=false) {
  if (PhoneView(l) && a==Photo) return photo && !(hud&Disabled);
  if (a==ZoomOut) return l==Foot && optic && aiming && !save && (hud&CanAct) && !(hud&Disabled);
  if (l==Foot && save && a==Call) return false;
  if (a==FreeAim) return gun && !save && (hud&CanAct) && !(hud&(Disabled|Scope));
  if (l==Foot && a==CounterPunch) return !(hud&Disabled) && !save && !gun && aiming && (hud&CanAct);
  if (a==Hurry || a==LookBack) return l==Transit && taxiRide && !(hud&Disabled);
  if (a==RadioPower) return expanded && !(hud&Disabled);
  if (a==FocusView) {
    if ((hud&Disabled) || (l==Bike && (hud&SpecialRide))) return false;
    // B is also a mission prompt. Expose exactly one copy.
    if (l==Road || l==Bike || l==Passenger) return !expanded && !(hud&PromptB);
    return l!=Transit;
  }
  if (l==Road && hose && a==DriveBy) return !(hud&Disabled);
  if (l==Foot && a==ClickRight) return false; // Hold Camera for rear view.
  if (EpisodeButton(a) || (l==Parachute && a==ClickLeft)) return ShowSpecial(l,a,hud,expanded,save);
  if ((hud&SpecialRide) && (l==Bike || l==Road) &&
      (a==DriveBy || a==DriveByRight || a==TrackAim)) return false;
  // HUD gestures have no independent disc or editor position.
  if (a==WeaponCycle || a==VehicleWeapon) return false;
  if (a==Radio && Riding(l)) return expanded && !(hud&Disabled);
  if (l==Foot && a==Cover) return !save && !(hud&(Disabled|InCover)) &&
      (hud&CanAct) && (hud&CanCover);
  if (l==Foot && a==Sprint && (hud&InCover)) return !save && !(hud&Disabled) && (hud&CanAct);
  if (a == Pause && l!=Menu) return !(hud & (Radar|Disabled));
  if (l==Scene) return a==Skip;
  if (hud&Disabled) return false;
  if (a==ScopeZoom) return !save && (hud&CanAct) && aiming && ((gun && !(hud&Scope)) || optic);
  if (FlightWeapon(a)) return l==Pilot && FlightWeaponSlot(a,hud)>=0;
  if (a==TrackAim && ((hud&NoAssist) || !CombatRole(l,hud))) return false;
  if (a==Cancel && expanded && ((l==Road && (hud&Ballad) && !(hud&SpecialRide)) ||
        (l==Bike && (hud&Lost)))) return false;
  if (l==Passenger && a==DriveBy) return hud&PromptLB;
  if (l==Passenger && a==DriveByRight) return (hud&SecondFire) && (hud&(GunReady|ThrowReady));
  if (Chasing(l) && a==DriveByRight && (!(hud&SecondFire) || !(hud&GunReady))) return false;
  if (a == Pause || a == More || expanded) return true;
  if (PhoneView(l)) return PhoneControl(a,PhonePhase::Browse);
  if (l==Swim) return a==Sprint || a==Jump || (a==Use && (car || (hud&PromptY))) || (a==Pickup && (hud&PromptLB));
  if (l==Parachute) return false;
  if (l==EpisodeActivity) return MiniButton(ActivityType::Generic,a);
  if (l==Activity) return a==Prev || a==Next || a==Accept || a==Cancel || a==Use || a==Jump || a==Gas || a==Brake || a==Nav;
  if (l==Transit) return (taxiRide && a==Camera) || a==Nav || a==Use || a==Accept || a==Cancel || (a>=Up && a<=Right);
  if (l==Pilot) return a==TrackAim || FlightButton(a) || a==Use || a==Camera;
  if (Chasing(l)) {
    if (a==DriveByRight) return (hud&SecondFire) && (hud&GunReady);
    if (a==TrackAim) return hud&GunReady;
    if (a==Accept) return hud&PromptA;
    if (a==Cancel) return hud&PromptB;
    if (a==DriveBy) return (hud&(GunReady|PromptLB|ThrowReady)) || gun;
    if (a==Horn) return true;
    return a!=Nav;
  }
  if (l==Utility) return a==Accept || a==Cancel || a==Nav || (a>=Up && a<=Right);
  if (l == Menu) return a == Nav;
  if (a == Call) return true;
  if (l == Vehicle)
    return a == Gas || a == Brake || a == SteerLeft || a == SteerRight || a == Handbrake ||
           a == Use || a == Horn || a == Camera ||
           a == DriveByLeft || a == DriveByRight;
  if (save) return a == Use;
  if (a==Use && (hud&PromptY)) return true;
  if (a==Jump && (hud&PromptX)) return true;
  if (a==Reload && (hud&PromptB)) return true;
  if (a==Pickup && (hud&PromptLB)) return true;
  if (!(hud&CanAct)) return a==Sprint && (hud&PromptA);
  if (a==Jump || a==Camera) return true;
  return a==Attack || a==Sprint || (a==Use && car) ||
         (a==Pickup && (hud&CanPick)) ||
         (a==Aim && gun);
}
}  // namespace touch
