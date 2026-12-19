#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace touch {
// Only the UIKit overlay publishes touch intent. A physical pad can produce
// exactly the same LT value but must keep its own aim settings.
inline std::atomic<bool> overlayActive{false};
// Start hidden, before the first call from the game loop.
inline std::atomic<bool> loading{true};
inline bool HideControls(bool screen, bool menu, bool inGame) {
  return screen || (!menu && !inGame);
}
inline std::atomic<bool> meleeTarget{false};
inline std::atomic<bool> aiming{false};
inline std::atomic<bool> running{false};
inline std::atomic<int> switchTarget{0};

enum class Weapon { Melee, Gun, Other };
constexpr Weapon Classify(uint32_t slot) {
  return slot < 2 ? Weapon::Melee : slot <= 5 ? Weapon::Gun : Weapon::Other;
}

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

enum class Strike { None, Punch, Alternate, Kick };
struct Combat {
  bool latched = false, doubleTap = false, explicitKick = false;
  double started = -1, until = -1;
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
    started = now;
    explicitKick = melee && kick;
    doubleTap = false;
    until = now + (melee ? .33 : weapon == Weapon::Gun && autoAim && !alreadyAiming ? .15 : .08);
  }
  Output sample(double now, Weapon weapon, bool autoAim, bool aim, bool attack, bool target = false) {
    const bool melee = weapon == Weapon::Melee;
    const bool assist = autoAim && weapon == Weapon::Gun;
    const bool targeting = latched || aim;
    const double age = now - started;
    const bool active = started >= 0 && (attack || now < until);
    if (!active) started = -1;
    const bool fire = active && !melee && (!assist || targeting || age >= .05);
    // First engage LT, then pulse a strike. The second tap queues the
    // alternate punch without delaying the first one. Hold mixes in kicks.
    // Y enters cars and X jumps outside melee, so gate both on a live lock.
    Strike strike = Strike::None;
    if (active && melee && age >= .085) {
      constexpr double period = .39;
      const int index = int((age-.085)/period);
      if (std::fmod(age-.085,period) < .115) {
        strike = Strike::Punch;
        if (explicitKick) strike = Strike::Kick;
        else if (target && doubleTap && index == 1) strike = Strike::Alternate;
        else if (target && (index & 1)) strike = Strike::Kick;
      }
    }
    return {targeting || (active && (melee || assist)), fire, strike};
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
