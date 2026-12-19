// Exercise the actual aim hooks in a synthetic guest. Only the three
// original game functions are stand-ins. No game files or saves needed.
#include <cstdio>
#include <cstdlib>
#include "runtime/hle/input_state.h"
#include "runtime/runtime.h"
#include "touch_controls.h"

namespace recomp::gen {
void f_00A60260(Ctx&);
void hook_009989A7(Ctx&);
void f_00A5B190(Ctx&);
void hook_00A5B2F9(Ctx&);
void hook_00996E15(Ctx&);
void hook_0099A9A9(Ctx&);
void hook_00A5B51C(Ctx&);
void hook_00A604E1(Ctx&);
void hook_00A604EF(Ctx&);
void hook_00998E54(Ctx&);
void hook_00A60570(Ctx&);
void hook_00A60589(Ctx&);

constexpr uint32_t ped = 0x40000, target = 0x50000;
static bool precise, expected, failed, automatic, manual;
static unsigned calls, releases;
static int wheel, direction;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "case %u failed %s\n", calls, #expr); failed = true; } } while (0)

void f_00A5B190_lifted(Ctx& c) { c.eax = 0; }

void f_00997820(Ctx& c) {
  CHECK(c.ecx == ped && Rd32(c.esp) == kReturnToHost);
  Wr32(c.ecx + 0x3A8, 0);
  ++releases;
  c.esp += 4;
  c.ecx = 0;
}

static bool nonzero(const Ctx& c) { return !(c.eflags & 0x40); }

void f_00A60260_lifted(Ctx& c) {
  ++calls;
  f_00A5B190(c);
  CHECK(c.eax == unsigned(expected));
  hook_00A5B2F9(c);
  CHECK(c.ecx == c.ebp + (expected && !touch::aiming ? 0x2C08 : 0x26F8));
  for (auto cmp : {hook_00996E15, hook_0099A9A9, hook_00A5B51C}) {
    cmp(c);
    CHECK(bool(c.eflags & 0x40) == !(expected || Rd32(0x010FC0D8)));
  }
  Ctx local = c;
  local.esi = ped;
  const auto previous = releases;
  const bool locked = Rd32(ped + 0x3A8) == target;
  hook_00A604E1(local);
  CHECK(local.esp == c.esp && local.ecx == c.ecx);
  CHECK(nonzero(local) == bool(Rd32(ped + 0x3A8)));
  local.eax = 0;
  hook_00A604EF(local);
  CHECK(nonzero(local) == (!precise && previous != releases));
  hook_00A604EF(local);
  CHECK(!nonzero(local));
  local.eax = 1;
  hook_00A604EF(local);
  CHECK(nonzero(local));
  local.esi = target;
  hook_00998E54(local);
  CHECK(nonzero(local));  // a rejected target stays rejected
  local.eax = 0;
  hook_00998E54(local);
  const bool dead = Rd32(target + 0x28) == 0xC0 && (Rd32(target + 0xA84) == 1 || Rd32(target + 0xA84) == 2);
  CHECK(nonzero(local) == (expected && (automatic || manual) && dead));
  CHECK((previous != releases) == (locked && (precise || (expected && automatic && dead))));
  local.esi = ped;
  local.eax = wheel == -1;
  hook_00A60570(local);
  const bool left = nonzero(local);
  local.eax = wheel == 1;
  hook_00A60589(local);
  const bool right = nonzero(local);
  CHECK(!(left && right));
  direction = int(right) - int(left);
}
}  // namespace recomp::gen

int main(int argc, char** argv) {
  using namespace recomp;
  using namespace recomp::gen;
  if (argc != 5) return 2;
  setenv("GTAIV_AUTO_AIM", argv[1], 1);
  setenv("GTAIV_AUTO_SWITCH_ON_KILL", argv[2], 1);
  setenv("GTAIV_MANUAL_TARGET_SWITCH", argv[3], 1);
  setenv("GTAIV_NET_LAN", argv[4], 1);
  setenv("GTAIV_ALWAYS_RUN", "0", 1);
  const bool enabled = *argv[1] == '1' && *argv[4] == '0';
  automatic = *argv[2] == '1';
  manual = *argv[3] == '1';
  Process p{};
  g_proc = &p;
  if (!p.mem.Reserve() || !p.mem.Commit(0x10000, 0x1900000, Prot::RW)) return 2;
  constexpr uint32_t pad = 0x011D8EA8;
  Ctx c{};
  c.eax = 255;
  for (bool held : {false,true,false}) {
    touch::running = held;
    hook_009989A7(c);
    CHECK(bool(c.eflags & 1) == held);
  }
  c.eax = 0;
  c.esi = c.ebp = pad;
  c.esp = 0x20000;
  Wr32(c.esp, 0x00A624C2);
  Wr32(c.esp + 4, ped);
  Wr32(0x01100498, 0x30000);
  Wr32(0x30000 + 0x58C, ped);
  Wr8(pad + 0x2C0C, 0x5A);
  Wr8(pad + 0x2C0E, 0xA5);
  auto check = [&](bool eligible) {
    const auto before = calls;
    const auto saved = Rd32(0x010FC0D8);
    expected = eligible && enabled;
    f_00A60260(c);
    CHECK(calls == before + 1 && Rd32(0x010FC0D8) == saved);
    f_00A5B190(c);
    CHECK(c.eax == 0);
    hook_00A5B2F9(c);
    CHECK(c.ecx == pad + 0x26F8);
  };
  g_key_down['X'] = 1;
  for (unsigned slot = 0; slot <= 9; ++slot) {
    Wr32(ped + 0x2C8, slot);
    check(slot >= 2 && slot <= 5);
  }
  Wr32(ped + 0x2C8, 2);
  check(true);
  check(true);
  g_key_down['X'] = 0;
  check(true);  // mouse or another key bound to Aim
  Wr32(ped + 0x3A8, target);
  Wr32(target + 0xA84, 1);
  check(true);  // non-ped
  CHECK(!releases);
  Wr32(target + 0x28, 0xC0);
  Wr32(target + 0xA84, 0);
  check(true);
  CHECK(!releases);
  Wr32(target + 0xA84, 1);
  check(true);
  check(true);  // still holding, nothing else in range
  CHECK(releases == unsigned(enabled && automatic));
  Wr32(ped + 0x3A8, target);
  Wr32(target + 0xA84, 2);
  check(true);
  CHECK(releases == 2 * unsigned(enabled && automatic));
  Wr32(target + 0xA84, 0);
  Wr32(ped + 0x3A8, target);
  const int step = enabled && manual;
  g_key_down[0x25] = 1;
  check(true);
  CHECK(direction == -step);
  check(true);
  CHECK(!direction);
  g_key_down[0x25] = 0;
  g_key_down[0x27] = 1;
  check(true);
  CHECK(direction == step);
  g_key_down[0x27] = 0;
  wheel = 1;
  check(true);
  CHECK(direction == (enabled ? step : 1));
  Wr32(0x010FCB6C, 20);
  check(true);
  CHECK(direction == (enabled ? 0 : 1));
  Wr32(0x010FCB6C, 200);
  wheel = -1;
  check(true);
  CHECK(direction == (enabled ? -step : -1));
  wheel = 0;
  Wr8(pad + 0x2C0E, 0x5A);  // no Aim action
  check(false);
  Wr8(pad + 0x2C0E, 0xA5);
  Wr8(pad + 0x328C, 1);  // gamepad
  check(false);
  Wr8(pad + 0x26FE, 255);
  check(false);  // full trigger on real controller
  touch::aiming = true;
  Wr8(pad + 0x26FE, 0);
  check(false);  // touch hasn't reached the pad yet
  Wr8(pad + 0x26FE, 255);
  for (unsigned slot = 0; slot < 10; ++slot) {
    Wr32(ped + 0x2C8, slot);
    check(slot >= 2 && slot <= 5);
  }
  Wr32(ped + 0x2C8, 2);
  for (int sign : {-1, 1}) {
    touch::switchTarget = sign;
    check(true);
    CHECK(direction == sign * step);
    check(true);
    CHECK(!direction);
  }
  precise=enabled;
  touch::touchAssist=true;
  for (bool cover : {false,true}) {
    touch::softCover=cover;
    touch::precisionTarget=cover ? UINT32_MAX : 512;
    Wr32(ped+0x3A8,target);
    const auto before=releases;
    check(false);
    check(false);
    CHECK(releases==before+unsigned(enabled));
  }
  touch::softCover=false;
  touch::precisionTarget=UINT32_MAX;
  precise=false;
  touch::touchAssist=false;
  Wr32(ped+0x3A8,target);
  Wr32(target + 0xA84, 2);
  const unsigned old = releases;
  check(true);
  check(true);
  CHECK(releases == old + unsigned(enabled && automatic));
  Wr8(ped + 0x26C, 4);
  check(false);
  Wr8(ped + 0x26C, 0);
  Wr8(0x018CB4D5, 1);
  check(false);
  Wr8(0x018CB4D5, 0);
  touch::aiming = false;
  touch::switchTarget = 0;
  Wr8(pad + 0x26FE, 0);
  Wr32(target + 0xA84, 0);
  check(false);
  Wr8(pad + 0x328C, 0);
  Wr8(ped + 0x26C, 4);  // driving
  check(false);
  Wr8(ped + 0x26C, 0);
  Wr8(0x018CB4D5, 1);  // network
  check(false);
  Wr8(0x018CB4D5, 0);
  c.esi = 0x011E03B0;  // disabled controls
  check(false);
  c.esi = pad;
  Wr32(c.esp + 4, ped + 4);  // another ped
  check(false);
  Wr32(c.esp + 4, ped);
  Wr32(0x010FC0D8, 1);
  check(true);
  Wr8(pad + 0x2C0E, 0x5A);
  check(false);
  g_proc = nullptr;
  return failed ? 1 : 0;
}
