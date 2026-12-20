#pragma once
#include "touch_actions.h"
#include <vector>

namespace touch {
// UIKit acknowledges a fully laid out message. Only then may the game
// move its original offscreen. Never write the text used by scripts.
inline std::atomic<uint64_t> preparedHelp{0};
inline std::u16string_view DisplayedHelp(std::u16string_view requested,std::u16string_view shown) {
  // The game fills card names and amounts. Do not manufacture a value or
  // splice an old message into the next one during a HUD crossfade.
  return requested==shown || ExpandedHelp(requested,shown) ? shown : std::u16string_view{};
}
struct HelpFeed {
  std::shared_ptr<const HelpMessage> current;
  uint64_t sequence=0;
  Layout layout=Menu;
  Cue cue=Cue::None;
  ActivityType activity=ActivityType::Generic;
  uint32_t session=0;
  void sample(Context& c,std::u16string_view text,float y,bool russian) {
    if (text.empty() || text.size()>=600 ||
        (text.find(u"~PAD_")==text.npos && text.find(u"~INPUT_")==text.npos &&
         text.find(u"~ACCEPT~")==text.npos && text.find(u"~CANCEL~")==text.npos)) {
      current.reset();
    } else if (!current || current->text!=text || current->y!=y || current->russian!=russian ||
               layout!=c.layout || cue!=c.cue || activity!=c.activity || session!=c.session) {
      layout=c.layout; cue=c.cue; activity=c.activity; session=c.session;
      current=std::make_shared<HelpMessage>(HelpMessage{std::u16string(text),++sequence,y,russian});
    }
    c.help=current;
    c.helpReplaced=current && preparedHelp.load()==current->serial;
  }
};

struct HintKeys {
  Action first=Count,second=Count;
};
using HintTag=std::u16string_view;
// Slot indices in PadMap, also used to send the actual virtual pad events.
inline int PadSlot(Action a,uint32_t hud=0) {
  if (FlightWeapon(a)) return FlightWeaponSlot(a,hud);
  switch (EpisodeKey(a)) {
    case Skip: case Sprint: case Accept: return 0;
    case FocusView: case Reload: case Cancel: return 1;
    case Hurry: case Jump: case VehicleWeapon: return 2;
    case CounterPunch: case Use: return 3;
    case YawLeft: case Pickup: case Prev: case DriveBy: case DriveByLeft: case DriveByRight: return 4;
    case YawRight: case Cover: case Next: case Handbrake: return 5;
    case ClickLeft: case Crouch: case Horn: return 6;
    case ClickRight: case ScopeZoom: case LookBack: return 7;
    case Camera: return 8;
    case Pause: return 9;
    case FlyDown: case Aim: case Brake: return 10;
    case FlyUp: case Attack: case Gas: case RawTrigger: return 11;
    default: return -1;
  }
}

struct HelpLayout {
  Layout mode;
  Cue cue;
  uint32_t hud;
  bool taxi,photo,optic;
  const PadMap& map;
  std::array<bool,Count> visible{};
  ActivityType activity=ActivityType::Generic;
  bool melee=false,conversation=false;
  PhonePage page=PhonePage::Unknown;
  HintKeys resolve(HintTag t) const {
    auto single=[&](Action a)->HintKeys {
      return a!=Count && visible[a] ? HintKeys{a} : HintKeys{};
    };
    auto both=[&](Action a,Action b)->HintKeys {
      return visible[a] && visible[b] ? HintKeys{a,b} : HintKeys{};
    };
    if (StandCue(cue)) {
      if ((cue==Cue::StandLT && t==u"PAD_LT") ||
          (cue==Cue::StandLB && (t==u"PAD_LB" || t==u"INPUT_PICKUP")))
        return single(StandSlot(mode,cue));
      return {};
    }
    const bool foot=mode==Foot;
    const bool exitCover=RunExits(mode,hud);
    const bool cab=mode==Transit && taxi;
    if (cab && t==u"PAD_LSTICK_UPDOWN") return both(Up,Down);
    if (cab && t==u"PAD_X") return single(Hurry);
    if (t==u"INPUT_COVER" && foot) return single(exitCover ? Sprint : Cover);
    if (PhoneView(mode) && conversation && t==u"INPUT_PHONE_PUT_AWAY") return single(Down);
    if (t==u"INPUT_PHONE_PUT_AWAY" && (cue==Cue::ResetCar || cue==Cue::GangStats))
      return single(Down);
    if (cue==Cue::Hotwire && (mode==Road || mode==Bike)) {
      if (t==u"INPUT_VEH_HOTWIRE_LEFT") return single(Brake);
      if (t==u"INPUT_VEH_HOTWIRE_RIGHT") return single(Gas);
    }
    if (mode==Parachute) {
      if (t==u"INPUT_SPRINT") return single(Deploy);
      if (t==u"INPUT_DUCK" || t==u"PAD_LSTICK_NONE") return single(ClickLeft);
      if (t==u"INPUT_ENTER") return single(CutAway);
      if (t==u"INPUT_MELEE_ATTACK1") return single(AirCamera);
      if (t==u"INPUT_AIM" || t==u"PAD_LT") return single(AirLeft);
      if (t==u"INPUT_ATTACK" || t==u"PAD_RT") return single(AirRight);
    }
    if (foot && melee) {
      if (t==u"INPUT_MELEE_ATTACK1") return single(Attack);
      if (t==u"INPUT_MELEE_ATTACK2") return single(CounterPunch);
      if (t==u"INPUT_MELEE_KICK") return single(Jump);
      if (t==u"INPUT_MELEE_BLOCK") return single(Sprint);
    }
    if (t==u"PAD_RSTICK_NONE") t=u"PAD_RSHOCK";
    if (t==u"PAD_LSTICK_NONE") t=u"PAD_LSHOCK";
    if (mode==Road && (hud&SpecialRide) && (hud&Ballad) && t==u"INPUT_VEH_ATTACK")
      return single(Cannon);
    if (mode==Bike && (hud&Lost) && (hud&SpecialRide)) {
      if (t==u"INPUT_VEH_HEADLIGHT") return single(BatLeft);
      if (t==(cue==Cue::BatTrigger ? u"INPUT_FRONTEND_RT" : u"INPUT_VEH_CIN_CAM"))
        return single(BatRight);
    }
    if (MiniPanel(mode)) {
      if (cue==Cue::TrainDuck && t==u"INPUT_DUCK") return single(ClickLeft);
      if (activity==ActivityType::Climbing && t==u"INPUT_JUMP") return single(Accept);
      if (activity==ActivityType::Interview) {
        if (t==u"INPUT_RELOAD") return single(Cancel);
        if (t==u"INPUT_JUMP") return single(Jump);
        if (t==u"INPUT_ENTER") return single(Use);
      }
      if (t==u"INPUT_FRONTEND_X") return single(Jump);
      if (t==u"INPUT_FRONTEND_Y") return single(Use);
      if (t==u"INPUT_FRONTEND_LT") return single(Brake);
      if (t==u"INPUT_FRONTEND_RT") return single(Gas);
      if (t==u"ACCEPT") return single(Accept);
      if (t==u"CANCEL") return single(Cancel);
      if (t==u"INPUT_ATTACK" &&
          ((activity==ActivityType::Darts && (cue==Cue::DartSkip || cue==Cue::DartThrow)) ||
           (activity==ActivityType::Pool && (cue==Cue::PoolStart || cue==Cue::PoolAim || cue==Cue::ContinueGame))))
        return single(Accept);
      if (activity==ActivityType::Darts && t==u"INPUT_SPRINT") return single(Next);
      if (activity==ActivityType::Darts && t==u"INPUT_JUMP") return single(Gas);
      if (activity==ActivityType::Dancing && t==u"INPUT_SPRINT") return single(Accept);
      if (activity==ActivityType::Champagne && cue==Cue::Shake && t==u"INPUT_MOUSE_LMB")
        return single(Accept);
    }
    if (mode==Passenger || MiniPanel(mode)) {
      if (t==u"INPUT_ATTACK") return single(Gas);
      if (t==u"INPUT_AIM") return single(Brake);
    }
    if (t==u"INPUT_SPRINT") return exitCover ? HintKeys{} : single(Sprint);
    if (t==u"INPUT_PICKUP") return single(MiniPanel(mode) ? Prev : Chasing(mode) ? DriveBy : Pickup);
    if (mode==Pilot && (hud&ArmedPilot)) {
      if (t==u"INPUT_VEH_ATTACK2") return single((hud&Secondary) ? AuxFire : FlightFire);
      if ((hud&Secondary) && (t==u"INPUT_VEH_HANDBRAKE_ALT" || t==u"INPUT_VEH_ATTACK3_KB"))
        return single(FlightFire);
    }
    if (mode==Pilot || mode==FlightPhone) {
      if (t==u"INPUT_VEH_FLY_THROTTLE_UP" || t==u"INPUT_VEH_ACCELERATE") return single(FlyUp);
      if (t==u"INPUT_VEH_FLY_THROTTLE_DOWN" || t==u"INPUT_VEH_BRAKE") return single(FlyDown);
      if (t==u"INPUT_VEH_FLY_YAW_LEFT") return single(YawLeft);
      if (t==u"INPUT_VEH_FLY_YAW_RIGHT") return single(YawRight);
    }
    if (t==u"INPUT_VEH_ATTACK") return single(mode==Pilot ? FlightFire : DriveBy);
    if (t==u"INPUT_VEH_CIN_CAM" && cue==Cue::Nitro && visible[Nitro]) return single(Nitro);
    if (Driver(mode) && t==u"INPUT_VEH_MOVE_LEFT") return single(SteerLeft);
    if (Driver(mode) && t==u"INPUT_VEH_MOVE_RIGHT") return single(SteerRight);
    if (t==u"INPUT_LOOK_BEHIND" && foot) return single(Camera);
    if (t==u"PAD_LSTICK_LEFTRIGHT" && Driver(mode)) return both(SteerLeft,SteerRight);
    if (PhoneView(mode) && t==u"INPUT_PHONE_TAKE_OUT" && visible[Dial])
      return single(page==PhonePage::Keypad ? Up : Dial);
    if (t==u"INPUT_PHONE_ACCEPT" || (photo && t==u"PAD_A")) return single(photo ? Photo : Accept);
    if (foot && t==u"PAD_RSHOCK" && !visible[ScopeZoom] && !optic && map.order[7]==7)
      return single(Camera);
    if (t==u"INPUT_VEH_LOOK_BEHIND" || (t==u"PAD_RSHOCK" && Riding(mode)))
      return single(cab ? LookBack : Camera);
    if (t==u"PAD_DPAD_UPDOWN") return both(Up,Down);
    if (t==u"PAD_DPAD_LEFTRIGHT") return both(Left,Right);
    if (t==u"PAD_DPAD_UP" || t==u"PAD_UP") return single(foot ? Call : Up);
    if (t==u"PAD_DPAD_DOWN" || t==u"PAD_DOWN") return single(visible[Detonate] ? Detonate : Down);
    if (t==u"PAD_DPAD_LEFT" || t==u"PAD_LEFT") return single(Left);
    if (t==u"PAD_DPAD_RIGHT" || t==u"PAD_RIGHT") return single(Right);
    // Logical PC command names remain meaningful even with custom bindings.
    static constexpr std::pair<HintTag,Action> commands[]={
      {u"INPUT_AIM",Aim},{u"INPUT_ATTACK",Attack},{u"INPUT_FREE_AIM",FreeAim},
      {u"INPUT_DUCK",Crouch},{u"INPUT_JUMP",Jump},{u"INPUT_ENTER",Use},
      {u"INPUT_RELOAD",Reload},{u"INPUT_DETONATE",Detonate},{u"INPUT_NEXT_CAMERA",Camera},
      {u"INPUT_SNIPER_ZOOM_IN",ScopeZoom},{u"INPUT_SNIPER_ZOOM_OUT",ZoomOut},
      {u"INPUT_SNIPER_ZOOM_IN_ALTERNATE",ScopeZoom},{u"INPUT_SNIPER_ZOOM_OUT_ALTERNATE",ZoomOut},
      {u"INPUT_PHONE_TAKE_OUT",Call},{u"INPUT_PHONE_CANCEL",Cancel},{u"INPUT_PHONE_PUT_AWAY",Close},
      {u"INPUT_FRONTEND_ACCEPT",Accept},{u"INPUT_FRONTEND_CANCEL",Cancel},
      {u"INPUT_FRONTEND_PAUSE",Pause},{u"INPUT_FRONTEND_LB",Prev},{u"INPUT_FRONTEND_RB",Next},
      {u"INPUT_VEH_EXIT",Use},{u"INPUT_VEH_ACCELERATE",Gas},{u"INPUT_VEH_BRAKE",Brake},
      {u"INPUT_VEH_HANDBRAKE",Handbrake},
      {u"INPUT_VEH_HORN",Horn},{u"INPUT_VEH_CIN_CAM",FocusView},{u"INPUT_TURN_OFF_RADIO",RadioPower}
    };
    for (auto [name,a]:commands) if (name==t) return single(a);
    // Physical prompts follow the same remap as the output path. Don't
    // label a random button if two unrelated actions can emit this key.
    static constexpr HintTag pad[PadMap::count]={u"PAD_A",u"PAD_B",u"PAD_X",u"PAD_Y",
      u"PAD_LB",u"PAD_RB",u"PAD_LSHOCK",u"PAD_RSHOCK",u"PAD_BACK",u"PAD_START",u"PAD_LT",u"PAD_RT"};
    const bool remap=(WorldBindings(mode) || mode==FlightPhone || mode==DrivingPhone) && map.valid();
    Action found=Count;
    for (int i=0;i<Count;++i) {
      if (!visible[i]) continue;
      const auto a=Action(i);
      if (a!=FlightSource(a) && visible[FlightSource(a)]) continue;
      if (mode==Passenger && a==DriveByRight) continue;
      int slot=PadSlot(PanelKey(mode,a,cue,hud),hud);
      if (slot<0 || (a==ScopeZoom && optic) || (a==RawTrigger && visible[Attack]) ||
          (a==DriveByRight && visible[DriveBy])) continue;
      if (exitCover && a==Sprint) slot=5;
      const bool mapped=remap && (mode!=FlightPhone || FlightButton(a)) &&
                        (mode!=DrivingPhone || KeepPedal(a));
      if (pad[mapped ? map.order[slot] : slot]!=t) continue;
      if (found!=Count) return {};
      found=a;
    }
    return single(found);
  }
};

// Gesture-only actions have no UIKit disc. Describe the actual gesture
// only if its hit zone is enabled. The surrounding localized text remains.
inline const char16_t* GestureLabel(const HelpLayout& l,HintTag tag,bool ru) {
  if (l.hud&Disabled) return nullptr;
  if (CanTapCrouch(l.mode,l.hud,l.cue) &&
      (tag==u"INPUT_DUCK" || ((tag==u"PAD_LSTICK_NONE" || tag==u"PAD_LSHOCK") &&
                               (!l.map.valid() || l.map.order[6]==6))))
    return ru ? u"двойной тап по левому стику" : u"double-tap the left stick";
  if (PhoneView(l.mode) && l.page!=PhonePage::Home && !l.photo && !l.conversation && tag==u"PAD_DPAD_ALL" &&
      l.visible[Left] && l.visible[Right] && l.visible[Up] && l.visible[Down])
    return ru ? u"стрелки телефона" : u"phone arrows";
  if (MiniPanel(l.mode)) {
    using T=ActivityType;
    if (l.activity==T::Truck) {
      if (tag==u"PAD_SIXAXIS_PITCH") return ru ? u"левый стик вверх" : u"left stick up";
      if (tag==u"PAD_SIXAXIS_ROLL") return ru ? u"левый стик в стороны" : u"left stick sideways";
      if (tag==u"PAD_SIXAXIS_RELOAD") return ru ? u"левый стик вниз" : u"left stick down";
    }
    if (l.activity==T::Bowling && tag==u"PAD_SIXAXIS_ROLL") {
      if (l.cue==Cue::BowlReady) return ru ? u"левый стик в стороны" : u"left stick sideways";
      if (l.cue==Cue::BowlSpin) return ru ? u"влево-вправо справа" : u"drag sideways on the right";
    }
    if (l.activity==T::Darts && l.cue==Cue::DartThrow) {
      if (tag==u"PAD_SIXAXIS_PITCH") return ru ? u"левый стик вверх-вниз" : u"left stick vertically";
      if (tag==u"PAD_SIXAXIS_ROLL") return ru ? u"левый стик в стороны" : u"left stick sideways";
      if (tag==u"PAD_RSTICK_ALL") return ru ? u"левый стик" : u"left stick";
    }
    if (tag==u"PAD_RSTICK_ROTATE" || (tag==u"PAD_RSTICK_ALL" && l.cue==Cue::Drink))
      return ru ? u"круг пальцем справа" : u"circle on the right";
    if (l.cue==Cue::Shake && (tag==u"PAD_RSTICK_ALL" || tag==u"INPUT_LOOK_UP"))
      return ru ? u"вверх-вниз справа" : u"up and down on the right";
    if (l.cue==Cue::Spray && tag==u"PAD_RSTICK_ALL")
      return ru ? u"влево-вправо справа" : u"left and right on the right";
    if (l.activity==T::Hockey && tag==u"PAD_RSTICK_ALL")
      return ru ? u"резкий свайп справа" : u"quick swipe on the right";
    if (l.activity==T::Wrestling && tag==u"PAD_RSTICK_LEFTRIGHT")
      return ru ? u"быстро влево-вправо справа" : u"rapid left/right strokes on the right";
    if (l.activity==T::Darts && tag==u"PAD_RSTICK_LEFT")
      return ru ? u"справа влево" : u"drag left on the right";
    if (l.activity==T::Darts && tag==u"PAD_LSTICK_LEFT")
      return ru ? u"левый стик влево" : u"drag the left stick left";
    if (l.cue==Cue::DanceStart && tag==u"PAD_LSTICK_ALL")
      return ru ? u"удержание левого стика" : u"hold the left stick";
    if (l.activity==T::Bowling || l.activity==T::Pool || l.activity==T::Golf) {
      if (tag==u"PAD_RSTICK_DOWN") return ru ? u"справа потянуть вниз ↓" : u"pull down on the right ↓";
      if (tag==u"PAD_RSTICK_UP") return ru ? u"справа вести вверх ↑" : u"push up on the right ↑";
    }
  }
  if (l.mode==Foot && WeaponAction(l.mode,l.hud)==WeaponCycle) {
    if (tag==u"INPUT_PREV_WEAPON") return ru ? u"свайп влево по оружию" : u"swipe left on weapon";
    if (tag==u"INPUT_NEXT_WEAPON") return ru ? u"значок оружия" : u"weapon icon";
  }
  if (tag==u"INPUT_ZOOM_RADAR" && (l.hud&Radar) && !PhoneView(l.mode) &&
      l.mode!=Scene && l.mode!=Menu) return ru ? u"мини-карту" : u"minimap";
  if (Riding(l.mode) && (l.hud&CanAct)) {
    if (tag==u"INPUT_VEH_PREV_RADIO")
      return ru ? u"«…» → радио, сдвинуть влево" : u"… → Radio, slide left";
    if (tag==u"INPUT_VEH_NEXT_RADIO") return ru ? u"«…» → радио" : u"… → Radio";
    if (tag==u"INPUT_PREV_TRACK")
      return ru ? u"«…» → радио, удерживать слева" : u"… → Radio, slide left and hold";
    if (tag==u"INPUT_NEXT_TRACK")
      return ru ? u"«…» → радио, удерживать" : u"… → Radio, hold";
    if (tag==u"INPUT_VEH_HEADLIGHT" && !(l.hud&SpecialRide) && WeaponAction(l.mode,l.hud)==VehicleWeapon)
      return ru ? u"значок оружия" : u"weapon icon";
  }
  if (l.mode==Foot || Riding(l.mode) || l.mode==Swim || MiniPanel(l.mode) || l.mode==Parachute) {
    if (tag==u"PAD_RSTICK_ALL" && !MiniPanel(l.mode))
      return ru ? u"свайп справа" : u"swipe on the right";
    if (tag==u"PAD_LSTICK_ALL" && !Driver(l.mode))
      return ru ? u"левый стик" : u"left stick";
    if (tag==u"PAD_LSTICK_DOWN" && !Driver(l.mode)) return ru ? u"левый стик вниз" : u"left stick down";
    if (tag==u"PAD_LSTICK_UP" && !Driver(l.mode)) return ru ? u"левый стик вверх" : u"left stick up";
    if (tag==u"PAD_LSTICK_LEFTRIGHT" && !Driver(l.mode))
      return ru ? u"левый стик в стороны" : u"left stick sideways";
    if (tag==u"PAD_RSTICK_LEFTRIGHT") return ru ? u"свайп в стороны справа" : u"swipe sideways on the right";
  }
  return nullptr;
}
struct HelpRun {
  std::u16string text;
  char16_t color=u'w';
  Action icon=Count;
};
inline std::vector<HelpRun> FormatHelp(const HelpMessage& msg,const HelpLayout& layout) {
  std::vector<HelpRun> runs;
  char16_t color=u'w';
  unsigned icons=0,gestures=0;
  const HintTag s=msg.text;
  const bool phoneMenu=PhoneView(layout.mode) && !layout.photo && !layout.conversation &&
      s.find(u"~INPUT_PHONE_TAKE_OUT~")!=s.npos && s.find(u"~INPUT_PHONE_PUT_AWAY~")!=s.npos;
  for (size_t i=0;i<s.size();) {
    auto c=s[i++];
    if (c==u'~') {
      const auto end=s.find(u'~',i);
      if (end==s.npos) return {};
      const auto tag=s.substr(i,end-i);
      i=end+1;
      if (tag==u"n") c=u'\n';
      else if (tag.size()==1 && HintTag(u"swyrgbph").find(tag[0])!=s.npos) {
        color=tag[0];
        continue;
      } else {
        // Sticks are gestures. Keep the original message for unsupported
        // directions, dynamic placeholders or partially resolved prompts.
        if (phoneMenu && (tag==u"INPUT_PHONE_TAKE_OUT" || tag==u"INPUT_PHONE_PUT_AWAY")) {
          const auto arrow=tag==u"INPUT_PHONE_TAKE_OUT" ? Up : Down;
          if (!layout.visible[arrow] || ++icons>12) return {};
          runs.push_back({{},color,arrow});
          continue;
        }
        if (const auto gesture=GestureLabel(layout,tag,msg.russian)) {
          runs.push_back({gesture,color});
          ++gestures;
          continue;
        }
        if (MiniPanel(layout.mode) || layout.mode==Parachute || layout.mode==Passenger || layout.photo) {
          const bool ru=msg.russian;
          const char16_t* gesture=nullptr;
          if (tag==u"PAD_LSTICK_ALL") gesture=ru ? u"левый стик" : u"left stick";
          if (tag==u"PAD_RSTICK_ALL") gesture=ru ? u"свайп справа" : u"swipe on the right";
          if (layout.activity==ActivityType::Truck) {
            if (tag==u"PAD_LSTICK_UP") gesture=ru ? u"левый стик вверх" : u"left stick up";
            if (tag==u"PAD_LSTICK_DOWN") gesture=ru ? u"левый стик вниз" : u"left stick down";
            if (tag==u"PAD_LSTICK_LEFT") gesture=ru ? u"левый стик влево" : u"left stick left";
            if (tag==u"PAD_LSTICK_RIGHT") gesture=ru ? u"левый стик вправо" : u"left stick right";
          }
          if (MiniPanel(layout.mode) || layout.photo) {
            if (tag==u"PAD_LSTICK_UPDOWN" || tag==u"INPUT_FRONTEND_AXIS_Y")
              gesture=ru ? u"слева вверх-вниз" : u"drag vertically on the left";
            if (tag==u"PAD_RSTICK_UPDOWN" || tag==u"INPUT_FRONTEND_RIGHT_AXIS_Y")
              gesture=ru ? u"справа вверх-вниз" : u"drag vertically on the right";
            if (tag==u"PAD_RSTICK_DOWN") gesture=ru ? u"справа вниз" : u"swipe down on the right";
            if (tag==u"PAD_RSTICK_UP") gesture=ru ? u"справа вверх" : u"swipe up on the right";
            if (tag==u"PAD_RSTICK_LEFTRIGHT") gesture=ru ? u"по горизонтали справа" : u"swipe horizontally on the right";
            if (tag==u"PAD_LSTICK_LEFTRIGHT") gesture=ru ? u"левый стик в стороны" : u"left stick sideways";
          }
          if (gesture) { runs.push_back({gesture,color}); ++gestures; continue; }
        }
        auto keys=layout.resolve(tag);
        if (keys.first==Count || ++icons>12) return {};
        runs.push_back({{},color,keys.first});
        if (keys.second!=Count) runs.push_back({{},color,keys.second});
        continue;
      }
    }
    if (c>=0x8000 || (c<32 && c!=u'\n' && c!=u'\r')) return {};
    if (msg.russian && c>=0x8e && c<=0xcd) c+=0x382;
    if (runs.empty() || runs.back().icon!=Count || runs.back().color!=color)
      runs.push_back({{},color});
    runs.back().text+=c;
  }
  if (!icons && !gestures) return {};
  return runs;
}
} // namespace touch
