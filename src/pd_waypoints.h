// Perfect Dark XBLA PC Recomp - rooms with more than 255 bot waypoints.
//
// The game keeps each room's waypoint count in a u8 (struct room +0x09,
// `numwaypoints`). setup_load_waypoints (sub_821F06A0) sorts every waypoint by
// its pad's room into g_Vars.waypointnums, sets each room's `firstwaypoint`
// (a u16, +0x0C) and counts the room's waypoints with `numwaypoints++`. Past 255
// the count wraps: a custom map room with 496 waypoints ends up with 240.
//
// waypoint_find_closest_to_pos (sub_821EF0F8) only looks at the first
// `numwaypoints` entries of each room, so in such a room it misses most of the
// waypoints near a simulant and picks one in a neighbouring room (a roof above
// it, or one far away): the simulant walks under it and gets stuck. That's what
// happened in Spires' atria. No vanilla room has more than 255 waypoints.
//
// The fix keeps the game's code and only replaces the count it reads:
//   - while the game counts (one hook per `numwaypoints++`), we count too, in a
//     u16 table of our own;
//   - where the game reads `numwaypoints` (the closest-waypoint lookup and the
//     defend-pad search in botroom sub_820CDAB0), a hook puts our count in the
//     register instead.
// The hooks are in perfect_dark_hooks.cpp (PdHookWaypoints*), the addresses in
// perfect_dark_config.toml. Header-only, C++17.
#pragma once

#include <array>
#include <cstdint>

namespace pd::waypoints {

// Room numbers are s16; the vanilla stages and our maps stay far below this.
constexpr int kMaxRooms = 2048;

struct Counts {
  std::array<uint16_t, kMaxRooms> per_room{};
  bool valid = false;  // false while the game is (re)building its counts
};

inline Counts& State() {
  static Counts counts;
  return counts;
}

// setup_load_waypoints, just before it resets every room's count: start again.
inline void Clear() {
  Counts& c = State();
  c.per_room.fill(0);
  c.valid = false;
}

// setup_load_waypoints, at its `numwaypoints++` for `room` (the game has
// already left out the AIDROP pads and room -1).
inline void Count(int room) {
  if (room >= 0 && room < kMaxRooms) ++State().per_room[room];
}

// setup_load_waypoints, at its end: the table can be used.
inline void Finish() { State().valid = true; }

// The room's true waypoint count, or `game_count` (the game's own u8) when the
// table isn't ready, the room is out of range, or the table doesn't match the
// game (our count must be the u8 before it wrapped: equal modulo 256; anything
// else means the table is from another stage).
inline uint32_t RoomCount(int room, uint32_t game_count) {
  const Counts& c = State();
  if (!c.valid || room < 0 || room >= kMaxRooms) return game_count;
  const uint32_t ours = c.per_room[room];
  return (ours & 0xFF) == (game_count & 0xFF) ? ours : game_count;
}

}  // namespace pd::waypoints
