#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace touch {
// Only the UIKit overlay publishes touch intent. A physical pad can produce
// exactly the same LT value but must keep its own aim settings.
inline std::atomic<bool> overlayActive{false};
// Start hidden, before the first call from the game loop.
inline std::atomic<bool> loading{true};
inline bool HideControls(bool screen, bool menu, bool inGame) {
  return screen || (!menu && !inGame);
}
// 0112D778 is the game result used by the busted music, not the wanted level.
constexpr bool Busted(uint32_t result) { return result==2; }
inline std::atomic<bool> softCover{false}, protectedBurst{false}, touchAssist{false};
inline std::atomic<bool> openBurst{false}, switchAfterKill{true};
// A generation-tagged ped, never a guest pointer. Only for touch gun aim.
inline std::atomic<uint32_t> precisionTarget{UINT32_MAX};
inline std::atomic<float> touchAspect{1.5f};
inline std::atomic<bool> meleeHeld{false};
inline std::atomic<bool> aiming{false};
inline std::atomic<bool> running{false};
inline std::atomic<bool> panning{false}, phoneInput{false};
inline std::atomic<int> switchTarget{0};

// The script announces its mini-game before the input switch. Store only
// the type, never a pointer to the script thread.
enum class ActivityType { Generic, Bowling, Pool, Hockey, Wrestling, Drinking, Dancing, Golf, Cards, Champagne };
inline ActivityType ScriptActivity(std::string_view name) {
  if (name=="tenpinbowl") return ActivityType::Bowling;
  if (name=="pool_game") return ActivityType::Pool;
  if (name=="air_hockey") return ActivityType::Hockey;
  if (name=="arm_wrestling") return ActivityType::Wrestling;
  if (name=="drinking") return ActivityType::Drinking;
  if (name=="dancing" || name=="dance" || name=="busstop" || name=="bus_stop") return ActivityType::Dancing;
  if (name=="golf" || name=="golf_game") return ActivityType::Golf;
  if (name=="hi_lo" || name=="hilo" || name=="hi_lo_cards" || name=="hilocrd") return ActivityType::Cards;
  if (name=="champagne" || name=="drink_off") return ActivityType::Champagne;
  return ActivityType::Generic;
}
inline std::atomic<ActivityType> currentActivity{ActivityType::Generic};

enum HudFlag : uint32_t {
  Radar=1, Messages=2, Weapons=4, CarWeapons=8, CanCover=16, CanPick=32,
  CityMap=64, InCover=128, CanAct=256, Brick=512
};
inline bool PickupPrompt(const char16_t* text) {
  size_t n=0;
  while (n<600 && text[n]) ++n;
  const std::u16string_view prompt(text,n);
  return prompt.find(u"~INPUT_PICKUP~")!=prompt.npos || prompt.find(u"~PAD_LB~")!=prompt.npos;
}
constexpr uint32_t ModelHash(std::string_view name) {
  uint32_t h=0;
  for (char c:name) {
    h+=uint8_t(c>='A' && c<='Z' ? c+32 : c);
    h+=h<<10;
    h^=h>>6;
  }
  h+=h<<3;
  h^=h>>11;
  return h+(h<<15);
}
enum class Weapon { Melee, Gun, Other, Thrown, Object };
constexpr bool Throwable(Weapon w) { return w==Weapon::Thrown || w==Weapon::Object; }
// The held model is shared by guns, melee weapons and pickups. Only
// WEAPON_OBJECT (00B3F610) represents a throwable prop in SPECIAL.
constexpr uint32_t objectType = 0x2e;
constexpr Weapon Classify(uint32_t slot, uint32_t type=0) {
  if (slot<2) return Weapon::Melee;
  if (slot<=5) return Weapon::Gun;
  if (slot==8) return Weapon::Thrown;
  if (slot==9 && type==objectType) return Weapon::Object;
  return Weapon::Other;
}
struct Equipment {
  Weapon kind=Weapon::Other;
  bool canSwitch=false;
  uint32_t current=0;
  bool pack=false;
  bool tapAim(bool enabled=true) const { return enabled && (kind==Weapon::Gun || kind==Weapon::Melee); }
  uint32_t buttons(bool vehicle,bool ballad=false) const {
    if (vehicle) return CarWeapons; // X also controls the headlights.
    return (canSwitch || (ballad && pack)) && kind!=Weapon::Object ? Weapons : 0;
  }
};

constexpr int16_t Trigger(bool down) { return down ? 32767 : -32768; }

// Scale from the landscape reference. Anchor the stick at initial contact.
inline double StickRadius(double height) { return std::clamp(height * 146. / 1512., 44., 105.); }
struct Stick { double x, y; };
inline Stick Move(double x, double y, double radius) {
  const double length = std::hypot(x,y);
  if (!length) return {};
  const double scale = 1. / std::max(radius,length);
  return {x * scale, y * scale};
}

// Shorter right-stick travel for quick reversals. The script continues
// to own strength, timing and the result of each attempt.
inline Stick ActivityStick(ActivityType type,double x,double y,double radius) {
  switch (type) {
    case ActivityType::Golf: return Move(0,y,radius*.72);
    case ActivityType::Dancing: return Move(x,y,radius*.62);
    case ActivityType::Champagne: return Move(x,y,radius*.72);
    case ActivityType::Wrestling: return Move(x,0,radius*.48);
    case ActivityType::Bowling: return Move(x,y,radius*.76);
    case ActivityType::Pool: return Move(x,y,radius*1.12);
    case ActivityType::Hockey: return Move(x,y,radius*.7);
    default: return Move(x,y,radius);
  }
}

// Run acts immediately. Only a quick release arms the jump, so resuming
// a long run or dragging the camera on Run never makes the player jump.
struct RunGesture {
  double lastTap = -1;
  bool second = false;
  bool begin(double now, bool canJump) {
    second = canJump && lastTap >= 0 && now-lastTap <= .28;
    lastTap = -1;
    return second;
  }
  void end(double now, double duration, bool wasTap) {
    lastTap = !second && wasTap && duration <= .20 ? now : -1;
    second = false;
  }
};

enum class Strike { None, Punch, Kick };
struct Combat {
  bool latched = false, doubleTap = false, explicitKick = false;
  double started = -1, until = -1;
  double fireAt = 0, releaseAim = -1;
  bool firing = false;
  struct Output { bool aim, fire; Strike strike; };

  void begin(double now, Weapon weapon, bool autoAim, bool alreadyAiming, bool kick = false) {
    const bool melee = weapon == Weapon::Melee;
    if (melee && !kick && !explicitKick && !doubleTap && started >= 0 &&
        now-started <= .32) {
      doubleTap = true;
      until = started + .61;
      return;
    }
    if (melee && doubleTap && now < until && !kick) return;
    // A quick press must survive the transition into aim. Give a new
    // tap a real trigger-up interval instead of merging semi-auto shots.
    const bool retrigger = firing && now<until && !melee;
    firing = false;
    const bool prepare = Throwable(weapon) || (weapon==Weapon::Gun && autoAim);
    fireAt = now + (prepare && !alreadyAiming ? (Throwable(weapon) ? .18 : .10) :
                    retrigger ? .055 : 0.);
    started = now;
    explicitKick = melee && kick;
    doubleTap = false;
    until = melee ? now+.33 : fireAt+(Throwable(weapon) ? .17 : weapon==Weapon::Gun ? .145 : .10);
  }
  Output sample(double now, Weapon weapon, bool autoAim, bool aim, bool attack, bool target = false, bool guarding = false) {
    const bool melee = weapon == Weapon::Melee;
    const bool assist = autoAim && weapon == Weapon::Gun;
    const bool targeting = latched || aim;
    if (melee && guarding) started = until = -1;
    const double age = now - started;
    const bool active = started >= 0 && (attack || now < until);
    if (!active) started = -1;
    const bool fire = active && !melee && now>=fireAt;
    if (firing && !fire && Throwable(weapon)) releaseAim=now+.16;
    firing=fire;
    // A held fist repeats punches. Only a live unarmed lock can use X
    // (otherwise jump). Y is reserved for interaction, including car entry.
    Strike strike = Strike::None;
    if (active && melee && age >= .085) {
      constexpr double period = .39;
      const int index = int((age-.085)/period);
      if (std::fmod(age-.085,period) < .115) {
        if (explicitKick) strike = target ? Strike::Kick : Strike::None;
        else if (target && doubleTap && index==1) strike = Strike::Kick;
        else strike = Strike::Punch;
      }
    }
    return {targeting || (active && (melee || assist || Throwable(weapon))) || now<releaseAim, fire, strike};
  }
};

// HUD's current UTF-16 help text (008ABA20). Match the save prompt by
// fingerprint of GXT entry 9899E5EE across the seven stock languages.
// Custom translations still have the permanent Y button.
inline bool SavePrompt(const char16_t* message) {
  uint32_t hash = 2166136261u;
  for (unsigned i = 0; i < 96 && message[i]; ++i)
    hash = (hash ^ message[i]) * 16777619u;
  switch (hash) {
    case 0x7079740c: case 0xe89800a4: case 0x46d74f4a: case 0x5a27d717:
    case 0xd3a91c12: case 0x6ab822e1: case 0xcc15b54f: return true;
    default: return false;
  }
}
}  // namespace touch
