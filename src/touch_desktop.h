#pragma once
#include "touch_navigation.h"
#include <string_view>

namespace touch {
inline MenuPointer computerPointer;

// The frontend needs relative movement for map drags. The terminal uses
// absolute screen coordinates. A jump between two taps must not also
// reach GET_MOUSE_INPUT as a full-screen stick/mouse movement.
struct PointerPixels {
  int x,y,dx,dy;
  static PointerPixels from(Point p,int width,int height,int lastX,int lastY,bool desktop) {
    const int x=Point::pixel(p.x,width), y=Point::pixel(p.y,height);
    return {x,y,desktop ? 0 : x-lastX,desktop ? 0 : y-lastY};
  }
};

// GET_MOUSE_POSITION exposes coordinates in the script's centred frame.
// The HTML picker works on the screen. Clamp the pillar bars to the same
// edge a script would see, without applying the frame transform twice.
struct WebPoint {
  float x,y;
  static WebPoint script(Point p,float scale) {
    return {std::clamp(.5f+(float(p.x)-.5f)/scale,0.f,1.f),float(p.y)};
  }
  WebPoint screen(float scale) const {
    return {.5f+(x-.5f)*scale,y};
  }
};

// computermain uses the DRAW_SPRITE centre itself for hit testing.
// GET_MOUSE_INPUT is integrated as delta * frameSeconds * 15 / 300.
// HTML content has an absolute picker, so only steer into/out of the bar.
struct BrowserPointer {
  static constexpr float bar=.16f;
  WebPoint cursor{.5f,.5f};
  bool observed=false, stepped=false;
  int waits=0;
  void observe(float cx,float cy,float w,float h) {
    if (!(cx>=0 && cx<=1 && cy>=0 && cy<=1 && w>0 && w<.2 && h>0 && h<.2)) return;
    cursor={cx,cy};
    observed=true;
  }
  void step(WebPoint to,float seconds,int& dx,int& dy) {
    dx=dy=0;
    if (stepped || (to.y>bar && cursor.y>bar) ||
        !(seconds>0 && seconds<=1.f)) return;
    stepped=true;
    auto delta=[seconds](float d) {
      return int(std::clamp(std::round(d*20./seconds),-8192.,8192.));
    };
    dx=delta(to.x-cursor.x);
    dy=delta(to.y-cursor.y);
  }
  bool poll(MenuPointer& mouse,bool active,MenuPointer::Event& event,float scale) {
    if (!active) *this={};
    bool waiting=false;
    const bool live=mouse.pollWhen(active,event,true,[&](Point point) {
      using Press=MenuPointer::Press;
      const auto to=WebPoint::script(point,scale);
      if (to.y>bar && cursor.y>bar) return Press::Send;
      if (observed && to.y<=bar && cursor.y<=bar &&
          std::abs(to.x-cursor.x)<=.003f && std::abs(to.y-cursor.y)<=.003f)
        return Press::Send;
      if (++waits>=10) return Press::Drop;
      waiting=true;
      return Press::Wait;
    });
    if (!waiting) waits=0;
    observed=stepped=false;
    return live;
  }
};
// Mouse sampling and script natives run on the game thread.
inline BrowserPointer browserPointer;
struct BrowserTextures {
  unsigned ids[3]{};
  void remember(unsigned id,std::string_view name) {
    if (!id || id==~0u) return;
    constexpr std::string_view names[]={"mousepointer","mouselink","mousewait"};
    for (int i=0;i<3;++i) {
      if (name==names[i]) ids[i]=id;
      else if (ids[i]==id) ids[i]=0;
    }
  }
  bool cursor(unsigned id) const {
    return id && (id==ids[0] || id==ids[1] || id==ids[2]);
  }
};

// The browser is 4:3 inside the script's 16:9 frame. The coloured
// strips are outside the monitor, even on devices with extra pillar bars.
struct WebInput {
  enum class Area { Outside, Address, Toolbar, Page };
  bool native=false, returning=false;
  double issued=0;
  static Area area(Point p,float scale) {
    const auto at=WebPoint::script(p,scale);
    if (at.x<.125f || at.x>.875f) return Area::Outside;
    if (at.y>BrowserPointer::bar) return Area::Page;
    if (at.x>=.137f && at.x<=.604f && at.y>=.061f && at.y<=.121f) return Area::Address;
    return Area::Toolbar;
  }
  void observe(bool web,double now) {
    // An ignored command or a cancelled touch must not trap the user.
    // The next action still requires a new finger. Never repeat on a timer.
    if (!web || now-issued>1.25) returning=false;
  }
  bool tap(Area field,double now) {
    if (returning) return false;
    native=field==Area::Address;
    returning=field==Area::Outside;
    if (returning) issued=now;
    return returning;
  }
  bool keyboard() const { return !native && !returning; }
  bool shortcut(Point first,Point second,float scale) const {
    return keyboard() && area(first,scale)==Area::Page && area(second,scale)==Area::Page;
  }
};
// A fresh press is delivered once, even when the display and game clocks
// differ. Release on the first later game sample or when leaving the terminal.
struct DesktopCommand {
  Action key=Count;
  uint64_t sent=0;
  bool browserOnly=false;
  bool press(Action a,bool web=false) {
    if (key!=Count || (a!=Pause && a!=Pickup)) return false;
    key=a;
    browserOnly=web;
    return true;
  }
  Action sample(uint64_t frame,Cue cue=Cue::None,uint32_t hud=0,bool web=false) {
    if (!frame || (sent && sent!=frame) || (browserOnly && (!web || (hud&CopCar)))) *this={};
    // Latch the branch for this press, even if the prompt disappears.
    if (!sent && key==Pickup && (hud&CopCar) && cue==Cue::PoliceBack) key=Cancel;
    if (key!=Count) sent=frame;
    return key;
  }
};

// Some terminals show a login screen before the HTML viewport exists.
// Only bridge that interval after a confirmed terminal interaction.
struct ComputerSession {
  uint32_t started=0;
  bool armed=false, inside=false, restored=false;
  uint32_t restoredAt=0;
  bool sample(uint32_t now,bool allowed,bool html,bool pressed,bool controls) {
    if (!allowed) { *this={}; return false; }
    if (pressed) { started=now; armed=true; }
    if (now-started>1500) armed=false;
    // A viewport can outlive the session. Allow a short handover while
    // scripts restore player control, then stop intercepting gameplay.
    if (!html || !controls || pressed) restored=false;
    else if (!restored) { restored=true; restoredAt=now; }
    if (restored && now-restoredAt>=350) return inside=false;
    if (html || (armed && !controls)) { inside=true; armed=false; }
    else if (controls) inside=false;
    return inside;
  }
};

// Points are in UIKit units until dispatch. Defer a mouse press until
// the gesture is unambiguous, including for two touches in the same batch.
struct DesktopGesture {
  uintptr_t first=0,second=0;
  Point start{},other{},anchor{},secondAnchor{};
  double began=0,scrollY=0;
  bool scrolling=false,dragging=false,pair=false,invalid=false,margin=false;
  void begin(uintptr_t id,Point p,Point unit,double now,MenuPointer& mouse,bool outside=false) {
    if (!first && !second) {
      *this={};
      first=id; start=p; anchor=unit; began=now; scrollY=p.y;
      margin=outside;
      if (!margin) mouse.hover(unit);
    } else {
      if (pair || scrolling || dragging || outside || margin) invalid=true;
      if (dragging) mouse.cancel();
      pair=true;
      if (!second) { second=id; other=p; secondAnchor=unit; }
    }
  }
  void tick(double now,MenuPointer& mouse) {
    if (first && !margin && !pair && !scrolling && !dragging && now-began>=.30) {
      mouse.begin(anchor);
      dragging=true;
    }
  }
  void move(uintptr_t id,Point p,Point unit,double now,MenuPointer& mouse) {
    if (id!=first && id!=second) return;
    auto origin=id==first ? start : other;
    const double distance=std::hypot(p.x-origin.x,p.y-origin.y);
    if (pair || margin) { invalid|=distance>12; return; }
    tick(now,mouse);
    if (dragging) { mouse.move(unit); return; }
    if (distance>10) scrolling=true;
    if (!scrolling) return;
    const int lines=int((p.y-scrollY)/24.);
    if (lines) { mouse.zoom(anchor,lines); scrollY+=24.*lines; }
  }
  bool shortTap(uintptr_t id,Point p,double now) const {
    return id==first && !pair && !invalid && !dragging && !scrolling &&
           now-began<.30 && std::hypot(p.x-start.x,p.y-start.y)<=10;
  }
  bool end(uintptr_t id,Point p,Point unit,double now,MenuPointer& mouse) {
    if (id!=first && id!=second) return false;
    move(id,p,unit,now,mouse);
    if (id==first) first=0; else second=0;
    if (first || second) return false;
    const bool keyboard=pair && !invalid && now-began<.35;
    if (!margin && !pair && !scrolling) {
      if (!dragging) mouse.begin(anchor);
      mouse.end(dragging ? unit : anchor);
    }
    *this={};
    return keyboard;
  }
};
} // namespace touch
