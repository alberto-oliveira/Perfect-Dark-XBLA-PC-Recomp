// TEMP_PROBE: three small in-game checks for the weapons in docs/research/next-weapons.md.
// Nothing here is a weapon: each check is off until its pd_temp_* setting is given.
//
//   cloud    a round cloud that nobody sees through: hides name tags and simulants' targets
//   misfire  this PC's player's gun fires by itself; jam: no simulant can fire
//   hijack   every thrown Laptop sentry changes owner
//
// Header-only, C++17. The settings are in main.cpp ("TEMP_PROBE"), the hooks in
// perfect_dark_config.toml.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

#include "pd_player.h"

namespace pd::probes {

namespace pl = pd::player;

// ---- The cloud ---------------------------------------------------------------------------------
struct Cloud {
  pl::Vec at;
  float radius = 0;
};
// "x,y,z,radius" (one word, as the test pipe's `cvar` wants it). False: no cloud.
inline bool ParseCloud(const std::string& text, Cloud* c) {
  return std::sscanf(text.c_str(), "%f,%f,%f,%f", &c->at.x, &c->at.y, &c->at.z, &c->radius) == 4 && c->radius > 0;
}

// Whether the straight line from `a` to `b` passes through the cloud: find the point of the line
// nearest to the cloud's middle, and see if it is inside.
inline bool Hides(const Cloud& c, pl::Vec a, pl::Vec b) {
  const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
  const float length2 = dx * dx + dy * dy + dz * dz;
  float t = 0;  // how far along the line that point is: 0 at `a`, 1 at `b`
  if (length2 > 0) t = ((c.at.x - a.x) * dx + (c.at.y - a.y) * dy + (c.at.z - a.z) * dz) / length2;
  t = std::clamp(t, 0.0f, 1.0f);
  const float x = a.x + dx * t - c.at.x, y = a.y + dy * t - c.at.y, z = a.z + dz * t - c.at.z;
  return x * x + y * y + z * z < c.radius * c.radius;
}

// ---- The hijack --------------------------------------------------------------------------------
// A thrown Laptop sentry (N64 struct autogunobj; docs/research/custom-weapons.md, "Remote Turret").
// Every PC has a copy. Two fields say whose it is:
constexpr uint32_t kObjOwner = 64;  // u32: the owner's player number ON THIS PC in the top 4 bits
constexpr uint32_t kObjCopy = 91;   // u8, bit 0x80: a copy of another PC's; it only follows orders
// and the real one (its owner's PC) also has a target and the ammo.
constexpr uint32_t kGunTarget = 164;      // u32 prop
constexpr uint32_t kGunTargetTeam = 168;  // u8: the teams it shoots at
constexpr uint32_t kGunAmmo = 169;        // u8
constexpr uint32_t kChrTeam = 293;        // u8, one bit a team

// Gives the sentry to player `n` of this PC (0 = our own player). `chr` = that player's.
inline void GiveSentry(uint8_t* base, uint32_t obj, int n, uint32_t chr) {
  pl::StoreU32(base, obj + kObjOwner, (pl::LoadU32(base, obj + kObjOwner) & 0x0FFFFFFF) | uint32_t(n) << 28);
  base[obj + kObjCopy] = uint8_t((base[obj + kObjCopy] & 0x7F) | (n == 0 ? 0 : 0x80));
  pl::StoreU32(base, obj + kGunTarget, 0);  // the old owner's enemy: it looks for a new one
  base[obj + kGunTargetTeam] = uint8_t(~base[chr + kChrTeam]);
  if (n == 0) base[obj + kGunAmmo] = 200;
}

}  // namespace pd::probes
