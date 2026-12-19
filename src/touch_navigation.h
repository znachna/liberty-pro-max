#pragma once

#include "touch_layout.h"
#include "touch_profiles.h"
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
// Separate presses and releases so fast swipes and repeated taps don't
// merge into one long press as they did on the virtual pad.
struct PhoneKeys {
  std::deque<Action> pending;
  double next = 0, retryAt=0;
  uint64_t closeFrame=0;
  int remaining=0;
  Action key = Count;
  void interrupt(double now) {
    pending.clear();
    remaining=0;
    if (key!=Count) { key=Count; next=now+.055; }
  }
  void close(double now,uint64_t frame) {
    interrupt(now);
    push(Cancel);
    closeFrame=frame;
    remaining=5;
    retryAt=now+.33;
  }
  void advance(double now,uint64_t frame,bool open,bool call) {
    if (!remaining) return;
    if (call || !open) { interrupt(now); return; }
    if (now<retryAt || frame==closeFrame || key!=Count || !pending.empty()) return;
    closeFrame=frame;
    retryAt=now+.32;
    --remaining;
    push(Cancel);
  }
  void push(Action a) {
    if (pending.size()<5) pending.push_back(a);
  }
  void confirm() {
    // Do not discard the last few rows of a quick swipe on confirmation.
    if (pending.size()<8) pending.push_back(Accept);
  }
  void select(Action a) {
    pending.clear();
    push(a);
  }
  Action sample(double now) {
    if (now >= next) {
      if (key != Count) {
        key = Count;
        next = now + .050;
      } else if (!pending.empty()) {
        key = pending.front();
        pending.pop_front();
        next = now + .085;
      }
    }
    return key;
  }
};

struct PhoneDrag {
  double x = 0, y = 0;
  bool moved = false;
  void step(double dx, double dy, PhoneKeys& keys) {
    x += dx;
    y += dy;
    if (std::max(std::abs(x), std::abs(y))>7) moved=true;
    if (std::max(std::abs(x), std::abs(y)) < 24) return;
    bool vertical = std::abs(y) >= std::abs(x);
    // Swiping a list upward reveals the next item. Horizontal swipes
    // select the neighbouring column on the phone keypad.
    double distance = vertical ? y : x;
    int steps = std::min(3,int(std::abs(distance)/24));
    for (int i=0; i<steps; ++i)
      keys.push(vertical ? (distance < 0 ? Down : Up) : (distance < 0 ? Left : Right));
    x = vertical ? 0 : std::fmod(distance,24.);
    y = vertical ? std::fmod(distance,24.) : 0;
    moved = true;
  }
};

// HUD_RADAR is drawn relative to the whole display. Keep its tap area
// circular in points, independent of render resolution and safe insets.
inline bool RadarHit(Layout mode, double x, double y, double w, double h) {
  return (mode!=Menu && !PhoneView(mode) && mode!=Scene) && w>0 && h>0 &&
         std::hypot(x-.083*w,y-.164*h) <= .107*h;
}
inline bool Visible(Layout l, Action a, bool expanded, bool gun, bool aiming, bool save, bool car = false, uint32_t hud = Weapons|CarWeapons|CanAct) {
  // HUD gestures have no independent disc or editor position.
  if (a==WeaponCycle || a==VehicleWeapon || a==LookBack) return false;
  if (a==Radio && Riding(l)) return !(hud&Disabled);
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
  if (l==DrivingPhone && KeepPedal(a)) return true;
  if (l==Swim) return a==Sprint || a==Jump || (a==Use && (car || (hud&PromptY))) || (a==Pickup && (hud&PromptLB));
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
  if (PhoneView(l)) return a==Accept || a==Cancel || a==Close || a==Nav ||
                          a==Dial || (a>=Up && a<=Right);
  if (l == Menu) return a == Nav;
  if (a == Call) return true;
  if (l == Vehicle)
    return a == Gas || a == Brake || a == SteerLeft || a == SteerRight || a == Handbrake ||
           a == Use || a == Horn || a == Camera ||
           a == DriveByLeft || a == DriveByRight;
  if (save) return a == Use;
  if (a==Use && (hud&PromptY)) return true;
  if (a==Jump && (hud&PromptX)) return true;
  if (a==Reload && ((hud&PromptB) || (!gun && (hud&InFight)))) return true;
  if (a==Pickup && (hud&PromptLB)) return true;
  if (!(hud&CanAct)) return a==Sprint && (hud&PromptA);
  if (a==ScopeZoom && (hud&Scope)) return aiming;
  return a==Attack || a==Sprint || (a==Use && car) ||
         (a==Pickup && (hud&CanPick)) ||
         (a==Aim && gun);
}
}  // namespace touch
