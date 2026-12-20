#pragma once
#include "touch_profiles.h"
#include <deque>

namespace touch {

// A controller for the actual handset. Never guess a menu index, a cursor
// position or a contact from the number of button presses.
enum class PhonePhase { Hidden, Raising, Browse, Signal, Conversation };

struct Handset {
  PhonePhase phase=PhonePhase::Hidden;
  uint64_t lastFrame=0, edgeFrame=0;
  double observedAt=0, deadline=0, next=0;
  Action held=Count;
  std::deque<Action> queue;

  bool active() const { return phase!=PhonePhase::Hidden; }
  bool browsing() const { return phase==PhonePhase::Browse; }
  bool call() const { return phase==PhonePhase::Signal || phase==PhonePhase::Conversation; }
  bool idle() const { return queue.empty() && held==Count; }
  bool fresh(double now) const { return lastFrame && now-observedAt<.24; }

  static bool allowed(const Context& c) {
    return c.layout!=Menu && c.layout!=Scene && !(c.hud&Disabled);
  }
  static PhonePhase observed(const Context& c) {
    if (!allowed(c) || !c.phone) return PhonePhase::Hidden;
    if (c.call) return PhonePhase::Conversation;
    return c.phoneSignal ? PhonePhase::Signal : PhonePhase::Browse;
  }
  void cancelInput() {
    queue.clear();
    held=Count;
    edgeFrame=lastFrame;
    next=0;
  }
  bool observe(double now,const Context& c) {
    const bool stale=lastFrame && !fresh(now);
    if (lastFrame!=c.frame) {
      lastFrame=c.frame;
      observedAt=now;
    }
    auto actual=observed(c);
    if (phase==PhonePhase::Raising && actual==PhonePhase::Hidden &&
        allowed(c) && !stale && now<deadline) return false;
    if (actual==phase && !stale) return false;
    cancelInput();
    phase=actual;
    return true;
  }
  bool open(double now,const Context& c) {
    observe(now,c);
    if (active() || !allowed(c) || !fresh(now) || c.save) return false;
    phase=PhonePhase::Raising;
    deadline=now+1.25;
    cancelInput();
    return true;
  }
  void beginOpening() {
    if (phase!=PhonePhase::Raising || !idle()) return;
    edgeFrame=0;
    queue.push_back(Up);
  }
  bool matches(double now,const Context& c) const {
    return fresh(now) && (browsing() || call()) && observed(c)==phase;
  }
  bool press(Action a) {
    if (call()) {
      if (a!=Accept && a!=Cancel && !(phase==PhonePhase::Conversation && a==Down)) return false;
      if (!idle()) return false;
    } else if (!browsing()) return false;
    if (a==Cancel || a==Dial) queue.clear();
    if (a==Dial) a=Up;
    if (a!=Accept && a!=Cancel && !(a>=Up && a<=Right)) return false;
    // Bound scrolling latency. Reserve space for an intentional confirm.
    if (queue.size() >= (a==Accept ? 5u : 3u)) return false;
    queue.push_back(a);
    return true;
  }
  Action sample(double now,const Context& c) {
    if (!fresh(now) || !allowed(c) ||
        (phase==PhonePhase::Raising ? c.phone || now>=deadline : !matches(now,c))) {
      cancelInput();
      return Count;
    }
    // Every down and up edge must span a game poll, even on a 120 Hz panel.
    if (now<next || edgeFrame==c.frame) return held;
    if (held!=Count) {
      held=Count;
      next=now+.038;
      edgeFrame=c.frame;
    } else if (!queue.empty()) {
      held=queue.front();
      queue.pop_front();
      next=now+.060;
      edgeFrame=c.frame;
    }
    return held;
  }
};

inline bool OnHandset(double x,double y) {
  return x>=.785 && x<=1 && y>=.36 && y<=1;
}
inline bool PhoneControl(Action a,PhonePhase phase) {
  if (a==Pause || KeepPedal(a) || a==Collective) return true;
  if (phase==PhonePhase::Browse)
    return a==Accept || a==Cancel || a==Dial || (a>=Up && a<=Right);
  if (phase==PhonePhase::Signal || phase==PhonePhase::Conversation)
    return a==Accept || a==Cancel || (a==Down && phase==PhonePhase::Conversation);
  return false;
}

inline bool TransferToPhone(Layout from,Layout to,Action a,bool stick) {
  if (PhoneView(from)==PhoneView(to)) return false;
  const auto base=PhoneView(from) ? to : from;
  const auto panel=PhoneView(from) ? from : to;
  if (PhonePanel(base)!=panel) return false;
  if (stick) return base==Foot || base==Swim || base==Pilot || PhoneDriving(base);
  return (KeepPedal(a) && panel==DrivingPhone) || (a==Collective && panel==FlightPhone);
}
// Drag the centre like a thumb stick. Return to the middle to stop,
// then change direction without lifting. This never sends Select.
inline Action ThumbDirection(double dx,double dy,Action prior) {
  if (std::hypot(dx,dy)<(prior==Count ? 18. : 11.)) return Count;
  if (prior!=Count && std::abs(std::abs(dx)-std::abs(dy))<5) return prior;
  return std::abs(dx)>std::abs(dy) ? (dx>0 ? Right : Left) : (dy>0 ? Down : Up);
}

struct PhoneStroke {
  enum Axis { None, Vertical, Horizontal } axis=None;
  double x=0,y=0;
  bool moved=false;
  void step(double dx,double dy,Handset& phone) {
    x+=dx; y+=dy;
    if (std::hypot(x,y)>9.) moved=true;
    if (axis==None) {
      if (std::max(std::abs(x),std::abs(y))<21.) return;
      axis=std::abs(y)>=std::abs(x) ? Vertical : Horizontal;
    }
    double& travel=axis==Vertical ? y : x;
    const int steps=std::min(3,int(std::abs(travel)/21.));
    for (int i=0;i<steps;++i)
      phone.press(axis==Vertical ? (travel<0 ? Down : Up) : (travel<0 ? Left : Right));
    if (steps) travel=std::fmod(travel,21.);
  }
};

// A repeat is legal only while the original finger is still on its key.
inline double PhoneRepeat(Action a,bool first) {
  if (a==Cancel) return first ? .52 : .32;
  if (a>=Up && a<=Right) return first ? .38 : .135;
  return 0;
}
} // namespace touch
