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
#include "touch_desktop.h"
#include "touch_trainer.h"
#include "touch_help.h"
#include "touch_hud.h"
#include "touch_world.h"

namespace {

using namespace touch;
constexpr int A = SDL_GAMEPAD_BUTTON_SOUTH, B = SDL_GAMEPAD_BUTTON_EAST, X = SDL_GAMEPAD_BUTTON_WEST,
              Y = SDL_GAMEPAD_BUTTON_NORTH, LS = SDL_GAMEPAD_BUTTON_LEFT_STICK,
              RS = SDL_GAMEPAD_BUTTON_RIGHT_STICK, LB = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
              RB = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, UP = SDL_GAMEPAD_BUTTON_DPAD_UP,
              RIGHT = SDL_GAMEPAD_BUTTON_DPAD_RIGHT, START = SDL_GAMEPAD_BUTTON_START,
              BACK = SDL_GAMEPAD_BUTTON_BACK;

constexpr int padKeys[]={A,B,X,Y,LB,RB,LS,RS,BACK,START};
int PadButton(Action action) {
  const int slot=PadSlot(action);
  if (slot>=0 && slot<10) return padKeys[slot];
  switch (EpisodeKey(action)) {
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
// Compare these edges with the game-thread context log. Never log HUD text.
bool TouchTraceEnabled() {
  static const bool enabled=OptionOn("GTAIV_TOUCH_CHECK",false);
  return enabled;
}
void TracePad(Layout mode,Cue cue,ActivityType activity,const bool* buttons,double lt,double rt) {
  if (!TouchTraceEnabled()) return;
  static_assert(SDL_GAMEPAD_BUTTON_COUNT<=32);
  unsigned bits=0;
  for (unsigned i=0;i<SDL_GAMEPAD_BUTTON_COUNT;++i) if (buttons[i]) bits|=1u<<i;
  auto level=[](double v) { return v<=0 ? 0 : v<.5 ? 1 : v<.99 ? 2 : 3; };
  static unsigned previous=0,levels=0;
  const unsigned current=level(lt)*4+level(rt);
  if (previous==bits && levels==current) return;
  previous=bits; levels=current;
  fprintf(stderr,"[touch-pad] mode=%d cue=%d activity=%d SDL=%08x LT=%.2f RT=%.2f\n",
          int(mode),int(cue),int(activity),bits,lt,rt);
}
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
  return FlightButton(a) || a == Sprint || a == Attack || a == WeaponCycle || a == VehicleWeapon || a == SteerLeft || a == SteerRight ||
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
// Chair in profile and an upward arrow. No text or platform glyph fallback.
UIImage* StandGlyph(CGFloat d) {
  UIGraphicsImageRenderer* renderer=[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(d,d)];
  UIImage* image=[renderer imageWithActions:^(UIGraphicsImageRendererContext* context) {
    CGContextRef cg=context.CGContext;
    CGContextScaleCTM(cg,d/32.,d/32.);
    CGContextSetStrokeColorWithColor(cg,UIColor.whiteColor.CGColor);
    CGContextSetLineWidth(cg,3.4);
    CGContextSetLineJoin(cg,kCGLineJoinRound);
    CGContextSetLineCap(cg,kCGLineCapRound);
    CGContextMoveToPoint(cg,3,7); CGContextAddLineToPoint(cg,5,20);
    CGContextAddLineToPoint(cg,21,20); CGContextAddLineToPoint(cg,22,29);
    CGContextMoveToPoint(cg,6,20); CGContextAddLineToPoint(cg,5,29);
    CGContextMoveToPoint(cg,21,13.5); CGContextAddLineToPoint(cg,21,3);
    CGContextMoveToPoint(cg,14,10); CGContextAddLineToPoint(cg,21,3);
    CGContextAddLineToPoint(cg,28,10); CGContextStrokePath(cg);
  }];
  return [image imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
}
// Direction and meaning in one silhouette, even on the compact panel.
UIImage* CabGlyph(CGFloat d, Action a) {
  const bool address=a==Up || a==Down;
  NSString* direction=a==Up ? @"arrow.up" : a==Down ? @"arrow.down" :
                      a==Left ? @"arrow.left" : @"arrow.right";
  UIImage* item=[UIImage systemImageNamed:address ? @"mappin" : @"radio.fill"];
  UIImage* arrow=[UIImage systemImageNamed:direction];
  if (!item || !arrow) return nil;
  UIGraphicsImageRenderer* renderer=[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(d,d)];
  UIImage* image=[renderer imageWithActions:^(UIGraphicsImageRendererContext* context) {
    if (address) {
      [item drawInRect:CGRectMake(.04*d,.08*d,.33*d,.84*d)];
      [arrow drawInRect:CGRectMake(.43*d,.09*d,.54*d,.82*d)];
    } else {
      [item drawInRect:CGRectMake(.16*d,0,.68*d,.55*d)];
      [arrow drawInRect:CGRectMake(.09*d,.60*d,.82*d,.40*d)];
    }
  }];
  return [image imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
}
UIImage* BoardingGlyph(CGFloat d,BOOL bike) {
  UIGraphicsImageRenderer* renderer=[[UIGraphicsImageRenderer alloc] initWithSize:CGSizeMake(d,d)];
  UIImage* image=[renderer imageWithActions:^(UIGraphicsImageRendererContext* context) {
    auto c=context.CGContext;
    CGContextScaleCTM(c,d/48.,d/48.);
    CGContextSetStrokeColorWithColor(c,UIColor.whiteColor.CGColor);
    CGContextSetFillColorWithColor(c,UIColor.whiteColor.CGColor);
    CGContextSetLineWidth(c,3);
    CGContextSetLineCap(c,kCGLineCapRound);
    auto line=[&](CGFloat x,CGFloat y,CGFloat u,CGFloat v) {
      CGContextMoveToPoint(c,x,y); CGContextAddLineToPoint(c,u,v); CGContextStrokePath(c);
    };
    if (bike) {
      CGContextStrokeEllipseInRect(c,CGRectMake(2,24,14,14));
      CGContextStrokeEllipseInRect(c,CGRectMake(32,24,14,14));
      line(9,31,19,20); line(9,31,24,31); line(24,31,33,18);
      line(39,31,30,11); line(30,11,25,11); line(5,19,19,20);
      CGContextFillEllipseInRect(c,CGRectMake(15,16,16,11));
    } else {
      line(12,8,43,8); line(27,8,27,17); line(4,14,6,24); line(6,24,23,27);
      CGContextFillEllipseInRect(c,CGRectMake(15,15,30,19));
      line(23,32,21,39); line(35,31,35,39); line(13,39,41,39); line(41,39,45,36);
      CGContextSetBlendMode(c,kCGBlendModeClear);
      CGContextFillRect(c,CGRectMake(30,18,6,7));
    }
  }];
  return [image imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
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
  // Refresh may change the glyph while a finger stays down. Reapply
  // the pressed treatment on the next tick, even if alpha is unchanged.
  v.transform=CGAffineTransformIdentity;
  const bool stand=[icon isEqualToString:@"stand.up"];
  UIImage* glyph = stand ? StandGlyph(d) : [icon hasPrefix:@"cab."] ? CabGlyph(d,b.action) :
      (b.action==Gas || b.action==Brake) && std::string_view(b.symbol).starts_with("pedal.") ? DrawPedal(d,b.action==Gas) : [UIImage systemImageNamed:icon];
  if ([icon isEqualToString:@"ride.helicopter"]) glyph=BoardingGlyph(d,NO);
  if (!glyph && [icon isEqualToString:@"motorcycle.fill"]) glyph=BoardingGlyph(d,YES);
  if (!glyph && b.action==Use) glyph = [UIImage systemImageNamed:@"rectangle.portrait.and.arrow.right"];
  if (!glyph && b.action==Horn) glyph = [UIImage systemImageNamed:@"speaker.wave.2.fill"];
  if (!glyph && [icon isEqualToString:@"figure.climbing"]) glyph=[UIImage systemImageNamed:@"arrow.up.to.line"];
  if (!glyph && [icon isEqualToString:@"camera.aperture"]) glyph=[UIImage systemImageNamed:@"camera.fill"];
  // Unknown symbols fall through to the localized action name.
  const bool large = stand || compact || Arrow(b.action) || b.action == Pause || b.action == More;
  if (glyph) {
    UIImageView* iv = [[UIImageView alloc] initWithImage:glyph];
    // Keep the same silhouette and strengthen its stroke during a press.
    // Custom pedals and radio arrows use the shared pressed rim instead.
    if (glyph.isSymbolImage) {
      auto weight=[UIImageSymbolConfiguration configurationWithWeight:UIImageSymbolWeightHeavy];
      iv.highlightedImage=[glyph imageByApplyingSymbolConfiguration:weight];
    }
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
UIView* Disc(UIView* host, const Button& b, Layout mode, NSDictionary* positions, bool onFoot=true) {
  CGRect area = Usable(host);
  const auto [x,y,r] = Place(mode,b,area.size.width,area.size.height,onFoot);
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
  bool guarded = false;
  Action radioHeld=Count;
  double repeatAt=0;
  StationSwipe station;
  Pedal pedal;
  PhoneStroke drag;
  bool phoneKey=false, sent=false;
  Action thumb=Count;
  CGPoint start{}, last{}, at{};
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
  UIView* _helpBox;
  uint64_t _helpSerial, _pulsedHelp;
  bool _helpDirty;
  uint32_t _scriptSession;
  std::array<bool,Count> _helpTargets;
  CGRect _phoneRest[2];
  UIButton* _f4;
  UIControl* _trainerShade;
  UIScrollView* _trainerList;
  unsigned _trainerId;
  int _trainerPage;
  UIStackView* _desktopBar;
  DesktopCommand _desktopKey;
  double _until[Count];
  Layout _layout;
  Weapon _weapon;
  bool _save, _enabled, _manual, _aiming, _utility;
  bool _expanded, _canKick;
  double _enterAt, _radarUntil;
  Handset _handset;
  StickTaps _stickTaps;
  StationKeys _stationKeys;
  MapZoom _zoom;
  AimPinch _pinch;
  uint32_t _hud, _vehicle, _slot;
  bool _roles, _assist, _combo, _secondFire, _raw, _preview, _ink;
  Layout _rawOrigin;
  bool _manualAir, _walkingPhone;
  ActivityType _activity;
  double _sceneUntil, _rideAimUntil;
  Guide _guide;
  uint64_t _lastFrame;
  double _freshUntil;
  UIImageView* _mark;
  CAShapeLayer* _holdRing;
  FlightAxes _flight;
  ActionState _state;
  TaxiSpeed _taxiSpeed;
  StandPress _stand;
  PadMap _footMap, _rideMap;
  std::deque<SDL_Scancode> _typing;
  SDL_Scancode _heldKey;
  SDL_WindowID _keyWindow;
  uint64_t _typedFrame;
  UIStackView* _tools;
  bool _desktop;
  DesktopGesture _browser;
  WebInput _web;
  int _swapFrom;
  bool _editingMap;
  CarHint _car;
  UIImageView *_carArrow, *_coverArrow, *_fireArrow, *_otherFireArrow;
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
    for (NSString *key in @[@"TouchFootPadV1",@"TouchRidePadV1"]) {
      auto& map=[key isEqualToString:@"TouchFootPadV1"] ? _footMap : _rideMap;
      NSData* data=[prefs dataForKey:key];
      if (data.length==map.order.size()) [data getBytes:map.order.data() length:data.length];
      if (!map.valid()) map={};
    }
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
    _fireArrow=arrow();
    _otherFireArrow=arrow();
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

- (void)resign:(NSNotification*)note { [self closeTrainer]; [self releaseAll]; }

- (void)suspendControls {
  [self closeTrainer];
  _f4.hidden=YES;
  _handset={};
  _manualAir=_utility=_raw=_expanded=_canKick=false;
  [self releaseAll];
  [self refresh];
}

- (void)enterFight {
  if (!_combat.latched) {
    // A finger already on Run must not turn into a block on the first hit.
    _until[Sprint]=_until[Jump]=0;
    std::erase_if(_tracks,[](const auto& e){ return e.second.action==Sprint; });
  }
  _combat.latched=true;
}

- (void)endFight {
  world.clear();
  touch::meleeHeld=false;
  _combat={};
  _until[CounterPunch]=_until[Sprint]=_until[Jump]=_until[Reload]=0;
  std::erase_if(_tracks,[](const auto& e) {
    const auto a=e.second.action;
    return a==Attack || a==Reload || a==Sprint || a==Aim || a==CounterPunch;
  });
}

// A local accessory on the fallback panel. Never send text to the host OS.
- (void)sendKey:(SDL_Scancode)code down:(BOOL)down {
  SDL_Event event{};
  event.type=down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
  event.key.windowID=_keyWindow;
  event.key.scancode=code;
  event.key.key=SDL_GetKeyFromScancode(code,SDL_KMOD_NONE,false);
  event.key.down=down;
  SDL_PushEvent(&event);
}

- (void)cancelTyping {
  if (_heldKey!=SDL_SCANCODE_UNKNOWN) [self sendKey:_heldKey down:NO];
  _heldKey=SDL_SCANCODE_UNKNOWN;
  _typing.clear();
  [_tools removeFromSuperview];
  _tools=nil;
}

- (void)sampleTyping:(uint64_t)frame {
  if (!_tools || _editingMap || frame==_typedFrame) return;
  _typedFrame=frame;
  if (_heldKey!=SDL_SCANCODE_UNKNOWN) {
    [self sendKey:_heldKey down:NO];
    _heldKey=SDL_SCANCODE_UNKNOWN;
  } else if (!_typing.empty()) {
    SDL_Window* window=SDL_GetKeyboardFocus();
    if (!window) { [self cancelTyping]; return; }
    _keyWindow=SDL_GetWindowID(window);
    _heldKey=_typing.front();
    _typing.pop_front();
    [self sendKey:_heldKey down:YES];
  }
  if (!_tools.userInteractionEnabled && _typing.empty() && _heldKey==SDL_SCANCODE_UNKNOWN) [self cancelTyping];
}

- (void)toolTap:(UIButton*)sender {
  if (!_tools) return;
  NSInteger n=sender.tag;
  if (n<0) {
    if (!_editingMap && (!_typing.empty() || _heldKey!=SDL_SCANCODE_UNKNOWN)) {
      _tools.userInteractionEnabled=NO;
      return;
    }
    [self cancelTyping]; return;
  }
  if (_editingMap) {
    auto& m=Riding(_rawOrigin) ? _rideMap : _footMap;
    if (n==PadMap::count) m={};
    else if (_swapFrom<0) { [self chooseBinding:int(n)]; return; }
    else std::swap(m.order[_swapFrom],m.order[n]);
    [NSUserDefaults.standardUserDefaults setObject:[NSData dataWithBytes:m.order.data() length:m.order.size()]
        forKey:Riding(_rawOrigin) ? @"TouchRidePadV1" : @"TouchFootPadV1"];
    [self chooseBinding:-1];
  } else if (_typing.size()<24) _typing.push_back(SDL_Scancode(n));
}

- (void)toolRow:(NSArray<NSString*>*)titles tags:(NSArray<NSNumber*>*)tags {
  UIStackView* row=[UIStackView new];
  row.distribution=UIStackViewDistributionFillEqually;
  row.spacing=3;
  for (NSUInteger i=0;i<titles.count;++i) {
    UIButton* b=[UIButton buttonWithType:UIButtonTypeSystem];
    b.tag=tags[i].integerValue;
    b.backgroundColor=(_editingMap && _swapFrom>=0 && _swapFrom==b.tag) ?
        UIColor.systemTealColor : [UIColor colorWithWhite:.23 alpha:1];
    b.layer.cornerRadius=6;
    [b setTitle:titles[i] forState:UIControlStateNormal];
    [b setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    b.titleLabel.adjustsFontSizeToFitWidth=YES;
    [b addTarget:self action:@selector(toolTap:) forControlEvents:UIControlEventTouchUpInside];
    [row addArrangedSubview:b];
  }
  [_tools addArrangedSubview:row];
}

- (void)openTools:(BOOL)mapping {
  [_tools removeFromSuperview];
  _editingMap=mapping;
  const CGFloat h=std::min<CGFloat>(268,self.bounds.size.height*.72);
  _tools=[[UIStackView alloc] initWithFrame:CGRectMake(self.bounds.size.width*.16,
      (self.bounds.size.height-h)*.5,self.bounds.size.width*.68,h)];
  _tools.axis=UILayoutConstraintAxisVertical;
  _tools.backgroundColor=[UIColor colorWithWhite:.04 alpha:.96];
  _tools.distribution=UIStackViewDistributionFillEqually;
  _tools.spacing=4;
  [self addSubview:_tools];
}

- (void)chooseBinding:(int)first {
  [self openTools:YES];
  _swapFrom=first;
  NSArray* labels=@[@"A",@"B",@"X",@"Y",@"LB",@"RB",@"LS",@"RS",@"Back",@"Start",@"LT",@"RT"];
  const auto& order=(Riding(_rawOrigin) ? _rideMap : _footMap).order;
  UILabel* title=[UILabel new];
  title.textColor=UIColor.whiteColor;
  title.textAlignment=NSTextAlignmentCenter;
  title.adjustsFontSizeToFitWidth=YES;
  title.text=Russian() ? @"Коснись двух кнопок, чтобы поменять назначения" : @"Tap two controls to swap their outputs";
  [_tools addArrangedSubview:title];
  for (int row=0;row<3;row++) {
    NSMutableArray *names=[NSMutableArray array], *ids=[NSMutableArray array];
    for (int i=4*row;i<4*row+4;i++) {
      [names addObject:[NSString stringWithFormat:@"%@ → %@",labels[i],labels[order[i]]]];
      [ids addObject:@(i)];
    }
    [self toolRow:names tags:ids];
  }
  [self toolRow:Russian() ? @[@"Стандарт",@"Готово"] : @[@"Reset",@"Done"] tags:@[@(PadMap::count),@(-1)]];
}

- (void)showKeyboard {
  [self openTools:NO];
  for (NSString* line in @[@"1234567890",@"qwertyuiop",@"asdfghjkl-",@"zxcvbnm./"]) {
    NSMutableArray *names=[NSMutableArray array], *ids=[NSMutableArray array];
    for (NSUInteger i=0;i<line.length;i++) {
      [names addObject:[[line substringWithRange:NSMakeRange(i,1)] uppercaseString]];
      [ids addObject:@(SDL_GetScancodeFromKey([line characterAtIndex:i],nullptr))];
    }
    [self toolRow:names tags:ids];
  }
  [self toolRow:@[@"⌫",@"␣",@"↵",Russian() ? @"Закрыть" : @"Close"]
            tags:@[@(SDL_SCANCODE_BACKSPACE),@(SDL_SCANCODE_SPACE),@(SDL_SCANCODE_RETURN),@(-1)]];
}

- (void)clearHelp {
  preparedHelp=0;
  [_helpBox removeFromSuperview];
  _helpBox=nil;
  _helpSerial=0;
  for (int i=0;i<Count;++i)
    if (_helpTargets[i]) [_buttons[i].layer removeAnimationForKey:@"touchHelp"];
  _helpTargets={};
}

// Render using the disc's current artwork, including custom drawings and
// role-specific replacements. A missing icon rejects the entire message.
- (UIView*)makeHelp:(const HelpMessage&)message {
  HelpLayout layout{_layout,_state.cue,_hud,_state.taxi,_state.photo,_state.optic,
                    (Riding(_layout) || _layout==FlightPhone) ? _rideMap : _footMap};
  layout.activity=_activity;
  layout.page=_state.page;
  layout.conversation=_handset.phase==PhonePhase::Conversation;
  layout.melee=_weapon==Weapon::Melee && _aiming && _canKick;
  for (int i=0;i<Count;++i)
    layout.visible[i]=_buttons[i] && !_buttons[i].hidden;
  const auto runs=FormatHelp(message,layout);
  if (runs.empty()) return nil;
  const CGFloat h=_area.size.height, w=_area.size.width;
  const CGFloat size=std::clamp<CGFloat>(h*.024,14,22);
  UIFont* font=[UIFont systemFontOfSize:size weight:UIFontWeightSemibold];
  NSMutableAttributedString* body=[[NSMutableAttributedString alloc] initWithString:@""];
  std::array<bool,Count> targets{};
  for (const auto& run:runs) {
    if (run.icon!=Count) {
      UIImage* glyph=nil;
      for (UIView* child in _buttons[run.icon].subviews)
        if ([child isKindOfClass:UIImageView.class]) { glyph=((UIImageView*)child).image; break; }
      if (!glyph || glyph.size.height<=0 || glyph.size.width<=0) return nil;
      NSTextAttachment* attachment=[NSTextAttachment new];
      attachment.image=[glyph imageWithTintColor:UIColor.whiteColor renderingMode:UIImageRenderingModeAlwaysOriginal];
      const CGFloat scale=size*1.18/std::max(glyph.size.width,glyph.size.height);
      const CGFloat height=scale*glyph.size.height;
      attachment.bounds=CGRectMake(0,(font.capHeight-height)*.5,scale*glyph.size.width,height);
      [body appendAttributedString:[NSAttributedString attributedStringWithAttachment:attachment]];
      targets[run.icon]=true;
      if (PassengerFire(_layout,run.icon)) {
        targets[Gas]=layout.visible[Gas];
        targets[DriveByRight]=layout.visible[DriveByRight];
      }
      if (FlightWeapon(run.icon)) for (Action a:flightWeapons)
        if (FlightSource(a)==FlightSource(run.icon) && layout.visible[a]) targets[a]=true;
      continue;
    }
    UIColor* color=UIColor.whiteColor;
    switch (run.color) {
      case u'r': color=UIColor.systemRedColor; break;
      case u'y': color=UIColor.systemYellowColor; break;
      case u'g': color=UIColor.systemGreenColor; break;
      case u'b': color=UIColor.systemTealColor; break;
      case u'p': color=UIColor.systemPurpleColor; break;
    }
    NSString* string=[[NSString alloc] initWithCharacters:(const unichar*)run.text.data() length:run.text.size()];
    if (!string) return nil;
    [body appendAttributedString:[[NSAttributedString alloc] initWithString:string
        attributes:@{NSFontAttributeName:font,NSForegroundColorAttributeName:color}]];
  }
  UILabel* label=[UILabel new];
  label.numberOfLines=0;
  label.attributedText=body;
  const CGFloat pad=ceil(size*.33);
  const CGSize fit=[label sizeThatFits:CGSizeMake(w*.31,CGFLOAT_MAX)];
  if (!fit.width || fit.height>h*.32) return nil;
  label.frame=CGRectMake(pad,pad,ceil(fit.width),ceil(fit.height));
  const CGFloat textX=HelpTextX(_layout,_hud&Radar);
  CGRect frame=CGRectMake(CGRectGetMinX(_area)+w*(textX-.010),CGRectGetMinY(_area)+h*message.y,
                          ceil(fit.width)+2*pad,ceil(fit.height)+2*pad);
  // Respect the player's saved button positions, including incoming calls.
  for (int i=0;i<Count;++i) {
    if (!layout.visible[i]) continue;
    UIView* v=_buttons[i];
    CGRect rect=v.bounds;
    rect.origin=CGPointMake(v.center.x-rect.size.width*.5,v.center.y-rect.size.height*.5);
    if (CGRectIntersectsRect(rect,frame)) return nil;
  }
  UIView* box=[[UIView alloc] initWithFrame:frame];
  box.backgroundColor=[UIColor colorWithWhite:0 alpha:.76];
  box.userInteractionEnabled=NO;
  [box addSubview:label];
  _helpTargets=targets;
  return box;
}

- (void)updateHelp:(const touch::Context&)game active:(BOOL)active {
  if (!active || !game.help || (_hud&Disabled)) {
    if (_helpSerial) [self clearHelp];
    return;
  }
  const auto serial=game.help->serial;
  if (_helpDirty || serial!=_helpSerial) {
    _helpDirty=false;
    [_helpBox removeFromSuperview];
    _helpSerial=serial;
    _helpBox=[self makeHelp:*game.help];
    if (TouchTraceEnabled())
      fprintf(stderr,"[touch-help] serial=%llu mode=%d cue=%d display=%s\n",
              (unsigned long long)serial,int(_layout),int(_state.cue),_helpBox ? "touch" : "native");
    if (_helpBox) {
      _helpBox.hidden=YES;
      [self insertSubview:_helpBox atIndex:0];
    }
    preparedHelp=_helpBox ? serial : 0;
  }
  if (!_helpBox) return;
  _helpBox.hidden=!game.helpReplaced;
  if (!game.helpReplaced || _pulsedHelp==serial) return;
  _pulsedHelp=serial;
  for (int i=0;i<Count;++i) {
    if (!_helpTargets[i]) continue;
    CALayer* layer=_buttons[i].layer;
    CABasicAnimation* rim=[CABasicAnimation animationWithKeyPath:@"borderColor"];
    rim.fromValue=(__bridge id)[UIColor colorWithRed:1 green:.74 blue:.22 alpha:1].CGColor;
    rim.toValue=(__bridge id)layer.borderColor;
    rim.duration=.85;
    [layer addAnimation:rim forKey:@"touchHelp"];
  }
}

- (void)releaseAll {
  [self clearInputKeepingStick:NO brake:NO gas:NO flight:0];
}

- (void)clearInputKeepingStick:(BOOL)stick brake:(BOOL)brake gas:(BOOL)gas flight:(unsigned)flight {
  [self clearHelp];
  _tracks.clear();
  if (!(flight & ((1u<<10)|(1u<<11)))) _flight={};
  _state.rear=false;
  [self cancelTyping];
  _burst={};
  _pull={};
  _trim={};
  touch::precisionTarget=noHandle;
  _manualUntil=_hiddenAt=_switchUntil=0;
  touch::openBurst=touch::softCover=touch::protectedBurst=touch::touchAssist=false;
  _zoom = {};
  _pinch = {};
  menuPointer.cancel();
  computerPointer.cancel();
  _browser={};
  _desktopKey={};
  _stand={};
  touch::scopeRequest=0;
  touch::freeAim=touch::firing=false;
  world.clear();
  _aiming=false;
  _guide={};
  chase.issue();
  _mark.hidden=YES;
  _rideAimUntil=0;
  _steering = 0;
  _enterAt = _radarUntil = 0;
  _carArrow.hidden = _coverArrow.hidden = YES;
  _fireArrow.hidden=_otherFireArrow.hidden=YES;
  touch::fireBearingRequested=false;
  _stickTaps={};
  _handset.cancelInput();
  _stationKeys = {};
  touch::phoneInput=false;
  _holdRing.hidden=YES;
  touch::panning=false;
  touch::running = false;
  std::fill_n(_until, Count, 0.);
  _combat = {};
  touch::aiming = false;
  touch::meleeHeld = false;
  touch::switchTarget = 0;
  _ring.hidden = _knob.hidden = YES;
  _lookX = _lookY = 0;
  if (!g_pad) return;
  const unsigned kept=KeptPadSlots(_rideMap,flight,gas,brake);
  for (int i=0;i<SDL_GAMEPAD_BUTTON_COUNT;++i) {
    bool preserve=false;
    for (int slot=0;slot<10;++slot)
      if (padKeys[slot]==i && (kept & (1u<<slot))) preserve=true;
    if (!preserve) SDL_SetJoystickVirtualButton(g_pad,i,false);
  }
  for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i) {
    if (stick && (i==SDL_GAMEPAD_AXIS_LEFTX || i==SDL_GAMEPAD_AXIS_LEFTY)) continue;
    if ((kept & (1u<<11)) && i==SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) continue;
    if ((kept & (1u<<10)) && i==SDL_GAMEPAD_AXIS_LEFT_TRIGGER) continue;
    SDL_SetJoystickVirtualAxis(g_pad,i,i >= SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? Trigger(false) : 0);
  }
}

- (void)refresh {
  _helpDirty=true;
  float shift=0;
  const auto size=self.bounds.size;
  if (!_desktop && (Driver(_layout) || _layout==Vehicle) && size.width>0 && size.height>0) {
    for (Action a:{Gas,Brake}) {
      const auto f=_buttons[a].frame;
      shift=std::max(shift,PedalClearance(CGRectGetMinX(f)/size.width,CGRectGetMinY(f)/size.height,
                                         CGRectGetMaxX(f)/size.width,CGRectGetMaxY(f)/size.height));
    }
  }
  raceShift.store(shift,std::memory_order_relaxed);
  if (_desktop) return;
  const bool phone=PhoneView(_layout);
  const Panel panel{_layout,_weapon,_hud,_slot,_state,_activity,_handset.phase,_expanded,
                    _aiming,_save,_car.nearby,_canKick,_raw,_raw && WorldBindings(_rawOrigin),
                    _manualAir,CACurrentMediaTime()<_sceneUntil,_taxiSpeed.available(_vehicle)};
  for (const auto& b : Buttons(_layout)) {
    UIView* v = _buttons[b.action];
    if (phone && (b.action==Accept || b.action==Cancel)) {
      const auto rest=_phoneRest[b.action==Cancel];
      if (_handset.phase==PhonePhase::Signal) {
        const auto p=RingButton(b.action,_area.size.width,_area.size.height);
        v.bounds=CGRectMake(0,0,2*p.radius,2*p.radius);
        v.center=CGPointMake(_area.origin.x+p.x,_area.origin.y+p.y);
      } else {
        v.bounds=CGRectMake(0,0,rest.size.width,rest.size.height);
        v.center=CGPointMake(CGRectGetMidX(rest),CGRectGetMidY(rest));
      }
    }
    const auto resolved=panel.resolve(b);
    v.hidden=!resolved.visible;
    if (v.hidden) continue;
    const auto& shown=resolved.button;
    const bool neutralIcon=resolved.neutral;
    Decorate(v,shown,neutralIcon ? Weapon::Other : _weapon,
             _save,_aiming,!_expanded);
    if (phone && _handset.call() && b.action == Accept) v.backgroundColor = [UIColor colorWithRed:.04 green:.52 blue:.29 alpha:.95];
    if (phone && _handset.call() && b.action == Cancel) v.backgroundColor = [UIColor colorWithRed:.78 green:.15 blue:.2 alpha:.95];
  }

}

- (touch::Point)normalized:(CGPoint)p {
  return touch::Point::normalize(p.x,p.y,self.bounds.size.width,self.bounds.size.height);
}

- (void)closeTrainer {
  if (!_trainerShade) return;
  trainer.close();
  [_trainerShade removeFromSuperview];
  _trainerShade=nil;
  _trainerList=nil;
  _trainerId=0;
  [self refresh];
}

- (void)openTrainer {
  if (_trainerShade) { [self closeTrainer]; return; }
  if (!sceneState.read().trainerAvailable || !g_pad || !overlayActive.load()) return;
  [self releaseAll];
  for (UIView* v : _buttons) v.hidden=YES;
  _trainerShade=[[UIControl alloc] initWithFrame:self.bounds];
  _trainerShade.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
  _trainerShade.backgroundColor=[UIColor colorWithWhite:0 alpha:.36];
  [_trainerShade addTarget:self action:@selector(closeTrainer) forControlEvents:UIControlEventTouchUpInside];
  [self addSubview:_trainerShade];
  [self bringSubviewToFront:_f4];
  trainer.show();
}

- (void)trainerTap:(UIButton*)button {
  if (!_trainerShade || ![button isDescendantOfView:_trainerShade] || !sceneState.read().trainerAvailable) return;
  const int code=int(button.tag);
  trainer.press(_trainerId,code<0 ? code : code/3,code<0 ? 0 : code%3-1);
}

- (UIButton*)trainerButton:(NSString*)title tag:(NSInteger)tag rect:(CGRect)rect {
  UIButton* button=[UIButton buttonWithType:UIButtonTypeSystem];
  button.frame=rect;
  button.tag=tag;
  button.tintColor=UIColor.whiteColor;
  button.titleLabel.font=[UIFont boldSystemFontOfSize:17];
  button.titleLabel.adjustsFontSizeToFitWidth=YES;
  [button setTitle:title forState:UIControlStateNormal];
  [button addTarget:self action:@selector(trainerTap:) forControlEvents:UIControlEventTouchUpInside];
  return button;
}

- (BOOL)trainerTick:(const touch::Context&)game {
  const bool allowed=game.trainerAvailable && !_raw && !_tools && !_utility &&
      !_manualAir && (game.frame!=_lastFrame || CACurrentMediaTime()<_freshUntil);
  if (!allowed || !trainer.open.load()) [self closeTrainer];
  if (!_f4 && allowed) {
    _f4=[UIButton buttonWithType:UIButtonTypeSystem];
    _f4.layer.borderWidth=1.5;
    _f4.layer.borderColor=[UIColor colorWithWhite:1 alpha:.75].CGColor;
    _f4.tintColor=UIColor.whiteColor;
    _f4.titleLabel.font=[UIFont boldSystemFontOfSize:17];
    _f4.accessibilityLabel=@"Trainer F4";
    [_f4 setTitle:@"F4" forState:UIControlStateNormal];
    [_f4 addTarget:self action:@selector(openTrainer) forControlEvents:UIControlEventTouchUpInside];
    [self addSubview:_f4];
  }
  _f4.hidden=!allowed || _expanded;
  if (!allowed) return NO;
  const CGRect area=Usable(self);
  const CGFloat d=std::clamp<CGFloat>(area.size.height*.064,44,56);
  if (!_trainerShade) _f4.frame=CGRectMake(area.origin.x+area.size.width*TrainerX(game.layout)-d/2,
                       area.origin.y+std::max<CGFloat>(2,area.size.height*.063-d/2),d,d);
  // A saved layout may place a game button in the default F4 slot.
  if (!_trainerShade && !_f4.hidden) {
    const CGRect preferred=_f4.frame;
    for (int i=0;i<9;i++) {
      const CGFloat shift=((i+1)/2)*(i%2 ? 1 : -1)*(d+6);
      const CGRect candidate=CGRectOffset(preferred,shift,0);
      if (CGRectGetMinX(candidate)<area.origin.x+area.size.width*.19 ||
          CGRectGetMaxX(candidate)>area.origin.x+area.size.width*.81) continue;
      bool free=true;
      for (UIView* v : _buttons)
        if (v && !v.hidden && CGRectIntersectsRect(CGRectInset(candidate,-3,-3),v.frame)) {
          free=false; break;
        }
      if (free) { _f4.frame=candidate; break; }
    }
  }
  _f4.layer.cornerRadius=d/2;
  _f4.backgroundColor=_trainerShade ? UIColor.systemOrangeColor : [UIColor colorWithWhite:0 alpha:.52];
  if (!_trainerShade) return NO;
  if (_lastFrame!=game.frame) { _lastFrame=game.frame; _freshUntil=CACurrentMediaTime()+.4; }
  TrainerBridge::Page page;
  if (!trainer.read(_trainerId,page)) return YES;
  const CGFloat offset=_trainerPage==page.number ? _trainerList.contentOffset.y : 0;
  _trainerPage=page.number;
  _trainerId=page.id;
  for (UIView* v in _trainerShade.subviews) [v removeFromSuperview];
  const CGFloat w=std::min<CGFloat>(420,area.size.width*.68), row=50;
  const CGFloat height=std::min<CGFloat>(area.size.height*.78,row*(1+page.rows.size()));
  UIView* panel=[[UIView alloc] initWithFrame:CGRectMake(CGRectGetMidX(area)-w/2,
    CGRectGetMidY(area)-height/2+10,w,height)];
  panel.backgroundColor=[UIColor colorWithWhite:.04 alpha:.95];
  panel.layer.cornerRadius=12; panel.clipsToBounds=YES;
  [_trainerShade addSubview:panel];
  UILabel* title=[[UILabel alloc] initWithFrame:CGRectMake(0,0,w,row)];
  title.text=@(page.title.c_str()); title.textAlignment=NSTextAlignmentCenter;
  title.textColor=UIColor.systemOrangeColor; title.font=[UIFont boldSystemFontOfSize:18];
  [panel addSubview:title];
  [panel addSubview:[self trainerButton:@"‹" tag:-2 rect:CGRectMake(0,0,54,row)]];
  UIButton* close=[self trainerButton:@"×" tag:-1 rect:CGRectMake(w-54,0,54,row)];
  [close removeTarget:self action:@selector(trainerTap:) forControlEvents:UIControlEventTouchUpInside];
  [close addTarget:self action:@selector(closeTrainer) forControlEvents:UIControlEventTouchUpInside];
  [panel addSubview:close];
  _trainerList=[[UIScrollView alloc] initWithFrame:CGRectMake(0,row,w,height-row)];
  _trainerList.contentSize=CGSizeMake(w,row*page.rows.size());
  _trainerList.contentOffset=CGPointMake(0,offset);
  [panel addSubview:_trainerList];
  for (int i=0;i<int(page.rows.size());++i) {
    const auto& entry=page.rows[i];
    const bool adjust=entry.value.starts_with("<");
    NSString* label=[NSString stringWithFormat:@"  %s   %s",entry.label.c_str(),entry.value.c_str()];
    UIButton* choice=[self trainerButton:label tag:3*i+1 rect:CGRectMake(0,row*i,w-(adjust ? 102 : 0),row)];
    choice.contentHorizontalAlignment=UIControlContentHorizontalAlignmentLeft;
    if (!(i%2)) choice.backgroundColor=[UIColor colorWithWhite:1 alpha:.08];
    [_trainerList addSubview:choice];
    if (adjust) {
      [_trainerList addSubview:[self trainerButton:@"−" tag:3*i rect:CGRectMake(w-102,row*i,50,row)]];
      [_trainerList addSubview:[self trainerButton:@"+" tag:3*i+2 rect:CGRectMake(w-52,row*i,50,row)]];
    }
  }
  return YES;
}

- (void)desktopTap:(UIButton*)sender {
  const auto context=sceneState.read();
  if (!_desktop || !context.computer || !touch::computerActive.load() ||
      !g_pad || CACurrentMediaTime()>=_freshUntil || _desktopKey.key!=Count) return;
  _browser={};
  computerPointer.cancel(true);
  if (sender.tag==Keyboard) {
    if (_tools) [self cancelTyping]; else if (_web.keyboard()) [self showKeyboard];
    return;
  }
  [self cancelTyping];
  if (sender.tag==Pickup && context.web) {
    if (!_web.returning && _desktopKey.press(Pickup,true))
      _web.tap(WebInput::Area::Outside,CACurrentMediaTime());
  } else _desktopKey.press(Action(sender.tag));
}

- (void)showDesktopBar {
  // Leave the address field (y = 6.5% of the screen) tappable.
  const CGFloat y=self.safeAreaInsets.top;
  const CGFloat d=std::clamp<CGFloat>(std::floor(self.bounds.size.height*.065-y-2),32,48);
  const CGFloat width=3*d+24;
  _desktopBar=[[UIStackView alloc] initWithFrame:CGRectMake(
      CGRectGetMidX(_area)-width*.5,y,width,d)];
  _desktopBar.spacing=12;
  _desktopBar.distribution=UIStackViewDistributionFillEqually;
  const Action actions[]={Pause,Keyboard,Pickup};
  NSArray* icons=@[@"pause.fill",@"keyboard",@"rectangle.portrait.and.arrow.right"];
  NSArray* labels=Russian() ? @[@"Пауза",@"Клавиатура",@"Выйти из компьютера"] :
                              @[@"Pause",@"Keyboard",@"Log out"];
  for (int i=0;i<3;i++) {
    UIButton* button=[UIButton buttonWithType:UIButtonTypeSystem];
    button.tag=actions[i];
    button.accessibilityLabel=labels[i];
    button.layer.cornerRadius=d*.5;
    button.layer.borderWidth=1.25;
    button.layer.borderColor=[UIColor colorWithWhite:1 alpha:.65].CGColor;
    button.backgroundColor=[UIColor colorWithWhite:.035 alpha:.64];
    button.tintColor=UIColor.whiteColor;
    UIImage* image=[UIImage systemImageNamed:icons[i]];
    if (!image) image=[UIImage systemImageNamed:@"arrow.right"];
    [button setImage:image forState:UIControlStateNormal];
    [button addTarget:self action:@selector(desktopTap:) forControlEvents:UIControlEventTouchUpInside];
    [_desktopBar addArrangedSubview:button];
  }
  [self addSubview:_desktopBar];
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
  bool stick=false, gas=false, brake=false;
  unsigned flight=0;
  for (const auto& [id,t]:kept) {
    stick|=t.stick || t.action==SteerLeft || t.action==SteerRight;
    brake|=t.action==Brake;
    gas|=t.action==Gas;
    if (FlightButton(t.action)) flight|=1u<<PadSlot(t.action);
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
  [_desktopBar removeFromSuperview];
  _desktopBar=nil;
  if (_desktop) { raceShift=0; [self showDesktopBar]; return; }
  NSDictionary* positions = [NSUserDefaults.standardUserDefaults dictionaryForKey:layoutKey];
  for (const auto& b : Buttons(layout)) {
    UIView* v = Disc(self,b,layout,positions,_walkingPhone);
    _buttons[b.action] = v;
    if (PhoneView(layout) && (b.action==Accept || b.action==Cancel))
      _phoneRest[b.action==Cancel]=v.frame;
    [self insertSubview:v belowSubview:_ring];
  }
  [self refresh];
}

// Leave the action at thumb height. Only the rim marker turns with the camera.
- (void)placeArrow:(UIImageView*)arrow action:(Action)action direction:(ScreenPoint)d {
  arrow.hidden=YES;
  if (((action==Use || action==Cover) && _layout!=Foot) || _save || !std::isfinite(d.x) || !std::isfinite(d.y) ||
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

- (void)computerTouches:(NSSet<UITouch*>*)touches phase:(UITouchPhase)phase {
  const auto live=sceneState.read();
  if (!live.computer || _desktopKey.key!=Count || !touch::computerActive.load() ||
      CACurrentMediaTime()>=_freshUntil || _web.returning) return;
  for (UITouch* finger in touches) {
    auto pt=[finger locationInView:self];
    const auto id=reinterpret_cast<uintptr_t>((__bridge void*)finger);
    const touch::Point pos{pt.x,pt.y},unit=[self normalized:pt];
    const double now=CACurrentMediaTime();
    using Area=WebInput::Area;
    const auto field=live.web ? WebInput::area(unit,live.webScale) : Area::Page;
    if (_tools) {
      if (phase!=UITouchPhaseBegan || (field!=Area::Address && field!=Area::Outside)) continue;
      [self cancelTyping];
    }
    if (phase==UITouchPhaseBegan)
      _browser.begin(id,pos,unit,now,computerPointer,field==Area::Outside);
    else if (phase==UITouchPhaseMoved) _browser.move(id,pos,unit,now,computerPointer);
    else {
      const bool single=_browser.shortTap(id,pos,now);
      const bool margin=_browser.margin;
      const auto origin=WebInput::area(_browser.anchor,live.webScale);
      const bool shortcut=live.web ? _web.shortcut(_browser.anchor,_browser.secondAnchor,live.webScale)
                                   : _web.keyboard();
      const bool pair=_browser.end(id,pos,unit,now,computerPointer);
      if (live.web && single && origin==field && margin==(field==Area::Outside) && _web.tap(field,now)) {
        computerPointer.cancel(true);
        _desktopKey.press(Pickup,true);
      } else if (pair && shortcut) [self showKeyboard];
    }
  }
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  if (_desktop) { [self computerTouches:touches phase:UITouchPhaseBegan]; return; }
  if (_trainerShade || _tools || CGRectIsEmpty(_area) || !g_pad) return;
  const double now = CACurrentMediaTime();
  for (UITouch* finger in touches) {
    Track t;
    t.start = t.last = t.at = [finger locationInView:self];
    t.began = now;
    t.action = [self hit:t.at];
    if (t.action!=Count) _stickTaps={};
    // A new game snapshot may arrive between display ticks. Do not
    // turn a tap on an old mission icon into the next task's action.
    if (_roles && !_raw && (MiniPanel(_layout) || _state.cue!=Cue::None) &&
        !PhoneView(_layout) && t.action!=Count && t.action!=Pause && t.action!=Nav && t.action!=More) {
      const auto live=sceneState.read();
      if (now>=_freshUntil || live.layout!=_layout || live.session!=_scriptSession ||
          live.activity!=_activity || live.vehicle!=_vehicle || live.cue!=_state.cue ||
          live.phone || live.computer || (live.hud&Disabled)) continue;
    }
    // Consume this touch here, even when a prompt changed between
    // presentation and touch-down. It must never become pickup or skip.
    if (!_raw && t.action!=Count && !_save && !_state.computer &&
        t.action==StandSlot(_layout,_state.cue)) {
      if (now<_freshUntil) _stand.press(_layout,t.action,_state.cue,sceneState.read());
      continue;
    }
    if (_layout==Transit && _state.taxi && CabAction(t.action)) {
      const auto active=sceneState.read();
      if (now>=_freshUntil || !active.taxiRide || active.vehicle!=_vehicle ||
          active.layout!=Transit || _taxiSpeed.panel(active)!=_state.cab || !CabAvailable(t.action,_state.cab)) continue;
      // One edge per tap. A held address confirmation must never pay for a skip.
      if (_until[Accept]>now || _until[Cancel]>now || _until[Hurry]>now) continue;
      if (t.action==Hurry) {
        if (!_taxiSpeed.take(active)) continue;
        [self refresh];
      }
      _until[t.action]=now+.09;
      continue;
    }
    if (_layout==Foot && t.action==Sprint && (_hud&InCover)) {
      const auto active=sceneState.read();
      if (now<_freshUntil && RunExits(active.layout,active.hud) && !_save && _until[Cover]<=now)
        _until[Cover]=now+.095;
      continue;
    }
    if (t.action==Pickup || t.action==DriveBy || RideShot(_layout,t.action) || t.action==TrackAim) {
      const auto latest=sceneState.read();
      if (_roles && (latest.layout!=_layout || latest.vehicle!=_vehicle ||
          latest.computerUse!=_state.computer || latest.hose!=_state.hose)) continue;
      if (_state.computer && (t.action==Pickup || t.action==DriveBy)) {
        if (now>=_freshUntil || _until[t.action]>now) continue;
        touch::computerPressed=true;
        _until[t.action]=now+.09;
        continue;
      }
    }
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
    if (t.action==CounterPunch && (!_canKick || !_aiming || !sceneState.read().melee)) continue;
    if (t.action==Keyboard || t.action==Bindings) {
      const bool edit=t.action==Bindings;
      [self releaseAll];
      if (edit) [self chooseBinding:-1]; else [self showKeyboard];
      return;
    }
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
    if (PhoneView(_layout) && !KeepPedal(t.action) && !FlightButton(t.action)) {
      if (t.action==Pause) { _handset.cancelInput(); _until[Pause]=now+.105; continue; }
      const auto p=[self normalized:t.at];
      if (t.action!=Count || (!_state.photo && OnHandset(p.x,p.y))) {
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
          const double delay=_handset.browsing() && !_state.photo ? PhoneRepeat(t.action,true) : 0;
          if (delay) t.repeatAt=now+delay;
          if (Arrow(t.action) && _handset.browsing()) {
            if (t.action==Down && _handset.menuButton()) t.repeatAt=0;
            _handset.pressDisc(t.action);
            t.sent=true;
          }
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
    if (_roles && t.action==Use && (_layout==Pilot || _layout==Boat || _layout==Passenger)) {
      const auto latest=sceneState.read();
      if (now>=_freshUntil || latest.vehicle!=_vehicle || latest.layout!=_layout ||
          (latest.hud&Disabled) || GuardExit(_layout,latest.hud)!=GuardExit(_layout,_hud)) continue;
    }
    t.guarded=(t.action==Use && GuardExit(_layout,_hud)) || t.action==Skip || t.action==CutAway;
    if (t.action==LookBack && _layout==Transit) {
      const auto latest=sceneState.read();
      if (!latest.taxiRide || latest.vehicle!=_vehicle || now>=_freshUntil) continue;
    }
    if (t.action==VehicleWeapon || t.action==LookBack || t.action==Camera) {
      chase.issue();
      _guide={};
    }
    const bool vehicleShot=RideShot(_layout,t.action) ||
                           (_layout==Pilot && FlightWeapon(t.action));
    if (vehicleShot || t.action==Attack || (t.action==Aim && _burst.intent==Burst::Stopped)) {
      _burst={};
      touch::openBurst=touch::protectedBurst=false;
    }
    if (vehicleShot && _assist && CombatRole(_layout,_hud) && (_hud&CanAct) && !(_hud&NoAssist) &&
        !TerminalOwner(_layout,_hud,_state) && chase.read().kind==AimOrder::Idle) {
      AimOrder shot;
      shot.kind=AimOrder::Fire;
      shot.vehicle=_vehicle;
      shot.aspect=float(self.bounds.size.width/self.bounds.size.height);
      chase.issue(shot);
    }
    if (t.action==Gas) t.pedal.armed=_combo && _guide.active && _state.cue!=Cue::Hotwire;
    if (t.action==Count && !t.scroll && !t.pointer) {
      const auto p=[self normalized:t.at];
      t.station.tracking=RadioStrip(_layout,_hud,p.x,p.y);
    }
    const auto origin=[self normalized:t.at];
    t.stick = !t.station.tracking && !t.pointer && !t.scroll && t.action==Count &&
              (_state.photo ? origin.x<.5 : StickStart(_layout,origin.x,origin.y));
    if (!t.stick) _stickTaps={};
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
      if (fighting && _enabled && !_combat.latched && (_hud&CanAct)) {
        world.nearest();
        [self enterFight];
      }
      _combat.begin(now,_weapon,_enabled && !(_roles && (_hud&InCover) && !_aiming),_aiming,kick);
    }
    if ((Driver(_layout) || _layout==DrivingPhone) && (t.action==Gas || t.action==Brake))
      _until[t.action==Gas ? Brake : Gas]=0;
    if (FlightButton(t.action)) {
      _until[OppositeFlight(t.action)]=0;
      // Restart small separate landing taps even between display frames.
      if (LiftButton(t.action) && std::none_of(_tracks.begin(),_tracks.end(),
          [](const auto& pair){ return LiftButton(pair.second.action); })) _flight={};
    }
    if (t.action == Sprint && _layout == Foot) {
      if (std::any_of(_tracks.begin(),_tracks.end(),[](const auto& e){return e.second.action == Sprint;}))
        continue;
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
        _walkingPhone=game.layout==Foot;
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
    if (!t.guarded && t.action!=LookBack && !(t.action==Camera && SharedCamera(_layout)) && t.action!=RadioPower && t.action != Count && t.action != Aim && t.action != WeaponCycle && t.action != Radio &&
        t.action != Attack && t.action != SteerLeft && t.action != SteerRight)
      _until[t.action] = now + .082;
    _tracks[(__bridge void*)finger] = t;
  }
}

- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
  if (_desktop) { [self computerTouches:touches phase:UITouchPhaseMoved]; return; }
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
    if (t.stick && std::hypot(t.at.x-t.start.x,t.at.y-t.start.y)>10) t.swiped=true;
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
    const bool camera=t.action==Count && !t.radar && !t.stick && !t.tapOnly &&
                      !t.pointer && !t.scroll && !t.pinch && !_state.photo &&
                      !MiniPanel(_layout) && !PhoneView(_layout) && _layout!=Menu;
    const double slop=camera ? LookSlop(_aiming,_state.optic) :
                      (t.action==TrackAim || t.radar || worldTap ? 16. : 5.);
    if (std::hypot(dx,dy)>slop) {
      if (!t.swiped && (Chasing(_layout) || _layout==Pilot) && ((!t.stick && t.action==Count) ||
          RideShot(_layout,t.action) || t.action==DriveByLeft)) {
        // Dragging Fire trims the existing lock. A free camera drag
        // still releases it, as does dragging Fire without a visible person.
        if (t.action==Count || !_guide.visible || !_guide.active || _guide.car ||
            _guide.state.blocked || _preview) {
          chase.issue();
          _guide={};
        }
      }
      if (t.action==Count || t.action==TrackAim || RideShot(_layout,t.action) || t.action==DriveByLeft)
        t.swiped=true;
    }
    if (Driver(_layout) && _state.cue!=Cue::Hotwire && (t.action==Gas || t.action==Brake)) {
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
      if (hit==Count && fire && CombatRole(_layout,_hud) && std::hypot(dx,dy)>=12 &&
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
    if (_state.optic && (t.action==ScopeZoom || t.action==ZoomOut)) {
      const Action hit=[self hit:t.at];
      if (hit==ZoomOut || hit==ScopeZoom) {
        _until[t.action]=0;
        t.action=hit;
      }
    }
    if (FlightButton(t.action)) {
      // Slide within a row without accidentally changing the other axis.
      const auto next=[self hit:t.at];
      if (next==OppositeFlight(t.action)) {
        _until[t.action]=0;
        t.action=next;
        _until[next]=CACurrentMediaTime()+.082;
      }
      continue;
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
  if (_desktop) { [self computerTouches:touches phase:UITouchPhaseEnded]; return; }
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
      if (RadarHeld(now-t.began,t.swiped,PhoneView(_layout)) && std::hypot(end.x-t.start.x,end.y-t.start.y)<=16)
        _radarUntil=now+.08;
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
        if (!t.sent && [self hit:end]==t.action &&
            (t.action!=Photo || (_state.photo && sceneState.read().photo))) _handset.press(t.action);
      } else if (_handset.browsing() && !t.drag.moved && now-t.began<.4 &&
                 std::hypot(end.x-t.start.x,end.y-t.start.y)<10)
        _handset.press(Accept);
      continue;
    }
    if (t.stick) {
      _ring.hidden = _knob.hidden = YES;
      const auto live=sceneState.read();
      if (!_raw && !_expanded && !_save && !_tools && !_preview && !live.save && !live.phone &&
          !live.computer && now<_freshUntil && _layout==Foot && live.cue==_state.cue &&
          CanTapCrouch(live.layout,live.hud,live.cue)) {
        if (_stickTaps.release(t.began,now,t.start.x,t.start.y,t.swiped ||
                              std::hypot(end.x-t.start.x,end.y-t.start.y)>10))
          _until[Crouch]=now+.105;
      } else _stickTaps={};
      continue; // Neither tap can select a target.
    }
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
    if (t.action==RadioPower) {
      if (now-t.began>=radioDelay) _until[RadioPower]=now+.55;
      continue;
    }
    if (t.action==Radio) {
      if (t.radioHeld==Count) _stationKeys.push(RadioStep(end.x-t.start.x));
      continue;
    }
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
      const auto live=sceneState.read();
      if (live.layout==Foot && !((_hud|live.hud)&(PromptB|Disabled)) && now<_freshUntil)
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
  if ([self trainerTick:context]) return;
  if (_desktop!=context.computer) {
    _desktop=context.computer;
    _web={};
    _handset={};
    _manualAir=_raw=_utility=_expanded=false;
    [self show:Menu];
  }
  if (_desktop) {
    if (_lastFrame!=context.frame) { _lastFrame=context.frame; _freshUntil=now+.4; }
    _desktopBar.hidden=now>=_freshUntil || !touch::computerActive.load();
    if (_desktopBar.hidden) { [self releaseAll]; return; }
    if (!CGRectEqualToRect(Usable(self),_area)) [self show:Menu];
    _web.observe(context.web,now);
    for (UIButton* item in _desktopBar.arrangedSubviews) {
      if (item.tag==Keyboard) item.enabled=_web.keyboard();
      if (item.tag==Pickup) {
        item.enabled=!_web.returning;
        item.accessibilityLabel=context.web ? (Russian() ? @"К рабочему столу" : @"Return to desktop") :
            (Russian() ? @"Выйти из компьютера" : @"Log out");
      }
    }
    const Action command=_desktopKey.sample(context.frame,context.cue,context.hud,context.web);
    SDL_SetJoystickVirtualButton(g_pad,START,command==Pause);
    SDL_SetJoystickVirtualButton(g_pad,LB,command==Pickup);
    SDL_SetJoystickVirtualButton(g_pad,B,command==Cancel);
    _browser.tick(now,computerPointer);
    [self sampleTyping:context.frame];
    return;
  }
  const bool phoneChanged=_handset.observe(now,context);
  const bool photo=_handset.browsing() && _handset.fresh(now) && context.photo;
  if (phoneChanged || photo!=_state.photo) {
    if (photo!=_state.photo) {
      _handset.cancelInput();
      _ring.hidden=_knob.hidden=YES;
    }
    std::erase_if(_tracks,[&](const auto& p){
      const auto& t=p.second;
      return t.phoneKey || t.scroll || (photo!=_state.photo && t.action==Count);
    });
  }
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
  auto hud=context.hud | (_assist ? 0u : uint32_t(NoAssist)) |
                   (_secondFire ? uint32_t(SecondFire) : 0u);
  const bool current=context.frame && (_lastFrame!=context.frame || now<_freshUntil);
  if (!current) hud&=~CanCover;
  // The terminal owns LB in this state, including the hidden pedal zone.
  if (context.computerUse && mode==Road) hud&=~(GunReady|ThrowReady);
  if (mode==Foot && (((_hud^hud)&InCover) || (!current && (hud&InCover)))) {
    // A held Run cannot press Leave on entry, or start running on exit.
    _until[Cover]=_until[Sprint]=0;
    std::erase_if(_tracks,[](const auto& pair) {
      return pair.second.action==Cover || pair.second.action==Sprint;
    });
  }
  if (mode==Foot && (_hud&(CanCover|InCover)) && !(hud&(CanCover|InCover))) {
    _until[Cover]=0;
    std::erase_if(_tracks,[](const auto& pair){ return pair.second.action==Cover; });
  }
  if (mode==Scene && _sceneUntil && now>=_sceneUntil) {
    _sceneUntil=0;
    [self refresh];
  }
  if (!current && (mode==Pilot || mode==Boat || mode==Passenger)) {
    _until[Use]=0;
    std::erase_if(_tracks,[](const auto& pair){ return pair.second.action==Use; });
  }
  if (_scriptSession!=context.session || _vehicle!=context.vehicle || _activity!=context.activity || ((_hud^hud)&(Disabled|Lost|Ballad)) ||
      (_roles && (_hud&CanAct) && !(hud&CanAct) && mode==_layout && !PhoneView(mode)))
    [self releaseAll];
  if ((Chasing(mode) || mode==Pilot) && (_slot!=context.slot || _weapon!=weapon || ((_hud^hud)&(CanAct|GunReady|NoAssist)))) {
    chase.issue();
    if (mode==Passenger) _until[Gas]=0;
    std::erase_if(_tracks,[mode](auto& pair) {
      auto a=pair.second.action;
      return PassengerFire(mode,a) || a==DriveBy || a==DriveByLeft || a==DriveByRight || a==TrackAim;
    });
    for (auto& [id,f]:_tracks) f.pedal={};
    _until[DriveBy]=_until[DriveByLeft]=_until[DriveByRight]=0;
  }
  if ((_hud^hud)&(ArmedPilot|Secondary|SecondFire)) {
    for (Action a:flightWeapons) _until[a]=0;
    std::erase_if(_tracks,[](const auto& pair) {
      return FlightWeapon(pair.second.action);
    });
  }
  if ((_hud^hud)&(SpecialRide|Sticky)) {
    for (int a=BatLeft;a<=Cannon;++a) _until[a]=0;
    std::erase_if(_tracks,[](const auto& pair){ return EpisodeButton(pair.second.action); });
  }
  _scriptSession=context.session;
  const bool sameVehicle=_vehicle==context.vehicle;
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
  if (_canKick && !canKick) {
    _until[CounterPunch]=0;
    std::erase_if(_tracks,[](const auto& e){return e.second.action==CounterPunch;});
  }
  ActionState nextState{};
  nextState.climb=current && context.climb && (hud&CanCover);
  nextState.rear=mode==_layout && _state.rear;
  nextState.optic=mode==Foot && context.optic && current && (hud&Scope);
  static const bool extendedSniper=OptionOn("GTAIV_EXTENDED_SNIPER",false);
  nextState.extended=(hud&Scope) && extendedSniper;
  nextState.taxi=mode==Transit && context.taxiRide;
  _taxiSpeed.observe(context);
  nextState.cab=nextState.taxi && current ? _taxiSpeed.panel(context) : TaxiPanel{};
  nextState.photo=photo;
  nextState.page=_handset.page;
  nextState.possibleDigits=_handset.possibleDigits;
  nextState.computer=context.computerUse;
  nextState.boarding=context.boarding;
  nextState.shooting=Driver(mode) && _layout==mode && sameVehicle &&
                     now<_rideAimUntil;
  nextState.hose=context.hose;
  nextState.cue=current && !_raw ? context.cue : Cue::None;
  nextState.canopy=context.canopy;
  nextState.falling=context.falling;
  if (_state.optic!=nextState.optic || (_state.optic && !_aiming)) {
    _until[ScopeZoom]=_until[ZoomOut]=0;
    std::erase_if(_tracks,[](const auto& item) {
      const auto a=item.second.action;
      return a==ScopeZoom || a==ZoomOut;
    });
  }
  // A trigger used for ignition must never survive as a phone pedal.
  if (_state.cue==Cue::Hotwire && mode!=_layout) [self releaseAll];
  if (!current && !_raw && (MiniPanel(mode) || _state.cue!=Cue::None) && !_tracks.empty())
    [self releaseAll];
  if (PhoneView(mode) && _state.page!=nextState.page)
    std::erase_if(_tracks,[](const auto& item){return item.second.phoneKey || item.second.scroll;});
  if (mode==Foot && (!current || save || !CanTapCrouch(mode,hud,nextState.cue) ||
                     nextState.cue!=_state.cue)) {
    _stickTaps={};
    _until[Crouch]=0;
  }
  const bool roleChanged=_state!=nextState;
  if (mode==_layout && (roleChanged || _hud!=hud || save!=_save || car.nearby!=_car.nearby)) {
    auto cancelled=[&](Action a) {
      if (mode==Foot && a==Use && (save!=_save || car.nearby!=_car.nearby)) return true;
      return ChangedOwner(mode,a,_state,nextState,_hud,hud);
    };
    for (int a=0;a<Count;++a) if (cancelled(Action(a))) _until[a]=0;
    std::erase_if(_tracks,[&](const auto& pair){return cancelled(pair.second.action);});
    if (cancelled(Count)) _ring.hidden=_knob.hidden=YES;
    if (cancelled(Use)) _enterAt=0;
    if (cancelled(DriveBy) || cancelled(Gas)) {
      chase.issue();
      _guide={};
      _burst={};
      for (auto& [id,f]:_tracks) f.pedal={};
    }
  }
  _state=nextState;
  const bool changed = roleChanged || wasManual!=_manualAir || slotChanged || activityChanged || canKick!=_canKick || hud!=_hud || _weapon != weapon || save != _save || car.nearby != _car.nearby;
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
    _until[FreeAim]=_until[CounterPunch]=_until[RawTrigger]=_until[ScopeZoom]=_until[ZoomOut]=0;
    _until[Reload] = 0;
    if (weapon==Weapon::Object) _until[Pickup]=0;
    _until[Jump] = 0;
    for (auto it = _tracks.begin(); it != _tracks.end();) {
      const Action a = it->second.action;
      if (it->second.pinch || a == Attack || a == Reload || a==WeaponCycle || a == RawTrigger || a==CounterPunch || a==FreeAim || a==ScopeZoom || a==ZoomOut || (weapon==Weapon::Object && a==Pickup)) it = _tracks.erase(it);
      else ++it;
    }
  }
  _weapon = weapon;
  _save = save;
  const bool moveHandset=mode==Phone && _walkingPhone!=(context.layout==Foot);
  _walkingPhone=mode==Phone && context.layout==Foot;
  if (moveHandset || mode != _layout || !CGRectEqualToRect(Usable(self),_area)) [self show:mode];
  else if (changed || phoneChanged) [self refresh];
  const bool fresh=now<_freshUntil;
  if (_tools && (!fresh || !MiniPanel(mode) || (hud&Disabled))) [self cancelTyping];
  if (_tools) [self sampleTyping:context.frame];
  touch::touchAssist=_enabled && mode==Foot && fresh && (hud&CanAct);
  touch::touchAspect=float(self.bounds.size.width/std::max(1.,double(self.bounds.size.height)));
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
  double gasPressure=1., brakePressure=1.;
  const bool golfZoom=_activity==ActivityType::Golf && !_raw && (down[Gas] ||
      std::any_of(_tracks.begin(),_tracks.end(),[](const auto& e){return e.second.action==Gas;}));
  bool pedalFire=false,showCombo=false,radarDown=now<_radarUntil;
  _holdRing.hidden=YES;
  double dx = 0, dy = 0, travel=0;
  for (auto& [key,t] : _tracks) {
    if (t.radar && RadarHeld(now-t.began,t.swiped,PhoneView(mode))) radarDown=true;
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
    if ((a==Gas || a==Brake || a==RawTrigger) && !golfZoom && !PassengerFire(mode,a)) {
      const auto pressure=Pressure(t.at.y-t.start.y,_buttons[a].bounds.size.height*.5);
      if (a==Brake) brakePressure=pressure; else gasPressure=pressure;
    }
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
    if (a==RadioPower && now-t.began<radioDelay) continue;
    if (a==Radio && now-t.began>=radioDelay) {
      if (t.radioHeld==Count) {
        _stationKeys={};
        t.radioHeld=RadioStep(t.at.x-t.start.x);
        _until[t.radioHeld]=now+.8;
      }
      down[t.radioHeld==Left ? Right : Left]=false;
      down[t.radioHeld]=true;
    }
    if ((mode==Bike || (mode==DrivingPhone && base==Bike)) && (a==SteerLeft || a==SteerRight))
      stick.y=AxisDead((t.at.y-t.start.y)/_radius);
    if (Driver(mode) && _state.cue!=Cue::Hotwire && a==Gas) {
      pedalFire|=t.pedal.sample(_combo && _guide.active && (!t.pedal.fire || _guide.aligned));
      showCombo|=t.pedal.armed && _guide.aligned;
    }
    // Keep the image under a tapping finger still until a drag is clear.
    if (a==Count && !t.stick && !t.swiped && !MiniPanel(mode) && !_state.photo) continue;
    if (RideShot(mode,a) && !t.swiped) {
      down[a]=true;
      continue;
    }
    if (a != Count && a != WeaponCycle && a != Radio) down[a] = true;
    if (t.stick) {
      // Anchor where the finger landed, just like the original release.
      stick = Move(t.at.x-t.start.x,t.at.y-t.start.y,_radius);
      _knob.center = CGPointMake(t.start.x+stick.x*_radius,t.start.y+stick.y*_radius);
    } else if ((MiniPanel(mode) || _state.photo) && a==Count) {
      rightStick=ActivityStick((_raw || _state.photo) ? ActivityType::Generic : _activity,
                               t.at.x-t.start.x,t.at.y-t.start.y,_radius,golfZoom);
    } else if (a == Count || a == Attack || a == Sprint || RideShot(mode,a) || a == DriveByLeft || (mode==Vehicle && a==DriveByRight) || a == RawTrigger) {
      travel=std::max(travel,double(std::hypot(t.at.x-t.start.x,t.at.y-t.start.y)));
      dx += t.at.x-t.last.x;
      dy += t.at.y-t.last.y;
    }
    t.last = t.at;
  }
  const Action primaryShot=mode==Passenger ? Gas : DriveBy;
  bool flightFiring=false;
  for (Action a:flightWeapons) flightFiring|=down[a] && FlightWeaponSlot(a,hud)>=0;
  if (CombatRole(mode,hud) && !down[primaryShot] && !down[DriveByRight] && !flightFiring) {
    if (chase.read().fromFire) {
      chase.endFire();
      _guide={};
      _mark.hidden=YES;
    }
  }
  if (Driver(mode) && !_secondFire && _buttons[DriveByRight])
    _buttons[DriveByRight].hidden=!(CombatRole(mode,hud) && showCombo && !down[Brake]);
  if ((Driver(mode) || mode==DrivingPhone) && down[Brake] && _state.cue!=Cue::Hotwire) {
    down[Gas]=false;
    for (auto& [id,t]:_tracks) t.pedal={};
  } else if (pedalFire && CombatRole(mode,hud)) down[DriveBy]=true;
  if (TerminalOwner(mode,hud,_state)) down[TrackAim]=down[DriveByRight]=false;
  if (mode==Foot && (hud&Scope)) down[FreeAim]=false;
  const bool freeHeld=mode==Foot && down[FreeAim] && weapon==Weapon::Gun;
  const bool blind=!freeHeld && _roles && (hud&InCover) && !_combat.latched && !down[Aim];
  auto combat = _combat.sample(now,weapon,_enabled && !blind,down[Aim],down[Attack] || (melee && down[Reload]),
                                     _canKick,melee && (_combat.latched || _aiming) && down[Sprint]);
  const bool vehicleFire=_state.cue!=Cue::Hotwire && CombatRole(mode,hud) && _assist && !_preview && !(hud&NoAssist) &&
      !TerminalOwner(mode,hud,_state);
  const bool gunFire=mode==Foot && (weapon==Weapon::Gun || (hud&Scope)) && _enabled &&
      (!blind || _burst.intent==Burst::Stopped);
  const bool showThreat=fresh && !_preview && !_raw && !_tools && !_save && !_expanded &&
      (hud&CanAct) && !(hud&Disabled) &&
      ((mode==Foot && (weapon==Weapon::Gun || (hud&Scope)) && combat.fire) ||
       (CombatRole(mode,hud) && !TerminalOwner(mode,hud,_state) &&
        (down[primaryShot] || down[DriveByRight] || flightFiring)));
  touch::fireBearingRequested=showThreat;
  if (gunFire || vehicleFire) {
    const bool held=gunFire ? combat.fire : down[primaryShot] || down[DriveByRight] || flightFiring;
    const bool allowed=_burst.allow(now,held,target);
    touch::firing=fresh && held && _burst.intent!=Burst::Stopped;
    if (held && (!allowed || !fresh)) {
      if (gunFire) combat.fire=false;
      else {
        down[primaryShot]=down[DriveByRight]=false;
        for (Action a:flightWeapons) down[a]=false;
      }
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
  } else { _burst={}; touch::firing=false; }
  touch::openBurst=_burst.intent==Burst::Open;
  touch::protectedBurst=_burst.intent==Burst::Threats || _burst.intent==Burst::Stopped;
  const bool wasFree=touch::freeAim.exchange(freeHeld);
  if (freeHeld) {
    if (!wasFree) { world.clear(); _trim={}; _pull={}; }
    _combat.latched=false;
    combat.aim=true;
  }
  if (_aiming != combat.aim) {
    _aiming = combat.aim;
    [self refresh];
  }
  if (!_aiming || weapon != Weapon::Gun) touch::switchTarget = 0;
  const bool enter=!_expanded && !save && _car.nearby && _car.bearing;
  const bool cover=fresh && (hud&CanCover) && !(hud&InCover);
  const auto direction=showThreat ? context.enemy : ScreenPoint{};
  const bool rockets=down[AuxFire] || down[AuxFireRight];
  const Action left=mode==Foot ? Attack : mode==Pilot ? (rockets ? AuxFire : FlightFire) : primaryShot;
  const Action right=mode==Pilot ? (rockets ? AuxFireRight : FlightFireRight) : DriveByRight;
  [self placeArrow:_fireArrow action:left direction:direction];
  [self placeArrow:_otherFireArrow action:right direction:(mode==Foot ? ScreenPoint{} : direction)];
  [self placeArrow:_carArrow action:Use direction:(enter ? _car.direction : ScreenPoint{})];
  [self placeArrow:_coverArrow action:Cover direction:(cover ? context.cover : ScreenPoint{})];
  touch::meleeHeld=melee && _combat.latched && _enabled && (hud&CanAct);
  const bool wasAiming = touch::aiming.load();
  const bool aimingGun = !freeHeld && _aiming && weapon == Weapon::Gun;
  const bool sightActive=aimingGun || (_enabled && _aiming && mode==Foot && (freeHeld || (hud&Scope)));
  if (aimingGun && (!wasAiming || wasFree) && _enabled) world.nearest();
  if (!sightActive && wasAiming) world.clear();
  touch::aiming=sightActive;
  touch::softCover=_enabled && mode==Foot && ((hud&InCover) || freeHeld);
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
  if (Driver(mode) && CombatRole(mode,hud) && !TerminalOwner(mode,hud,_state) &&
      (down[DriveBy] || down[DriveByRight] || down[TrackAim])) {
    // Leave a short interval to reach the aim disc after a single shot.
    _rideAimUntil=now+1.5;
    if (!_state.shooting) { _state.shooting=true; [self refresh]; }
  }
  const bool rear=SharedCamera(mode) && down[LookBack];
  if (_state.rear!=rear) {
    _state.rear=rear;
    [self refresh];
  }
  [self updateHelp:context active:current && !_raw && !_tools && !_utility && !_manualAir];
  const bool zoom=mode==Foot && ZoomAvailable(_state.optic,_aiming,fresh,hud);
  touch::scopeRequest=zoom ? ZoomAxis(down[ScopeZoom],down[ZoomOut]) : 0;
  const bool cabUp=mode==Transit && _state.taxi && down[Up];
  const bool cabDown=mode==Transit && _state.taxi && down[Down];
  if (cabUp || cabDown) {
    stick.y=TaxiAxis(down[Up],down[Down]);
    down[Up]=down[Down]=false;
  }
  if (down[RadioPower] || radarDown) down[Down]=true;
  if (!melee || !_aiming || !_canKick || !fresh || down[Sprint]) down[CounterPunch]=false;
  bool buttons[SDL_GAMEPAD_BUTTON_COUNT] = {};
  for (int i=0; i<Count; ++i) {
    const Action a = Action(i);
    // A zoom hold must never become RS (look back) when leaving the scope.
    const auto output=PanelKey(mode,a,_state.cue,hud);
    if (output!=a && down[a]) down[output]=true;
    const int button = a==ScopeZoom && ((hud&Scope) || !fresh || !_aiming) ? -1 : PadButton(output);
    if (!FlightButton(a) && !FlightWeapon(a) && down[i] && button>=0 && !(melee && a==Reload && (!_roles || !(hud&PromptB))))
      buttons[button]=true;
    if (!_buttons[i] || _buttons[i].hidden) continue;
    const bool lit = (a==Sprint && RunExits(mode,hud) && down[Cover]) ||
                     (a==Up && cabUp) || (a==Down && cabDown) ||
                     (a==Photo && _state.photo && down[Accept]) || (a==Camera && down[LookBack]) || (a==DriveByRight && pedalFire) ||
                     (a==Radio && (down[Right] || down[Left])) || (a==TrackAim && _guide.active) || down[i] || (a == Aim && _aiming) || (a == Attack && (combat.strike != Strike::None || combat.fire));
    const bool primary = !_expanded && Primary(a);
    const CGFloat alpha = primary ? (lit ? 1. : .91) : lit ? 1. : (PhoneView(mode) || _expanded ? .88 : .62);
    UIView* v = _buttons[i];
    if (std::abs(v.alpha-alpha) > .001 || lit != !CGAffineTransformIsIdentity(v.transform)) {
      v.alpha = alpha;
      for (UIView* child in v.subviews)
        if ([child isKindOfClass:UIImageView.class]) ((UIImageView*)child).highlighted=lit;
      v.accessibilityTraits=UIAccessibilityTraitButton | (lit ? UIAccessibilityTraitSelected : 0);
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
  if (!down[CounterPunch]) switch (combat.strike) {
    case Strike::Punch: buttons[B] = true; break;
    case Strike::Kick: buttons[X] = true; break;
    case Strike::None: break;
  }
  const auto motion=Pan(dx,dy,dt,self.bounds.size.height,_aiming,_state.optic,travel,mode==Foot && !freeHeld);
  const Stick pan{motion.x,motion.y};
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
  if (((hud&(InCover|Scope)) || freeHeld) && motion.breakAway) {
    world.releaseChoice(target.id);
    _trim={};
  }
  _lookX=pan.x;
  _lookY=pan.y;
  if (MiniPanel(mode) || _state.photo) {
    _lookX=rightStick.x;
    _lookY=rightStick.y;
  } else if (footMark && ((hud&(InCover|Scope)) || freeHeld)) {
    const auto adjusted=_pull.sample(now,pan,aimError,aspect,target,_state.optic,motion.breakAway);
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
  if (mode==Parachute) {
    const auto brakes=Brakes(down[AirLeft],down[AirRight],down[Flare]);
    down[Brake]=brakes.left;
    down[Gas]=brakes.right;
  }
  const bool flying=mode==Pilot || mode==FlightPhone;
  double lt=flying ? 0. : down[FreeAim] ? .5 :
      (down[Brake] || _aiming) ? brakePressure : 0.;
  double rt=flying ? 0. :
      (down[Gas] || down[RawTrigger] || combat.fire) ? gasPressure : 0.;
  if (mode==DrivingPhone) {
    const auto pedals=PhonePedals(_rideMap,lt,rt);
    for (int i=0;i<10;++i) buttons[padKeys[i]]|=pedals[i]>=.5;
    lt=pedals[10]; rt=pedals[11];
  } else if (WorldBindings(mode)) {
    std::array<double,PadMap::count> in{};
    for (int i=0;i<10;++i) in[i]=buttons[padKeys[i]];
    in[10]=lt; in[11]=rt;
    const auto out=(Riding(mode) ? _rideMap : _footMap).apply(in);
    for (int i=0;i<10;++i) buttons[padKeys[i]]=out[i]>=.5;
    lt=out[10]; rt=out[11];
  }
  if (flying && current && !(hud&Disabled)) {
    // The handset keeps ownership of A/X during a call.
    const auto flight=_flight.pad(now,down,_rideMap,mode==Pilot ? hud : 0);
    for (int slot=0;slot<10;++slot) buttons[padKeys[slot]]|=flight[slot]>=.5;
    lt=std::max(lt,flight[10]); rt=std::max(rt,flight[11]);
  } else _flight={};
  // Stand is a script command, not an aim toggle. Apply a single edge
  // after custom mappings, without entering combat or attacking.
  const Cue stand=_stand.sample(mode,context,current && !_raw && !_tools);
  if (stand==Cue::StandLB) buttons[LB]=true;
  if (stand==Cue::StandLT) lt=1.;
  TracePad(mode,_state.cue,_activity,buttons,lt,rt);
  const Sint16 axes[] = {Axis(stick.x),Axis(stick.y),Axis(_lookX),Axis(_lookY),
                         TriggerAxis(lt),TriggerAxis(rt)};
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
  help.text = @"Drag to move • … shows extra buttons\nTap Aim to lock • Swipe Aim to switch\nHold Run to sprint • Use Jump to climb";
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
