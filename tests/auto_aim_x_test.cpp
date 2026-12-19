// Exercise the actual aim hooks in a synthetic guest. Only the two
// original game functions are stand-ins. No game files or saves needed.
#include <cstdio>
#include <cstdlib>
#include "runtime/hle/input_state.h"
#include "runtime/runtime.h"

namespace recomp::gen {
void f_00A60260(Ctx&);
void f_00A5B190(Ctx&);
void hook_00A5B2F9(Ctx&);
void hook_00996E15(Ctx&);
void hook_0099A9A9(Ctx&);
void hook_00A5B51C(Ctx&);

static bool expected, failed;
static unsigned calls;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "case %u failed %s\n", calls, #expr); failed = true; } } while (0)

void f_00A5B190_lifted(Ctx& c) { c.eax = 0; }

void f_00A60260_lifted(Ctx& c) {
  ++calls;
  f_00A5B190(c);
  CHECK(c.eax == unsigned(expected));
  hook_00A5B2F9(c);
  CHECK(c.ecx == c.ebp + (expected ? 0x2C08 : 0x26F8));
  for (auto cmp : {hook_00996E15, hook_0099A9A9, hook_00A5B51C}) {
    cmp(c);
    CHECK(bool(c.eflags & 0x40) == !(expected || Rd32(0x010FC0D8)));
  }
}
}  // namespace recomp::gen

int main(int argc, char** argv) {
  using namespace recomp;
  using namespace recomp::gen;
  if (argc != 3) return 2;
  setenv("GTAIV_AUTO_AIM_X", argv[1], 1);
  setenv("GTAIV_NET_LAN", argv[2], 1);
  const bool enabled = *argv[1] == '1' && *argv[2] == '0';
  Process p{};
  g_proc = &p;
  if (!p.mem.Reserve() || !p.mem.Commit(0x10000, 0x1900000, Prot::RW)) return 2;
  constexpr uint32_t pad = 0x011D8EA8, ped = 0x40000;
  Ctx c{};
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
  check(false);
  g_key_down['X'] = 1;
  check(true);
  Wr8(pad + 0x2C0E, 0x5A);  // no Aim action
  check(false);
  Wr8(pad + 0x2C0E, 0xA5);
  Wr8(pad + 0x328C, 1);  // gamepad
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
  g_key_down['X'] = 0;
  check(false);
  g_proc = nullptr;
  return failed ? 1 : 0;
}
