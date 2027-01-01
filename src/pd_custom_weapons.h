// Custom weapons: new weapons made from existing ones, under weapon numbers the
// game has but never uses in multiplayer.
//
// Why borrowed numbers: the game's weapon table g_Weapons (0x825D32C0) has
// exactly 0x5E entries with other data right after it, and about 40 functions
// hold its address, so it cannot grow. Some of its numbers are free in
// multiplayer: 0x51 (Hammer) and 0x52 (Screwdriver) point at an empty
// placeholder definition, and the keycards etc. are solo-only items. The
// network carries any weapon number (test 2.0: a remote 0x51 shot arrived as 0x51).
//
// What a custom weapon needs besides its definition, all done by hooks that ask
// this registry (perfect_dark_config.toml, "Custom weapons"):
//   - The game treats weapon numbers 0x01-0x2C as guns and everything above as
//     items: weapon cycling, weapon switching, "previous weapon", the weapon
//     wheel (hold Q) and the third-person model skip or mishandle an item. Those
//     checks are passed (jump hooks) or see the base weapon's number instead.
//   - Code that asks "is this the crossbow?" (the fire paths) sees the base.
//   - Each player's primary/secondary choice is one bit per weapon in the
//     player config (cfg+199, 6 bytes, bit = weapon number - 1), used only for
//     weapons 1-35; for any other weapon the switch does nothing. Bits 36-48 are
//     never used, so each custom weapon gets one of them (FuncBitWeapon).
//   - Names: a custom weapon borrows a text id (a solo-only item's name), which
//     its definition and its pickup-message row point at; the text itself is
//     replaced at startup (PerfectDarkApp::OverrideText).
//
// Each custom weapon also gets a multiplayer weapon table entry past the
// game's 47 ("virtual" indices 47, 48, ...), so the weapons mod's slots can
// hold it: pd::weapons::EntryAddress answers those indices.
//
// Header-only, like pd_weapons.h.
#pragma once

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#include "pd_file_override.h"  // a weapon's own model files
#include "pd_weapons.h"

namespace pd::custom {

constexpr uint32_t kWeapons = 0x825D32C0;     // g_Weapons: u32 weapondef pointers, by weapon number
constexpr int kWeaponsCount = 0x5E;           // its entries (0x00-0x5D)
constexpr uint32_t kWeaponDefCopySize = 0x70; // struct weapondef is 0x50 bytes; a little more in case XBLA added fields
constexpr uint32_t kWeaponDefShortName = 0x44;  // u16 text ids
constexpr uint32_t kWeaponDefName = 0x46;
constexpr uint32_t kWeaponDefSecondary = 0x18;  // functions[1]: the secondary function's definition

// Function definitions a custom weapon can take as its secondary.
constexpr uint32_t kFuncMineDetonate = 0x825D0F60;  // the remote mine's Detonate

// The pickup-message names (weapon_get_pickup_text sub_8220CD78 passes this
// table to its lookup sub_8220C0F0): rows of 16 bytes {u32 weapon number,
// u16 text id, u16 second text id, u8 determiners[5], 3 spare}, ending with a
// row whose weapon number is 0.
constexpr uint32_t kPickupNames = 0x825E29D0;
constexpr uint32_t kPickupNameRowSize = 16;

// The first weapon number whose function bit the game never uses.
constexpr int kFirstSpareFuncBitWeapon = 36;
constexpr int kLastSpareFuncBitWeapon = 48;  // gunfuncs is 6 bytes: weapons 1-48

// One custom weapon.
struct Weapon {
  uint8_t number;    // the borrowed weapon number
  uint8_t base;      // the weapon it is made from
  uint16_t text_id;  // the borrowed text id for its name (a solo-only item's)
  const char* name;  // its name (menus, HUD, pickup message)
  uint32_t secondary;  // its secondary function's definition, 0 = the base weapon's
  // Something held in the left hand at the same time (stage 4a), the way the
  // remote mine's left hand holds its detonator: the weapon the left hand gets
  // (0 = none) and the first-person model file it is drawn with.
  uint8_t left_weapon;
  uint16_t left_model_file;
  // The weapon it LOOKS like (0 = its base): its first-person model, the hand's
  // position, the equip animation and which model parts are hidden come from
  // that weapon's definition, its third-person and pickup models from that
  // weapon's too (Install, AsLook). How it works is still the base weapon's.
  uint8_t look;
  // Its own model (custom gun models, docs/research/gun-models.md), served from the
  // override folder (pd_file_override.h); 0 = the look weapon's:
  //   model_hi / model_lo: the first-person N64 model files (definition +0/+2), copies of
  //   the look weapon's that link the gun's own XBLA mesh (tools/models/glb2xbla.py);
  //   model_number: a model number nothing in multiplayer shows, borrowed for the
  //   third-person and pickup model; its g_ModelStates file id becomes model_file. Check
  //   it is neither a weapon's third-person model (sub_821F4C68's table) nor an MP table
  //   pickup model: 0xF6 looked unused but is the MagSec 4's.
  uint16_t model_hi = 0;
  uint16_t model_lo = 0;
  uint16_t model_number = 0;
  uint16_t model_file = 0;
  // Offered in the weapon slots' dropdowns and the random pick. The Wraith Hands are not: they
  // are only ever forced into the ghost's hands (pd_phantom.h). Weapons that aren't
  // offered come last in kList, so the dropdown's options stay kList's first kOfferedCount.
  bool offered = true;
  // The left hand's own model file, used with the weapon's own models (HasOwnModels) when it
  // is in the override too: the Drone's and the Demolition Bow's detonators. 0 = none.
  uint16_t left_own_file = 0;
  // Its function bit is the one several weapons share (kSharedFuncBitWeapon below).
  bool shared_bit = false;
};

// The custom weapons. The order gives their virtual table indices (the first is
// 47) and their spare function bits (the first uses weapon 36's).
inline constexpr Weapon kList[] = {
    // base: the crossbow, whose primary it keeps, with a lighter hit and no dizziness;
    // secondary: Detonate, which explodes this player's Detonator bolts
    // (pd_crossbow.h); name: the Necklace's text (0x4CE6, solo-only)
    // left hand: the remote mine's detonator (weapon 34, which the game turns
    // into the detonator in a left hand) from the mine's model file 0x393.
    // Called "Demolition Bow" in the game since it got its own models, made from scratch
    // (make_crossbow.py): first person 0x310 (mesh 0x311), third person and pickup 0x312 (mesh
    // 0x313) as model 0x1AF, the detonator 0x314 (mesh 0x315); its bolt: pd_crossbow.h InstallBolt.
    {0x51, 27, 0x4CE6, "Demolition Bow", kFuncMineDetonate, 34, 0x393, 27, 0x310, 0x310, 0x1AF, 0x312, true, 0x314},
    // The Shredder (pd_shredder.h), after Turok 2's: the Shotgun underneath (weapon 19: its
    // skeleton, animations, pump and shells) with two shells of its own, one that ricochets
    // and one that splits. Name: the text of solo item 0x4E (0x4CE5). Its own model, made from
    // scratch (make_shredder.py): first person 0x2A8 (mesh 0x2A9), third person and pickup 0x2AA
    // (mesh 0x2AB) as model 0x116 (MODEL_CHRECMMINE, solo only).
    {0x52, 19, 0x4CE5, "Shredder", 0, 0, 0, 19, 0x2A8, 0x2A8, 0x116, 0x2AA},
    // Chronos, the "Slow Gun" (pd_slow.h): a temporal gun; the DY357 Magnum (weapon 8: its model, animations and
    // ammo) with a laser-like shot, and the Mauler's charge (drawing the whole clip) as its
    // secondary; its hits slow the victim down, make them dizzy and poison them. Number and
    // name: solo item 0x44's (0x4CE3). Its two functions are copies of the Magnum's shot,
    // made slower (pd::slow::InstallFunctions). Its own model: make_slowgun.py.
    {0x44, 8, 0x4CE3, "Chronos", 0, 0, 0, 8, 0x27F, 0x27F, 0x1A1, 0x281},
    // The Chameleon, "Stalker" to the players (pd_chameleon.h): a stealth gun; the silenced Falcon 2 (weapon 3: its
    // model, animations and ammo) whose holder is cloaked and sees in X-ray, and whose shots
    // go through walls; secondary: the Sonar Pulse (pd::cham::InstallFunctions). Number:
    // solo item 0x4F's; name: its text (0x4CF0). Its own model (make_chameleon.py): a Skedar
    // pistol with green plates and a long silencer; first person 0x283 (mesh 0x284), third person
    // and pickup 0x285 (mesh 0x286) as model 0x19E (MODEL_XRAYSPECS, one solo stage only).
    {0x4F, 3, 0x4CF0, "Stalker", 0, 0, 0, 3, 0x283, 0x283, 0x19E, 0x285},
    // The Swap Mine (pd_swap.h): the remote mine underneath (its throw, made sticky, and its
    // ammo, made a type of its own), with the remote mine's detonator in the left hand (as
    // the Detonator Crossbow has it: model file 0x393); secondary: the remote mine's
    // Detonate, which here teleports to the oldest mine. Number and name: the Necklace's
    // (solo item 0x50, text 0x4CE2), free since the Test Gun was removed. Its own model, made
    // from scratch (make_swapmine.py): two hooked halves of gunmetal that lock into each other
    // round a small lens, a thin cyan light on one and a magenta one on the other; first person 0x287 (mesh 0x288, the detonator in it too), thrown,
    // stuck and pickup 0x289 (mesh 0x28A) as model 0x111.
    {0x50, 34, 0x4CE2, "Swap Mine", kFuncMineDetonate, 34, 0x393, 34, 0x287, 0x287, 0x111, 0x289},
    // The sniper (pd_sniper.h), working name "Longshot": the vanilla Sniper Rifle (weapon 21:
    // its model, scope, zoom and ammo) with a slow, loud, strong shot that has to be aimed;
    // secondary: the same shot with the Thermal Visor (pd::sniper::InstallFunctions).
    // Number and name: solo item 0x42's (text 0x4CE1). Its own model, made from
    // scratch (make_sniper.py): a heavy precision rifle in arctic white, graphite and amber;
    // first person 0x28B (mesh 0x28C), third person and pickup 0x28D (mesh
    // 0x28E) as model 0x19F (MODEL_CHRLUMPHAMMER2, free in multiplayer).
    {0x42, 21, 0x4CE1, "Longshot", 0, 0, 0, 21, 0x28B, 0x28B, 0x19F, 0x28D},
    // The Phantom (pd_phantom.h): whoever its slow orb hits becomes the ghost, a strong melee
    // hunter on a clock that must gather souls (kills) to be cured. The Rocket Launcher
    // underneath (weapon 0x18: its model, animations and rockets, which are its orbs), with a throw and a
    // shot of its own (Haunt, Exorcise: pd::phantom::InstallFunctions). Number: solo item
    // 0x43's (the Research Tape); name: the AutoSurgeon's text (0x4CDC, solo only). Its own
    // model (make_phantom.py): first person 0x28F (mesh 0x290), third person and pickup 0x291
    // (mesh 0x292) as model 0x1A4 (a solo-only object, scale 409).
    {0x43, 0x18, 0x4CDC, "Phantom", 0, 0, 0, 0x18, 0x28F, 0x28F, 0x1A4, 0x291},
    // The Drone (pd_drone.h): launches a small flying drone (a Laptop sentry wearing the
    // CamSpy's model) that patrols where it was deployed or escorts its owner, and fires
    // Laser-like pulses at enemies. The Slayer underneath (weapon 25: its model, animations and
    // clip of one), with the remote mine's detonator in the left hand (as the Detonator
    // Crossbow: model file 0x393); functions of its own (pd::drone::InstallFunctions): Deploy
    // (the Laptop's deploy throw) and Change Mode (the remote mine's Detonate). Its ammo is a
    // type of its own: one drone a pickup. Number: a key card's (0x46, solo only); name: the
    // Comms Rider's text (0x4CDE, solo only). Simulants don't use it (BotNever). Its own model,
    // made from scratch (make_drone.py): a catapult with the folded drone in it, first person 0x271 (mesh 0x272),
    // third person and pickup 0x273 (mesh 0x274) as model 0x1B1 (a solo-only object, scale
    // 409); the detonator, 0x275 (mesh 0x276).
    {0x46, 25, 0x4CDE, "Drone", kFuncMineDetonate, 34, 0x393, 25, 0x271, 0x271, 0x1B1, 0x273, true, 0x275},
    // Gemini (pd_gemini.h): binds two lives, which then share the damage they take. The Phoenix
    // underneath (weapon 7: its skeleton, animations and shot). Number and name: a key card's
    // (0x47, text 0x4CE4, solo only). Its own model, made from scratch (make_gemini.py): first
    // person 0x29B (mesh 0x29C), third person and pickup 0x29D (mesh 0x29E) as model 0x1B5 (Air
    // Force One's rubble, solo only).
    {0x47, 7, 0x4CE4, "Gemini", 0, 0, 0, 7, 0x29B, 0x29B, 0x1B5, 0x29D},
    // The Charge Dart Rifle (pd_dart.h), after Turok 2's: a shot charged through five levels, and
    // the Shock Coil. The FarSight's body (weapon 22: its skeleton, animations and the reload
    // that swallows an orb) on the DY357's rules (weapon 8), so nothing of the FarSight's walls or
    // X-ray comes along. Number: a key card's (0x48, solo only); name: the text 0x4CE9 (solo
    // only). Its own model (make_dart.py): first person 0x2C0 (mesh 0x2C1), third person and
    // pickup 0x2C2 (mesh 0x2C3) as model 0x1B8 (a solo-only object, scale 409).
    {0x48, 8, 0x4CE9, "Charge Dart Rifle", 0, 0, 0, 22, 0x2C0, 0x2C0, 0x1B8, 0x2C2},
    // The Riposte (pd_riposte.h): a carbine whose second function raises a barrier that catches what
    // comes from the front, and sends it back. The K7 Avenger underneath (weapon 16: its skeleton,
    // animations and ammo). Number: a key card's (0x49, solo only); name: the text 0x4CEF (solo
    // only). Its own model (make_riposte.py): first person 0x2C4 (mesh 0x2C5), third person and
    // pickup 0x2C6 (mesh 0x2C7) as model 0x1B9 (in no level's setup).
    {0x49, 16, 0x4CEF, "Warden", 0, 0, 0, 16, 0x2C4, 0x2C4, 0x1B9, 0x2C6},
    // The PSG (pd_psg.h), the name after Turok 3's: sends an orb that can be stopped, called back or
    // made a black hole. The Reaper's body (weapon 20: its skeleton, animations and reload) on the
    // DY357's rules (weapon 8). Number: a key card's (0x4A, solo only); name: the text 0x4CC8 (solo
    // only). Its own model (make_psg.py): first person 0x2C8 (mesh 0x2C9), third person and pickup
    // 0x2CA (mesh 0x2CB) as model 0x1BA (solo only).
    {0x4A, 8, 0x4CC8, "PSG", 0, 0, 0, 20, 0x2C8, 0x2C8, 0x1BA, 0x2CA, true, 0, true},
    // The Thunder Fence, "Arclight MKII" in the game (pd_fence.h): nodes that join into an electric fence. The Devastator's body
    // (weapon 23: its skeleton, animations and reload) on the DY357's rules. Number: a key card's
    // (0x4B, solo only); name: the text 0x4CCC (solo only). Its own model (make_fence.py): first
    // person 0x2CC (mesh 0x2CD), third person and pickup 0x2CE (mesh 0x2CF) as model 0x1A8 (solo only).
    {0x4B, 8, 0x4CCC, "Arclight MKII", 0, 0, 0, 23, 0x2CC, 0x2CC, 0x1A8, 0x2CE, true, 0, true},
    // The Scorpion (pd_scorpion.h), after Turok 2's: a salvo of three missiles, seeking or guided. The
    // Rocket Launcher's body (weapon 0x18: its skeleton, animations and reload) on the DY357's rules.
    // Number: a key card's (0x4C, solo only); name: the text 0x4CD0 (solo only). Its own model
    // (make_scorpion.py): first person 0x2B0 (mesh 0x2B1), third person and pickup 0x2B2 (mesh 0x2B3)
    // as model 0x1B0 (the laser post, in no level's setup).
    {0x4C, 8, 0x4CD0, "Scorpion", 0, 0, 0, 0x18, 0x2B0, 0x2B0, 0x1B0, 0x2B2, true, 0, true},
    // The orb launcher (pd_pulsar.h), the "Pulsar DD-4E": orbs that fly like grenades, then float and
    // burst into laser shards. The RC-P120's body (weapon 13: its skeleton, animations and reload) on the
    // DY357's rules. Number: the Briefcase's (0x4E, solo only); name: the text 0x4CC4 (solo only). Its own
    // model (make_pulsar.py): first person 0x2B4 (mesh 0x2B5), third person and pickup 0x2B6 (mesh 0x2B7)
    // as model 0x1A7 (MODEL_SUITCASE, in no level's setup).
    {0x4E, 8, 0x4CC4, "Pulsar DD-4E", 0, 0, 0, 13, 0x2B4, 0x2B4, 0x1A7, 0x2B6, true, 0, true},
    // The Hydra (pd_hydra.h): a Maian gun whose laser hops from enemy to enemy, or marks one who then
    // strikes those who come near. The Callisto's body (weapon 12: its skeleton, animations and reload) on
    // the DY357's rules. Number: the Suitcase's (0x4D, solo only); name: the text 0x4CC0 (solo only). Its own
    // model (make_hydra.py): first person 0x2B8 (mesh 0x2B9), third person and pickup 0x2BA (mesh 0x2BB)
    // as model 0x1AB (a ship's door, in no arena).
    {0x4D, 8, 0x4CC0, "Hydra", 0, 0, 0, 12, 0x2B8, 0x2B8, 0x1AB, 0x2BA, true, 0, true},
    // The Toxious N5, the gas weapon (pd_gas.h): a mine that fills the place with green gas, and a weak shot that sets it on
    // fire. The SuperDragon's body (weapon 18: its skeleton, animations, both ammos and both reloads) on the
    // DY357's rules. Number: the Door Decoder's (0x39, solo only); name: the text 0x4C3F (solo only). Its
    // own model (make_gas.py): first person 0x2BC (mesh 0x2BD), third person and pickup 0x2BE (mesh 0x2BF)
    // as model 0x1B7 (a door of the Cetan ship, in no arena).
    {0x39, 8, 0x4C3F, "Toxious N5", 0, 0, 0, 18, 0x2BC, 0x2BC, 0x1B7, 0x2BE, true, 0, true},
    // The Argos R1 (pd_argos.h): a launcher whose spiders attack whoever looks at them. The Tranquilizer's body
    // (weapon 28: its skeleton, animations and reload) on the DY357's rules. Number: the AutoSurgeon's (0x3A,
    // solo only); name: the text 0x4C42 (solo only). Its own model (make_argos.py): first person 0x318 (mesh
    // 0x319), third person and pickup 0x31A (mesh 0x31B) as model 0x1B4 (a door of the Cetan ship, in no arena).
    {0x3A, 8, 0x4C42, "Argos R1", 0, 0, 0, 28, 0x318, 0x318, 0x1B4, 0x31A, true, 0, true},
    // The CI Rogue, "Hijack" in the code (pd_hijack.h): it turns enemy devices and guns against them. The Cyclone's body (weapon 11: its
    // skeleton, animations and reload) on the DY357's rules. Number: the Explosives' (0x3B, solo only); name: the
    // text 0x4C40 (solo only). Its own model (make_hijack.py): first person 0x31C (mesh 0x31D), third person and
    // pickup 0x31E (mesh 0x31F) as model 0x1A3 (a shuttle's door, in no arena).
    {0x3B, 8, 0x4C40, "CI Rogue", 0, 0, 0, 11, 0x31C, 0x31C, 0x1A3, 0x31E, true, 0, true},
    // The Hunter, "Beetle" in the code (pd_beetle.h): it sends out a flying beetle that goes where its owner looks. The Mauler's body (weapon 6: its
    // skeleton and how it is held) on the DY357's rules. Number: the Tracer Bug's (0x3E, solo only); name: the text 0x4C3E
    // (solo only). Its own model (make_beetle.py): first person 0x324 (mesh 0x325), third person and pickup 0x326 (mesh
    // 0x327) as model 0x1A6 (a paper of a Carrington Institute mission, in no arena).
    {0x3E, 8, 0x4C3E, "Hunter", 0, 0, 0, 6, 0x324, 0x324, 0x1A6, 0x326, true, 0, true},
    // The Plasma Rifle (pd_plasma.h), after Turok 2's: a heavy bolt that explodes, and a plasma sniper. The AR34's body (weapon 17:
    // its skeleton, animations and reload) on the DY357's rules, with the FarSight's ammo. Number: the Target Amplifier's
    // (0x3F, solo only); name: the text 0x4CD9 (used by nothing). Its own model (make_plasma.py): first person 0x328 (mesh
    // 0x329), third person and pickup 0x32A (mesh 0x32B) as model 0x1AD (half a hangar door of one solo mission, in no arena).
    {0x3F, 8, 0x4CD9, "Plasma Rifle", 0, 0, 0, 17, 0x328, 0x328, 0x1AD, 0x32A, true, 0, true},
    // The Wraith Hands: what the ghost holds (pd_phantom.h), never a pickup and not in the
    // weapon slots. The Combat Knife underneath (0x1A): its slash, made the ghost's strong
    // punch. Number: a key card's (0x45, solo only); name: the Skedar Bomb's text (0x4CDD, solo
    // only). Last in this list (not offered). Its own model (make_phantom.py): first person
    // 0x295 (mesh 0x296), third person 0x297 (mesh 0x298) as model 0x1A2 (a solo-only object).
    {0x45, 0x1A, 0x4CDD, "Wraith Hands", 0, 0, 0, 0x1A, 0x295, 0x295, 0x1A2, 0x297, false},
};
constexpr int kCount = int(sizeof(kList) / sizeof(kList[0]));
// How many come first in kList and are offered in the weapon slots (see Weapon::offered).
constexpr int CountOffered() {
  int n = 0;
  while (n < kCount && kList[n].offered) ++n;
  return n;
}
constexpr int kOfferedCount = CountOffered();
constexpr bool OfferedFirst() {
  for (int i = kOfferedCount; i < kCount; ++i) {
    if (kList[i].offered) return false;
  }
  return true;
}
static_assert(OfferedFirst(), "weapons not offered in the slots must come last in kList");

// Weapons switched off for now, by weapon number: they can't be chosen in the Weapons menu,
// Randomize All Slots never picks them, and a saved slot that holds one is Disabled
// (pd::weapons::g_switched_off). Everything else of theirs stays, their place in kList too, as the
// saved slots go by position. To switch a weapon on again, take its number out.
// None now.
inline constexpr std::array<uint8_t, 0> kSwitchedOff{};
constexpr bool SwitchedOff(uint32_t number) {
  for (const uint8_t off : kSwitchedOff) {
    if (off == number) return true;
  }
  return false;
}

// The custom weapons a slot's dropdown lists, in its order: positions in kList.
inline const std::vector<int>& Choices() {
  static const std::vector<int> choices = [] {
    std::vector<int> out;
    for (int i = 0; i < kOfferedCount; ++i) {
      if (!SwitchedOff(kList[i].number)) out.push_back(i);
    }
    return out;
  }();
  return choices;
}

// ---- Simulants ----------------------------------------------------------------------
//
// The simulants' weapon table g_BotWeaponConfigs (16 bytes a weapon, 0x00-0x5D): how much
// a simulant likes a weapon and whether it has a reason to use each function. The u16
// at +4 holds the "ammo goals": 0x8000 the primary, 0x4000 the secondary; botinv_tick
// (0x820CC6AC) never picks a weapon function without one. The borrowed numbers' rows are
// empty, so Install copies the base weapon's.
constexpr uint32_t kBotWeaponConfigs = 0x825C0B50;
constexpr uint32_t kBotWeaponConfigSize = 16;
constexpr uint32_t kBotAmmoGoals = 4;
constexpr uint16_t kBotSecondaryGoal = 0x4000;

// Simulants use only the primary of these: the Detonator's Detonate, the Chameleon's
// Sonar Pulse (user's decision, 2026-11-30), the Swap Mine's Teleport (the host
// teleports simulants itself: main.cpp PdSwapBotsTick), the sniper's Thermal Visor
// (a view for players) and Gemini's Sever are player-only. The Charge Dart Rifle's Shock
// Coil starts from a primary shot (main.cpp PdDartBotShot); the Riposte's barrier is raised when a
// simulant is hit (PdRiposteBotHit).
inline bool BotPrimaryOnly(uint32_t number) {
  return number == 0x51 || number == 0x4F || number == 0x50 || number == 0x42 || number == 0x43 || number == 0x45 ||
         number == 0x47 || number == 0x48 || number == 0x49 || number == 0x4A || number == 0x4B || number == 0x4C ||
         number == 0x4E || number == 0x4D || number == 0x39 || number == 0x3A || number == 0x3B ||
         number == 0x3E || number == 0x3F;
}

// Simulants never use these (their row has no ammo goals, so botinv_tick never picks
// either function): the Drone flies by its owner's PC only (pd_drone.h).
inline bool BotNever(uint32_t number) { return number == 0x46; }

// The weapon a simulant's code should take a custom weapon for (PdHookBotAs, at the
// weapon checks of the simulant fire path: bot_tick_unpaused, chr_shoot). Not always the
// base weapon: the Chronos charges like the Mauler (its secondary is the Mauler's
// charge), and the Chameleon shoots through walls the way simulants fire the Farsight
// (botact_shoot_farsight). The shot itself keeps the custom weapon's number (its
// damage and effects).
inline uint32_t BotAs(uint32_t number) {
  switch (number) {
    case 0x51: return 27;  // Detonator Crossbow: the crossbow's bolt
    case 0x52: return 2;   // the Shredder: a plain gun that reloads and draws a tracer (PdBotShot needs it)
    case 0x48: return 2;   // the Charge Dart Rifle: the same (its charge and coil are ours: PdDartBotShot)
    case 0x49: return 2;   // the Riposte: the same (its barrier is ours: PdRiposteBotHit)
    case 0x4A: return 2;   // the PSG: the same (its orb is ours)
    case 0x4B: return 2;   // the Thunder Fence: the same (its nodes are ours)
    case 0x4C: return 2;   // the Scorpion: the same (its missiles are ours)
    case 0x4E: return 2;   // the orb launcher: the same (its orbs are ours)
    case 0x4D: return 2;   // the Hydra: the same (its charge and chain are ours)
    case 0x39: return 2;   // the gas weapon: the same (its mines and Igniter are ours: PdGasBotShot)
    case 0x3A: return 2;   // the Argos: the same (its spiders are ours)
    case 0x3B: return 2;   // the Hijack: the same (its shot is ours)
    case 0x3E: return 2;   // the Hunter: the same (what it sends out is ours)
    case 0x3F: return 2;   // the Plasma Rifle: the same (its bolts are ours)
    case 0x44: return 6;   // Chronos: the Mauler's charge
    case 0x4F: return 22;  // Chameleon: the Farsight's shots through walls
    case 0x50: return 34;  // Swap Mine: thrown as a remote mine
    case 0x42: return 21;  // the sniper: the Sniper Rifle (no zoom, camo or thermal for them)
    case 0x43: return 34;  // the Phantom: its orb thrown as a remote mine is
    case 0x47: return 7;   // Gemini: the Phoenix's shot (Bind)
    case 0x45: return 1;   // the Wraith Hands: punches, as unarmed
    default: return number;
  }
}

// ---- The shared function bit ---------------------------------------------------------------
// Only 13 spare bits exist (weapons 36-48), but the game only ever reads the bit of the weapon a
// player HOLDS. So any number of custom weapons can share the last one (Weapon::shared_bit): each
// keeps its choice in g_shared_choice while it is put away (main.cpp PdSharedBitTick). Other PCs
// only see the held weapon's function anyway (PdHookGunFuncSyncWeapon).
constexpr int kSharedFuncBitWeapon = kLastSpareFuncBitWeapon;
inline uint8_t g_shared_choice[kCount] = {};  // 1 = the secondary function

// The weapon number whose primary/secondary bit a custom weapon uses (a spare one): the weapons
// with a bit of their own take 36, 37... in kList's order.
constexpr int FuncBitWeapon(int custom_index) {
  if (kList[custom_index].shared_bit) return kSharedFuncBitWeapon;
  int bit = kFirstSpareFuncBitWeapon;
  for (int i = 0; i < custom_index; ++i) bit += kList[i].shared_bit ? 0 : 1;
  return bit;
}
constexpr bool FuncBitsFit() {
  for (int i = 0; i < kCount; ++i) {
    if (!kList[i].shared_bit && FuncBitWeapon(i) >= kSharedFuncBitWeapon) return false;
  }
  return true;
}
static_assert(FuncBitsFit(), "no function bits of their own left: give a new weapon the shared one");

// The position of the custom weapon with weapon number `number` in kList, or -1.
inline int IndexOf(uint32_t number) {
  for (int i = 0; i < kCount; ++i) {
    if (kList[i].number == number) return i;
  }
  return -1;
}
inline bool IsCustom(uint32_t number) { return IndexOf(number) >= 0; }

// The weapon number the game should see where it asks "which weapon is this?":
// the base weapon's for a custom weapon, `number` itself otherwise.
inline uint32_t AsBase(uint32_t number) {
  const int i = IndexOf(number);
  return i >= 0 ? kList[i].base : number;
}

// The weapon number whose models a weapon is drawn with: the look weapon's for a
// custom weapon that has one, else as AsBase.
inline uint32_t AsLook(uint32_t number) {
  const int i = IndexOf(number);
  if (i < 0) return number;
  return kList[i].look ? kList[i].look : kList[i].base;
}

// The custom weapon with weapon number `number`, or nullptr.
inline const Weapon* Find(uint32_t number) {
  const int i = IndexOf(number);
  return i >= 0 ? &kList[i] : nullptr;
}

// ---- The left hand (stage 4a) -----------------------------------------------------
//
// The game gives each player one first-person gun model, used by both hands. The
// remote mine is "dual-wielded": both hands hold weapon 34, and every check for
// "the left hand holds weapon 34" makes that hand its detonator (its position, no
// firing, the press animation on Detonate). A custom weapon with a left_weapon
// gets the same: on equip the left hand is put in use holding left_weapon, and is
// given its own model, loaded from left_model_file into memory of our own with
// the game's gun loader steps (main.cpp, PdCustomLoadGunModel). Hooks: the weapon
// switch, the gun loader's per-hand model setup and the per-hand tick
// (perfect_dark_hooks.cpp, "left hand").

// Player and hand fields (XBLA; the gun control is the N64 gunctrl moved 0x28 bytes).
constexpr uint32_t kPlayerWeapon = 5544;        // s8 gunctrl.weaponnum: the weapon held
constexpr uint32_t kPlayerDualWield = 5547;     // u8: bit 0x80 = gunctrl.dualwielding
constexpr uint32_t kPlayerGunMemNew = 5548;     // s32 gunctrl.gunmemnew: the weapon being loaded
constexpr uint32_t kPlayerHands = 1632;         // hands[2], kHandSize each (right, left)
constexpr uint32_t kHandSize = 1956;
constexpr uint32_t kHandWeapon = 0;             // s8 gset.weaponnum
constexpr uint32_t kHandVisible = 7;            // s8 visible (drawn this frame)
constexpr uint32_t kHandInUse = 8;              // u8 inuse
constexpr uint32_t kHandGunModel = 900;         // struct model gunmodel (definition at +8)
constexpr uint32_t kHandGunModelSave = 1076;    // the gun model's saved data (model_init's 3rd argument)
constexpr uint32_t kHandGunModelCmds = 1940;    // compiledgunmodelcmds
constexpr uint32_t kHandState = 1540;           // s32 state (N64 HANDSTATE_*)
constexpr int32_t kHandStateReload = 1;
constexpr uint32_t kModelDefinition = 8;        // struct model: its modeldef
constexpr uint32_t kHandLeft = kPlayerHands + kHandSize;

// Each custom weapon's left-hand model (0 = none or not loaded yet), loaded at
// each stage start, and the memory its command lists are built in.
inline uint32_t g_left_model[kCount] = {};
inline uint32_t g_left_cmds[kCount] = {};
constexpr uint32_t kLeftCmdsSize = 0x10000;

// The multiplayer table index of the custom weapon at `custom_index` (47, 48...).
inline uint8_t TableIndex(int custom_index) { return uint8_t(pd::weapons::kWeaponTableCount + custom_index); }

// ---- Tint (stage 3) ---------------------------------------------------------------
//
// A custom weapon can be drawn in a colour of its own. The game already gives a
// whole model one colour at render time: the first-person gun gets the room's
// light (gunshadecol), objects their shade colour. That colour is not a
// multiplier: its RGB is a colour laid over the model and its alpha how much of
// it shows (test 3.2: multiplying the RGB changed nothing). The game's own uses
// show it: a charging Mauler blends its gun colour towards 0xFF00007F (red at
// alpha 0x7F), and Hold the Briefcase highlights the case with green at alpha
// 0x40. A custom weapon's tint is added as such an overlay, at most kTintAlpha,
// scaled by the tint strength (TintRgba), only for that weapon (hooks in
// perfect_dark_hooks.cpp); no model or texture data changes.
// "No tint": a value no 0xRRGGBB colour can have, so that white (0xFFFFFF) can
// be a tint of its own.
constexpr uint32_t kNoTint = 0xFFFFFFFF;

// Each custom weapon's tint (0xRRGGBB), set from its setting every frame.
// Every weapon starts with none: a 0 here would be a black tint (it darkened Chronos,
// whose tint nothing sets).
struct TintTable {
  uint32_t v[kCount];
  constexpr TintTable() : v() {
    for (uint32_t& t : v) t = kNoTint;
  }
  uint32_t& operator[](int i) { return v[i]; }
};
inline TintTable g_tint;

// A tint setting: a colour name, "#RRGGBB", or "off"/"white"/"" for none.
inline uint32_t ParseTint(const std::string& text) {
  static const struct { const char* name; uint32_t rgb; } kNames[] = {
      {"red", 0xFF3030},  {"orange", 0xFF9020}, {"yellow", 0xFFE030}, {"green", 0x40FF40},
      {"cyan", 0x40FFFF}, {"blue", 0x5080FF},   {"purple", 0xB050FF}, {"pink", 0xFF70C0},
      {"teal", 0x30E0C8}, {"white", 0xFFFFFF}, {"off", kNoTint},    {"", kNoTint},
  };
  for (const auto& n : kNames) {
    if (text == n.name) return n.rgb;
  }
  if (text.size() == 7 && text[0] == '#') {
    char* end = nullptr;
    const unsigned long rgb = std::strtoul(text.c_str() + 1, &end, 16);
    if (end && *end == '\0') return uint32_t(rgb);
  }
  return kNoTint;
}

// ---- Muzzle flash colour ---------------------------------------------------------
//
// The Mauler's first-person flash is a part of its gun model (in the dump of
// file 0x379: the GUNDL node at 0x1F8, in the OPAQUE list) drawn as texture x
// vertex colour (combine FC121824 FF33FFFF). Its one vertex colour (a colour
// table of one entry, 0xFEFEFEFF, followed by 0 and its display list's 0x05...
// address) is near-white; the green is in the texture (0x0296). The render
// colour does not reach it. A custom weapon's flash colour is put in that vertex
// colour while its gun is drawn (hooks around the gun renderer's model_render)
// and put back after, so the loaded file stays the Mauler's. The loaded file's
// layout differs from the dump (the entry was 0x4A0 earlier), so the entry is
// found by that pattern once per loaded model. Set every frame (0xRRGGBB, or
// kNoTint = none).
struct FlashTint {
  uint32_t rgb = kNoTint;
};
inline FlashTint g_flash[kCount];
constexpr uint32_t kMaulerFlashColourValue = 0xFEFEFEFF;
constexpr uint32_t kFlashSearchSize = 0x4000;  // the Mauler's gun files are ~12 KB

// Where the flash's colour entry is in the gun model loaded at `def`, or 0: the
// first {0xFEFEFEFF, 0, 0x05xxxxxx} (the entry, an empty word, its display list).
inline uint32_t FindFlashColour(const uint8_t* base, uint32_t def) {
  using pd::weapons::LoadU32;
  for (uint32_t a = def; a < def + kFlashSearchSize; a += 4) {
    if (LoadU32(base, a) == kMaulerFlashColourValue && LoadU32(base, a + 4) == 0 &&
        (LoadU32(base, a + 8) >> 24) == 0x05) {
      return a;
    }
  }
  return 0;
}

// The tint of weapon `number`, kNoTint if it is not a custom weapon.
inline uint32_t TintOf(uint32_t number) {
  const int i = IndexOf(number);
  return i >= 0 ? g_tint[i] : kNoTint;
}

// The muzzle flash colour of weapon `number` as a vertex colour (RGBA), or 0 if
// it has none of its own.
inline uint32_t FlashColourOf(uint32_t number) {
  const int i = IndexOf(number);
  if (i < 0 || g_flash[i].rgb == kNoTint) return 0;
  return (g_flash[i].rgb << 8) | 0xFF;
}

// How much of the tint colour shows at full strength (the Mauler's glow uses 0x7F).
constexpr uint32_t kTintAlpha = 0x7F;
// How strongly the custom weapons' colours move towards their tint: 0-255,
// set from pd_custom_tint_strength every frame.
inline uint32_t g_tint_strength = 153;  // 60%

// A render colour with the tint added (`tint` = 0xRRGGBB).
//
// The renderer lays the colour's RGB over the model with its alpha as the amount:
// shown = model * (1 - A) + RGB * A. The game's own colour is the room's darkness
// (dark RGB, more alpha in darker rooms). Blending it straight towards the tint
// (test 3.2c) replaced that darkness with tint, so the tint grew brighter in dark
// rooms. Instead this works out the one overlay (X, A1) that shows the same as
// the room's darkness first and the tint on top of it:
//   after the room:  m * (1 - A0) + D * A0
//   then the tint:   that * (1 - s) + T' * s
// so A1 = A0 + s - A0 * s and X = (D * A0 * (1 - s) + T' * s) / A1, where s is the
// tint's amount (strength times kTintAlpha) and T' the tint as lit by the room
// (the tint times what the darkness leaves of white: 1 - A0 + A0 * D).
// `strength` (0-255) scales the tint; the custom weapons' own tint uses g_tint_strength.
inline uint32_t TintRgba(uint32_t rgba, uint32_t tint, uint32_t strength = g_tint_strength) {
  const float a0 = float(rgba & 0xFF) / 255.0f;
  const float s = float(strength) / 255.0f * float(kTintAlpha) / 255.0f;
  const float a1 = a0 + s - a0 * s;
  if (a1 <= 0.0f) return rgba;
  uint32_t out = uint32_t(a1 * 255.0f + 0.5f) & 0xFF;
  for (int c = 0; c < 3; ++c) {
    const float d = float((rgba >> (24 - c * 8)) & 0xFF) / 255.0f;  // the room's darkness colour
    const float t = float((tint >> (16 - c * 8)) & 0xFF) / 255.0f;  // the tint
    const float lit = t * (1.0f - a0 + a0 * d);
    float x = (d * a0 * (1.0f - s) + lit * s) / a1;
    x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
    out |= uint32_t(x * 255.0f + 0.5f) << (24 - c * 8);
  }
  return out;
}

// Set by Install.
inline uint32_t g_entries = 0;       // kCount multiplayer table entries of 10 bytes
inline uint32_t g_pickup_names = 0;  // the pickup-name table with the custom weapons' rows
inline bool g_installed = false;

inline uint32_t LoadU32(const uint8_t* base, uint32_t address) { return pd::weapons::LoadU32(base, address); }
inline void StoreU32(uint8_t* base, uint32_t address, uint32_t value) {
  base[address] = uint8_t(value >> 24);
  base[address + 1] = uint8_t(value >> 16);
  base[address + 2] = uint8_t(value >> 8);
  base[address + 3] = uint8_t(value);
}

// The game's multiplayer table index of weapon `number` (e.g. 26 for the
// crossbow, 27), or -1.
inline int TableIndexOf(const uint8_t* base, uint8_t number) {
  for (int i = 0; i < pd::weapons::kWeaponTableCount; ++i) {
    if (base[pd::weapons::kWeaponTable + uint32_t(i) * pd::weapons::kWeaponEntrySize] == number) return i;
  }
  return -1;
}

// A copy of the pickup-name table with one more row per custom weapon: its base
// weapon's row (same determiners, "a"/"an"...) under its own number and text id.
// The copy keeps the end row last.
template <typename Alloc>
inline uint32_t BuildPickupNames(uint8_t* base, Alloc alloc) {
  uint32_t rows = 0;  // rows before the end row
  while (LoadU32(base, kPickupNames + rows * kPickupNameRowSize) != 0 && rows < 1000) ++rows;
  const uint32_t table = alloc((rows + uint32_t(kCount) + 1) * kPickupNameRowSize);
  if (!table) return 0;
  // The custom rows go FIRST: the game's lookup (sub_8220C0F0) takes the first row with
  // the weapon's number, and a borrowed number may have a row of its own already (0x50,
  // the necklace, whose text is the Detonator Crossbow's name).
  std::memcpy(base + table + uint32_t(kCount) * kPickupNameRowSize, base + kPickupNames, rows * kPickupNameRowSize);
  for (int i = 0; i < kCount; ++i) {
    const Weapon& w = kList[i];
    const uint32_t row = table + uint32_t(i) * kPickupNameRowSize;
    std::memset(base + row, 0, kPickupNameRowSize);
    for (uint32_t r = 0; r < rows; ++r) {
      if (LoadU32(base, kPickupNames + r * kPickupNameRowSize) == w.base) {
        std::memcpy(base + row, base + kPickupNames + r * kPickupNameRowSize, kPickupNameRowSize);
        break;
      }
    }
    StoreU32(base, row, w.number);
    pd::weapons::StoreU16(base, row + 4, w.text_id);
    pd::weapons::StoreU16(base, row + 6, 0);
  }
  std::memset(base + table + (rows + uint32_t(kCount)) * kPickupNameRowSize, 0, kPickupNameRowSize);  // the end row
  // What the game's first-match lookup will find for each custom weapon (its own text).
  for (int i = 0; i < kCount; ++i) {
    for (uint32_t r = 0; r < rows + uint32_t(kCount); ++r) {
      const uint32_t row = table + r * kPickupNameRowSize;
      if (LoadU32(base, row) != kList[i].number) continue;
      REXLOG_INFO("[custom] weapon 0x{:02X} ({}): pickup message text 0x{:04X}", kList[i].number, kList[i].name,
                  (base[row + 4] << 8) | base[row + 5]);
      break;
    }
  }
  return table;
}

// ---- The look (a custom weapon drawn as another weapon) ---------------------------
//
// A weapon definition (N64 struct weapondef) mixes how a gun looks with how it
// works. What belongs to the look, and is copied from the look weapon:
//   +0x00 u16 hi model file, +0x02 u16 lo model file (first person);
//   +0x04..+0x13 the equip, unequip, primary->secondary and secondary->primary
//         animations (gun scripts that play the MODEL's animations, so they
//         must match the model);
//   +0x28 muzzle z, +0x2C/+0x30/+0x34 the gun's position in the view, +0x38 sway;
//   +0x3C gunviscmds and +0x40 part visibility (which of the model's parts are
//         hidden, e.g. the Mauler's spare magazine).
// What stays the base weapon's: the functions (+0x14/+0x18; their fire
// animations: the Laser has none), ammo (+0x1C/+0x20), aim settings (+0x24),
// names and flags.
constexpr uint32_t kDefLookModels = 0x00, kDefLookModelsSize = 0x14;
constexpr uint32_t kDefLookPlace = 0x28, kDefLookPlaceSize = 0x1C;
// A multiplayer table entry's pickup model (u16) and its scale (u16).
constexpr uint32_t kEntryModel = 6, kEntryModelSize = 4;
// g_ModelStates: 8 bytes per model number {u32 loaded file, u16 file id, u16 scale}.
constexpr uint32_t kModelStates = 0x825F42E8;

// The third-person model number of a custom weapon with a model of its own, else 0.
// Its own models apply only when their files were loaded into the override (with
// pd_file_override off or the files missing, the weapon keeps its look weapon's models:
// a borrowed model number must never point at an empty archive entry).
inline bool HasOwnModels(const Weapon& w) {
  if (!w.model_hi) return false;
  const auto& files = pd::fileoverride::Get().files;
  return files.count(w.model_hi) && files.count(w.model_lo ? w.model_lo : w.model_hi) &&
         (!w.model_number || files.count(w.model_file));
}
// The left hand's model file: a weapon that looks like its left-hand weapon (the Swap Mine: the
// remote mine, whose first-person file holds the detonator too) and has its own model files
// draws the left hand from its own file.
inline uint16_t LeftModelFile(const Weapon& w) {
  if (w.left_own_file && HasOwnModels(w) && pd::fileoverride::Get().files.count(w.left_own_file)) return w.left_own_file;
  return w.left_weapon && w.left_weapon == w.look && HasOwnModels(w) ? w.model_hi : w.left_model_file;
}
inline uint32_t OwnModelNumber(uint32_t number) {
  const int i = IndexOf(number);
  return i >= 0 && HasOwnModels(kList[i]) ? kList[i].model_number : 0;
}

inline void CopyLook(uint8_t* base, uint32_t def, uint8_t look) {
  if (!look) return;
  const uint32_t look_def = LoadU32(base, kWeapons + uint32_t(look) * 4);
  if (!look_def) return;
  std::memcpy(base + def + kDefLookModels, base + look_def + kDefLookModels, kDefLookModelsSize);
  std::memcpy(base + def + kDefLookPlace, base + look_def + kDefLookPlace, kDefLookPlaceSize);
  REXLOG_INFO("[custom] definition 0x{:08X} looks like weapon {} (definition 0x{:08X}): model files 0x{:04X}/0x{:04X}",
              def, look, look_def, (base[def] << 8) | base[def + 1], (base[def + 2] << 8) | base[def + 3]);
}


// Makes each custom weapon, once (game thread): a copy of its base weapon's
// definition at g_Weapons[number], with the borrowed name; a copy of the base's
// multiplayer table entry with the weapon number changed; and the pickup-name
// table. `alloc(size)` returns guest heap memory. The borrowed numbers are
// unused in multiplayer, so they keep their custom weapon for the whole session.
template <typename Alloc>
inline void Install(uint8_t* base, Alloc alloc) {
  if (g_installed) return;
  g_installed = true;
  g_entries = alloc(uint32_t(kCount) * pd::weapons::kWeaponEntrySize);
  for (int i = 0; i < kCount; ++i) {
    const Weapon& w = kList[i];
    const bool own_models = HasOwnModels(w);  // its own model files are loaded (pd_file_override)
    const uint32_t def = alloc(kWeaponDefCopySize);
    const uint32_t base_def = LoadU32(base, kWeapons + uint32_t(w.base) * 4);
    if (g_entries && def && base_def) {
      std::memcpy(base + def, base + base_def, kWeaponDefCopySize);
      pd::weapons::StoreU16(base, def + kWeaponDefShortName, w.text_id);
      pd::weapons::StoreU16(base, def + kWeaponDefName, w.text_id);
      if (w.secondary) StoreU32(base, def + kWeaponDefSecondary, w.secondary);
      CopyLook(base, def, w.look);
      if (w.model_hi && !own_models) {
        REXLOG_WARN("[custom] weapon 0x{:02X} ({}): its model files are not in the override folder: drawn as "
                    "weapon {}", w.number, w.name, w.look);
      }
      if (own_models) {  // its own first-person model files
        pd::weapons::StoreU16(base, def + 0, w.model_hi);
        pd::weapons::StoreU16(base, def + 2, w.model_lo ? w.model_lo : w.model_hi);
      }
      StoreU32(base, kWeapons + uint32_t(w.number) * 4, def);
    }
    // The simulants' row (see kBotWeaponConfigs): the base weapon's, so simulants pick it
    // up, choose it and use it as they would the base weapon.
    const uint32_t bot_row = kBotWeaponConfigs + uint32_t(w.number) * kBotWeaponConfigSize;
    std::memcpy(base + bot_row, base + kBotWeaponConfigs + uint32_t(w.base) * kBotWeaponConfigSize,
                kBotWeaponConfigSize);
    if (BotPrimaryOnly(w.number)) {
      const uint16_t goals = uint16_t((base[bot_row + kBotAmmoGoals] << 8) | base[bot_row + kBotAmmoGoals + 1]);
      pd::weapons::StoreU16(base, bot_row + kBotAmmoGoals, uint16_t(goals & ~kBotSecondaryGoal));
    }
    if (BotNever(w.number)) pd::weapons::StoreU16(base, bot_row + kBotAmmoGoals, 0);
    const int base_index = TableIndexOf(base, w.base);
    const uint32_t entry = g_entries + uint32_t(i) * pd::weapons::kWeaponEntrySize;
    if (g_entries && base_index >= 0) {
      std::memcpy(base + entry,
                  base + pd::weapons::kWeaponTable + uint32_t(base_index) * pd::weapons::kWeaponEntrySize,
                  pd::weapons::kWeaponEntrySize);
      base[entry] = w.number;
      // The pickup is drawn with the look weapon's model and scale.
      const int look_index = w.look ? TableIndexOf(base, w.look) : -1;
      if (look_index >= 0) {
        std::memcpy(base + entry + kEntryModel,
                    base + pd::weapons::kWeaponTable + uint32_t(look_index) * pd::weapons::kWeaponEntrySize +
                        kEntryModel,
                    kEntryModelSize);
      }
      if (own_models && w.model_number) {  // its own pickup model (the look's scale is kept)
        // The borrowed model number takes the scale of the model it replaces (a gun's is 409;
        // a borrowed number may have another: 0x19F's is 4096, ten times too big).
        const uint32_t old_model = (base[entry + kEntryModel] << 8) | base[entry + kEntryModel + 1];
        const uint32_t old_scale = kModelStates + old_model * 8 + 6;
        pd::weapons::StoreU16(base, kModelStates + uint32_t(w.model_number) * 8 + 6,
                              uint16_t((base[old_scale] << 8) | base[old_scale + 1]));
        pd::weapons::StoreU16(base, entry + kEntryModel, w.model_number);
        // The borrowed model number now loads the gun's third-person file.
        pd::weapons::StoreU16(base, kModelStates + uint32_t(w.model_number) * 8 + 4, w.model_file);
        REXLOG_INFO("[custom] weapon 0x{:02X}: own models: first person 0x{:04X}/0x{:04X}, third person and "
                    "pickup model 0x{:03X} = file 0x{:04X}", w.number, w.model_hi, w.model_lo, w.model_number,
                    w.model_file);
      }
    }
    REXLOG_INFO("[custom] weapon 0x{:02X} ({}) from weapon {}: definition 0x{:08X}, table index {} -> entry "
                "0x{:08X}, name text 0x{:04X}, function bit of weapon {}",
                w.number, w.name, w.base, def, TableIndex(i), entry, w.text_id, FuncBitWeapon(i));
  }
  g_pickup_names = BuildPickupNames(base, alloc);
  pd::weapons::g_extra_entries = g_entries;
  pd::weapons::g_extra_count = g_entries ? kCount : 0;
  for (int i = 0; i < kCount; ++i) {
    if (!SwitchedOff(kList[i].number)) continue;
    pd::weapons::g_switched_off.push_back(TableIndex(i));
    REXLOG_INFO("[custom] weapon 0x{:02X} ({}) is switched off: not in the Weapons menu", kList[i].number, kList[i].name);
  }
}

}  // namespace pd::custom
