// Custom map mechanics (docs/plans/custom-maps.md, step 6): teleporters, jump pads,
// and zones where gravity or walking speed change. A map lists them in its map.txt
// (tools/maps/pdmap/geom.py writes these lines):
//
//   teleportN = x y z radius   tx ty tz facing    step on it -> appear at (tx, ty, tz)
//   jumpN     = x y z radius   tx ty tz apex      step on it -> fly to (tx, ty, tz),
//                                                  `apex` units above the higher end
//   zoneN     = gravity|speed  x0 y0 z0 x1 y1 z1 factor
//
// y values are floor heights; facing is in map degrees (0 = +z, 90 = +x; the game's
// theta runs the other way: theta = 360 - facing).
//
// Who runs what, online: each PC moves its OWN player (positions are sent by the
// owner, so everyone sees the result), and the host moves the simulants (it runs
// them). Nothing new is sent between PCs.
//   teleporter  players (main.cpp, TestTeleport) and simulants (chr_move_to_pos)
//   jump pad    players: an upward fall speed under the game's own gravity, plus a
//               sideways push (the knockback velocity) held for the flight
//   zones       players: gravity (hook in the walk tick) and speed (the move clock)
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "pd_custom_maps.h"

namespace pd::mech {

struct Teleporter {
  float x, y, z, radius;
  float tx, ty, tz, facing;
};
struct JumpPad {
  float x, y, z, radius;
  float tx, ty, tz, apex;
};
struct Zone {
  bool gravity;  // else speed
  float x0, y0, z0, x1, y1, z1, factor;
  bool Contains(float x, float y, float z) const {
    return x >= x0 && x <= x1 && y >= y0 && y <= y1 && z >= z0 && z <= z1;
  }
};

struct Mechanics {
  const pd::maps::Map* map = nullptr;  // whose mechanics these are
  std::vector<Teleporter> teleporters;
  std::vector<JumpPad> jumps;
  std::vector<Zone> zones;
};

inline Mechanics& Get() {
  static Mechanics m;
  return m;
}

// Reads the mechanics of the map on `stage` (once per map; none for other stages).
inline const Mechanics& For(uint32_t stage) {
  Mechanics& m = Get();
  const pd::maps::Map* map = pd::maps::FindByStage(stage);
  if (map == m.map) return m;
  m = Mechanics{};
  m.map = map;
  if (!map) return m;
  for (const auto& [key, value] : map->settings) {
    std::istringstream in(value);
    if (key.rfind("teleport", 0) == 0) {
      Teleporter t{};
      if (in >> t.x >> t.y >> t.z >> t.radius >> t.tx >> t.ty >> t.tz >> t.facing) m.teleporters.push_back(t);
    } else if (key.rfind("jump", 0) == 0) {
      JumpPad j{};
      if (in >> j.x >> j.y >> j.z >> j.radius >> j.tx >> j.ty >> j.tz >> j.apex) m.jumps.push_back(j);
    } else if (key.rfind("zone", 0) == 0) {
      std::string kind;
      Zone z{};
      if (in >> kind >> z.x0 >> z.y0 >> z.z0 >> z.x1 >> z.y1 >> z.z1 >> z.factor) {
        z.gravity = kind == "gravity";
        m.zones.push_back(z);
      }
    }
  }
  REXLOG_INFO("[maps] {}: {} teleporter(s), {} jump pad(s), {} zone(s)", map->folder, m.teleporters.size(),
              m.jumps.size(), m.zones.size());
  return m;
}

// Is (x, z) on a pad of this radius, with the feet at its floor height?
inline bool OnPad(float px, float pz, float feet, float x, float y, float z, float radius) {
  const float dx = px - x, dz = pz - z;
  return dx * dx + dz * dz <= radius * radius && std::fabs(feet - y) < 30.0f;
}

// ---- Jump pads ---------------------------------------------------------------------
// The game's falling (N64 bondwalk.c ~953; XBLA walk tick sub_821032A0): while the feet
// (player+116) are above the ground (+120), the vertical speed (+128, units per 60th of a
// second) loses `gravity` (0.2778, f32 at 0x82002C7C) every 60th. So a launch is just an
// upward speed with the feet lifted off the ground; the game does the rest, collisions
// included. The way across is the knockback velocity (+388, units per 60th), held for
// the flight (the game would otherwise slow it down).
constexpr float kGravity = 0.27777779f;
// Measured (scenario custom-mech6): the knockback velocity moves the player about 2.1
// units per 60th for each unit, so the push is scaled down by that.
constexpr float kPushScale = 1.0f / 2.1f;
constexpr float kMaxFlight60 = 220.0f;  // the game kills a player falling for 4 s (240)

struct Launch {
  float vy;          // upward speed at take-off
  float vx, vz;      // sideways speed for the whole flight
  float frames60;    // flight time
};

// The launch that goes from (x, y, z) to (tx, ty, tz), peaking `apex` above the higher end.
inline Launch PlanJump(float x, float y, float z, float tx, float ty, float tz, float apex, float gravity) {
  const float top = std::fmax(y, ty) + std::fmax(apex, 20.0f);
  const float vy = std::sqrt(2.0f * gravity * (top - y));
  const float up = vy / gravity;
  const float down = std::sqrt(2.0f * (top - ty) / gravity);
  float frames = std::fmin(up + down, kMaxFlight60);
  return {vy, (tx - x) / frames, (tz - z) / frames, frames};
}

// This PC's player in flight (main.cpp keeps it up to date).
struct Flight {
  bool active = false;
  float vx = 0, vz = 0;
  float tx = 0, tz = 0;  // where it lands (the push stops there)
  float frames60 = 0, elapsed60 = 0;
  float cooldown60 = 0;  // no new jump or teleport until this runs out
};
inline Flight g_flight;

// What the zones ask for the local player this frame (main.cpp sets them; read by the
// gravity hook and the move clock).
inline float g_gravity_factor = 1.0f;
inline float g_speed_factor = 1.0f;

}  // namespace pd::mech
