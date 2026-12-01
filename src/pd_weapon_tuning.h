// Perfect Dark XBLA PC Recomp - power, fire rate and clip size for the custom weapons.
//
// Every custom weapon (pd_custom_weapons.h) has three host settings besides its own:
//   - power, %: its shots' damage (chr_damage scales it: main.cpp PdCustomPower);
//   - fire rate, %: how soon it fires again (100 = as made, 200 = twice as often);
//   - clip, rounds (for the weapons that have ammo).
// Chronos also has the most ammo a player can carry (pd_chronos_max_ammo, pd_slow.h).
//
// How a weapon's timing works (N64 bondgun.c, funcdef_shoot): after a shot the recoil
// animation runs unk24 + unk25 frames (+0x24, +0x25). Then, if unk27 (+0x27) >= 0, a NEW
// press of the trigger fires at once; with unk27 = -1 every shot also waits
// recoverytime60 (+0x18) frames. So the shortest time between two shots is the recoil
// alone (unk27 >= 0) or recoil + recovery (unk27 = -1). A fire rate other than 100% sets
// unk27 = -1 and picks the recovery that makes that time 100 / rate as long; if even the
// recoil is too long for it, the recoil timings are shortened too.
//
// A custom weapon's definition is a copy of its base weapon's (pd::custom::Install), but
// its function and ammo definitions are still the base weapon's own: changing them would
// change the base weapon too. So the weapon first gets copies of its own (OwnFunction,
// OwnAmmo); Chronos and the Chameleon already make theirs.
//
// Header-only, C++17.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "pd_custom_weapons.h"
#include "pd_player.h"

namespace pd::tuning {

namespace pl = pd::player;

// Weapon definition (struct weapondef) and function definition (funcdef_shoot) fields.
constexpr uint32_t kDefFunctions = 0x14;  // u32 functions[2]
constexpr uint32_t kDefAmmo = 0x1C;       // u32 ammos[2]: the primary's ammo definition
constexpr uint32_t kFuncRecovery = 0x18;  // s8 recoverytime60
constexpr uint32_t kFuncUnk24 = 0x24;     // s8 recoil timings
constexpr uint32_t kFuncUnk25 = 0x25;
constexpr uint32_t kFuncUnk27 = 0x27;
constexpr uint32_t kFuncCopySize = 0x70;  // funcdef_shootprojectile is 0x62 bytes, funcdef_shoot 0x3D
constexpr uint32_t kAmmoDefSize = 0x14;   // struct ammodef
constexpr uint32_t kAmmoClip = 0x08;      // s16 clip size

// One shooting function of a custom weapon, and its timings as made.
struct Shot {
  uint32_t func = 0;  // its own function definition (0 = none)
  int8_t unk24 = 0, unk25 = 0, recovery = 0, unk27 = 0;
};

// What each custom weapon has (by its index in pd::custom::kList), set up once by Own*.
struct Weapon {
  Shot shots[2];       // primary, secondary (only the shooting ones are tuned)
  uint32_t ammo = 0;   // its own ammo definition (0 = it has no ammo)
  int16_t clip = 0;    // its clip as made
};
inline Weapon g_weapons[pd::custom::kCount];

// The settings in use (the host's online), by weapon index: written each frame by main.cpp.
struct Settings {
  int32_t power = 100;      // %
  int32_t fire_rate = 100;  // %
  int32_t clip = 0;         // rounds; 0 = as made
};
inline Settings g_settings[pd::custom::kCount];

// Gives weapon `number` its own copy of function `slot` (0 primary, 1 secondary) if it
// still uses its base weapon's, and notes its timings. `alloc(size)` returns guest heap
// memory. Run after the weapon's own installer (which may already have made a copy).
template <typename Alloc>
inline void OwnFunction(uint8_t* base, uint32_t number, int slot, Alloc alloc) {
  const int index = pd::custom::IndexOf(number);
  if (index < 0) return;
  const uint32_t def = pl::LoadU32(base, pd::custom::kWeapons + number * 4);
  const uint32_t base_def = pl::LoadU32(base, pd::custom::kWeapons + pd::custom::kList[index].base * 4);
  if (!def || !base_def) return;
  const uint32_t field = kDefFunctions + uint32_t(slot) * 4;
  uint32_t func = pl::LoadU32(base, def + field);
  if (!func) return;
  if (func == pl::LoadU32(base, base_def + field)) {  // still the base weapon's: copy it
    const uint32_t copy = alloc(kFuncCopySize);
    if (!copy) return;
    std::memcpy(base + copy, base + func, kFuncCopySize);
    pl::StoreU32(base, def + field, copy);
    func = copy;
  }
  Shot& s = g_weapons[index].shots[slot];
  s.func = func;
  s.unk24 = int8_t(base[func + kFuncUnk24]);
  s.unk25 = int8_t(base[func + kFuncUnk25]);
  s.recovery = int8_t(base[func + kFuncRecovery]);
  s.unk27 = int8_t(base[func + kFuncUnk27]);
}

// Gives weapon `number` its own copy of its primary ammo definition if it still uses its
// base weapon's (same ammo type, so ammo crates keep working), and notes its clip.
template <typename Alloc>
inline void OwnAmmo(uint8_t* base, uint32_t number, Alloc alloc) {
  const int index = pd::custom::IndexOf(number);
  if (index < 0) return;
  const uint32_t def = pl::LoadU32(base, pd::custom::kWeapons + number * 4);
  const uint32_t base_def = pl::LoadU32(base, pd::custom::kWeapons + pd::custom::kList[index].base * 4);
  if (!def || !base_def) return;
  uint32_t ammo = pl::LoadU32(base, def + kDefAmmo);
  if (!ammo) return;  // no ammo (the Laser's)
  if (ammo == pl::LoadU32(base, base_def + kDefAmmo)) {
    const uint32_t copy = alloc(kAmmoDefSize);
    if (!copy) return;
    std::memcpy(base + copy, base + ammo, kAmmoDefSize);
    pl::StoreU32(base, def + kDefAmmo, copy);
    ammo = copy;
  }
  g_weapons[index].ammo = ammo;
  g_weapons[index].clip = int16_t((base[ammo + kAmmoClip] << 8) | base[ammo + kAmmoClip + 1]);
}

// The timings for a fire rate of `rate` %: unchanged at 100.
struct Timings {
  int8_t unk24, unk25, recovery, unk27;
};
inline Timings TimingsFor(const Shot& s, int32_t rate) {
  if (rate == 100) return {s.unk24, s.unk25, s.recovery, s.unk27};
  const int recoil = std::max(0, int(s.unk24)) + std::max(0, int(s.unk25));
  // The shortest time between two shots as made (see the top of this file).
  const int made = s.unk27 >= 0 ? recoil : recoil + std::max(0, int(s.recovery));
  const float want = float(std::max(made, 1)) * 100.0f / float(std::clamp(rate, 10, 1000));
  Timings t{s.unk24, s.unk25, 0, -1};
  if (want >= float(recoil)) {
    t.recovery = int8_t(std::clamp(int(std::lround(want - float(recoil))), 0, 127));
  } else if (recoil > 0) {  // faster than the recoil allows: shorten the recoil as well
    const float k = want / float(recoil);
    t.unk24 = int8_t(std::max(1, int(std::lround(float(s.unk24) * k))));
    t.unk25 = int8_t(std::max(0, int(std::lround(float(s.unk25) * k))));
  }
  return t;
}

// Writes the settings into the weapons' own definitions (each frame, game thread).
inline void Apply(uint8_t* base) {
  for (int i = 0; i < pd::custom::kCount; ++i) {
    const Weapon& w = g_weapons[i];
    const Settings& set = g_settings[i];
    for (const Shot& s : w.shots) {
      if (!s.func) continue;
      const Timings t = TimingsFor(s, set.fire_rate);
      base[s.func + kFuncUnk24] = uint8_t(t.unk24);
      base[s.func + kFuncUnk25] = uint8_t(t.unk25);
      base[s.func + kFuncRecovery] = uint8_t(t.recovery);
      base[s.func + kFuncUnk27] = uint8_t(t.unk27);
    }
    if (w.ammo) {
      const int16_t clip = set.clip > 0 ? int16_t(std::min(set.clip, 255)) : w.clip;
      base[w.ammo + kAmmoClip] = uint8_t(uint16_t(clip) >> 8);
      base[w.ammo + kAmmoClip + 1] = uint8_t(clip);
    }
  }
}

// The damage factor for a hit by weapon `number` (1 for anything but a custom weapon).
inline float PowerFactor(uint32_t number) {
  const int i = pd::custom::IndexOf(number);
  return i < 0 ? 1.0f : float(std::clamp(g_settings[i].power, 0, 1000)) / 100.0f;
}

}  // namespace pd::tuning
