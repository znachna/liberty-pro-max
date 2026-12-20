#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace touch {
enum Layout { Foot, Vehicle, Menu, Phone, Road, Bike, Boat, Pilot, Passenger, Transit, Swim, Activity, DrivingPhone, Scene, Utility, FlightPhone, Parachute, EpisodeActivity, LayoutCount };
constexpr bool Driver(Layout m) { return m==Road || m==Bike || m==Boat; }
constexpr bool Chasing(Layout m) { return Driver(m) || m==Passenger; }
constexpr bool Riding(Layout m) { return Chasing(m) || m==Pilot || m==Transit || m==Vehicle; }
constexpr bool PhoneView(Layout m) { return m==Phone || m==DrivingPhone || m==FlightPhone; }
enum Action {
  Attack, Aim, Sprint, Jump, Use, Pickup, Cover, Reload, Crouch, WeaponCycle, RawTrigger,
  Pause, Call, Gas, Brake, Handbrake, Horn, LookBack, Camera, Radio, DriveBy,
  SteerLeft, SteerRight, Up, Down, Left, Right, Accept, Cancel, Prev, Next, Close, Nav, More, DriveByLeft, DriveByRight, VehicleWeapon, Dial, TrackAim, ReservedCollective, Skip, FlightFire, ScopeZoom, AuxFire, Deploy, CutAway, AirLeft, AirRight, Flare, AirCamera, AirMode, BatLeft, BatRight, Nitro, Detonate, Cannon,
  ClickLeft, ClickRight, CounterPunch, Hurry, Photo, Keyboard, Bindings, FocusView, RadioPower, FreeAim, ZoomOut,
  // Action numbers are saved in TouchPositionsV1. Leave the old stick slot unused.
  FlyDown, FlyUp, YawLeft, YawRight, FlightFireRight, AuxFireRight, Count
};
constexpr Action FlightSource(Action a) {
  return a==FlightFireRight ? FlightFire : a==AuxFireRight ? AuxFire : a;
}
constexpr bool FlightWeapon(Action a) {
  return FlightSource(a)==FlightFire || FlightSource(a)==AuxFire;
}
constexpr Action flightWeapons[]={FlightFire,AuxFire,FlightFireRight,AuxFireRight};
constexpr bool FlightButton(Action a) { return a>=FlyDown && a<=YawRight; }
constexpr bool LiftButton(Action a) { return a==FlyUp || a==FlyDown; }
constexpr Action OppositeFlight(Action a) {
  return a==FlyUp ? FlyDown : a==FlyDown ? FlyUp :
         a==YawLeft ? YawRight : a==YawRight ? YawLeft : Count;
}

// Use the old overlay's diameter scale. Coordinates are in the usable
// landscape area, measured from bottom left. Keep the radar unobstructed.
struct Button {
  Action action;
  int x, y, size;
  const char *symbol, *en, *ru, *pad;
};
constexpr Button pauseButton{Pause, 130, 1920, 60, "pause.fill", "Menu", "Меню", ""};
constexpr Button navButton{Nav, 340, 1920, 64, "dpad.fill", "D-pad", "Кнопки", ""};
constexpr Button moreButton{More, 340, 1920, 64, "ellipsis", "More", "Ещё", ""};
// In gameplay the top left belongs to the radar. Keep the three small
// controls together above the help text, away from weapon and cash.
constexpr Button toolsPause{Pause, 612, 1920, 60, "pause.fill", "Menu", "Меню", ""};
constexpr Button toolsMore{More, 794, 1920, 64, "ellipsis", "More", "Ещё", ""};
constexpr Button toolsCall{Call, 976, 1920, 66, "phone.fill", "Phone", "Телефон", "↑"};
constexpr Button fallback{Nav, 612, 1630, 64, "dpad.fill", "D-pad", "Кнопки", ""};
constexpr Button missionDown{Down,1220,1630,82,"info.circle.fill","More info","Подробнее","↓"};
constexpr Button detonator{Detonate,166,885,96,"dot.radiowaves.left.and.right","Detonate","Подрыв","↓"};
constexpr Button clickLeft{ClickLeft,920,915,84,"l.joystick.press.down.fill","Left stick click","Нажать левый стик","LS"};
constexpr Button clickRight{ClickRight,1812,915,84,"r.joystick.press.down.fill","Right stick click","Нажать правый стик","RS"};
constexpr Button bindings{Bindings,1200,1920,69,"gamecontroller.fill","Controller mapping","Назначения кнопок",""};
constexpr Button keyboard{Keyboard,1435,1920,76,"keyboard","Type","Клавиатура",""};
constexpr Button cinema{FocusView,1750,1190,85,"film","Cinematic / focus","Кино / фокус","B"};
constexpr Button radioPower{RadioPower,1410,1920,76,"power","Radio off","Выключить радио","↓"};
// Keep the reference button (and its editor key) when a seat changes position.
constexpr Button At(Button b,int x,int y) {
  b.x=x;
  b.y=y;
  return b;
}
constexpr double TrainerX(Layout mode) { return mode==Foot ? .254 : .60; }
constexpr float HelpTextX(Layout mode,bool radar) {
  if (radar && mode==Foot) return .097f;
  if (radar && (Driver(mode) || mode==Vehicle)) return .13f;
  return .045f;
}
constexpr Button foot[] = {
    {FreeAim,2140,577,82,"viewfinder.circle","Free aim (hold)","Свободный прицел","LT½"},
    {CounterPunch,1900,577,90,"hand.raised.fingers.spread.fill","Alternate punch","Второй удар","Y"},
    {Camera,2578,1175,82,"video.fill","View","Сменить вид","⧉"},
    missionDown,detonator,{AirMode,976,1630,78,"umbrella.fill","Parachute","Парашют",""},
    {Attack, 2578, 577, 122, "burst.fill", "Fire", "Огонь", "RT"},
    {Aim, 2360, 577, 92, "viewfinder", "Aim", "Прицел", "LT"},
    {Sprint, 2560, 250, 146, "figure.run", "Run", "Бег", "A"},
    {Jump, 2302, 250, 98, "figure.jumprope", "Jump", "Прыжок", "X"},
    {Use, 2578, 885, 119, "hand.tap.fill", "Action", "Действие", "Y"},
    {Pickup, 2140, 885, 86, "hand.raised.fill", "Pick up", "Взять", "LB"},
    {Cover, 2360, 885, 88, "shield.fill", "Cover", "Укрытие", "RB"},
    {Reload, 1920, 885, 88, "arrow.triangle.2.circlepath", "Reload", "Перезарядка", "B"},
    {RawTrigger, 1920, 250, 70, "circle.inset.filled", "Trigger", "Курок", "RT"},
    {ZoomOut,2140,1175,90,"minus.magnifyingglass","Zoom out","Отдалить","−"},
    {ScopeZoom,2360,1175,90,"plus.magnifyingglass","Zoom","Зум","RS"},
    At(toolsPause,318,1920), At(toolsCall,115,1240), At(toolsMore,510,1920), fallback};
constexpr Button viewButton{Camera,2600,1450,82,"video.fill","Camera","Камера","⧉"};
constexpr Button driverView=At(viewButton,166,1100);
constexpr Button driverCinema=At(cinema,166,840);
constexpr Button vehicle[] = {
  radioPower,driverCinema,
    {Gas, 2565, 250, 144, "pedal.accelerator.fill", "Gas", "Газ", "RT"},
    {Brake, 2300, 250, 144, "pedal.brake.fill", "Brake", "Тормоз", "LT"},
    {Handbrake, 2565, 577, 120, "parkingsign.circle.fill", "Handbrake", "Ручник", "RB"},
    {Use, 2565, 885, 119, "car.side.arrowtriangle.up.fill", "Exit", "Выйти", "Y"},
    {Horn, 2565, 1175, 82, "horn.fill", "Horn", "Гудок", "LS"},
    {Radio, 1160, 1920, 80, "radio.fill", "Radio", "Радио", "↔"},
    driverView,
    {DriveByLeft, 166, 577, 120, "arrow.up.left", "Fire left", "Огонь влево", "LB"},
    {DriveByRight, 412, 577, 120, "arrow.up.right", "Fire right", "Огонь вправо", "LB"},
    {SteerLeft, 161, 250, 144, "chevron.left", "Left", "Влево", ""},
    {SteerRight, 426, 250, 144, "chevron.right", "Right", "Вправо", ""},
    toolsPause, toolsCall, toolsMore, fallback};
constexpr Button menu[] = {
    {Up, 430, 755, 92, "chevron.up", "Up", "Вверх", ""},
    {Down, 430, 243, 92, "chevron.down", "Down", "Вниз", ""},
    {Left, 180, 500, 92, "chevron.left", "Left", "Влево", ""},
    {Right, 680, 500, 92, "chevron.right", "Right", "Вправо", ""},
    {Accept, 2480, 380, 135, "checkmark", "OK", "Да", "A"},
    {Cancel, 2140, 265, 115, "xmark", "Back", "Назад", "B"},
    {Prev, 1030, 166, 75, "chevron.backward.2", "Prev", "Назад", "LB"},
    {Next, 1660, 166, 75, "chevron.forward.2", "Next", "Далее", "RB"},
    {Use, 2480, 725, 90, "hand.tap.fill", "Action", "Выбор", "Y"},
    {Jump, 2150, 586, 90, "square", "Option", "Опция", "X"}, {Pause,130,1920,60,"play.fill","Resume","Продолжить",""}, navButton};
constexpr Button utility[] = {
      {Up, 1366, 911, 85, "chevron.up", "Up", "Вверх", ""},
    {Down, 1366, 455, 85, "chevron.down", "Down", "Вниз", ""},
    {Left, 1130, 683, 85, "chevron.left", "Left", "Влево", ""},
    {Right, 1602, 683, 85, "chevron.right", "Right", "Вправо", ""},
    {Accept, 1226, 179, 110, "checkmark", "OK", "Выбор", ""},
    {Cancel, 1506, 179, 110, "arrow.backward", "Back", "Назад", ""},
      {Nav, 340, 1920, 64, "gamecontroller.fill", "Play", "Игра", ""},
    pauseButton};

// Keep V1 enum values and position keys unchanged. Each of the following
// profiles has its own editor page. Pick existing button definitions by id.
template<size_t N> constexpr Button From(const Button (&list)[N], Action a) {
  for (auto b:list) if (b.action==a) return b;
  return {};
}
constexpr Button exitRide{Use,2578,1175,94,"rectangle.portrait.and.arrow.right","Exit","Выйти","Y"};
constexpr Button trackAim{TrackAim,2300,577,101,"scope","Target","Цель",""};
constexpr Button rideFire{DriveBy,166,577,117,"burst.fill","Fire","Огонь","LB"};
constexpr Button brakeLever{Handbrake,2565,577,109,"parkingsign.circle.fill","Handbrake","Ручник","RB"};
constexpr Button horn{Horn,2565,1175,88,"speaker.wave.2.fill","Horn","Сигнал","LS"};
constexpr Button secondaryFire{DriveByRight,2565,577,112,"burst.fill","Fire","Огонь","LB"};
constexpr Button driverExit=At(exitRide,2565,885);
constexpr Button driverAim=At(trackAim,2300,885);
constexpr Button driverFire=At(secondaryFire,2300,577);
constexpr Button driverDetonate=At(detonator,420,885);
constexpr Button road[] = {
  missionDown,
  radioPower,driverCinema,
  driverDetonate,
  {BatLeft,166,1360,99,"arrow.left.circle.fill","Swing left","Бита влево","X"},
  {BatRight,420,1360,99,"arrow.right.circle.fill","Swing right","Бита вправо","B"},
  {Nitro,2010,577,89,"flame.fill","Nitro / focus","Нитро / фокус","B"},
  {Cannon,420,577,104,"scope","APC cannon","Пушка БТР","LB"},
  From(vehicle,Gas),From(vehicle,Brake),From(vehicle,SteerLeft),From(vehicle,SteerRight),
  brakeLever,horn,driverExit,driverView,From(vehicle,Radio),
  {Accept,2010,1175,90,"a.circle","Action","Действие","A"},
  {Cancel,2010,885,90,"b.circle","Back","Назад","B"},
  driverAim,rideFire,driverFire,toolsPause,toolsCall,toolsMore,fallback};
constexpr Button boat[] = {
  radioPower,driverCinema,
  driverDetonate,
  From(vehicle,Gas),From(vehicle,Brake),From(vehicle,SteerLeft),From(vehicle,SteerRight),
  driverExit,driverView,
  From(vehicle,Radio),driverAim,rideFire,driverFire,toolsPause,toolsCall,toolsMore,fallback};
constexpr Button pilot[] = {
  radioPower,cinema,
  {FlyDown,2300,250,134,"arrow.down","Descend","Снижение","LT"},
  {FlyUp,2565,250,134,"arrow.up","Ascend","Подъём","RT"},
  {YawLeft,2300,577,118,"arrow.counterclockwise","Turn left","Поворот влево","LB"},
  {YawRight,2565,577,118,"arrow.clockwise","Turn right","Поворот вправо","RB"},
  {FlightFire,166,577,121,"burst.fill","Miniguns","Пулемёты","X"},
  {AuxFire,166,885,98,"bolt.fill","Secondary","Доп.","X"},
  {FlightFireRight,2565,885,121,"burst.fill","Miniguns","Пулемёты","X"},
  {AuxFireRight,2300,885,98,"bolt.fill","Secondary","Доп.","X"},
  {TrackAim,2220,1175,95,"scope","Bearing","Курс",""},exitRide,
  viewButton,From(vehicle,Radio),toolsPause,toolsCall,toolsMore,fallback};
constexpr Button passenger[] = {
  missionDown,
  radioPower,cinema,
  {Brake,2010,250,89,"l2.button.roundedbottom.horizontal","Aim","Прицел","LT"},
  {Gas,166,250,103,"r2.button.roundedbottom.horizontal","Passenger fire","Огонь пассажира","RT"},
  detonator,
  trackAim,rideFire,secondaryFire,exitRide,viewButton,From(vehicle,Radio),
  {Accept,2550,250,128,"checkmark","OK","Выбор","A"},
  {Cancel,2300,250,98,"arrow.backward","Back","Назад","B"},
  toolsPause,toolsCall,toolsMore,fallback};
constexpr Button transit[] = {
  radioPower,fallback,
  {LookBack,2578,885,97,"arrow.uturn.backward.circle.fill","Look behind","Смотреть назад","RS"},
  {Hurry,2020,250,92,"forward.fill","Hurry","Поторопить","X"},
  exitRide,viewButton,{Accept,2550,250,128,"checkmark","OK","Выбор","A"},
  {Cancel,2300,250,98,"arrow.backward","Back","Назад","B"},
  {Up,430,755,92,"chevron.up","Up","Вверх",""},{Down,430,243,92,"chevron.down","Down","Вниз",""},
  From(menu,Left),From(menu,Right),From(vehicle,Radio),
  toolsPause,toolsCall,toolsMore};
constexpr Button swim[] = {
  {Sprint,2560,250,146,"figure.pool.swim","Swim","Плыть","A"},
  {Jump,2578,577,122,"arrow.up.to.line","Climb","Вылезти","X"},
  {Use,2578,885,119,"sailboat.fill","Board","Сесть","Y"},
  From(foot,Pickup),toolsPause,toolsCall,toolsMore,fallback};
constexpr Button activity[] = {
  clickLeft,clickRight,keyboard,bindings,
  From(menu,Accept),From(menu,Cancel),From(menu,Jump),From(menu,Use),
  From(menu,Up),From(menu,Down),From(menu,Left),From(menu,Right),
  From(menu,Prev),From(menu,Next),
  {Gas,2480,1050,90,"r2.button.roundedbottom.horizontal","RT","RT",""},
  {Brake,2150,920,90,"l2.button.roundedbottom.horizontal","LT","LT",""},
  viewButton,toolsPause,toolsMore,fallback};
// Append profiles so TouchPositionsV1 keys of older releases stay stable.
constexpr Button parachute[] = {
  {Deploy,2550,580,131,"umbrella.fill","Open chute","Раскрыть","A"},
  {AirLeft,2010,250,104,"arrow.turn.up.left","Left brake","Левый тормоз","LT"},
  {Flare,2280,250,110,"arrow.down.to.line","Both brakes","Оба тормоза","LT+RT"},
  {AirRight,2550,250,104,"arrow.turn.up.right","Right brake","Правый тормоз","RT"},
  {AirCamera,2550,885,90,"video.fill","Hold camera","Ракурс","B"},
  {CutAway,2550,1450,75,"scissors","Hold to detach","Удержи для отцепки","Y"},
  {Prev,2010,580,86,"l1.button.roundedbottom.horizontal","Alt left","Доп. лев.","LB"},
  {Next,2280,580,86,"r1.button.roundedbottom.horizontal","Alt right","Доп. прав.","RB"},
  {ClickLeft,2010,885,86,"smoke.fill","Smoke trail","Дымовой след","LS"},
  {Camera,2280,885,86,"camera.fill","Alt camera","Доп. вид","⧉"},
  {AirMode,976,1630,78,"arrow.uturn.backward","Return","Вернуться",""},
  toolsMore,toolsPause
};
// Face buttons follow the diamond in the Bus Stop prompts.
constexpr Button episodeActivity[] = {
  clickLeft,clickRight,keyboard,bindings,
  {Accept,2280,210,106,"a.circle.fill","Confirm","Выбор","A"},
  {Jump,2010,510,106,"x.circle.fill","Left","Влево","X"},
  {Cancel,2550,510,106,"b.circle.fill","Right","Вправо","B"},
  {Use,2280,810,106,"y.circle.fill","Upper","Вверх","Y"},
  {Prev,166,1175,85,"rectangle.portrait.and.arrow.right","Leave","Выйти","LB"},
  {Next,420,1175,85,"r1.button.roundedbottom.horizontal","RB","RB",""},
  {Brake,2140,1120,95,"l2.button.roundedbottom.horizontal","LT","LT",""},
  {Gas,2470,1120,95,"r2.button.roundedbottom.horizontal","RT","RT",""},
  From(menu,Up),From(menu,Down),From(menu,Left),From(menu,Right),
  viewButton,toolsPause,toolsMore,fallback
};
// The phone stays at the game's bottom right. Positions below are cells
// relative to the centre key. The pad is shared across all phone contexts.
constexpr Button phone[] = {
  {Up,0,-1,70,"chevron.up","Up","Вверх",""},
  {Down,0,1,70,"chevron.down","Down","Вниз",""},
  {Left,-1,0,70,"chevron.left","Left","Влево",""},
  {Right,1,0,70,"chevron.right","Right","Вправо",""},
  {Accept,0,0,77,"checkmark","Select","Выбор",""},
  {Cancel,1,1,72,"arrow.backward","Back","Назад",""},
  {Dial,-1,1,72,"circle.grid.3x3.fill","Dial","Набор",""},
  {Close,-1,-1,72,"xmark.circle.fill","Close phone","Убрать телефон","↓"},
  {Photo,1,-1,72,"camera.aperture","Take photo","Снять фото","A"},toolsPause};
constexpr auto drivingPhone=std::to_array<Button>({
  From(vehicle,Gas),From(vehicle,Brake),From(vehicle,SteerLeft),From(vehicle,SteerRight),
  phone[0],phone[1],phone[2],phone[3],phone[4],phone[5],phone[6],phone[7],phone[8],toolsPause});
constexpr auto flightPhone=std::to_array<Button>({
  From(pilot,FlyDown),From(pilot,FlyUp),From(pilot,YawLeft),From(pilot,YawRight),
  phone[0],phone[1],phone[2],phone[3],phone[4],phone[5],phone[6],phone[7],phone[8],toolsPause});
constexpr Button scene[] = {{Skip,2520,240,100,"forward.end.fill","Skip","Пропуск","A"},toolsPause};

inline std::span<const Button> Buttons(Layout mode) {
  switch (mode) {
    case Foot: return foot;
    case Vehicle: return vehicle;
    case Road: case Bike: return road;
    case Pilot: return pilot;
    case Boat: return boat;
    case Passenger: return passenger;
    case Transit: return transit;
    case Swim: return swim;
    case Activity: return activity;
    case Parachute: return parachute;
    case EpisodeActivity: return episodeActivity;
    case DrivingPhone: return drivingPhone;
    case Scene: return scene;
    case Phone: return phone;
    case FlightPhone: return flightPhone;
    case Utility: return utility;
    default: return menu;
  }
}
struct Position { double x, y, radius; };
inline Position Place(Layout mode, const Button& b, double width, double height, bool onFoot=true) {
  const double r = std::max(22., b.size * std::min(width / 2732., height / 2048.));
  // Anchor the outer controls to the edges. Keep spacing independent
  // of the screen aspect ratio, including the narrowest iPad layout.
  const double unit = std::min(width/2732.,height/2048.);
  const double pitch = std::max(45./182.,unit*1.135);
  if (PhoneView(mode) && b.action!=Pause && !FlightButton(b.action) &&
      b.x>=-1 && b.x<=1) {
    const double step=std::max(49.,unit*168.);
    // The passenger and swimmer also use Phone. Only lower the walking pad.
    const double centre=mode==Phone && onFoot
        ? std::min(height*.815,height-step-std::max(22.,77*unit)-12.)
        : height*(mode==Phone ? .64 : mode==FlightPhone ? .49 : .565);
    return {width*.665+b.x*step,centre+b.y*step,r};
  }
  // Leave the real handset and its soft keys visible, even when driving.
  if (mode==DrivingPhone && (b.action==Gas || b.action==Brake))
    return {width*.77-r-(b.action==Brake ? 2*r+7 : 0),height*.885,r};
  if (mode==FlightPhone && FlightButton(b.action)) {
    // Stay to the left of the handset, below its navigation buttons.
    const double radius=std::max(22.,unit*115);
    const double gap=2*radius+7;
    const bool left=b.action==FlyDown || b.action==YawLeft;
    return {width*.77-radius-(left ? gap : 0),height-radius-6-(LiftButton(b.action) ? 0 : gap),radius};
  }
  double x = b.x*width/2732.;
  const bool episode=mode==Parachute || mode==EpisodeActivity;
  if ((Riding(mode) || mode==DrivingPhone || episode || b.action==Detonate) && b.x<800 && b.y<1550) x = b.x*pitch;
  if ((Riding(mode) || mode==Foot || mode==DrivingPhone || mode==Swim || episode) && b.x>1800) x = width-(2732-b.x)*pitch;
  return {std::clamp(x, r, width - r),
          std::clamp((2048 - b.y) * height / 2048., r, height - r), r};
}
}  // namespace touch
