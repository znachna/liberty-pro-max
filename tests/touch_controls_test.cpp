#include "touch_controls.h"
#include "touch_actions.h"
#include "touch_help.h"
#include "touch_layout.h"
#include "touch_desktop.h"
#include "touch_trainer.h"
#include "touch_world.h"
#include "touch_hud.h"
#include <cstdio>

using namespace touch;
static int errors;
#define CHECK(expr) do { if (!(expr)) { ++errors; std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); } } while (0)

static void CheckPanels() {
  for (auto [w,h] : {std::pair{1158.,756.}, {970.,670.}, {795.,361.}}) {
    for (auto l : {Phone,DrivingPhone,FlightPhone}) for (auto b:Buttons(l)) {
      auto p=Place(l,b,w,h), old=Place(l,b,w,h,false);
      if (l==Phone && b.action!=Pause) {
        CHECK(p.x==old.x && p.radius==old.radius && p.y>old.y+.10*h);
        CHECK(p.y+p.radius<=h-11);
        CHECK(std::abs(old.y-(.64*h+b.y*std::max(49.,168.*std::min(w/2732.,h/2048.))))<.001);
      } else CHECK(p.x==old.x && p.y==old.y);
    }
  }
  auto at=[](const Panel& p,Action a){
    for (auto b:Buttons(p.layout)) if (b.action==a) return p.resolve(b);
    return ResolvedButton{{},false,false};
  };
  auto shows=[&](const Panel& p,Action a){return at(p,a).visible;};
  auto icon=[&](const Panel& p,Action a){return std::string_view(at(p,a).button.symbol);};
  {
    Panel p{Foot,Weapon::Gun,CanAct,2,{}};
    p.nearby=true;
    for (auto [role,name]:{std::pair{Road,"car.side.fill"},{Bike,"motorcycle.fill"},
                          {Boat,"sailboat.fill"},{Pilot,"ride.helicopter"}}) {
      p.state.boarding=role;
      CHECK(shows(p,Use) && icon(p,Use)==name);
    }
    p.state.boarding=Road;
    p.hud|=Taxi;
    CHECK(icon(p,Use)=="car.side.arrowtriangle.up.fill");
    p.save=true;
    CHECK(icon(p,Use)!="ride.helicopter");
    const auto jump=From(foot,Jump),run=From(foot,Sprint);
    CHECK(jump.x<run.x && jump.y==run.y);
    CHECK(Pan(.4,0,.016,756,false,false,0,true).x>Pan(.4,0,.016,756,false,false).x);
    CHECK(Pan(.4,0,.016,756,true,false,0,true).x==Pan(.4,0,.016,756,true,false).x);
    for (Layout l:{Road,Bike,Boat}) {
      Panel drive{l,Weapon::Gun,CanAct|GunReady,2,{}};
      CHECK(shows(drive,DriveBy) && !shows(drive,TrackAim));
      drive.state.shooting=true;
      CHECK(shows(drive,TrackAim));
      drive.hud|=NoAssist;
      CHECK(!shows(drive,TrackAim));
    }
    for (auto a:{SteerLeft,SteerRight,Gas,Brake}) {
      auto b=From(boat,a),r=From(vehicle,a);
      CHECK(b.action==a && b.x==r.x && b.y==r.y);
    }
  }
  RememberCue(0x09CB8B22,u"Stand ~PAD_LT~");
  RememberCue(0xEEE71485,u"Stand ~INPUT_PICKUP~");
  CHECK(HelpCue(u"Stand ~PAD_LT~")==Cue::StandLT);
  CHECK(HelpCue(u"Stand ~INPUT_PICKUP~")==Cue::StandLB);
  CHECK(!StandCue(HelpCue(u"Other ~INPUT_PICKUP~")));
  for (auto l:{Foot,Scene,Activity,EpisodeActivity}) for (auto cue:{Cue::StandLB,Cue::StandLT}) {
    const Action action=StandSlot(l,cue);
    Panel p{l,Weapon::Gun,0,0,{}};
    p.state.cue=cue;
    for (bool more:{false,true}) {
      p.expanded=more;
      CHECK(shows(p,action) && icon(p,action)=="stand.up");
      CHECK(std::string_view(at(p,action).button.pad).empty());
    }
    CHECK(ChangedOwner(l,action,{},p.state,0,0));
    CHECK(ChangedOwner(l,action,p.state,{},0,0));
    p.raw=true;
    CHECK(icon(p,action)!="stand.up");
    p.raw=false; p.hud=Disabled;
    CHECK(!shows(p,action));
    StandPress press;
    Context chair{l}; chair.frame=10; chair.cue=cue;
    CHECK(!press.press(l,Attack,cue,chair));
    CHECK(press.press(l,action,cue,chair) && !press.press(l,action,cue,chair));
    CHECK(press.sample(l,chair,true)==cue && press.sample(l,chair,true)==cue);
    ++chair.frame;
    CHECK(press.sample(l,chair,true)==Cue::None);
    CHECK(press.press(l,action,cue,chair));
    CHECK(press.sample(l,chair,false)==Cue::None);
    CHECK(press.press(l,action,cue,chair));
    chair.cue=Cue::None;
    CHECK(press.sample(l,chair,true)==Cue::None && !press.press(l,action,cue,chair));
    chair.cue=cue; chair.phone=true;
    CHECK(!press.press(l,action,cue,chair));
  }
  for (auto l:{Menu,Phone,Road,Transit,Swim,Parachute}) CHECK(StandSlot(l,Cue::StandLB)==Count);
  Context c{};
  c.layout=Transit; c.vehicle=11; c.taxiRide=true; c.hud=CanAct;
  CabPassenger detect;
  uint32_t seatFlags=CanAct|GunReady|ThrowReady;
  auto special=c;
  special.layout=Passenger; special.taxiRide=false;
  const auto address=u"~PAD_LSTICK_UPDOWN~ ~INPUT_FRONTEND_ACCEPT~ ~INPUT_VEH_EXIT~";
  detect.update(special,seatFlags,u"~PAD_X~");
  CHECK(!special.taxiRide && special.layout==Passenger);
  detect.update(special,seatFlags,address);
  CHECK(special.taxiRide && special.layout==Transit && special.cab.choosing);
  CHECK(!(seatFlags&(GunReady|ThrowReady)));
  special.layout=Passenger; special.taxiRide=false;
  detect.update(special,seatFlags,u"");
  CHECK(special.taxiRide && !special.cab.known);
  special.vehicle++; special.layout=Passenger; special.taxiRide=false;
  detect.update(special,seatFlags,u"");
  CHECK(!special.taxiRide);
  for (auto l:{Transit, Road, Bike, Pilot, Foot}) {
    special.layout=l;
    detect.update(special,seatFlags,address);
    CHECK(special.layout==l && !special.taxiRide);
  }
  TaxiSpeed trip;
  trip.observe(c);
  CHECK(!trip.panel(c).known);
  c.cab={.choosing=true,.known=true};
  trip.observe(c);
  CHECK(!trip.take(c));
  c.cab={}; c.hud|=Fast;
  trip.observe(c);
  auto moving=trip.panel(c);
  CHECK(moving.known && moving.skip && moving.hurry && !moving.choosing);
  c.hud=CanAct; trip.observe(c);
  CHECK(trip.panel(c)==moving);
  CHECK(trip.take(c) && !trip.take(c));
  c.cab={.choosing=true,.cancel=true,.known=true};
  trip.observe(c);
  CHECK(trip.panel(c).cancel && !trip.panel(c).skip);
  c.cab={}; c.vehicle=12;
  trip.observe(c);
  CHECK(!trip.panel(c).known);
  c.cab={.skip=true,.known=true}; trip.observe(c);
  c.cab={}; c.hud|=Fast; trip.observe(c);
  CHECK(trip.panel(c).skip && !trip.panel(c).hurry);
  CHECK(!trip.take(c));
  CHECK(WeaponAction(Transit,CanAct|CarWeapons)==Count);
  CHECK(ChangedOwner(Transit,Accept,{.taxi=true,.cab={.choosing=true,.known=true}},
                     {.taxi=true,.cab=moving},0,Fast));
  CHECK(!ChangedOwner(Transit,LookBack,{.taxi=true},{.taxi=true,.cab=moving},0,Fast));
  for (bool expanded:{false,true}) {
    Panel cab{Transit,Weapon::Other,CanAct,0,{.taxi=true,.cab=moving}};
    cab.expanded=expanded;
    for (auto a:{LookBack,Camera,Hurry,Accept,Up,Down}) CHECK(shows(cab,a));
    CHECK(!shows(cab,Cancel));
    cab.canHurry=false;
    CHECK(!shows(cab,Hurry) && shows(cab,Accept));
    cab.state.taxi=false;
    CHECK(!shows(cab,LookBack) && !shows(cab,Hurry) && shows(cab,Up));
    Panel p{Road,Weapon::Gun,CanAct|CopCar|PromptLB|GunReady|SecondFire,0,{}};
    p.expanded=expanded;
    CHECK(shows(p,DriveByRight) && icon(p,DriveBy)!="desktopcomputer");
    p.state.computer=true;
    CHECK(shows(p,DriveBy) && icon(p,DriveBy)=="desktopcomputer");
    CHECK(!shows(p,DriveByRight) && !shows(p,TrackAim));
    CHECK(ChangedOwner(Road,DriveBy,{},p.state,p.hud,p.hud));
    CHECK(!ChangedOwner(Road,Gas,{},p.state,p.hud,p.hud));
    p.state.computer=false; p.state.hose=true;
    CHECK(icon(p,DriveBy)=="drop.fill" && !shows(p,DriveByRight));
    Panel air{Parachute,Weapon::Other,Ballad,0,{}};
    air.expanded=expanded;
    CHECK(shows(air,Deploy) && shows(air,Flare));
    air.state.falling=true;
    CHECK(shows(air,Deploy) && shows(air,AirCamera));
    for (auto a:{AirLeft,AirRight,Flare,CutAway,Prev,Next}) CHECK(!shows(air,a));
    air.state={.canopy=true};
    CHECK(!shows(air,Deploy) && shows(air,CutAway) && shows(air,Flare));
    CHECK(ChangedOwner(Parachute,Deploy,{.falling=true},air.state,Ballad,Ballad));
    air.manualAir=true;
    CHECK(shows(air,Deploy) && shows(air,Flare));
  }
  RememberCue(0x12AB08C4,u"Test ~INPUT_VEH_CIN_CAM~");
  CHECK(HelpCue(u"Test ~INPUT_VEH_CIN_CAM~")==Cue::Nitro);
  CHECK(HelpCue(u"Other ~INPUT_VEH_CIN_CAM~")==Cue::None);
  Panel tony{Road,Weapon::Gun,Ballad|CanAct,0,{}};
  CHECK(icon(tony,FocusView)=="film");
  tony.state.cue=Cue::Nitro;
  CHECK(icon(tony,FocusView)=="flame.fill");
  tony.expanded=true;
  CHECK(icon(tony,Nitro)=="flame.fill");
  tony.state.cue=Cue::Focus;
  CHECK(icon(tony,Nitro)=="viewfinder");
  Panel game{Activity,Weapon::Other,0,0,{},ActivityType::Pool};
  CHECK(shows(game,Camera) && icon(game,Jump)=="scope");
  game.activity=ActivityType::Bowling;
  CHECK(icon(game,Use)=="list.number");
  game.activity=ActivityType::Darts;
  CHECK(icon(game,Gas)=="scope" && icon(game,Accept)=="target");
  game.state.cue=Cue::DartAim;
  CHECK(icon(game,Accept)=="viewfinder");
  game.raw=true;
  CHECK(icon(game,Gas)!="scope");
  CHECK(!Visible(Foot,Pause,false,false,false,false,false,Disabled));
  CHECK(FreeFallCue(u"~PAD_LSTICK_ALL~ ~INPUT_MOUSE_LMB~ ~INPUT_NEXT_CAMERA~"));
  CHECK(CanopyCue(u"~PAD_LSTICK_ALL~ ~INPUT_AIM~ ~INPUT_ATTACK~ ~INPUT_ENTER~"));
}
static void CheckCafePointer() {
  MenuPointer mouse;
  DesktopGesture g;
  MenuPointer::Event e{};
  Point cursor{};
  for (auto [w,h]:{std::pair{2316,1512},{1544,1008},{1024,768},{2560,1080}}) {
    const float scale=std::min(1.f,16.f*h/(9.f*w));
    int oldX=w/2,oldY=h/2;
    for (double x:{.95,.05,.5,.94,.02}) {
      const Point p{x,1-x}, pos{x*1158,(1-x)*756};
      g.begin(1,pos,p,1,mouse);
      CHECK(!g.end(1,pos,p,1.07,mouse));
      for (int i=0;i<5;++i) {
        CHECK(mouse.poll(true,e,true) && e.down==(i==1) && !e.wheel);
        CHECK(mouse.position(cursor,true)==(i<3));
        CHECK(mouse.position(cursor) && cursor.x==p.x && cursor.y==p.y);
        const auto px=PointerPixels::from(e.point,w,h,oldX,oldY,true);
        CHECK(px.dx==0 && px.dy==0);
        CHECK(std::abs(px.x-p.x*w)<=.51 && std::abs(px.y-p.y*h)<=.51);
        const auto map=PointerPixels::from(e.point,w,h,oldX,oldY,false);
        CHECK(map.dx==px.x-oldX && map.dy==px.y-oldY);
        const auto script=WebPoint::script(cursor,scale);
        const auto link=script.screen(scale);
        const double edge=(1.-scale)*.5;
        CHECK(script.x>=0 && script.x<=1 && std::abs(link.y-p.y)<1e-6);
        CHECK(std::abs(link.x-std::clamp(x,edge,1.-edge))<1e-6);
        oldX=px.x; oldY=px.y;
      }
    }
  }
  // A long scroll can still have several wheel pulses queued when the
  // next link is touched. Never warp back to the old scroll anchor.
  mouse.zoom({.03,.9},3);
  CHECK(mouse.poll(true,e,true) && e.wheel==1);
  g.begin(1,{900,40},{.87,.04},2,mouse);
  CHECK(mouse.poll(true,e,true) && !e.wheel && !e.down && e.point.x==.87);
  g.tick(2.31,mouse);
  CHECK(mouse.poll(true,e,true) && !e.down);
  CHECK(mouse.poll(true,e,true) && e.down);
  g.move(1,{20,700},{.01,.96},2.4,mouse);
  CHECK(mouse.poll(true,e,true) && e.down && e.point.x==.01 && e.point.y==.96);
  CHECK(mouse.position(cursor,true) && cursor.x==.01);
  CHECK(!g.end(1,{20,700},{.01,.96},2.5,mouse));
  mouse.cancel(true);
  CHECK(!mouse.position(cursor,true) && mouse.position(cursor));
  CHECK(!mouse.poll(false,e,true) && !mouse.position(cursor));
  for (double x:{.2,.8}) {
    mouse.hover({x,.5});
    mouse.begin({x,.5});
    mouse.end({x,.5});
  }
  for (double x:{.2,.8}) for (int i=0;i<3;++i)
    CHECK(mouse.poll(true,e,true) && e.point.x==x && e.down==(i==1));
}

static void CheckHelp() {
  PadMap map;
  HelpLayout walk{Foot,Cue::None,CanAct,false,false,false,map};
  for (auto a:{Jump,Sprint,Use,Aim,Pickup,Cover,Attack}) walk.visible[a]=true;
  HelpFeed feed;
  Context c;
  const auto* text=u"Press ~PAD_A~ or ~INPUT_JUMP~";
  feed.sample(c,text,.3f,false);
  CHECK(c.help && !c.helpReplaced);
  auto runs=FormatHelp(*c.help,walk);
  CHECK(runs.size()==4 && runs[1].icon==Sprint && runs[3].icon==Jump);
  const auto first=c.help;
  preparedHelp=first->serial;
  feed.sample(c,text,.3f,false);
  CHECK(c.helpReplaced && first==c.help);
  feed.sample(c,u"",.3f,false);
  CHECK(!c.helpReplaced && !c.help);
  feed.sample(c,text,.3f,false);
  CHECK(!c.helpReplaced && c.help->serial!=first->serial);
  preparedHelp=0;
  walk.visible[Jump]=false;
  CHECK(FormatHelp(*c.help,walk).empty());
  walk.visible[Jump]=true;
  std::swap(map.order[0],map.order[2]);
  CHECK(walk.resolve(u"PAD_A").first==Jump);
  CHECK(walk.resolve(u"INPUT_SPRINT").first==Sprint);
  map={};
  walk.visible[Accept]=true;
  CHECK(walk.resolve(u"PAD_A").first==Count);
  walk.visible[Accept]=false;
  walk.cue=Cue::StandLT;
  CHECK(walk.resolve(u"PAD_LT").first==Pickup);
  walk.cue=Cue::StandLB;
  walk.mode=Scene;
  walk.visible[Skip]=true;
  CHECK(walk.resolve(u"INPUT_PICKUP").first==Skip);
  walk.mode=Foot;
  walk.cue=Cue::None;
  walk.hud|=InCover;
  CHECK(walk.resolve(u"INPUT_COVER").first==Sprint);
  CHECK(walk.resolve(u"INPUT_SPRINT").first==Count);
  CHECK(walk.resolve(u"PAD_RB").first==Count); // stale overlapping slots
  walk.visible[Cover]=false;
  CHECK(walk.resolve(u"PAD_RB").first==Sprint);
  for (auto s:{u"~PAD_A~ ~unknown~",u"~INPUT_ATTACK~ ~a~",u"~PAD_A~ ~broken",
              u"~PAD_A~ ~PAD_SIXAXIS_PITCH~",u"Just text."})
    CHECK(FormatHelp({s,1,.3f,false},walk).empty());
  runs=FormatHelp({u"~y~¥À¼¯É~s~~n~~INPUT_PICKUP~",1,.3f,true},walk);
  CHECK(runs.size()==3 && runs[0].text==u"Чтобы" && runs[0].color==u'y' &&
        runs[1].text==u"\n" && runs[2].icon==Pickup);
  HelpLayout taxi{Transit,Cue::None,0,true,false,false,map};
  for (auto a:{Use,Up,Down,Accept,Hurry}) taxi.visible[a]=true;
  HelpMessage ride{u"Press ~INPUT_VEH_EXIT~ to exit.~n~Press ~INPUT_FRONTEND_ACCEPT~ to skip at extra cost.~n~Press ~PAD_X~ to hurry.~n~Use ~PAD_LSTICK_UPDOWN~ to change your destination.",1,.3f,false};
  runs=FormatHelp(ride,taxi);
  std::vector<Action> icons;
  for (auto& run:runs) if (run.icon!=Count) icons.push_back(run.icon);
  CHECK((icons==std::vector<Action>{Use,Accept,Hurry,Up,Down}));
  taxi.visible[Hurry]=false;
  CHECK(FormatHelp(ride,taxi).empty());
  HelpLayout phone{Phone,Cue::None,0,false,true,false,map};
  phone.visible[Photo]=true;
  CHECK(phone.resolve(u"INPUT_PHONE_ACCEPT").first==Photo);
  HelpLayout air{Parachute,Cue::None,0,false,false,false,map};
  air.visible[Deploy]=true;
  CHECK(air.resolve(u"PAD_A").first==Deploy);
}

static void CheckStandardTouch() {
  PadMap map;
  auto hints=[&](const Panel& p) {
    HelpLayout h{p.layout,p.state.cue,p.hud,p.state.taxi,p.state.photo,p.state.optic,map};
    h.activity=p.activity;
    h.melee=p.weapon==Weapon::Melee && p.aiming && p.canKick;
    h.conversation=p.phase==PhonePhase::Conversation;
    for (auto b:Buttons(p.layout)) h.visible[b.action]=p.resolve(b).visible;
    return h;
  };
  for (auto l:{Phone,DrivingPhone,FlightPhone}) {
    Panel p{l,Weapon::Other,CanAct,0,{}};
    auto h=hints(p);
    CHECK(h.resolve(u"INPUT_PHONE_PUT_AWAY").first==Close && EpisodeKey(Close)==Down);
    CHECK(h.resolve(u"INPUT_PHONE_CANCEL").first==Cancel && PadSlot(Cancel)==1);
    auto menu=FormatHelp({u"~INPUT_PHONE_TAKE_OUT~~INPUT_PHONE_PUT_AWAY~"},h);
    CHECK(menu.size()==2 && menu[0].icon==Up && menu[1].icon==Down);
    p.state.photo=true;
    CHECK(hints(p).visible[Close] && hints(p).visible[Photo]);
    CHECK(!FormatHelp({u"~PAD_LSTICK_ALL~ ~PAD_RSTICK_UPDOWN~ ~INPUT_PHONE_ACCEPT~"},hints(p)).empty());
    p.state.photo=false;
    p.phase=PhonePhase::Signal;
    CHECK(!hints(p).visible[Close]);
    p.phase=PhonePhase::Conversation;
    CHECK(hints(p).resolve(u"INPUT_PHONE_PUT_AWAY").first==Down);
  }
  Handset phone;
  Context c{Foot}; c.phone=true;
  auto tick=[&](double now){ ++c.frame; phone.observe(now,c); return phone.sample(now,c); };
  tick(1);
  CHECK(phone.press(Accept) && phone.press(Close) && !phone.press(Cancel));
  for (int i=0;i<9;++i) CHECK(tick(1.05+i*.1)==Close);
  CHECK(tick(1.95)==Count && phone.idle());
  CHECK(phone.press(Close) && tick(2.1)==Close);
  c.phone=false;
  CHECK(tick(2.2)==Count && phone.idle() && !phone.press(Close));
  std::swap(map.order[10],map.order[11]);
  CHECK(KeptPadSlots(map,0,true,false)==(1u<<10));
  CHECK(PhonePedals(map,.3,.8)[10]==.8 && PhonePedals(map,.3,.8)[11]==.3);
  std::swap(map.order[1],map.order[11]);
  CHECK(KeptPadSlots(map,0,true,false)==2 && PhonePedals(map,0,1)[1]==1);
  map={};
  Panel p{Passenger,Weapon::Gun,CanAct|GunReady|SecondFire,0,{}};
  auto passenger=hints(p);
  CHECK(passenger.visible[Gas] && passenger.visible[DriveByRight] && !passenger.visible[DriveBy]);
  for (Action a:{Gas,DriveByRight}) {
    CHECK(RideShot(Passenger,a) && PadSlot(PanelKey(Passenger,a,Cue::None,p.hud))==11);
  }
  CHECK(!RideShot(Passenger,DriveBy) && PadSlot(PanelKey(Road,DriveByRight,Cue::None,p.hud))==4);
  CHECK(passenger.resolve(u"PAD_RT").first==Gas && passenger.resolve(u"PAD_LB").first==Count);
  CHECK(!FormatHelp({u"~INPUT_AIM~ ~PAD_RSTICK_ALL~ ~INPUT_ATTACK~"},passenger).empty());
  p.hud=ThrowReady|CanAct|PromptLB;
  CHECK(!hints(p).visible[DriveByRight] && hints(p).visible[DriveBy]);
  p.hud|=SecondFire;
  CHECK(hints(p).visible[DriveByRight]);
  Panel air{Parachute,Weapon::Other,Ballad,0,{}};
  air.state.falling=true;
  CHECK(!FormatHelp({u"~PAD_LSTICK_ALL~ ~INPUT_SPRINT~ ~INPUT_MELEE_ATTACK1~ ~INPUT_DUCK~"},hints(air)).empty());
  CHECK(!hints(air).visible[CutAway] && PadSlot(ClickLeft)==6);
  air.state.falling=false; air.state.canopy=true;
  CHECK(!FormatHelp({u"~PAD_LSTICK_ALL~ ~PAD_LT~ ~PAD_RT~ ~INPUT_ENTER~ ~INPUT_DUCK~"},hints(air)).empty());
  CHECK(hints(air).resolve(u"PAD_LB").first==Count);
  air.expanded=true;
  CHECK(hints(air).resolve(u"PAD_LB").first==Prev && hints(air).resolve(u"PAD_RB").first==Next);
  CHECK(!hints(air).visible[Deploy]);
  DesktopCommand cmd;
  CHECK(cmd.press(Pickup) && cmd.sample(1,Cue::PoliceBack,CopCar)==Cancel);
  CHECK(cmd.sample(1)==Cancel && cmd.sample(2)==Count);
  CHECK(cmd.press(Pickup) && cmd.sample(3,Cue::PoliceBack,0)==Pickup);
  CHECK(PanelKey(Bike,BatRight,Cue::BatTrigger,Lost)==RawTrigger);
  CHECK(PadSlot(PanelKey(Bike,BatRight,Cue::BatCamera,Lost))==1);
  CHECK(ChangedOwner(Bike,BatRight,{.cue=Cue::BatTrigger},{},Lost,Lost));
  Panel footPanel{Foot,Weapon::Melee,CanAct|InFight,0,{}};
  footPanel.aiming=footPanel.canKick=true;
  CHECK(!FormatHelp({u"~INPUT_MELEE_ATTACK1~ ~INPUT_MELEE_ATTACK2~ ~INPUT_MELEE_KICK~"},hints(footPanel)).empty());
  footPanel.canKick=false;
  CHECK(FormatHelp({u"~INPUT_MELEE_KICK~"},hints(footPanel)).empty());
  footPanel.state.cue=Cue::TrainDuck;
  CHECK(!hints(footPanel).visible[Crouch]);
  footPanel.hud=CanAct;
  CHECK(!FormatHelp({u"~PAD_LSTICK_NONE~"},hints(footPanel)).empty());
  footPanel.state.cue=Cue::GangStats; footPanel.hud=Lost|CanAct;
  CHECK(hints(footPanel).resolve(u"INPUT_PHONE_PUT_AWAY").first==Down);
  CHECK(!hints(Panel{Road,Weapon::Other,Ballad|CanAct|Sticky,0,{.cue=Cue::ResetCar}}).visible[Down]);
  for (auto l:{Foot,Passenger,Pilot,Activity}) {
    Context game{l}; game.cue=Cue::Interview;
    ScriptControls(game,0); CHECK(game.layout==l);
    ScriptControls(game,Ballad|Fast);
    CHECK(game.layout==EpisodeActivity && game.activity==ActivityType::Interview);
    Panel scene{game.layout,Weapon::Other,Ballad|Fast,0,{},game.activity};
    auto keys=hints(scene);
    CHECK(keys.visible[Nav] && !keys.visible[Accept] && !GuardExit(scene.layout,scene.hud));
    CHECK(!FormatHelp({u"~PAD_B~ ~PAD_X~ ~PAD_Y~"},keys).empty());
    CHECK(!FormatHelp({u"~INPUT_RELOAD~ ~INPUT_JUMP~ ~INPUT_ENTER~"},keys).empty());
    CHECK(GuardExit(Passenger,Fast));
  }
  for (auto l:{Menu,Scene,Parachute}) {
    Context game{l}; game.cue=Cue::Interview; ScriptControls(game,Ballad); CHECK(game.layout==l);
  }
  for (auto cue:{Cue::CageEntry,Cue::CageContinue,Cue::CageSide,Cue::CageBet}) {
    Context game{Foot}; game.cue=cue; ScriptControls(game,Ballad);
    CHECK(game.layout==EpisodeActivity && MiniButton(game.activity,Nav));
    CHECK(MiniButton(game.activity,Accept)==(cue==Cue::CageBet || cue==Cue::CageContinue));
    CHECK(MiniButton(game.activity,Jump)==(cue==Cue::CageEntry || cue==Cue::CageSide));
  }
  Context stage{Passenger};
  stage.cue=Cue::PullUp;
  ScriptControls(stage,Fast);
  CHECK(stage.layout==EpisodeActivity && stage.activity==ActivityType::Climbing);
  Panel climb{stage.layout,Weapon::Other,Fast,0,{},stage.activity};
  CHECK(hints(climb).resolve(u"INPUT_JUMP").first==Accept && hints(climb).resolve(u"PAD_A").first==Accept);
  CHECK(!hints(climb).visible[Jump]);
  stage.cue=Cue::Truck;
  ScriptControls(stage,0);
  climb.activity=stage.activity;
  CHECK(!FormatHelp({u"~PAD_LSTICK_LEFT~ ~PAD_LSTICK_RIGHT~"},hints(climb)).empty());
  stage.cue=Cue::CableRide;
  ScriptControls(stage,0);
  CHECK(stage.layout==Transit && !stage.taxiRide);
  Context jumpOut{Passenger}; jumpOut.hud=Ballad|Fast|PromptY;
  ScriptControls(jumpOut,jumpOut.hud);
  CHECK(jumpOut.layout==Passenger && GuardExit(jumpOut.layout,jumpOut.hud));
  CHECK(!TransferToPhone(EpisodeActivity,Passenger,Use,false));
  CHECK(ActivityStick(ActivityType::PlatformRight,40,50,50).x==0);
  CHECK(MiniButton(ActivityType::Wrestling,Jump));
  CHECK(EpisodePrompt(ActivityType::Generic,u"~PAD_X~ ~PAD_Y~ ~PAD_A~ ~PAD_B~")==ActivityType::Generic);
  CHECK(EpisodePrompt(ActivityType::Generic,u"~PAD_A~ ~PAD_B~ ~PAD_X~ ~PAD_Y~ ~PAD_LB~")==ActivityType::Dancing);
  for (auto a:{Jump,Use,Accept,Cancel}) CHECK(MiniButton(ActivityType::Puzzle,a));
  Panel bowl{Activity,Weapon::Other,0,0,{},ActivityType::Bowling};
  CHECK(!FormatHelp({u"~PAD_LSTICK_LEFTRIGHT~ ~ACCEPT~ ~PAD_Y~ ~INPUT_PICKUP~"},hints(bowl)).empty());
  CHECK(!FormatHelp({u"~PAD_RSTICK_DOWN~ ~PAD_RSTICK_UP~ ~CANCEL~ ~PAD_Y~ ~INPUT_PICKUP~"},hints(bowl)).empty());
  CHECK(FormatHelp({u"~PAD_RSTICK_DOWN~ ~UNKNOWN~ ~PAD_Y~"},hints(bowl)).empty());
}

static void CheckPhoneRoutesAndStick() {
  for (auto l:{Foot,Road,Pilot}) {
    Context c{l}; c.frame=1;
    Handset h;
    auto tick=[&](double now) {
      ++c.frame;
      h.observe(now,c);
      return h.sample(now,c);
    };
    CHECK(h.open(0,c)); h.beginOpening();
    CHECK(h.sample(0,c)==Up);
    c.phone=c.phoneMenu=true;
    CHECK(tick(.1)==Count && h.menuButton());
    CHECK(h.pressDisc(Down) && !h.pressDisc(Down));
    CHECK(tick(.2)==Accept);
    CHECK(tick(.3)==Count && h.page==PhonePage::List);
    c.phoneMenu=false;
    CHECK(h.pressDisc(Down) && tick(.4)==Down);
    CHECK(tick(.5)==Count && !h.press(Dial));
    CHECK(h.press(Cancel) && tick(.6)==Cancel && tick(.7)==Count);
    c.phoneMenu=true;
    CHECK(tick(.8)==Count && h.menuButton());
    CHECK(h.press(Dial) && tick(.9)==Up);
    CHECK(tick(1.)==Count && h.keypad());
    c.phoneMenu=false;
    CHECK(h.pressDisc(Down) && tick(1.1)==Down && tick(1.2)==Count);
    CHECK(h.press(Dial) && tick(1.3)==Cancel && tick(1.4)==Count && h.menuButton());
    CHECK(h.press(Dial) && tick(1.5)==Up && tick(1.6)==Count);
    CHECK(h.press(Accept) && !h.press(Dial));
    CHECK(tick(1.7)==Accept && tick(1.8)==Count);
    CHECK(h.possibleDigits && !h.press(Dial) && tick(1.9)==Count && h.keypad());
    c.phoneSignal=true;
    CHECK(tick(2.)==Count && !h.keypad() && !h.press(Dial));
    c.call=true;
    CHECK(tick(2.1)==Count && h.pressDisc(Down) && tick(2.2)==Down);
    c.phone=c.call=c.phoneSignal=false;
    CHECK(tick(2.3)==Count && !h.active());
    Panel panel{PhonePanel(l),Weapon::Melee,0,0,{}};
    panel.state.page=PhonePage::Home;
    CHECK(std::string_view(panel.resolve(From(phone,Down)).button.symbol)=="list.bullet");
    panel.state.page=PhonePage::Keypad;
    CHECK(std::string_view(panel.resolve(From(phone,Dial)).button.symbol)=="keyboard.chevron.compact.down");
    panel.state.possibleDigits=true;
    CHECK(!panel.resolve(From(phone,Dial)).visible);
  }
  StickTaps tap;
  CHECK(!tap.release(0,.05,80,600,false));
  CHECK(tap.release(.19,.25,88,609,false));
  CHECK(!tap.release(.3,.4,80,600,false));
  CHECK(!tap.release(.5,.55,80,600,true));
  CHECK(!tap.release(.6,.66,80,600,false));
  CHECK(!tap.release(.7,.98,80,600,false));
  CHECK(!tap.release(1,1.07,80,600,false));
  CHECK(!tap.release(1.1,1.16,200,600,false));
  CHECK(!tap.release(1.7,1.8,200,600,false));
  CHECK(CanTapCrouch(Foot,CanAct,Cue::None) && CanTapCrouch(Foot,0,Cue::TrainDuck));
  CHECK(!CanTapCrouch(Foot,Disabled|CanAct,Cue::None));
  for (auto l:{Swim,Passenger,Phone,Pilot,Activity,EpisodeActivity,Parachute})
    CHECK(!CanTapCrouch(l,CanAct,Cue::None));
  for (auto b:Buttons(Foot)) CHECK(b.action!=Crouch);
  PadMap map;
  HelpLayout h{Foot,Cue::None,CanAct,false,false,false,map};
  CHECK(!FormatHelp({u"~INPUT_DUCK~"},h).empty());
  CHECK(!FormatHelp({u"~PAD_LSTICK_NONE~"},h).empty());
  std::swap(map.order[6],map.order[0]);
  CHECK(FormatHelp({u"~PAD_LSTICK_NONE~"},h).empty());
}
static void CheckGamePhases() {
  using T=ActivityType;
  PadMap map;
  auto hints=[&](const Panel& panel) {
    HelpLayout h{panel.layout,panel.state.cue,panel.hud,false,false,false,map};
    h.activity=panel.activity;
    for (auto b:Buttons(panel.layout)) h.visible[b.action]=panel.resolve(b).visible;
    return h;
  };
  auto icon=[](const Panel& p,Action a)->std::string_view {
    for (auto b:Buttons(p.layout)) if (a==b.action) {
      auto entry=p.resolve(b);
      if (entry.visible) return entry.button.symbol;
    }
    return {};
  };
  const auto* length=u"Press ~INPUT_PICKUP~ to play a half game.~n~Press ~ACCEPT~ to play a full game.";
  RememberCue(0xEC1ACF4F,length);
  Context c{Foot}; c.cue=HelpCue(length);
  ScriptControls(c,CanAct);
  CHECK(c.layout==Activity && c.activity==T::Bowling);
  Panel p{Activity,Weapon::Other,0,0,{.cue=c.cue},c.activity};
  CHECK(icon(p,Prev)=="5.circle.fill" && icon(p,Accept)=="10.circle.fill");
  CHECK(icon(p,Use).empty() && icon(p,Cancel).empty());
  CHECK(!FormatHelp({length},hints(p)).empty());
  const auto lengthState=p.state;
  p.state.cue=Cue::BowlReady;
  CHECK(icon(p,Prev)=="rectangle.portrait.and.arrow.right");
  CHECK(icon(p,Use)=="list.number" && icon(p,Accept)=="figure.bowling");
  for (auto a:{Prev,Accept,Count,Jump,Gas})
    CHECK(ChangedOwner(Activity,a,lengthState,p.state,0,0));
  p.state.cue=Cue::BowlRelease;
  CHECK(icon(p,Accept).empty() && icon(p,Cancel)=="arrow.uturn.backward");
  auto motion=FormatHelp({u"~PAD_RSTICK_DOWN~ then ~PAD_RSTICK_UP~ ~CANCEL~"},hints(p));
  CHECK(motion.size()>=3 && motion.front().text.find(u"↓")!=std::u16string::npos &&
        motion[1].text.find(u"↑")!=std::u16string::npos && motion.back().icon==Cancel);
  p.activity=T::Darts;
  p.state.cue=Cue::DartAim; CHECK(icon(p,Accept)=="viewfinder");
  p.state.cue=Cue::DartThrow; CHECK(icon(p,Accept)=="target");
  CHECK(!FormatHelp({u"~PAD_SIXAXIS_PITCH~ ~PAD_SIXAXIS_ROLL~ ~PAD_A~"},hints(p)).empty());
  p.state.cue=Cue::DartSkip;
  CHECK(icon(p,Accept)=="forward.end.fill" && icon(p,Gas).empty());
  CHECK(hints(p).resolve(u"INPUT_ATTACK").first==Accept);
  p.state.cue=Cue::DartScore;
  CHECK(!FormatHelp({u"~PAD_LSTICK_LEFT~"},hints(p)).empty());
  p.state.cue=Cue::DartSteady;
  CHECK(hints(p).resolve(u"INPUT_JUMP").first==Gas);
  CHECK(hints(p).resolve(u"INPUT_SPRINT").first==Next);
  c={Activity}; c.session=3; c.cue=Cue::PoolStart;
  PhaseMemory session;
  session.update(c,0,32,1,true);
  CHECK(c.activity==T::Pool);
  c.cue=Cue::BowlReady;
  session.update(c,0,32,2,true);
  CHECK(c.activity==T::Pool && c.cue==Cue::None);
  c.cue=Cue::ContinueGame; c.activity=T::Generic;
  session.update(c,0,32,3,true);
  CHECK(c.activity==T::Pool);
  c.session++; c.activity=T::Generic;
  session.update(c,0,32,4,true);
  CHECK(c.activity==T::Generic);
  p.layout=EpisodeActivity; p.activity=T::Cards; p.state.cue=Cue::HiLo;
  CHECK(icon(p,Accept).empty() && !icon(p,Jump).empty());
  p.state.cue=Cue::Again;
  CHECK(icon(p,Accept)=="arrow.clockwise" && icon(p,Jump).empty());
  p.activity=T::Drinking; p.state.cue=Cue::Drink;
  CHECK(!FormatHelp({u"~PAD_RSTICK_ROTATE~ ~INPUT_PICKUP~"},hints(p)).empty());
  Panel job{Foot,Weapon::Melee,Ballad|CanAct|PromptLB,0,{.cue=Cue::ClubStart}};
  auto start=icon(job,Pickup); job.state.cue=Cue::ClubEnd;
  CHECK(!start.empty() && start!=icon(job,Pickup));
  CHECK(ChangedOwner(Foot,Pickup,{.cue=Cue::ClubStart},job.state,job.hud,job.hud));
}
static void CheckWebInput() {
  using Area=WebInput::Area;
  for (float scale:{1.f,.81f}) {
    auto hit=[&](float x,float y){return WebInput::area({.5+(x-.5)*scale,y},scale);};
    CHECK(hit(.04,.4)==Area::Outside && hit(.91,.8)==Area::Outside);
    CHECK(hit(.14,.08)==Area::Address && hit(.59,.1)==Area::Address);
    CHECK(hit(.637,.09)==Area::Toolbar && hit(.78,.09)==Area::Toolbar);
    CHECK(hit(.5,.4)==Area::Page);
  }
  WebInput web;
  CHECK(!web.shortcut({.2,.08},{.5,.4},1));
  CHECK(!web.shortcut({.5,.4},{.2,.08},1));
  CHECK(web.shortcut({.5,.3},{.5,.4},1));
  CHECK(!web.tap(Area::Address,1) && !web.keyboard());
  CHECK(!web.shortcut({.5,.3},{.5,.4},1));
  CHECK(!web.tap(Area::Page,2) && web.keyboard());
  CHECK(web.tap(Area::Outside,3) && !web.tap(Area::Outside,3.1) && !web.keyboard());
  web.observe(true,3.4);
  CHECK(web.returning);
  web.observe(true,5);
  CHECK(!web.returning);
  CHECK(web.tap(Area::Outside,6));
  web.observe(false,6.1);
  CHECK(web.keyboard() && !web.returning);
  DesktopCommand command;
  CHECK(command.press(Pickup,true) && command.sample(1)==Count);
  CHECK(command.press(Pickup,true) && command.sample(2,Cue::None,CopCar,true)==Count);
  CHECK(command.press(Pickup,true) && command.sample(3,Cue::None,0,true)==Pickup);
  CHECK(command.sample(4)==Count && command.sample(5)==Count);
  DesktopGesture g;
  MenuPointer mouse;
  MenuPointer::Event event;
  g.begin(1,{12,200},{.03,.4},0,mouse,true);
  CHECK(g.shortTap(1,{14,204},.12));
  CHECK(!g.end(1,{14,204},{.03,.4},.12,mouse) && !mouse.poll(true,event));
  g.begin(1,{12,200},{.03,.4},1,mouse,true);
  g.move(1,{12,230},{.03,.46},1.1,mouse);
  CHECK(!g.shortTap(1,{12,200},1.2));
  CHECK(!g.end(1,{12,200},{.03,.4},1.2,mouse) && !mouse.poll(true,event));
  g.begin(1,{12,200},{.03,.4},2,mouse,true);
  g.begin(2,{20,200},{.04,.4},2,mouse,true);
  CHECK(!g.shortTap(1,{12,200},2.1));
  CHECK(!g.end(1,{12,200},{.03,.4},2.1,mouse));
  CHECK(!g.end(2,{20,200},{.04,.4},2.1,mouse) && !mouse.poll(true,event));
}
static void CheckContextOwnership() {
  using T=ActivityType;
  PhaseMemory memory;
  Context c;
  c.layout=Road; c.vehicle=21; c.cue=Cue::Hotwire;
  memory.update(c,CanAct,14,0xffffffc0u,true);
  c.cue=Cue::None;
  memory.update(c,CanAct,14,50,false);
  CHECK(c.retained && c.cue==Cue::Hotwire);
  c.cue=Cue::None;
  memory.update(c,CanAct|Fast,14,60,false);
  CHECK(!c.retained && c.cue==Cue::None);
  for (int transition=0;transition<10;++transition) {
    c={}; c.layout=Road; c.vehicle=21; c.cue=Cue::Nitro;
    uint32_t flags=CanAct|Ballad;
    memory.update(c,flags,14,100,true);
    c.cue=Cue::None;
    memory.update(c,flags,14,200,false);
    CHECK(c.cue==Cue::Nitro && c.retained);
    c.cue=Cue::None;
    if (transition==0) c.vehicle++;
    if (transition==1) c.layout=Passenger;
    if (transition==2) c.phone=true;
    if (transition==3) c.slot++;
    if (transition==4) c.session++;
    if (transition==5) flags=CanAct;
    if (transition==6) flags|=Disabled;
    memory.update(c,flags,transition==7 ? 15 : 14,transition==8 ? 8101 : 300,transition==9);
    CHECK(!c.retained && c.cue==Cue::None);
  }
  c={}; c.layout=EpisodeActivity; c.session=10; c.activity=T::Cards;
  memory.update(c,Lost,14,100,true);
  c.activity=T::Generic;
  memory.update(c,Lost,14,200,false);
  CHECK(c.retained && c.activity==T::Cards);
  c.activity=T::Generic; ++c.session;
  memory.update(c,Lost,14,220,false);
  CHECK(!c.retained && c.activity==T::Generic);
  c={}; c.layout=Passenger; c.cue=Cue::StandDeck;
  memory.update(c,CanAct,14,300,true);
  CHECK(c.cue==Cue::None);
  c.watercraft=true; c.cue=Cue::DeckAim;
  memory.update(c,CanAct,14,310,true);
  ScriptControls(c,CanAct);
  CHECK(c.layout==EpisodeActivity && c.activity==T::DeckAim);
  ActionState wire{},deck{},focus{};
  wire.cue=Cue::Hotwire; deck.cue=Cue::DeckAim; focus.cue=Cue::DeckFocus;
  for (auto a:{Gas,Brake,DriveBy,DriveByRight,TrackAim}) {
    CHECK(ChangedOwner(Road,a,wire,{},CanAct,CanAct));
    CHECK(ChangedOwner(Bike,a,{},wire,CanAct,CanAct));
  }
  CHECK(!ChangedOwner(EpisodeActivity,Brake,deck,focus,0,0));
  CHECK(ChangedOwner(EpisodeActivity,Brake,deck,{},0,0));
  const auto form=u"Current card is ~a~~n~Press ~INPUT_FRONTEND_X~ to predict higher.~n~Press ~INPUT_FRONTEND_CANCEL~ to predict lower.~n~Press ~INPUT_PICKUP~ to leave the game.";
  const auto shown=u"Current card is Ace~n~Press ~INPUT_FRONTEND_X~ to predict higher.~n~Press ~INPUT_FRONTEND_CANCEL~ to predict lower.~n~Press ~INPUT_PICKUP~ to leave the game.";
  RememberCue(0x973875AE,form);
  CHECK(HelpCue(shown)==Cue::HiLo);
  CHECK(DisplayedHelp(form,shown)==shown);
  CHECK(DisplayedHelp(form,u"Old ~PAD_A~").empty());
  CHECK(ExpandedHelp(u"Bet $~1~ of $~2~ ~PAD_A~",u"Bet $1,000 of $5000 ~PAD_A~"));
  CHECK(!ExpandedHelp(u"Bet $~1~",u"Bet $abc"));
  CHECK(!ExpandedHelp(u"Card ~a~.",u"Card ~PAD_B~."));
  CHECK(!ExpandedHelp(u"Card ~a~.",u"Card ."));
  CHECK(!ExpandedHelp(u"~a~~1~",u"Jack1"));
  HelpFeed feed;
  feed.sample(c,shown,.3f,false);
  auto first=c.help;
  CHECK(first);
  preparedHelp=first->serial;
  ++c.session;
  feed.sample(c,shown,.3f,false);
  CHECK(c.help && !c.helpReplaced && c.help!=first);
  preparedHelp=0;
  PadMap map;
  auto hints=[&](Panel p) {
    HelpLayout h{p.layout,p.state.cue,p.hud,false,false,false,map};
    h.activity=p.activity;
    for (auto b:Buttons(p.layout)) h.visible[b.action]=p.resolve(b).visible;
    return h;
  };
  auto cards=hints({EpisodeActivity,Weapon::Other,Lost,0,{},T::Cards});
  CHECK(!FormatHelp({shown},cards).empty());
  CHECK(FormatHelp({form},cards).empty());
  auto boat=hints({EpisodeActivity,Weapon::Gun,CanAct,7,deck,T::DeckAim});
  CHECK(!FormatHelp({u"~INPUT_AIM~ ~PAD_RSTICK_ALL~ ~INPUT_ATTACK~ ~PAD_LB~"},boat).empty());
  auto ignition=hints({Road,Weapon::Gun,CanAct|GunReady|SecondFire,0,wire});
  CHECK(!ignition.visible[DriveBy] && !ignition.visible[DriveByRight]);
  CHECK(!FormatHelp({u"~INPUT_VEH_HOTWIRE_LEFT~ or ~INPUT_VEH_HOTWIRE_RIGHT~"},ignition).empty());
  ignition.visible[Gas]=false;
  CHECK(FormatHelp({u"~INPUT_VEH_HOTWIRE_LEFT~ or ~INPUT_VEH_HOTWIRE_RIGHT~"},ignition).empty());
  auto walk=hints({Foot,Weapon::Gun,CanAct,1,{}});
  CHECK(!FormatHelp({u"~PAD_LSTICK_ALL~ ~PAD_A~"},walk).empty());
  CHECK(FormatHelp({u"~INPUT_PREV_WEAPON~"},walk).empty());
  walk.hud|=Weapons;
  CHECK(!FormatHelp({u"~INPUT_PREV_WEAPON~"},walk).empty());
  CHECK(FormatHelp({u"~INPUT_PREV_WEAPON~ ~UNKNOWN~"},walk).empty());
}

static void CheckDrivingAndWalkingLayout() {
  CHECK(SharedCamera(Foot) && !RearView(.27) && RearView(.28));
  CHECK(!Visible(Foot,ClickRight,false,false,false,false));
  CHECK(PadSlot(Camera)==8 && PadSlot(LookBack)==7);
  PadMap map;
  HelpLayout help{Foot,Cue::None,CanAct,false,false,false,map};
  help.visible[Camera]=true;
  CHECK(help.resolve(u"INPUT_LOOK_BEHIND").first==Camera);
  CHECK(help.resolve(u"PAD_RSHOCK").first==Camera);
  help.visible[ScopeZoom]=true;
  CHECK(help.resolve(u"PAD_RSHOCK").first==ScopeZoom);
  CHECK(HelpTextX(Foot,false)==.045f && HelpTextX(Road,false)==.045f);
  for (auto s:{u"1",u"ST",u"2nd",u"/6",u"1/6",u"01:41:54",u":",u"~y~1ST~s~",u"-й",u"LAP 1/3"})
    CHECK(RaceRun(s));
  for (auto s:{u"",u"VEHICLE",u"Ranked",u"Mission passed",u"~PAD_A~",u"~y~",u"~broken",u"CAR 2"})
    CHECK(!RaceRun(s));
  CHECK(!PedalClearance(.70,.30,.82,.47) && !PedalClearance(.10,.85,.21,.99));
  for (auto [w,h]:{std::pair{1148.,726.},{1014.,639.},{1366.,1024.},{1024.,768.},{795.,361.}}) {
    const auto pos=[&](Layout l,Action a) {
      for (auto b:Buttons(l)) if (b.action==a) return Place(l,b,w,h);
      CHECK(false);
      return Position{};
    };
    auto more=pos(Foot,More),call=pos(Foot,Call),camera=pos(Foot,Camera);
    CHECK(more.x<.20*w && more.x+more.radius+std::clamp(h*.032,22.,28.)+3<TrainerX(Foot)*w);
    CHECK(call.x+call.radius<(HelpTextX(Foot,true)-.01)*w);
    CHECK(call.y-call.radius>.32*h && call.y+call.radius<.50*h);
    CHECK(camera.x>.89*w && camera.y<pos(Foot,Use).y);
    CHECK(pos(Foot,FreeAim).x<pos(Foot,Aim).x && pos(Foot,Aim).x<pos(Foot,Attack).x);
    CHECK(pos(Foot,FreeAim).y==pos(Foot,Aim).y);
    for (auto l:{Road,Bike,Boat,Vehicle}) {
      auto gas=pos(l,Gas),brake=pos(l,Brake),view=pos(l,Camera),film=pos(l,FocusView);
      CHECK(gas.y==brake.y && std::abs(gas.y-h*(1-250./2048))<.01);
      CHECK(gas.x>brake.x && view.x==film.x && view.y<film.y);
      CHECK(film.y<pos(l,l==Vehicle ? DriveByLeft : DriveBy).y);
      CHECK(view.x+view.radius<(HelpTextX(l,true)-.01)*w);
      const auto offset=PedalClearance((brake.x-brake.radius)/w,(brake.y-brake.radius)/h,
                                       (brake.x+brake.radius)/w,(brake.y+brake.radius)/h);
      CHECK(offset>0 && (2175./2316-offset)*w+8<brake.x-brake.radius);
      if (l!=Boat) {
        CHECK(pos(l,Horn).y<pos(l,Use).y && pos(l,Use).y<pos(l,Handbrake).y);
        CHECK(pos(l,Handbrake).x==gas.x);
      }
      if (Driver(l)) {
        const auto fire=pos(l,DriveByRight);
        CHECK(fire.x==brake.x && fire.y<brake.y && pos(l,TrackAim).y<fire.y);
        // A straight slide from gas to fire must never touch the brake.
        for (int i=0;i<=20;++i) {
          const auto x=gas.x+(fire.x-gas.x)*i/20., y=gas.y+(fire.y-gas.y)*i/20.;
          CHECK(std::hypot(x-brake.x,y-brake.y)>brake.radius);
        }
      }
    }
  }
}

int main() {
  CheckDrivingAndWalkingLayout();
  CheckPhoneRoutesAndStick();
  CheckGamePhases();
  CheckWebInput();
  CheckContextOwnership();
  CheckStandardTouch();
  {
    TrainerBridge ui;
    CHECK(!ui.enabled && !ui.open);
    ui.show();
    TrainerBridge::Tap selection;
    unsigned first,second;
    CHECK(ui.next(selection,first) && selection.row==-1);
    ui.publish(first,{0,1,"Spawn",{{"Cars",""},{"Count","< 1 >"}}});
    CHECK(!ui.press(first,0,-1) && !ui.press(first,2) && ui.press(first,1,1));
    CHECK(!ui.press(first,0));
    CHECK(ui.next(selection,second) && selection.row==1 && selection.dir==1);
    ui.close();
    CHECK(ui.enabled && !ui.open && !ui.press(first,0));
    ui.show();
    ui.publish(second,{0,1,"Stale",{{"Spawn",""}}});
    CHECK(!ui.press(second,0));
  }
  {
    ComputerSession session;
    CHECK(session.sample(30,true,true,false,false));
    CHECK(session.sample(40,true,true,false,true));
    CHECK(!session.sample(500,true,true,false,true));
    RememberTerminal(0x3317050A,u"Log out ~INPUT_PICKUP~");
    CHECK(LogoutPrompt(u"Log out ~INPUT_PICKUP~") && !PickupPrompt(u"Log out ~INPUT_PICKUP~"));
    CHECK(!LogoutPrompt(u"Buy food ~INPUT_PICKUP~"));
    BrowserTextures names;
    names.remember(19,"mouselink");
    CHECK(names.cursor(19) && !names.cursor(0));
    names.remember(19,"homebut");
    CHECK(!names.cursor(19));
    // Header centres from the 2316 x 1512 café screenshot. The script
    // tests the centre on release, including the first tap after a page.
    for (float scale:{1.f,.8f}) {
      BrowserPointer pointer;
      MenuPointer mouse;
      MenuPointer::Event e{};
      float x=.5f,y=.5f;
      int sample=0;
      for (int px:{378,1469,1575,1806,1921,900,1470}) {
        const float goal=px/2316.f;
        const Point p{.5+(goal-.5)*scale,px==900 ? .63 : 136./1512};
        mouse.begin(p); mouse.end(p);
        int clicks=0,releases=0;
        bool held=false;
        for (int i=0;i<6;++i) {
          CHECK(pointer.poll(mouse,true,e,scale));
          const float dt=1.f/(++sample%3==0 ? 120 : sample%3==1 ? 30 : 60);
          int dx=0,dy=0;
          pointer.step(WebPoint::script(e.point,scale),dt,dx,dy);
          x+=float(dx)/300*dt*15; y+=float(dy)/300*dt*15;
          if (held || e.down) {
            CHECK(std::abs(x-goal)<.003 && std::abs(y-p.y)<.003);
            CHECK((y<=.16)==(px!=900));
          }
          clicks+=e.down && !held;
          releases+=held && !e.down;
          held=e.down;
          pointer.observe(x,y,i%2 ? .10f : .02f,i%2 ? .12f : .04f);
        }
        CHECK(clicks==1 && releases==1);
      }
    }
    for (bool stalled:{false,true}) {
      BrowserPointer pointer;
      MenuPointer mouse;
      MenuPointer::Event e{};
      for (auto point:{Point{.635,.09},Point{.78,.09}}) {
        mouse.begin(point); mouse.end(point);
      }
      int clicks=0;
      for (int i=0;i<22;++i) {
        CHECK(pointer.poll(mouse,true,e,1));
        if (e.down) { ++clicks; CHECK(e.point.x==.78); }
        int dx=0,dy=0;
        pointer.step(WebPoint::script(e.point,1),1.f/60,dx,dy);
        if (e.point.x==.78) pointer.observe(.78,.09,.1,.12);
        else if (stalled) pointer.observe(.5,.5,.1,.12);
      }
      CHECK(clicks==1);
      mouse.begin({.78,.09});
      CHECK(!pointer.poll(mouse,false,e,1));
      CHECK(!pointer.poll(mouse,true,e,1));
    }
  }
  CheckCafePointer();
  CheckHelp();
  CheckPanels();
  {
    CHECK(IsPhoneAnswer(0xDE16DCF0u) && IsPhoneAnswer(0xCCADEAC4u));
    CHECK(!IsPhoneAnswer(0xC29AFFEAu));
    RingState ring;
    CHECK(!ring.sample(100,true,false,false,false,false));
    CHECK(ring.sample(120,true,false,false,true,false));
    CHECK(ring.sample(180,true,false,false,false,false));
    CHECK(!ring.sample(200,true,true,true,false,true));
    CHECK(!ring.sample(220,true,false,true,false,false));
    CHECK(ring.sample(250,true,true,false,true,false));
    CHECK(!ring.sample(270,false,false,true,true,false));
    CHECK(!ring.sample(280,true,false,false,false,false));
    CHECK(ring.sample(290,true,false,true,false,false));
    CHECK(!IsPhoneAnswer(0x38508997u) && !IsPhoneAnswer(0x8B5F3A2Bu));
    for (auto mode:{Phone,DrivingPhone,FlightPhone}) {
      Panel panel{mode,Weapon::Gun,Radar,0,{}};
      panel.phase=PhonePhase::Signal;
      int count=0;
      for (auto b:Buttons(mode)) {
        const bool response=b.action==Accept || b.action==Cancel;
        const auto shown=panel.resolve(b);
        CHECK(shown.visible==(response || KeepPedal(b.action) || FlightButton(b.action)));
        if (response && shown.visible) {
          ++count;
          CHECK(std::string_view(shown.button.symbol)==(b.action==Accept ? "phone.fill" : "phone.down.fill"));
        }
      }
      CHECK(count==2);
      panel.phase=PhonePhase::Browse;
      CHECK(panel.resolve(From(phone,Dial)).visible);
      for (auto [w,h]:{std::pair{1158.,756.},{970.,670.},{795.,361.},{1366.,1024.}}) {
        const auto left=RingButton(Accept,w,h),right=RingButton(Cancel,w,h);
        CHECK(left.x>=left.radius && right.x+right.radius<.28*w);
        CHECK(left.y-left.radius>.337*h && left.y+left.radius<.61*h);
        CHECK(right.x-left.x>1.15*(right.radius+left.radius));
      }
    }
  }
  {
    DesktopCommand cmd;
    CHECK(!cmd.press(Keyboard) && cmd.press(Pause) && !cmd.press(Pickup));
    CHECK(cmd.sample(10)==Pause && cmd.sample(10)==Pause && cmd.sample(11)==Count);
    CHECK(cmd.press(Pickup) && cmd.sample(12)==Pickup && cmd.sample(0)==Count);
    MenuPointer mouse;
    MenuPointer::Event e{};
    Point value{};
    DesktopGesture g;
    for (auto [w,h]:{std::pair{1158.,756.},{1366.,1024.},{795.,361.}}) {
      for (double x:{.02,.5,.98}) for (double y:{.02,.5,.98}) {
        auto p=Point::normalize(x*w,y*h,w,h);
        g.begin(1,{x*w,y*h},p,1,mouse);
        CHECK(mouse.poll(true,e,true) && !e.down && mouse.position(value));
        CHECK(value.x==p.x && value.y==p.y);
        CHECK(!g.end(1,{x*w+4,y*h+2},{x+4/w,y+2/h},1.1,mouse));
        for (int i=0;i<12;i++) {
          CHECK(mouse.poll(true,e,true) && e.down==(i==1) && !e.wheel);
          CHECK(e.point.x==p.x && e.point.y==p.y);
          CHECK(std::abs(Point::pixel(e.point.x,772)-x*772)<=.51);
          CHECK(std::abs(Point::pixel(e.point.y,504)-y*504)<=.51);
        }
      }
    }
    mouse.zoom({.2,.4},1);
    CHECK(mouse.poll(true,e,true) && e.wheel==1);
    for (int i=0;i<5;++i) CHECK(mouse.poll(true,e,true) && !e.wheel && !e.down);
    mouse.begin({.3,.6});
    CHECK(mouse.poll(true,e,true) && !e.down && mouse.poll(true,e,true) && e.down);
    mouse.cancel(true);
    CHECK(mouse.poll(true,e,true) && !e.down && e.point.x==.3 && e.point.y==.6);
    mouse.cancel();
    CHECK(!mouse.position(value) && !mouse.poll(true,e,true));
    mouse.hover({.1,.7});
    CHECK(!mouse.poll(false,e,true) && !mouse.poll(true,e,true));
  }
  {
    ComputerSession session;
    CHECK(!session.sample(0,true,false,false,true));
    CHECK(!session.sample(1,true,false,true,true));
    CHECK(session.sample(5,true,false,false,false));
    CHECK(session.sample(8,true,true,false,true));
    CHECK(!session.sample(10,true,false,false,true));
    CHECK(!session.sample(12,false,true,true,false));
    CHECK(!session.sample(13,true,false,false,false));
    RememberTerminal(0xC84685C7u,u"Computer ~INPUT_PICKUP~");
    CHECK(ComputerPrompt(u"Computer ~INPUT_PICKUP~",false));
    CHECK(!ComputerPrompt(u"Brick ~INPUT_PICKUP~",false));
    CHECK(!ComputerPrompt(u"Computer ~INPUT_PICKUP~",true));
    ActionState st{}; st.computer=true;
    CHECK(std::string_view(StateIcon(Foot,From(foot,Pickup),st,false,false,Brick).symbol)=="desktopcomputer");
    MenuPointer mouse;
    MenuPointer::Event e{};
    DesktopGesture g;
    Point start{50,50}, p{.5,.5};
    g.begin(1,start,p,0,mouse);
    CHECK(!g.end(1,start,p,.1,mouse));
    CHECK(mouse.poll(true,e) && !e.down && mouse.poll(true,e) && e.down && mouse.poll(true,e) && !e.down);
    g.begin(1,start,p,1,mouse);
    g.begin(2,start,p,1.03,mouse);
    CHECK(!g.end(1,start,p,1.1,mouse));
    CHECK(g.end(2,start,p,1.2,mouse) && !mouse.poll(true,e));
    g.begin(1,start,p,2,mouse);
    g.move(1,{50,22},{.5,.22},2.05,mouse);
    CHECK(!g.end(1,{50,22},{.5,.22},2.12,mouse));
    CHECK(mouse.poll(true,e) && e.wheel==-1 && !e.down);
    CHECK(mouse.poll(true,e) && !e.down && !mouse.poll(true,e));
    g.begin(1,start,p,3,mouse);
    g.tick(3.4,mouse);
    CHECK(mouse.poll(true,e) && !e.down && mouse.poll(true,e) && e.down);
    g.move(1,{51,20},{.51,.2},3.45,mouse);
    CHECK(mouse.poll(true,e) && e.down && e.point.y==.2);
    CHECK(!mouse.poll(false,e) && !mouse.poll(true,e));
    g={};
    g.begin(1,start,p,4,mouse);
    g.begin(2,start,p,4.01,mouse);
    CHECK(!g.end(2,{75,50},{.75,.5},4.08,mouse));
    CHECK(!g.end(1,start,p,4.1,mouse) && !mouse.poll(true,e));
    g.begin(1,start,p,5,mouse);
    g.tick(5.31,mouse);
    CHECK(!g.end(1,{80,60},{.8,.6},5.4,mouse));
    CHECK(mouse.poll(true,e) && !e.down && mouse.poll(true,e) && e.down);
    CHECK(mouse.poll(true,e) && e.down && e.point.x==.8);
    CHECK(mouse.poll(true,e) && !e.down && !mouse.poll(true,e));
  }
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
  // Situational audit. These are contracts of the live helper functions.
  CHECK(Pressure(0,30)==1 && Pressure(36,30)==.5 && Pressure(70,30)==0);
  CHECK(TriggerAxis(.5)==0 && TriggerAxis(1)==32767 && TriggerAxis(0)==-32768);
  CHECK(!RadarHeld(.39,false,false) && RadarHeld(.4,false,false));
  CHECK(!RadarHeld(.5,false,true) && !RadarHeld(.5,true,false));
  CHECK(WorldBindings(Foot) && WorldBindings(Road) && !WorldBindings(Activity) && !WorldBindings(Menu));
  for (int i=0;i<PadMap::count;i++) for (int j=0;j<PadMap::count;j++) {
    PadMap m;
    std::swap(m.order[i],m.order[j]);
    std::array<double,PadMap::count> keys{};
    keys[i]=.45;
    CHECK(m.valid() && m.apply(keys)[j]==.45 && m.apply(m.apply(keys))==keys);
    m.order[2]=m.order[3];
    CHECK(!m.valid() && m.apply(keys)==keys);
  }
  std::u16string coded=u"~INPUT_ENTER~ ~PAD_A~ ~INPUT_PICKUP~";
  for (auto& ch:coded) ch|=0x8000;
  const CommandText decoded(coded.c_str());
  CHECK(Hints(decoded.data)==(PromptY|PromptA) && PickupPrompt(coded.c_str()));
  CHECK(coded[0]==0x807e && !SavePrompt(coded.c_str()));
  CHECK(CanopyCue(u"~INPUT_ENTER~ ~PAD_LT~ ~PAD_RT~"));
  CHECK(!CanopyCue(u"~INPUT_ENTER~"));
  CHECK(ActivityStick(ActivityType::Golf,65,0,65,true).x==1);
  CHECK(ActivityStick(ActivityType::Golf,0,65,65,true).y==0);
  CHECK(MiniButton(ActivityType::Golf,Gas));
  CHECK(EpisodePrompt(ActivityType::Generic,u"~PAD_RSTICK_ALL~ ~PAD_RSTICK_DOWN~ ~PAD_RSTICK_UP~")==ActivityType::Golf);
  CHECK(Visible(Foot,CounterPunch,false,false,true,false));
  CHECK(!Visible(Foot,CounterPunch,false,true,true,false));
  CHECK(Visible(Foot,ScopeZoom,false,true,true,false));
  CHECK(!Visible(Foot,Call,true,false,false,true));
  CHECK(Visible(Foot,FreeAim,false,true,false,false));
  CHECK(Visible(Transit,Hurry,false,false,false,false,false,CanAct,false,true));
  CHECK(!Visible(Transit,Hurry,false,false,false,false,false,CanAct,false,false));
  CHECK(TaxiAxis(true,false)==-1 && TaxiAxis(false,true)==1 && TaxiAxis(true,true)==0);
  {
    Context incoming{Foot};
    incoming.phone=true; incoming.phoneSignal=true; incoming.frame=1;
    Handset phone;
    phone.observe(1,incoming);
    incoming.phoneSignal=false; ++incoming.frame;
    phone.observe(1.06,incoming);
    CHECK(phone.call() && phone.matches(1.07,incoming) && !phone.press(Dial));
    ++incoming.frame; phone.observe(1.20,incoming);
    CHECK(phone.browsing());
  }
  CHECK(Visible(Transit,Nav,false,false,false,false));
  CHECK(Visible(Road,DriveBy,false,false,false,false,false,CanAct,true));
  CHECK(!Visible(Road,DriveBy,false,false,false,false,false,CanAct,false));
  CHECK(Visible(Passenger,Gas,false,false,false,false));
  CHECK(Visible(Passenger,Brake,false,false,false,false));
  CHECK(!PhoneControl(Photo,PhonePhase::Browse) && !PhoneControl(Photo,PhonePhase::Signal,true));
  CHECK(PhoneControl(Photo,PhonePhase::Browse,true) && !PhoneControl(Accept,PhonePhase::Browse,true));
  CHECK(PhoneControl(Cancel,PhonePhase::Browse,true) && !PhoneControl(Dial,PhonePhase::Browse,true));
  CHECK(!PhoneControl(Photo,PhonePhase::Conversation,true));
  CHECK(IsPhoneCapture(0x8B5F3A2B) && !IsPhoneCapture(0xEBEDEE32));
  Finder finder;
  CHECK(!finder.observe(15,false,true) && !finder.observe(20,true,false));
  CHECK(finder.observe(21,true,true) && finder.observe(180,true,false));
  CHECK(!finder.observe(303,true,false));
  CHECK(finder.observe(304,true,true) && !finder.observe(305,false,false));
  CHECK(!finder.observe(306,true,false));
  Handset shutter;
  Context view{Foot}; view.phone=true; view.frame=1;
  shutter.observe(0,view);
  ++view.frame; shutter.observe(.01,view);
  CHECK(shutter.press(Photo) && !shutter.press(Photo));
  CHECK(shutter.sample(.02,view)==Accept);
  ++view.frame; shutter.observe(.10,view);
  CHECK(shutter.sample(.10,view)==Count && shutter.idle());
  view.call=true; ++view.frame; shutter.observe(.11,view);
  CHECK(!shutter.press(Photo));
  for (auto a:{ClickLeft,ClickRight,Keyboard,Bindings,Gas,Brake}) CHECK(Visible(Activity,a,true,false,false,false));
  CHECK(Visible(Foot,Sprint,false,false,false,false));
  CHECK(Visible(Foot,Jump,false,false,false,false));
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
  CHECK(!Visible(Foot,Cover,false,false,false,false,false,InCover|CanAct));
  for (bool expanded:{false,true}) {
    CHECK(Visible(Foot,Sprint,expanded,true,true,false,false,InCover|CanAct));
    CHECK(!Visible(Foot,Cover,expanded,true,true,false,false,InCover|CanCover|CanAct));
    CHECK(!Visible(Foot,FreeAim,expanded,true,true,false,false,Scope|CanAct));
    CHECK(Visible(Foot,FreeAim,expanded,true,true,false,false,CanAct));
  }
  CHECK(RunExits(Foot,CanAct|InCover) && !RunExits(Foot,CanCover|CanAct));
  CHECK(!RunExits(Foot,InCover|Disabled) && !RunExits(Swim,InCover|CanAct));
  const auto leave=StateIcon(Foot,From(foot,Sprint),{},true,false,CanAct|InCover);
  CHECK(std::string_view(leave.pad)=="RB" && std::string_view(leave.symbol)!="figure.run");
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
      CHECK(Visible(l,b.action,true,false,false,false) == (b.action!=FreeAim && b.action!=CounterPunch && b.action!=ScopeZoom && b.action!=ZoomOut && b.action!=Photo && b.action!=Cover && !EpisodeButton(b.action)));
    }
    if (l == Menu) CHECK(count == 2);
    if (l == Foot) CHECK(count <= 9);
    if (l == Vehicle) CHECK(count == 14); // Radio moved to More
    if (l == Phone) CHECK(count == 9); // Shutter only in camera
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
  CHECK(!Visible(Foot,Cover,false,true,true,false,false,InCover));
  auto wall=[](float distance,float width,float height,float facing=1.f) {
    return ProbeBarrier(0,facing,[=](WorldPoint a,WorldPoint b) {
      return a.y<distance && b.y>=distance && std::abs(a.x)<=width && a.z<=height;
    });
  };
  CHECK(wall(.6,.5,.5).side.y==1 && wall(.6,.5,.5).climb);
  CHECK(!wall(.6,.5,1.3).climb && wall(.6,.5,1.3).side.y==1);
  CHECK(!wall(.6,.5,.5,-1).climb && wall(.6,.5,.5,-1).side.y==1);
  CHECK(!wall(.9,.5,.5).side.y && !wall(.6,.1,.5).side.y);
  CHECK(!wall(.4,1,.8,0).climb);
  auto diagonal=ProbeBarrier(1,1,[](WorldPoint,WorldPoint b){ return b.x+b.y>.8 && b.z<.6; });
  CHECK(diagonal.climb && diagonal.side.y>.7);
  CHECK(!ProbeBarrier(0,1,[](WorldPoint,WorldPoint){return false;}).climb);
  const auto route=TaxiHints(u"~PAD_LSTICK_UPDOWN~ ~INPUT_FRONTEND_ACCEPT~ ~INPUT_VEH_EXIT~");
  const auto ride=TaxiHints(u"~INPUT_VEH_EXIT~ ~INPUT_FRONTEND_ACCEPT~ ~PAD_X~ ~PAD_LSTICK_UPDOWN~");
  CHECK(route.choosing && !route.skip && ride.skip && ride.hurry && !ride.choosing);
  CHECK(!TaxiHints(u"~PAD_X~").known);
  CHECK(CabAction(Accept) && CabAction(Hurry) && !CabAction(Left));
  CHECK(CabAvailable(Accept,ride) && CabAvailable(Hurry,ride) && !CabAvailable(Cancel,ride));
  CHECK(!CabAvailable(Hurry,route) && CabAvailable(Accept,route));
  CHECK(!CabAvailable(Accept,TaxiHints(u"~INPUT_VEH_EXIT~ ~PAD_LSTICK_UPDOWN~")));
  CHECK(!CabAvailable(Accept,{}) && !CabAvailable(Hurry,{}) && !CabAvailable(Cancel,{}));
  CHECK(CabAvailable(Up,{}) && CabAvailable(Down,{}));
  const auto change=TaxiHints(u"~PAD_LSTICK_UPDOWN~ ~INPUT_FRONTEND_ACCEPT~ ~INPUT_FRONTEND_CANCEL~ ~INPUT_VEH_EXIT~");
  CHECK(CabAvailable(Cancel,change) && !CabAvailable(Cancel,route));
  CHECK(std::string_view(StateIcon(Transit,From(transit,Cancel),ActionState{.taxi=true,.cab=change},false,false,0).symbol)=="arrow.uturn.backward");
  TaxiSpeed speed;
  Context taxi{};
  taxi.layout=Transit; taxi.taxiRide=true; taxi.vehicle=8; taxi.cab=route;
  CHECK(!speed.take(taxi));
  taxi.cab=ride;
  CHECK(speed.take(taxi) && !speed.take(taxi));
  speed.observe(Context{}); // pause
  speed.observe(taxi);
  CHECK(!speed.available(8) && !speed.take(taxi));
  taxi.cab=change; speed.observe(taxi);
  taxi.cab=ride; CHECK(!speed.take(taxi));
  Context street{}; street.layout=Foot; street.hud=CanAct;
  speed.observe(street); CHECK(speed.take(taxi));
  taxi.vehicle=9; speed.observe(taxi); CHECK(speed.take(taxi));
  taxi.vehicle=10; taxi.taxiRide=false; CHECK(!speed.take(taxi));
  ActionState state{};
  state.taxi=true;
  auto symbol=[&](Layout mode,Button b){return std::string_view(StateIcon(mode,b,state,false,false,0).symbol);};
  CHECK(symbol(Transit,From(transit,Left))!=symbol(Transit,From(transit,Right)));
  CHECK(symbol(Transit,From(transit,Up))!=symbol(Transit,From(transit,Down)));
  state.cab=route;
  const auto choose=symbol(Transit,From(transit,Accept));
  state.cab=ride;
  CHECK(choose!=symbol(Transit,From(transit,Accept)));
  for (auto l:{Road,Bike,Boat,Passenger,Pilot,Transit,Vehicle}) {
    state.rear=false; const auto viewIcon=symbol(l,From(vehicle,Camera));
    state.rear=true; CHECK(viewIcon!=symbol(l,From(vehicle,Camera)));
  }
  state.climb=true;
  CHECK(symbol(Foot,From(foot,Jump))=="figure.climbing");
  CHECK(std::string_view(StateIcon(Foot,From(foot,Jump),state,false,false,InFight).symbol)!="figure.climbing");
  CHECK(ZoomAxis(true,false)==-1 && ZoomAxis(false,true)==1 && ZoomAxis(true,true)==0);
  overlayActive=true; loading=false; aiming=true;
  scopeRequest=ZoomAxis(true,false); CHECK(ScopeInput()==-1);
  scopeRequest=ZoomAxis(false,true); CHECK(ScopeInput()==1);
  aiming=false; CHECK(!ScopeInput());
  aiming=true; loading=true; CHECK(!ScopeInput());
  loading=false; overlayActive=false; CHECK(!ScopeInput());
  scopeRequest=0; aiming=false; loading=true;
  CHECK(ZoomAvailable(true,true,true,Scope|CanAct));
  CHECK(!ZoomAvailable(false,true,true,Scope|CanAct) && !ZoomAvailable(true,true,false,Scope|CanAct));
  CHECK(!ZoomAvailable(true,false,true,Scope|CanAct) && !ZoomAvailable(true,true,true,Scope|CanAct|Disabled));
  for (auto a:{ScopeZoom,ZoomOut}) {
    CHECK(Visible(Foot,a,false,false,true,false,false,Scope|CanAct,false,false,true));
    CHECK(!Visible(Foot,a,false,false,true,false,false,Scope|CanAct));
  }
  CHECK(LookSlop(false,false)<10 && LookSlop(true,false)<=2 && LookSlop(true,true)<1);
  CHECK(Pan(.05,0,.016,756,true,true).x>.27);
  CHECK(Pan(.5,0,.016,756,true,true).x>.50);
  CHECK(Pan(1,0,.016,756,true,false).x>.63);
  CHECK(Pan(1,0,.016,756,false,false).x>.69);
  CHECK(Pan(2,0,.016,756,true,false).x>.76 && !Pan(2,0,.016,756,true,false).breakAway);
  CHECK(Pan(15,0,.016,756,true,true).breakAway);
  for (auto [aim,scope]:{std::pair{false,false},{true,false},{true,true}}) {
    const auto a=Pan(.4,-.6,1./60,756,aim,scope,12);
    const auto b=Pan(.8,-1.2,1./30,756,aim,scope,12);
    CHECK(a.x==b.x && a.y==b.y && a.x>0 && a.y<0);
    const auto c=Pan(200,200,.016,756,aim,scope);
    CHECK(std::hypot(c.x,c.y)<=1.000001);
    CHECK(Pan(0,0,.016,756,aim,scope).x==0);
  }
  CHECK(Pan(2,0,.016,756,false,false,200).x>.89);
  CHECK(Pan(2,0,.016,756,false,false,200).x==Pan(4,0,.032,756,false,false,200).x);

  for (auto mode : {Foot,Swim,Pilot,Road,Bike,Boat,Vehicle,DrivingPhone,Passenger,Transit}) {
    CHECK(StickStart(mode,.33,.61) && StickStart(mode,.01,.99));
    CHECK(!StickStart(mode,.331,.9) && !StickStart(mode,.2,.609));
  }
  CHECK(StickStart(Activity,.42,.3) && !StickStart(Activity,.6,.8));
  for (auto mode : {Menu,Utility,Scene}) CHECK(!StickStart(mode,.1,.9));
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
      CHECK(b.action!=WeaponCycle && b.action!=VehicleWeapon && (b.action!=LookBack || mode==Transit));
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
    for (Action a:{FlyUp,FlyDown,YawLeft,YawRight}) {
      CHECK(TransferToPhone(Pilot,FlightPhone,a,false));
      CHECK(TransferToPhone(FlightPhone,Pilot,a,false));
      CHECK(!TransferToPhone(Road,DrivingPhone,a,false));
      CHECK(!TransferToPhone(Pilot,Phone,a,false));
    }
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
  CHECK(ControlConfig(true,1)==0 && ControlConfig(true,0)==0);
  CHECK(ControlConfig(false,1)==1 && ControlConfig(false,0)==0);
  CHECK(!UnsafeExit(0,false) && !UnsafeExit(3,false) && UnsafeExit(3.01f,false));
  CHECK(UnsafeExit(0,true) && UnsafeExit(3,true) && UnsafeExit(NAN,false));
  CHECK(HoldTime(Use)==.45 && !GuardExit(Foot,Fast));
  for (Layout mode:{Pilot,Boat,Passenger,Road,Vehicle}) {
    CHECK(!GuardExit(mode,0) && GuardExit(mode,Fast));
    CHECK(ChangedOwner(mode,Use,{},{},0,Fast));
    CHECK(ChangedOwner(mode,Use,{},{},Fast,0));
    CHECK(!ChangedOwner(mode,Use,{},{},Fast,Fast));
    CHECK(std::string_view(StateIcon(mode,exitRide,{},false,false,Fast).en)=="Hold to exit");
    CHECK(std::string_view(StateIcon(mode,exitRide,{},false,false,0).en)!="Hold to exit");
  }
  CHECK(PhoneDriving(Bike) && PhoneDriving(Boat) && !PhoneDriving(Passenger));
  CHECK(KeepPedal(Gas) && !KeepPedal(DriveBy) && !KeepPedal(Use));
  CHECK(PlayMode(Context{Pilot},false)==Vehicle && PlayMode(Context{Swim},false)==Foot);
  CHECK(!Visible(Pilot,FlightFire,true,false,false,false,false,0));
  CHECK(Visible(Pilot,FlightFire,false,false,false,false,false,ArmedPilot));
  CHECK(!Visible(Foot,ScopeZoom,false,true,true,false,false,Scope|CanAct));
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
    CHECK(Visible(mode,DriveBy,false,true,false,false,false,GunReady)==(mode!=Passenger));
    CHECK(Visible(mode,DriveBy,false,true,false,false,false,PromptLB));
  }
  {
    PadMap map;
    for (bool buzzard:{false,true}) {
      const uint32_t flags=ArmedPilot|CanAct|SecondFire|(buzzard ? Secondary : 0u);
      HelpLayout hints{Pilot,Cue::None,flags,false,false,false,map};
      for (auto b:Buttons(Pilot))
        hints.visible[b.action]=Visible(Pilot,b.action,false,false,false,false,false,flags);
      CHECK(hints.visible[FlightFireRight] && hints.visible[AuxFireRight]==buzzard);
      CHECK(hints.resolve(u"PAD_X").first==(buzzard ? AuxFire : FlightFire));
      CHECK(hints.resolve(u"PAD_A").first==(buzzard ? FlightFire : Count));
      for (auto a:{FlightFireRight,AuxFireRight}) {
        CHECK(From(pilot,a).x>1366 && From(pilot,a).y>From(pilot,YawLeft).y);
        for (auto bad:{0u,SecondFire,flags&~SecondFire,flags|Disabled})
          CHECK(!Visible(Pilot,a,true,false,false,false,false,bad));
        for (auto mode:{Passenger,FlightPhone,Boat})
          CHECK(!Visible(mode,a,true,false,false,false,false,flags));
        if (a==AuxFireRight && !buzzard) continue;
        const auto left=a==AuxFireRight ? AuxFire : FlightFire;
        const auto icon=StateIcon(Pilot,From(pilot,a),{},false,false,flags);
        const auto original=StateIcon(Pilot,From(pilot,left),{},false,false,flags);
        CHECK(std::string_view(icon.symbol)==original.symbol && std::string_view(icon.pad)==original.pad);
        const int slot=buzzard && a==FlightFireRight ? 0 : 2;
        FlightAxes axes;
        bool down[Count]{};
        down[a]=true;
        CHECK(axes.pad(0,down,map,flags)[slot]==1);
        CHECK(axes.pad(.1,down,map,flags&~SecondFire)[slot]==0);
        down[left]=true;
        CHECK(axes.pad(.2,down,map,flags)[slot]==1);
        down[a]=false;
        CHECK(axes.pad(.3,down,map,flags)[slot]==1);
        down[left]=false;
        for (auto value:axes.pad(.4,down,map,flags)) CHECK(value==0);
        down[a]=true;
        std::swap(map.order[0],map.order[2]);
        auto output=axes.pad(.5,down,map,flags);
        CHECK(output[2-slot]==1 && output[slot]==0);
        std::swap(map.order[0],map.order[2]);
      }
    }
    // Independently specified standard pad slots A=0 and X=2.
    for (bool buzzard:{false,true}) {
      uint32_t flags=ArmedPilot|CanAct;
      if (buzzard) flags|=Secondary;
      HelpLayout guns{Pilot,Cue::None,flags,false,false,false,map};
      guns.visible[FlightFire]=true;
      guns.visible[AuxFire]=buzzard;
      CHECK(guns.resolve(u"INPUT_VEH_ATTACK2").first==(buzzard ? AuxFire : FlightFire));
      CHECK(guns.resolve(u"INPUT_VEH_HANDBRAKE_ALT").first==(buzzard ? FlightFire : Count));
      CHECK(guns.resolve(u"PAD_X").first==(buzzard ? AuxFire : FlightFire));
      CHECK(guns.resolve(u"PAD_A").first==(buzzard ? FlightFire : Count));
      auto gun=StateIcon(Pilot,From(pilot,FlightFire),{},false,false,flags);
      CHECK(std::string_view(gun.pad)==(buzzard ? "A" : "X"));
      FlightAxes axes;
      bool fire[Count]{};
      fire[FlyUp]=fire[YawLeft]=fire[FlightFire]=true;
      for (double t:{0.,.2,.5}) {
        auto pad=axes.pad(t,fire,map,flags);
        CHECK(pad[0]==buzzard && pad[2]==!buzzard && pad[4]==1 && pad[11]>0);
      }
      std::swap(map.order[0],map.order[2]);
      auto swapped=axes.pad(.6,fire,map,flags);
      CHECK(swapped[0]==!buzzard && swapped[2]==buzzard);
      CHECK(guns.resolve(buzzard ? u"PAD_X" : u"PAD_A").first==FlightFire);
      std::swap(map.order[0],map.order[2]);
      fire[FlightFire]=false;
      fire[AuxFire]=true;
      auto rockets=axes.pad(.7,fire,map,flags);
      CHECK(!rockets[0] && rockets[2]==buzzard);
      fire[FlightFire]=true;
      for (uint32_t unavailable:{0u,flags|Disabled}) {
        auto off=axes.pad(.8,fire,map,unavailable);
        CHECK(!off[0] && !off[2]);
      }
      fire[FlightFire]=fire[AuxFire]=fire[FlyUp]=fire[YawLeft]=false;
      for (double v:axes.pad(.9,fire,map,flags)) CHECK(!v);
    }
    for (Layout l:{Pilot,FlightPhone}) {
      HelpLayout help{l,Cue::None,CanAct,false,false,false,map};
      for (auto b:Buttons(l)) help.visible[b.action]=true;
      for (Action a:{FlyUp,FlyDown,YawLeft,YawRight}) {
        CHECK(help.visible[a] && Visible(l,a,false,false,false,false));
        CHECK(!Visible(l,a,true,false,false,false,false,Disabled));
        CHECK(!help.visible[ReservedCollective]);
        CHECK(OppositeFlight(OppositeFlight(a))==a);
      }
      CHECK(help.resolve(u"INPUT_VEH_FLY_THROTTLE_UP").first==FlyUp);
      CHECK(help.resolve(u"INPUT_VEH_FLY_THROTTLE_DOWN").first==FlyDown);
      CHECK(help.resolve(u"INPUT_VEH_FLY_YAW_LEFT").first==YawLeft);
      CHECK(help.resolve(u"INPUT_VEH_FLY_YAW_RIGHT").first==YawRight);
      CHECK(help.resolve(u"PAD_RT").first==FlyUp && help.resolve(u"PAD_LT").first==FlyDown);
      CHECK(help.resolve(u"PAD_LB").first==YawLeft && help.resolve(u"PAD_RB").first==YawRight);
      std::swap(map.order[10],map.order[11]);
      CHECK(help.resolve(u"PAD_RT").first==FlyDown && help.resolve(u"PAD_LT").first==FlyUp);
      std::swap(map.order[10],map.order[11]);
    }
    CHECK(From(pilot,FlyUp).x>From(pilot,FlyDown).x);
    CHECK(From(pilot,YawLeft).y>From(pilot,FlyDown).y);
    CHECK(From(pilot,YawRight).y>From(pilot,FlyUp).y);
    FlightAxes f;
    bool held[Count]{};
    held[FlyUp]=held[YawRight]=true;
    auto start=f.pad(0,held,map),mid=f.pad(.225,held,map),full=f.pad(.46,held,map);
    CHECK(start[11]==FlightAxes::impulse && start[11]<mid[11] && mid[11]<full[11]);
    CHECK(full[11]==1 && full[5]==1 && full[4]==0 && full[10]==0);
    held[FlyDown]=true;
    auto cancel=f.pad(.47,held,map);
    CHECK(cancel[10]==0 && cancel[11]==0 && cancel[5]==1);
    held[FlyUp]=false; held[YawLeft]=true;
    auto land=f.pad(.48,held,map);
    CHECK(land[10]==FlightAxes::impulse && land[11]==0 && !land[4] && !land[5]);
    held[YawRight]=false;
    std::swap(map.order[4],map.order[5]);
    std::swap(map.order[10],map.order[11]);
    auto remap=f.pad(1.,held,map);
    CHECK(remap[11]==1 && remap[5]==1 && !remap[4] && !remap[10]);
    held[FlyDown]=held[YawLeft]=false;
    for (double v:f.pad(1.1,held,map)) CHECK(v==0.);
    CHECK(f.sample(1.2,false,true)==-FlightAxes::impulse);
    CHECK(f.sample(2.,true,false)==FlightAxes::impulse);
    for (int fps:{30,60,120}) {
      FlightAxes test;
      for (int i=0;i<fps/5;++i) test.sample(double(i)/fps,true,false);
      CHECK(test.sample(.225,true,false)==mid[11]);
    }
  }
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
    burst={};
    CHECK(burst.allow(6,true,enemy));
    CHECK(!burst.allow(6.01,true,{}));
    CHECK(burst.allow(6.04,true,TargetState{88,true}));
    SoftPull pull;
    CHECK(!pull.sample(0,{},{.03,0},1.5,enemy,false,false).x);
    CHECK(pull.sample(.16,{},{.03,0},1.5,enemy,false,false).x>0);
    CHECK(pull.sample(.17,{},{.03,0},1.5,enemy,true,false).x>0);
    CHECK(pull.sample(.175,{-.4,0},{.03,0},1.5,enemy,true,false).x<0);
    const auto slow=pull.sample(.18,{-.6,0},{.03,0},1.5,enemy,false,false);
    CHECK(slow.x>-.6 && slow.x<0);
    CHECK(!pull.sample(.25,{},{.03,0},1.5,enemy,false,false).x);
    CHECK(pull.sample(.5,{1,0},{.03,0},1.5,enemy,false,true).x==1);
    CHECK(!pull.sample(.6,{},{.03,0},1.5,enemy,false,false).x);
    CHECK(!pull.sample(1,{},{.08,0},1.5,enemy,false,false).x);
    CHECK(!pull.sample(1.1,{},{.03,0},1.5,hidden,false,false).x);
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
  lock.issue(AimOrder{AimOrder::Fire});
  lock.finish(lock.read(),{},true);
  CHECK(lock.read().kind==AimOrder::Fire && lock.read().threatsOnly);
  lock.endFire();
  CHECK(lock.read().kind==AimOrder::Idle);
  lock.issue(AimOrder{AimOrder::Sector});
  lock.finish(lock.read(),Guide{true,false});
  CHECK(lock.read().turningFrames==1 && !lock.read().acquired);
  lock.finish(lock.read(),Guide{true,true});
  CHECK(lock.read().acquired && lock.read().turningFrames==0);
  CHECK(!AimAligned(.035f,0,true,true));
  CHECK(Correction(.01,.02,.7)==0 && Correction(-2,.02,.7)==-.7);
  for (auto [w,h] : {std::pair{1158.,756.}, {1024.,669.}, {1127.,710.}, {1014.,720.}, {1356.,970.}, {970.,670.}, {795.,361.}}) {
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
