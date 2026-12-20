#include "touch_controls.h"
#include "touch_layout.h"
#include "touch_navigation.h"
#include "touch_world.h"
#include "touch_hud.h"
#include <cstdio>

using namespace touch;
static int errors;
#define CHECK(expr) do { if (!(expr)) { ++errors; std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); } } while (0)

int main() {
  std::string hud = "[HD]\r\nHUD_RADAR\t0.064,0.745\tkeep\r\nHUD_RADAR_BLIP_SIZE 0,0 1,1\n"
                    "[CRT]\n  HUD_RADAR 0.089,0.720  keep\nHUD_HELP_MESSAGE 0.07,0.04 keep";
  CHECK(PlaceHud(hud));
  CHECK(hud=="[HD]\r\nHUD_RADAR\t0.022,0.059\tkeep\r\nHUD_RADAR_BLIP_SIZE 0,0 1,1\n"
             "[CRT]\n  HUD_RADAR 0.022,0.059  keep\nHUD_HELP_MESSAGE 0.045,0.300 keep");
  const auto once=hud;
  CHECK(PlaceHud(hud) && hud==once);
  std::string names="[HD]\nHUD_RADAR 1,1 keep\nHUD_AREA_NAME 0.929,0.872 0.418,0.595 WHITE 255\r\n"
                    "HUD_STREET_NAME 0.929,0.912 0.418,0.595 GREEN 255\r\n"
                    "[CRT]\nHUD_AREA_NAME 0.9,0.8 keep\nHUD_STREET_NAME 0.9,0.84 keep\n"
                    "HUD_AREA_NAME_OTHER 0.2,0.3 keep\n";
  CHECK(PlaceHud(names));
  CHECK(names.find("HUD_AREA_NAME 0.166,0.274 0.418,0.595 WHITE 255\r\n")!=names.npos);
  CHECK(names.find("HUD_STREET_NAME 0.166,0.315 0.418,0.595 GREEN 255\r\n")!=names.npos);
  CHECK(names.find("[CRT]\nHUD_AREA_NAME 0.166,0.274 keep\nHUD_STREET_NAME 0.166,0.315 keep")!=names.npos);
  CHECK(names.find("HUD_AREA_NAME_OTHER 0.2,0.3 keep")!=names.npos);
  std::string menu="MID_middle_text_size 0.25 0.50\r\nMID_slider_bar_size 0.5 0.2\n"
                   "SAV_TEXT_SIZE 0.25 0.50 # keep\nHLP_help_text_size invalid";
  CHECK(LargerMenu(menu));
  CHECK(menu=="MID_middle_text_size 0.27000 0.58000\r\nMID_slider_bar_size 0.5 0.2\n"
              "SAV_TEXT_SIZE 0.27000 0.58000 # keep\nHLP_help_text_size invalid");
  CHECK(HelpY(false)==.135f && HelpY(true)==.300f);
  CHECK(HelpY(true,true)>.35f && OwnHelpY(HelpY(true,true)));
  CHECK(HelpY(true,false,true)<0 && OwnHelpY(HelpY(false,false,true)));
  CHECK(OwnHelpY(.13500002f) && OwnHelpY(.3f) && !OwnHelpY(.45f));
  CHECK(Busted(2) && !Busted(0) && !Busted(1));
  CHECK(loading.load() && HideControls(true,false,true) && HideControls(false,false,false));
  CHECK(HideControls(true,true,false) && HideControls(true,true,true));
  CHECK(!HideControls(false,false,true) && !HideControls(false,true,false));
  CHECK(RadarHit(Foot,96,124,1158,756) && RadarHit(Vehicle,96,124,1158,756));
  CHECK(!RadarHit(Menu,96,124,1158,756) && !RadarHit(Phone,96,124,1158,756));
  CHECK(!RadarHit(Foot,100,600,1158,756) && !RadarHit(Foot,262,60,1158,756));
  CHECK(Trigger(false) == -32768 && Trigger(true) == 32767);
  CHECK(StickRadius(756) == 73);
  CHECK(Move(0,0,73).x == 0);
  CHECK(std::abs(Move(36.5,0,73).x - .5) < .0001);
  CHECK(std::abs(Move(365,0,73).x - 1) < .0001);
  CHECK(Move(0,-80,73).y == -1);
  RunGesture run;
  CHECK(!run.begin(1,true));
  run.end(1.09,.09,true);
  CHECK(run.begin(1.28,true));
  run.end(1.34,.06,true);
  CHECK(!run.begin(1.44,true)); // no extra jump on the third tap
  run.end(2,.56,true);
  CHECK(!run.begin(2.09,true)); // long hold
  run.end(2.12,.03,false);
  CHECK(!run.begin(2.2,true));  // camera drag
  run.end(2.29,.09,true);
  CHECK(!run.begin(2.35,false)); // dodge in combat
  run.end(2.42,.07,true);
  CHECK(!run.begin(2.8,true));  // too late
  CHECK(Visible(Foot,Sprint,false,false,false,false));
  CHECK(!Visible(Foot,Jump,false,false,false,false));
  CHECK(Visible(Foot,Jump,true,false,false,false));
  CHECK(Classify(0) == Weapon::Melee && Classify(5) == Weapon::Gun && Classify(8) == Weapon::Thrown);
  // An equipped model is normal for all firearms. Neither a populated
  // slot nor a stale object type during switching should produce Throw.
  for (unsigned slot=1;slot<=7;++slot) {
    for (unsigned type : {0u,7u,14u,objectType}) {
      const auto kind=Classify(slot,type);
      CHECK(!Throwable(kind));
      if (slot>=2 && slot<=5) CHECK(kind==Weapon::Gun);
      CHECK(WeaponAction(Foot,CanAct|Equipment{kind,true}.buttons(false))==WeaponCycle);
    }
  }
  CHECK(Classify(9,objectType)==Weapon::Object && !Throwable(Classify(9,0)));
  CHECK(!Throwable(Classify(0,objectType)) && Throwable(Classify(8,4)));
  CHECK((!Equipment{Weapon::Object,true}.buttons(false)));
  CHECK(WeaponAction(Foot,CanAct|Equipment{Weapon::Melee,true}.buttons(false))==WeaponCycle);
  CHECK(WeaponAction(Vehicle,CanAct|Equipment{}.buttons(true))==VehicleWeapon);
  CHECK(PickupPrompt(u"Take ~INPUT_PICKUP~") && PickupPrompt(u"~PAD_LB~"));
  CHECK(!PickupPrompt(u"~PAD_Y~"));
  CHECK(ModelHash("CJ_PROC_BRICK")==ModelHash("cj_proc_brick"));
  for (auto layout : {Vehicle,Foot,Phone}) {
    CHECK(!Visible(layout,Pause,true,false,false,false,false,Radar));
    CHECK(Visible(layout,Pause,false,false,false,false,false,0));
  }
  CHECK(!Visible(Foot,WeaponCycle,false,false,false,false,false,CanAct));
  CHECK(!Visible(Vehicle,VehicleWeapon,false,false,false,false,false,Weapons|CanAct));
  CHECK(Visible(Foot,Cover,false,false,false,false,false,CanCover|CanAct));
  CHECK(Visible(Foot,Cover,false,false,false,false,false,InCover|CanAct));
  CHECK(!Visible(Foot,Cover,false,false,false,false,false,CanAct));
  CHECK(Visible(Foot,Pickup,false,false,false,false,false,CanPick|CanAct));
  CHECK(!Visible(Foot,Pickup,false,false,false,false,false,CanPick));
  CHECK(MessageHit({.1,.04}) && MessageHit({.04,.26}) && !MessageHit({.08,.16}));
  CHECK(Visible(Phone,Dial,false,false,false,false));
  CHECK(!SavePrompt(u""));
  CHECK(SavePrompt(u"Press ~PAD_Y~ to save your game."));
  CHECK(!SavePrompt(u"Press ~PAD_Y~ to check the score."));
  for (auto l : {Foot,Vehicle,Menu,Phone}) {
    int count = 0;
    for (const auto& b : Buttons(l)) {
      count += Visible(l,b.action,false,false,false,false);
      CHECK(Visible(l,b.action,true,false,false,false) == (b.action!=ScopeZoom && b.action!=Cover && !EpisodeButton(b.action)));
    }
    if (l == Menu) CHECK(count == 2);
    if (l == Foot) CHECK(count <= 7);
    if (l == Vehicle) CHECK(count == 13); // Radio moved to More
    if (l == Phone) CHECK(count == 8);
  }
  CHECK(!Visible(Foot,RawTrigger,false,true,false,false));
  CHECK(Visible(Foot,Aim,false,true,false,false));
  CHECK(Visible(Foot,Use,false,false,false,true));
  CHECK(!Visible(Foot,Use,false,false,false,false));
  CHECK(Visible(Foot,Use,false,true,false,false,true));
  for (const auto kind : {Weapon::Melee,Weapon::Gun,Weapon::Other,Weapon::Thrown,Weapon::Object}) {
    const auto flags=CanAct|CanCover|Equipment{kind,true}.buttons(false);
    for (bool aim : {false,true}) {
      CHECK(Visible(Foot,Use,false,kind!=Weapon::Melee,aim,false,true,flags));
      CHECK(!Visible(Foot,Use,false,kind!=Weapon::Melee,aim,false,false,flags));
      CHECK(Visible(Foot,Cover,false,kind!=Weapon::Melee,aim,false,true,flags));
    }
  }
  CHECK(!Visible(Foot,Reload,false,false,true,false,false,CanAct|InFight));
  CHECK(Visible(Foot,Reload,true,false,true,false,false,CanAct|InFight));
  CHECK(Visible(Foot,Reload,false,false,true,false,false,CanAct|PromptB));
  CHECK(!Visible(Foot,Reload,false,true,true,false));
  CHECK(Visible(Foot,Reload,true,true,true,false));
  for (auto a : {Use, Camera, Horn, Gas, Brake, Handbrake, DriveByLeft, DriveByRight})
    CHECK(Visible(Vehicle,a,false,false,false,false));
  CHECK(!Visible(Foot,Cover,true,true,true,false,false,CanAct|PromptRB));
  CHECK(!Visible(Foot,Cover,false,true,true,false,false,CanAct));
  CHECK(!Visible(Foot,Cover,true,true,true,true,false,CanCover|CanAct));
  CHECK(Visible(Foot,Cover,false,true,true,false,false,InCover));
  const auto rightWall=[](float lo,float,float hi,float){return lo<.6f && hi>.6f;};
  CHECK(CoverSide(0,1,rightWall).x==1);
  CHECK(CoverSide(0,1,[](float,float y,float,float){return y<-.8f;}).y==-1);
  CHECK(CoverSide(0,1,[](float,float y,float x,float){return y>.1f && x>.8f;}).x==0);
  CHECK(CoverSide(0,1,[](float,float,float x,float y){return x>.5f || y>.8f;}).x==1);
  CHECK(CoverSide(0,1,[](float,float,float x,float y){return x>.5f || y>.5f;}).y==1);
  for (auto mode : {Foot,Swim,Pilot,Road,Bike,Boat,Vehicle,DrivingPhone}) {
    CHECK(StickStart(mode,.33,.61) && StickStart(mode,.01,.99));
    CHECK(!StickStart(mode,.331,.9) && !StickStart(mode,.2,.609));
  }
  CHECK(StickStart(Activity,.42,.3) && !StickStart(Activity,.6,.8));
  for (auto mode : {Menu,Utility,Passenger,Scene,Transit}) CHECK(!StickStart(mode,.1,.9));
  CHECK(VerticalStep(3,-26)==-1 && VerticalStep(-7,30)==1);
  CHECK(!VerticalStep(24,30) && !VerticalStep(1,25));
  CHECK(TapZone(.2,.2,.6)==Zone::Head && TapZone(.4,.2,.6)==Zone::Torso);
  CHECK(TapZone(.55,.2,.6)==Zone::Legs && TapZone(.2,.2,.21)==Zone::Torso);
  {
    WorldInput input;
    input.tap({.2,.3},1);
    input.resolve(*input.takeTap(),256,Zone::Head);
    CHECK(input.zoneFor(256)==Zone::Head);
    input.stepZone(-1);
    CHECK(input.zoneFor(256)==Zone::Head);
    input.stepZone(1);
    input.stepZone(1);
    CHECK(input.zoneFor(256)==Zone::Legs);
    input.clear();
    CHECK(input.zoneFor(256)==Zone::Torso);
    input.stepZone(-1);
    CHECK(input.zoneFor(512)==Zone::Torso);
    Chase selected;
    AimOrder order;
    order.kind=AimOrder::Tap;
    selected.issue(order);
    Guide g;
    g.active=g.visible=true;
    g.target=256;
    selected.finish(selected.read(),g);
    auto prior=selected.read();
    CHECK(selected.stepZone(-1));
    selected.finish(prior,g);
    CHECK(selected.read().part==Zone::Head);
    g.car=true;
    selected.finish(selected.read(),g);
    CHECK(!selected.stepZone(1));
  }
  CHECK(!RearView(.26) && RearView(.29));
  StationSwipe previous{true},nextStation{true},vertical{true},slow{true};
  CHECK(previous.update(-12,3,.1) && previous.step==Count);
  CHECK(previous.update(-45,6,.2) && previous.step==Left);
  CHECK(previous.update(50,0,.7) && previous.step==Left);
  CHECK(nextStation.update(40,4,.14) && nextStation.step==Right);
  CHECK(!vertical.update(5,18,.1) && !vertical.update(-50,20,.2));
  CHECK(!slow.update(50,2,.7) && slow.step==Count);
  CHECK(RadioStep(-30)==Left && RadioStep(0)==Right && RadioStep(40)==Right);
  for (int i=0;i<LayoutCount;++i) {
    const Layout mode=Layout(i);
    for (auto b:Buttons(mode)) {
      CHECK(b.action!=WeaponCycle && b.action!=VehicleWeapon && b.action!=LookBack);
      if (b.action==Pause) CHECK((std::string_view(b.symbol)=="play.fill")==(mode==Menu));
      if (b.action==DriveBy || b.action==FlightFire || b.action==AuxFire) CHECK(b.x<1366);
      if (b.action==Attack) CHECK(b.x>1366);
    }
    if (!Riding(mode)) CHECK(!RadioStrip(mode,CanAct,.6,.08));
    if (Riding(mode)) {
      CHECK(SharedCamera(mode) && !Visible(mode,Radio,false,false,false,false));
      CHECK(Visible(mode,Radio,true,false,false,false));
      CHECK(!Visible(mode,Radio,true,false,false,false,false,Disabled));
      CHECK(RadioStrip(mode,CanAct,.6,.09));
      CHECK(!RadioStrip(mode,CanAct,.92,.1) && !RadioStrip(mode,CanAct,.08,.13));
      CHECK(!RadioStrip(mode,Disabled|CanAct,.6,.09) && !RadioStrip(mode,CanAct,.6,.4));
      CHECK(std::any_of(Buttons(mode).begin(),Buttons(mode).end(),[](Button b){ return b.action==Radio; }));
    }
  }
  CHECK(CanSpread(Foot,CanAct,Weapon::Gun));
  CHECK(CanSpread(Foot,CanAct|Scope,Weapon::Other));
  CHECK(!CanSpread(Foot,CanAct|Disabled,Weapon::Gun));
  CHECK(!CanSpread(Foot,CanAct,Weapon::Melee));
  for (auto l : {Menu,Phone,Road,Activity,Scene,DrivingPhone})
    CHECK(!CanSpread(l,CanAct,Weapon::Gun));
  AimPinch pinch{120};
  CHECK(!pinch.update(128) && pinch.update(146)==1 && !pinch.update(60));
  pinch={120};
  CHECK(pinch.update(95)==-1 && !pinch.update(190));
  pinch={20};
  CHECK(!pinch.update(90));
  CHECK(ReloadSwipe(4,36) && !ReloadSwipe(26,32));
  CHECK(!ReloadSwipe(0,-45) && !ReloadSwipe(0,25));
  CHECK(Pan(2,0,.016,756,false,false,200).x>Pan(2,0,.016,756,false,false).x);
  CHECK(Pan(.3,0,.016,756,false,false,200).x==Pan(.3,0,.016,756,false,false).x);
  CHECK(Pan(2,0,.016,756,true,true,200).x==Pan(2,0,.016,756,true,true).x);
  CHECK(Pan(200,0,.016,756,false,false,200).x<=1.);
  AimTrim trim;
  trim.select(512,Zone::Torso);
  CHECK(!trim.precision());
  trim.move(10,-5,756,1.5);
  CHECK(trim.precision() && trim.apply({}).x>0 && trim.apply({}).y<0);
  trim.select(512,Zone::Torso);
  CHECK(trim.moved);
  trim.move(9000,-9000,756,1.5);
  CHECK(trim.offset.x<.044 && trim.offset.y>-.086);
  trim.select(512,Zone::Head);
  CHECK(trim.precision() && !trim.moved && trim.offset.x==0 && trim.offset.y==0);
  trim.move(10,5,756,1.5);
  trim.select(768,Zone::Torso);
  CHECK(!trim.precision() && trim.offset.x==0 && trim.offset.y==0);
  trim.select(noHandle,Zone::Head);
  CHECK(!trim.precision());
  CHECK(!PrecisionAxis(.001) && PrecisionAxis(-.02)<-.27 && PrecisionAxis(.2)<.7);
  {
    WorldInput selection;
    uint32_t picked=noHandle;
    selection.resumeTarget(512);
    CHECK(selection.takeTarget(picked) && picked==512);
    selection.tap({.5,.5},1.5);
    selection.resumeTarget(512);
    CHECK(!selection.takeTarget(picked));
    selection.resolve(*selection.takeTap(),768);
    CHECK(selection.latch() && selection.takeTarget(picked) && picked==768);
    AimTrim driving;
    driving.select(512,Zone::Head);
    driving.move(80,-30,756,1.5);
    Guide g{true,true,true};
    g.target=512;
    g.part=Zone::Head;
    g.point={.5,.5};
    const auto original=g;
    AdjustGuide(g,driving,1.5);
    CHECK(!g.aligned && g.point.y<.5 && g.yaw>0 && g.pitch<0);
    CHECK(std::abs(g.yaw-(g.point.x-.5)*1.5)<.00001);
    g=original;
    g.target=768;
    AdjustGuide(g,driving,1.5);
    CHECK(g.aligned && g.yaw==0 && g.pitch==0);
    g=original;
    g.state.blocked=true;
    AdjustGuide(g,driving,1.5);
    CHECK(g.point.y==.5);
  }
  CHECK(Pan(0,0,.016,756,false,false).x==0);
  CHECK(Pan(-2,0,.016,756,false,false).x<-.27);
  CHECK(Pan(1,0,.016,756,true,true).x<Pan(1,0,.016,756,false,false).x);
  CHECK(Pan(2,0,.016,756,false,false).x==Pan(4,0,.032,756,false,false).x);
  CHECK(!AimAligned(0,0,true,false) && !AimAligned(0,0,false,true) && AimAligned(.01f,.01f,true,true) && !AimAligned(.01f,.02f,true,true));
  CHECK(Steer(0,1,.05) > .39 && Steer(0,1,.05) < .41);
  CHECK(Steer(.25,-1,.05)<0 && Steer(.25,0,.05)==0);
  CHECK(Steer(-.9,-1,.05)==-1 && Steer(.9,1,.05)==1);
  CHECK(!NearCar({}, {0,0,3},false));
  const auto centerHit = BodyHit({.5,.52},{.5,.7},{.5,.35},1.5);
  CHECK(centerHit>=0 && centerHit<1e-10f);
  CHECK(BodyHit({.58,.52},{.5,.7},{.5,.35},1.5)<0);
  world.tap({.1,.2},1.5);
  const auto stale = world.takeTap();
  world.clear();
  world.resolve(*stale,45);
  CHECK(!world.latch());
  CHECK(!Visible(Foot,Attack,false,false,false,true));
  MenuPointer pointer;
  MenuPointer::Event event{};
  auto p = Point::normalize(579,378,1158,756);
  CHECK(Point::pixel(p.x,1544)==772 && Point::pixel(p.y,1008)==504);
  CHECK(Point::pixel(1,1544)==1543);
  pointer.begin(p);
  pointer.end(p);
  CHECK(pointer.poll(true,event) && !event.down);
  CHECK(pointer.poll(true,event) && event.down);
  CHECK(pointer.poll(true,event) && !event.down);
  CHECK(!pointer.poll(true,event));
  pointer.begin(p);
  CHECK(pointer.poll(true,event) && !event.down);
  CHECK(pointer.poll(true,event) && event.down);
  pointer.move({.6,.7});
  CHECK(pointer.poll(true,event) && event.down && event.point.x == .6);
  CHECK(!pointer.poll(false,event));
  CHECK(!pointer.poll(true,event));
  pointer.begin(p);
  pointer.cancel();
  CHECK(!pointer.poll(true,event));
  CHECK(MapContent(p) && !MapContent({.5,.08}) && !MapContent({.6,.92}));
  pointer.begin(p);
  pointer.move({.6,.7});
  pointer.move({.7,.8});
  pointer.end({.7,.8});
  CHECK(pointer.poll(true,event) && !event.down && !event.waypoint);
  CHECK(pointer.poll(true,event) && event.down && event.point.x==p.x);
  CHECK(pointer.poll(true,event) && event.down && event.point.x==.7);
  CHECK(pointer.poll(true,event) && !event.down && !event.waypoint);
  pointer.mark(p);
  CHECK(pointer.poll(true,event) && !event.down && !event.waypoint);
  CHECK(pointer.poll(true,event) && !event.down && event.waypoint);
  CHECK(pointer.poll(true,event) && !event.down && !event.waypoint);
  MapZoom zoom;
  CHECK(zoom.update(90,220)==0 && zoom.update(116,220)==1);
  CHECK(zoom.update(116,258)==-1 && zoom.update(64,258)==-2);
  pointer.zoom(p,-1);
  CHECK(pointer.poll(true,event) && !event.down && event.wheel==-1);
  CHECK(pointer.poll(true,event) && !event.wheel && !event.waypoint);
  {
    Handset h;
    Context c{Foot};
    c.frame=1;
    auto tick=[&](double now) {
      ++c.frame;
      h.observe(now,c);
      return h.sample(now,c);
    };
    CHECK(h.open(0,c));
    h.beginOpening();
    CHECK(h.sample(0,c)==Up && !h.press(Accept));
    CHECK(!h.open(.02,c));
    CHECK(tick(.08)==Count && tick(.16)==Count);
    for (int i=2;i<=13;++i) CHECK(tick(i*.1)==Count);
    CHECK(!h.active());
    c.phone=true;
    CHECK(tick(1.4)==Count && h.browsing());
    CHECK(h.press(Dial) && tick(1.42)==Up);
    CHECK(h.sample(1.54,c)==Up); // UIKit ticks alone do not finish a press
    CHECK(tick(1.55)==Count && h.idle());
    PhoneStroke swipe;
    swipe.step(2,-50,h);
    swipe.step(43,0,h);
    CHECK(swipe.moved && h.queue.size()==2 && h.press(Accept));
    CHECK(tick(1.60)==Down && tick(1.68)==Count);
    CHECK(tick(1.73)==Down && tick(1.80)==Count);
    CHECK(tick(1.85)==Accept && tick(1.92)==Count);
    CHECK(h.press(Accept) && h.press(Accept));
    CHECK(tick(1.97)==Accept && tick(2.04)==Count);
    CHECK(tick(2.09)==Accept && tick(2.16)==Count);
    PhoneStroke column;
    column.step(-27,2,h);
    CHECK(tick(2.21)==Left && tick(2.28)==Count);
    CHECK(h.press(Down) && h.press(Accept) && h.press(Cancel));
    CHECK(tick(2.33)==Cancel && tick(2.41)==Count && h.idle());
    CHECK(tick(2.56)==Count); // no blind automatic Back loop
    CHECK(h.press(Down) && h.press(Accept));
    c.phoneSignal=true;
    CHECK(tick(2.62)==Count && h.call() && h.idle());
    CHECK(!h.press(Up) && !h.press(Down) && !h.press(Dial));
    CHECK(h.press(Accept) && !h.press(Accept) && tick(2.66)==Accept);
    c.call=true;
    CHECK(tick(2.68)==Count && h.idle());
    CHECK(h.press(Down) && tick(2.75)==Down);
    c.phone=false;
    CHECK(tick(2.76)==Count && !h.active() && !h.press(Accept));
    c.call=c.phoneSignal=false;
    c.phone=true;
    CHECK(tick(2.82)==Count && h.press(Cancel));
    CHECK(h.sample(3.2,c)==Count && h.idle());
    CHECK(tick(3.21)==Count && h.browsing());
    for (auto l:{Menu,Scene}) {
      CHECK(h.press(Accept));
      c.layout=l;
      CHECK(tick(3.24)==Count && !h.active() && !h.open(3.24,c));
      c.layout=Foot;
      CHECK(tick(3.24)==Count && h.browsing());
    }
    c.hud=Disabled;
    CHECK(tick(3.32)==Count && !h.active());
    for (auto l:{Road,Bike,Boat,Vehicle}) CHECK(PhonePanel(l)==DrivingPhone);
    CHECK(PhonePanel(Pilot)==FlightPhone && PhonePanel(Passenger)==Phone);
    CHECK(PhoneControl(Gas,PhonePhase::Raising) && PhoneControl(Brake,PhonePhase::Conversation));
    CHECK(PhoneControl(SteerRight,PhonePhase::Signal) && !PhoneControl(Attack,PhonePhase::Browse));
    CHECK(!PhoneControl(Accept,PhonePhase::Raising) && PhoneControl(Accept,PhonePhase::Signal));
    CHECK(!PhoneControl(Dial,PhonePhase::Conversation) && PhoneControl(Dial,PhonePhase::Browse));
    CHECK(PhoneRepeat(Down,true)>PhoneRepeat(Down,false) && !PhoneRepeat(Accept,true));
    CHECK(ThumbDirection(8,0,Count)==Count && ThumbDirection(20,1,Count)==Right);
    CHECK(ThumbDirection(16,17,Right)==Right && ThumbDirection(1,22,Right)==Down);
    CHECK(ThumbDirection(2,-25,Down)==Up && ThumbDirection(0,0,Up)==Count);
    for (auto l:{Road,Bike,Boat,Vehicle}) {
      for (auto button:{SteerLeft,SteerRight,Gas,Brake}) {
        CHECK(TransferToPhone(l,DrivingPhone,button,false));
        CHECK(TransferToPhone(DrivingPhone,l,button,false));
      }
      CHECK(!TransferToPhone(l,DrivingPhone,DriveBy,false));
      CHECK(!TransferToPhone(l,DrivingPhone,Accept,false));
    }
    CHECK(TransferToPhone(Foot,Phone,Count,true));
    CHECK(TransferToPhone(Pilot,FlightPhone,Collective,false));
    CHECK(!TransferToPhone(Phone,Menu,Count,true));
    for (int fps:{15,30,60}) {
      Handset slow;
      Context sample{Road};
      sample.phone=true;
      sample.frame=1;
      slow.observe(0,sample);
      slow.press(Down); slow.press(Accept); slow.press(Accept);
      Action previous=Count;
      std::deque<Action> received;
      for (int i=0;i<120;++i) {
        const auto now=i/120.;
        sample.frame=1+i*fps/120;
        slow.observe(now,sample);
        const auto output=slow.sample(now,sample);
        if (output!=Count && output!=previous) {
          CHECK(previous==Count);
          received.push_back(output);
        }
        previous=output;
      }
      CHECK((received==std::deque<Action>{Down,Accept,Accept}));
    }
    CHECK(OnHandset(.9,.72) && !OnHandset(.55,.48));
    StationKeys radio;
    radio.push(Left); radio.push(Right);
    CHECK(radio.sample(0)==Left && radio.sample(.09)==Count && radio.sample(.16)==Right);
  }
  for (bool enabled : {false,true}) {
    Combat c;
    c.begin(0,Weapon::Melee,enabled,false);
    auto sample = [&](double t, bool held=false, bool target=true) {
      return c.sample(t,Weapon::Melee,enabled,false,held,target);
    };
    CHECK(sample(.01).aim && sample(.02).strike == Strike::None);
    CHECK(sample(.10).strike == Strike::Punch && !sample(.13).fire);
    CHECK(!sample(.36).aim && sample(.37).strike == Strike::None);
    c.begin(.4,Weapon::Melee,enabled,false);
    c.begin(.56,Weapon::Melee,enabled,true);
    CHECK(sample(.58).strike == Strike::Punch);
    CHECK(sample(.72).strike == Strike::None);
    CHECK(sample(.91).strike == Strike::Kick);
    CHECK(!sample(1.02).aim);
    c.begin(1.1,Weapon::Melee,enabled,false);
    CHECK(sample(1.22,true).strike == Strike::Punch);
    CHECK(sample(1.35,true).strike == Strike::None);
    CHECK(sample(1.62,true).strike == Strike::Punch);
    CHECK(!sample(1.73).aim);
    c.begin(1.75,Weapon::Melee,enabled,false,true);
    CHECK(sample(1.85).strike == Strike::Kick);
    CHECK(sample(1.86,true,false).strike==Strike::None);
    Combat stance;
    stance.latched=true;
    stance.begin(0,Weapon::Melee,enabled,true);
    CHECK(stance.sample(.12,Weapon::Melee,enabled,false,true,true).strike==Strike::Punch);
    CHECK(stance.sample(.50,Weapon::Melee,enabled,false,true,true,true).strike==Strike::None);
    CHECK(stance.sample(.52,Weapon::Melee,enabled,false,true,true).strike==Strike::None);
    CHECK(stance.sample(3,Weapon::Melee,enabled,false,false,true).aim);
    stance={};
    CHECK(!stance.sample(3.1,Weapon::Melee,enabled,false,true,false).aim);
    Combat unlocked;
    unlocked.begin(.1,Weapon::Melee,enabled,false);
    unlocked.begin(.23,Weapon::Melee,enabled,true);
    CHECK(unlocked.sample(.6,Weapon::Melee,enabled,false,false,false).strike == Strike::Punch);
    CHECK(unlocked.sample(.61,Weapon::Melee,enabled,false,false,false).fire == false);
    c.begin(2,Weapon::Gun,enabled,false);
    const auto first = c.sample(2.01,Weapon::Gun,enabled,false,false);
    CHECK(first.aim == enabled && first.fire == !enabled);
    CHECK(c.sample(2.13,Weapon::Gun,enabled,false,false).fire);
    CHECK(!c.sample(2.30,Weapon::Gun,enabled,false,false).aim);
    c.begin(2.4,Weapon::Gun,enabled,true);
    CHECK(c.sample(2.42,Weapon::Gun,enabled,true,false).fire);
    c.begin(2.48,Weapon::Gun,enabled,true);
    CHECK(!c.sample(2.50,Weapon::Gun,enabled,true,false).fire);
    CHECK(c.sample(2.56,Weapon::Gun,enabled,true,false).fire);
    for (auto kind : {Weapon::Object,Weapon::Thrown}) {
      Combat throwing;
      throwing.begin(0,kind,enabled,false);
      auto at=[&](double t,bool held=false) {return throwing.sample(t,kind,enabled,false,held);};
      CHECK(at(.02).aim && !at(.13).fire && at(.19).fire);
      CHECK(at(.55,true).fire && !at(.6).fire && at(.7).aim && !at(.8).aim);
    }
    c.begin(3,Weapon::Other,enabled,false);
    auto other = c.sample(3.01,Weapon::Other,enabled,false,true);
    CHECK(other.fire && !other.aim && other.strike == Strike::None);
    c = {};
    CHECK(!c.sample(3.02,Weapon::Gun,enabled,false,true).fire);
    c.latched = true;
    CHECK(c.sample(4,Weapon::Gun,enabled,false,false).aim);
  }
  CHECK(EpisodeFlags(0,true,false)==0 && EpisodeFlags(1,true,false)==Lost);
  CHECK(EpisodeFlags(2,true,false)==Ballad && !EpisodeFlags(2,false,false));
  CHECK(!EpisodeFlags(2,true,true) && !EpisodeFlags(42,true,false));
  for (int i=0;i<LayoutCount;i++)
    for (auto b:Buttons(Layout(i))) if (EpisodeButton(b.action)) {
      CHECK(!Visible(Layout(i),b.action,true,true,false,false,false,CanAct));
      CHECK(!Visible(Layout(i),b.action,true,true,false,false,false,CanAct|Ballad|Lost|Disabled));
    }
  const uint32_t tony=Ballad|CanAct, johnny=Lost|CanAct;
  CHECK(ShowSpecial(Bike,BatLeft,johnny,true,false));
  CHECK(ShowSpecial(Bike,BatRight,johnny|SpecialRide,false,false));
  CHECK(!ShowSpecial(Bike,BatLeft,tony,true,false));
  CHECK(!ShowSpecial(Road,BatLeft,johnny,true,false));
  CHECK(!ShowSpecial(Bike,BatLeft,johnny,false,false));
  CHECK(EpisodeKey(BatLeft)==Jump && EpisodeKey(BatRight)==Cancel && EpisodeKey(Nitro)==Cancel);
  CHECK(ShowSpecial(Road,Nitro,tony,true,false) && !ShowSpecial(Bike,Nitro,tony,true,false));
  CHECK(!ShowSpecial(Road,Nitro,tony|SpecialRide,true,false));
  CHECK(ShowSpecial(Road,Cannon,tony|SpecialRide,false,false) && EpisodeKey(Cannon)==Prev);
  CHECK(!Visible(Road,DriveBy,true,true,false,false,false,tony|SpecialRide));
  CHECK(!ShowSpecial(Passenger,Cannon,tony|SpecialRide,true,false));
  for (auto l:{Foot,Boat,Bike,Passenger,Road}) {
    CHECK(ShowSpecial(l,Detonate,tony|Sticky,false,false));
    CHECK(ShowSpecial(l,Detonate,tony,true,false) && EpisodeKey(Detonate)==Down);
    CHECK(!ShowSpecial(l,Detonate,johnny,true,false));
    CHECK(!ShowSpecial(l,Detonate,tony,false,false));
  }
  CHECK(!ShowSpecial(Phone,Detonate,tony|Sticky,true,false));
  CHECK(!ShowSpecial(Foot,Detonate,tony|Sticky,true,true));
  CHECK(HoldTime(CutAway)==.60 && HoldTime(Use)==.45);
  CHECK(!SpecialSlot(Bike,Nitro) && !SpecialSlot(Road,BatRight));
  CHECK(BatCue(u"~INPUT_VEH_HEADLIGHT~ ~INPUT_VEH_CIN_CAM~"));
  CHECK(!BatCue(u"~INPUT_VEH_CIN_CAM~"));
  CHECK(MiniButton(ActivityType::Hockey,Camera));
  CHECK(EpisodePrompt(ActivityType::Generic,u"~a~ ~INPUT_FRONTEND_X~ ~INPUT_FRONTEND_CANCEL~")==ActivityType::Cards);
  CHECK(EpisodePrompt(ActivityType::Generic,u"~PAD_LSTICK_ALL~ ~PAD_RSTICK_DOWN~ ~PAD_RSTICK_UP~")==ActivityType::Golf);
  CHECK(EpisodePrompt(ActivityType::Wrestling,u"~PAD_A~ ~PAD_X~ ~PAD_B~ ~PAD_Y~")==ActivityType::Wrestling);
  CHECK(EpisodeKey(Deploy)==Accept && EpisodeKey(CutAway)==Use && EpisodeKey(AirCamera)==Cancel);
  CHECK(Brakes(true,false,false).left && !Brakes(true,false,false).right);
  CHECK(!Brakes(false,true,false).left && Brakes(false,true,false).right);
  CHECK(Brakes(false,false,true).left && Brakes(false,false,true).right);
  CHECK(!Brakes(false,false,false).left && !Brakes(false,false,false).right);
  CHECK(StickStart(Parachute,.29,.52) && !StickStart(Parachute,.67,.6));
  CHECK(ChuteCue(u"~PAD_LSTICK_ALL~ ~INPUT_SPRINT~ ~INPUT_MELEE_ATTACK1~"));
  CHECK(!ChuteCue(u"~PAD_LSTICK_ALL~ ~INPUT_SPRINT~"));
  JumpState jump;
  CHECK(!jump.sample(false,true,92,false));
  CHECK(!jump.sample(true,false,100,false));
  CHECK(!jump.sample(true,true,1.8f,false));
  CHECK(jump.sample(false,true,90,false));
  for (int i=0;i<100;++i) CHECK(jump.sample(false,false,40,false));
  CHECK(!jump.sample(false,false,1,false));
  CHECK(!jump.sample(false,true,20,false));
  CHECK(jump.sample(false,false,30,true));
  CHECK(!jump.sample(true,true,NAN,true));
  CHECK(ScriptPanel(tony,ActivityType::Golf)==EpisodeActivity);
  CHECK(ScriptPanel(johnny,ActivityType::Pool)==Activity);
  CHECK(ScriptPanel(0,ActivityType::Generic)==Activity);
  CHECK(StickStart(EpisodeActivity,.42,.3) && !StickStart(EpisodeActivity,.6,.8));
  CHECK(ScriptActivity("dancing")==ActivityType::Dancing);
  CHECK(ScriptActivity("golf")==ActivityType::Golf);
  CHECK(ScriptActivity("hi_lo")==ActivityType::Cards);
  CHECK(ScriptActivity("champagne")==ActivityType::Champagne);
  CHECK(ActivityStick(ActivityType::Golf,60,50,70).x==0);
  CHECK(ActivityStick(ActivityType::Golf,60,50,70).y>.9);
  CHECK(ActivityStick(ActivityType::Golf,60,-50,70).y<-.9);
  for (auto a:{Accept,Jump,Use,Cancel,Gas,Brake,Prev}) CHECK(MiniButton(ActivityType::Dancing,a));
  CHECK(!MiniButton(ActivityType::Cards,Gas) && MiniButton(ActivityType::Cards,Jump));
  CHECK(ScriptActivity("pool_game")==ActivityType::Pool);
  CHECK(ScriptActivity("tenpinbowl")==ActivityType::Bowling);
  CHECK(ScriptActivity("unknown")==ActivityType::Generic);
  CHECK(ActivityStick(ActivityType::Wrestling,60,55,73).y==0);
  CHECK(ActivityStick(ActivityType::Bowling,0,32,73).y>ActivityStick(ActivityType::Pool,0,32,73).y);
  CHECK(WeaponHit(.92,.11) && !WeaponHit(.5,.11));
  CHECK(Pedal::inside(56,48,true) && !Pedal::inside(56,48,false));
  CHECK(!Visible(Foot,Attack,true,true,true,false,false,Disabled));
  CHECK(!Visible(Pilot,AuxFire,true,false,false,false,false,ArmedPilot));
  CHECK(Visible(Pilot,AuxFire,false,false,false,false,false,ArmedPilot|Secondary));
  CHECK(!Visible(Pilot,TrackAim,true,false,false,false,false,NoAssist|ArmedPilot));
  CHECK(!Visible(Boat,TrackAim,true,false,false,false,false,ThrowReady));
  CHECK(Visible(Boat,DriveBy,false,false,false,false,false,ThrowReady));
  CHECK(VehicleRole(ModelHash("taxi"),false,false,false,false)==Transit);
  CHECK(VehicleRole(ModelHash("taxi"),true,false,false,false)==Road);
  CHECK(VehicleRole(ModelHash("dinghy"),true,false,false,false)==Boat);
  CHECK(VehicleRole(0,true,true,false,false)==Pilot);
  CHECK(VehicleRole(0,true,false,true,false)==Bike);
  CHECK(VehicleRole(0,false,true,false,false)==Passenger);
  CHECK(VehicleRole(0,false,false,false,true)==Transit);
  CHECK(GuardExit(Pilot,0) && GuardExit(Road,Fast) && !GuardExit(Road,0));
  CHECK(PhoneDriving(Bike) && PhoneDriving(Boat) && !PhoneDriving(Passenger));
  CHECK(KeepPedal(Gas) && !KeepPedal(DriveBy) && !KeepPedal(Use));
  CHECK(PlayMode(Context{Pilot},false)==Vehicle && PlayMode(Context{Swim},false)==Foot);
  CHECK(!Visible(Pilot,FlightFire,true,false,false,false,false,0));
  CHECK(Visible(Pilot,FlightFire,false,false,false,false,false,ArmedPilot));
  CHECK(Visible(Foot,ScopeZoom,false,true,true,false,false,Scope|CanAct));
  CHECK(Visible(DrivingPhone,Gas,false,false,false,false));
  CHECK(!Visible(DrivingPhone,DriveBy,false,false,false,false));
  CHECK(Hints(u"~PAD_A~ ~PAD_RB~")== (PromptA|PromptRB));
  for (auto mode:{Road,Bike,Boat,Passenger}) {
    CHECK(Visible(mode,TrackAim,false,true,false,false,false,GunReady));
    CHECK(!Visible(mode,TrackAim,true,true,false,false,false,GunReady|NoAssist));
    CHECK(!Visible(mode,DriveByRight,false,true,false,false,false,GunReady));
    CHECK(Visible(mode,DriveByRight,false,true,false,false,false,GunReady|SecondFire));
    CHECK(WeaponAction(mode,CanAct|CarWeapons)==VehicleWeapon);
    CHECK(WeaponAction(mode,CarWeapons)==Count);
    CHECK(Visible(mode,DriveBy,false,true,false,false,false,GunReady));
  }
  FlightAxes f;
  f.move(.4,-1); CHECK(f.yaw==1 && f.lift==1);
  f.move(.29,.01); CHECK(f.yaw==1 && f.lift==0);
  f.move(.1,1); CHECK(f.yaw==0 && f.lift==-1);
  Pedal pedal;
  Action key=Gas;
  pedal.move(key,DriveBy,true,true); CHECK(!pedal.sample(true));
  pedal.move(key,Gas,true,true);
  pedal.move(key,DriveBy,true,true); CHECK(key==Gas && pedal.sample(true));
  CHECK(!pedal.sample(false) && !pedal.sample(true));
  pedal.move(key,Gas,true,true);
  pedal.move(key,Brake,true,true); CHECK(key==Brake && !pedal.sample(true));
  pedal.move(key,DriveBy,true,true); CHECK(!pedal.sample(true));
  {
    const TargetState enemy{256,true},civilian{512},picked{512,false,true};
    auto hidden=enemy;
    hidden.blocked=true;
    Burst burst;
    CHECK(burst.allow(0,true,enemy));
    CHECK(!burst.allow(.05,true,hidden) && !burst.allow(1,true,hidden));
    CHECK(burst.allow(1.5,true,enemy));
    CHECK(!burst.allow(2,true,{}));
    CHECK(!burst.allow(2.1,true,civilian) && !burst.allow(2.2,true,enemy));
    CHECK(std::abs(burst.linger-2.7)<.001);
    CHECK(!burst.allow(3,false,{}));
    CHECK(burst.allow(3.1,true,civilian));
    CHECK(burst.allow(3.2,true,enemy) && burst.allow(3.3,true,civilian));
    burst={};
    CHECK(burst.allow(4,true,enemy));
    CHECK(burst.allow(4.2,true,picked) && burst.allow(4.3,true,civilian));
    burst={};
    CHECK(burst.allow(5,true,enemy) && !burst.allow(5.1,true,civilian));
    SoftPull pull;
    CHECK(!pull.sample(0,{},{.03,0},1.5,enemy,false).x);
    CHECK(pull.sample(.16,{},{.03,0},1.5,enemy,false).x>0);
    CHECK(!pull.sample(.17,{},{.03,0},1.5,enemy,true).x);
    const auto slow=pull.sample(.18,{-.6,0},{.03,0},1.5,enemy,false);
    CHECK(slow.x>-.6 && slow.x<0);
    CHECK(!pull.sample(.25,{},{.03,0},1.5,enemy,false).x);
    CHECK(pull.sample(.5,{1,0},{.03,0},1.5,enemy,false).x==1);
    CHECK(!pull.sample(.6,{},{.03,0},1.5,enemy,false).x);
    CHECK(!pull.sample(1,{},{.08,0},1.5,enemy,false).x);
    CHECK(!pull.sample(1.1,{},{.03,0},1.5,hidden,false).x);
  }
  Chase lock;
  lock.issue(AimOrder{AimOrder::Fire});
  auto automatic=lock.read();
  lock.endFire();
  lock.finish(automatic,Guide{true});
  CHECK(!lock.guide().active && lock.read().kind==AimOrder::Idle);
  lock.issue(AimOrder{AimOrder::Tap});
  lock.endFire();
  CHECK(lock.read().kind==AimOrder::Tap);
  auto last=lock.read();
  lock.issue();
  lock.finish(last,Guide{true});
  CHECK(!lock.guide().active && lock.read().kind==AimOrder::Idle);
  lock.issue(AimOrder{AimOrder::Sector});
  lock.finish(lock.read(),Guide{true,false});
  CHECK(lock.read().turningFrames==1 && !lock.read().acquired);
  lock.finish(lock.read(),Guide{true,true});
  CHECK(lock.read().acquired && lock.read().turningFrames==0);
  CHECK(!AimAligned(.035f,0,true,true));
  CHECK(Correction(.01,.02,.7)==0 && Correction(-2,.02,.7)==-.7);
  for (auto [w,h] : {std::pair{1158.,756.}, {1127.,710.}, {1014.,720.}, {1356.,970.}, {970.,670.}, {795.,361.}}) {
    for (int index=0;index<LayoutCount;++index) {
      const auto l=Layout(index);
      bool seen[Count] = {};
      for (auto b : Buttons(l)) {
        auto p = Place(l,b,w,h);
        if (PhoneView(l) && b.action!=Pause)
          CHECK(p.x+p.radius<=.785*w);
        CHECK(p.radius >= 22 && p.x >= p.radius && p.y >= p.radius);
        CHECK(p.x+p.radius <= w && p.y+p.radius <= h);
        CHECK(!seen[b.action]);
        seen[b.action] = true;
        for (auto other : Buttons(l)) {
          if (other.action <= b.action) continue;
          auto q = Place(l,other,w,h);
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
