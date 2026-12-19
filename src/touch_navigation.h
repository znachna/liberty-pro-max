#pragma once

#include "touch_layout.h"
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
  struct Event { Point point; bool down; };
  std::mutex mutex;
  std::deque<Event> pending;
  bool tracking = false, pressed = false;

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
    if (!pending.empty() && pending.back().down) pending.back().point = p;
    else pending.push_back({p,true});
  }
  void end(Point p) {
    std::lock_guard lock(mutex);
    if (tracking) pending.push_back({p,false});
    tracking = false;
  }
  void cancel() {
    std::lock_guard lock(mutex);
    tracking = false;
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

// Separate presses and releases so fast swipes and repeated taps don't
// merge into one long press as they did on the virtual pad.
struct PhoneKeys {
  std::deque<Action> pending;
  double next = 0;
  Action key = Count;
  void push(Action a) {
    if (pending.size() < 6) pending.push_back(a);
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
    if (std::max(std::abs(x), std::abs(y)) < 29) return;
    bool vertical = std::abs(y) >= std::abs(x);
    // Swiping a list upward reveals the next item. Horizontal swipes
    // select the neighbouring column on the phone keypad.
    double distance = vertical ? y : x;
    int steps = std::min(4,int(std::abs(distance)/29));
    for (int i=0; i<steps; ++i)
      keys.push(vertical ? (distance < 0 ? Down : Up) : (distance < 0 ? Left : Right));
    x = vertical ? 0 : std::fmod(distance,29.);
    y = vertical ? std::fmod(distance,29.) : 0;
    moved = true;
  }
};

// HUD_RADAR is drawn relative to the whole display. Keep its tap area
// circular in points, independent of render resolution and safe insets.
inline bool RadarHit(Layout mode, double x, double y, double w, double h) {
  return (mode==Foot || mode==Vehicle) && w>0 && h>0 &&
         std::hypot(x-.083*w,y-.164*h) <= .107*h;
}
inline bool Visible(Layout l, Action a, bool expanded, bool gun, bool aiming, bool save, bool car = false) {
  if (a == Pause || a == More || expanded) return true;
  if (l == Phone) return a == Accept || a == Cancel || a == Close || a == Nav;
  if (l == Menu) return a == Nav;
  if (a == Call) return true;
  if (l == Vehicle)
    return a == Gas || a == Brake || a == SteerLeft || a == SteerRight || a == Handbrake ||
           a == Use || a == Horn || a == LookBack || a == Camera ||
           a == DriveByLeft || a == DriveByRight || a == VehicleWeapon;
  if (save) return a == Use;
  return a == Attack || a == Sprint || (a == Use && car && !aiming) || a == WeaponCycle ||
         (a == Aim && gun) || (aiming && gun && a == Cover);
}
}  // namespace touch
