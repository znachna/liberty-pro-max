#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace touch {
// Only the UIKit overlay publishes touch intent. A physical pad can produce
// exactly the same LT value but must keep its own aim settings.
inline std::atomic<bool> aiming{false};
inline std::atomic<bool> running{false};
inline std::atomic<int> switchTarget{0};

enum class Weapon { Melee, Gun, Other };
constexpr Weapon Classify(uint32_t slot) {
  return slot < 2 ? Weapon::Melee : slot <= 5 ? Weapon::Gun : Weapon::Other;
}

constexpr int16_t Trigger(bool down) { return down ? 32767 : -32768; }

struct Stick {
  double x, y;
  bool run;
};
inline Stick Move(double x, double y, double radius, bool runningAlready = false) {
  const double length = std::hypot(x, y);
  if (!length) return {};
  const double scale = std::min(length / radius, 1.) / length;
  return {x * scale, y * scale, length >= radius * (runningAlready ? .54 : .70)};
}

// A tap must survive several game polls: first acquire with LT, then
// send a distinct B edge (melee) or RT (gun). Repeating punches have
// release gaps. Never carry an attack through a weapon or layout change.
struct Combat {
  bool latched = false;
  double started = -1, until = -1;
  struct Output { bool aim, punch, fire; };

  void begin(double now, Weapon weapon, bool autoAim, bool alreadyAiming) {
    if (weapon == Weapon::Melee && now < until) return;
    started = now;
    until = now + (weapon == Weapon::Melee ? .25 :
                   weapon == Weapon::Gun && autoAim && !alreadyAiming ? .15 : .08);
  }
  Output sample(double now, Weapon weapon, bool autoAim, bool aim, bool attack) {
    const bool active = started >= 0 && (attack || now < until);
    if (!active) started = -1;
    const bool melee = weapon == Weapon::Melee;
    const bool assist = autoAim && weapon == Weapon::Gun;
    const bool targeting = latched || aim;
    const double age = now - started;
    const bool punch = active && melee && age >= .085 && std::fmod(age - .085, .36) < .135;
    const bool fire = active && !melee && (!assist || targeting || age >= .05);
    return {targeting || (active && (melee || assist)), punch, fire};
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
