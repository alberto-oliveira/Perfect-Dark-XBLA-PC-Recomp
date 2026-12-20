// Perfect Dark XBLA PC Recomp - hand-picked layouts for the solo stages as arenas.
//
// pd_stages.h picks each solo stage's spawn points and weapon spawns by itself.
// Where its picks play badly, a stage's entry here overrides them:
//   spawns   the spawn pads (up to 24). Empty = picked automatically.
//   weapons  weapon spawn pads, in location order (up to 16): the first gets
//            location 0 (weapon slot 1), and so on. Locations left over are
//            picked automatically, away from the spawns and these pads.
//   no_doors leave every door of the solo setup out (the doorways stay open).
//   teleporters  step on one and appear elsewhere (pd_map_mechanics.h runs them, as
//            on the custom maps): positions in world units, y = the floor's height;
//            facing in map degrees (0 = +z, 90 = +x). `marker_pad` (-1 = none) gets a
//            marker object, so players can see where a teleporter is.
//   catches  fall catches: a player falling inside the box with no floor under them
//            (off a roof whose room has no portal to the ground's rooms, so the fall
//            would never end) is put down on the nearest landing point.
//
// Pad numbers come from the pad marking keys (pd_solo_mark_keys): in a match on
// the stage, stand where you want a spawn point or a weapon and press the key; the
// log line gives the pad. Every PC must have the same table (the same build), as
// each one builds the stage's setup itself.
#pragma once

#include <cstdint>
#include <vector>

namespace pd::stages {

struct StageTeleporter {
  float x, y, z, radius;     // where: step within `radius` of (x, z), feet near floor y
  float tx, ty, tz, facing;  // where to: the floor point and the direction you face
  int marker_pad = -1;       // a pad for the marker object
  bool bots = false;         // simulants take it too (only where waypoints go on from
                             // its far end; a solo stage's roof has none)
};

// A point on a floor: y = the floor's height, facing in map degrees.
struct StageLanding {
  float x, y, z, facing;
};

struct StageFallCatch {
  float x0, z0, x1, z1;  // the box, seen from above
  float below_y;         // the feet below this height (under the roof's lowest eaves)
  std::vector<StageLanding> landings;
};

struct StageLayout {
  uint8_t stagenum;
  std::vector<int> spawns;
  std::vector<int> weapons;
  bool no_doors = false;
  std::vector<StageTeleporter> teleporters;
  std::vector<StageFallCatch> catches;
};

// The hand-picked layout of a stage, or nullptr (all picks automatic).
inline const StageLayout* FindStageLayout(uint32_t stagenum) {
  static const std::vector<StageLayout> layouts = {
      // {stage, {spawn pads}, {weapon pads}}, e.g.
      // {0x30, {}, {101, 245, 17}},  // Defection: 3 weapons by hand, 13 automatic

      // Defection: 15 spawn points, 7 weapons by hand (9 automatic). Not in the Arena
      // list since the arena refresh (2026-12-19); kept as the worked example.
      {0x30,
       {484, 477, 486, 491, 499, 500, 527, 599, 478, 473, 468, 423, 251, 225, 414},
       {484, 493, 499, 223, 431, 308, 276}},

      // Carrington Villa: automatic spawns and weapons, no doors (the user's choice,
      // 2026-12-19: the house plays as one open space).
      // Three teleporters on the ground (marked on their pads) go up to the house's
      // roof, which has floor collision but no waypoints (players only). Back down:
      // drop off its edge. The roof's room (101) has no portal to the ground's rooms,
      // so a player walking off it would fall through the world: the fall catch puts
      // them down on the nearest ground point. Floors measured with villa-roof-probe.
      {0x2C, {}, {}, /*no_doors=*/true,
       {
           // east lawn (pad 120) -> the north slope, looking south across the roof
           {85, 0, 1700, 60, -1200, 377, 300, 0, 120},
           // north path (pad 140) -> the south slope, looking north across the roof
           {-1342, -675, -834, 60, -1200, 359, 2450, 180, 140},
           // west garden (pad 99) -> the west slope, looking east to the harbour
           {-4642, -900, 115, 60, -2500, 343, 1400, 270, 99},
       },
       {
           {-3500, -1500, 800, 3500, 250,
            {
                {-600, 0, 1350, 0},       // the inner courtyard
                {85, 0, 1700, 90},        // the east lawn (pad 120)
                {-1342, -675, -834, 180}, // the north path (pad 140)
                {-4642, -900, 115, 270},  // the west garden (pad 99)
            }},
       }},
  };
  for (const StageLayout& layout : layouts) {
    if (layout.stagenum == stagenum) return &layout;
  }
  return nullptr;
}

}  // namespace pd::stages
