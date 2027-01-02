// Ammo that several weapons share.
//
// The game has 33 ammo types (0x00-0x20), and a player's spare rounds are an array of that size
// inside the player, so there can't be more. Weapons that carry about as much as each other use one
// type together: one supply, which every gun of the group takes from, and which every pickup and
// crate of theirs fills. Free types: docs/handoff.md, "Ammo types".
//
//   Energy Cells   Charge Dart Rifle, Plasma Rifle, Hydra
//   Plasma Cores   PSG, Arclight MKII, Pulsar DD-4E
//   Canisters      Toxious N5 (its mines), Argos R1
//   Flux Cells     Chronos, CI Rogue
//   Rockets        the game's own: Rocket Launcher, Slayer, Phantom, Scorpion
//
// How many rounds a pickup gives is still each weapon's own setting (perfect_dark_hooks.cpp
// PdCustomPickupRounds).
#pragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>

namespace pd::ammo {

constexpr uint32_t kRockets = 0x08;
constexpr uint32_t kFluxCells = 0x11;    // the game's "darts": no weapon of the game uses it
constexpr uint32_t kCanisters = 0x17;    // no weapon of the game uses it
constexpr uint32_t kEnergyCells = 0x1A;  // the same
constexpr uint32_t kPlasmaCores = 0x1B;  // the same

// Picking up rounds of these two types also gives a solo weapon (the ECM Mine for 0x20). They are
// free now; a weapon that takes one is safe, as PdHookAmmoWithoutWeapon skips that in multiplayer.
constexpr uint32_t kGivesWeapon1 = 0x1E, kGivesWeapon2 = 0x20;

// The names in the pickup message: texts of solo-only items, replaced at startup. (The Energy Cells'
// is in pd_dart.h; the rockets have the game's.)
constexpr uint16_t kTextCores = 0x4CCB;
constexpr uint16_t kTextCanisters = 0x4C93;
constexpr uint16_t kTextFlux = 0x4C87;
inline const char* const kCoresName = "Plasma Cores";
inline const char* const kCanistersName = "Canisters";
inline const char* const kFluxName = "Flux Cells";

// How many spare rounds a player may have, for a group that carries `most` at most with the clip
// included. The guns' clips differ but the spares are one number, so the largest clip counts: no gun
// of the group then carries more than `most`. Never less than that clip: every round goes
// through the spares on its way into the clip, so with room for none the gun could never be loaded.
inline int SpareMost(int most, std::initializer_list<int> clips) {
  const int largest = std::max(clips);
  return std::max(largest, most - largest);
}

}  // namespace pd::ammo
