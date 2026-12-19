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
  SteerLeft, SteerRight, Up, Down, Left, Right, Accept, Cancel, Prev, Next, Close, Nav, More, Count
};

// Use the old overlay's diameter scale. Coordinates are in the usable
// landscape area, measured from bottom left. Keep the radar unobstructed.
struct Button {
  Action action;
  int x, y, size;
  const char *symbol, *en, *ru, *pad;
};
constexpr Button pauseButton{Pause, 130, 1920, 60, "pause.fill", "Menu", "Меню", ""};
constexpr Button phoneButton{Call, 2602, 1920, 70, "phone.fill", "Phone", "Телефон", "↑"};
constexpr Button navButton{Nav, 340, 1920, 64, "dpad.fill", "D-pad", "Кнопки", ""};
constexpr Button moreButton{More, 340, 1920, 64, "ellipsis", "More", "Ещё", ""};
constexpr Button fallback{Nav, 340, 1590, 64, "dpad.fill", "D-pad", "Кнопки", ""};
constexpr Button foot[] = {
    {Attack, 2595, 588, 124, "scope", "Fire", "Огонь", "RT"},
    {Aim, 2270, 588, 95, "viewfinder", "Aim", "Прицел", "LT"},
    {Sprint, 2570, 250, 149, "figure.run", "Run", "Бег", "A"},
    {Jump, 2320, 901, 88, "figure.jumprope", "Jump", "Прыжок", "X"},
    {Use, 2210, 240, 90, "hand.tap.fill", "Action", "Действие", "Y"},
    {Pickup, 2120, 910, 86, "hand.raised.fill", "Pick up", "Взять", "LB"},
    {Cover, 2610, 1070, 85, "shield.fill", "Cover", "Укрытие", "RB"},
    {Reload, 1920, 527, 85, "arrow.clockwise", "Reload", "Зарядить", "B"},
    {Crouch, 1930, 185, 75, "figure.cooldown", "Crouch", "Присесть", "LS"},
    {WeaponCycle, 2570, 1450, 109, "arrow.left.arrow.right", "Weapon", "Оружие", "↔"},
    {RawTrigger, 1660, 170, 70, "circle.inset.filled", "Trigger", "Курок", "RT"},
    pauseButton, {Call, 560, 1920, 66, "phone.fill", "Phone", "Телефон", "↑"}, moreButton, fallback};
constexpr Button vehicle[] = {
    {Gas, 2530, 268, 151, "chevron.up.2", "Gas", "Газ", "RT"},
    {Brake, 2175, 268, 135, "chevron.down.2", "Brake", "Тормоз", "LT"},
    {Handbrake, 2460, 642, 112, "parkingsign.circle.fill", "Handbrake", "Ручник", "RB"},
    {Use, 2550, 1450, 105, "rectangle.portrait.and.arrow.right", "Exit", "Выйти", "Y"},
    {Horn, 640, 672, 82, "speaker.wave.2.fill", "Horn", "Гудок", "LS"},
    {Radio, 2355, 1910, 80, "radio.fill", "Radio", "Радио", "↔"},
    {LookBack, 1810, 199, 82, "arrow.uturn.backward", "Look back", "Назад", "RS"},
    {Camera, 2240, 1460, 75, "video.fill", "Camera", "Камера", "⧉"},
    {DriveBy, 2150, 622, 95, "scope", "Fire", "Огонь", "LB"},
    {SteerLeft, 663, 267, 139, "arrowtriangle.left.fill", "Left", "Влево", ""},
    {SteerRight, 995, 267, 139, "arrowtriangle.right.fill", "Right", "Вправо", ""},
    {Jump, 935, 652, 79, "lightbulb.fill", "Lights", "Фары", "X"},
    pauseButton, phoneButton, moreButton, fallback};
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
inline Position Place(const Button& b, double width, double height) {
  const double r = std::max(22., b.size * std::min(width / 2732., height / 2048.));
  return {std::clamp(b.x * width / 2732., r, width - r),
          std::clamp((2048 - b.y) * height / 2048., r, height - r), r};
}
}  // namespace touch
