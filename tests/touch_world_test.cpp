// Run real pool walking and selection with deterministic game queries.
#include "runtime/runtime.h"
#include "touch_controls.h"
#include "touch_world.h"
#include "touch_navigation.h"
#include <bit>
#include <cstdio>

namespace recomp {
namespace gen {
touch::Equipment GtaivTouchEquipment(uint32_t);
bool TouchVehicleExists(uint32_t);
void TouchPursuit(bool);
bool TouchDeadTarget(const Ctx&,uint32_t,uint32_t);
touch::FootFocus TouchSoftFocus(const Ctx&,uint32_t,bool);
bool TouchRefineGuide(const Ctx&,uint32_t,const touch::AimOrder&,touch::Guide&);
touch::FootFocus TouchFootFocus(const Ctx&,uint32_t,bool);
touch::Candidates TouchCandidates(uint32_t,const touch::AimOrder&);
void GtaivTouchScene(const Ctx&, uint32_t, bool);
bool TouchCanKick(uint32_t);
touch::Barrier TouchBarrier(const Ctx&,touch::WorldPoint,float,float);
touch::ScreenPoint TouchEnemyDirection(const Ctx&,uint32_t,uint32_t);
touch::ScreenPoint TouchCoverDirection(touch::ScreenPoint);
std::optional<touch::ScreenPoint> TouchDriveSight();
bool TouchPlaceNames();
void GtaivTouchMelee(const Ctx&,uint32_t);
void GtaivTouchAcquire(const Ctx&, uint32_t, bool);
}
constexpr uint32_t player=0x40000, behind=0x42000, front=0x44000, car=0x60000;
constexpr uint32_t view=0x80000, info=0x0124A600, tags=0x30000;
static uint32_t blocked, denied, invalidate, zeroHealth=touch::noHandle;
static int queries,rays;
static bool wall=false,slit=false;
static bool driveable=true;
static int errors;
#define CHECK(expr) do { if (!(expr)) { ++errors; std::fprintf(stderr,"%d: %s\n",__LINE__,#expr); } } while (0)
static uint32_t bits(float v) { return std::bit_cast<uint32_t>(v); }
uint64_t TouchWorldCall(Ctx& c, gaddr address, std::initializer_list<uint64_t> args) {
  const auto a=args.begin();
  switch (address) {
    case 0x00B3CED0:
      CHECK(args.size()==2 && a[1]==c.esp);
      Wr32(a[1],a[0]==zeroHealth ? 0 : 100);
      return 0;
    case 0x0092A400: {
      ++rays;
      CHECK(args.size()==9 && a[4]==0x8E && a[5]==1 && a[7]==2 && a[8]==4);
      CHECK(!(a[0]&15) && !(a[3]&15) && Rd32(a[3])==0);
      const auto y=std::bit_cast<float>(Rd32(a[1]+4));
      const auto z=std::bit_cast<float>(Rd32(a[1]+8));
      return (wall && y>0) || (slit && z<.6f);
    }
    case 0x00B42060:
      CHECK(args.size()==6 && a[0]==512 && (a[1]==0x4B5 || a[1]==0x1A1));
      Wr32(a[5],Rd32(front+0x1830));
      Wr32(a[5]+4,Rd32(front+0x1834));
      Wr32(a[5]+8,bits(a[1]==0x4B5 ? .72f : -.1f));
      return 0;
    case 0x00B21050: return driveable;
    case 0x00998D90:
      CHECK(c.ecx==player+0xE7C && a[3]==c.esp && !Rd8(a[3]));
      ++queries;
      if (a[1]==invalidate) Wr8(tags+2,33);
      return a[1]!=denied;
    case 0x00999010: return a[0]==blocked;
    case 0x009CBE30:
      CHECK(c.ecx==player+0x2B0);
      Wr32(player+0x3A8,a[0]);
      return 0;
    default: CHECK(false); return 0;
  }
}
static void pool(uint32_t slot,uint32_t pool,uint32_t base,uint32_t flags,int count) {
  Wr32(slot,pool);
  Wr32(pool,base);
  Wr32(pool+4,flags);
  Wr32(pool+8,count);
  Wr32(pool+12,0x2000);
  for (int i=0;i<count;++i) {
    const auto entity=base+i*0x2000;
    Wr32(entity,1);
    Wr32(entity+0x20,entity+0x1800);
    Wr8(entity+0x24,0x20);
    Wr32(entity+0x28,0xC0);
    Wr32(entity+0x224,entity+0x1500);
  }
}
} // namespace recomp

int main() {
  using namespace recomp;
  using namespace recomp::gen;
  using touch::world;
  Process p{};
  g_proc=&p;
  if (!p.mem.Reserve() || !p.mem.Commit(0x10000,0x1900000,Prot::RW)) return 2;
  Ctx c{};
  c.esp=0x20000;
  touch::overlayActive=true;
  touch::loading=false;
  CHECK(!gen::TouchBarrier(c,{0,0,0},0,1).side.y && rays==0);
  Wr32(0x01275AA8,1);
  Wr32(0x018CB290,1);
  {
    const auto saved=c.esp;
    CHECK(!gen::TouchBarrier(c,{0,0,0},0,1).side.y);
    wall=true;
    const auto high=gen::TouchBarrier(c,{0,0,0},0,1);
    CHECK(high.side.y==1 && !high.climb);
    wall=false; slit=true;
    CHECK(gen::TouchBarrier(c,{0,0,0},0,1).climb);
    slit=false;
    CHECK(c.esp==saved && rays>0);
    rays=0;
  }
  Wr32(player+0xE7C,player);
  pool(0x018CB03C,0x31000,player,tags,3);
  pool(0x01252CD0,0x32000,car,tags+16,1);
  Wr32(0x011F8290,view);
  // Camera facing +Y. The combined matrix returns clip x=X, y=Z,
  // w=Y. No guest projection stub or assumptions about output pixels.
  Wr32(view+0x110,bits(1));
  Wr32(view+0x12C,bits(1));
  Wr32(view+0x134,bits(1));
  CHECK(TouchCoverDirection({1,0}).x==1);
  CHECK(TouchCoverDirection({0,1}).y==-1);
  Wr32(view+0x12C,0); // rotate camera forward row from +Y to +X
  Wr32(view+0x11C,bits(1));
  CHECK(TouchCoverDirection({1,0}).y==-1);
  Wr32(view+0x11C,0);
  Wr32(view+0x12C,bits(1));
  CHECK(!TouchDriveSight());
  constexpr uint32_t dot=0x91000, cross=0x92000;
  Wr32(0x011F8830,4);
  constexpr uint32_t area=0x93000, street=0x94000;
  Wr32(0x011F8728,area);
  Wr32(0x011F872C,street);
  Wr32(0x011F8C60,2);
  Wr32(0x011F8C7C,3);
  Wr32(0x011F8C6C,bits(.418f));
  Wr32(0x011F8C88,bits(.418f));
  Wr32(area+0x18,bits(.166f));
  Wr32(street+0x18,bits(.166f));
  Wr32(area+0x1C,bits(.872f));
  Wr32(street+0x1C,bits(.315f));
  Wr8(area+0x11,1);
  Wr8(street+0x11,1);
  for (int i=0;i<24;++i) Wr16(area+0x6C+2*i,'M');
  CHECK(!TouchPlaceNames());
  Wr8(area+0x58,255);
  CHECK(TouchPlaceNames());
  CHECK(Rd32(area+0x1C)==bits(.274f) && Rd32(street+0x1C)==bits(.315f) && Rd32(street+0x20)==bits(.418f));
  const auto fitted=Rd32(area+0x20);
  CHECK(fitted>0 && fitted<bits(.418f));
  TouchPlaceNames();
  CHECK(Rd32(area+0x20)==fitted);
  Wr16(area+0x70,0);
  TouchPlaceNames();
  CHECK(Rd32(area+0x20)==bits(.418f));
  Wr32(0x011F8D94,1);
  Wr32(0x011F8D40,0);
  Wr32(0x011F8720,cross);
  Wr32(0x011F8724,dot);
  Wr32(dot+0x18,bits(.7f));
  Wr32(dot+0x1c,bits(.485f));
  Wr8(dot+0x58,200);
  CHECK(!TouchDriveSight());
  Wr8(cross+0x11,1);
  Wr8(cross+0x58,255);
  Wr32(cross+0x18,bits(.62f));
  Wr32(cross+0x1c,bits(.53f));
  CHECK(TouchDriveSight() && TouchDriveSight()->x==.62f);
  Wr8(dot+0x11,1);
  CHECK(TouchDriveSight() && TouchDriveSight()->x==.7f);
  Wr32(dot+0x1c,0x7fc00000);
  CHECK(TouchDriveSight() && TouchDriveSight()->x==.62f);
  Wr32(dot+0x1c,bits(.485f));
  Wr8(cross+0x58,0);
  Wr32(front+0x1830,bits(3.2f));
  // Use the same equipment reader as the live HUD, including a non-null
  // model. A model alone used to hide switching and disable tap targeting.
  Wr32(player+0x2DC,0x90000);
  auto equip=[](unsigned slot,unsigned type) {
    Wr32(player+0x2C8,slot);
    Wr32(player+0x2B0+12*(slot+5),type);
    if (type<0x3c) Wr32(info+type*0x110+0x14,bits(30));
    return GtaivTouchEquipment(player);
  };
  CHECK(!equip(0,0).buttons(false));
  const auto packOnly=equip(11,41);
  CHECK(packOnly.pack && !packOnly.buttons(false));
  CHECK(packOnly.buttons(false,true)&touch::Weapons);
  CHECK(equip(8,36).pack && GtaivTouchEquipment(player).current==36);
  CHECK(!equip(11,0).pack);
  CHECK(equip(1,1).current==1);
  equip(1,0);
  equip(8,0);
  CHECK(!equip(9,touch::objectType).tapAim());
  CHECK(GtaivTouchEquipment(player).kind==touch::Weapon::Object);
  CHECK(equip(8,4).kind==touch::Weapon::Thrown);
  CHECK(equip(0,0).buttons(false)&touch::Weapons);
  CHECK(equip(2,7).tapAim());
  Wr32(info+0x14,bits(30));
  Wr32(behind+0x1834,bits(-2));
  Wr32(front+0x1834,bits(8));
  {
    Wr32(car+0x1814,bits(1));
    touch::AimOrder order;
    CHECK(TouchVehicleExists(0) && !TouchVehicleExists(1) && !TouchVehicleExists(touch::noHandle));
    order.vehicle=0;
    order.kind=touch::AimOrder::Sector;
    order.angle=touch::pi;
    auto pick=[&]{ return TouchCandidates(player,order)[0].guide; };
    CHECK(!pick().active);
    Wr32(behind+0x264,0x80000);
    auto rear=pick();
    CHECK(rear.active && !rear.visible && !rear.aligned && rear.target==256);
    order.kind=touch::AimOrder::Follow;
    order.target=rear.target;
    Wr8(tags+1,1);
    CHECK(!pick().active);
    Wr8(tags+1,0);
    Wr32(behind+0x264,0);
    order.kind=touch::AimOrder::Fire;
    CHECK(!pick().active); // neutral to one side
    order.reticle=TouchDriveSight();
    order.aspect=1.5;
    auto aim=pick();
    CHECK(aim.active && aim.target==512 && std::abs(aim.yaw)<.0001f && std::abs(aim.pitch)<.0001f);
    order.reticle=touch::ScreenPoint{.8f,.43f};
    Wr32(front+0x264,0x80000);
    CHECK(pick().yaw<0 && pick().pitch>0);
    Wr8(dot+0x11,0);
    order.reticle=TouchDriveSight();
    CHECK(!order.reticle && pick().yaw>0);
    order.aspect=1;
    Wr32(front+0x264,0x80000);
    CHECK(pick().visible && pick().target==512);
    Wr32(front+0x264,0);
    Wr32(front+0x1830,0);
    CHECK(pick().active && pick().target==512);
    Wr32(front+0x1830,bits(3.2f));
    order.kind=touch::AimOrder::Tap;
    order.point={.5f,.5f};
    pool(0x01252CD0,0x32000,car,tags+16,2);
    Wr32(car+0x2000+0x1834,bits(10));
    auto otherCar=pick();
    CHECK(otherCar.visible && otherCar.car && otherCar.target==256);
    order.kind=touch::AimOrder::Follow;
    order.target=otherCar.target;
    order.car=true;
    Wr32(car+0x2000+0x1830,bits(2));
    CHECK(pick().car && pick().target==256 && pick().yaw>0);
    Wr32(car+0x2000+0x1830,bits(-2));
    CHECK(pick().visible && pick().yaw<0);
    Wr8(tags+17,2);
    CHECK(!pick().active);
    Wr8(tags+17,0);
    {
      const auto prior=order;
      const auto taxi=car+0x2000;
      Wr32(taxi+0x1830,0);
      Wr32(taxi+0xFA0,front);
      for (auto person : {front,behind}) {
        Wr8(person+0x26C,4);
        Wr32(person+0xB40,taxi);
        Wr32(person+0x1834,bits(8));
      }
      Wr32(front+0x1830,bits(1));
      Wr32(behind+0x1830,bits(-1));
      order.kind=touch::AimOrder::Tap;
      order.car=false;
      CHECK(!pick().car && pick().target==512);
      Wr32(behind+0x3A8,player);
      CHECK(pick().target==256 && !pick().car);
      order.kind=touch::AimOrder::View;
      CHECK(pick().target==256);
      Wr32(behind+0x3A8,0);
      CHECK(pick().target==512);
      order.kind=touch::AimOrder::Tap;
      order.point={.4375f,.466f};
      CHECK(pick().target==256 && pick().part==touch::Zone::Head);
      world.tap(order.point,1);
      GtaivTouchScene(c,player,true);
      CHECK(world.latch());
      GtaivTouchAcquire(c,player,false);
      CHECK(Rd32(player+0x3A8)==behind && world.zoneFor(256)==touch::Zone::Head);
      world.clear();
      Wr32(player+0x3A8,0);
      Wr32(behind+0xB40,car);
      CHECK(pick().target!=256 || pick().car);
      Wr32(behind+0xB40,taxi);
      Wr32(front+0x100,1);
      Wr32(player+0x3A8,front);
      order.point={.5625f,.466f};
      auto head=pick();
      CHECK(head.target==512 && head.part==touch::Zone::Head);
      wall=true;
      CHECK(TouchRefineGuide(c,player,order,head) && head.state.blocked);
      wall=false;
      CHECK(TouchRefineGuide(c,player,order,head) && !head.state.blocked &&
            std::abs(head.point.y-.455f)<.001f);
      const auto torso=TouchFootFocus(c,player,true);
      CHECK(torso.visible && torso.point.y>head.point.y);
      world.stepZone(1);
      CHECK(TouchFootFocus(c,player,true).point.y>torso.point.y);
      Wr8(tags+2,1);
      CHECK(!TouchRefineGuide(c,player,order,head));
      Wr8(tags+2,0);
      world.clear();
      Wr32(player+0x3A8,0);
      Wr32(front+0x100,0);
      for (auto person : {front,behind}) {
        Wr8(person+0x26C,0);
        Wr32(person+0xB40,0);
      }
      Wr32(front+0x1830,bits(3.2f));
      Wr32(behind+0x1830,0);
      Wr32(behind+0x1834,bits(-2));
      order=prior;
    }
    pool(0x01252CD0,0x32000,car,tags+16,1);
    order.kind=touch::AimOrder::Tap;
    order.car=false;
    CHECK(!pick().active);
    order.point={.7f,.5f};
    CHECK(pick().active && pick().visible && pick().target==512);
    Wr32(info+7*0x110+0x14,bits(4));
    CHECK(!pick().active);
    Wr32(info+7*0x110+0x14,bits(30));
    Wr32(front+0xA84,2);
    CHECK(!pick().active);
    Wr32(front+0xA84,0);
    order.vehicle=touch::noHandle;
    CHECK(!pick().active);
    Wr32(car+0x1814,0);
  }
  auto nearest = [&] {
    Wr32(player+0x3A8,0);
    world.nearest();
    GtaivTouchAcquire(c,player,false);
    return Rd32(player+0x3A8);
  };
  CHECK(nearest()==behind);
  // Marked enemies and people actively targeting the player outrank
  // bystanders, including a bystander directly under the crosshair.
  Wr32(front+0x264,0x80000);
  CHECK(nearest()==front);
  Wr32(front+0x264,0);
  Wr32(front+0x3A8,player);
  CHECK(nearest()==front);
  Wr32(front+0x3A8,0);
  Wr32(behind+0x264,0x80000);
  Wr32(front+0x1830,0);
  CHECK(nearest()==behind);
  Wr32(front+0x3A8,player);
  CHECK(nearest()==behind); // Distance wins between two hostiles.
  auto bearing=[&]{return TouchEnemyDirection(c,player,touch::noHandle);};
  CHECK(bearing().y>.99f);
  Wr8(tags+1,0x80);
  CHECK(bearing().y<-.99f);
  Wr8(tags+1,0);
  Wr32(behind+0xA84,2);
  CHECK(bearing().y<-.99f);
  Wr32(behind+0xA84,0);
  zeroHealth=256;
  CHECK(bearing().y<-.99f);
  Wr32(front+0x3A8,0);
  CHECK(bearing().x==0 && bearing().y==0);
  CHECK(Rd32(player+0x3A8)==behind);
  Wr32(front+0x3A8,player);
  zeroHealth=256;
  CHECK(nearest()==front);
  zeroHealth=touch::noHandle;
  touch::touchAssist=true;
  touch::firing=true;
  touch::protectedBurst=true;
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==front); // Keep a clear lock.
  wall=true;
  GtaivTouchAcquire(c,player,false); // No game clock advance.
  CHECK(Rd32(player+0x3A8)==behind);
  wall=false;
  zeroHealth=256;
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==front);
  zeroHealth=touch::noHandle;
  touch::touchAssist=touch::firing=touch::protectedBurst=false;
  Wr32(behind+0x1834,bits(-12));
  CHECK(nearest()==front);
  wall=true;
  CHECK(nearest()==behind);
  wall=false;
  slit=true;
  CHECK(nearest()==front && rays>0);
  const auto exposed=TouchFootFocus(c,player,true);
  CHECK(exposed.visible && !exposed.state.blocked && exposed.point.y<.46f);
  slit=false;
  const auto centre=TouchFootFocus(c,player,true);
  CHECK(centre.point.y>exposed.point.y);
  // Head adjustment must survive release of the game's centre lock.
  touch::precisionTarget=512;
  Wr32(player+0x3A8,0);
  world.stepZone(-1);
  const auto fine=TouchFootFocus(c,player,true);
  CHECK(fine.visible && fine.part==touch::Zone::Head && !fine.state.blocked);
  CHECK(fine.point.y<centre.point.y && fine.error.y<centre.error.y);
  wall=true;
  CHECK(TouchFootFocus(c,player,true).state.blocked);
  wall=false;
  Wr8(tags+2,1);
  CHECK(!TouchFootFocus(c,player,true).visible);
  Wr8(tags+2,0);
  touch::precisionTarget=touch::noHandle;
  world.stepZone(1);
  Wr32(player+0x3A8,front);
  CHECK(TouchSoftFocus(c,player,false).state.id==512);
  CHECK(TouchSoftFocus(c,player,true).state.id==512);
  zeroHealth=512;
  CHECK(TouchSoftFocus(c,player,true).state.id==touch::noHandle);
  CHECK(!TouchFootFocus(c,player,true).visible);
  zeroHealth=touch::noHandle;
  wall=true;
  CHECK(TouchSoftFocus(c,player,false).state.blocked);
  touch::protectedBurst=true;
  Wr32(player+0x3A8,0);
  CHECK(TouchFootFocus(c,player,true).state.blocked);
  touch::protectedBurst=false;
  wall=false;
  world.clear();
  Wr32(front+0x3A8,0);
  GtaivTouchAcquire(c,player,true);
  CHECK(Rd32(player+0x3A8)==behind);
  Wr32(behind+0x1834,bits(-2));
  Wr32(front+0x1830,bits(3.2f));
  Wr32(behind+0x264,0);
  Wr32(front+0x21C,0xa0000);
  Wr32(0xa0000+0x12C,3);
  TouchPursuit(true);
  CHECK(nearest()==front);
  TouchPursuit(false);
  CHECK(nearest()==behind);
  Wr32(front+0x21C,0);
  Wr32(player+0x3A8,0);
  GtaivTouchAcquire(c,player,true);
  CHECK(Rd32(player+0x3A8)==0); // no bystander after a kill
  touch::openBurst=true;
  GtaivTouchAcquire(c,player,true);
  CHECK(Rd32(player+0x3A8)==behind);
  touch::openBurst=false;
  touch::protectedBurst=true;
  CHECK(nearest()==0);
  touch::protectedBurst=false;
  blocked=behind;
  CHECK(nearest()==front);
  denied=front;
  CHECK(nearest()==0);
  blocked=denied=0;
  Wr32(behind+0xA84,2);
  CHECK(nearest()==front);
  Wr32(behind+0xA84,0);
  Wr8(0x018CB4D5,1);
  CHECK(nearest()==0);
  Wr8(0x018CB4D5,0);
  CHECK(nearest()==behind);
  auto tap = [&](float x) {
    world.tap({x,.5f},1.5f);
    GtaivTouchScene(c,player,GtaivTouchEquipment(player).tapAim());
    return world.latch();
  };
  zeroHealth=512;
  CHECK(TouchDeadTarget(c,player,front));
  CHECK(!TouchDeadTarget(c,player,behind));
  CHECK(!TouchDeadTarget(c,player,car));
  CHECK(!tap(.7f) && world.takeMiss());
  zeroHealth=touch::noHandle;
  Wr32(front+0xA84,1);
  CHECK(!tap(.7f) && world.takeMiss());
  Wr32(front+0xA84,0);
  CHECK(!tap(.1f) && !tap(.5f)); // cannot tap through the camera
  CHECK(world.takeMiss() && !world.takeMiss());
  blocked=front;
  const auto before=queries;
  CHECK(tap(.7f) && queries==before); // no combat calls in a render callback
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==behind);
  blocked=0;
  Wr32(behind+0x264,0x80000);
  CHECK(tap(.7f));
  world.nearest(); // rising LT must not replace an explicit tap
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==front);
  touch::touchAssist=touch::firing=true;
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==front && world.deliberate()==512);
  wall=true;
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==behind && world.deliberate()==touch::noHandle);
  touch::touchAssist=touch::firing=false;
  wall=false;
  CHECK(nearest()==behind);
  CHECK(tap(.7f));
  Wr8(tags+2,1); // same slot, different person
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==behind);
  CHECK(tap(.7f));
  invalidate=front;
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==behind);
  invalidate=0;
  CHECK(tap(.7f));
  Wr32(player+0xE7C,0);
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==behind);
  Wr32(player+0xE7C,player);
  // Switch directly between two on-screen characters under an existing lock.
  Wr32(behind+0x1830,bits(-1.2f));
  Wr32(behind+0x1834,bits(3));
  CHECK(tap(.7f));
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==front);
  CHECK(tap(.3f));
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==behind);
  for (auto [slot,id] : {std::pair{2u,7u},{3u,10u},{4u,12u},{5u,14u}}) {
    auto eq=equip(slot,id);
    CHECK(eq.tapAim() && !eq.tapAim(false) && !touch::Throwable(eq.kind));
    CHECK(eq.buttons(false)&touch::Weapons);
    touch::Combat combat;
    combat.latched=tap(.7f);
    CHECK(combat.sample(1,eq.kind,true,false,false).aim);
    GtaivTouchAcquire(c,player,false);
    CHECK(Rd32(player+0x3A8)==front);
    CHECK(tap(.3f));
    GtaivTouchAcquire(c,player,false);
    CHECK(Rd32(player+0x3A8)==behind);
    combat.begin(1.1,eq.kind,true,true);
    CHECK(combat.sample(1.11,eq.kind,true,false,false).fire);
    CHECK(!tap(.02f));
    if (world.takeMiss()) combat.latched=false;
    CHECK(!combat.sample(1.5,eq.kind,true,false,false).aim);
  }
  {
    touch::meleeHeld=true;
    CHECK(equip(1,1).tapAim() && tap(.3f));
    GtaivTouchMelee(c,player);
    CHECK(Rd32(player+0x3A8)==behind && !TouchCanKick(player));
    world.clear();
    Wr8(behind+0x26C,4);
    CHECK(!tap(.3f));
    Wr8(behind+0x26C,0);
    Wr32(player+0x3A8,0);
    touch::meleeHeld=false;
    world.clear();
    CHECK(equip(0,0).tapAim());
    world.tap({.3f,.5f},1.5f);
    auto pending=world.takeTap();
    world.nearest();
    CHECK(pending && !world.fight());
    world.resolve(*pending,256);
    CHECK(!world.fight() && world.latch());
    auto chosen=world.fight();
    CHECK(chosen && chosen->handle==256);
    world.clear();
    touch::meleeHeld=true;
    auto fight=[&] { GtaivTouchMelee(c,player); return Rd32(player+0x3A8); };
    Wr32(player+0x3A8,0);
    Wr32(front+0x1834,bits(4));
    world.nearest();
    CHECK(fight()==behind && TouchCanKick(player));
    Wr32(front+0x3A8,player);
    CHECK(fight()==behind); // no switching between strikes
    CHECK(tap(.9f) && fight()==front);
    Wr32(player+0x3A8,0);
    CHECK(fight()==front); // recover a dropped native lock
    CHECK(tap(.3f) && fight()==behind);
    Wr32(behind+0xA84,2);
    CHECK(!TouchCanKick(player));
    CHECK(fight()==front && !world.takeMiss()); // active second opponent
    Wr32(behind+0xA84,0);
    Wr32(behind+0x264,0x80000);
    Wr32(front+0xA84,1);
    Wr32(player+0x3A8,0);
    CHECK(!fight() && world.takeMiss()); // enemy flag alone isn't enough
    CHECK(!fight() && !world.takeMiss());
    Wr32(behind+0x264,0);
    Wr32(front+0xA84,0);
    world.nearest();
    CHECK(fight()==front); // the active attacker outranks the closer person
    Wr32(front+0x3A8,0);
    Wr8(tags+2,Rd8(tags+2)+1);
    Wr32(player+0x3A8,0);
    CHECK(!fight() && world.takeMiss());
    blocked=front;
    denied=behind;
    world.nearest();
    CHECK(!fight() && world.takeUnopposed() && !world.takeMiss());
    denied=0;
    CHECK(tap(.9f) && !fight() && world.takeMiss());
    blocked=0;
    CHECK(tap(.9f) && fight()==front);
    Wr32(front+0x1834,bits(8));
    CHECK(!TouchCanKick(player));
    Wr32(player+0x3A8,0);
    CHECK(!fight() && world.takeMiss());
    world.nearest();
    auto old=world.fight();
    world.clear();
    CHECK(old && !world.finishFight(*old,256) && !world.fight());
    world.nearest();
    Wr32(0x0112D778,2);
    CHECK(!fight());
    world.clear();
    Wr32(0x0112D778,0);
    CHECK(!fight());
    touch::meleeHeld=false;
    equip(5,14);
  }
  Wr32(front+0x1838,bits(3.2f));
  CHECK(!tap(.7f));
  world.tap({.7f,.3f},1.5f);
  GtaivTouchScene(c,player,true);
  CHECK(world.latch());
  GtaivTouchAcquire(c,player,false);
  CHECK(Rd32(player+0x3A8)==front);
  auto near = [&](float y) {
    Wr32(car+0x1834,bits(y));
    GtaivTouchScene(c,player,true);
    return world.nearby().nearby;
  };
  CHECK(!near(6) && !near(4.7f) && near(4) && world.nearby().direction.y==-1);
  for (auto [slot,id] : {std::pair{2u,7u},{5u,14u},{8u,4u},{9u,touch::objectType}}) {
    const auto eq=equip(slot,id);
    GtaivTouchScene(c,player,eq.tapAim());
    CHECK(touch::Visible(touch::Foot,touch::Use,false,true,false,false,
                         world.nearby().nearby,touch::CanAct|eq.buttons(false)));
  }
  CHECK(near(4.9f) && !near(5.2f));
  CHECK(near(-3) && world.nearby().direction.y==1);
  Wr32(car+0x1830,bits(3));
  CHECK(near(0) && world.nearby().direction.x==1);
  Wr32(car+0x1830,0);
  Wr32(car+0x1320,2);
  CHECK(!near(3));
  Wr32(car+0x1320,0);
  driveable=false;
  CHECK(!near(3));
  CHECK(c.esp==0x20000);
  g_proc=nullptr;
  return errors!=0;
}
