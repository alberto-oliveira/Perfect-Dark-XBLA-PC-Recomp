// Launching a player: an upward speed and a sideways push, applied by the player's OWN
// PC (docs/research/mechanics-probes.md, probe 2). Movement is computed by the PC that
// owns the player and its position is sent to everyone, so a launch of another player
// is a request sent to that player's PC (pd_net_msg.h, channel kChannel), which applies
// it in its next frame.
//
// How a launch works (as the custom maps' jump pads, pd_map_mechanics.h): the walk tick's
// fall code runs while the feet (player+116) are above the ground (+120). So the feet are
// lifted 1 unit and the vertical speed (+128, units per 60th of a second, + = up) set; the
// game's gravity (0.2778 per 60th) makes the arc and ends it on landing (a ceiling stops
// the rise). The sideways part is the knockback velocity (+388), held for the flight.
// Peak height = vy * vy / (2 * 0.2778): vy 10 = 180 units, 15 = 405, 20 = 720.
//
// A packet: {u8 name length, the target's gamertag, f32 vy, f32 vx, f32 vz, f32 hold60}.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "pd_player.h"

namespace pd::motion {

constexpr uint8_t kChannel = 2;  // pd_net_msg.h channel
constexpr uint32_t kFallSpeed = 128;  // player bdeltapos.y
constexpr uint32_t kIsDead = 224;
constexpr uint32_t kFrame60 = pd::player::kGVars + 76;  // 60ths this frame
// The knockback velocity moves the player ~2.1 units per 60th per unit (pd_map_mechanics.h).
constexpr float kPushScale = 1.0f / 2.1f;

struct Launch {
  float vy = 0;          // upward speed at take-off (units per 60th)
  float vx = 0, vz = 0;  // sideways speed (units per 60th)
  float hold60 = 0;      // how long the sideways speed is held (60ths; it stops on landing)
};

// ---- Packets -----------------------------------------------------------------------
inline void PutF32(std::vector<uint8_t>& out, float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  for (int i = 3; i >= 0; --i) out.push_back(uint8_t(u >> (i * 8)));
}
inline float GetF32(const uint8_t* p) {
  const uint32_t u = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
inline std::vector<uint8_t> Encode(const std::string& target, const Launch& l) {
  std::vector<uint8_t> out;
  out.push_back(uint8_t(target.size()));
  out.insert(out.end(), target.begin(), target.end());
  PutF32(out, l.vy);
  PutF32(out, l.vx);
  PutF32(out, l.vz);
  PutF32(out, l.hold60);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, std::string* target, Launch* l) {
  if (in.empty() || in.size() < 1u + in[0] + 16u) return false;
  target->assign(in.begin() + 1, in.begin() + 1 + in[0]);
  const uint8_t* p = in.data() + 1 + in[0];
  *l = {GetF32(p), GetF32(p + 4), GetF32(p + 8), GetF32(p + 12)};
  return true;
}

// The gamertag of this PC's player (config 0; a remote one ends in a line break).
inline std::string LocalName(const uint8_t* base) {
  namespace pl = pd::player;
  std::string name;
  for (uint32_t i = 0; i < 32 && base[pl::kConfigs + pl::kConfigGamertag + i] >= 0x20; ++i) {
    name += char(base[pl::kConfigs + pl::kConfigGamertag + i]);
  }
  return name;
}

// ---- The local player's flight -----------------------------------------------------
struct Flight {
  bool pending = false;  // a launch to start next frame
  Launch next;
  bool active = false;
  Launch now;
  float elapsed60 = 0;
  float start_feet = 0, peak_feet = 0;
  bool hold = false;       // the edge guard stopped the sideways motion: stay over (hold_x, hold_z)
  float hold_x = 0, hold_z = 0;
};
inline Flight g_flight;

// Queue a launch of this PC's player (from a packet or from this PC itself).
inline void Queue(const Launch& l) {
  g_flight.pending = true;
  g_flight.next = l;
}

// Once a frame on this PC's player's turn: start a queued launch, hold the push, end it.
// Returns a log line when something happened (empty otherwise).
inline std::string Tick(uint8_t* base) {
  namespace pl = pd::player;
  Flight& f = g_flight;
  const uint32_t player = pl::Player(base, 0);
  if (!player || pl::LoadU32(base, player + kIsDead) != 0) {
    f = {};
    return {};
  }
  const float feet = pl::LoadF32(base, player + pl::kManGround);
  const float ground = pl::LoadF32(base, player + pl::kGround);
  std::string log;
  if (f.pending) {
    f.pending = false;
    if (feet < ground + 1.0f) pl::StoreF32(base, player + pl::kManGround, ground + 1.0f);  // off the ground
    pl::StoreF32(base, player + kFallSpeed, f.next.vy);
    pl::StoreVec(base, player + pl::kShotSpeed, {f.next.vx * kPushScale, 0.0f, f.next.vz * kPushScale});
    f.active = true;
    f.now = f.next;
    f.elapsed60 = 0;
    f.start_feet = f.peak_feet = feet;
    f.hold = false;
    char line[160];
    std::snprintf(line, sizeof line, "launch: up %.2f, across %.2f %.2f for %.0f/60 s, from feet %.0f", f.now.vy,
                  f.now.vx, f.now.vz, f.now.hold60, feet);
    return line;
  }
  if (!f.active) return {};
  f.elapsed60 += pl::LoadF32(base, kFrame60);
  if (feet > f.peak_feet) f.peak_feet = feet;
  // TEMP_LAUNCH: the flight, every few frames.
  {
    static int n = 0;
    if (++n % 4 == 0) {
      const uint32_t prop = pl::PropOf(base, player);
      REXLOG_INFO("[motion] TEMP t {:.0f} feet {:.1f} ground {:.1f} vy {:.2f} room {}", f.elapsed60, feet, ground,
                  pl::LoadF32(base, player + kFallSpeed), prop ? int(pl::LoadS16(base, prop + pl::kPropRooms)) : -99);
    }
  }
  const bool pushing = f.elapsed60 < f.now.hold60;
  pl::Vec push = pushing ? pl::Vec{f.now.vx * kPushScale, 0.0f, f.now.vz * kPushScale} : pl::Vec{};
  if (f.hold) {
    // The game keeps some sideways speed after the push ends (it fades over ~half a
    // second); a knockback towards the held point cancels it, through the game's own
    // movement (collisions included): enough to cover the gap in ~3 frames, at most 5.
    const pl::Vec at = pl::LoadVec(base, pl::PropOf(base, player) + pl::kPropPos);
    float px = (f.hold_x - at.x) / (3.0f * 2.1f), pz = (f.hold_z - at.z) / (3.0f * 2.1f);
    const float len = std::sqrt(px * px + pz * pz);
    if (len > 5.0f) px *= 5.0f / len, pz *= 5.0f / len;
    push = {px, 0.0f, pz};
  }
  pl::StoreVec(base, player + pl::kShotSpeed, push);
  const bool landed = f.elapsed60 > 6.0f && feet <= ground + 0.5f;
  if (landed || f.elapsed60 > 300.0f) {
    pl::StoreVec(base, player + pl::kShotSpeed, {});
    f.active = false;
    char line[160];
    std::snprintf(line, sizeof line, "landed after %.0f/60 s: peak %.0f above the start, now feet %.0f",
                  f.elapsed60, f.peak_feet - f.start_feet, feet);
    log = line;
  }
  return log;
}

}  // namespace pd::motion
