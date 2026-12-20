// A repeatable benchmark scene: the game's own script commands (natives)
// put the player at a fixed place, facing a fixed way with the camera
// behind, at a fixed time of day and weather, once the game has been
// running for a while after loading. Input scripts then walk or drive the
// same route every run, whatever way the camera faced after loading.
//
//   GTAIV_BENCH=x,y,z,heading[,hour,weather]: the scene;
//   GTAIV_BENCH=log: only the player's position and heading every 2 s
//   (logged after placing too).
//
// And, unless GTAIV_PLAY_LOG=0, every 5 s of play a line in the game's log
// with where the player is, on foot or in a car, the time of day and the
// interior: a crash report then says where it happened.
//
// Natives are looked up and called as ScriptHook does (iv-sdk,
// CTheScripts::FindNativeAddress and NativeInvoke), from the main loop,
// right after it has waited for the render thread (008A1860).

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#include "runtime/lifted.h"
#include "runtime/log.h"
#include "runtime/runtime.h"
#include "script_natives.h"
#include "hook_util.h"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif
#if defined(TARGET_OS_IOS) && TARGET_OS_IOS && !TARGET_OS_TV
#include "touch_controls.h"
#include "touch_desktop.h"
#include "touch_hud.h"
#include "touch_help.h"
#include "language.h"
#include "option.h"

#endif

namespace recomp::gen {

#if defined(TARGET_OS_IOS) && TARGET_OS_IOS && !TARGET_OS_TV
bool TouchWebPageShown();
float TouchWebFrameScale();
bool TouchVehicleExists(uint32_t handle);
uint32_t TouchHudItem(uint32_t id);
bool TouchPlaceNames();
std::optional<touch::ScreenPoint> TouchDriveSight();
touch::Barrier TouchBarrier(const Ctx&,touch::WorldPoint,float,float);
touch::ScreenPoint TouchEnemyDirection(const Ctx&,uint32_t,uint32_t);
touch::ScreenPoint TouchCoverDirection(touch::ScreenPoint side);
touch::Candidates TouchCandidates(uint32_t player,const touch::AimOrder& request);
touch::Equipment GtaivTouchEquipment(uint32_t player);
bool TouchCanKick(uint32_t player);
void TouchPursuit(bool);
touch::FootFocus TouchSoftFocus(const Ctx&,uint32_t,bool);
touch::FootFocus TouchFootFocus(const Ctx&,uint32_t,bool);
bool TouchRefineGuide(const Ctx&,uint32_t,const touch::AimOrder&,touch::Guide&);
void GtaivTouchScene(const Ctx& live, uint32_t player, bool canAim);
#endif

void MainLoopWaitRender(Ctx& c);  // perf.cpp: 008A1860's lifted body, timed

namespace {

using natives::kFindPlayerPed;
using natives::kOut;
using natives::kSize;

enum : uint32_t {
  GET_PLAYER_ID = 0x62E319C6,
  CONVERT_INT_TO_PLAYERINDEX = 0x5996315E,
  GET_PLAYER_CHAR = 0x511454A9,
  GET_CHAR_COORDINATES = 0x2B5C06E6,
  GET_CHAR_HEADING = 0x057A3AC7,
  SET_CHAR_COORDINATES = 0x689D0F5F,
  SET_CHAR_HEADING = 0x46B5523B,
  SET_CAM_BEHIND_PED = 0x48740598,
  LOAD_SCENE = 0x39F62BFB,
  FORCE_TIME_OF_DAY = 0x0B9B5070,
  FORCE_WEATHER_NOW = 0x63737D31,
  IS_CHAR_IN_ANY_CAR = 0x71184DA3,
  IS_PAUSE_MENU_ACTIVE = 0x6C4568A7,
  IS_MOBILE_PHONE_CALL_ONGOING = 0x698F6172,
  IS_PLAYER_CONTROL_ON = 0x30CD2F1F,
  GET_TIME_OF_DAY = 0x384B3876,
  GET_INTERIOR_FROM_CHAR = 0x028227F7,
};

uint32_t Bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}

float Float(uint32_t u) {
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}

// Calls native `hash` with 4-byte arguments; returns its first result.
uint32_t Native(Ctx& c, uint32_t base, uint32_t hash, std::initializer_list<uint32_t> args) {
  const gaddr fn = natives::Find(c, hash);
  if (!fn) {
    WarnF("gtaiv: bench: no native %08X\n", hash);
    return 0;
  }
  return natives::Call(c, base, fn, args);
}

#if defined(TARGET_OS_IOS) && TARGET_OS_IOS && !TARGET_OS_TV
bool TouchRadar() {
  // 004A5C20 controls the phone indicators. Also check HUD_RADAR's own
  // alpha (008726A4), including when scripts fade out the radar.
  const auto radar=TouchHudItem(0x011F8918);
  return radar && Rd8(radar+0x58) && Rd8(0x011FD1EF) && Rd32(0x010FC10C) &&
         Rd32(0x0112EAC0)!=1 && Rd32(0x011402D4)==0xffffffffu &&
         Rd32(0x00F30468)!=0x12 && !Rd8(0x0120BF79) && !Rd8(0x011F86D0);
}

void TouchHelp(bool radar,bool names,bool duplicate,touch::Context* context=nullptr) {
  static touch::HelpFeed feed;
  // Custom positions are left alone, including when a gamepad takes over.
  const auto item=TouchHudItem(0x011F896C);
  if (!item) { feed.current.reset(); return; }
  // Keep both the game's help and the replacement to the right of the
  // phone / vehicle camera column. Restore the original margin on handoff.
  const float x=Float(Rd32(item+0x18));
  const float target=touch::HelpTextX(context ? context->layout : touch::Menu,radar);
  if (x!=target && (x==.045f || x==touch::HelpTextX(touch::Foot,true) ||
                    x==touch::HelpTextX(touch::Road,true))) Wr32(item+0x18,Bits(target));
  const float y=Float(Rd32(item+0x1c));
  // 008AC5E7 copies the displayed message, 008AD516 draws it. The
  // script can already be asking for the next one during a crossfade.
  constexpr uint32_t help=0x00F38668;
  if (context && !duplicate && touch::OwnHelpY(y) && Rd32(help+0x9A8)==1 && Rd8(item+0x58)) {
    const touch::CommandText displayed(reinterpret_cast<const char16_t*>(GPtr(help+0x4B0)));
    const touch::CommandText requested(reinterpret_cast<const char16_t*>(GPtr(help)));
    const auto text=std::u16string_view(displayed.data);
    feed.sample(*context,touch::DisplayedHelp(requested.data,text),
                touch::HelpY(radar,names),Rd32(0x010FC13C)==language::kRussian);
    duplicate=context->helpReplaced;
  } else feed.current.reset();
  const auto next=touch::HelpY(radar,names,duplicate);
  if (touch::OwnHelpY(y) && y!=next) Wr32(item+0x1c,Bits(next));
  static const bool check=OptionOn("GTAIV_TOUCH_CHECK",false);
  static int previous=-1;
  if (check && previous!=int(radar)) {
    previous=int(radar);
    std::fprintf(stderr,"touch: radar=%d help=(%.4f,%.4f)\n",int(radar),
                 Float(Rd32(item+0x18)),Float(Rd32(item+0x1c)));
  }
}

uint32_t TouchOut(Ctx& c,uint32_t base,uint32_t hash,uint32_t arg) {
  Wr32(base+kOut,0);
  Native(c,base,hash,{arg,base+kOut});
  return Rd32(base+kOut);
}

bool GuardVehicleExit(Ctx& c,uint32_t base,uint32_t car,bool pilot) {
  const float speed=Float(TouchOut(c,base,0x16DD2D00,car));
  bool airborne=false;
  if (pilot && speed<=3.f) {
    // IS_CAR_IN_AIR_PROPER (00B225D0). Keep the guard if unavailable.
    const auto fn=natives::Find(c,0x37BF18AC);
    airborne=!fn || uint8_t(natives::Call(c,base,fn,{car}));
  }
  return touch::UnsafeExit(speed,airborne);
}

void TouchRole(Ctx& c,uint32_t base,uint32_t ped,touch::Context& ctx,uint32_t& flags) {
  using namespace touch;
  const auto car=TouchOut(c,base,0x1B067237,ped);
  if (!TouchVehicleExists(car)) return;
  ctx.vehicle=car;
  const auto driver=TouchOut(c,base,0x22457083,car);
  const auto model=TouchOut(c,base,0x5FF84497,car);
  const bool pilot=uint8_t(Native(c,base,0x0FC40275,{ped}));
  const bool bike=model && uint8_t(Native(c,base,0x57F46B33,{model}));
  const bool train=uint8_t(Native(c,base,0x22434C20,{ped}));
  ctx.layout=VehicleRole(model,driver==ped,pilot,bike,train);
  ctx.watercraft=VehicleRole(model,true,pilot,bike,train)==Boat;
  ctx.hose=ctx.layout==Road && model==ModelHash("firetruk");
  ctx.taxiRide=ctx.layout==Transit && !train;
  if ((flags&Ballad) && ctx.layout==Road && model==ModelHash("apc")) flags|=SpecialRide;
  if (pilot && OneOf(model,{"annihilator","buzzard"})) flags|=ArmedPilot;
  if (pilot && model==ModelHash("buzzard")) flags|=Secondary;
  if (ctx.layout==Road && OneOf(model,{"police","police2","noose","fbi","polpatriot","police3","police4"}))
    flags|=CopCar;
  if (ctx.weapon==Weapon::Thrown) flags|=ThrowReady;
  if (GuardVehicleExit(c,base,car,pilot)) flags|=Fast;
  if (!ctx.hose && ctx.weapon==Weapon::Gun && Chasing(ctx.layout)) flags|=GunReady;
  if (Rd8(0x018CB4D5)) flags|=NoAssist;
}

void TouchHit(Ctx& c,uint32_t base,uint32_t ped,touch::TargetState& state) {
  static uint32_t last=touch::noHandle,hp=0,hitAt=0;
  if (!ped || state.id==touch::noHandle || Rd8(0x018CB4D5) ||
      !uint8_t(Native(c,base,0x46531797,{state.id}))) {
    last=touch::noHandle;
    return;
  }
  const uint32_t current=TouchOut(c,base,0x4B6C2256,state.id)+TouchOut(c,base,0x3C756E54,state.id);
  const auto now=Rd32(0x010FCB6C);
  if (last!=state.id) hitAt=0;
  else if (current<hp && uint8_t(Native(c,base,0x1DD624A0,{state.id,ped,0}))) hitAt=now;
  state.hit=hitAt && now-hitAt<125;
  last=state.id;
  hp=current;
}

void TouchGuide(Ctx& c,uint32_t base,uint32_t player,uint32_t ped,const touch::Context& ctx,uint32_t flags) {
  using namespace touch;
  auto request=chase.read();
  if (request.kind==AimOrder::Idle) return;
  Guide best{};
  if ((flags&CanAct) && CombatRole(ctx.layout,flags) && !(flags&NoAssist) &&
      request.vehicle==ctx.vehicle && !ctx.phone && !Rd8(0x018CB4D5)) {
    if (Chasing(ctx.layout)) request.reticle=TouchDriveSight();
    auto search=[&](const AimOrder& query) {
      bool threatOnly=query.threatsOnly;
      for (auto candidate:TouchCandidates(player,query)) {
        auto g=candidate.guide;
        if (!g.active) break;
        if (g.car) {
          if (!TouchVehicleExists(g.target)) continue;
          g.target=TouchOut(c,base,0x22457083,g.target);
          if (!g.target) continue;
          g.car=false;
          g.part=Zone::Torso;
        }
        const auto other=g.target;
        if (other==ped || !uint8_t(Native(c,base,0x46531797,{other})) ||
            uint8_t(Native(c,base,0x6A6B4F18,{other})) ||
            uint8_t(Native(c,base,0x7D037B40,{other,ctx.vehicle}))) continue;
        if (!g.visible && (query.fromFire || query.acquired || query.turningFrames>=120)) continue;
        if (!TouchRefineGuide(c,player,query,g)) continue;
        if (threatOnly && !g.state.hostile && !g.state.manual) continue;
        if (g.state.blocked) {
          if (!best.active) best=g;
          threatOnly|=g.state.hostile;
          if (g.state.manual && !g.state.hostile) return;
          continue;
        }
        g.aligned=AimAligned(g.yaw,g.pitch,g.visible,true);
        best=g;
        return;
      }
    };
    search(request);
    if (request.kind==AimOrder::Follow && ((!best.active && (switchAfterKill.load() || firing.load())) || best.state.blocked) &&
        (request.threatsOnly || request.fromFire || protectedBurst.load() || firing.load())) {
      auto next=request;
      next.kind=request.fromFire ? AimOrder::Fire : AimOrder::View;
      next.manual=next.car=false;
      next.threatsOnly=true;
      next.part=Zone::Torso;
      search(next);
    }
    TouchHit(c,base,ped,best.state);
  }
  chase.finish(request,best,firing.load() && (flags&CanAct) && request.vehicle==ctx.vehicle && !ctx.phone && !(flags&NoAssist));
}

uint32_t NearbyActions(Ctx& c,uint32_t base,uint32_t ped,uint32_t handle,touch::Context& ctx) {
  static touch::Barrier wall{};
  static touch::WorldPoint previous{};
  static float lastX=0,lastY=0;
  static uint32_t next=0,oldHandle=0,pickNext=0,pickFlags=0;
  const uint32_t now=Rd32(0x010FCB6C),matrix=Rd32(ped+0x20);
  if (!handle || !matrix) { oldHandle=0; return 0; }
  const auto X=Rd32(matrix+0x30), Y=Rd32(matrix+0x34), Z=Rd32(matrix+0x38);
  const touch::WorldPoint here{Float(X),Float(Y),Float(Z)};
  const float fx=Float(Rd32(matrix+0x10)),fy=Float(Rd32(matrix+0x14));
  const bool changed=oldHandle!=handle;
  oldHandle=handle;
  uint32_t result=0;
  if (uint8_t(Native(c,base,0x5C825D83,{handle}))) {
    result|=touch::InCover;
    next=now;
  } else if (!uint8_t(Native(c,base,0x23C15141,{handle}))) {
    if (changed || next-now>110 || now==next || touch::Distance2(here,previous)>.0225f ||
        std::hypot(lastX-fx,lastY-fy)>.24f) {
      next=now+110;
      previous=here; lastX=fx; lastY=fy;
      wall=TouchBarrier(c,here,fx,fy);
    }
    if (wall.side.x || wall.side.y) {
      result|=touch::CanCover;
      ctx.cover=TouchCoverDirection(wall.side);
      ctx.climb=wall.climb;
    }
  } else next=now;
  if (!changed && pickNext-now<=200 && now!=pickNext) return result|pickFlags;
  pickNext=now+200;
  pickFlags=0;
  // ThrownWeaponInfo.xml and the mission prop. A HUD prompt also
  // enables LB for other mission pickups.
  for (auto name : {"CJ_PROC_BRICK","CJ_PROC_BRICK4","CJ_PROC_BRICK5","CJ_PROC_BRICK6","AMB_BRICK"}) {
    if (uint8_t(Native(c,base,0x1F881A88,{X,Y,Z,Bits(2.1f),touch::ModelHash(name)}))) {
      pickFlags=touch::CanPick|touch::Brick;
      break;
    }
  }
  return result|pickFlags;
}
#endif

struct Scene {
  bool log = false;
  float x = 0, y = 0, z = 0, heading = 0;
  int hour = -1, weather = -1;
};

const Scene& Config() {
  static const Scene s = [] {
    Scene s;
    const char* e = std::getenv("GTAIV_BENCH");
    if (!e || !*e) return s;
    if (!std::strcmp(e, "log")) {
      s.log = true;
      return s;
    }
    std::sscanf(e, "%f,%f,%f,%f,%d,%d", &s.x, &s.y, &s.z, &s.heading, &s.hour, &s.weather);
    return s;
  }();
  return s;
}

// The play log (GTAIV_PLAY_LOG, on unless 0).
bool PlayLog() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_PLAY_LOG");
    return !(e && *e == '0');
  }();
  return on;
}

// Whether 5 s have passed since the last play log line.
bool PlayLogDue() {
  using Clock = std::chrono::steady_clock;
  static Clock::time_point last{};
  const Clock::time_point now = Clock::now();
  if (now - last < std::chrono::seconds(5)) return false;
  last = now;
  return true;
}

}  // namespace

void GtaivPadIconsFrame();  // pad_icons.cpp
void GtaivPadFeedbackFrame(Ctx& c);  // pad_feedback.cpp
void GtaivAchievementVehicleFrame(Ctx& c);  // vehicles_misc.cpp
void GtaivBloomSettingsFrame(Ctx& c);  // bloom_menu.cpp
void GtaivTrainerFrame(Ctx& c);  // trainer.cpp
void GtaivNowPlayingFrame(Ctx& c);  // now_playing.cpp

// PREF_CONTROL_CONFIG belongs to the controller settings menu. Override
// only the value consumed by the game, never the saved preference.
namespace {
constexpr uint32_t kControllerConfig=0x010FC0E4;
#if defined(TARGET_OS_IOS) && TARGET_OS_IOS && !TARGET_OS_TV
constexpr uint32_t kLocalPad=0x011D8EA8;
// -1 until the game has initialized CPad. Bindings and gameplay use the
// same owner even if UIKit attaches or detaches a pad during a frame.
std::atomic<int> boundTouch{-1};
void RefreshTouchBindings(const Ctx& live) {
  const int bound=boundTouch.load();
  if (bound<0 || bound==int(touch::overlayActive.load())) return;
  auto query=live;
  query.ecx=kLocalPad;
  CallGuest(query,0x008A5340,{});
}
#endif
void CompareControlConfig(Ctx& c) {
  auto value=Rd32(kControllerConfig);
#if defined(TARGET_OS_IOS) && TARGET_OS_IOS && !TARGET_OS_TV
  value=touch::ControlConfig(boundTouch.load()==1,value);
#endif
  hook::CmpFlags<4>(c,value,0);
}
} // namespace

void hook_008A53BF(Ctx& c) {
  c.ecx=Rd32(kControllerConfig);
#if defined(TARGET_OS_IOS) && TARGET_OS_IOS && !TARGET_OS_TV
  if (c.esi==kLocalPad) {
    const bool active=touch::overlayActive.load();
    boundTouch=active;
    c.ecx=touch::ControlConfig(active,c.ecx);
  }
#endif
}
void hook_007BEA33(Ctx& c) { CompareControlConfig(c); }
void hook_00A63820(Ctx& c) { CompareControlConfig(c); }
void hook_00AA5DA4(Ctx& c) { CompareControlConfig(c); }
void hook_00AA9E9A(Ctx& c) { CompareControlConfig(c); }
void hook_00AAE165(Ctx& c) { CompareControlConfig(c); }
void hook_00B4D7D0(Ctx& c) { CompareControlConfig(c); }
void hook_00C8F42A(Ctx& c) { CompareControlConfig(c); }

// ADD ESP,4 immediately after 005B4B70. TEST BL,BL overwrites the flags.
// Route a pointer to the active game interface only. No system mouse events.
void hook_005B6C3C(Ctx& c) {
  c.esp += 4;
#if defined(TARGET_OS_IOS) && TARGET_OS_IOS && !TARGET_OS_TV
  touch::MenuPointer::Event event;
  const bool enabled=touch::overlayActive.load() && !touch::loading.load() && !Rd8(0x018CB06C);
  const bool menu=enabled && Rd8(0x010FC63F);
  const bool desktop=enabled && !menu && touch::computerActive.load();
  const bool frontend=touch::menuPointer.poll(menu,event);
  const bool pointing=touch::browserPointer.poll(touch::computerPointer,desktop,event,
                                                  desktop ? TouchWebFrameScale() : 1.f);
  if (!pointing && !frontend) return;
  // 00405CD0 stores the render size and reciprocals used by GET_MOUSE_POSITION.
  const int w = Rd32(0x01752068), h = Rd32(0x01752054);
  if (w < 1 || h < 1 || w > 16384 || h > 16384) return;
  const auto pixel=touch::PointerPixels::from(event.point,w,h,int(Rd32(0x017945BC)),
                                               int(Rd32(0x017945C8)),pointing);
  Wr32(0x017945D0,pixel.dx);
  Wr32(0x017945C0,pixel.dy);
  Wr32(0x017945BC,pixel.x);
  Wr32(0x017945C8,pixel.y);
  const bool map=menu && Rd32(0x010FBF24)==3;
  if (pointing) {
    // The virtual LB used to enter the café leaves player zero in pad
    // mode. Select mouse on the hover poll, before the click. These are
    // the same two mode bytes set by 008A9134/008A918A. Real pad activity
    // takes ownership again at 008A9221, including the logout button.
    constexpr uint32_t pad=0x011D8EA8; // 0086A1A0
    Wr8(pad+0x328C,0);
    Wr8(pad+0x328D,1);
    Wr32(0x017945CC,(Rd32(0x017945CC)&~1u) | unsigned(event.down));
    Wr32(0x017945D4,uint32_t(event.wheel*120));
    return;
  }
  if (event.wheel && map) Wr32(0x017945D4,uint32_t(event.wheel*120));
  if (event.waypoint && map) Wr32(0x017945CC,Rd32(0x017945CC)|2u);
  if (event.down) Wr32(0x017945CC, Rd32(0x017945CC) | 1u);
#endif
}

// The main loop's wait for the render thread (thiscall, no arguments).
void f_008A1860(Ctx& c) {
  MainLoopWaitRender(c);
  GtaivBloomSettingsFrame(c);
  GtaivTrainerFrame(c);
  GtaivPadIconsFrame();
  GtaivPadFeedbackFrame(c);
  GtaivAchievementVehicleFrame(c);
  GtaivNowPlayingFrame(c);
#if defined(TARGET_OS_IOS) && TARGET_OS_IOS && !TARGET_OS_TV
  RefreshTouchBindings(c);
  // Refresh the action button soon after a weapon switch or leaving a car.
  static uint32_t touch_frames = 0;
  static touch::JumpState descent;
  static touch::CabPassenger cabPassenger;
  static touch::Finder finder;
  static touch::RingState ringing;
  static touch::ComputerSession terminal;
  static touch::PhaseMemory phase;
  static uint32_t descentOwner=0;
  // The title frontend can transiently report active while the load
  // artwork is still up. Always let the load flag win.
  const bool load = Rd8(0x018CB06C) != 0;
  if (load || touch::Busted(Rd32(0x0112D778))) {
    descent={};
    phase={};
    cabPassenger={};
    finder={};
    ringing={};
    terminal={};
    touch::preparedHelp=0;
    touch::computerActive=touch::computerPressed=false;
    touch::computerPointer.cancel();
    touch::menuLabel=touch::captureLabel=touch::answerLabel=touch::hangUpLabel=false;
    touch::loading = true;
    touch::chase.issue();
    GtaivTouchScene(c,0,false);
  } else if (++touch_frames % 3 == 0 || touch::loading.load() ||
             touch::computerActive.load() || touch::computerPressed.load() || touch::firing.load() || touch::meleeHeld.load() || touch::aiming.load() || touch::phoneInput.load() || touch::chase.read().kind!=touch::AimOrder::Idle) {
    const uint32_t eax = c.eax, ebx = c.ebx, esi = c.esi, edi = c.edi, ebp = c.ebp;
    const uint32_t esp = c.esp;
    const uint32_t player_ped = CallGuest(c, kFindPlayerPed, {});
    const bool in_game = player_ped != 0;
    uint32_t flags=0;
    touch::Context ctx;
    const bool modern=touch::rolesEnabled.load();
    ctx.slot=in_game ? Rd32(player_ped+0x2C8) : 0;
    const auto equipment=GtaivTouchEquipment(player_ped);
    const auto weapon=equipment.kind;
    // PRINT_HELP passes this HUD object to 008ABA20, which copies the
    // current help text into its first 600 wide characters.
    const bool save = in_game && touch::SavePrompt(reinterpret_cast<const char16_t*>(GPtr(0x00F38668)));
    // 004BF967 sets the phone flag, 00491FBE clears it. 00492880
    // checks it before drawing the phone, including incoming calls.
    const bool phone = in_game && Rd8(0x01792CB5);
    bool in_vehicle = false, menu = Rd8(0x010FC63F) != 0, call = false, controls = false;
    bool hasPrompt=false;
    uint32_t touchPlayerHandle=0, touchBase=0;
    if (in_game) {
      c.esp -= kSize;
      const uint32_t base = uint32_t(c.esp) & ~0xFu;
      c.esp = base;
      const uint32_t player =
          Native(c, base, CONVERT_INT_TO_PLAYERINDEX, {Native(c, base, GET_PLAYER_ID, {})});
      Native(c, base, GET_PLAYER_CHAR, {player, base + kOut});
      const auto handle=Rd32(base+kOut);
      ctx.weapon=weapon;
      TouchPursuit(handle && !menu && !Rd8(0x018CB4D5) && TouchOut(c,base,0x12AA6D71,player)>0);
      touchPlayerHandle=handle;
      touchBase=base;
      in_vehicle = (Native(c, base, IS_CHAR_IN_ANY_CAR, {handle}) & 0xFF) != 0;
      menu |= (Native(c, base, IS_PAUSE_MENU_ACTIVE, {}) & 0xFF) != 0;
      if (phone && !menu) call = (Native(c, base, IS_MOBILE_PHONE_CALL_ONGOING, {}) & 255) != 0;
      if (!menu && touch::overlayActive.load()) {
        const bool radar=TouchRadar();
        if (radar) flags|=touch::Radar;
        if (Rd32(0x011FD3F4) || Rd8(0x011FD40C)) flags|=touch::Messages;
        ctx.layout=in_vehicle ? touch::Vehicle : touch::Foot;
        const bool scene=uint8_t(CallGuest(c,natives::kCutsceneRunning,{}));
        controls=!phone && !save && !scene && handle && uint8_t(Native(c,base,IS_PLAYER_CONTROL_ON,{player}));
        const touch::CommandText decoded(reinterpret_cast<const char16_t*>(GPtr(0x00F38668)));
        hasPrompt=decoded.data[0]!=0;
        const bool logout=touch::LogoutPrompt(decoded.data);
        // Seated scripts can take away walking or enter a scripted camera.
        // Only an explicit localized get-up prompt authorizes the action.
        if (handle && !in_vehicle && !save && !phone && !Rd8(0x018CB4D5)) {
          const auto cue=touch::HelpCue(decoded.data);
          if (touch::StandCue(cue) || (modern && !scene)) ctx.cue=cue;
        }
        if (modern) {
          flags|=touch::EpisodeFlags(Rd32(0x0112D754),modern,Rd8(0x018CB4D5));
          if (scene) ctx.layout=touch::Scene;
          else if (handle && in_vehicle) TouchRole(c,base,handle,ctx,flags);
          else if (Rd32(0x0120A680)) {
            ctx.session=touch::activitySession.load();
            ctx.activity=touch::currentActivity.load();
            ctx.layout=touch::ScriptPanel(flags,ctx.activity);
          }
          else if (handle && uint8_t(Native(c,base,0x75D21B78,{handle}))) ctx.layout=touch::Swim;
          if (!scene) {
            if (!logout) flags|=touch::Hints(decoded.data);
            if (in_vehicle && !save && !phone) ctx.cue=touch::HelpCue(decoded.data);
          }
          if (!scene) cabPassenger.update(ctx,flags,phone ? u"" : decoded.data);
        }
        if (!modern && in_vehicle && handle) {
          const auto ride=TouchOut(c,base,0x1B067237,handle);
          if (TouchVehicleExists(ride) &&
              GuardVehicleExit(c,base,ride,uint8_t(Native(c,base,0x0FC40275,{handle}))))
            flags|=touch::Fast;
        }
        if (modern && !scene && !phone && !save && handle &&
            uint8_t(Native(c,base,0x6A6B4F18,{handle}))) {
          flags=touch::Disabled;
          controls=false;
        }
        std::u16string_view prompt;
        if ((flags&(touch::Lost|touch::Ballad)) && !scene && !save && !phone) {
          prompt=decoded.data;
          if (ctx.layout==touch::EpisodeActivity) ctx.activity=touch::EpisodePrompt(ctx.activity,prompt);
        }
        if ((flags&touch::Lost) && ctx.layout==touch::Bike && (equipment.current==1 || touch::BatCue(prompt)))
          flags|=touch::SpecialRide;
        if (flags&touch::SpecialRide) flags&=~touch::GunReady;
        if ((flags&touch::Ballad) && (equipment.current==36 || prompt.find(u"~INPUT_DETONATE~")!=prompt.npos)) flags|=touch::Sticky;
        if (descentOwner!=handle) { descent={}; descentOwner=handle; }
        if ((flags&touch::Ballad) && handle && !save && !scene) {
          if (in_vehicle) {
            descent={};
            if (equipment.pack) descent.recentPack=12;
          } else if (ctx.layout==touch::Foot || touch::MiniPanel(ctx.layout)) {
            const bool cue=touch::ChuteCue(prompt);
            if (equipment.pack || cue || descent.flying || descent.recentPack) {
              const auto altitude=Float(TouchOut(c,base,0x79973C5A,handle)); // GET_CHAR_HEIGHT_ABOVE_GROUND
              const bool air=uint8_t(Native(c,base,0x23C15141,{handle})); // IS_CHAR_IN_AIR
              if (descent.sample(equipment.pack,air,altitude,cue)) {
                ctx.falling=touch::FreeFallCue(prompt);
                if (ctx.falling) descent.canopy=false;
                else descent.canopy |= touch::CanopyCue(prompt);
                ctx.canopy=descent.canopy;
                ctx.layout=touch::Parachute;
                ctx.activity=touch::ActivityType::Generic;
                controls=false;
              }
            }
          } else descent={};
        } else descent={};
        if (ctx.layout==touch::Foot && ctx.slot==6) {
          flags|=touch::Scope;
          if (controls) {
            // Camera manager lookup used by the original reticle (004A8E31).
            // Slot 6 alone does not mean the scope is up with Extended Sniper.
            Ctx query=c;
            query.ecx=0x00F488E8;
            ctx.optic=CallGuest(query,0x009DF560,{})!=0;
          }
        }
        if (controls && (ctx.layout==touch::Foot || ((flags&touch::CopCar) && !(flags&touch::Fast)))) {
          ctx.computerUse=decoded.data[0] && touch::ComputerPrompt(decoded.data,in_vehicle);
          if (ctx.computerUse) {
            flags|=touch::PromptLB;
            if (in_vehicle) flags&=~(touch::GunReady|touch::ThrowReady);
          }
        }
        if (!scene && !phone && !save && handle && !(flags&touch::Disabled)) {
          const bool html=TouchWebPageShown();
          ctx.web=html && !in_vehicle && !logout && !controls;
          if (ctx.web) ctx.webScale=TouchWebFrameScale();
          ctx.computer=terminal.sample(Rd32(0x010FCB6C),true,html,
                                       touch::computerPressed.exchange(false),controls);
          if (ctx.computer) controls=false;
        }
        if (controls) {
          flags|=touch::CanAct;
          flags|=equipment.buttons(in_vehicle,flags&touch::Ballad);
          if (ctx.layout==touch::Foot) {
            if (modern && weapon==touch::Weapon::Melee && uint8_t(Native(c,base,0x68855BE7,{handle})))
              flags|=touch::InFight;
            flags|=NearbyActions(c,base,player_ped,handle,ctx);
            if (weapon==touch::Weapon::Object) flags&=~(touch::CanPick|touch::Brick);
            else if (touch::PickupPrompt(reinterpret_cast<const char16_t*>(GPtr(0x00F38668))))
              flags|=touch::CanPick;
          }
        }
      }
    }
    if (!ctx.computer && (!in_game || menu || phone || save || ctx.layout==touch::Scene ||
                          !touch::overlayActive.load() || (flags&touch::Disabled))) {
      // Login and police screens may have no HTML viewport to rediscover
      // on resume. Never retain a pending use across the pause menu.
      if (menu && in_game && touch::overlayActive.load() && terminal.inside)
        terminal.armed=false;
      else terminal={};
      touch::computerPressed=false;
    }
    touch::computerActive=ctx.computer;
    if (!in_game || !touch::overlayActive.load()) descent={};
    if (in_game && (menu || !touch::overlayActive.load())) {
      const auto item=TouchHudItem(0x011F896C);
      if (item && (Float(Rd32(item+0x1c))==touch::HelpY(false,false,true) ||
                   Float(Rd32(item+0x18))==touch::HelpTextX(touch::Foot,true) ||
                   Float(Rd32(item+0x18))==touch::HelpTextX(touch::Road,true)))
        TouchHelp(true,false,false);
    }
    // Start and stop share the phone audio object (008042F0, 00804370).
    const bool canRing=phone && !menu && touch::overlayActive.load() &&
                       !(flags&touch::Disabled) && ctx.layout!=touch::Scene;
    ctx.phoneSignal=ringing.sample(Rd32(0x010FCB6C),canRing,call,
                                  canRing && Rd32(0x0115C760+0x3AB0)!=0,
                                  touch::answerLabel.exchange(false),touch::hangUpLabel.exchange(false));
    ctx.photo=finder.observe(Rd32(0x010FCB6C),phone && !menu && !call && !ctx.phoneSignal &&
                             !(flags&touch::Disabled) && ctx.layout!=touch::Scene,
                             touch::captureLabel.exchange(false));
    const bool menuKey=touch::menuLabel.exchange(false);
    ctx.phoneMenu=menuKey && canRing && !ctx.photo && !ctx.phoneSignal && !call;
    ctx.phone=phone; ctx.call=call && !ctx.phoneSignal; ctx.save=save && ctx.layout==touch::Foot;
    if (menu || !in_game) ctx.layout=touch::Menu;
    if (modern && in_game && !menu && touch::overlayActive.load() && !Rd8(0x018CB4D5)) {
      phase.update(ctx,flags,touchPlayerHandle,Rd32(0x010FCB6C),hasPrompt);
      if (ctx.cue==touch::Cue::Hotwire) flags&=~(touch::GunReady|touch::ThrowReady);
      if (ctx.layout==touch::Bike && (flags&touch::Lost) &&
          (ctx.cue==touch::Cue::BatTrigger || ctx.cue==touch::Cue::BatCamera))
        flags=(flags|touch::SpecialRide)&~(touch::GunReady|touch::ThrowReady);
      if ((flags&touch::Lost) && ctx.cue==touch::Cue::PipeAttack && touch::Chasing(ctx.layout))
        flags|=touch::PromptLB;
      touch::ScriptControls(ctx,flags);
    } else phase={};
    if (menu && Rd32(0x010FBF24)==3) flags|=touch::CityMap;
    if (in_game && !ctx.computer && !menu && modern && touch::overlayActive.load())
      TouchGuide(c,touchBase,player_ped,touchPlayerHandle,ctx,flags);
    else touch::chase.issue();
    static const bool check=OptionOn("GTAIV_TOUCH_CHECK",false);
    static uint32_t lastFlags=~0u,lastSlot=~0u;
    static auto lastRole=touch::LayoutCount;
    static touch::TaxiPanel lastCab{};
    static auto lastCue=touch::Cue::None;
    static unsigned lastOwner=0;
    static uint32_t lastSession=0;
    static bool retained=false;
    const unsigned owner=ctx.taxiRide | (ctx.computerUse<<1) | (ctx.hose<<2) |
                         (ctx.falling<<3) | (ctx.canopy<<4) | (unsigned(ctx.activity)<<5);
    if (check && (lastFlags!=flags || lastSlot!=ctx.slot || lastRole!=ctx.layout ||
                  lastCab!=ctx.cab || lastCue!=ctx.cue || lastOwner!=owner ||
                  lastSession!=ctx.session || retained!=ctx.retained)) {
      retained=ctx.retained;
      lastSession=ctx.session;
      std::fprintf(stderr,"touch: session=%u source=%s phase=%d seat=%d\n",lastSession,
                   retained ? "retained" : hasPrompt ? "hud" : "game",int(ctx.cue),int(ctx.layout));
      lastCab=ctx.cab;
      lastCue=ctx.cue;
      lastOwner=owner;
      lastFlags=flags;
      lastSlot=ctx.slot;
      lastRole=ctx.layout;
      std::fprintf(stderr,"touch: hud=%08x role=%d slot=%u weapon=%d controls=%d vehicle=%d\n",flags,
                   int(ctx.layout),ctx.slot,int(weapon),int(controls),int(in_vehicle));
      std::fprintf(stderr,"touch: cue=%d taxi=%d known=%d address=%d hurry=%d skip=%d terminal=%d "
                          "water=%d fall=%d canopy=%d activity=%d\n",
                   int(ctx.cue),ctx.taxiRide,ctx.cab.known,ctx.cab.choosing,ctx.cab.hurry,ctx.cab.skip,
                   ctx.computerUse,ctx.hose,ctx.falling,ctx.canopy,int(ctx.activity));
    }
    const bool onFoot=ctx.layout==touch::Foot || ctx.layout==touch::Swim;
    GtaivTouchScene(c,controls && onFoot ? player_ped : 0,ctx.layout==touch::Foot && equipment.tapAim());
    ctx.car=touch::world.nearby();
    if (controls && ctx.layout==touch::Foot && touch::touchAssist.load() && !Rd8(0x018CB4D5)) {
      const bool gun=weapon==touch::Weapon::Gun && touch::aiming.load();
      if ((gun && ((flags&touch::InCover) || touch::freeAim.load())) || ((flags&touch::Scope) && touch::aiming.load()))
        ctx.focus=TouchSoftFocus(c,player_ped,flags&touch::Scope);
      else if (gun || (weapon==touch::Weapon::Melee && touch::meleeHeld.load()))
        ctx.focus=TouchFootFocus(c,player_ped,gun);
      TouchHit(c,touchBase,touchPlayerHandle,ctx.focus.state);
    }
    if (modern && onFoot && controls && TouchVehicleExists(ctx.car.handle)) {
      const auto model=TouchOut(c,touchBase,0x5FF84497,ctx.car.handle);
      if (touch::OneOf(model,{"taxi","taxi2","cabby","rom"})) flags|=touch::Taxi;
      // Query only the validated handle chosen for the entry arrow.
      if (model) {
        const bool heli=uint8_t(Native(c,touchBase,0x62EA75E0,{model}));
        const bool bike=uint8_t(Native(c,touchBase,0x57F46B33,{model}));
        ctx.boarding=touch::VehicleRole(model,true,heli,bike,false);
      }
    }
    if (in_game && !menu && touch::overlayActive.load()) {
      const bool allow=!ctx.computer && !(flags&touch::Disabled);
      const bool staleLogout=!ctx.computer && touch::LogoutPrompt(
          reinterpret_cast<const char16_t*>(GPtr(0x00F38668+0x4B0)));
      TouchHelp(flags&touch::Radar,TouchPlaceNames(),staleLogout || (save && !in_vehicle && !phone),
                allow ? &ctx : nullptr);
    }
    ctx.trainerAvailable=in_game && !menu && !phone && !ctx.computer && !save &&
        !Rd8(0x018CB4D5) && (flags&touch::CanAct) && !(flags&touch::Disabled) &&
        (ctx.layout==touch::Foot || ctx.layout==touch::Swim || touch::Driver(ctx.layout) ||
         ctx.layout==touch::Pilot || ctx.layout==touch::Vehicle);
    if (controls && modern && in_game && !menu && !ctx.computer && !(flags&touch::Disabled) &&
        touch::fireBearingRequested.load() && touch::overlayActive.load() && !Rd8(0x018CB4D5) &&
        (ctx.layout==touch::Foot || touch::CombatRole(ctx.layout,flags)))
      ctx.enemy=TouchEnemyDirection(c,player_ped,ctx.vehicle);
    ctx.hud=flags;
    ctx.melee=controls && ctx.layout==touch::Foot && ctx.slot==0 &&
              TouchCanKick(player_ped);
    c.eax = eax;
    c.ebx = ebx;
    c.esi = esi;
    c.edi = edi;
    c.ebp = ebp;
    c.esp = esp;
    touch::sceneState.publish(ctx);
    touch::loading = touch::HideControls(load,menu,in_game);
  }
#endif
  const Scene& s = Config();
  if (!s.log && s.x == 0 && s.y == 0 && !PlayLog()) return;

  // Frames since the player first existed: the scene is set up once the
  // world has settled after loading.
  static uint32_t frames = 0;
  static bool placed = false;
  const uint32_t eax = c.eax, ebx = c.ebx, esi = c.esi, edi = c.edi, ebp = c.ebp;
  const uint32_t esp = c.esp;
  const bool bench = s.log || s.x != 0 || s.y != 0;
  if (!CallGuest(c, kFindPlayerPed, {})) {
    frames = 0;
  } else if (++frames >= 120 && (bench || PlayLogDue())) {
    c.esp -= kSize;
    const uint32_t base = uint32_t(c.esp) & ~0xFu;
    c.esp = base;
    const uint32_t player =
        Native(c, base, CONVERT_INT_TO_PLAYERINDEX, {Native(c, base, GET_PLAYER_ID, {})});
    Native(c, base, GET_PLAYER_CHAR, {player, base + kOut});
    const uint32_t ped = Rd32(base + kOut);
    if (PlayLog() && (!bench || PlayLogDue())) {
      Native(c, base, GET_CHAR_COORDINATES, {ped, base + kOut, base + kOut + 4, base + kOut + 8});
      Native(c, base, GET_CHAR_HEADING, {ped, base + kOut + 12});
      const bool car = (Native(c, base, IS_CHAR_IN_ANY_CAR, {ped}) & 0xFF) != 0;
      const float x = Float(Rd32(base + kOut)), y = Float(Rd32(base + kOut + 4)), z = Float(Rd32(base + kOut + 8)),
                  h = Float(Rd32(base + kOut + 12));
      Native(c, base, GET_TIME_OF_DAY, {base + kOut, base + kOut + 4});
      const uint32_t hour = Rd32(base + kOut), minute = Rd32(base + kOut + 4);
      Native(c, base, GET_INTERIOR_FROM_CHAR, {ped, base + kOut});
      WarnF("gtaiv: play: at %.1f,%.1f,%.1f heading %.0f, %s, %02u:%02u, interior %u\n", x, y, z, h,
            car ? "in a car" : "on foot", hour, minute, Rd32(base + kOut));
    }
    if (!bench) {
    } else if (!s.log && !placed) {
      placed = true;
      if (s.hour >= 0) Native(c, base, FORCE_TIME_OF_DAY, {uint32_t(s.hour), 0});
      if (s.weather >= 0) Native(c, base, FORCE_WEATHER_NOW, {uint32_t(s.weather)});
      Native(c, base, LOAD_SCENE, {Bits(s.x), Bits(s.y), Bits(s.z)});
      Native(c, base, SET_CHAR_COORDINATES, {ped, Bits(s.x), Bits(s.y), Bits(s.z)});
      Native(c, base, SET_CHAR_HEADING, {ped, Bits(s.heading)});
      Native(c, base, SET_CAM_BEHIND_PED, {ped});
      WarnF("gtaiv: bench: player placed at %.2f,%.2f,%.2f heading %.1f\n", s.x, s.y, s.z,
            s.heading);
    } else if (frames % 240 == 0) {
      Native(c, base, GET_CHAR_COORDINATES, {ped, base + kOut, base + kOut + 4, base + kOut + 8});
      Native(c, base, GET_CHAR_HEADING, {ped, base + kOut + 12});
      WarnF("gtaiv: bench: player at %.2f,%.2f,%.2f heading %.1f\n", Float(Rd32(base + kOut)),
            Float(Rd32(base + kOut + 4)), Float(Rd32(base + kOut + 8)),
            Float(Rd32(base + kOut + 12)));
    }
  }
  c.eax = eax;
  c.ebx = ebx;
  c.esi = esi;
  c.edi = edi;
  c.ebp = ebp;
  c.esp = esp;
}

}  // namespace recomp::gen
