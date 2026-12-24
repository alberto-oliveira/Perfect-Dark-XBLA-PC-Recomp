// Perfect Dark XBLA PC Recomp - the Charge Dart Rifle (after Turok 2's), custom weapon 0x48.
//
//   - 1st function, Charge Shot: hold the trigger to charge through five levels, let go to fire.
//     Level 1 only stuns; 2 and 3 add poison; 4 adds damage; 5 kills.
//   - 2nd function, Shock Coil (after Metroid Prime Hunters'): while the trigger is held a beam
//     ties its owner to an enemy, hurts them in ticks and turns the ticks into shield.
//
// The FarSight's body (its skeleton, how it is held, its recoil, and its reload, where the gun
// swallows a glowing orb) on the DY357 Magnum's rules: the game knows the FarSight by its weapon
// number, so nothing of its walls or X-ray comes along.
//
// Header-only, C++17. The game glue is in main.cpp, "The Charge Dart Rifle".
#pragma once

#include <cstdint>
#include <cstring>

#include "pd_player.h"

namespace pd::dart {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x48;     // pd_custom_weapons.h: a key card's number (solo only)
constexpr uint8_t kFarsight = 22;     // the weapon whose body, shot and reload it has
constexpr uint8_t kCharge = 0, kCoil = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's own name is in pd_custom_weapons.h).
constexpr uint16_t kTextCharge = 0x4CEA;
constexpr uint16_t kTextCoil = 0x4CEB;
constexpr uint16_t kTextCells = 0x4CEE;
inline const char* const kChargeName = "Charge Shot";
inline const char* const kCoilName = "Shock Coil";
inline const char* const kCellsName = "Energy Cells";

// ---- The rules --------------------------------------------------------------------------
struct Rules {
  float damage = 0.5f;    // a direct hit's (full health = 8)
  int fire_rate = 100;    // %
  int clip = 12;          // cells
  int carry_most = 48;    // cells a player can carry, the clip's included
  int pickup_cells = 24;  // cells in a pickup
};
inline Rules g_rules;

// ---- The weapon's functions ----------------------------------------------------------
// Both are copies of the FarSight's single shot, with names and damage of their own.
constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kDefAmmo = 0x1C;       // weapondef ammos[0]
constexpr uint32_t kFuncSize = 0x70;
constexpr uint32_t kFuncName = 0x04;      // u16 text id
constexpr uint32_t kFuncDamage = 0x1C;    // f32
inline uint32_t g_func_charge = 0, g_func_coil = 0;

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t farsight = pl::LoadU32(base, weapons_table + kFarsight * 4);
  const uint32_t shot = farsight ? pl::LoadU32(base, farsight + kDefPrimary) : 0;
  if (!def || !shot) return;
  const auto copy = [&](uint32_t slot, uint16_t text) {
    const uint32_t func = alloc(kFuncSize);
    if (!func) return func;
    std::memcpy(base + func, base + shot, kFuncSize);
    pl::StoreS16(base, func + kFuncName, int16_t(text));
    pl::StoreU32(base, def + slot, func);
    return func;
  };
  g_func_charge = copy(kDefPrimary, kTextCharge);
  g_func_coil = copy(kDefSecondary, kTextCoil);
}

inline void ApplyDamage(uint8_t* base) {
  if (g_func_charge) pl::StoreF32(base, g_func_charge + kFuncDamage, g_rules.damage);
  if (g_func_coil) pl::StoreF32(base, g_func_coil + kFuncDamage, g_rules.damage);
}

// ---- Its ammo ------------------------------------------------------------------------------
// A copy of the FarSight's ammo definition, which also says how the gun reloads (its script
// plays animation 0x3EB with the orb, model part 0x28), under an ammo type no weapon uses. Types
// from 20 up never come in crates.
constexpr uint32_t kAmmoTypes = 0x825CDAA8;  // g_AmmoTypes, 12 bytes a type, +0 s32 capacity
constexpr uint32_t kAmmoTypeSize = 12;
constexpr uint32_t kAmmoType = 0x1A;
constexpr uint32_t kAmmoDefSize = 0x14;
constexpr uint32_t kRemoteMineAmmo = 0x0C;

// Before pd::tuning::OwnAmmo, which then keeps this copy. `entry` = its row of the
// multiplayer weapon table.
template <typename Alloc>
inline void InstallAmmo(uint8_t* base, uint32_t weapons_table, uint32_t entry, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t farsight = pl::LoadU32(base, weapons_table + kFarsight * 4);
  const uint32_t from = farsight ? pl::LoadU32(base, farsight + kDefAmmo) : 0;
  const uint32_t ammo = def && from ? alloc(kAmmoDefSize) : 0;
  if (!ammo) return;
  std::memcpy(base + ammo, base + from, kAmmoDefSize);
  pl::StoreU32(base, ammo, kAmmoType);
  pl::StoreU32(base, def + kDefAmmo, ammo);
  if (!entry) return;
  base[entry + 1] = uint8_t(kAmmoType);
  base[entry + 2] = base[entry + 4] = 0;
  base[entry + 5] |= 0x80;
}

// How many cells fit beside the clip's (each frame: a setting).
inline void ApplyCapacity(uint8_t* base) {
  const int spare = g_rules.carry_most - g_rules.clip;
  pl::StoreU32(base, kAmmoTypes + kAmmoType * kAmmoTypeSize, uint32_t(spare > 0 ? spare : 0));
}

// The ammo pickup message's names: a copy of `table` with the cells' row first (as pd_gemini.h).
template <typename Alloc>
inline uint32_t AddAmmoName(uint8_t* base, Alloc alloc, uint32_t table) {
  constexpr uint32_t kRow = 16;
  uint32_t rows = 0;
  while (pl::LoadU32(base, table + rows * kRow) != 0 && rows < 120) ++rows;
  const uint32_t out = alloc((rows + 2) * kRow);
  if (!out) return table;
  std::memset(base + out, 0, (rows + 2) * kRow);
  for (uint32_t r = 0; r < rows; ++r) {
    if (pl::LoadU32(base, table + r * kRow) == kRemoteMineAmmo) std::memcpy(base + out, base + table + r * kRow, kRow);
  }
  pl::StoreU32(base, out, kAmmoType);
  pl::StoreS16(base, out + 4, int16_t(kTextCells));
  pl::StoreS16(base, out + 6, int16_t(kTextCells));
  std::memcpy(base + out + kRow, base + table, rows * kRow);
  return out;
}

}  // namespace pd::dart
