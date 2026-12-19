// Touch controls on the iPad: an overlay on the game's view that drives a
// virtual gamepad, which the game reads like any other (xinput.cpp). One
// layout on foot, one in a vehicle, one in the menus (bench.cpp says which).
// The left half of the screen is a stick that appears under the finger, the
// right half moves the camera, the rest are buttons. A real controller hides
// it all and takes the virtual one's place; GTAIV_TOUCH=0 turns it off.

#import <UIKit/UIKit.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <unordered_map>
#include <cstdio>
#include "option.h"
#include "touch_controls.h"
#include "touch_navigation.h"
#include "touch_world.h"

namespace {

using namespace touch;
struct Context {
  Layout layout;
  Weapon weapon;
  bool save, phone, call;
};
std::atomic<Context> g_context{{Menu, Weapon::Other, false, false, false}};
constexpr int A = SDL_GAMEPAD_BUTTON_SOUTH, B = SDL_GAMEPAD_BUTTON_EAST, X = SDL_GAMEPAD_BUTTON_WEST,
              Y = SDL_GAMEPAD_BUTTON_NORTH, LS = SDL_GAMEPAD_BUTTON_LEFT_STICK,
              RS = SDL_GAMEPAD_BUTTON_RIGHT_STICK, LB = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
              RB = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, UP = SDL_GAMEPAD_BUTTON_DPAD_UP,
              RIGHT = SDL_GAMEPAD_BUTTON_DPAD_RIGHT, START = SDL_GAMEPAD_BUTTON_START,
              BACK = SDL_GAMEPAD_BUTTON_BACK;

int PadButton(Action action) {
  switch (action) {
    case Sprint: case Accept: return A;
    case Reload: case Cancel: return B;
    case Jump: case VehicleWeapon: return X;
    case Use: return Y;
    case Pickup: case Prev: case DriveBy: case DriveByLeft: case DriveByRight: return LB;
    case Cover: case Next: case Handbrake: return RB;
    case Crouch: case Horn: return LS;
    case LookBack: return RS;
    case Pause: return START;
    case Camera: return BACK;
    case Up: return UP;
    case Down: return SDL_GAMEPAD_BUTTON_DPAD_DOWN;
    case Left: return SDL_GAMEPAD_BUTTON_DPAD_LEFT;
    case Right: return RIGHT;
    default: return -1;
  }
}

Sint16 Axis(CGFloat v) { return Sint16(std::clamp(v, -1.0, 1.0) * 32767); }

SDL_Joystick* g_pad = nullptr;

void AttachPad() {
  if (g_pad) return;
  SDL_VirtualJoystickDesc d;
  SDL_INIT_INTERFACE(&d);
  d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  d.naxes = SDL_GAMEPAD_AXIS_COUNT;
  d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
  d.name = "Touch Controls";
  const SDL_JoystickID id = SDL_AttachVirtualJoystick(&d);
  g_pad = id ? SDL_OpenJoystick(id) : nullptr;
  if (!g_pad) {
    if (id) SDL_DetachVirtualJoystick(id);
    SDL_Log("touch controls: %s", SDL_GetError());
  }
}

void DetachPad() {
  if (!g_pad) return;
  const SDL_JoystickID id = SDL_GetJoystickID(g_pad);
  SDL_CloseJoystick(g_pad);
  SDL_DetachVirtualJoystick(id);
  g_pad = nullptr;
}

bool RealPad() {
  int n = 0;
  SDL_JoystickID* ids = SDL_GetGamepads(&n);
  bool real = false;
  for (int i = 0; ids && i < n; i++) real = real || !SDL_IsJoystickVirtual(ids[i]);
  SDL_free(ids);
  return real;
}

}  // namespace

namespace {
NSString* const layoutKey = @"TouchPositionsV1";
NSString* Key(Layout mode, Action a) {
  return [NSString stringWithFormat:@"%d.%d", int(mode), int(a)];
}
bool Russian() {
  const char* lang = std::getenv("GTAIV_LANG_ID");
  return lang ? std::strtol(lang, nullptr, 0) == 0x419 :
                [NSLocale.preferredLanguages.firstObject hasPrefix:@"ru"];
}
bool Arrow(Action a) {
  return a == SteerLeft || a == SteerRight || (a >= Up && a <= Right);
}
bool Primary(Action a) {
  return a == Sprint || a == Attack || a == WeaponCycle || a == VehicleWeapon || a == SteerLeft || a == SteerRight ||
         a == Gas || a == Brake || a == Handbrake || a == DriveByLeft || a == DriveByRight ||
         a == LookBack || a == Use || a == Horn || a == Camera;
}
// Draw the pedals locally so the two shapes remain distinct on all OS versions.
UIImage* Pedal(CGFloat d, bool gas) {
  UIGraphicsImageRenderer* renderer = [[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(d,d)];
  return [renderer imageWithActions:^(UIGraphicsImageRendererContext* ctx) {
    CGContextRef cg = ctx.CGContext;
    const CGFloat w = d*(gas ? .55 : .96), h = d*(gas ? .94 : .55);
    const CGRect rect = CGRectMake((d-w)/2,(d-h)/2,w,h);
    UIBezierPath* plate = [UIBezierPath bezierPathWithRoundedRect:rect cornerRadius:.1*d];
    [UIColor.whiteColor setFill];
    [plate fill];
    CGContextSetBlendMode(cg,kCGBlendModeClear);
    const int nx = gas ? 2 : 4, ny = gas ? 4 : 2;
    for (int y=1;y<=ny;++y) for (int x=1;x<=nx;++x) {
      const CGFloat cx=rect.origin.x+w*x/(nx+1), cy=rect.origin.y+h*y/(ny+1);
      CGContextFillEllipseInRect(cg,CGRectMake(cx-.049*d,cy-.049*d,.098*d,.098*d));
    }
  }];
}
void Decorate(UIView* v, const Button& b, Weapon weapon, bool save, bool aimingNow, bool compact = false) {
  const bool ru = Russian();
  NSString* title = ru ? @(b.ru) : @(b.en);
  NSString* icon = @(b.symbol);
  NSString* pad = @(b.pad);
  const bool melee = weapon == Weapon::Melee;
  const bool saving = save && b.action == Use;
  if (saving) {
    title = ru ? @"Сохранить" : @"Save";
    icon = @"bed.double.fill";
  } else if (Throwable(weapon) && b.action==Attack) {
    title=ru ? @"Бросить" : @"Throw";
    icon=@"figure.throw";
  } else if (melee && b.action == Attack) {
    title = ru ? @"Удар" : @"Punch";
    icon = @"figure.boxing";
    pad = @"B";
  } else if (melee && b.action == Reload) {
    title = ru ? @"Пинок" : @"Kick";
    icon = @"figure.kickboxing";
    pad = @"X";
  } else if (melee && b.action == Sprint && aimingNow) {
    title = ru ? @"Уворот" : @"Dodge";
    icon = @"figure.fencing";
  } else if (b.action == Aim && aimingNow && weapon == Weapon::Gun && OptionOn("GTAIV_MANUAL_TARGET_SWITCH",false)) {
    title = ru ? @"‹ Цель ›" : @"‹ Target ›";
    icon = @"scope";
  }
  v.accessibilityLabel = title;
  UIColor* white = UIColor.whiteColor;
  const CGFloat d = v.bounds.size.width;
  const bool primary = compact && Primary(b.action);
  v.layer.cornerRadius = compact && (b.action == WeaponCycle || b.action == VehicleWeapon) ? d * .18 : d / 2;
  v.layer.borderWidth = saving ? 2.5 : 1.3;
  v.layer.borderColor = (saving ? UIColor.systemYellowColor : [white colorWithAlphaComponent:.85]).CGColor;
  v.backgroundColor = saving ? [UIColor colorWithRed:.43 green:.29 blue:0 alpha:.92] :
      [UIColor colorWithWhite:.035 alpha:.56];
  if (primary) {
    v.layer.borderWidth = d * .054;
    v.layer.borderColor = UIColor.blackColor.CGColor;
    v.backgroundColor = [UIColor colorWithWhite:0 alpha:.15];
  }
  for (UIView* child in v.subviews) [child removeFromSuperview];
  UIImage* glyph = b.action==Gas || b.action==Brake ? Pedal(d,b.action==Gas) : [UIImage systemImageNamed:icon];
  if (!glyph && b.action==Use) glyph = [UIImage systemImageNamed:@"rectangle.portrait.and.arrow.right"];
  if (!glyph && b.action==Horn) glyph = [UIImage systemImageNamed:@"speaker.wave.2.fill"];
  const bool large = Arrow(b.action) || b.action == Pause || b.action == More ||
      (compact && !saving && b.action != Accept && b.action != Cancel && b.action != Close);
  if (glyph) {
    UIImageView* iv = [[UIImageView alloc] initWithImage:glyph];
    iv.tintColor = white;
    iv.contentMode = UIViewContentModeScaleAspectFit;
    if (primary) {
      iv.layer.shadowColor = UIColor.blackColor.CGColor;
      iv.layer.shadowOffset = CGSizeZero;
      iv.layer.shadowOpacity = 1;
      iv.layer.shadowRadius = 2;
    }
    iv.frame = primary ? CGRectInset(v.bounds,d*.155,d*.155) :
               large ? CGRectInset(v.bounds, d * .25, d * .25) :
                       CGRectMake(.25*d, .15*d, .5*d, .37*d);
    [v addSubview:iv];
  }
  if (!large || !glyph) {
    UILabel* name = [UILabel new];
    name.textColor = white;
    name.textAlignment = NSTextAlignmentCenter;
    name.text = title;
    name.font = [UIFont systemFontOfSize:std::clamp(d * .195, 11., 17.) weight:UIFontWeightSemibold];
    name.frame = CGRectMake(.075*d, (glyph ? .51 : .3)*d, .85*d, .3*d);
    name.adjustsFontSizeToFitWidth = YES;
    [v addSubview:name];
  }
  if (pad.length && !large && (!compact || b.action == Use)) {
    UILabel* hint = [UILabel new];
    hint.text = pad;
    hint.textAlignment = NSTextAlignmentCenter;
    hint.textColor = UIColor.blackColor;
    hint.backgroundColor = saving ? UIColor.systemYellowColor : white;
    const CGFloat h = std::clamp(d * .24, 14., 21.);
    hint.layer.cornerRadius = h/2;
    hint.clipsToBounds = YES;
    hint.font = [UIFont systemFontOfSize:h*.68 weight:UIFontWeightBold];
    hint.frame = CGRectMake(.75*d, .02*d, pad.length > 1 ? 1.35*h : h, h);
    [v addSubview:hint];
  }
}

// The editor and the live overlay share sizing, safe-area offsets and hit targets.
CGRect Usable(UIView* v) {
  CGRect area = UIEdgeInsetsInsetRect(v.bounds, v.safeAreaInsets);
  return CGRectInset(area, 5, 5);
}
CGPoint Clamp(CGPoint p, CGRect area, CGFloat r) {
  return CGPointMake(std::clamp(p.x, CGRectGetMinX(area)+r, CGRectGetMaxX(area)-r),
                     std::clamp(p.y, CGRectGetMinY(area)+r, CGRectGetMaxY(area)-r));
}
UIView* Disc(UIView* host, const Button& b, Layout mode, NSDictionary* positions) {
  CGRect area = Usable(host);
  const auto [x,y,r] = Place(mode,b,area.size.width,area.size.height);
  UIView* v = [[UIView alloc] initWithFrame:CGRectMake(0,0,2*r,2*r)];
  v.userInteractionEnabled = NO;
  v.isAccessibilityElement = YES;
  v.accessibilityTraits = UIAccessibilityTraitButton;
  v.tag = b.action;
  NSArray* xy = positions[Key(mode,b.action)];
  v.center = xy.count == 2 ? Clamp(CGPointMake(area.origin.x + [xy[0] doubleValue]*area.size.width,
                                               area.origin.y + [xy[1] doubleValue]*area.size.height),area,r) :
                             CGPointMake(area.origin.x+x,area.origin.y+y);
  v.alpha = .82;
  return v;
}

struct Track {
  Action action = Count;
  bool map = false, multi = false, dragging = false;
  bool radar = false, stick = false, swiped = false, pointer = false, scroll = false, tapOnly = false;
  PhoneDrag drag;
  CGPoint start{}, last{}, at{};
  double began = 0;
};
}  // namespace

@interface GtaivTouchView : UIView
- (void)tick;
- (void)releaseAll;
@end

@implementation GtaivTouchView {
  std::unordered_map<void*, Track> _tracks;
  UIView* _buttons[Count];
  double _until[Count];
  Layout _layout;
  Weapon _weapon;
  bool _save, _enabled, _manual, _aiming, _showPhone, _phoneCall;
  bool _expanded, _wasPhone, _onCall;
  double _openingUntil, _nextBack, _enterAt;
  unsigned _backs;
  PhoneKeys _phoneKeys;
  MapZoom _zoom;
  uint32_t _hud;
  RunGesture _run;
  CarHint _car;
  UIImageView* _carArrow;
  float _steering;
  Combat _combat;
  UIView *_ring, *_knob;
  CGRect _area;
  CGFloat _lookX, _lookY, _radius;
  CFTimeInterval _lastTick;
}

- (instancetype)initWithFrame:(CGRect)frame {
  if ((self = [super initWithFrame:frame])) {
    self.multipleTouchEnabled = YES;
    self.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _enabled = OptionOn("GTAIV_AUTO_AIM",false) && !OptionOn("GTAIV_NET_LAN",false);
    _manual = _enabled && OptionOn("GTAIV_MANUAL_TARGET_SWITCH",false);
    _carArrow = [[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"arrowtriangle.down.fill"]];
    _carArrow.bounds = CGRectMake(0,0,15,12);
    _carArrow.tintColor = UIColor.whiteColor;
    _carArrow.userInteractionEnabled = NO;
    _carArrow.layer.shadowColor = UIColor.blackColor.CGColor;
    _carArrow.layer.shadowOpacity = 1;
    _carArrow.layer.shadowRadius = 2;
    _carArrow.layer.shadowOffset = CGSizeZero;
    _carArrow.hidden = YES;
    [self addSubview:_carArrow];
    _ring = [UIView new];
    _knob = [UIView new];
    for (UIView* v in @[_ring, _knob]) {
      v.userInteractionEnabled = NO;
      v.layer.borderColor = UIColor.blackColor.CGColor;
      v.backgroundColor = v == _ring ? UIColor.clearColor : UIColor.whiteColor;
      v.alpha = v == _ring ? .83 : .98;
      v.hidden = YES;
      [self addSubview:v];
    }
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(resign:)
      name:UIApplicationWillResignActiveNotification object:nil];
  }
  return self;
}

- (void)resign:(NSNotification*)note { [self releaseAll]; }

- (void)releaseAll {
  _tracks.clear();
  _zoom = {};
  menuPointer.cancel();
  world.clear();
  _steering = 0;
  _enterAt = 0;
  _carArrow.hidden = YES;
  _phoneKeys = {};
  _backs = 0;
  touch::running = false;
  _run = {};
  std::fill_n(_until, Count, 0.);
  _combat = {};
  touch::aiming = false;
  touch::switchTarget = 0;
  _ring.hidden = _knob.hidden = YES;
  _lookX = _lookY = 0;
  if (!g_pad) return;
  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i) SDL_SetJoystickVirtualButton(g_pad,i,false);
  for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i)
    SDL_SetJoystickVirtualAxis(g_pad,i,i >= SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? Trigger(false) : 0);
}

- (void)refresh {
  const bool phone = _layout == Phone && _phoneCall;
  for (const auto& b : Buttons(_layout)) {
    UIView* v = _buttons[b.action];
    v.hidden = !Visible(_layout,b.action,_expanded,_weapon != Weapon::Melee,_aiming,_save,_car.nearby,_hud);
    if (b.action==Dial && (!phone || _onCall)) v.hidden=YES;
    if (phone && (b.action==More || (_onCall && Arrow(b.action)))) v.hidden=YES;
    if (_layout == Phone && !phone && (b.action == More || b.action == Close)) v.hidden = YES;
    if (phone && _onCall && (b.action == Accept || b.action == Close)) v.hidden = YES;
    if (v.hidden) continue;
    Button shown = b;
    if (_layout == Foot && b.action == Attack && _weapon == Weapon::Melee) shown.symbol = "figure.boxing";
    if (b.action==Pickup && (_hud&Brick)) {
      shown.en="Take brick"; shown.ru="Взять кирпич";
    }
    if (b.action==Cover && (_hud&InCover)) {
      shown.en="Leave"; shown.ru="Выйти"; shown.symbol="rectangle.portrait.and.arrow.right";
    }
    if (b.action == More && _expanded) shown.symbol = "xmark";
    if (b.action == Use && _layout == Foot && !_save && _car.nearby) { shown.symbol = "car.side.fill"; shown.en = "Enter"; shown.ru = "Сесть"; }
    if (phone && b.action == Cancel && _onCall) {
      shown.en = "Hang up";
      shown.ru = "Отбой";
    }
    const bool label = b.action==Pickup || b.action==Dial || (b.action==Attack && Throwable(_weapon));
    Decorate(v,shown,_weapon,_save,_aiming,!_expanded && !label);
    if (phone && b.action == Accept) v.backgroundColor = [UIColor colorWithRed:.04 green:.52 blue:.29 alpha:.95];
    if (phone && b.action == Cancel) v.backgroundColor = [UIColor colorWithRed:.78 green:.15 blue:.2 alpha:.95];
  }

}

- (touch::Point)normalized:(CGPoint)p {
  return touch::Point::normalize(p.x,p.y,self.bounds.size.width,self.bounds.size.height);
}

- (void)show:(Layout)layout {
  [self releaseAll];
  if (_layout != layout) _expanded = layout == Phone && !_phoneCall;
  _layout = layout;
  std::fprintf(stderr, "touch: layout=%s\n", layout == Menu ? "menu" : layout == Vehicle ? "vehicle" :
               layout == Foot ? "foot" : _phoneCall ? "phone" : "navigation");
  _area = Usable(self);
  _radius = StickRadius(self.bounds.size.height);
  _ring.layer.borderWidth = _radius * .115;
  _knob.layer.borderWidth = _radius * .06;
  for (int i=0; i<Count; ++i) {
    [_buttons[i] removeFromSuperview];
    _buttons[i] = nil;
  }
  NSDictionary* positions = [NSUserDefaults.standardUserDefaults dictionaryForKey:layoutKey];
  for (const auto& b : Buttons(layout)) {
    UIView* v = Disc(self,b,layout,positions);
    _buttons[b.action] = v;
    [self insertSubview:v belowSubview:_ring];
  }
  [self refresh];
}

// Leave the action at thumb height. Only the rim marker turns with the camera.
- (void)placeCar {
  _carArrow.hidden = YES;
  if (_layout != Foot || _expanded || _save || !_car.nearby) return;
  UIView* button = _buttons[Use];
  if (button.hidden || !_car.bearing) return;
  const CGFloat r = button.bounds.size.width/2 + 6;
  const CGFloat dx = _car.direction.x, dy = _car.direction.y;
  _carArrow.center = CGPointMake(button.center.x+r*dx, button.center.y+r*dy);
  _carArrow.transform = CGAffineTransformMakeRotation(-std::atan2(dx,dy));
  _carArrow.hidden = NO;
}

- (Action)hit:(CGPoint)p {
  Action best = Count;
  double score = 1.15;
  for (const auto& b : Buttons(_layout)) {
    UIView* v = _buttons[b.action];
    if (v.hidden) continue;
    CGFloat dist = std::hypot(p.x-v.center.x, p.y-v.center.y)/(v.bounds.size.width*.5);
    if (dist < score) { best = b.action; score = dist; }
  }
  return best;
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  if (CGRectIsEmpty(_area) || !g_pad) return;
  const double now = CACurrentMediaTime();
  for (UITouch* finger in touches) {
    Track t;
    t.start = t.last = t.at = [finger locationInView:self];
    t.began = now;
    t.action = [self hit:t.at];
    if (t.action==Count && (_layout==Foot || _layout==Vehicle) && (_hud&Messages) &&
        MessageHit([self normalized:t.at])) t.action=Call;
    if (t.action == Count && (_hud&Radar) && RadarHit(_layout==Phone ? Foot : _layout,t.at.x,t.at.y,self.bounds.size.width,self.bounds.size.height)) {
      t.radar = true;
      _tracks[(__bridge void*)finger] = t;
      continue;
    }
    if (t.action == More || (t.action == Nav && _layout == Menu)) {
      _expanded = !_expanded;
      [self refresh];
      continue;
    }
    if (t.action == Count && _layout == Menu) {
      const auto point = [self normalized:t.at];
      auto other=std::find_if(_tracks.begin(),_tracks.end(),[](const auto& e){return e.second.pointer;});
      t.pointer=true;
      t.map=(_hud&CityMap) && MapContent(point);
      if (other!=_tracks.end()) {
        auto& first=other->second;
        if (!t.map || !first.map || first.multi) continue;
        first.multi=t.multi=true;
        menuPointer.cancel();
        _zoom={};
        _zoom.update(std::hypot(first.at.x-t.at.x,first.at.y-t.at.y),(first.at.y+t.at.y)/2);
      } else if (!t.map) menuPointer.begin(point);
    }
    if (_layout == Phone && _phoneCall) {
      if (t.action==Dial) {
        _backs=0;
        _phoneKeys.select(Up);
        continue;
      }
      if (t.action == Close) {
        _phoneKeys.select(Cancel);
        _backs = 5;
        _nextBack = now + .27;
        continue;
      }
      if (t.action == Accept || t.action == Cancel || Arrow(t.action)) {
        _backs = 0;
        if (Arrow(t.action)) _phoneKeys.push(t.action);
        else if (t.action==Accept && !_onCall) _phoneKeys.confirm();
        else _phoneKeys.select(t.action);
        continue;
      }
      t.scroll = !_onCall && t.action == Count;
    }
    t.stick = !t.pointer && !t.scroll && t.action == Count && t.at.x < CGRectGetMidX(self.bounds);
    if (t.stick && std::any_of(_tracks.begin(), _tracks.end(), [](const auto& e){ return e.second.stick; })) {
      if (_layout != Foot || !_enabled || _weapon != Weapon::Gun) continue;
      t.stick = false;
      t.tapOnly = true;
    }
    if (t.stick) {
      _ring.bounds = CGRectMake(0,0,2*_radius,2*_radius);
      _ring.layer.cornerRadius = _radius;
      _knob.bounds = CGRectMake(0,0,_radius*.64,_radius*.64);
      _knob.layer.cornerRadius = _radius*.32;
      _ring.center = _knob.center = t.at;
      _ring.hidden = _knob.hidden = NO;
    }
    if (t.action == Attack || (_layout == Foot && t.action == Reload && _weapon == Weapon::Melee)) {
      _run = {};
      _combat.begin(now,_weapon,_enabled,_aiming,t.action == Reload);
    }
    if (t.action == Sprint && _layout == Foot) {
      if (std::any_of(_tracks.begin(),_tracks.end(),[](const auto& e){return e.second.action == Sprint;}))
        continue;
      if (_run.begin(now,!_aiming && !_save)) _until[Jump] = now + .105;
    }
    if (t.action == Call || t.action == Nav) {
      _showPhone = _layout != Phone;
      _phoneCall = t.action == Call;
      _openingUntil = now + 1.25;
      const auto game = g_context.load();
      [self show:_showPhone ? Phone : game.layout];
      if (_phoneCall && !game.phone) _phoneKeys.push(Up);
      return;
    }
    if (t.action==Use && _layout==Foot && _car.nearby && !_save && _aiming) {
      // Y can be an alternate strike while locked on. Release the aim
      // input before issuing a single, separate vehicle entry press.
      world.clear();
      _combat={};
      _run={};
      std::erase_if(_tracks,[](const auto& e) {
        const auto a=e.second.action;
        return a==Aim || a==Attack || a==Reload || a==RawTrigger;
      });
      _until[RawTrigger]=_until[Reload]=_until[Use]=0;
      _enterAt=now+.10;
      continue;
    }
    if (_save && t.action == Use) {
      _showPhone = true;
      _phoneCall = false;
      [self show:Phone];
      _until[Use] = now + .1;
      return;
    }
    if (t.action != Count && t.action != Aim && t.action != WeaponCycle && t.action != Radio &&
        t.action != Attack && t.action != SteerLeft && t.action != SteerRight)
      _until[t.action] = now + .082;
    _tracks[(__bridge void*)finger] = t;
  }
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  for (UITouch* finger in touches) {
    auto it = _tracks.find((__bridge void*)finger);
    if (it == _tracks.end()) continue;
    Track& t = it->second;
    CGPoint prev = t.at;
    t.at = [finger locationInView:self];
    if (t.pointer) {
      if (t.map && !(_hud&CityMap)) { menuPointer.cancel(); continue; }
      if (t.multi) {
        for (const auto& [key,f] : _tracks) {
          if (&f==&t || !f.multi) continue;
          CGPoint mid=CGPointMake((f.at.x+t.at.x)/2,(f.at.y+t.at.y)/2);
          const int steps=_zoom.update(std::hypot(f.at.x-t.at.x,f.at.y-t.at.y),mid.y);
          if (steps) menuPointer.zoom([self normalized:mid],steps);
          break;
        }
      } else {
        if (t.map && !t.dragging && std::hypot(t.at.x-t.start.x,t.at.y-t.start.y)>9) {
          t.dragging=true;
          menuPointer.begin([self normalized:t.start]);
        }
        if (!t.map || t.dragging) menuPointer.move([self normalized:t.at]);
      }
      continue;
    }
    if (t.scroll) {
      t.drag.step(t.at.x-prev.x,t.at.y-prev.y,_phoneKeys);
      continue;
    }
    const auto dx = t.at.x - t.start.x, dy = t.at.y - t.start.y;
    if (t.action == Count && std::hypot(dx,dy) > 16) t.swiped = true;
    if (t.action == Aim && _manual && _weapon == Weapon::Gun && !t.swiped &&
        std::abs(dx) > 30 && std::abs(dx) > std::abs(dy)) {
      _combat.latched = true;
      touch::switchTarget = dx < 0 ? -1 : 1;
      t.swiped = true;
    }
    if (Arrow(t.action) || t.action == Gas || t.action == Brake) {
      const Action hit = [self hit:t.at];
      if ((Arrow(t.action) && Arrow(hit)) || ((hit == Gas || hit == Brake) && (t.action == Gas || t.action == Brake))) {
        _until[t.action] = 0;
        t.action = hit;
      }
    }
  }
}

- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  const auto now = CACurrentMediaTime();
  for (UITouch* finger in touches) {
    auto it = _tracks.find((__bridge void*)finger);
    if (it == _tracks.end()) continue;
    const Track t = it->second;
    _tracks.erase(it);
    const CGPoint end = [finger locationInView:self];
    if (t.radar) {
      if (!t.swiped && now-t.began<.4 && std::hypot(end.x-t.start.x,end.y-t.start.y)<=16)
        _until[Pause] = now+.105;
      continue;
    }
    if (t.pointer) {
      if (t.multi) continue;
      if (!t.map || t.dragging) menuPointer.end([self normalized:end]);
      else if ((_hud&CityMap) && std::hypot(end.x-t.start.x,end.y-t.start.y)<=9)
        menuPointer.mark([self normalized:end]);
      continue;
    }
    if (t.scroll) {
      if (_onCall) continue;
      if (!t.drag.moved && now-t.began < .4 && std::hypot(end.x-t.start.x,end.y-t.start.y)<14)
        _phoneKeys.confirm();
      continue;
    }
    if (t.stick) _ring.hidden = _knob.hidden = YES;
    if (t.action == Sprint)
      _run.end(now,now-t.began,!_aiming && std::hypot(end.x-t.start.x,end.y-t.start.y)<22);
    if (t.action == Aim && !t.swiped) {
      _combat.latched = !_combat.latched;
      if (!_combat.latched) world.clear();
    }
    if (_layout==Foot && t.action==Count && !t.swiped && now-t.began<.36 &&
        std::hypot(end.x-t.start.x,end.y-t.start.y)<=16) {
      if (_enabled && _weapon==Weapon::Gun) {
        const auto p=[self normalized:end];
        world.tap({float(p.x),float(p.y)},float(self.bounds.size.width/self.bounds.size.height));
      } else if (_combat.latched) _combat.latched=false;
    }
    if (t.action==WeaponCycle && _weapon==Weapon::Gun && now-t.began>=.38 &&
        std::hypot(end.x-t.start.x,end.y-t.start.y)<20) {
      _until[Reload] = now+.105;
      continue;
    }
    if (t.action == WeaponCycle || t.action == Radio) {
      _until[end.x-t.start.x < -22 ? Left : Right] = now + .095;
      const bool keep = _combat.latched && _weapon == Weapon::Gun;
      _combat = {};
      _combat.latched = keep;
      world.clear();
    }
  }
}

- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  [self releaseAll];
}

- (void)tick {
  const auto context = g_context.load();
  const double now = CACurrentMediaTime();
  const bool callChanged = _onCall != context.call;
  _onCall = context.call;
  if (callChanged) {
    _phoneKeys = {};
    _backs = 0;
  }
  if (context.layout == Menu) {
    _showPhone = _phoneCall = false;
  } else if (context.phone && !_wasPhone) {
    _showPhone = _phoneCall = true;
  } else if (_phoneCall && !context.phone && (_wasPhone || now > _openingUntil)) {
    _showPhone = _phoneCall = false;
  }
  _wasPhone = context.phone && context.layout != Menu;
  const Layout mode = _showPhone ? Phone : context.layout;
  const Weapon weapon = mode == Foot ? context.weapon : Weapon::Other;
  const bool save = mode == Foot && context.save;
  const auto car = mode == Foot ? world.nearby() : CarHint{};
  const auto hud=touch::hudFlags.load();
  if ((_hud^hud)&CityMap) {
    menuPointer.cancel();
    std::erase_if(_tracks,[](const auto& e){ return e.second.pointer; });
  }
  const bool changed = hud!=_hud || _weapon != weapon || save != _save || car.nearby != _car.nearby;
  _hud=hud;
  _car = car;
  if (_weapon != weapon) {
    world.clear();
    // A held punch must never become a gunshot or a thrown grenade.
    _combat = {};
    _until[Reload] = 0;
    if (weapon==Weapon::Object) _until[Pickup]=0;
    _until[Jump] = 0;
    _run = {};
    for (auto it = _tracks.begin(); it != _tracks.end();) {
      const Action a = it->second.action;
      if (a == Attack || a == Reload || a == RawTrigger || (weapon==Weapon::Object && a==Pickup)) it = _tracks.erase(it);
      else ++it;
    }
  }
  _weapon = weapon;
  _save = save;
  if (mode != _layout || !CGRectEqualToRect(Usable(self),_area)) [self show:mode];
  else if (changed || callChanged) [self refresh];
  if (weapon==Weapon::Gun && _enabled) {
    if (world.takeMiss()) { _combat.latched=false; world.clear(); }
    else if (world.latch()) _combat.latched=true;
  }
  const double dt = std::clamp(now-_lastTick,1./240,1./20);
  _lastTick = now;
  if (_enterAt && now>=_enterAt) {
    if (mode==Foot && !save && _car.nearby && !_aiming && !_combat.latched &&
        (_hud&CanAct) && now-_enterAt<.25) _until[Use]=now+.105;
    _enterAt=0;
  }
  bool down[Count] = {};
  for (int i=0; i<Count; ++i) down[i] = _until[i] > now;
  if (mode == Phone && _phoneCall) {
    if (_backs && now >= _nextBack && context.phone && !context.call) {
      _phoneKeys.select(Cancel);
      _nextBack = now + .27;
      --_backs;
    }
    Action key = _phoneKeys.sample(now);
    if (key != Count) down[key] = true;
  }
  Stick stick{};
  double dx = 0, dy = 0;
  for (auto& [key,t] : _tracks) {
    if (t.radar || t.pointer || t.scroll || t.tapOnly) continue;
    const Action a = t.action;
    // Keep the image under a tapping finger still until a drag is clear.
    if (a == Count && !t.swiped && _enabled && weapon == Weapon::Gun && now-t.began < .36) continue;
    if (a != Count && a != WeaponCycle && a != Radio) down[a] = true;
    if (t.stick) {
      // Anchor where the finger landed, just like the original release.
      stick = Move(t.at.x-t.start.x,t.at.y-t.start.y,_radius);
      _knob.center = CGPointMake(t.start.x+stick.x*_radius,t.start.y+stick.y*_radius);
    } else if (a == Count || a == Attack || a == Sprint || a == DriveBy || a == DriveByLeft || a == DriveByRight || a == RawTrigger) {
      dx += t.at.x-t.last.x;
      dy += t.at.y-t.last.y;
    }
    t.last = t.at;
  }
  const bool melee = weapon == Weapon::Melee;
  const auto combat = _combat.sample(now,weapon,_enabled,down[Aim],down[Attack] || (melee && down[Reload]),
                                     touch::meleeTarget.load());
  if (_aiming != combat.aim) {
    _aiming = combat.aim;
    [self refresh];
  }
  if (!_aiming || weapon != Weapon::Gun) touch::switchTarget = 0;
  [self placeCar];
  const bool wasAiming = touch::aiming.load();
  const bool aimingGun = _aiming && weapon == Weapon::Gun;
  if (aimingGun && !wasAiming && _enabled) world.nearest();
  if (!aimingGun && wasAiming) world.clear();
  touch::aiming = aimingGun;
  touch::running = mode == Foot && down[Sprint] && !_aiming && !down[RawTrigger] && !down[Attack] && !save;
  if (mode == Vehicle) {
    // A short camera nudge towards the chosen side, then allow fine
    // adjustment by dragging. Both buttons use the native drive-by input.
    for (const auto& [key,t] : _tracks) {
      if ((t.action==DriveByLeft || t.action==DriveByRight) && now-t.began<.22)
        dx += (t.action==DriveByLeft ? -1 : 1)*dt*640.;
    }
    const int direction = int(down[SteerRight])-int(down[SteerLeft]);
    _steering = Steer(_steering,direction,dt);
    if (direction || (stick.x == 0 && _steering)) stick.x = _steering;
  }
  bool buttons[SDL_GAMEPAD_BUTTON_COUNT] = {};
  for (int i=0; i<Count; ++i) {
    const Action a = Action(i);
    const int button = PadButton(a);
    if (down[i] && button >= 0 && !(melee && a == Reload)) buttons[button] = true;
    if (!_buttons[i] || _buttons[i].hidden) continue;
    const bool lit = down[i] || (a == Aim && _aiming) || (a == Attack && (combat.strike != Strike::None || combat.fire));
    const bool primary = !_expanded && Primary(a);
    const CGFloat alpha = primary ? (lit ? 1. : .91) : lit || (save && a == Use) ? 1. : (mode == Phone || _expanded ? .88 : .62);
    UIView* v = _buttons[i];
    if (std::abs(v.alpha-alpha) > .001 || lit != !CGAffineTransformIsIdentity(v.transform)) {
      v.alpha = alpha;
      v.transform = lit ? CGAffineTransformMakeScale(1.06,1.06) : CGAffineTransformIdentity;
      v.backgroundColor = lit ? [UIColor colorWithRed:.05 green:.45 blue:.39 alpha:.94] :
          primary ? [UIColor colorWithWhite:0 alpha:.15] :
          mode == Phone && _phoneCall && a == Accept ? [UIColor colorWithRed:.04 green:.52 blue:.29 alpha:.95] :
          mode == Phone && _phoneCall && a == Cancel ? [UIColor colorWithRed:.78 green:.15 blue:.2 alpha:.95] :
          save && a == Use ? [UIColor colorWithRed:.43 green:.29 blue:0 alpha:.92] :
                            [UIColor colorWithWhite:.035 alpha:.56];
    }
  }
  switch (combat.strike) {
    case Strike::Punch: buttons[B] = true; break;
    case Strike::Alternate: buttons[Y] = true; break;
    case Strike::Kick: buttons[X] = true; break;
    case Strike::None: break;
  }
  const double ease = 1-std::exp(-dt*65);
  const double speed = _aiming ? 990. : 640.;
  _lookX += (std::clamp(dx/(dt*speed),-1.,1.)-_lookX)*ease;
  _lookY += (std::clamp(dy/(dt*speed),-1.,1.)-_lookY)*ease;
  const Sint16 axes[] = {Axis(stick.x), Axis(stick.y), Axis(_lookX), Axis(_lookY),
                         Trigger(down[Brake] || _aiming), Trigger(down[Gas] || down[RawTrigger] || combat.fire)};
  for (int i=0; i<SDL_GAMEPAD_BUTTON_COUNT; ++i) SDL_SetJoystickVirtualButton(g_pad,i,buttons[i]);
  for (int i=0; i<SDL_GAMEPAD_AXIS_COUNT; ++i) SDL_SetJoystickVirtualAxis(g_pad,i,axes[i]);
}
@end

@interface GtaivTouchDriver : NSObject
@property(strong) GtaivTouchView* view;
- (void)frame:(CADisplayLink*)link;
@end

@implementation GtaivTouchDriver
- (void)frame:(CADisplayLink*)link {
  if (!SDL_WasInit(SDL_INIT_VIDEO) || !SDL_WasInit(SDL_INIT_GAMEPAD)) return;
  if (RealPad()) {
    touch::overlayActive = false;
    if (g_pad) {
      [self.view releaseAll];
      self.view.hidden = YES;
      DetachPad();
    }
    return;
  }
  AttachPad();
  touch::overlayActive = g_pad != nullptr;
  if (!g_pad) return;
  if (!self.view) {
    UIWindow* window = nil;
    for (UIScene* scene in UIApplication.sharedApplication.connectedScenes)
      if ([scene isKindOfClass:UIWindowScene.class])
        for (UIWindow* w in ((UIWindowScene*)scene).windows)
          if (w.isKeyWindow && w.rootViewController.view) window = w;
    if (!window) return;
    UIView* top = window.rootViewController.view;
    self.view = [[GtaivTouchView alloc] initWithFrame:top.bounds];
    [top addSubview:self.view];
    std::fprintf(stderr,"touch: compact driving + tap selection %.0fx%.0f, auto-aim=%d on-kill=%d manual=%d\n",
        top.bounds.size.width,top.bounds.size.height,OptionOn("GTAIV_AUTO_AIM",false),
        OptionOn("GTAIV_AUTO_SWITCH_ON_KILL",false),OptionOn("GTAIV_MANUAL_TARGET_SWITCH",false));
  }
  if (touch::loading.load()) {
    if (!self.view.hidden) {
      [self.view releaseAll];
      self.view.hidden = YES;
      std::fprintf(stderr,"touch: hidden during loading\n");
    }
    return;
  }
  self.view.hidden = NO;
  [self.view tick];
}
@end

void GtaivTouchStart() {
  if (!OptionOn("GTAIV_TOUCH",true)) return;
  touch::overlayActive = true;
  static GtaivTouchDriver* driver = [GtaivTouchDriver new];
  CADisplayLink* link = [CADisplayLink displayLinkWithTarget:driver selector:@selector(frame:)];
  link.preferredFrameRateRange = CAFrameRateRangeMake(30,60,60);
  [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSDefaultRunLoopMode];
}

void GtaivTouchContext(bool in_game, bool in_vehicle, bool menu, Weapon weapon, bool save, bool phone, bool call) {
  g_context.store({!in_game || menu ? Menu : in_vehicle ? Vehicle : Foot, weapon, save, phone, call});
}

// Drag the same discs used in play. Store only normalized centres, so safe
// areas, resolution changes and a different orientation don't move them offscreen.
@interface GtaivLayoutEditor : UIViewController
@end

@implementation GtaivLayoutEditor {
  UISegmentedControl* _modes;
  UIStackView* _bar;
  UIView* _canvas;
  NSMutableDictionary* _positions;
  CGPoint _origin;
  CGRect _bounds;
}
- (void)viewDidLoad {
  [super viewDidLoad];
  self.view.backgroundColor = [UIColor colorWithRed:.09 green:.13 blue:.16 alpha:1];
  _positions = [[NSUserDefaults.standardUserDefaults dictionaryForKey:layoutKey] mutableCopy] ?: [NSMutableDictionary new];
  _canvas = [[UIView alloc] initWithFrame:self.view.bounds];
  _canvas.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  [self.view addSubview:_canvas];
  _modes = [[UISegmentedControl alloc] initWithItems:@[@"On foot",@"Drive",@"Menu",@"Phone"]];
  _modes.selectedSegmentIndex = 0;
  [_modes addTarget:self action:@selector(redraw) forControlEvents:UIControlEventValueChanged];
  UIButton* reset = [UIButton buttonWithType:UIButtonTypeSystem];
  [reset setTitle:@"Reset" forState:UIControlStateNormal];
  [reset addTarget:self action:@selector(reset) forControlEvents:UIControlEventTouchUpInside];
  UIButton* done = [UIButton buttonWithType:UIButtonTypeSystem];
  [done setTitle:@"Done" forState:UIControlStateNormal];
  [done addTarget:self action:@selector(done) forControlEvents:UIControlEventTouchUpInside];
  UIButton* cancel = [UIButton buttonWithType:UIButtonTypeSystem];
  [cancel setTitle:@"Cancel" forState:UIControlStateNormal];
  [cancel addTarget:self action:@selector(cancel) forControlEvents:UIControlEventTouchUpInside];
  _bar = [[UIStackView alloc] initWithArrangedSubviews:@[cancel,_modes,reset,done]];
  _bar.spacing = 12;
  _bar.translatesAutoresizingMaskIntoConstraints = NO;
  [self.view addSubview:_bar];
  [NSLayoutConstraint activateConstraints:@[
    [_bar.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
    [_bar.topAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.topAnchor constant:10],
    [_bar.heightAnchor constraintEqualToConstant:44],
    [_bar.widthAnchor constraintLessThanOrEqualToAnchor:self.view.safeAreaLayoutGuide.widthAnchor constant:-40]
  ]];
  UILabel* help = [UILabel new];
  help.text = @"Drag to move • … shows extra buttons\nTap Aim to lock • Swipe Aim to switch\nHold Run to sprint • Double tap to jump";
  help.textAlignment = NSTextAlignmentCenter;
  help.textColor = UIColor.secondaryLabelColor;
  help.numberOfLines = 0;
  help.translatesAutoresizingMaskIntoConstraints = NO;
  help.userInteractionEnabled = NO;
  [self.view insertSubview:help belowSubview:_canvas];
  [NSLayoutConstraint activateConstraints:@[
    [help.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
    [help.centerYAnchor constraintEqualToAnchor:self.view.centerYAnchor]
  ]];
}
- (void)viewDidLayoutSubviews {
  [super viewDidLayoutSubviews];
  if (!CGRectEqualToRect(_bounds,Usable(_canvas))) [self redraw];
}
- (void)redraw {
  _bounds = Usable(_canvas);
  for (UIView* v in _canvas.subviews) [v removeFromSuperview];
  Layout mode = Layout(_modes.selectedSegmentIndex);
  for (const auto& b : Buttons(mode)) {
    UIView* v = Disc(_canvas,b,mode,_positions);
    Decorate(v,b,Weapon::Gun,false,false);
    v.userInteractionEnabled = YES;
    [v addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(drag:)]];
    [_canvas addSubview:v];
  }
}
- (void)drag:(UIPanGestureRecognizer*)pan {
  UIView* v = pan.view;
  if (pan.state == UIGestureRecognizerStateBegan) {
    _origin = v.center;
    [_canvas bringSubviewToFront:v];
  }
  CGPoint d = [pan translationInView:_canvas];
  v.center = Clamp(CGPointMake(_origin.x+d.x,_origin.y+d.y),_bounds,v.bounds.size.width/2);
  if (pan.state == UIGestureRecognizerStateCancelled) v.center = _origin;
  if (pan.state != UIGestureRecognizerStateEnded) return;
  if (CGRectIntersectsRect(v.frame,_bar.frame)) v.center = _origin;
  for (UIView* other in _canvas.subviews) {
    if (other == v) continue;
    if (std::hypot(v.center.x-other.center.x, v.center.y-other.center.y) <
        (v.bounds.size.width+other.bounds.size.width)/2) {
      v.center = _origin;
      return;
    }
  }
  _positions[Key(Layout(_modes.selectedSegmentIndex),Action(v.tag))] =
      @[@((v.center.x-_bounds.origin.x)/_bounds.size.width), @((v.center.y-_bounds.origin.y)/_bounds.size.height)];
}
- (void)reset {
  Layout mode = Layout(_modes.selectedSegmentIndex);
  for (const auto& b : Buttons(mode)) [_positions removeObjectForKey:Key(mode,b.action)];
  [self redraw];
}
- (void)cancel { [self dismissViewControllerAnimated:YES completion:nil]; }
- (void)done {
  [NSUserDefaults.standardUserDefaults setObject:_positions forKey:layoutKey];
  [self cancel];
}
@end

void GtaivEditTouchLayout(UIViewController* presenter) {
  GtaivLayoutEditor* editor = [GtaivLayoutEditor new];
  editor.modalPresentationStyle = UIModalPresentationFullScreen;
  editor.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
  [presenter presentViewController:editor animated:YES completion:nil];
}
