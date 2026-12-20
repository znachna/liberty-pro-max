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
  SteerLeft, SteerRight, Up, Down, Left, Right, Accept, Cancel, Prev, Next, Close, Nav, More, DriveByLeft, DriveByRight, VehicleWeapon, Dial, TrackAim, Collective, Skip, FlightFire, ScopeZoom, AuxFire, Deploy, CutAway, AirLeft, AirRight, Flare, AirCamera, AirMode, BatLeft, BatRight, Nitro, Detonate, Cannon, Count
};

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
constexpr Button detonator{Detonate,166,885,96,"dot.radiowaves.left.and.right","Detonate","Подрыв","↓"};
constexpr Button foot[] = {
    detonator,{AirMode,976,1630,78,"umbrella.fill","Parachute","Парашют",""},
    {Attack, 2578, 577, 122, "burst.fill", "Fire", "Огонь", "RT"},
    {Aim, 2360, 577, 92, "viewfinder", "Aim", "Прицел", "LT"},
    {Sprint, 2560, 250, 146, "figure.run", "Run", "Бег", "A"},
    {Jump, 1920, 885, 88, "figure.jumprope", "Jump", "Прыжок", "X"},
    {Use, 2578, 885, 119, "hand.tap.fill", "Action", "Действие", "Y"},
    {Pickup, 2140, 885, 86, "hand.raised.fill", "Pick up", "Взять", "LB"},
    {Cover, 2360, 885, 88, "shield.fill", "Cover", "Укрытие", "RB"},
    {Reload, 2302, 250, 88, "arrow.triangle.2.circlepath", "Reload", "Перезарядка", "B"},
    {Crouch, 2110, 250, 75, "figure.cooldown", "Crouch", "Присесть", "LS"},
    {RawTrigger, 1920, 250, 70, "circle.inset.filled", "Trigger", "Курок", "RT"},
    {ScopeZoom,2140,577,90,"plus.magnifyingglass","Zoom","Зум","RS"},
    toolsPause, toolsCall, toolsMore, fallback};
constexpr Button vehicle[] = {
    {Gas, 2565, 250, 144, "pedal.accelerator.fill", "Gas", "Газ", "RT"},
    {Brake, 2300, 250, 144, "pedal.brake.fill", "Brake", "Тормоз", "LT"},
    {Handbrake, 2578, 577, 120, "parkingsign.circle.fill", "Handbrake", "Ручник", "RB"},
    {Use, 2360, 885, 119, "car.side.arrowtriangle.up.fill", "Exit", "Выйти", "Y"},
    {Horn, 2600, 1175, 82, "horn.fill", "Horn", "Гудок", "LS"},
    {Radio, 1160, 1920, 80, "radio.fill", "Radio", "Радио", "↔"},
    {Camera, 2600, 1450, 82, "video.fill", "Camera", "Камера", "⧉"},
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
constexpr Button brakeLever{Handbrake,2300,885,109,"parkingsign.circle.fill","Handbrake","Ручник","RB"};
constexpr Button horn{Horn,2300,1175,88,"speaker.wave.2.fill","Horn","Сигнал","LS"};
constexpr Button secondaryFire{DriveByRight,2565,577,112,"burst.fill","Fire","Огонь","LB"};
constexpr Button road[] = {
  detonator,
  {BatLeft,166,1175,99,"arrow.left.circle.fill","Swing left","Бита влево","X"},
  {BatRight,420,1175,99,"arrow.right.circle.fill","Swing right","Бита вправо","B"},
  {Nitro,2010,577,89,"flame.fill","Nitro / focus","Нитро / фокус","B"},
  {Cannon,420,577,104,"scope","APC cannon","Пушка БТР","LB"},
  From(vehicle,Gas),From(vehicle,Brake),From(vehicle,SteerLeft),From(vehicle,SteerRight),
  brakeLever,horn,exitRide,From(vehicle,Camera),From(vehicle,Radio),
  {Accept,2010,1175,90,"a.circle","Action","Действие","A"},
  {Cancel,2010,885,90,"b.circle","Back","Назад","B"},
  trackAim,rideFire,secondaryFire,toolsPause,toolsCall,toolsMore,fallback};
constexpr Button boat[] = {
  detonator,
  From(vehicle,Gas),From(vehicle,Brake),exitRide,From(vehicle,Camera),
  From(vehicle,Radio),trackAim,rideFire,secondaryFire,toolsPause,toolsCall,toolsMore,fallback};
constexpr Button pilot[] = {
  {Collective,2400,385,260,"arrow.up.and.down.and.arrow.left.and.right","Lift / turn","Тяга / курс",""},
  {FlightFire,166,577,121,"burst.fill","Fire","Огонь","A"},
  {AuxFire,166,885,98,"bolt.fill","Secondary","Доп.","X"},
  {TrackAim,2220,1175,95,"scope","Bearing","Курс",""},exitRide,
  From(vehicle,Camera),From(vehicle,Radio),toolsPause,toolsCall,toolsMore,fallback};
constexpr Button passenger[] = {
  detonator,
  trackAim,rideFire,secondaryFire,exitRide,From(vehicle,Camera),From(vehicle,Radio),
  {Accept,2550,250,128,"checkmark","OK","Выбор","A"},
  {Cancel,2300,250,98,"arrow.backward","Back","Назад","B"},
  toolsPause,toolsCall,toolsMore,fallback};
constexpr Button transit[] = {
  exitRide,From(vehicle,Camera),{Accept,2550,250,128,"checkmark","OK","Выбор","A"},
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
  From(menu,Accept),From(menu,Cancel),From(menu,Jump),From(menu,Use),
  From(menu,Up),From(menu,Down),From(menu,Left),From(menu,Right),
  From(menu,Prev),From(menu,Next),
  {Gas,2480,1050,90,"r2.button.roundedbottom.horizontal","RT","RT",""},
  {Brake,2150,920,90,"l2.button.roundedbottom.horizontal","LT","LT",""},
  From(vehicle,Camera),toolsPause,toolsMore,fallback};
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
  {Camera,2280,885,86,"camera.fill","Alt camera","Доп. вид","⧉"},
  {AirMode,976,1630,78,"arrow.uturn.backward","Return","Вернуться",""},
  toolsMore,toolsPause
};
// Face buttons follow the diamond in the Bus Stop prompts.
constexpr Button episodeActivity[] = {
  {Accept,2280,210,106,"a.circle.fill","Confirm","Выбор","A"},
  {Jump,2010,510,106,"x.circle.fill","Left","Влево","X"},
  {Cancel,2550,510,106,"b.circle.fill","Right","Вправо","B"},
  {Use,2280,810,106,"y.circle.fill","Upper","Вверх","Y"},
  {Prev,166,1175,85,"rectangle.portrait.and.arrow.right","Leave","Выйти","LB"},
  {Next,420,1175,85,"r1.button.roundedbottom.horizontal","RB","RB",""},
  {Brake,2140,1120,95,"l2.button.roundedbottom.horizontal","LT","LT",""},
  {Gas,2470,1120,95,"r2.button.roundedbottom.horizontal","RT","RT",""},
  From(menu,Up),From(menu,Down),From(menu,Left),From(menu,Right),
  From(vehicle,Camera),toolsPause,toolsMore,fallback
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
  toolsPause};
constexpr auto drivingPhone=std::to_array<Button>({
  From(vehicle,Gas),From(vehicle,Brake),From(vehicle,SteerLeft),From(vehicle,SteerRight),
  phone[0],phone[1],phone[2],phone[3],phone[4],phone[5],phone[6],toolsPause});
constexpr auto flightPhone=std::to_array<Button>({
  From(pilot,Collective),phone[0],phone[1],phone[2],phone[3],phone[4],phone[5],phone[6],toolsPause});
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
inline Position Place(Layout mode, const Button& b, double width, double height) {
  const double r = std::max(22., b.size * std::min(width / 2732., height / 2048.));
  // Anchor the outer controls to the edges. Keep spacing independent
  // of the screen aspect ratio, including the narrowest iPad layout.
  const double unit = std::min(width/2732.,height/2048.);
  const double pitch = std::max(45./182.,unit*1.135);
  if (PhoneView(mode) && b.action!=Pause && b.action!=Collective &&
      b.x>=-1 && b.x<=1) {
    const double step=std::max(49.,unit*168.);
    return {width*.665+b.x*step,height*(mode==Phone ? .64 : mode==FlightPhone ? .49 : .565)+b.y*step,r};
  }
  // Leave the real handset and its soft keys visible, even when driving.
  if (mode==DrivingPhone && (b.action==Gas || b.action==Brake))
    return {width*.77-r-(b.action==Brake ? 2*r+7 : 0),height*.885,r};
  if (mode==FlightPhone && b.action==Collective)
    return {width*.77-r,height-r-6,r};
  double x = b.x*width/2732.;
  const bool episode=mode==Parachute || mode==EpisodeActivity;
  if ((Riding(mode) || mode==DrivingPhone || episode || b.action==Detonate) && b.x<800 && b.y<1550) x = b.x*pitch;
  if ((Riding(mode) || mode==Foot || mode==DrivingPhone || mode==Swim || episode) && b.x>1800) x = width-(2732-b.x)*pitch;
  return {std::clamp(x, r, width - r),
          std::clamp((2048 - b.y) * height / 2048., r, height - r), r};
}
}  // namespace touch
