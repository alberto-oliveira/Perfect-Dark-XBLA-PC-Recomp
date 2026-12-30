// Perfect Dark XBLA PC Recomp - the geometry of a shot: reflections, walls, bodies.
//
// Shared by the custom weapons whose shots do more than the game's own hit: the Shredder's
// ricochets (pd_shredder.h), the Chameleon's shots through walls, Chronos, the drones... It
// began as the Ricochet Laser's header (the Carom LX, replaced by the Shredder). The game
// calls that use it (finding walls, sparks) are the Rico* functions in main.cpp.
//
// Header-only, C++17.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pd::ricochet {

constexpr uint8_t kWeaponLaser = 29;
constexpr uint32_t kPlayerWeapon = 5544;   // s8: the weapon a player holds
constexpr uint32_t kPlayerCamera = 7128;   // f32[3]: where the player's camera is

struct Vec {
  float x, y, z;
};
inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator*(Vec a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Length(Vec a) { return std::sqrt(Dot(a, a)); }

// The reflection of direction `d` off a surface with unit normal `n`.
inline Vec Reflect(Vec d, Vec n) { return d - n * (2.0f * Dot(d, n)); }

// ---- Bodies -------------------------------------------------------------------------
//
// A player or a simulant is a vertical capsule: its axis from the feet (a player's prop is
// at eye height: feet = eye - eye height) to just above the eyes, kPlayerRadius thick.
constexpr float kPlayerRadius = 30.0f;
constexpr float kPlayerAboveEyes = 10.0f;

// Closest approach of segment AB to segment CD: returns the squared distance
// and sets `s` to the position along AB (0 = A, 1 = B) where it happens.
// (The standard clamped closest-points computation for two segments.)
inline float SegmentDistance2(Vec a, Vec b, Vec c, Vec d, float* s) {
  const Vec d1 = b - a, d2 = d - c, r = a - c;
  const float aa = Dot(d1, d1), ee = Dot(d2, d2), f = Dot(d2, r);
  float sc = 0.0f, tc = 0.0f;
  if (aa <= 1e-6f && ee <= 1e-6f) {
    sc = tc = 0.0f;
  } else if (aa <= 1e-6f) {
    tc = std::clamp(f / ee, 0.0f, 1.0f);
  } else {
    const float cc = Dot(d1, r);
    if (ee <= 1e-6f) {
      sc = std::clamp(-cc / aa, 0.0f, 1.0f);
    } else {
      const float bb = Dot(d1, d2), denom = aa * ee - bb * bb;
      sc = denom > 1e-6f ? std::clamp((bb * f - cc * ee) / denom, 0.0f, 1.0f) : 0.0f;
      tc = (bb * sc + f) / ee;
      if (tc < 0.0f) {
        tc = 0.0f;
        sc = std::clamp(-cc / aa, 0.0f, 1.0f);
      } else if (tc > 1.0f) {
        tc = 1.0f;
        sc = std::clamp((bb - cc) / aa, 0.0f, 1.0f);
      }
    }
  }
  *s = sc;
  const Vec diff = (a + d1 * sc) - (c + d2 * tc);
  return Dot(diff, diff);
}

// ---- Walls ---------------------------------------------------------------------------

// What a line can meet in the collision geometry (the game's CDTYPE_*): the stage's walls and
// floors (0x20), doors (0x02), objects (0x01).
constexpr uint32_t kCdTypeWalls = 0x20 | 0x02;
constexpr uint32_t kCdTypeProps = 0x01 | 0x02;
constexpr uint32_t kCdTypeGlass = 0x10;  // the N64's CDTYPE_PATHBLOCKER: standing panes of glass are no plain objects
// What a line stops at, by the marks on each piece of collision (N64 GEOFLAG_*): WALL 4, BLOCK_SIGHT 8,
// BLOCK_SHOOT 0x10. A pane that lies flat (Grid's glass floor) is marked as a floor only (1 | 2).
constexpr uint32_t kGeoWalls = 4 | 8 | 0x10;
constexpr uint32_t kGeoFloors = 1 | 2;

constexpr float kReach = 20000.0f;  // how far a line is followed
constexpr float kOffWall = 2.0f;    // a bounce starts this far off the wall, so its own wall is not hit again
constexpr float kProbe = 30.0f;     // how far either side of the game's hit point a shot's wall is looked for

// Hand fields: hands[2] at player+1632, 1956 bytes each; +1372 = where the hand's last shot hit
// (bgun_set_hit_pos sub_821776F0); +884 = its muzzle in the world, as last drawn.
constexpr uint32_t kHandHitPos = 1372;
constexpr uint32_t kHandMuzzlePos = 884;

// sparks_create (sub_8215CD58: room, prop, position, direction, normal, type) with the game's
// default type, as shot_calculate_hits calls it for a wall hit.
constexpr uint32_t kSparkTypeDefault = 0;

// ---- The game's beams -----------------------------------------------------------------
// struct beam (44 bytes; N64 gunfx.c): +0 s8 age (-1 = not in use), +1 s8 weapon, +4 from, +16
// direction, then these. beam_create (sub_82182130) fills one, beam_render (sub_82182A30)
// draws it. The Phantom's, the drones' and Gemini's beams are such structs of our own.
constexpr uint32_t kBeamWeapon = 1;    // s8
constexpr uint32_t kBeamMaxDist = 28;  // f32
constexpr uint32_t kBeamMinDist = 36;  // f32: the streak's length
constexpr uint32_t kBeamDist = 40;     // f32: how far its head has gone

}  // namespace pd::ricochet
