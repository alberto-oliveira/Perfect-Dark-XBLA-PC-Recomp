// Zones: an area with an effect, which every PC applies to its OWN player
// (docs/research/mechanics-probes.md, probe 3).
//
// A zone is placed once: the PC that makes it keeps it and sends it to every other PC
// (pd_net_msg.h, channel kChannel). From then on each PC ages the zone on its own and,
// every frame, checks only its own player against it and applies the effect to itself.
// The effect is never sent: the victim's PC is the authority on "am I inside", exactly as
// it is on its own movement. (The host does the same for the simulants it runs: not done
// yet.)
//
// Effects (Type):
//   kGravity  the walk tick's gravity times `strength` (pd_map_mechanics.h's factor)
//   kSlow     movement and stick aim on a clock times `strength` (the same move clock as
//             Chronos and the maps' speed zones)
//   kHurt     `strength` damage a second, credited to the zone's owner (a kill is theirs)
//   kDark     a blackout: every PC switches off the lights of the rooms the zone touches
//             (the game's own room_set_lights_on, as a light switch does) and back on when
//             it ends. Not a per-player effect: every PC applies it to its own picture.
//   kSeal     the doors within the zone's radius are locked on every PC (a key nobody
//             holds) until it ends, then get their own keys back (main.cpp PdSealZonesTick)
//   kBlip     a decoy: every PC's radar shows a player's dot at the zone's centre while it
//             lasts (main.cpp PdRadarDecoys, from the radar's hook)
//
// A packet: {u8 type, f32 x y z radius height life60 strength, u8 owner length, owner}.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "pd_motion.h"  // PutF32 / GetF32
#include "pd_player.h"

namespace pd::zones {

constexpr uint8_t kChannel = 3;  // pd_net_msg.h channel

enum Type : uint8_t { kGravity = 1, kSlow = 2, kHurt = 3, kDark = 4, kSeal = 5, kBlip = 6 };

struct Zone {
  uint8_t type = 0;
  float x = 0, y = 0, z = 0;  // y = the floor at its centre
  float radius = 0, height = 0;
  float life60 = 0;           // 60ths of a second left
  float strength = 0;
  std::string owner;          // the gamertag of the player who made it
};

inline std::vector<Zone> g_zones;

// The rooms the dark zones switched off on this PC (to switch back on: only these, so a
// room that was already dark, from a light switch or shot lights, stays dark).
inline std::vector<int16_t> g_darkened;

// The doors the seal zones locked on this PC, with the keys they had before.
struct SealedDoor {
  uint32_t obj = 0;
  uint32_t keys = 0;
};
inline std::vector<SealedDoor> g_sealed;

// Does the circle of a zone touch a room's bounding box (x and z only: a zone reaches the
// whole height of the rooms it touches)?
inline bool TouchesBox(const Zone& z, float minx, float minz, float maxx, float maxz) {
  const float cx = std::clamp(z.x, minx, maxx), cz = std::clamp(z.z, minz, maxz);
  const float dx = z.x - cx, dz = z.z - cz;
  return dx * dx + dz * dz <= z.radius * z.radius;
}

inline std::vector<uint8_t> Encode(const Zone& z) {
  std::vector<uint8_t> out{z.type};
  for (float f : {z.x, z.y, z.z, z.radius, z.height, z.life60, z.strength}) pd::motion::PutF32(out, f);
  out.push_back(uint8_t(z.owner.size()));
  out.insert(out.end(), z.owner.begin(), z.owner.end());
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Zone* z) {
  if (in.size() < 30 || in.size() < 30u + in[29]) return false;
  const uint8_t* p = in.data() + 1;
  z->type = in[0];
  float* f[] = {&z->x, &z->y, &z->z, &z->radius, &z->height, &z->life60, &z->strength};
  for (int i = 0; i < 7; ++i) *f[i] = pd::motion::GetF32(p + i * 4);
  z->owner.assign(in.begin() + 30, in.begin() + 30 + in[29]);
  return true;
}

// A cylinder standing on the zone's floor: inside when the feet are within the radius
// and between a little under the floor and `height` above it.
inline bool Inside(const Zone& z, float x, float feet, float zz) {
  const float dx = x - z.x, dz = zz - z.z;
  return dx * dx + dz * dz <= z.radius * z.radius && feet >= z.y - 30.0f && feet <= z.y + z.height;
}

// Ages every zone by `dt60` and drops the ones that ran out.
inline void Age(float dt60) {
  for (Zone& z : g_zones) z.life60 -= dt60;
  g_zones.erase(std::remove_if(g_zones.begin(), g_zones.end(), [](const Zone& z) { return z.life60 <= 0.0f; }),
                g_zones.end());
}

// What the zones the local player stands in ask for this frame.
struct Effect {
  float gravity = 1.0f;     // the strongest change wins (the lowest gravity, the slowest clock)
  float speed = 1.0f;
  float hurt = 0.0f;        // damage a second
  std::string hurt_owner;   // credited to (the strongest hurt zone's owner)
  int count = 0;
};
inline Effect EffectAt(float x, float feet, float zz) {
  Effect e;
  float strongest_hurt = 0.0f;
  for (const Zone& z : g_zones) {
    if (!Inside(z, x, feet, zz)) continue;
    ++e.count;
    if (z.type == kGravity) e.gravity = std::min(e.gravity, z.strength);
    if (z.type == kSlow) e.speed = std::min(e.speed, z.strength);
    if (z.type == kHurt) {
      e.hurt += z.strength;
      if (z.strength > strongest_hurt) strongest_hurt = z.strength, e.hurt_owner = z.owner;
    }
  }
  return e;
}

}  // namespace pd::zones
