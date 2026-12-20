#pragma once
#include "touch_navigation.h"

namespace touch {
// Only a live scope can consume the zoom axis.
inline bool ZoomAvailable(bool live,bool aiming,bool fresh,uint32_t hud) {
  return live && fresh && aiming && (hud&Scope) && (hud&CanAct) && !(hud&Disabled);
}
constexpr int ZoomAxis(bool plus,bool minus) { return int(minus)-int(plus); }

// Resolve the meaning for the current state without changing its saved position.
constexpr bool RunExits(Layout mode,uint32_t hud) {
  return mode==Foot && (hud&InCover) && (hud&CanAct) && !(hud&Disabled);
}
struct ActionState {
  bool climb=false, rear=false, optic=false, taxi=false, photo=false, extended=false, computer=false;
  TaxiPanel cab{};
  Cue cue=Cue::None;
  bool falling=false, canopy=false, hose=false;
  Layout boarding=Road;
  bool shooting=false;
  PhonePage page=PhonePage::Unknown;
  bool possibleDigits=false;
  bool operator==(const ActionState&) const = default;
};
constexpr bool CabAction(Action a) { return a==Accept || a==Cancel || a==Hurry; }
constexpr bool CabAvailable(Action a,TaxiPanel panel) {
  if (!panel.known) return !CabAction(a);
  if (a==Accept) return panel.choosing || panel.skip;
  if (a==Cancel) return panel.choosing && panel.cancel;
  return a!=Hurry || (!panel.choosing && panel.hurry);
}
// The cab's X command becomes weapon cycle as soon as the script
// accepts it. Quarantine repeats until the player leaves this ride.
struct TaxiSpeed {
  uint32_t spent=noHandle, ride=noHandle;
  TaxiPanel last{};
  // The cab script fades help without changing the active destination.
  // Never infer a trip while a fresh destination chooser is on screen.
  TaxiPanel panel(const Context& c) const {
    if (!c.taxiRide || c.layout!=Transit || c.vehicle==noHandle || (c.hud&Disabled)) return {};
    if (c.cab.known) return c.cab;
    if (ride==c.vehicle && last.known && !last.choosing) return last;
    if (c.hud&Fast) return {.skip=true,.hurry=true,.known=true};
    return ride==c.vehicle ? last : TaxiPanel{};
  }
  void observe(const Context& c) {
    if (c.layout==Menu || c.layout==Scene) return;
    if (!c.taxiRide) {
      if ((c.hud&CanAct) || c.vehicle!=noHandle || (c.hud&Disabled)) *this={};
      return;
    }
    if (c.vehicle==noHandle) return;
    if (ride!=c.vehicle) {
      if (spent!=c.vehicle) spent=noHandle;
      ride=c.vehicle;
      last={};
    }
    auto p=panel(c);
    if (p.known) last=p;
  }
  bool available(uint32_t car) const { return car!=noHandle && car!=spent; }
  bool take(const Context& c) {
    if (!c.taxiRide || c.layout!=Transit || !available(c.vehicle) ||
        (c.hud&Disabled) || !CabAvailable(Hurry,panel(c))) return false;
    spent=c.vehicle;
    return true;
  }
};
inline Button StateIcon(Layout l,Button b,ActionState s,bool aiming,bool kick,uint32_t hud) {
  const auto icon=[&](const char* glyph,const char* en,const char* ru) {
    b.symbol=glyph; b.en=en; b.ru=ru;
  };
  if (l==Foot) {
    if (b.action==Sprint && RunExits(l,hud)) {
      icon("rectangle.portrait.and.arrow.right","Leave cover","Выйти из укрытия");
      b.pad="RB";
    }
    if (b.action==Jump && !kick && s.climb && !aiming && !(hud&(InCover|InFight)))
      icon("figure.climbing","Climb","Забраться");
    if (b.action==Jump && aiming && (hud&Scope) && s.extended && s.optic)
      icon("arrow.down.right.and.arrow.up.left","Lower scope","Убрать оптику");
    if (b.action==Jump && aiming && (hud&Scope) && s.extended && !s.optic)
      icon("scope","Raise scope","Включить оптику");
    if (b.action==ScopeZoom && s.optic) {
      icon("plus.magnifyingglass","Zoom in","Приблизить"); b.pad="+";
    }
    if (b.action==Aim && aiming && !(hud&Scope))
      icon("scope","Stop aiming","Снять прицел");
    if (b.action==Pickup && (hud&Brick)) icon("shippingbox.fill","Take brick","Взять кирпич");
    if (b.action==Pickup && s.computer) icon("desktopcomputer","Use computer","Компьютер");
    if (b.action==Use && (hud&Taxi) && !(hud&PromptY) && std::string_view(b.symbol)=="car.side.fill") icon("car.side.arrowtriangle.up.fill","Hold for taxi","Удержать для поездки");
    if (b.action==Aim && (hud&Scope))
      icon(aiming ? "scope" : "viewfinder.circle.fill",aiming ? "Stop aiming" : "Aim rifle",aiming ? "Опустить винтовку" : "Прицелиться");
  }
  if (b.action==More && std::string_view(b.symbol)=="xmark") icon("xmark","Close","Свернуть");
  if (b.action==Nav && std::string_view(b.symbol)=="arrow.uturn.backward")
    icon("gamecontroller.fill","Return to play","Вернуться в игру");
  if (l==Pilot && (hud&Secondary)) {
    if (FlightSource(b.action)==FlightFire) b.pad=FlightWeaponSlot(b.action,hud)==0 ? "A" : "X";
    if (FlightSource(b.action)==AuxFire) icon("paperplane.fill","Rockets","Ракеты");
  }
  if (b.action==Camera && SharedCamera(l)) {
    if (s.rear) icon("arrow.uturn.backward.circle.fill","Looking behind","Вид назад");
    else icon("camera.rotate.fill","Change view · Hold to look behind","Сменить вид · Держать для обзора назад");
  }
  if (l==Transit && s.taxi) {
    switch (b.action) {
      case Up: icon("cab.up","Previous destination","Предыдущий адрес"); break;
      case Down: icon("cab.down","Next destination","Следующий адрес"); break;
      case Left: icon("cab.left","Previous station","Предыдущая станция"); break;
      case Right: icon("cab.right","Next station","Следующая станция"); break;
      case Accept:
        if (s.cab.skip) icon("forward.end.fill","Skip ride (fare may increase)","Пропустить поездку, возможна доплата");
        else if (s.cab.choosing) icon("checkmark.circle.fill","Choose destination","Выбрать адрес");
        else icon("checkmark","Confirm / skip","Выбрать или пропустить");
        break;
      case Cancel: icon("arrow.uturn.backward","Cancel destination change","Отменить смену адреса"); break;
      case LookBack: icon("arrow.uturn.backward.circle.fill","Hold to look behind","Удерживать для вида назад"); break;
      case Hurry: icon("speedometer","Hurry","Поторопить"); break;
      case Use: icon("rectangle.portrait.and.arrow.right","Exit taxi","Выйти из такси"); break;
      default: break;
    }
  }
  if (b.action==Use && GuardExit(l,hud))
    icon("figure.walk.departure","Hold to exit","Удержать для выхода");
  if (b.action==RadioPower) icon("power","Hold for radio power","Удержать для выключения радио");
  if (PhoneView(l) && s.photo && b.action==Photo) icon("camera.aperture","Take photo","Снять фото");
  return b;
}
// The normal panel and More use the same owner. Unknown phases keep
// manual commands accessible. A confirmed phase can exclude a command.
inline bool AirAllowed(Action a,const ActionState& s) {
  if (a==Deploy) return !s.canopy;
  if (a==CutAway || a==AirLeft || a==AirRight || a==Flare || a==Prev || a==Next)
    return !s.falling;
  return true;
}
inline bool TerminalOwner(Layout l,uint32_t hud,const ActionState& s) {
  return l==Road && s.computer && (hud&CopCar) && !(hud&(Fast|Disabled));
}
// Use existing, editable positions. No new persistent layout indices.
inline Action StandSlot(Layout mode,Cue cue) {
  if (!StandCue(cue)) return Count;
  if (mode==Foot) return Pickup;
  if (mode==Scene) return Skip;
  if (MiniPanel(mode)) return Prev;
  return Count;
}
struct StandPress {
  Cue pressed=Cue::None;
  uint64_t sent=0;
  bool press(Layout mode,Action key,Cue shown,const Context& c) {
    if (pressed!=Cue::None || key==Count || key!=StandSlot(mode,shown) ||
        !c.frame || c.layout!=mode || c.cue!=shown || (c.hud&Disabled) ||
        c.phone || c.save || c.computer || c.computerUse) return false;
    pressed=shown;
    return true;
  }
  Cue sample(Layout mode,const Context& c,bool fresh) {
    if (!fresh || c.layout!=mode || c.cue!=pressed || c.phone || c.save ||
        c.computer || c.computerUse || (c.hud&Disabled) ||
        !c.frame || (sent && c.frame!=sent)) *this={};
    if (StandCue(pressed)) sent=c.frame;
    return pressed;
  }
};
// Discard an old contact before a new owner can sample the same key.
// Do not reset unrelated controls (steering during a call, for example).
inline bool ChangedOwner(Layout l,Action a,const ActionState& old,const ActionState& next,
                         uint32_t previous,uint32_t hud) {
  if (old.cue!=next.cue) {
    if ((old.cue==Cue::Hotwire || next.cue==Cue::Hotwire) &&
        (a==Gas || a==Brake || a==DriveBy || a==DriveByRight || a==TrackAim)) return true;
    if (a==Use && (old.cue==Cue::StandDeck || next.cue==Cue::StandDeck)) return true;
    // Reset both halves when entering/leaving a choice. Never carry the
    // last stick or score input into the first move of a new round.
    auto choice=[](Cue c) {
      return c==Cue::Again || c==Cue::ContinueGame || c==Cue::BowlLength ||
             c==Cue::DartSkip || c==Cue::WrestleBack || c==Cue::HiLo;
    };
    if (MiniPanel(l) && (choice(old.cue) || choice(next.cue)) &&
        (a==Count || (a>=Up && a<=Right))) return true;
    const auto deck=[](Cue c){return c==Cue::DeckAim || c==Cue::DeckFocus;};
    if (MiniPanel(l) && !(deck(old.cue) && deck(next.cue)) &&
        (a==Jump || a==Use || a==Prev || a==Next || a==Gas || a==Brake)) return true;
  }
  if ((l==Road || l==Bike) && ((previous^hud)&SpecialRide) &&
      (a==BatLeft || a==BatRight || a==Cannon || a==Nitro || a==FocusView ||
       a==DriveBy || a==DriveByRight || a==TrackAim)) return true;
  if (l==Passenger && a==DriveByRight && ((previous^hud)&(SecondFire|ThrowReady|GunReady))) return true;
  if (a!=Count && old.cue!=next.cue &&
      (a==StandSlot(l,old.cue) || a==StandSlot(l,next.cue))) return true;
  if (l==Parachute && (a==Deploy || a==CutAway || a==AirLeft || a==AirRight ||
      a==Flare || a==Prev || a==Next))
    return old.canopy!=next.canopy || old.falling!=next.falling;
  if (l==Transit && (CabAction(a) || a==LookBack || a==Up || a==Down))
    return old.taxi!=next.taxi || (CabAction(a) && old.cab!=next.cab);
  if ((a==Down && (l==Foot || Chasing(l))) || (a==Crouch && l==Foot))
    return old.cue!=next.cue;
  if (l==Bike && a==BatRight)
    return PanelKey(l,a,old.cue,previous)!=PanelKey(l,a,next.cue,hud);
  if (l==Passenger && a==DriveBy) return (previous^hud)&PromptLB;
  if (l==Foot && a==Pickup)
    return old.computer!=next.computer || old.cue!=next.cue || ((previous^hud)&Brick);
  if (l==Foot && a==Jump)
    return old.climb!=next.climb || ((previous^hud)&(InFight|Scope));
  if (l==Foot && a==Sprint)
    return ((previous^hud)&(InCover|InFight)) ||
           (old.cue!=next.cue && (old.cue==Cue::Ladder || old.cue==Cue::PullUp ||
                                  next.cue==Cue::Ladder || next.cue==Cue::PullUp));
  if (l==Foot && a==Reload) return (previous^hud)&PromptB;
  if (l==Foot && a==Use) return (previous^hud)&(Taxi|PromptY);
  if (l==Road && (a==DriveBy || a==DriveByRight || a==TrackAim))
    return old.hose!=next.hose || TerminalOwner(l,previous,old)!=TerminalOwner(l,hud,next);
  if (Riding(l) && a==Use) return GuardExit(l,previous)!=GuardExit(l,hud);
  if (Riding(l) && (a==FocusView || a==Nitro || a==Cancel))
    return ((previous^hud)&PromptB) || (old.cue!=next.cue &&
           (old.cue==Cue::Nitro || next.cue==Cue::Nitro || old.cue==Cue::Focus || next.cue==Cue::Focus));
  if (MiniPanel(l) && (a==Accept || a==Cancel)) return old.cue!=next.cue;
  return false;
}
struct ResolvedButton { Button button; bool visible, neutral; };
struct Panel {
  Layout layout;
  Weapon weapon;
  uint32_t hud,slot;
  ActionState state;
  ActivityType activity=ActivityType::Generic;
  PhonePhase phase=PhonePhase::Browse;
  bool expanded=false,aiming=false,save=false,nearby=false,canKick=false,raw=false,bindings=false;
  bool manualAir=false,sceneVisible=false,canHurry=true;

  Button meaning(Button b) const {
    const auto a=b.action;
    const auto cue=state.cue;
    auto set=[&](const char* symbol,const char* en,const char* ru) {
      b.symbol=symbol; b.en=en; b.ru=ru;
    };
    if (cue==Cue::Hotwire && (layout==Road || layout==Bike)) {
      if (a==Brake) set("bolt.circle","Hotwire left","Зажигание слева");
      if (a==Gas) set("bolt.circle.fill","Hotwire right","Зажигание справа");
    }
    if (cue==Cue::StandDeck && a==Use && (layout==Boat || layout==Passenger))
      set("figure.stand",GuardExit(layout,hud) ? "Hold to stand on deck" : "Stand on deck",
          GuardExit(layout,hud) ? "Удержать для выхода на палубу" : "Встать на палубу");
    if (layout==Foot && !save) {
      if (a==Pickup && !state.computer && !(hud&Brick)) {
        switch (cue) {
          case Cue::Sit: set("chair.fill","Sit down","Сесть"); break;
          case Cue::Files: set("folder.fill","Take files","Взять документы"); break;
          case Cue::Binoculars: set("binoculars.fill","Use binoculars","Бинокль"); break;
          case Cue::ActivateLift: set("arrow.up.arrow.down","Operate platform","Управлять платформой"); break;
          case Cue::ClubStart: set("person.badge.clock.fill","Start club shift","Начать смену"); break;
          case Cue::ClubEnd: set("door.left.hand.open","End club shift","Закончить смену"); break;
          case Cue::PlayDarts: set("target","Play darts","Дартс"); break;
          case Cue::PlayPool: set("8.circle.fill","Play pool","Бильярд"); break;
          case Cue::PlayBowling: set("figure.bowling","Go bowling","Боулинг"); break;
          case Cue::PlayHockey: set("hockey.puck.fill","Play air hockey","Аэрохоккей"); break;
          case Cue::PlayPuzzle: set("square.grid.2x2.fill","Play QUB3D","Играть в QUB3D"); break;
          default: break;
        }
        if (cue==Cue::Snack) set("fork.knife","Buy food","Купить еду");
        if (cue==Cue::Hail) set("hand.wave.fill","Hail taxi","Остановить такси");
        if (cue==Cue::Intercom) set("speaker.wave.2.fill","Intercom","Домофон");
        if (cue==Cue::Lift) set("arrow.up.arrow.down","Call elevator","Вызвать лифт");
      }
      if (a==Use && cue==Cue::BoardTrain) set("tram.fill","Board","Сесть в вагон");
      if (a==Sprint && !(hud&(InCover|InFight)) && !aiming) {
        if (cue==Cue::Ladder) set("figure.climbing","Climb faster","Быстрее по лестнице");
        if (cue==Cue::PullUp) set("hand.raised.fill","Tap to pull up","Подтянуться нажатиями");
      }
    }
    if (layout==Transit && !state.taxi) {
      if (a==Accept && (cue==Cue::TrainSkip || cue==Cue::CableRide)) set("forward.end.fill","Skip journey","Пропустить поездку");
      if (a==Use && cue==Cue::TrainExit) set("rectangle.portrait.and.arrow.right","Leave train","Выйти из поезда");
    }
    if (a==FocusView || a==Nitro) {
      if (cue==Cue::Nitro && layout==Road && (hud&Ballad) && !(hud&SpecialRide))
        set("flame.fill","Nitro","Нитро");
      else if (cue==Cue::Focus) set("viewfinder","Track target","Следить за целью");
      else if (a==Nitro) set("film","Cinematic / focus","Кино / фокус");
    }
    if (PhoneView(layout) && phase==PhonePhase::Browse && !state.photo) {
      if (a==Down && state.page==PhonePage::Home) set("list.bullet","Open menu","Меню телефона");
      if (a==Dial && state.page==PhonePage::Keypad)
        set("keyboard.chevron.compact.down","Hide keypad","Скрыть набор");
    }
    if (!MiniPanel(layout)) return b;
    if (activity==ActivityType::Bowling) {
      if (cue==Cue::BowlLength) {
        if (a==Prev) set("5.circle.fill","Half game","Короткая партия");
        if (a==Accept) set("10.circle.fill","Full game","Полная партия");
      } else {
        if (a==Use) set("list.number","Score","Счёт");
        if (a==Accept && cue==Cue::BowlReady) set("figure.bowling","Ready","Выбрать позицию");
        if (a==Cancel && cue==Cue::BowlRelease) set("arrow.uturn.backward","Reposition","Сменить позицию");
      }
    }
    if (activity==ActivityType::Darts) {
      if (a==Gas) set("scope","Steady aim","Стабилизировать");
      if (a==Next) set("speedometer","Faster aim","Ускорить наводку");
      if (a==Accept) {
        if (cue==Cue::DartAim) set("viewfinder","Aim dart","Прицелиться");
        else if (cue==Cue::DartThrow) set("target","Throw dart","Бросить дротик");
        else if (cue==Cue::DartSkip) set("forward.end.fill","Skip opponent","Пропустить ход");
        else set("target","Aim / throw","Прицелиться / бросить");
      }
    }
    if (activity==ActivityType::Pool) {
      if (a==Jump) set("scope","Fine aim","Точная наводка");
      if (a==Accept && cue==Cue::PoolStart) set("figure.walk","Approach table","К столу");
      if (a==Accept && cue==Cue::PoolAim) set("arrow.forward.circle","Line up shot","К удару");
      if (a==Cancel && cue==Cue::PoolShot) set("arrow.uturn.backward","Return to aim","К прицеливанию");
    }
    if (activity==ActivityType::Wrestling) {
      if (a==Accept) set("hand.raised.fill","Start","Начать");
      if (a==Accept && cue==Cue::WrestleBack) set("play.fill","Resume","Продолжить");
      if (a==Prev && (cue==Cue::WrestleRound || cue==Cue::WrestleBack))
        set("flag.fill","Forfeit","Сдаться");
      if (a==Cancel) set("b.circle.fill","Back / second choice","Назад / второй выбор");
      if (a==Jump) set("x.circle.fill","Third choice","Третий выбор");
    }
    if (cue==Cue::Again && a==Accept) set("arrow.clockwise","Play again","Ещё раз");
    if (cue==Cue::ContinueGame && a==Accept) set("arrow.right","Continue","Продолжить");
    if (cue==Cue::DanceStart && a==Accept) set("figure.dance","Start dancing","Танцевать");
    if (cue==Cue::DanceStart && a==Use) set("questionmark.circle","Instructions","Инструкция");
    if (cue==Cue::Shake && a==Accept) set("sparkles","Pop cork","Открыть бутылку");
    if ((activity==ActivityType::Climbing || activity==ActivityType::Truck) && a==Accept)
      set("hand.raised.fill","Tap to pull up","Подтянуться нажатиями");
    if (activity==ActivityType::DeckAim) {
      if (a==Brake) set("viewfinder","Hold to aim launcher","Удерживать для прицела");
      if (a==Gas) set("burst.fill","Fire launcher","Выстрел");
      if (a==Prev) set("binoculars.fill","Focus boat","Следить за катером");
    }
    if (activity==ActivityType::Interview) {
      if (a==Cancel) set("figure.boxing","Punch","Ударить");
      if (a==Jump) set("hand.raised.fill","Slap","Пощёчина");
      if (a==Use) set("figure.fall","Throw out","Выбросить");
    }
    if (activity==ActivityType::CageEntry || activity==ActivityType::CageContinue) {
      if (a==Jump) set("figure.boxing","Compete","Участвовать");
      if (a==Accept) set("play.fill","Continue fighting","Продолжить бой");
      if (a==Cancel) set("eye.fill","Spectate","Смотреть");
    }
    if (activity==ActivityType::CageBet && a==Accept) set("banknote.fill","Place bet","Сделать ставку");
    if (activity==ActivityType::CageSide) {
      if (a==Jump) set("arrow.left.circle.fill","Back left fighter","Ставка на левого");
      if (a==Cancel) set("arrow.right.circle.fill","Back right fighter","Ставка на правого");
    }
    if (activity==ActivityType::Puzzle) {
      if (a==Accept) set("a.circle.fill","Power A","Бонус A");
      if (a==Cancel) set("b.circle.fill","Power B","Бонус B");
      if (a==Jump) set("x.circle.fill","Power X","Бонус X");
      if (a==Use) set("y.circle.fill","Power Y","Бонус Y");
    }
    return b;
  }

  ResolvedButton resolve(Button b) const {
    if (!raw && !save && !state.computer && !(hud&Disabled) &&
        b.action==StandSlot(layout,state.cue)) {
      b.symbol="stand.up"; b.ru="Встать"; b.en="Stand up"; b.pad="";
      return {b,true,true};
    }
    const bool phone=PhoneView(layout);
    const bool terminal=TerminalOwner(layout,hud,state);
    bool hidden = !Visible(layout,b.action,expanded,Chasing(layout) ? weapon==Weapon::Gun : weapon != Weapon::Melee,aiming,save,nearby,hud,state.hose,state.taxi,state.optic,state.photo);
    if (b.action==Down && (layout==Foot || Chasing(layout))) {
      const bool stats=state.cue==Cue::GangStats && (hud&Lost);
      const bool reset=state.cue==Cue::ResetCar && layout==Road && (hud&Ballad);
      hidden=raw || save || (hud&(Disabled|Sticky)) || !(stats || reset);
    }
    if (layout==Foot && b.action==Crouch) hidden=true;
    if (layout==Transit && state.taxi && (!CabAvailable(b.action,state.cab) ||
        (b.action==Hurry && !canHurry)))
      hidden=true;
    if (state.cue==Cue::Hotwire && (layout==Bike || layout==Road) &&
        (RideShot(layout,b.action) || b.action==TrackAim)) hidden=true;
    if (b.action==TrackAim && Driver(layout) && !state.shooting) hidden=true;
    if (b.action==CounterPunch && !canKick) hidden=true;
    if (b.action==FreeAim && (weapon!=Weapon::Gun || (hud&Scope))) hidden=true;
    if (b.action==Bindings && !bindings) hidden=true;
    if (layout==Scene && !sceneVisible) hidden=true;
    if (layout==Foot && b.action==Reload && weapon==Weapon::Melee &&
        !(hud&PromptB) && !canKick) hidden=true;
    if (layout==Parachute && b.action==AirMode && !manualAir) hidden=true;
    if (layout==Foot && (hud&Ballad) && slot==11 && b.action==Aim) hidden=true;
    if (layout==EpisodeActivity && !expanded && b.action!=Pause && b.action!=More)
      hidden=!MiniButton(activity,b.action) || (hud&Disabled);
    if (MiniPanel(layout) && !raw && !expanded && !(hud&Disabled) &&
        b.action!=More && b.action!=Pause && b.action!=Nav) {
      // Only restrict prompts with a complete, known set of choices.
      const auto a=b.action;
      switch (state.cue) {
        case Cue::Again: case Cue::ContinueGame: case Cue::BowlLength:
        case Cue::WrestleStart: case Cue::WrestleRound: case Cue::WrestleBack:
          hidden=a!=Prev && a!=Accept; break;
        case Cue::BowlReady: hidden=a!=Use && a!=Accept && a!=Prev; break;
        case Cue::BowlRelease: hidden=a!=Use && a!=Cancel && a!=Prev; break;
        case Cue::DartSkip: hidden=a!=Accept && a!=Prev; break;
        case Cue::HiLo: hidden=a!=Jump && a!=Cancel && a!=Prev; break;
        default: break;
      }
    }
    if (MiniPanel(layout) && !raw && state.cue==Cue::TrainDuck && b.action==ClickLeft)
      hidden=hud&Disabled;
    if (phone && !PhoneControl(b.action,phase,state.photo)) hidden=true;
    if (phone && b.action==Dial && (state.page==PhonePage::List || state.possibleDigits)) hidden=true;
    if (layout==Parachute && !manualAir && !AirAllowed(b.action,state)) hidden=true;
    if (terminal && (b.action==DriveByRight || b.action==TrackAim)) hidden=true;
    if (layout==Road && state.hose && (b.action==DriveByRight || b.action==TrackAim)) hidden=true;
    if (layout==Activity && !raw && !(hud&Disabled) && b.action==Camera &&
        (activity==ActivityType::Pool || activity==ActivityType::Hockey)) hidden=false;
    if (hidden) return {b,false,false};
    Button shown = b;
    if (layout==Road && state.cue==Cue::ResetCar && b.action==Down) {
      shown.symbol="arrow.counterclockwise.circle.fill"; shown.en="Reset car"; shown.ru="Вернуть машину";
    }
    if (PassengerFire(layout,b.action)) {
      const bool throwing=hud&ThrowReady;
      shown.symbol=throwing ? "figure.baseball" : "burst.fill";
      shown.en=throwing ? "Throw" : "Passenger fire";
      shown.ru=throwing ? "Бросить" : "Огонь пассажира";
      shown.pad="RT";
    }
    if (layout==Passenger && b.action==DriveBy) {
      shown.symbol="l1.button.roundedbottom.horizontal";
      shown.en="Mission action"; shown.ru="Действие задания"; shown.pad="LB";
    }
    if (PanelKey(layout,b.action,state.cue,hud)==RawTrigger) shown.pad="RT";
    if (b.action==Jump && layout==Foot && weapon==Weapon::Melee && aiming && canKick) {
      shown.symbol="figure.kickboxing"; shown.en="Kick"; shown.ru="Пинок";
    }
    if (b.action==DriveBy && state.hose) {
      shown.symbol="drop.fill"; shown.en="Water cannon"; shown.ru="Водомёт";
    }
    if (MiniPanel(layout)) {
      if (b.action==Prev) {
        shown.symbol="l1.button.roundedbottom.horizontal"; shown.en="LB"; shown.ru="LB";
        if (!raw && activity!=ActivityType::Generic) {
          shown.symbol="rectangle.portrait.and.arrow.right"; shown.en="Leave"; shown.ru="Выйти";
        }
      }
      if (b.action==Next) {
        shown.symbol="r1.button.roundedbottom.horizontal"; shown.ru=shown.en="RB";
        if (!raw && activity==ActivityType::Darts) {
          shown.symbol="forward.fill"; shown.en="Fast forward"; shown.ru="Ускорить";
        }
      }
      if (!raw && activity==ActivityType::Golf && b.action==Gas) {
        shown.symbol="plus.magnifyingglass"; shown.en="Zoom / pan"; shown.ru="Зум и обзор";
      }
    }
    if (layout==Foot && (hud&Ballad) && slot==11 && b.action==Attack) {
      shown.symbol="backpack.fill"; shown.en="Equip chute"; shown.ru="Надеть парашют";
    }
    if (layout==EpisodeActivity) {
      if (activity==ActivityType::Cards && b.action==Jump) {
        shown.symbol="arrow.up.circle.fill"; shown.en="Higher"; shown.ru="Выше";
      } else if (activity==ActivityType::Cards && b.action==Cancel) {
        shown.symbol="arrow.down.circle.fill"; shown.en="Lower"; shown.ru="Ниже";
      } else if (activity==ActivityType::Golf && b.action==Accept) {
        shown.symbol="figure.golf"; shown.en="Swing"; shown.ru="Удар";
      }
    }
    if (layout == Foot && b.action == Attack && weapon == Weapon::Melee) shown.symbol = "figure.boxing";
    if (layout==Foot && b.action==Reload && (hud&PromptB)) {
      shown.symbol="b.circle"; shown.en="Action"; shown.ru="Действие";
    }
    if (b.action==DriveBy && terminal) {
      shown.symbol="desktopcomputer"; shown.en="Computer"; shown.ru="Компьютер";
    }
    if (b.action==Nav && raw) shown.symbol="arrow.uturn.backward";
    if (b.action == More && expanded) shown.symbol = "xmark";
    if (b.action==Use && (layout==Foot || layout==Swim) && !save && nearby &&
        !(hud&PromptY)) {
      shown.symbol="car.side.fill"; shown.en="Enter car"; shown.ru="Сесть в машину";
      if (state.boarding==Boat) {
        shown.symbol="sailboat.fill"; shown.en="Board boat"; shown.ru="Сесть в лодку";
      } else if (state.boarding==Bike) {
        shown.symbol="motorcycle.fill"; shown.en="Ride motorcycle"; shown.ru="Сесть на мотоцикл";
      } else if (state.boarding==Pilot) {
        shown.symbol="ride.helicopter"; shown.en="Board helicopter"; shown.ru="Сесть в вертолёт";
      }
    }
    if (phone && (phase==PhonePhase::Signal || phase==PhonePhase::Conversation)) {
      const bool connected=phase==PhonePhase::Conversation;
      if (b.action==Accept) {
        shown.symbol=connected ? "checkmark" : "phone.fill";
        shown.en=connected ? "Yes" : "Answer"; shown.ru=connected ? "Да" : "Ответить";
      } else if (b.action==Cancel) {
        shown.symbol="phone.down.fill";
        shown.en=connected ? "No / hang up" : "Decline"; shown.ru=connected ? "Нет / отбой" : "Отклонить";
      } else if (b.action==Down) {
        shown.symbol="forward.end.fill"; shown.en="Skip"; shown.ru="Пропуск";
      }
    }
    shown=StateIcon(layout,shown,state,aiming,canKick && aiming,
                    expanded && layout==Foot ? hud&~Taxi : hud);
    if (!raw) shown=meaning(shown);
    const bool neutralIcon=(state.cue==Cue::StandDeck && b.action==Use) ||
                           (b.action==Reload && (hud&PromptB)) ||
                           (b.action==Sprint && RunExits(layout,hud));
    return {shown,true,neutralIcon};
  }
};
} // namespace touch
