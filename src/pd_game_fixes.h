// Perfect Dark XBLA PC Recomp - small fixes of the original game's own glitches.
//
//   1. The landing dip. When a player lands from a fall, the game lowers their view for about a
//      second, by up to 90 of its 159 units ("bending the knees"), without slowing them down.
//      Someone running down stairs or a ramp outruns the floor, so to the game they fall and land
//      again and again, and the view sinks to half its height for no visible reason. Here the
//      dip is kept for real drops only (Fall, below).
//   2. The sinking view. The view's height follows an animation of a walking head. Now and then,
//      as it starts or changes, the animation gives a senseless height for two or three frames
//      (measured: -200 units, when it is always 141 to 160). The game smooths the height, so the
//      view sinks by a third and takes a second to come back up. Those frames are left out
//      (SaneHeadHeight).
//      The same made other players' heights run away, until nobody could see or hit them. Where it
//      comes from is put right too (SaneHeadStart).
//   3. Felicity's sliding door at the end of the big hall (pad 76). It opens into a hollow wall,
//      but its face ends up exactly in the wall's own plane (x = -17), so the two flicker
//      through each other. The door now slides a little deeper as it opens (SlideDeeper). Its
//      closed place must stay the game's own: it closes the portal between the two rooms, and a
//      closed door off the portal's plane isn't drawn from the other room (the sky shows).
//
// Header-only, C++17. The hooks are in main.cpp: PdMapGravity, PdLandsSoftly, PdSaneHead,
// PdHeadAnimStart, PdDoorSlide.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "pd_player.h"

namespace pd::fixes {

namespace pl = pd::player;

// ---- 1. The landing dip ------------------------------------------------------------------------
// struct player, all f32 (the walk tick sub_821032A0; N64 bwalk_update_vertical).
constexpr uint32_t kFeet = 116;       // vv_manground: the height of the player's feet
constexpr uint32_t kFloor = 120;      // vv_ground: the height of the floor under them
constexpr uint32_t kFallSpeed = 128;  // bdeltapos.y: upwards, units per 60th of a second

// A drop of the floor smaller than this, in one frame, is a stair's step or a ramp. (From a
// ledge this high the game's own dip would be 8 units: nothing to see.)
constexpr float kLedge = 60.0f;

// The fall of this PC's player that is going on.
struct Fall {
  float drop = 0.0f;   // the most the floor under them went down in one frame
  float floor = 0.0f;  // where it was in the last one
  bool thrown = false; // they went up first (a jump pad, a blast)
};
inline Fall g_fall;

// Each frame the player's feet are above the floor, before the game moves them.
inline void Falling(const uint8_t* base, uint32_t player) {
  const float feet = pl::LoadF32(base, player + kFeet), floor = pl::LoadF32(base, player + kFloor);
  const float speed = pl::LoadF32(base, player + kFallSpeed);
  if (speed == 0.0f) g_fall = {feet - floor, floor};  // it starts: the feet were on the floor until now
  g_fall.drop = std::max(g_fall.drop, g_fall.floor - floor);
  g_fall.floor = floor;
  if (speed > 0.0f) g_fall.thrown = true;
}

// The player lands: true = they only ran down stairs or a ramp, no dip.
inline bool LandsSoftly() {
  const bool softly = !g_fall.thrown && g_fall.drop < kLedge;
  g_fall = {};
  return softly;
}

// ---- 2. The sinking view -------------------------------------------------------------------------
constexpr uint32_t kHeadAnim = 948;       // s32: the head's animation, -1 while dying
constexpr uint32_t kStandHeight = 1052;   // f32: the head's height standing still
constexpr float kHeadLow = 0.8f, kHeadHigh = 1.1f;  // of it; walking gives 0.88 to 1.00

inline float g_head_height = 0.0f;  // the last sensible one, of kStandHeight

// The head's height the animation gave this frame, or the last sensible one instead.
inline float SaneHeadHeight(const uint8_t* base, uint32_t player, float height) {
  const float stand = pl::LoadF32(base, player + kStandHeight);
  if (int32_t(pl::LoadU32(base, player + kHeadAnim)) < 0 || !(stand > 0.0f)) return height;  // a fall to the ground is meant
  const float part = height / stand;
  if (part >= kHeadLow && part <= kHeadHigh) {
    g_head_height = part;
    return height;
  }
  return stand * (g_head_height > 0.0f ? g_head_height : 1.0f);
}

// Where those heights come from. A player's walk switches between two head animations, and the new one
// can start in the middle between two keyframes. The game then works out the height at the keyframe
// before, so that the line to the next one goes through today's height:
//     before = now - (next - now) * x / (1 - x)        x = how far it is to the next one, 0 to 1
// With x near 1 this is anything, and when the next frame reads it with a small x, the head goes there.
// The next start begins from that height: that is how other players' heights ran away, to nan.
// The height at the next keyframe comes straight from the animation, so it can be trusted (98 to 109 units while
// walking and standing): the one before is kept near it.
constexpr uint32_t kHeadModel = 1124;  // struct model: the head's, in the player
constexpr uint32_t kRootNext = 40;     // f32: its root's height at the next keyframe
constexpr uint32_t kRootBefore = 56;   // f32: and at the one before
constexpr float kKeyApart = 0.15f;     // two keyframes are never this far apart (a part of the height; measured: 0.05)

// Keeps the height before, just worked out, near the next one. Returns true if it was changed.
inline bool SaneHeadStart(uint8_t* base, uint32_t root) {
  const float next = pl::LoadF32(base, root + kRootNext), before = pl::LoadF32(base, root + kRootBefore);
  if (!(next > 0.0f) || std::abs(before - next) <= next * kKeyApart) return false;  // (false for a nan)
  const float sane = std::isnan(before) ? next : std::clamp(before, next * (1.0f - kKeyApart), next * (1.0f + kKeyApart));
  pl::StoreF32(base, root + kRootBefore, sane);
  return true;
}

// ---- 3. Doors that show through their wall -------------------------------------------------------
// struct doorobj. The game moves a sliding door to: start + slide * (how far it is open, 0 to 1).
constexpr uint32_t kDoorPad = 6;      // s16: the pad it was placed on
constexpr uint32_t kDoorStart = 140;  // f32 x, y, z: where it is closed
constexpr uint32_t kDoorSlide = 152;  // f32 x, y, z: the way it goes to be fully open

struct DoorSlide {
  int stage;       // g_Stages' stage number
  int pad;         // the door's pad
  float x, y, z;   // the pad's position (nothing is done if the door isn't near it)
  float dx, dy, dz;  // added to the slide
};
constexpr DoorSlide kDoorSlides[] = {
    // Felicity. The hollow of the wall goes from x = -17 to 23, the open door from -17 to -4.
    {0x43, 76, -11.0f, -736.0f, 66.0f, 6.0f, 0.0f, 0.0f},
};

// A sliding door was just made: adds the sideways part to its slide. Returns true if it did.
inline bool SlideDeeper(uint8_t* base, uint32_t door, int stage) {
  for (const DoorSlide& m : kDoorSlides) {
    if (m.stage != stage || m.pad != pl::LoadS16(base, door + kDoorPad)) continue;
    // The door's own position is its middle, so it is within a door's size of the pad.
    const float want[3] = {m.x, m.y, m.z}, add[3] = {m.dx, m.dy, m.dz};
    for (uint32_t i = 0; i < 3; ++i)
      if (std::abs(pl::LoadF32(base, door + kDoorStart + i * 4) - want[i]) > 150.0f) return false;
    for (uint32_t i = 0; i < 3; ++i) {
      const uint32_t at = door + kDoorSlide + i * 4;
      pl::StoreF32(base, at, pl::LoadF32(base, at) + add[i]);
    }
    return true;
  }
  return false;
}

}  // namespace pd::fixes
