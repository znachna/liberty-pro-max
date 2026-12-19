#include "touch_controls.h"
#include "touch_layout.h"
#include <cstdio>

using namespace touch;
static int errors;
#define CHECK(expr) do { if (!(expr)) { ++errors; std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); } } while (0)

int main() {
  CHECK(Trigger(false) == -32768 && Trigger(true) == 32767);
  CHECK(Move(2,1,70).x == 0);
  CHECK(!Move(20,0,70).run);
  CHECK(Move(150,0,70).x == 1 && Move(0,-80,70).run);
  CHECK(Classify(0) == Weapon::Melee && Classify(5) == Weapon::Gun && Classify(8) == Weapon::Other);
  CHECK(!SavePrompt(u""));
  CHECK(SavePrompt(u"Press ~PAD_Y~ to save your game."));
  CHECK(!SavePrompt(u"Press ~PAD_Y~ to check the score."));
  for (bool enabled : {false,true}) {
    Combat c;
    c.begin(0,Weapon::Melee,enabled,false);
    auto sample = [&](double t, bool held=false) {
      return c.sample(t,Weapon::Melee,enabled,false,held);
    };
    CHECK(sample(.01).aim && !sample(.02).punch);
    c.begin(.06,Weapon::Melee,enabled,false);
    CHECK(sample(.10).punch && !sample(.13).fire);
    CHECK(!sample(.30).aim && !sample(.31).punch);
    c.begin(1,Weapon::Melee,enabled,false);
    CHECK(sample(1.12,true).punch && !sample(1.31,true).punch);
    CHECK(sample(1.51,true).punch && !sample(1.52,true).fire);
    CHECK(!sample(1.58).aim);
    c.begin(2,Weapon::Gun,enabled,false);
    const auto first = c.sample(2.01,Weapon::Gun,enabled,false,false);
    CHECK(first.aim == enabled && first.fire == !enabled);
    CHECK(c.sample(2.07,Weapon::Gun,enabled,false,false).fire);
    CHECK(!c.sample(2.18,Weapon::Gun,enabled,false,false).aim);
    c.begin(3,Weapon::Other,enabled,false);
    auto other = c.sample(3.01,Weapon::Other,enabled,false,true);
    CHECK(other.fire && !other.aim && !other.punch);
    c = {};
    CHECK(!c.sample(3.02,Weapon::Gun,enabled,false,true).fire);
    c.latched = true;
    CHECK(c.sample(4,Weapon::Gun,enabled,false,false).aim);
  }
  for (auto [w,h] : {std::pair{1127.,710.}, {1014.,720.}, {1356.,970.}, {970.,670.}, {795.,361.}}) {
    for (auto l : {Foot,Vehicle,Menu,Phone}) {
      bool seen[Count] = {};
      for (auto b : Buttons(l)) {
        auto p = Place(b,w,h);
        CHECK(p.radius >= 22 && p.x >= p.radius && p.y >= p.radius);
        CHECK(p.x+p.radius <= w && p.y+p.radius <= h);
        CHECK(!seen[b.action]);
        seen[b.action] = true;
        for (auto other : Buttons(l)) {
          if (other.action <= b.action) continue;
          auto q = Place(other,w,h);
          if (std::hypot(p.x-q.x,p.y-q.y) < p.radius+q.radius) {
            std::fprintf(stderr,"overlap %.0fx%.0f: %s, %s\n",w,h,b.en,other.en);
            ++errors;
          }
        }
      }
      CHECK(seen[Pause]);
      if (l==Foot) CHECK(seen[Use] && seen[Pickup] && seen[Attack] && seen[Aim]);
    }
  }
  return errors != 0;
}
