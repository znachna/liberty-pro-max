// Touch controls on the iPad: an overlay on the game's view that drives a
// virtual gamepad, which the game reads like any other (xinput.cpp). The
// game thread publishes a snapshot for each input role.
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
constexpr int A = SDL_GAMEPAD_BUTTON_SOUTH, B = SDL_GAMEPAD_BUTTON_EAST, X = SDL_GAMEPAD_BUTTON_WEST,
              Y = SDL_GAMEPAD_BUTTON_NORTH, LS = SDL_GAMEPAD_BUTTON_LEFT_STICK,
              RS = SDL_GAMEPAD_BUTTON_RIGHT_STICK, LB = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
              RB = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, UP = SDL_GAMEPAD_BUTTON_DPAD_UP,
              RIGHT = SDL_GAMEPAD_BUTTON_DPAD_RIGHT, START = SDL_GAMEPAD_BUTTON_START,
              BACK = SDL_GAMEPAD_BUTTON_BACK;

int PadButton(Action action) {
  switch (EpisodeKey(action)) {
    case FlightFire: case Skip: case Sprint: case Accept: return A;
    case Reload: case Cancel: return B;
    case Jump: case AuxFire: case VehicleWeapon: return X;
    case Use: return Y;
    case Pickup: case Prev: case DriveBy: case DriveByLeft: case DriveByRight: return LB;
    case Cover: case Next: case Handbrake: return RB;
    case Crouch: case Horn: return LS;
    case ScopeZoom: case LookBack: return RS;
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
  // Do not restore an old right-hand fire position over the gas gesture.
  if ((Chasing(mode) && (a==DriveBy || a==DriveByRight)) ||
      (mode==Pilot && (a==FlightFire || a==AuxFire)))
    return [NSString stringWithFormat:@"leftFire.%d.%d", int(mode), int(a)];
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
         a == DriveBy || a == TrackAim || a == LookBack || a == Use || a == Horn || a == Camera;
}
// Draw the pedals locally so the two shapes remain distinct on all OS versions.
UIImage* DrawPedal(CGFloat d, bool gas) {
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
    title = ru ? @"Защита" : @"Guard";
    icon = @"hand.raised.fill";
  } else if (b.action == Aim && aimingNow && weapon == Weapon::Gun && OptionOn("GTAIV_MANUAL_TARGET_SWITCH",false)) {
    title = ru ? @"‹ Цель ›" : @"‹ Target ›";
    icon = @"scope";
  }
  v.accessibilityLabel = title;
  UIColor* white = UIColor.whiteColor;
  const CGFloat d = v.bounds.size.width;
  const bool primary = compact && Primary(b.action);
  v.layer.cornerRadius = compact && (b.action == WeaponCycle || b.action == VehicleWeapon) ? d * .18 : d / 2;
  v.layer.borderWidth = 1.3;
  v.layer.borderColor = [white colorWithAlphaComponent:.85].CGColor;
  v.backgroundColor = [UIColor colorWithWhite:.035 alpha:.56];
  if (primary) {
    v.layer.borderWidth = d * .054;
    v.layer.borderColor = UIColor.blackColor.CGColor;
    v.backgroundColor = [UIColor colorWithWhite:0 alpha:.15];
  }
  if ([NSUserDefaults.standardUserDefaults boolForKey:@"TouchInk"]) {
    v.layer.borderWidth = std::max<CGFloat>(2,d*.046);
    v.layer.borderColor = UIColor.blackColor.CGColor;
    v.layer.shadowColor = UIColor.blackColor.CGColor;
    v.layer.shadowOffset = CGSizeZero;
    v.layer.shadowRadius = 2;
    v.layer.shadowOpacity = .9;
  }
  for (UIView* child in v.subviews) [child removeFromSuperview];
  UIImage* glyph = (b.action==Gas || b.action==Brake) && b.pad[0] ? DrawPedal(d,b.action==Gas) : [UIImage systemImageNamed:icon];
  if (!glyph && b.action==Use) glyph = [UIImage systemImageNamed:@"rectangle.portrait.and.arrow.right"];
  if (!glyph && b.action==Horn) glyph = [UIImage systemImageNamed:@"speaker.wave.2.fill"];
  if (!glyph && compact) glyph=[UIImage systemImageNamed:@"circle.fill"];
  const bool large = compact || Arrow(b.action) || b.action == Pause || b.action == More;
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
  if (pad.length && !large && !compact) {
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
  bool pinch=false;
  bool map = false, multi = false, dragging = false;
  bool radar = false, stick = false, swiped = false, pointer = false, scroll = false, tapOnly = false;
  bool guarded = false, radioHeld = false;
  double repeatAt=0;
  StationSwipe station;
  Pedal pedal;
  PhoneStroke drag;
  bool phoneKey=false, sent=false;
  Action thumb=Count;
  CGPoint start{}, last{}, at{}, flightCentre{};
  double began = 0;
};
}  // namespace

@interface GtaivTouchView : UIView
- (void)tick;
- (void)releaseAll;
- (void)suspendControls;
@end

@implementation GtaivTouchView {
  std::unordered_map<void*, Track> _tracks;
  UIView* _buttons[Count];
  double _until[Count];
  Layout _layout;
  Weapon _weapon;
  bool _save, _enabled, _manual, _aiming, _utility;
  bool _expanded, _canKick;
  double _enterAt;
  Handset _handset;
  StationKeys _stationKeys;
  MapZoom _zoom;
  AimPinch _pinch;
  uint32_t _hud, _vehicle, _slot;
  bool _roles, _assist, _combo, _secondFire, _raw, _preview, _ink;
  Layout _rawOrigin;
  bool _manualAir;
  ActivityType _activity;
  double _sceneUntil;
  Guide _guide;
  uint64_t _lastFrame;
  double _freshUntil;
  UIImageView* _mark;
  CAShapeLayer* _holdRing;
  UIView* _liftKnob;
  RunGesture _run;
  CarHint _car;
  UIImageView *_carArrow, *_coverArrow;
  float _steering;
  Combat _combat;
  Burst _burst;
  SoftPull _pull;
  AimTrim _trim;
  double _switchUntil;
  double _manualUntil;
  double _hiddenAt;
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
    touch::switchAfterKill=OptionOn("GTAIV_AUTO_SWITCH_ON_KILL",false);
    _manual = _enabled && OptionOn("GTAIV_MANUAL_TARGET_SWITCH",false);
    NSUserDefaults* prefs=NSUserDefaults.standardUserDefaults;
    _roles = ![prefs objectForKey:@"TouchRoles"] || [prefs boolForKey:@"TouchRoles"];
    rolesEnabled.store(_roles);
    _ink=[prefs boolForKey:@"TouchInk"];
    _preview=[prefs boolForKey:@"TouchPreview"];
    _assist = _roles && !OptionOn("GTAIV_NET_LAN",false) && (![prefs objectForKey:@"TouchChase"] || [prefs boolForKey:@"TouchChase"]);
    _combo = _assist && !_preview && (![prefs objectForKey:@"TouchCombo"] || [prefs boolForKey:@"TouchCombo"]);
    _secondFire = ![prefs objectForKey:@"TouchSecondFire"] || [prefs boolForKey:@"TouchSecondFire"];
    _vehicle=noHandle;
    _holdRing=[CAShapeLayer layer];
    _holdRing.fillColor=UIColor.clearColor.CGColor;
    _holdRing.strokeColor=UIColor.whiteColor.CGColor;
    _holdRing.lineWidth=3;
    _holdRing.zPosition=4;
    _holdRing.hidden=YES;
    [self.layer addSublayer:_holdRing];
    _mark=[[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"circle"]];
    _mark.bounds=CGRectMake(0,0,25,25);
    _mark.layer.shadowOpacity=.95;
    _mark.layer.shadowOffset=CGSizeZero;
    _mark.layer.shadowRadius=2;
    _mark.hidden=YES;
    [self addSubview:_mark];
    _liftKnob=[UIView new];
    _liftKnob.userInteractionEnabled=NO;
    _liftKnob.backgroundColor=UIColor.whiteColor;
    _liftKnob.layer.borderColor=UIColor.blackColor.CGColor;
    _liftKnob.layer.borderWidth=2;
    _liftKnob.hidden=YES;
    [self addSubview:_liftKnob];
    auto arrow=[&]() {
      UIImageView* v=[[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"arrowtriangle.down.fill"]];
      v.bounds=CGRectMake(0,0,15,12);
      v.tintColor=UIColor.whiteColor;
      v.userInteractionEnabled=NO;
      v.layer.shadowColor=UIColor.blackColor.CGColor;
      v.layer.shadowOpacity=1;
      v.layer.shadowRadius=2;
      v.layer.shadowOffset=CGSizeZero;
      v.hidden=YES;
      [self addSubview:v];
      return v;
    };
    _carArrow=arrow();
    _coverArrow=arrow();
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

- (void)suspendControls {
  _handset={};
  _manualAir=_utility=_raw=_expanded=_canKick=false;
  [self releaseAll];
  [self refresh];
}

- (void)enterFight {
  if (!_combat.latched) {
    // A finger already on Run must not turn into a block on the first hit.
    _run={};
    _until[Sprint]=_until[Jump]=0;
    std::erase_if(_tracks,[](const auto& e){ return e.second.action==Sprint; });
  }
  _combat.latched=true;
}

- (void)endFight {
  world.clear();
  touch::meleeHeld=false;
  _combat={};
  _run={};
  _until[Sprint]=_until[Jump]=_until[Reload]=0;
  std::erase_if(_tracks,[](const auto& e) {
    const auto a=e.second.action;
    return a==Attack || a==Reload || a==Sprint || a==Aim;
  });
}

- (void)releaseAll {
  [self clearInputKeepingStick:NO brake:NO gas:NO flight:NO];
}

- (void)clearInputKeepingStick:(BOOL)stick brake:(BOOL)brake gas:(BOOL)gas flight:(BOOL)flight {
  _tracks.clear();
  _burst={};
  _pull={};
  _trim={};
  touch::precisionTarget=noHandle;
  _manualUntil=_hiddenAt=_switchUntil=0;
  touch::openBurst=touch::softCover=touch::protectedBurst=touch::touchAssist=false;
  _zoom = {};
  _pinch = {};
  menuPointer.cancel();
  world.clear();
  _aiming=false;
  _guide={};
  chase.issue();
  _mark.hidden=_liftKnob.hidden=YES;
  _steering = 0;
  _enterAt = 0;
  _carArrow.hidden = _coverArrow.hidden = YES;
  _handset.cancelInput();
  _stationKeys = {};
  touch::phoneInput=false;
  _holdRing.hidden=YES;
  touch::panning=false;
  touch::running = false;
  _run = {};
  std::fill_n(_until, Count, 0.);
  _combat = {};
  touch::aiming = false;
  touch::meleeHeld = false;
  touch::switchTarget = 0;
  _ring.hidden = _knob.hidden = YES;
  _lookX = _lookY = 0;
  if (!g_pad) return;
  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i)
    if (!flight || (i!=LB && i!=RB)) SDL_SetJoystickVirtualButton(g_pad,i,false);
  for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i) {
    if (stick && (i==SDL_GAMEPAD_AXIS_LEFTX || i==SDL_GAMEPAD_AXIS_LEFTY)) continue;
    if ((gas || flight) && i==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) continue;
    if ((brake || flight) && i==SDL_GAMEPAD_AXIS_LEFT_TRIGGER) continue;
    SDL_SetJoystickVirtualAxis(g_pad,i,i >= SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? Trigger(false) : 0);
  }
}

- (void)refresh {
  const bool phone=PhoneView(_layout);
  for (const auto& b : Buttons(_layout)) {
    UIView* v = _buttons[b.action];
    v.hidden = !Visible(_layout,b.action,_expanded,Chasing(_layout) ? _weapon==Weapon::Gun : _weapon != Weapon::Melee,_aiming,_save,_car.nearby,_hud);
    if (_layout==Scene && CACurrentMediaTime()>=_sceneUntil) v.hidden=YES;
    if (_layout==Foot && b.action==Reload && _weapon==Weapon::Melee &&
        !(_hud&PromptB) && !_canKick) v.hidden=YES;
    if (_layout==Parachute && b.action==AirMode && !_manualAir) v.hidden=YES;
    if (_layout==Foot && (_hud&Ballad) && _slot==11 && b.action==Aim) v.hidden=YES;
    if (_layout==EpisodeActivity && !_expanded && b.action!=Pause && b.action!=More)
      v.hidden=!MiniButton(_activity,b.action) || (_hud&Disabled);
    if (phone && !PhoneControl(b.action,_handset.phase)) v.hidden=YES;
    if (v.hidden) continue;
    Button shown = b;
    if (_layout==Foot && (_hud&Ballad) && _slot==11 && b.action==Attack) {
      shown.symbol="backpack.fill"; shown.en="Equip chute"; shown.ru="Надеть парашют";
    }
    if (_layout==Pilot && (_hud&Secondary)) {
      if (b.action==FlightFire) { shown.en="Miniguns"; shown.ru="Пулемёты"; }
      if (b.action==AuxFire) { shown.en="Rockets"; shown.ru="Ракеты"; }
    }
    if (_layout==EpisodeActivity) {
      if (_activity==ActivityType::Cards && b.action==Jump) {
        shown.symbol="arrow.up.circle.fill"; shown.en="Higher"; shown.ru="Выше";
      } else if (_activity==ActivityType::Cards && b.action==Cancel) {
        shown.symbol="arrow.down.circle.fill"; shown.en="Lower"; shown.ru="Ниже";
      } else if (_activity==ActivityType::Golf && b.action==Accept) {
        shown.symbol="figure.golf"; shown.en="Swing"; shown.ru="Удар";
      }
    }
    if (_layout == Foot && b.action == Attack && _weapon == Weapon::Melee) shown.symbol = "figure.boxing";
    if (_layout==Foot && b.action==Reload && (_hud&PromptB)) {
      shown.symbol="b.circle"; shown.en="Action"; shown.ru="Действие";
    }
    if (b.action==Pickup && (_hud&Brick)) {
      shown.en="Take brick"; shown.ru="Взять кирпич";
    }
    if (b.action==Cover && (_hud&InCover)) {
      shown.en="Leave"; shown.ru="Выйти"; shown.symbol="rectangle.portrait.and.arrow.right";
    }
    if (b.action==DriveBy && (_hud&CopCar) && (_hud&PromptLB) && !(_hud&Fast)) {
      shown.symbol="desktopcomputer"; shown.en="Computer"; shown.ru="Компьютер";
    }
    if (b.action==Nav && _raw) shown.symbol="arrow.uturn.backward";
    if (b.action == More && _expanded) shown.symbol = "xmark";
    if (b.action == Use && _layout == Foot && !_save && _car.nearby) { shown.symbol = "car.side.fill"; shown.en = "Enter"; shown.ru = "Сесть"; }
    if (b.action==Use && _layout==Foot && (_hud&Taxi) && !_save) {
      shown.symbol="car.side.fill"; shown.en="Hold taxi"; shown.ru="Такси";
    }
    if (phone && _handset.call()) {
      const bool connected=_handset.phase==PhonePhase::Conversation;
      if (b.action==Accept) {
        shown.symbol=connected ? "checkmark" : "phone.fill";
        shown.en=connected ? "Yes" : "Answer"; shown.ru=connected ? "Да" : "Ответить";
      } else if (b.action==Cancel) {
        shown.symbol="phone.down.fill";
        shown.en=connected ? "No / hang up" : "Decline"; shown.ru=connected ? "Нет / отбой" : "Отклонить";
      } else if (b.action==Down) {
        shown.symbol="forward.end.fill"; shown.en="Skip"; shown.ru="Пропуск";
      }
    }
    Decorate(v,shown,(b.action==Reload && (_hud&PromptB)) ? Weapon::Other : _weapon,
             _save,_aiming,!_expanded);
    if (phone && _handset.call() && b.action == Accept) v.backgroundColor = [UIColor colorWithRed:.04 green:.52 blue:.29 alpha:.95];
    if (phone && _handset.call() && b.action == Cancel) v.backgroundColor = [UIColor colorWithRed:.78 green:.15 blue:.2 alpha:.95];
  }

}

- (touch::Point)normalized:(CGPoint)p {
  return touch::Point::normalize(p.x,p.y,self.bounds.size.width,self.bounds.size.height);
}

- (void)show:(Layout)layout {
  const auto steering=_steering;
  decltype(_tracks) kept;
  for (auto [id,t]:_tracks) if (TransferToPhone(_layout,layout,t.action,t.stick)) {
    t.pedal={};
    kept.emplace(id,t);
  }
  // The game can poll the virtual pad between the UIKit event and tick.
  // Preserve only axes that still have a finger on the same control.
  bool stick=false, gas=false, brake=false, flight=false;
  for (const auto& [id,t]:kept) {
    stick|=t.stick || t.action==SteerLeft || t.action==SteerRight;
    brake|=t.action==Brake;
    gas|=t.action==Gas;
    flight|=t.action==Collective;
  }
  [self clearInputKeepingStick:stick brake:brake gas:gas flight:flight];
  _tracks.swap(kept);
  if (stick) _steering=steering;
  for (const auto& [id,t]:_tracks) if (t.stick) {
    _ring.center=t.start;
    _ring.hidden=_knob.hidden=NO;
  }
  if (_layout != layout) _expanded=layout==Utility;
  _layout = layout;
  std::fprintf(stderr, "touch: layout=%d\n", int(layout));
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
- (void)placeArrow:(UIImageView*)arrow action:(Action)action direction:(ScreenPoint)d {
  arrow.hidden=YES;
  if (_layout!=Foot || _save || !std::isfinite(d.x) || !std::isfinite(d.y) ||
      std::hypot(d.x,d.y)<.5) return;
  UIView* button=_buttons[action];
  if (!button || button.hidden) return;
  const CGFloat r=button.bounds.size.width/2+6;
  arrow.center=CGPointMake(button.center.x+r*d.x,button.center.y+r*d.y);
  arrow.transform=CGAffineTransformMakeRotation(-std::atan2(d.x,d.y));
  arrow.hidden=NO;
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
    if (t.action==Collective) t.flightCentre=_buttons[Collective].center;
    if (t.action==Count) {
      const auto p=[self normalized:t.at];
      if (WeaponHit(p.x,p.y)) t.action=WeaponAction(_layout,_hud);
    }
    if ((_hud&Disabled) && t.action!=Pause) continue;
    if (_layout==Scene && now>=_sceneUntil) {
      _sceneUntil=now+3.;
      [self refresh];
      continue;
    }
    if (t.action==Count && (_layout==Foot || Riding(_layout) || _layout==Swim) && (_hud&Messages) &&
        MessageHit([self normalized:t.at])) t.action=Call;
    if (t.action == Count && (_hud&Radar) && RadarHit(PhoneView(_layout) ? Foot : _layout,t.at.x,t.at.y,self.bounds.size.width,self.bounds.size.height)) {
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
    if (PhoneView(_layout) && !KeepPedal(t.action) && t.action!=Collective) {
      if (t.action==Pause) { _handset.cancelInput(); _until[Pause]=now+.105; continue; }
      const auto p=[self normalized:t.at];
      if (t.action!=Count || OnHandset(p.x,p.y)) {
        if (!_handset.matches(now,sceneState.read())) continue;
        // One finger owns navigation. A second can drive or move the camera.
        if (std::any_of(_tracks.begin(),_tracks.end(),[](const auto& e) {
          return e.second.phoneKey || e.second.scroll;
        })) continue;
        if (t.action==Count) {
          if (!_handset.browsing()) continue;
          t.scroll=true;
        } else {
          t.phoneKey=true;
          const double delay=_handset.browsing() ? PhoneRepeat(t.action,true) : 0;
          if (delay) t.repeatAt=now+delay;
          if (Arrow(t.action) && _handset.browsing()) t.sent=_handset.press(t.action);
        }
        _tracks[(__bridge void*)finger]=t;
        continue;
      }
    }
    if (t.action==AirMode) {
      if (!(_hud&Ballad)) continue;
      _manualAir=_layout!=Parachute;
      _raw=false;
      if (!_manualAir && sceneState.read().layout==Parachute) {
        _expanded=false;
        [self refresh];
      } else [self show:_manualAir ? Parachute : sceneState.read().layout];
      return;
    }
    t.guarded=(t.action==Use && GuardExit(_layout,_hud)) || t.action==Skip || t.action==CutAway;
    if (t.action==VehicleWeapon || t.action==LookBack || t.action==Camera) {
      chase.issue();
      _guide={};
    }
    const bool vehicleShot=(Chasing(_layout) && (t.action==DriveBy || t.action==DriveByRight)) ||
                           (_layout==Pilot && (t.action==FlightFire || t.action==AuxFire));
    if (vehicleShot || t.action==Attack || (t.action==Aim && _burst.intent==Burst::Stopped)) {
      _burst={};
      touch::openBurst=touch::protectedBurst=false;
    }
    if (vehicleShot && _assist && CombatRole(_layout,_hud) && (_hud&CanAct) && !(_hud&NoAssist) &&
        !((_hud&CopCar) && (_hud&PromptLB) && !(_hud&Fast)) && chase.read().kind==AimOrder::Idle) {
      AimOrder shot;
      shot.kind=AimOrder::Fire;
      shot.vehicle=_vehicle;
      shot.aspect=float(self.bounds.size.width/self.bounds.size.height);
      chase.issue(shot);
    }
    if (t.action==Gas) t.pedal.armed=_combo && _guide.active;
    if (t.action==Count && !t.scroll && !t.pointer) {
      const auto p=[self normalized:t.at];
      t.station.tracking=RadioStrip(_layout,_hud,p.x,p.y);
    }
    const auto origin=[self normalized:t.at];
    t.stick = !t.station.tracking && !t.pointer && !t.scroll && t.action==Count &&
              StickStart(_layout,origin.x,origin.y);
    if (t.stick && std::any_of(_tracks.begin(), _tracks.end(), [](const auto& e){ return e.second.stick; })) {
      if (!(_layout==Foot && Equipment{_weapon}.tapAim(_enabled)) && !(Chasing(_layout) && _assist)) continue;
      t.stick = false;
      t.tapOnly = true;
    }
    if (!_pinch.start && !_expanded && !_save && CanSpread(_layout,_hud,_weapon) && t.action==Count &&
        !t.stick && !t.tapOnly && !_utility) {
      auto freeFinger=std::find_if(_tracks.begin(),_tracks.end(),[](const auto& e) {
        const auto& f=e.second;
        return f.action==Count && !f.pinch && !f.stick && !f.tapOnly && !f.radar &&
               !f.pointer && !f.scroll && !f.station.tracking;
      });
      if (freeFinger!=_tracks.end()) {
        auto& first=freeFinger->second;
        const auto span=std::hypot(first.at.x-t.at.x,first.at.y-t.at.y);
        if (span>=24) {
          _pinch={span};
          first.pinch=t.pinch=true;
          _tracks[(__bridge void*)finger]=t;
          continue;
        }
      }
    }
    if (t.stick) {
      _ring.bounds = CGRectMake(0,0,2*_radius,2*_radius);
      _ring.layer.cornerRadius = _radius;
      _knob.bounds = CGRectMake(0,0,_radius*.64,_radius*.64);
      _knob.layer.cornerRadius = _radius*.32;
      _ring.center = _knob.center = t.at;
      _ring.hidden = _knob.hidden = NO;
    }
    const bool fighting=_layout==Foot && _weapon==Weapon::Melee;
    const bool kick=fighting && t.action==Reload && !(_hud&PromptB);
    if (kick && (!_canKick || !sceneState.read().melee)) continue;
    if (t.action==Attack || kick) {
      _run={};
      if (fighting && _enabled && !_combat.latched && (_hud&CanAct)) {
        world.nearest();
        [self enterFight];
      }
      _combat.begin(now,_weapon,_enabled && !(_roles && (_hud&InCover) && !_aiming),_aiming,kick);
    }
    if (t.action == Sprint && _layout == Foot) {
      if (std::any_of(_tracks.begin(),_tracks.end(),[](const auto& e){return e.second.action == Sprint;}))
        continue;
      if (_run.begin(now,!_aiming && !_combat.latched && !_save && (_hud&CanAct))) _until[Jump] = now + .105;
    }
    if (t.action == Call || t.action == Nav) {
      const auto game = sceneState.read();
      if (t.action==Nav && _roles && _layout!=Utility) {
        _raw=!_raw;
        _rawOrigin=game.layout;
        [self show:_raw ? Activity : game.layout];
        _expanded=_raw;
        [self refresh];
        return;
      }
      _raw=false;
      if (t.action==Call) {
        if (!_handset.open(now,game)) return;
        [self show:PhonePanel(PlayMode(game,_roles))];
        // Changing layouts releases all pads. Send exactly one opening edge.
        _handset.beginOpening();
      } else {
        _utility=!_utility;
        [self show:_utility ? Utility : PlayMode(game,_roles)];
      }
      return;
    }
    if (t.action==Use && _layout==Foot && _car.nearby && !_save && _aiming && !(_hud&Taxi)) {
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
    if (t.action==Use && _layout==Foot && (_hud&Taxi) && !_expanded && !_save && !(_hud&PromptY)) {
      // Let the player hold Y for a passenger ride. Ignore incidental taps.
      t.guarded=true;
      _combat={};
      world.clear();
    }
    if (_save && t.action == Use) {
      _utility=true;
      [self show:Utility];
      _until[Use] = now + .1;
      return;
    }
    if (!t.guarded && !(t.action==Camera && SharedCamera(_layout)) && !(Driver(_layout) && (t.action==Gas || t.action==Brake)) && t.action != Count && t.action != Aim && t.action != WeaponCycle && t.action != Radio &&
        t.action != Attack && t.action != SteerLeft && t.action != SteerRight)
      _until[t.action] = now + .082;
    _tracks[(__bridge void*)finger] = t;
  }
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  // Sample both ends of the span from this event. A parallel two-finger
  // drag must not look like a pinch because one finger was processed first.
  if (_pinch.start>0) for (UITouch* finger in touches) {
    auto it=_tracks.find((__bridge void*)finger);
    if (it!=_tracks.end() && it->second.pinch) it->second.at=[finger locationInView:self];
  }
  for (UITouch* finger in touches) {
    auto it = _tracks.find((__bridge void*)finger);
    if (it == _tracks.end()) continue;
    Track& t = it->second;
    CGPoint prev = t.at;
    t.at = [finger locationInView:self];
    if (t.pinch) {
      if (_save || _expanded || !CanSpread(_layout,_hud,_weapon)) continue;
      for (const auto& [key,other]:_tracks) {
        if (!other.pinch || &other==&t) continue;
        const int direction=_pinch.update(std::hypot(other.at.x-t.at.x,other.at.y-t.at.y));
        if (direction>0) {
          if (!_combat.latched && _enabled && _weapon==Weapon::Gun) world.nearest();
          _combat.latched=true;
        } else if (direction<0) {
          _combat.latched=false;
          world.clear();
        }
        break;
      }
      continue;
    }
    if (t.phoneKey) {
      if (t.action==Accept && std::hypot(t.at.x-t.start.x,t.at.y-t.start.y)>11) t.sent=true;
      if (t.action==Accept && _handset.browsing()) {
        const auto dir=ThumbDirection(t.at.x-t.start.x,t.at.y-t.start.y,t.thumb);
        if (dir!=t.thumb) {
          t.thumb=dir;
          t.sent=true;
          t.repeatAt=0;
          if (dir!=Count && _handset.matches(CACurrentMediaTime(),sceneState.read())) {
            _handset.press(dir);
            t.repeatAt=CACurrentMediaTime()+PhoneRepeat(dir,true);
          }
        }
      } else if ([self hit:t.at]!=t.action) _tracks.erase(it);
      continue;
    }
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
      if (!_handset.browsing() || !_handset.matches(CACurrentMediaTime(),sceneState.read())) continue;
      t.drag.step(t.at.x-prev.x,t.at.y-prev.y,_handset);
      continue;
    }
    const auto dx = t.at.x - t.start.x, dy = t.at.y - t.start.y;
    if (t.action==CutAway && [self hit:t.at]!=CutAway) {
      t.action=Count;
      t.guarded=false;
      t.tapOnly=true;
      continue;
    }
    if (t.station.update(dx,dy,CACurrentMediaTime()-t.began)) continue;
    const bool worldTap=t.action==Count && (_layout==Foot || CombatRole(_layout,_hud));
    if (std::hypot(dx,dy)>(t.action==TrackAim || t.radar || worldTap ? 16. : 5.)) {
      if (!t.swiped && (Chasing(_layout) || _layout==Pilot) && ((!t.stick && t.action==Count) ||
          t.action==DriveBy || t.action==DriveByRight || t.action==DriveByLeft)) {
        // Dragging Fire trims the existing lock. A free camera drag
        // still releases it, as does dragging Fire without a visible person.
        if (t.action==Count || !_guide.visible || !_guide.active || _guide.car ||
            _guide.state.blocked || _preview) {
          chase.issue();
          _guide={};
        }
      }
      if (t.action==Count || t.action==TrackAim || t.action==DriveBy || t.action==DriveByRight || t.action==DriveByLeft)
        t.swiped=true;
    }
    if (Driver(_layout) && (t.action==Gas || t.action==Brake)) {
      _until[t.action]=0;
      auto hit=[self hit:t.at];
      auto distance=[&](UIView* v){return std::hypot(t.at.x-v.center.x,t.at.y-v.center.y);};
      if (hit==Gas || hit==Brake) {
        UIView* v=_buttons[hit];
        if (distance(v)>v.bounds.size.width*.5) hit=Count;
      }
      // Only a touch that began on the gas pedal can use the extra zone.
      UIView* fire=_buttons[DriveByRight];
      if (hit==DriveByRight || hit==DriveBy) hit=Count;
      if (hit==Count && fire && std::hypot(dx,dy)>=12 &&
          Pedal::inside(distance(fire),fire.bounds.size.width*.5,t.pedal.fire)) hit=DriveBy;
      t.pedal.move(t.action,hit,_guide.active,_combo);
      continue;
    }
    if (t.action == Aim && _manual && _weapon == Weapon::Gun && !t.swiped &&
        std::abs(dx) > 30 && std::abs(dx) > std::abs(dy)) {
      _combat.latched = true;
      _trim={};
      _switchUntil=CACurrentMediaTime()+.15;
      touch::precisionTarget=noHandle;
      touch::switchTarget = dx < 0 ? -1 : 1;
      t.swiped = true;
    }
    if (Arrow(t.action) || t.action == Gas || t.action == Brake) {
      const Action hit = [self hit:t.at];
      if (PhoneView(_layout) && !KeepPedal(hit)) continue;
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
    Track t = it->second;
    _tracks.erase(it);
    if (t.pinch) {
      for (auto& [key,other]:_tracks) if (other.pinch) {
        // Consume the remaining finger until lift, even over a target.
        other.swiped=true;
        other.tapOnly=true;
        other.pinch=false;
      }
      _pinch={};
      continue;
    }
    const CGPoint end = [finger locationInView:self];
    if (t.station.update(end.x-t.start.x,end.y-t.start.y,now-t.began) &&
        (t.station.step!=Count || std::hypot(end.x-t.start.x,end.y-t.start.y)>10)) {
      if (t.station.step!=Count && (_hud&CanAct) && !(_hud&Disabled))
        _stationKeys.push(t.station.step);
      continue;
    }
    if (t.radar) {
      if (!t.swiped && now-t.began<.4 && std::hypot(end.x-t.start.x,end.y-t.start.y)<=16) {
        _until[Pause] = now+.105;
        if (PhoneView(_layout)) _handset.cancelInput();
      }
      continue;
    }
    if (t.pointer) {
      if (t.multi) continue;
      if (!t.map || t.dragging) menuPointer.end([self normalized:end]);
      else if ((_hud&CityMap) && std::hypot(end.x-t.start.x,end.y-t.start.y)<=9)
        menuPointer.mark([self normalized:end]);
      continue;
    }
    if (t.phoneKey || t.scroll) {
      if (!_handset.matches(now,sceneState.read())) continue;
      if (t.phoneKey) {
        if (!t.sent && [self hit:end]==t.action) _handset.press(t.action);
      } else if (_handset.browsing() && !t.drag.moved && now-t.began<.4 &&
                 std::hypot(end.x-t.start.x,end.y-t.start.y)<10)
        _handset.press(Accept);
      continue;
    }
    if (t.stick) _ring.hidden = _knob.hidden = YES;
    if (const int step=VerticalStep(end.x-t.start.x,end.y-t.start.y)) {
      if (t.action==Aim && _layout==Foot && _enabled && _weapon==Weapon::Gun && !t.swiped) {
        if (!_combat.latched) world.nearest();
        _combat.latched=true;
        world.stepZone(step);
        continue;
      }
      if (t.action==TrackAim && Chasing(_layout) && _assist && chase.stepZone(step))
        continue;
    }
    if (t.action==TrackAim || (CombatRole(_layout,_hud) && t.action==Count && !t.swiped &&
        now-t.began<.36 && std::hypot(end.x-t.start.x,end.y-t.start.y)<=16)) {
      if (!_assist || !CombatRole(_layout,_hud) || (_hud&NoAssist)) continue;
      AimOrder order;
      order.vehicle=_vehicle;
      order.aspect=float(self.bounds.size.width/self.bounds.size.height);
      if (t.action==Count) {
        order.kind=AimOrder::Tap;
        const auto p=[self normalized:end];
        order.point={float(p.x),float(p.y)};
      } else if (t.swiped) {
        order.kind=AimOrder::Sector;
        order.angle=std::atan2(end.x-t.start.x,t.start.y-end.y);
      } else if (!_guide.active) order.kind=AimOrder::View;
      chase.issue(order);
      _guide={};
      for (auto& [id,f]:_tracks) f.pedal={};
      continue;
    }
    if (t.action==Camera && SharedCamera(_layout)) {
      if (!RearView(now-t.began)) _until[Camera]=now+.095;
      continue;
    }
    if (t.action==Radio) {
      if (!t.radioHeld) _stationKeys.push(RadioStep(end.x-t.start.x));
      continue;
    }
    if (t.action == Sprint && _layout==Foot)
      _run.end(now,now-t.began,!_aiming && std::hypot(end.x-t.start.x,end.y-t.start.y)<22);
    if (t.action == Aim && !t.swiped) {
      if (_combat.latched) {
        _combat.latched=false;
        if (_weapon==Weapon::Melee) [self endFight];
        else world.clear();
      } else if (_enabled && _weapon==Weapon::Melee) {
        world.nearest();
        [self enterFight];
      } else _combat.latched=true;
    }
    if (_layout==Foot && t.action==Count && !t.swiped && now-t.began<.36 &&
        std::hypot(end.x-t.start.x,end.y-t.start.y)<=16) {
      if (Equipment{_weapon}.tapAim(_enabled) && (_hud&CanAct)) {
        const auto p=[self normalized:end];
        _trim={};
        _switchUntil=now+.10;
        touch::precisionTarget=noHandle;
        world.tap({float(p.x),float(p.y)},float(self.bounds.size.width/self.bounds.size.height));
      } else if (_combat.latched) _combat.latched=false;
    }
    if (t.action==WeaponCycle && (_weapon==Weapon::Gun || (_hud&Scope)) &&
        (ReloadSwipe(end.x-t.start.x,end.y-t.start.y) ||
         (now-t.began>=.38 && std::hypot(end.x-t.start.x,end.y-t.start.y)<20))) {
      _until[Reload] = now+.105;
      continue;
    }
    if (t.action == WeaponCycle) {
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
  const auto context = sceneState.read();
  const double now = CACurrentMediaTime();
  const bool phoneChanged=_handset.observe(now,context);
  if (phoneChanged)
    std::erase_if(_tracks,[](const auto& p){ return p.second.phoneKey || p.second.scroll; });
  if (_raw && (context.layout!=_rawOrigin || _handset.active())) _raw=false;
  if (_handset.active() || !Handset::allowed(context)) _utility=false;
  const auto base=PlayMode(context,_roles);
  const bool wasManual=_manualAir;
  if (base!=Foot || !(context.hud&Ballad) || context.save || _handset.active()) _manualAir=false;
  if (wasManual && !_manualAir) [self releaseAll];
  const Layout mode=_handset.active() ? PhonePanel(base) : _utility ? Utility :
                    _manualAir ? Parachute : _raw ? Activity : base;
  const Weapon weapon = mode==Foot || Chasing(mode) ? context.weapon : Weapon::Other;
  const bool save = mode == Foot && context.save;
  const auto car = mode==Foot || mode==Swim ? context.car : CarHint{};
  const auto hud=context.hud | (_assist ? 0u : uint32_t(NoAssist)) |
                   (_secondFire ? uint32_t(SecondFire) : 0u);
  if (mode==Foot && (_hud&(CanCover|InCover)) && !(hud&(CanCover|InCover))) {
    _until[Cover]=0;
    std::erase_if(_tracks,[](const auto& pair){ return pair.second.action==Cover; });
  }
  if (mode==Scene && _sceneUntil && now>=_sceneUntil) {
    _sceneUntil=0;
    [self refresh];
  }
  if (_vehicle!=context.vehicle || _activity!=context.activity || ((_hud^hud)&(Disabled|Lost|Ballad)) ||
      (_roles && (_hud&CanAct) && !(hud&CanAct) && mode==_layout && !PhoneView(mode)))
    [self releaseAll];
  if ((Chasing(mode) || mode==Pilot) && (_slot!=context.slot || _weapon!=weapon || ((_hud^hud)&(CanAct|GunReady|NoAssist)))) {
    chase.issue();
    std::erase_if(_tracks,[](auto& pair) {
      auto a=pair.second.action;
      return a==DriveBy || a==DriveByLeft || a==DriveByRight || a==TrackAim;
    });
    for (auto& [id,f]:_tracks) f.pedal={};
    _until[DriveBy]=_until[DriveByLeft]=_until[DriveByRight]=0;
  }
  if ((_hud^hud)&(SpecialRide|Sticky)) {
    for (int a=BatLeft;a<=Cannon;++a) _until[a]=0;
    std::erase_if(_tracks,[](const auto& pair){ return EpisodeButton(pair.second.action); });
  }
  const bool activityChanged=_activity!=context.activity;
  _activity=context.activity;
  _vehicle=context.vehicle;
  const bool slotChanged=_slot!=context.slot;
  _slot=context.slot;
  if (_lastFrame!=context.frame) {
    _lastFrame=context.frame;
    _freshUntil=now+.2;
  }
  if ((_hud^hud)&CityMap) {
    menuPointer.cancel();
    std::erase_if(_tracks,[](const auto& e){ return e.second.pointer; });
  }
  const bool canKick=mode==Foot && context.melee && now<_freshUntil;
  const bool changed = wasManual!=_manualAir || slotChanged || activityChanged || canKick!=_canKick || hud!=_hud || _weapon != weapon || save != _save || car.nearby != _car.nearby;
  _canKick=canKick;
  _hud=hud;
  _car = car;
  if (_weapon != weapon || ((_roles || _weapon==Weapon::Melee) && mode==Foot && slotChanged)) {
    if (_weapon==Weapon::Melee && _combat.latched) [self endFight];
    world.clear();
    _burst={};
    _pull={};
    _trim={};
    touch::precisionTarget=noHandle;
    touch::protectedBurst=false;
    // A held punch must never become a gunshot or a thrown grenade.
    _combat = {};
    _pinch={};
    _until[Reload] = 0;
    if (weapon==Weapon::Object) _until[Pickup]=0;
    _until[Jump] = 0;
    _run = {};
    for (auto it = _tracks.begin(); it != _tracks.end();) {
      const Action a = it->second.action;
      if (it->second.pinch || a == Attack || a == Reload || a==WeaponCycle || a == RawTrigger || (weapon==Weapon::Object && a==Pickup)) it = _tracks.erase(it);
      else ++it;
    }
  }
  _weapon = weapon;
  _save = save;
  if (mode != _layout || !CGRectEqualToRect(Usable(self),_area)) [self show:mode];
  else if (changed || phoneChanged) [self refresh];
  const bool fresh=now<_freshUntil;
  touch::touchAssist=_enabled && mode==Foot && fresh && (hud&CanAct);
  touch::touchAspect=float(self.bounds.size.width/std::max(1.,double(self.bounds.size.height)));
  touch::softCover=_enabled && mode==Foot && (hud&InCover);
  _guide=CombatRole(mode,hud) && _assist && fresh && (hud&CanAct) &&
          !(hud&NoAssist) ? chase.guide() : Guide{};
  const bool footMark=mode==Foot && _enabled && _aiming && fresh &&
                      (hud&CanAct) && context.focus.visible;
  const auto target=mode==Foot ? context.focus.state : _guide.state;
  const float aspect=touchAspect.load();
  const bool editable=footMark && weapon==Weapon::Gun && !(hud&Scope) && now>=_switchUntil;
  const bool rideTrim=Chasing(mode) && !_preview && _guide.active && _guide.visible &&
                      !_guide.car && !_guide.state.blocked;
  if (rideTrim) {
    _trim.select(_guide.target,_guide.part);
    AdjustGuide(_guide,_trim,aspect);
  } else _trim.select(editable ? target.id : noHandle,context.focus.part);
  const auto aimError=_trim.apply(context.focus.error);
  const double sightDistance=std::hypot(aimError.x*aspect,aimError.y);
  if (!target.blocked) _hiddenAt=0;
  else if (!_hiddenAt) _hiddenAt=now;
  _mark.hidden=(!_guide.active && !footMark) || (target.blocked && now-_hiddenAt>.35) ||
               (mode==Foot && (hud&Scope));
  if (!_mark.hidden) {
    const bool arrow=!footMark && !_guide.visible;
    const auto point=footMark ? _trim.apply(context.focus.point) : _guide.point;
    if (_mark.tag!=int(arrow)) {
      _mark.tag=int(arrow);
      _mark.image=[UIImage systemImageNamed:arrow ? @"arrowtriangle.up.fill" : @"circle"];
    }
    _mark.transform=arrow ? CGAffineTransformMakeRotation(_guide.direction) : CGAffineTransformIdentity;
    _mark.center=arrow ? CGPointMake(self.bounds.size.width*(.5+.34*std::sin(_guide.direction)),
                                     self.bounds.size.height*(.5-.32*std::cos(_guide.direction))) :
                         CGPointMake(point.x*self.bounds.size.width,point.y*self.bounds.size.height);
    const bool onTarget=footMark ? sightDistance<(context.focus.part==Zone::Head ? .0035 : .009) : _guide.aligned;
    _mark.tintColor=target.hit ? UIColor.systemRedColor : target.blocked ? UIColor.systemOrangeColor :
                    onTarget ? UIColor.systemGreenColor : UIColor.whiteColor;
    if (!arrow) {
      const double error=footMark ? sightDistance :
                                    std::hypot(_guide.yaw,_guide.pitch);
      const double size=.78+std::min(.22,2.4*error);
      _mark.transform=CGAffineTransformMakeScale(size,size);
    }
  }
  const bool melee=mode==Foot && weapon==Weapon::Melee;
  if (mode==Foot && Equipment{weapon}.tapAim(_enabled)) {
    if (world.takeMiss()) {
      if (melee && _combat.latched) [self endFight];
      else { _combat.latched=false; world.clear(); }
    } else if (world.latch()) {
      if (melee) [self enterFight];
      else _combat.latched=true;
    } else if (melee && world.takeUnopposed()) {
      _combat.latched=false;
    }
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
  if (Riding(mode)) {
    const auto station=_stationKeys.sample(now);
    if (station!=Count) down[station]=true;
  }
  touch::phoneInput=PhoneView(mode);
  if (PhoneView(mode)) {
    const auto key=_handset.sample(now,context);
    if (key!=Count) down[key]=true;
  }
  Stick stick{}, rightStick{};
  FlightAxes flight;
  bool pedalFire=false,showCombo=false;
  _holdRing.hidden=YES;
  _liftKnob.hidden=YES;
  double dx = 0, dy = 0, travel=0;
  for (auto& [key,t] : _tracks) {
    if (t.pinch || t.radar || t.pointer || t.scroll || t.tapOnly || t.station.tracking) continue;
    if (t.phoneKey) {
      if (t.repeatAt && now>=t.repeatAt && _handset.idle() &&
          _handset.browsing() && _handset.matches(now,context)) {
        const auto repeat=t.thumb==Count ? t.action : t.thumb;
        _handset.press(repeat);
        t.sent=true;
        t.repeatAt=now+PhoneRepeat(repeat,false);
      }
      continue;
    }
    const Action a = t.action;
    if (a==CutAway && !fresh) {
      t.action=Count;
      t.tapOnly=true;
      continue;
    }
    if (a==Camera && SharedCamera(mode)) {
      if (RearView(now-t.began)) down[LookBack]=true;
      continue;
    }
    const double delay=HoldTime(a);
    if (t.guarded && now-t.began<delay) {
      UIView* v=_buttons[a];
      if (v && !v.hidden) {
        const auto rect=CGRectInset(v.frame,3,3);
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        _holdRing.path=[UIBezierPath bezierPathWithArcCenter:v.center radius:rect.size.width*.5
                       startAngle:-M_PI_2 endAngle:3*M_PI_2 clockwise:YES].CGPath;
        _holdRing.strokeEnd=(now-t.began)/delay;
        _holdRing.hidden=NO;
        [CATransaction commit];
      }
      continue;
    }
    if (a==CutAway && [self hit:t.at]!=CutAway) {
      t.action=Count;
      t.tapOnly=true;
      continue;
    }
    if (t.guarded && a==Use && mode==Foot && !(_hud&Taxi)) continue;
    if (a==Radio && now-t.began>=radioDelay && (t.radioHeld || std::abs(t.at.x-t.start.x)<22)) {
      if (!t.radioHeld) {
        _stationKeys={};
        _until[Right]=now+.8;
        down[Left]=false;
      }
      t.radioHeld=true;
      down[Right]=true;
    }
    if (a==Collective) {
      UIView* disc=_buttons[a];
      CGFloat r=disc.bounds.size.width*.36;
      const auto pos=Move(t.at.x-t.flightCentre.x,t.at.y-t.flightCentre.y,r);
      flight.move(pos.x,pos.y);
      _liftKnob.bounds=CGRectMake(0,0,r*.53,r*.53);
      _liftKnob.layer.cornerRadius=r*.265;
      _liftKnob.center=CGPointMake(disc.center.x+r*pos.x,disc.center.y+r*pos.y);
      _liftKnob.hidden=NO;
    }
    if ((mode==Bike || (mode==DrivingPhone && base==Bike)) && (a==SteerLeft || a==SteerRight))
      stick.y=AxisDead((t.at.y-t.start.y)/_radius);
    if (Driver(mode) && a==Gas) {
      pedalFire|=t.pedal.sample(_combo && _guide.active && (!t.pedal.fire || _guide.aligned));
      showCombo|=t.pedal.armed && _guide.aligned;
    }
    // Keep the image under a tapping finger still until a drag is clear.
    if (a==Count && !t.stick && !t.swiped && !MiniPanel(mode)) continue;
    if (Chasing(mode) && (a==DriveBy || a==DriveByRight) && !t.swiped) {
      down[a]=true;
      continue;
    }
    if (a != Count && a != WeaponCycle && a != Radio) down[a] = true;
    if (t.stick) {
      // Anchor where the finger landed, just like the original release.
      stick = Move(t.at.x-t.start.x,t.at.y-t.start.y,_radius);
      _knob.center = CGPointMake(t.start.x+stick.x*_radius,t.start.y+stick.y*_radius);
    } else if (MiniPanel(mode) && a==Count) {
      rightStick=ActivityStick(_raw ? ActivityType::Generic : _activity,
                               t.at.x-t.start.x,t.at.y-t.start.y,_radius);
    } else if (a == Count || a == Attack || a == Sprint || a == DriveBy || a == DriveByLeft || a == DriveByRight || a == RawTrigger) {
      travel=std::max(travel,double(std::hypot(t.at.x-t.start.x,t.at.y-t.start.y)));
      dx += t.at.x-t.last.x;
      dy += t.at.y-t.last.y;
    }
    t.last = t.at;
  }
  if (CombatRole(mode,hud) && !down[DriveBy] && !down[DriveByRight] && !down[FlightFire] && !down[AuxFire]) {
    if (chase.read().fromFire) {
      chase.endFire();
      _guide={};
      _mark.hidden=YES;
    }
  }
  if (Driver(mode) && !_secondFire && _buttons[DriveByRight])
    _buttons[DriveByRight].hidden=!(showCombo && !down[Brake]);
  if ((Driver(mode) || mode==DrivingPhone) && down[Brake]) {
    down[Gas]=false;
    for (auto& [id,t]:_tracks) t.pedal={};
  } else if (pedalFire) down[DriveBy]=true;
  const bool blind=_roles && (hud&InCover) && !_combat.latched && !down[Aim];
  auto combat = _combat.sample(now,weapon,_enabled && !blind,down[Aim],down[Attack] || (melee && down[Reload]),
                                     _canKick,melee && (_combat.latched || _aiming) && down[Sprint]);
  const bool vehicleFire=CombatRole(mode,hud) && _assist && !_preview && !(hud&NoAssist) &&
      !((hud&CopCar) && (hud&PromptLB) && !(hud&Fast));
  const bool gunFire=mode==Foot && weapon==Weapon::Gun && _enabled &&
      (!blind || _burst.intent==Burst::Stopped);
  if (gunFire || vehicleFire) {
    const bool held=gunFire ? combat.fire : down[DriveBy] || down[DriveByRight] || down[FlightFire] || down[AuxFire];
    const bool allowed=_burst.allow(now,held,target);
    if (held && (!allowed || !fresh)) {
      if (gunFire) combat.fire=false;
      else down[DriveBy]=down[DriveByRight]=down[FlightFire]=down[AuxFire]=false;
    }
    if (gunFire && _burst.linger>0 && !down[Aim]) {
      if (now<_burst.linger) combat.aim=true;
      else {
        _combat.latched=false;
        _burst.linger=0;
        combat.aim=false;
        world.clear();
      }
    }
    if (gunFire && _burst.intent==Burst::Stopped && !_burst.linger) combat.aim=false;
  } else _burst={};
  touch::openBurst=_burst.intent==Burst::Open;
  touch::protectedBurst=_burst.intent==Burst::Threats || _burst.intent==Burst::Stopped;
  if (_aiming != combat.aim) {
    _aiming = combat.aim;
    [self refresh];
  }
  if (!_aiming || weapon != Weapon::Gun) touch::switchTarget = 0;
  const bool enter=!_expanded && !save && _car.nearby && _car.bearing;
  const bool cover=fresh && (hud&CanCover) && !(hud&InCover);
  [self placeArrow:_carArrow action:Use direction:(enter ? _car.direction : ScreenPoint{})];
  [self placeArrow:_coverArrow action:Cover direction:(cover ? context.cover : ScreenPoint{})];
  touch::meleeHeld=melee && _combat.latched && _enabled && (hud&CanAct);
  const bool wasAiming = touch::aiming.load();
  const bool aimingGun = _aiming && weapon == Weapon::Gun;
  if (aimingGun && !wasAiming && _enabled) world.nearest();
  if (!aimingGun && wasAiming) world.clear();
  touch::aiming = aimingGun || (_enabled && _aiming && mode==Foot && (hud&Scope));
  touch::running = mode == Foot && down[Sprint] && !_aiming && !down[RawTrigger] && !down[Attack] && !save;
  if (mode == Vehicle) {
    // A short camera nudge towards the chosen side, then allow fine
    // adjustment by dragging. Both buttons use the native drive-by input.
    for (const auto& [key,t] : _tracks) {
      if ((t.action==DriveByLeft || t.action==DriveByRight) && now-t.began<.22)
        dx += (t.action==DriveByLeft ? -1 : 1)*dt*640.;
    }
  }
  if (PhoneDriving(mode) || mode==DrivingPhone) {
    const int direction = int(down[SteerRight])-int(down[SteerLeft]);
    _steering = Steer(_steering,direction,dt);
    if (direction || (stick.x == 0 && _steering)) stick.x = _steering;
  }
  bool buttons[SDL_GAMEPAD_BUTTON_COUNT] = {};
  for (int i=0; i<Count; ++i) {
    const Action a = Action(i);
    const int button = PadButton(a);
    if (down[i] && button>=0 && !(melee && a==Reload && (!_roles || !(hud&PromptB))))
      buttons[button]=true;
    if (!_buttons[i] || _buttons[i].hidden) continue;
    const bool lit = (a==Camera && down[LookBack]) || (a==DriveByRight && pedalFire) ||
                     (a==Radio && (down[Right] || down[Left])) || (a==TrackAim && _guide.active) || down[i] || (a == Aim && _aiming) || (a == Attack && (combat.strike != Strike::None || combat.fire));
    const bool primary = !_expanded && Primary(a);
    const CGFloat alpha = primary ? (lit ? 1. : .91) : lit ? 1. : (PhoneView(mode) || _expanded ? .88 : .62);
    UIView* v = _buttons[i];
    if (std::abs(v.alpha-alpha) > .001 || lit != !CGAffineTransformIsIdentity(v.transform)) {
      v.alpha = alpha;
      v.transform = lit ? CGAffineTransformMakeScale(1.06,1.06) : CGAffineTransformIdentity;
      if (_ink) {
        v.layer.borderColor = (lit ? [UIColor colorWithRed:74./255 green:148./255 blue:160./255 alpha:1]
                                   : UIColor.blackColor).CGColor;
      }
      v.backgroundColor = lit ? (_ink ? [UIColor colorWithWhite:0 alpha:.52] :
                                        [UIColor colorWithRed:.05 green:.45 blue:.39 alpha:.94]) :
          primary ? [UIColor colorWithWhite:0 alpha:.15] :
          PhoneView(mode) && _handset.call() && a == Accept ? [UIColor colorWithRed:.04 green:.52 blue:.29 alpha:.95] :
          PhoneView(mode) && _handset.call() && a == Cancel ? [UIColor colorWithRed:.78 green:.15 blue:.2 alpha:.95] :
                            [UIColor colorWithWhite:.035 alpha:.56];
    }
  }
  switch (combat.strike) {
    case Strike::Punch: buttons[B] = true; break;
    case Strike::Kick: buttons[X] = true; break;
    case Strike::None: break;
  }
  const auto pan=Pan(dx,dy,dt,self.bounds.size.height,_aiming,(hud&Scope) && _aiming,travel);
  if (pan.x || pan.y) _manualUntil=now+.18;
  if (!footMark) _pull={};
  if ((editable || rideTrim) && !target.blocked && (pan.x || pan.y)) {
    _trim.move(dx,dy,self.bounds.size.height,aspect);
  }
  const auto previousPrecision=touch::precisionTarget.load();
  const bool fine=editable && aimingGun && !(hud&InCover) && !target.blocked && _trim.precision();
  touch::precisionTarget=fine ? target.id : noHandle;
  if (previousPrecision!=noHandle && !fine && aimingGun && !(hud&InCover) &&
      now>=_switchUntil && !target.blocked && (target.id!=noHandle || touch::switchAfterKill.load()))
    world.resumeTarget(target.id);
  if ((hud&InCover) && std::hypot(pan.x,pan.y)>.82) {
    world.releaseChoice(target.id);
    _trim={};
  }
  _lookX=pan.x;
  _lookY=pan.y;
  if (MiniPanel(mode)) {
    _lookX=rightStick.x;
    _lookY=rightStick.y;
  } else if (footMark && (hud&(InCover|Scope))) {
    const auto adjusted=_pull.sample(now,pan,aimError,aspect,target,hud&Scope);
    _lookX=adjusted.x;
    _lookY=adjusted.y;
  } else if (editable && aimingGun && now>=_manualUntil && !target.blocked) {
    // Trigger-only fire and latched aim both consume the actual sight error.
    _lookX=PrecisionAxis(aimError.x*aspect);
    _lookY=PrecisionAxis(aimError.y);
  } else if (_guide.active && !_preview && !target.blocked && !down[LookBack] && now>=_manualUntil) {
    // Pilot assist moves the view only. Never commandeer flight axes.
    if (mode==Pilot) {
      _lookX=Correction(_guide.yaw,.012,.38);
      _lookY=Correction(_guide.pitch,.012,.34);
    } else {
      if (rideTrim && _trim.precision()) {
        _lookX=PrecisionAxis(_guide.yaw);
        _lookY=PrecisionAxis(_guide.pitch);
      } else {
        _lookX=Correction(_guide.yaw,.007,.73);
        _lookY=Correction(_guide.pitch,.007,.48);
      }
    }
  }
  touch::panning=!MiniPanel(mode) && mode!=Menu && mode!=Utility &&
                  (_lookX || _lookY || (_guide.active && !_preview && mode!=Pilot));
  if (mode==Pilot || mode==FlightPhone) {
    buttons[LB]=flight.yaw<0;
    buttons[RB]=flight.yaw>0;
  }
  if (mode==Parachute) {
    const auto brakes=Brakes(down[AirLeft],down[AirRight],down[Flare]);
    down[Brake]=brakes.left;
    down[Gas]=brakes.right;
  }
  const Sint16 axes[] = {Axis(stick.x),Axis(stick.y),Axis(_lookX),Axis(_lookY),
    (mode==Pilot || mode==FlightPhone) ? Axis(-flight.lift*2-1) : Trigger(down[Brake] || _aiming),
    (mode==Pilot || mode==FlightPhone) ? Axis(flight.lift*2-1) : Trigger(down[Gas] || down[RawTrigger] || combat.fire)};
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
      [self.view suspendControls];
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
      [self.view suspendControls];
      self.view.hidden = YES;
      std::fprintf(stderr,"touch: hidden during loading or arrest\n");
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


// Drag the same discs used in play. Store only normalized centres, so safe
// areas, resolution changes and a different orientation don't move them offscreen.
@interface GtaivLayoutEditor : UIViewController
@end

@implementation GtaivLayoutEditor {
  UIButton* _modes;
  Layout _editing;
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
  _modes=[UIButton buttonWithType:UIButtonTypeSystem];
  _modes.showsMenuAsPrimaryAction=YES;
  _modes.changesSelectionAsPrimaryAction=YES;
  NSArray* labels=@[@"On foot",@"Vehicle (V1)",@"Menu",@"Phone",@"Car",@"Motorcycle",
                    @"Boat",@"Helicopter",@"Passenger",@"Taxi / train",@"Swimming",
                    @"Activities",@"Phone in car",@"Cutscene",@"Auxiliary pad",@"Phone in flight",
                    @"Parachute",@"Episode activities"];
  NSMutableArray* choices=[NSMutableArray array];
  __weak GtaivLayoutEditor* editor=self;
  for (int i=0;i<LayoutCount;++i) {
    UIAction* choice=[UIAction actionWithTitle:labels[i] image:nil identifier:nil handler:^(UIAction* action) {
      GtaivLayoutEditor* target=editor;
      if (!target) return;
      target->_editing=Layout(i);
      [target redraw];
    }];
    if (!i) choice.state=UIMenuElementStateOn;
    [choices addObject:choice];
  }
  _modes.menu=[UIMenu menuWithChildren:choices];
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
  Layout mode = _editing;
  for (const auto& b : Buttons(mode)) {
    if (!SpecialSlot(mode,b.action)) continue;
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
  _positions[Key(_editing,Action(v.tag))] =
      @[@((v.center.x-_bounds.origin.x)/_bounds.size.width), @((v.center.y-_bounds.origin.y)/_bounds.size.height)];
}
- (void)reset {
  Layout mode = _editing;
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
