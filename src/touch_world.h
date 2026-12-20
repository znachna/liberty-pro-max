#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>

namespace touch {
struct WorldPoint { float x, y, z; };
struct ScreenPoint { float x, y; };
constexpr uint32_t noHandle = 0xffffffffu;
struct CarHint { bool nearby = false, bearing = false; ScreenPoint direction{}; uint32_t handle=noHandle; };

// Local coordinates relative to the ped pivot. A hit against a broad
// bounding box alone is insufficient (e.g. interiors and sloped roads).
struct Barrier { ScreenPoint side{}; bool climb=false; };
template<class Hit>
inline Barrier ProbeBarrier(float fx,float fy,Hit hit) {
  const float len=std::hypot(fx,fy);
  if (!(len>.01f && len<2.f)) return {};
  fx/=len; fy/=len;
  Barrier best{};
  float score=-2;
  for (const auto d:{ScreenPoint{fx,fy},{-fy,fx},{fy,-fx},{-fx,-fy}}) {
    auto at=[&](float dist,float lateral,float z) {
      return WorldPoint{dist*d.x-lateral*d.y,dist*d.y+lateral*d.x,z};
    };
    auto wall=[&](float reach,float lateral,float z) {
      return hit(at(.08f,lateral,z),at(reach,lateral,z));
    };
    // A narrow post, a single corner or a distant wall cannot pass.
    if (!wall(.76f,0,.04f) || !wall(.76f,-.19f,.04f) || !wall(.76f,.19f,.04f)) continue;
    const float facing=fx*d.x+fy*d.y;
    const float value=facing+(wall(.5f,0,.04f) ? 3.f : 0.f);
    if (value>score) { best.side=d; score=value; }
    if (facing>.9f && !wall(1.02f,0,1.10f) && !wall(1.02f,-.19f,1.10f) &&
        !wall(1.02f,.19f,1.10f) && !hit(at(.1f,0,.60f),at(.1f,0,1.10f)))
      best.climb=true;
  }
  return best;
}

inline float Distance2(WorldPoint a, WorldPoint b) {
  const float x=a.x-b.x, y=a.y-b.y, z=a.z-b.z;
  return x*x + y*y + z*z;
}
inline bool NearCar(WorldPoint player, WorldPoint car, bool current) {
  const float range = current ? 5.f : 4.4f;
  return std::abs(player.z-car.z) < 2.1f && Distance2(player,car) <= range*range;
}

// Measure a tap against the projected body segment in screen-height units.
// Keep distant people tappable without expanding large nearby targets too far.
inline float BodyHit(ScreenPoint p, ScreenPoint lower, ScreenPoint upper, float aspect) {
  const float dx=(upper.x-lower.x)*aspect, dy=upper.y-lower.y;
  const float x=(p.x-lower.x)*aspect, y=p.y-lower.y;
  const float len2=dx*dx+dy*dy;
  const float t=std::clamp((x*dx+y*dy)/std::max(.000001f,len2),0.f,1.f);
  const float d2=(x-t*dx)*(x-t*dx)+(y-t*dy)*(y-t*dy);
  const float radius=std::clamp(.22f*std::sqrt(len2),.044f,.09f);
  return d2 <= radius*radius ? d2 : -1.f;
}

enum class Zone { Head, Torso, Legs };
inline Zone StepZone(Zone current,int step) {
  return Zone(std::clamp(int(current)+step,0,2));
}
inline Zone TapZone(float tapY,float topY,float bottomY) {
  if (!(bottomY-topY>.018f)) return Zone::Torso;
  const float height=(tapY-topY)/(bottomY-topY);
  return height<.17f ? Zone::Head : height>.62f ? Zone::Legs : Zone::Torso;
}
struct Pick { ScreenPoint point; float aspect; uint64_t serial; };

// No guest pointers cross threads. Generation-tagged pool handles are
// validated again on the game thread when the virtual LT reaches the player.
struct FightOrder {
  uint64_t serial;
  uint32_t handle;
  bool following;
};

class WorldInput {
  std::mutex mutex;
  uint64_t serial = 0;
  std::optional<Pick> pending;
  uint32_t ready = noHandle, requested = noHandle;
  uint32_t pinned = noHandle, zoneTarget = noHandle;
  Zone zone=Zone::Torso;
  uint32_t chosen=noHandle, tracked=noHandle;
  bool fresh = false, missed = false, selecting = false, unopposed = false;
  CarHint car{};
 public:
  void tap(ScreenPoint point, float aspect) {
    std::lock_guard lock(mutex);
    selecting=true;
    unopposed=false;
    pending = Pick{point,aspect,++serial};
    pinned = ready = requested = noHandle;
    fresh = missed = false;
  }
  std::optional<Pick> takeTap() {
    std::lock_guard lock(mutex);
    auto p = pending;
    pending.reset();
    return p;
  }
  void resolve(Pick p, uint32_t handle, Zone part=Zone::Torso) {
    std::lock_guard lock(mutex);
    if (p.serial == serial) {
      selecting=false;
      ready = handle;
      zoneTarget=handle;
      zone=part;
      missed = (handle == noHandle);
    }
  }
  Zone preferredZone(uint32_t target) {
    std::lock_guard lock(mutex);
    return zoneTarget==noHandle || zoneTarget==target ? zone : Zone::Torso;
  }
  Zone zoneFor(uint32_t target) {
    std::lock_guard lock(mutex);
    if (target!=zoneTarget) {
      if (selecting || fresh || ready!=noHandle) return Zone::Torso;
      if (zoneTarget!=noHandle) zone=Zone::Torso;
      zoneTarget=target;
    }
    return zone;
  }
  void stepZone(int step) {
    std::lock_guard lock(mutex);
    zone=StepZone(zone,step);
  }
  bool takeMiss() {
    std::lock_guard lock(mutex);
    const bool result=missed;
    missed=false;
    return result;
  }
  bool latch() {
    std::lock_guard lock(mutex);
    if (ready == noHandle) return false;
    chosen=requested=ready;
    ready = noHandle;
    fresh = true;
    return true;
  }
  uint32_t remember(uint32_t current) {
    std::lock_guard lock(mutex);
    if (current!=noHandle) tracked=current;
    return tracked;
  }
  uint32_t deliberate() {
    std::lock_guard lock(mutex);
    return chosen;
  }
  void releaseChoice(uint32_t old) {
    std::lock_guard lock(mutex);
    if (chosen==old) chosen=noHandle;
  }
  void nearest() {
    std::lock_guard lock(mutex);
    fresh = true;
  }
  void resumeTarget(uint32_t h) {
    std::lock_guard lock(mutex);
    // Do not supersede a newer tap. A confirmed handle still has to pass
    // normal weapon eligibility and pool-generation checks before use.
    if (selecting || fresh || ready!=noHandle || missed) return;
    requested=h;
    fresh=true;
  }
  bool takeTarget(uint32_t& handle) {
    std::lock_guard lock(mutex);
    handle = requested;
    requested = noHandle;
    const bool result = fresh;
    fresh = false;
    return result;
  }
  // Never hold the input mutex while calling the guest. A tap, layout
  // change or cancellation during a query supersedes its result.
  std::optional<FightOrder> fight() {
    std::lock_guard lock(mutex);
    if (selecting || missed || ready!=noHandle || (!fresh && pinned==noHandle)) return {};
    FightOrder order{serial,fresh ? requested : pinned,!fresh};
    fresh=false;
    requested=noHandle;
    return order;
  }
  bool finishFight(FightOrder order, uint32_t handle) {
    std::lock_guard lock(mutex);
    if (order.serial!=serial) return false;
    pinned=handle;
    // A first punch with nobody nearby still works on breakable objects.
    // Losing an established lock or missing a deliberate tap cancels all hits.
    unopposed=handle==noHandle && !order.following && order.handle==noHandle;
    missed=handle==noHandle && !unopposed;
    return true;
  }
  bool takeUnopposed() {
    std::lock_guard lock(mutex);
    const bool result=unopposed;
    unopposed=false;
    return result;
  }
  void clear() {
    std::lock_guard lock(mutex);
    ++serial;
    pending.reset();
    fresh = missed = selecting = unopposed = false;
    tracked = chosen = pinned = requested = ready = zoneTarget = noHandle;
    zone=Zone::Torso;
  }
  void nearby(CarHint value) { std::lock_guard lock(mutex); car = value; }
  CarHint nearby() { std::lock_guard lock(mutex); return car; }
};
inline WorldInput world;

inline float Steer(float previous, int direction, double seconds) {
  const float step = float(seconds) * (direction == 0 ? 14.f : previous*direction < 0 ? 18.f : 8.f);
  return previous + std::clamp(float(direction)-previous,-step,step);
}
}  // namespace touch
