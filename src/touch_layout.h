#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace touch {
enum Layout { Foot, Vehicle, Menu, Phone };
enum Action {
  Attack, Aim, Sprint, Jump, Use, Pickup, Cover, Reload, Crouch, WeaponCycle, RawTrigger,
  Pause, Call, Gas, Brake, Handbrake, Horn, LookBack, Camera, Radio, DriveBy,
  SteerLeft, SteerRight, Up, Down, Left, Right, Accept, Cancel, Prev, Next, Close, Nav, More, DriveByLeft, DriveByRight, VehicleWeapon, Dial, Count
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
constexpr Button foot[] = {
    {Attack, 2578, 577, 122, "burst.fill", "Fire", "Огонь", "RT"},
    {Aim, 2360, 577, 92, "viewfinder", "Aim", "Прицел", "LT"},
    {Sprint, 2560, 250, 146, "figure.run", "Run", "Бег", "A"},
    {Jump, 1920, 885, 88, "figure.jumprope", "Jump", "Прыжок", "X"},
    {Use, 2578, 885, 119, "hand.tap.fill", "Action", "Действие", "Y"},
    {Pickup, 2140, 885, 86, "hand.raised.fill", "Pick up", "Взять", "LB"},
    {Cover, 2360, 885, 88, "shield.fill", "Cover", "Укрытие", "RB"},
    {Reload, 2302, 250, 88, "arrow.triangle.2.circlepath", "Reload", "Перезарядка", "B"},
    {Crouch, 2110, 250, 75, "figure.cooldown", "Crouch", "Присесть", "LS"},
    {WeaponCycle, 2570, 1450, 109, "arrow.left.arrow.right", "Weapon", "Оружие", "↔"},
    {RawTrigger, 1920, 250, 70, "circle.inset.filled", "Trigger", "Курок", "RT"},
    toolsPause, toolsCall, toolsMore, fallback};
constexpr Button vehicle[] = {
    {Gas, 2565, 250, 144, "pedal.accelerator.fill", "Gas", "Газ", "RT"},
    {Brake, 2300, 250, 144, "pedal.brake.fill", "Brake", "Тормоз", "LT"},
    {Handbrake, 2578, 577, 120, "parkingsign.circle.fill", "Handbrake", "Ручник", "RB"},
    {Use, 2360, 885, 119, "car.side.arrowtriangle.up.fill", "Exit", "Выйти", "Y"},
    {Horn, 2600, 1175, 82, "horn.fill", "Horn", "Гудок", "LS"},
    {Radio, 1160, 1920, 80, "radio.fill", "Radio", "Радио", "↔"},
    {LookBack, 2578, 885, 119, "car.fill", "Look back", "Назад", "RS"},
    {Camera, 2600, 1450, 82, "video.fill", "Camera", "Камера", "⧉"},
    {DriveBy, 2350, 577, 95, "scope", "Fire", "Огонь", "LB"},
    {DriveByLeft, 166, 577, 120, "arrow.up.left", "Fire left", "Огонь влево", "LB"},
    {DriveByRight, 412, 577, 120, "arrow.up.right", "Fire right", "Огонь вправо", "LB"},
    {SteerLeft, 161, 250, 144, "chevron.left", "Left", "Влево", ""},
    {SteerRight, 426, 250, 144, "chevron.right", "Right", "Вправо", ""},
    {VehicleWeapon, 2390, 1450, 98, "arrow.left.arrow.right", "Weapon", "Оружие", "X"},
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
    {Jump, 2150, 586, 90, "square", "Option", "Опция", "X"}, pauseButton, navButton};
constexpr Button phone[] = {
    {Dial, 1038, 1210, 99, "circle.grid.3x3.fill", "Dial", "Набор", "↑"},
    {Up, 1366, 911, 85, "chevron.up", "Up", "Вверх", ""},
    {Down, 1366, 455, 85, "chevron.down", "Down", "Вниз", ""},
    {Left, 1130, 683, 85, "chevron.left", "Left", "Влево", ""},
    {Right, 1602, 683, 85, "chevron.right", "Right", "Вправо", ""},
    {Accept, 1226, 179, 110, "phone.fill", "OK", "Выбор", ""},
    {Cancel, 1506, 179, 110, "phone.down.fill", "Back", "Назад", ""},
    {Close, 1780, 179, 90, "xmark", "Close", "Закрыть", ""},
    {Nav, 340, 1920, 64, "gamecontroller.fill", "Play", "Игра", ""},
    {More, 560, 1920, 64, "dpad.fill", "Keys", "Кнопки", ""}, pauseButton};

inline std::span<const Button> Buttons(Layout mode) {
  switch (mode) {
    case Foot: return foot;
    case Vehicle: return vehicle;
    case Phone: return phone;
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
  double x = b.x*width/2732.;
  if (mode==Vehicle && b.x<800 && b.y<1550) x = b.x*pitch;
  if ((mode==Vehicle || mode==Foot) && b.x>1800) x = width-(2732-b.x)*pitch;
  return {std::clamp(x, r, width - r),
          std::clamp((2048 - b.y) * height / 2048., r, height - r), r};
}
}  // namespace touch
