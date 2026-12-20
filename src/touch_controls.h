#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <string>
#include <memory>

namespace touch {
// Only the UIKit overlay publishes touch intent. A physical pad can produce
// exactly the same LT value but must keep its own aim settings.
inline std::atomic<bool> overlayActive{false};
// The virtual pad is always authored against Standard. A physical
// controller keeps the saved selection, including future profile IDs.
constexpr uint32_t ControlConfig(bool virtualPad,uint32_t saved) {
  return virtualPad ? 0u : saved;
}
// Start hidden, before the first call from the game loop.
inline std::atomic<bool> loading{true};
inline bool HideControls(bool screen, bool menu, bool inGame) {
  return screen || (!menu && !inGame);
}
// 0112D778 is the game result used by the busted music, not the wanted level.
constexpr bool Busted(uint32_t result) { return result==2; }
inline std::atomic<bool> softCover{false}, protectedBurst{false}, touchAssist{false};
inline std::atomic<bool> openBurst{false}, switchAfterKill{true};
// A generation-tagged ped, never a guest pointer. Only for touch gun aim.
inline std::atomic<uint32_t> precisionTarget{UINT32_MAX};
inline std::atomic<float> touchAspect{1.5f};
inline std::atomic<bool> meleeHeld{false};
inline std::atomic<bool> fireBearingRequested{false};
inline std::atomic<bool> aiming{false}, firing{false}, freeAim{false};
inline std::atomic<bool> computerActive{false}, computerPressed{false};
inline std::atomic<uint32_t> computerHint{0}, policeHint{0}, policeHintAlt{0};
inline std::atomic<bool> running{false};
inline std::atomic<bool> panning{false}, phoneInput{false};
inline std::atomic<int> switchTarget{0};
// Negative narrows the field of view. This input is read only by the
// sniper camera, never by the walking, phone or radio controls.
inline std::atomic<int> scopeRequest{0};
inline int ScopeInput() {
  if (!overlayActive.load() || loading.load() || !aiming.load()) return 0;
  return scopeRequest.load();
}

// MAIN's phone softkey, distinct from the editor's EBEDEE32. The hook
// publishes a pulse, never a pointer to the localized text.
inline std::atomic<bool> captureLabel{false}, menuLabel{false};
constexpr bool IsPhoneCapture(uint32_t hash) { return hash==0x8B5F3A2Bu; }
// MAIN soft keys read through CText, independent of locale and audio volume.
inline std::atomic<bool> answerLabel{false}, hangUpLabel{false};
constexpr bool IsPhoneAnswer(uint32_t hash) {
  // Ignore alone is also used for invitations.
  return hash==0xDE16DCF0u || hash==0xCCADEAC4u;
}
struct Finder {
  uint32_t last=0;
  bool live=false;
  bool observe(uint32_t now,bool browsing,bool capture) {
    if (!browsing) { live=false; return false; }
    if (capture) { last=now; live=true; }
    if (now-last>280) live=false;
    return live;
  }
};

struct RingState {
  Finder answer, hangUp;
  bool sample(uint32_t now,bool visible,bool ongoing,bool tone,bool pickup,bool end) {
    // A real Answer prompt takes precedence over shared audio and call
    // flags. An explicit Hang Up overrides a trailing ringtone.
    if (!visible) { *this={}; return false; }
    if (pickup) hangUp={};
    else if (end) answer={};
    const bool incoming=answer.observe(now,!ongoing || pickup,pickup);
    const bool outgoing=hangUp.observe(now,!pickup,end);
    return incoming || (!ongoing && tone && !outgoing);
  }
};

// The script announces its mini-game before the input switch. Store only
// the type, never a pointer to the script thread.
enum class ActivityType { Generic, Bowling, Pool, Hockey, Wrestling, Drinking, Dancing, Golf, Cards, Champagne, Darts, Puzzle,
                          Interview, CageEntry, CageContinue, CageBet, CageSide, PlatformLeft, PlatformRight, Climbing, Truck, DeckAim };
inline ActivityType ScriptActivity(std::string_view name) {
  if (name=="puzzle" || name=="qub3d") return ActivityType::Puzzle;
  if (name=="tenpinbowl") return ActivityType::Bowling;
  if (name=="darts" || name=="darts_game") return ActivityType::Darts;
  if (name=="pool_game") return ActivityType::Pool;
  if (name=="air_hockey") return ActivityType::Hockey;
  if (name=="arm_wrestling") return ActivityType::Wrestling;
  if (name=="drinking") return ActivityType::Drinking;
  if (name=="dancing" || name=="dance" || name=="busstop" || name=="bus_stop") return ActivityType::Dancing;
  if (name=="golf" || name=="golf_game") return ActivityType::Golf;
  if (name=="hi_lo" || name=="hilo" || name=="hi_lo_cards" || name=="hilocrd") return ActivityType::Cards;
  if (name=="champagne" || name=="drink_off") return ActivityType::Champagne;
  return ActivityType::Generic;
}
inline std::atomic<ActivityType> currentActivity{ActivityType::Generic};
inline std::atomic<uint32_t> activitySession{0};

enum HudFlag : uint32_t {
  Radar=1, Messages=2, Weapons=4, CarWeapons=8, CanCover=16, CanPick=32,
  CityMap=64, InCover=128, CanAct=256, Brick=512
};
// Decode only the controller parser's bounded copy. SavePrompt consumes
// the original units, including locale-specific font bits.
struct CommandText {
  char16_t data[601];
  explicit CommandText(const char16_t* text) {
    size_t i=0;
    for (;i<600 && text[i];++i) {
      const auto u=text[i];
      data[i]=u>=0x8020 && u<=0x807e ? u-0x8000 : u;
    }
    data[i]=0;
  }
};
// Fingerprint the translated prompt with the same font-bit normalization as the HUD.
inline uint32_t PromptKey(const char16_t* text) {
  const CommandText decoded(text);
  uint32_t key=2166136261u;
  for (auto c:std::u16string_view(decoded.data)) key=(key^uint32_t(c))*16777619u;
  return decoded.data[0] ? key : 0;
}
// Cache only the active translation of known help labels. Matching a
// command token alone cannot distinguish nitro, cinematic and mission focus.
enum class Cue { None, Nitro, Focus, Snack, Hail, Intercom, Lift, Ladder,
                 PullUp, BoardTrain, TrainSkip, TrainExit, DartAim, DartThrow, PoolShot, PoolAim,
                 StandLB, StandLT, PoliceBack, BatTrigger, BatCamera, TrainDuck, GangStats, ResetCar, PuzzlePower,
                 Interview, CageEntry, CageContinue, CageBet, CageSide, PlatformLeft, PlatformRight,
                 DanceMove, Spray, PipeAttack, Truck, CableRide, Hotwire, StandDeck, DeckAim, DeckFocus, HiLo,
                 BowlLength, BowlReady, BowlRelease, BowlSpin, Again, ContinueGame,
                 PoolStart, DartSkip, DartScore, DartSpeed, DartSteady, HockeyPlay,
                 WrestleStart, WrestleRound, WrestleBack, WrestlePlay, GolfSwing, GolfButton,
                 GolfZoom, DanceStart, DanceBeat, Shake, Drink, Sit,
                 Files, Binoculars, ActivateLift, ClubStart, ClubEnd, PlayDarts,
                 PlayPool, PlayBowling, PlayHockey, PlayPuzzle };
constexpr bool StandCue(Cue c) { return c==Cue::StandLB || c==Cue::StandLT; }
struct CueEntry { uint32_t label; Cue cue; std::atomic<uint32_t> key{0}; };
inline CueEntry cues[]={
  {0x0CA1210F,Cue::BowlReady},{0xE88BD8C9,Cue::BowlSpin},
  {0xCB85F9F0,Cue::Truck},{0xD9A3DA29,Cue::Truck},{0x1833A330,Cue::Truck},
  {0x0ED18790,Cue::DartSkip},{0x52ED989D,Cue::DartThrow},{0x7497BEA5,Cue::DartSpeed},
  {0x2F8CF527,Cue::DartSteady},{0x4BBBE2F1,Cue::PoolStart},{0x4E0A6F1B,Cue::ContinueGame},
  {0x617BA8FF,Cue::PoolAim},{0x2722BBF3,Cue::PoolAim},
  {0xEC1ACF4F,Cue::BowlLength},{0x9D19E403,Cue::BowlLength},{0x4051CF18,Cue::BowlReady},
  {0x113070D6,Cue::BowlRelease},{0x22F81465,Cue::BowlSpin},{0xF0B9ADC5,Cue::Again},
  {0x5B50FB44,Cue::Again},{0xFF5B8EEE,Cue::Again},{0xB07DA5FE,Cue::Again},
  {0x61F10B14,Cue::Again},{0x4CEFBC09,Cue::Again},{0xC40072AE,Cue::Again},
  {0xBF2FCABE,Cue::ContinueGame},{0x50AC3076,Cue::ContinueGame},{0x7AEDBD19,Cue::ContinueGame},
  {0x88725822,Cue::ContinueGame},{0x3447AFCE,Cue::ContinueGame},{0x6FAB2688,Cue::ContinueGame},
  {0x82F4961A,Cue::PoolStart},{0x6026FAB3,Cue::DartSkip},{0x0A2B0607,Cue::DartScore},
  {0xDBFCAE47,Cue::DartScore},{0x982CC0C6,Cue::DartSpeed},{0x1B5C1B45,Cue::DartSteady},
  {0x2E001EF6,Cue::HockeyPlay},{0xEDE1466F,Cue::WrestleStart},{0x28423B38,Cue::WrestleRound},
  {0x673337F5,Cue::WrestleRound},{0xFAF5E098,Cue::WrestleRound},{0x99BE1E2A,Cue::WrestleBack},
  {0xA89DBBE9,Cue::WrestlePlay},{0xFFFCC825,Cue::GolfSwing},{0x203C8BFC,Cue::GolfSwing},
  {0x3BEE40DF,Cue::GolfButton},{0x445E5377,Cue::GolfButton},{0x0EF6E6F5,Cue::GolfZoom},
  {0x13B3EF8F,Cue::GolfZoom},{0x0560A5BB,Cue::DanceStart},{0x2E79F579,Cue::DanceStart},
  {0x0BEC145B,Cue::DanceBeat},{0x2931CF6D,Cue::DanceBeat},{0xEC3E443E,Cue::DanceBeat},
  {0x25BA7F09,Cue::Shake},{0xDD607F9F,Cue::Shake},{0x0F785285,Cue::Drink},
  {0xA605D81B,Cue::Drink},{0x8EED47CC,Cue::Sit},{0xA79BEF5F,Cue::Sit},
  {0xF12F0280,Cue::Files},{0xF1A9A8B7,Cue::Binoculars},{0x75587D02,Cue::ActivateLift},
  {0x46462BD2,Cue::ActivateLift},{0xCC900C15,Cue::ActivateLift},{0x5CDFFBEB,Cue::ClubStart},
  {0xBA218E09,Cue::ClubEnd},{0x65FAAD49,Cue::PlayDarts},{0x1E1F3BFE,Cue::PlayDarts},
  {0x6001FA07,Cue::PlayDarts},{0x1403524A,Cue::PlayDarts},{0x56698BA6,Cue::PlayDarts},
  {0x21745B97,Cue::PlayDarts},{0x83EA4295,Cue::PlayDarts},{0xCBAA3F21,Cue::PlayDarts},
  {0xD9F9B62A,Cue::PlayDarts},{0x335F34AF,Cue::PlayDarts},{0xC1F1C6C4,Cue::PlayDarts},
  {0x9687BD40,Cue::PlayPool},{0xD7670B3D,Cue::PlayPool},{0x258AA783,Cue::PlayPool},
  {0xF2DBC226,Cue::PlayPool},{0x95008671,Cue::PlayPool},{0xA30E228C,Cue::PlayPool},
  {0xF052BD14,Cue::PlayPool},{0xBE90D991,Cue::PlayPool},{0x57598B1C,Cue::PlayPool},
  {0x6A14B092,Cue::PlayPool},{0x72CF4207,Cue::PlayPool},{0xA0680F43,Cue::PlayBowling},
  {0xCEE994ED,Cue::PlayBowling},{0x2092908B,Cue::PlayHockey},{0x214EB29A,Cue::PlayPuzzle},
  {0x9E3698A7,Cue::Hotwire},{0x2CFE5FC6,Cue::StandDeck},
  {0x3A317A2C,Cue::DeckAim},{0x8D8C4201,Cue::DeckAim},{0x26495260,Cue::DeckAim},
  {0x99CC2E84,Cue::DeckFocus},{0x973875AE,Cue::HiLo},
  {0x0DFDCC56,Cue::PullUp},{0x1933CE09,Cue::PullUp},{0x286041DE,Cue::PullUp},
  {0x56631D43,Cue::Truck},{0x6590BB9E,Cue::Truck},{0x79E2E442,Cue::Truck},
  {0x0EA2E098,Cue::TrainDuck},{0xF3E319BA,Cue::TrainDuck},
  {0xB7F8BACB,Cue::Interview},{0x83ED23EF,Cue::Interview},
  {0x151E9404,Cue::CageEntry},{0x40B13F69,Cue::CageEntry},
  {0xE2048BE6,Cue::CageEntry},{0xE7839A63,Cue::CageEntry},
  {0xA6F6AB33,Cue::CageContinue},{0x802FFB8C,Cue::CageBet},{0x84F4BE88,Cue::CageBet},
  {0x56C9DC6E,Cue::CageSide},{0xABBD1C10,Cue::CageSide},
  {0xDD25E345,Cue::PlatformRight},{0x639DD98D,Cue::PlatformLeft},
  {0x7A0F066F,Cue::PlatformLeft},{0x5EE926FA,Cue::PlatformLeft},
  {0xDC31242C,Cue::DanceMove},{0x56BBE10F,Cue::Spray},{0x01A0C819,Cue::Spray},
  {0x1FBC2DFD,Cue::PipeAttack},
  {0x8711B1E6,Cue::PoliceBack},{0x0DEFD172,Cue::BatTrigger},{0xB2449A1D,Cue::BatCamera},
  {0x292440A4,Cue::TrainDuck},{0xDCB8733B,Cue::TrainDuck},
  {0x54582E68,Cue::GangStats},{0x2B4B0F5F,Cue::ResetCar},{0x6DB4A5E9,Cue::PuzzlePower},
  // MAIN, BRUCIE3 (French Tom), FRANCI2 (Goldberg) and TBoGT MUM1.
  // BRUCIE3 also has a distinct controller prompt asking for LT.
  {0xDF8C6E32,Cue::StandLB},{0x09CB8B22,Cue::StandLT},{0xEEE71485,Cue::StandLB},
  {0x9204C431,Cue::StandLB},{0xD59FEE84,Cue::StandLB},{0xE466B14E,Cue::StandLB},
  {0x12AB08C4,Cue::Nitro},{0xE487B866,Cue::Nitro},{0xDD31B69C,Cue::Nitro},
  {0xDC5E1CD8,Cue::Focus},{0xDF2EB092,Cue::Focus},{0x0AC0095A,Cue::Focus},
  {0x8B36A1EF,Cue::Focus},{0xD02E529B,Cue::Focus},{0x5ADC14AF,Cue::Focus},
  {0xA107F95D,Cue::Focus},{0xBC99006F,Cue::Focus},{0xCFE0A0E6,Cue::Focus},
  {0xF7443246,Cue::Snack},{0xF2D1D23E,Cue::Hail},{0x675D9C7E,Cue::Hail},
  {0xB99DA0D5,Cue::Intercom},{0xCC7A6FA5,Cue::Lift},{0xDB2D3069,Cue::Lift},
  {0x10E65C46,Cue::Ladder},{0xE9965FD5,Cue::Ladder},
  {0xBCF7EA6F,Cue::PullUp},{0x7FD0949E,Cue::PullUp},
  {0xD9015242,Cue::BoardTrain},{0xA04B4216,Cue::BoardTrain},
  {0xCCA59AF1,Cue::CableRide},{0x788DE419,Cue::CableRide},{0x349EF9C6,Cue::TrainSkip},
  {0xD91FF1B8,Cue::TrainExit},{0x430DFE8C,Cue::TrainExit},
  {0x58B60D0F,Cue::DartAim},{0x5AFDD9F2,Cue::DartThrow},{0xCC241A42,Cue::DartThrow},
  {0x102AB08C,Cue::PoolShot},{0x2222547B,Cue::PoolAim},{0x4471DB71,Cue::PoolAim}
};
// Accept only a complete rendered value in place of a GXT argument.
// Match every literal (including all control tags) and reject extra markup.
inline bool ExpandedHelp(std::u16string_view form,std::u16string_view shown) {
  if (form.size()>=600 || shown.size()>=600) return false;
  bool inserted=false;
  while (!form.empty()) {
    if (form.size()<3 || form[0]!=u'~' || form[2]!=u'~' ||
        !(form[1]==u'a' || (form[1]>=u'1' && form[1]<=u'9'))) {
      if (shown.empty() || shown.front()!=form.front()) return false;
      form.remove_prefix(1); shown.remove_prefix(1);
      continue;
    }
    const bool numeric=form[1]!=u'a';
    form.remove_prefix(3);
    // Use the next complete literal as the delimiter. Adjacent
    // substitutions are ambiguous, so leave those to the native renderer.
    size_t next=0;
    for (;next<form.size();++next)
      if (form[next]==u'~' && next+2<form.size() && form[next+2]==u'~' &&
          (form[next+1]==u'a' || (form[next+1]>=u'1' && form[next+1]<=u'9'))) break;
    if (!next && !form.empty()) return false;
    const auto count=form.empty() ? shown.size() : shown.find(form.substr(0,next));
    if (!count || count>160) return false;
    bool digit=false;
    for (char16_t ch:shown.substr(0,count)) {
      if (ch==u'~' || ch<32 || ch>=0x8000) return false;
      if (ch>=u'0' && ch<=u'9') digit=true;
      else if (numeric && ch!=u'-' && ch!=u'.' && ch!=u',' && ch!=u' ') return false;
    }
    if (numeric && !digit) return false;
    inserted=true;
    shown.remove_prefix(count);
  }
  return inserted && shown.empty();
}
struct LocalizedForm {
  uint32_t label;
  Cue cue;
  std::shared_ptr<const std::u16string> text;
};
inline LocalizedForm variableHelp[]={
  {0x617BA8FF,Cue::PoolAim,{}},{0x2722BBF3,Cue::PoolAim,{}},{0x4E0A6F1B,Cue::ContinueGame,{}},
  {0x50AC3076,Cue::ContinueGame,{}},{0x7AEDBD19,Cue::ContinueGame,{}},
  {0x88725822,Cue::ContinueGame,{}},
  {0x973875AE,Cue::HiLo,{}},{0x56C9DC6E,Cue::CageSide,{}},
  {0x2222547B,Cue::PoolAim,{}},{0x4471DB71,Cue::PoolAim,{}}
};
inline void RememberCue(uint32_t label,const char16_t* text) {
  for (auto& e:cues) if (e.label==label) {
    const auto key=PromptKey(text);
    if (e.key.exchange(key)==key) return;
    for (auto& item:variableHelp) if (label==item.label)
      std::atomic_store(&item.text,std::make_shared<const std::u16string>(CommandText(text).data));
    return;
  }
}
inline Cue HelpCue(const char16_t* text) {
  if (!text[0]) return Cue::None;
  const auto key=PromptKey(text);
  for (auto& e:cues) if (key && e.key.load()==key) return e.cue;
  const CommandText normalized(text);
  for (auto& item:variableHelp)
    if (auto form=std::atomic_load(&item.text); form && ExpandedHelp(*form,normalized.data))
      return item.cue;
  return Cue::None;
}
// Track localized terminal-only HUD messages by the same keys used by
// the game. A stale exit message must never turn into an outdoor pickup.
struct TerminalExit {
  uint32_t label;
  std::atomic<uint32_t> key{0};
};
inline TerminalExit terminalExits[]={
  {0x9AC78535u},{0x3317050Au},{0x93930840u},{0x04740CCCu},{0x71B6FF56u},
  {0xE0C34740u},{0x072F52A6u},{0x8711B1E6u},{0x926B80EDu}
};
inline bool LogoutPrompt(const char16_t* text) {
  if (!*text) return false;
  const auto key=PromptKey(text);
  for (auto& e:terminalExits) if (key && e.key.load()==key) return true;
  return false;
}
inline void RememberTerminal(uint32_t label,const char16_t* text) {
  for (auto& e:terminalExits)
    if (label==e.label && text && *text) e.key=PromptKey(text);
  if (label==0xC84685C7u) computerHint=PromptKey(text);
  if (label==0x2DB70308u) policeHint=PromptKey(text);
  if (label==0xC1828F2Du) policeHintAlt=PromptKey(text);
}
inline bool ComputerPrompt(const char16_t* text,bool police) {
  const auto key=PromptKey(text);
  return key && (police ? key==policeHint.load() || key==policeHintAlt.load() : key==computerHint.load());
}
inline bool PickupPrompt(const char16_t* text) {
  if (LogoutPrompt(text)) return false;
  const CommandText decoded(text);
  const std::u16string_view prompt(decoded.data);
  return prompt.find(u"~INPUT_PICKUP~")!=prompt.npos || prompt.find(u"~PAD_LB~")!=prompt.npos;
}
constexpr uint32_t ModelHash(std::string_view name) {
  uint32_t h=0;
  for (char c:name) {
    h+=uint8_t(c>='A' && c<='Z' ? c+32 : c);
    h+=h<<10;
    h^=h>>6;
  }
  h+=h<<3;
  h^=h>>11;
  return h+(h<<15);
}
enum class Weapon { Melee, Gun, Other, Thrown, Object };
constexpr bool Throwable(Weapon w) { return w==Weapon::Thrown || w==Weapon::Object; }
// The held model is shared by guns, melee weapons and pickups. Only
// WEAPON_OBJECT (00B3F610) represents a throwable prop in SPECIAL.
constexpr uint32_t objectType = 0x2e;
constexpr Weapon Classify(uint32_t slot, uint32_t type=0) {
  if (slot<2) return Weapon::Melee;
  if (slot<=5) return Weapon::Gun;
  if (slot==8) return Weapon::Thrown;
  if (slot==9 && type==objectType) return Weapon::Object;
  return Weapon::Other;
}
struct Equipment {
  Weapon kind=Weapon::Other;
  bool canSwitch=false;
  uint32_t current=0;
  bool pack=false;
  bool tapAim(bool enabled=true) const { return enabled && (kind==Weapon::Gun || kind==Weapon::Melee); }
  uint32_t buttons(bool vehicle,bool ballad=false) const {
    if (vehicle) return CarWeapons; // X also controls the headlights.
    return (canSwitch || (ballad && pack)) && kind!=Weapon::Object ? Weapons : 0;
  }
};

constexpr int16_t Trigger(bool down) { return down ? 32767 : -32768; }

// Scale from the landscape reference. Anchor the stick at initial contact.
inline double StickRadius(double height) { return std::clamp(height * 146. / 1512., 44., 105.); }
struct Stick { double x, y; };
inline Stick Move(double x, double y, double radius) {
  const double length = std::hypot(x,y);
  if (!length) return {};
  const double scale = 1. / std::max(radius,length);
  return {x * scale, y * scale};
}

// Shorter right-stick travel for quick reversals. The script continues
// to own strength, timing and the result of each attempt.
inline Stick ActivityStick(ActivityType type,double x,double y,double radius,bool zoom=false) {
  switch (type) {
    case ActivityType::PlatformRight: return Move(0,y,radius);
    case ActivityType::Golf: return zoom ? Move(x,0,radius) : Move(0,y,radius*.72);
    case ActivityType::Dancing: return Move(x,y,radius*.62);
    case ActivityType::Champagne: return Move(x,y,radius*.72);
    case ActivityType::Wrestling: return Move(x,0,radius*.48);
    case ActivityType::Bowling: return Move(x,y,radius*.76);
    case ActivityType::Pool: return Move(x,y,radius*1.12);
    case ActivityType::Hockey: return Move(x,y,radius*.7);
    default: return Move(x,y,radius);
  }
}

// Centre = normal full press. Slide down to feather a trigger.
inline double Pressure(double travel,double radius) {
  return std::clamp(1.-std::max(0.,travel-6.)/std::max(48.,radius*2),0.,1.);
}
inline int16_t TriggerAxis(double value) {
  return int16_t(std::lround(65535.*std::clamp(value,0.,1.))-32768);
}

enum class Strike { None, Punch, Kick };
struct Combat {
  bool latched = false, doubleTap = false, explicitKick = false;
  double started = -1, until = -1;
  double fireAt = 0, releaseAim = -1;
  bool firing = false;
  struct Output { bool aim, fire; Strike strike; };

  void begin(double now, Weapon weapon, bool autoAim, bool alreadyAiming, bool kick = false) {
    const bool melee = weapon == Weapon::Melee;
    if (melee && !kick && !explicitKick && !doubleTap && started >= 0 &&
        now-started <= .32) {
      doubleTap = true;
      until = started + .61;
      return;
    }
    if (melee && doubleTap && now < until && !kick) return;
    // A quick press must survive the transition into aim. Give a new
    // tap a real trigger-up interval instead of merging semi-auto shots.
    const bool retrigger = firing && now<until && !melee;
    firing = false;
    const bool prepare = Throwable(weapon) || (weapon==Weapon::Gun && autoAim);
    fireAt = now + (prepare && !alreadyAiming ? (Throwable(weapon) ? .18 : .10) :
                    retrigger ? .055 : 0.);
    started = now;
    explicitKick = melee && kick;
    doubleTap = false;
    until = melee ? now+.33 : fireAt+(Throwable(weapon) ? .17 : weapon==Weapon::Gun ? .145 : .10);
  }
  Output sample(double now, Weapon weapon, bool autoAim, bool aim, bool attack, bool target = false, bool guarding = false) {
    const bool melee = weapon == Weapon::Melee;
    const bool assist = autoAim && weapon == Weapon::Gun;
    const bool targeting = latched || aim;
    if (melee && guarding) started = until = -1;
    const double age = now - started;
    const bool active = started >= 0 && (attack || now < until);
    if (!active) started = -1;
    const bool fire = active && !melee && now>=fireAt;
    if (firing && !fire && Throwable(weapon)) releaseAim=now+.16;
    firing=fire;
    // A held fist repeats punches. Only a live unarmed lock can use X
    // (otherwise jump). The separate counter button owns Y only during a live lock.
    Strike strike = Strike::None;
    if (active && melee && age >= .085) {
      constexpr double period = .39;
      const int index = int((age-.085)/period);
      if (std::fmod(age-.085,period) < .115) {
        if (explicitKick) strike = target ? Strike::Kick : Strike::None;
        else if (target && doubleTap && index==1) strike = Strike::Kick;
        else strike = Strike::Punch;
      }
    }
    return {targeting || (active && (melee || assist || Throwable(weapon))) || now<releaseAim, fire, strike};
  }
};

// HUD's current UTF-16 help text (008ABA20). Match the save prompt by
// fingerprint of GXT entry 9899E5EE across the seven stock languages.
// Custom translations still have the permanent Y button.
inline bool SavePrompt(const char16_t* message) {
  uint32_t hash = 2166136261u;
  for (unsigned i = 0; i < 96 && message[i]; ++i)
    hash = (hash ^ message[i]) * 16777619u;
  switch (hash) {
    case 0x7079740c: case 0xe89800a4: case 0x46d74f4a: case 0x5a27d717:
    case 0xd3a91c12: case 0x6ab822e1: case 0xcc15b54f: return true;
    default: return false;
  }
}
}  // namespace touch
