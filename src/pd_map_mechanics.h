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
#include "pd_stage_layouts.h"

namespace pd::mech {

struct Teleporter {
  float x, y, z, radius;
  float tx, ty, tz, facing;
  bool bots = true;  // simulants take it too (a custom map's always do)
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

// A fall catch (pd_stage_layouts.h): falling in the box, no floor below -> the
// nearest landing.
struct FallCatch {
  float x0, z0, x1, z1, below_y;
  std::vector<pd::stages::StageLanding> landings;
};

struct Mechanics {
  int stage = -1;                      // whose mechanics these are (-1: none read yet)
  bool any = false;                    // the stage has mechanics (a custom map, or a solo
                                       // stage with teleporters in pd_stage_layouts.h)
  const pd::maps::Map* map = nullptr;  // the custom map, if it is one
  std::vector<Teleporter> teleporters;
  std::vector<JumpPad> jumps;
  std::vector<Zone> zones;
  std::vector<FallCatch> catches;
};

inline Mechanics& Get() {
  static Mechanics m;
  return m;
}

// Reads the mechanics of `stage` (once per stage): a custom map's from its map.txt, a
// solo stage's teleporters from its pd_stage_layouts.h entry; none for other stages.
inline const Mechanics& For(uint32_t stage) {
  Mechanics& m = Get();
  if (int(stage) == m.stage) return m;
  m = Mechanics{};
  m.stage = int(stage);
  const pd::maps::Map* map = pd::maps::FindByStage(stage);
  m.map = map;
  if (!map) {
    const pd::stages::StageLayout* layout = pd::stages::FindStageLayout(stage);
    if (!layout || (layout->teleporters.empty() && layout->catches.empty())) return m;
    for (const pd::stages::StageTeleporter& s : layout->teleporters) {
      m.teleporters.push_back({s.x, s.y, s.z, s.radius, s.tx, s.ty, s.tz, s.facing, s.bots});
    }
    for (const pd::stages::StageFallCatch& c : layout->catches) {
      m.catches.push_back({c.x0, c.z0, c.x1, c.z1, c.below_y, c.landings});
    }
    m.any = true;
    REXLOG_INFO("[maps] stage 0x{:02X}: {} teleporter(s), {} fall catch(es)", stage, m.teleporters.size(),
                m.catches.size());
    return m;
  }
  m.any = true;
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
