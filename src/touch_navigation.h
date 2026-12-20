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
  struct Event { Point point; bool down; bool waypoint=false; int wheel=0; };
  std::mutex mutex;
  std::deque<Event> pending;
  bool tracking = false, pressed = false;

  void mark(Point p) {
    std::lock_guard lock(mutex);
    if (tracking || pending.size()>9) return;
    pending.push_back({p,false});
    pending.push_back({p,false,true});
    pending.push_back({p,false});
  }
  void zoom(Point p,int steps) {
    std::lock_guard lock(mutex);
    while (steps && pending.size()<6) {
      const int sign=steps>0 ? 1 : -1;
      pending.push_back({p,false,false,sign});
      pending.push_back({p,false});
      steps-=sign;
    }
  }
  void begin(Point p) {
    std::lock_guard lock(mutex);
    if (tracking || pending.size() > 9) return;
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
  void cancel() {
    std::lock_guard lock(mutex);
    tracking = pressed = false;
    pending.clear();
  }
  bool poll(bool menu, Event& out) {
    std::lock_guard lock(mutex);
    if (!menu) {
      pending.clear();
      tracking = pressed = false;
      return false;
    }
    if (pending.empty()) {
      if (!pressed || !tracking) { pressed = false; return false; }
      out = last;
    } else {
      out = last = pending.front();
      pending.pop_front();
    }
    pressed = out.down;
    return true;
  }
 private:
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
inline bool Visible(Layout l, Action a, bool expanded, bool gun, bool aiming, bool save, bool car = false, uint32_t hud = Weapons|CarWeapons|CanAct) {
  if (EpisodeButton(a)) return ShowSpecial(l,a,hud,expanded,save);
  if ((hud&SpecialRide) && (l==Bike || l==Road) &&
      (a==DriveBy || a==DriveByRight || a==TrackAim)) return false;
  // HUD gestures have no independent disc or editor position.
  if (a==WeaponCycle || a==VehicleWeapon || a==LookBack) return false;
  if (a==Radio && Riding(l)) return expanded && !(hud&Disabled);
  if (a==Cover && l==Foot) return !(hud&Disabled) && !save &&
      ((hud&InCover) || ((hud&CanAct) && (hud&CanCover)));
  if (a == Pause && l!=Menu) return !(hud & Radar);
  if (l==Scene) return a==Skip;
  if (hud&Disabled) return false;
  if (a==ScopeZoom && !(hud&Scope)) return false;
  if (a==AuxFire && !(hud&Secondary)) return false;
  if (a==TrackAim && ((hud&NoAssist) || !CombatRole(l,hud))) return false;
  if (a==FlightFire && !(hud&ArmedPilot)) return false;
  if (Chasing(l) && a==DriveByRight && (!(hud&SecondFire) || !(hud&GunReady))) return false;
  if (a == Pause || a == More || expanded) return true;
  if (PhoneView(l)) return PhoneControl(a,PhonePhase::Browse);
  if (l==Swim) return a==Sprint || a==Jump || (a==Use && (car || (hud&PromptY))) || (a==Pickup && (hud&PromptLB));
  if (l==Parachute) return false;
  if (l==EpisodeActivity) return MiniButton(ActivityType::Generic,a);
  if (l==Activity) return a==Accept || a==Cancel || a==Use || a==Jump || a==Gas || a==Brake || a==Nav;
  if (l==Transit) return a==Use || a==Accept || a==Cancel || (a>=Up && a<=Right);
  if (l==Pilot) return a==TrackAim || a==AuxFire || a==Collective || a==Use || a==Camera || (a==FlightFire && (hud&ArmedPilot));
  if (Chasing(l)) {
    if (a==DriveByRight) return (hud&SecondFire) && (hud&GunReady);
    if (a==TrackAim) return hud&GunReady;
    if (a==Accept) return hud&PromptA;
    if (a==Cancel) return hud&PromptB;
    if (a==DriveBy) return (hud&(GunReady|PromptLB|ThrowReady)) || gun;
    if (a==Horn) return l!=Bike;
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
  if (a==ScopeZoom && (hud&Scope)) return aiming;
  return a==Attack || a==Sprint || (a==Use && car) ||
         (a==Pickup && (hud&CanPick)) ||
         (a==Aim && gun);
}
}  // namespace touch
