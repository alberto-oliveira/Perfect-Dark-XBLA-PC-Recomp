// Perfect Dark XBLA PC Recomp - the Swap Mine (weapon 0x50).
//
// A sticky throwable mine that swaps places:
//   - Primary, "Throw": throws a mine that sticks to whatever it hits first: a wall, a
//     floor, a ceiling or a player. Each player can have a few mines placed at once
//     (pd_swap_max_mines, 3): throwing one more blows up the oldest (a small explosion),
//     the way a thrown Laptop replaces the last one.
//   - Secondary, "Teleport" (also E+R / pad A+B, as the Detonator's Detonate): after a
//     short charge (pd_swap_charge, 0.5 s) the player is teleported to their OLDEST mine.
//     Killed during the charge: nothing happens. A mine takes a set number of teleports
//     (pd_swap_mine_uses, 1); then it is gone.
//   - The mine "takes the player's place": a moment after the teleport (pd_swap_blast_delay)
//     a small explosion goes off where the player was.
//   - The swap: if another player (or a simulant) is near the landing spot
//     (pd_swap_radius), the two change places: the other one is sent to where the player
//     was, onto that explosion. They drop their gun (it stays where they stood, at the
//     player's feet), see a little blur and are turned around; the player gets half a
//     shield; and if they die within a few seconds (pd_swap_credit_window), the player
//     gets the kill.
//
// A custom weapon (pd_custom_weapons.h): the remote mine underneath (its throw, its ammo,
// its first-person model and animations, the detonator in the left hand, as the
// Detonator Crossbow has it), with its own copy of the throw that sticks to anything
// (FUNCFLAG_STICKTOWALL: a remote mine sticks only because of its weapon number) and the
// remote mine's Detonate as its secondary, renamed Teleport. A thrown mine is a weapon
// object with this weapon's number (0x50), which the game's mine code does not know: it
// never explodes by itself, and a real remote mine's Detonate leaves it alone.
//
// How it works online:
//   - Every PC makes its own copy of every thrown mine (it replays the throw), at the same
//     object address, and the game gives each one the same sync id on every PC (prop+44;
//     0x400, 0x401... in test swap-mines). An explosion with a mine as its source names the
//     mine by that id in its network message, so every PC deletes its copy
//     (explosion_create, docs/research/custom-weapons.md "Swap Mine").
//   - Only the owner's PC decides anything about its mines: which mine, where it landed,
//     whether someone is near it. The other copies may sit a little off (each PC flies its
//     own copy), so the owner's copy is the one that counts.
//   - The press reaches every PC (the remote mine's Detonate press is replayed on each PC:
//     sub_8220D220); only the owner's PC acts on it.
//   - The swap: the owner's PC tells the other player's PC with a marked hit (the Chronos
//     way: a tiny hit sent with "disarm + blur code 0", which no other weapon sends from a
//     Swap Mine holder), a few frames before it teleports its own player. The other PC
//     then moves its own player to where it sees the owner (still at the old place).
//     A simulant partner is moved by the host, which sees the marked hit too.
//
// Player numbers: each PC numbers the players itself, with its own player first (0).
// Every number in this file is this PC's numbering. Simulants are 8 and up (pd_chr.h).
//
// Header-only, C++17. The game glue (hooks, settings, the teleports) is in main.cpp and
// perfect_dark_hooks.cpp; the hook sites in perfect_dark_config.toml, "Swap Mine".
#pragma once

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "pd_chr.h"
#include "pd_net_msg.h"
#include "pd_player.h"

namespace pd::swap {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x50;          // the custom weapon's number (pd_custom_weapons.h)
constexpr uint8_t kWeaponRemoteMine = 34;  // its base weapon

// Player fields (XBLA).
constexpr uint32_t kPlayerIsDead = 224;   // s32 isdead
constexpr uint32_t kPlayerWeapon = 5544;  // s8 the weapon held
constexpr uint32_t kPlayerVisionMode = 16;  // u16 visionmode (3 = one frame of static)
constexpr uint32_t kGVarsMpRunning = pl::kGVars + 1336;  // s32 g_Vars.normmplayerisrunning
constexpr uint32_t kClockFreal = pl::kGVars + 76;         // f32 lvupdate60freal: 60ths of a second this frame

// Object and prop fields (N64 layout; as pd_crossbow.h).
constexpr uint32_t kObjType = 3;          // u8 (OBJTYPE_WEAPON = 8)
constexpr uint8_t kObjTypeWeapon = 8;
constexpr uint32_t kObjFlags = 8;         // u32 obj->flags
constexpr uint32_t kObjFlagUncollectable = 0x00100000;  // OBJFLAG_UNCOLLECTABLE: nobody picks it up
constexpr uint32_t kObjProp = 20;         // its prop
constexpr uint32_t kObjRealRot = 28;      // 3x3 f32 rows: the object's axes (row 1 = up)
constexpr uint32_t kObjHidden = 64;       // owner in bits 28-31; 4 = deleting
constexpr uint32_t kObjWeaponNum = 92;
constexpr uint32_t kHiddenDeleting = 4;
constexpr uint32_t kPropObj = 4;
constexpr uint32_t kPropParent = 24;
constexpr uint32_t kPropSyncId = 44;      // s32, -1 = none
constexpr uint32_t kPropRooms = 58;       // s16 rooms[], ending in -1

// ---- Rules (the host's online) ----------------------------------------------------------

struct Rules {
  int32_t max_mines = 3;       // mines one player can have placed (1-8)
  int32_t mine_uses = 1;       // teleports a mine takes (1-9)
  float charge = 0.5f;         // seconds from the press to the teleport
  int32_t radius = 200;        // units (100 = 1 m) from the landing spot: a player there is swapped
  int32_t shield = 50;         // % of a full shield the player gets for a swap
  uint32_t blast = 22;         // the explosion type at the old place (22 = small)
  float blast_delay = 0.6f;    // seconds from the teleport to that explosion
  int32_t blur = 1200;         // the swapped player's blur (0-5000)
  bool disarm = true;          // the swapped player drops their gun
  bool turnaround = true;      // the swapped player is turned around
  float credit_window = 5.0f;  // the swapped player's death within this goes to the player (0 = off)
  int32_t pickup_mines = 3;    // mines from picking the weapon up
  bool bot_teleport = true;    // simulants holding it teleport to their mines (pd_swap_bot_teleport)
  bool airborne = true;        // a teleport keeps the mine's height (mid-air: you fall); false = onto the floor
  bool shootable = true;       // other players' shots destroy a mine
};
inline Rules g_rules;

inline bool operator!=(const Rules& a, const Rules& b) {
  return a.max_mines != b.max_mines || a.mine_uses != b.mine_uses || a.charge != b.charge || a.radius != b.radius ||
         a.shield != b.shield || a.blast != b.blast || a.blast_delay != b.blast_delay || a.blur != b.blur ||
         a.disarm != b.disarm || a.turnaround != b.turnaround || a.credit_window != b.credit_window ||
         a.pickup_mines != b.pickup_mines || a.bot_teleport != b.bot_teleport || a.airborne != b.airborne ||
         a.shootable != b.shootable;
}

// The host blob (as the other custom weapons'): [version], then u16s (big-endian), in the
// order of Rules; seconds x10.
constexpr uint32_t kBlobKey = 0x53574150;  // "SWAP"
constexpr uint8_t kBlobVersion = 3;        // 3: + airborne, shootable (2: the mine; 1 was the gun)
constexpr int kBlobValues = 15;

inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const int32_t values[kBlobValues] = {r.max_mines,
                                       r.mine_uses,
                                       int32_t(r.charge * 10.0f + 0.5f),
                                       r.radius,
                                       r.shield,
                                       int32_t(r.blast),
                                       int32_t(r.blast_delay * 10.0f + 0.5f),
                                       r.blur,
                                       r.disarm ? 1 : 0,
                                       r.turnaround ? 1 : 0,
                                       int32_t(r.credit_window * 10.0f + 0.5f),
                                       r.pickup_mines,
                                       r.bot_teleport ? 1 : 0,
                                       r.airborne ? 1 : 0,
                                       r.shootable ? 1 : 0};
  std::vector<uint8_t> blob{kBlobVersion};
  for (const int32_t v : values) {
    const uint32_t u = uint32_t(std::clamp(v, 0, 0xFFFF));
    blob.push_back(uint8_t(u >> 8));
    blob.push_back(uint8_t(u));
  }
  return blob;
}
inline bool DecodeBlob(const std::vector<uint8_t>& blob, Rules* r) {
  if (blob.size() < 1 + kBlobValues * 2 || blob[0] != kBlobVersion) return false;
  auto at = [&](int i) { return int32_t((blob[1 + i * 2] << 8) | blob[2 + i * 2]); };
  r->max_mines = at(0);
  r->mine_uses = at(1);
  r->charge = float(at(2)) / 10.0f;
  r->radius = at(3);
  r->shield = at(4);
  r->blast = uint32_t(at(5));
  r->blast_delay = float(at(6)) / 10.0f;
  r->blur = at(7);
  r->disarm = at(8) != 0;
  r->turnaround = at(9) != 0;
  r->credit_window = float(at(10)) / 10.0f;
  r->pickup_mines = at(11);
  r->bot_teleport = at(12) != 0;
  r->airborne = at(13) != 0;
  r->shootable = at(14) != 0;
  return true;
}

// ---- Its functions: "Throw" and "Teleport" ----------------------------------------------

// The secondary is a copy of the remote mine's Detonate (pd_custom_weapons.h
// kFuncMineDetonate: the same special function, so pressing it still calls sub_8220D220),
// named "Teleport" through a borrowed text: L_GUN_141, the Data Uplink's "Connect" (solo only).
constexpr uint16_t kTextTeleport = 0x4C8D;
inline const char* const kTeleportName = "Teleport";
// The primary is the remote mine's throw (funcdef_throw: +0x10 flags, +0x14 the model it
// throws), its own copy: it sticks to anything (FUNCFLAG_STICKTOWALL) and is named "Throw"
// through L_GUN_140, the "Jamming Device" (solo only).
constexpr uint16_t kTextThrow = 0x4C8C;
inline const char* const kThrowName = "Throw";
constexpr uint32_t kDefPrimary = 0x14;      // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;    // weapondef functions[1]
constexpr uint32_t kFuncCopySize = 0x70;    // as pd_weapon_tuning.h copies a function (a throw is 0x20)
constexpr uint32_t kSpecialSize = 0x20;     // struct funcdef_special
constexpr uint32_t kFuncName = 0x04;        // u16 its name's text id
constexpr uint32_t kFuncFlags = 0x10;       // u32 funcdef flags
constexpr uint32_t kFuncStickToWall = 0x100;  // FUNCFLAG_STICKTOWALL
constexpr uint32_t kFuncThrowModel = 0x14;  // u32 a throw's projectile model (the remote mine's 0x115)
constexpr uint32_t kThrowModel = 0x14;      // u32 funcdef_throw.projectilemodelnum

// Its ammo: a type of its own, so picking up real remote mines does not give Swap Mines.
// AMMOTYPE_1F is defined by the game and used by nothing. Types from 20 up get no ammo
// crates (setup.c: `priammotype < 20`), so mines come only from picking the weapon up
// (PdCustomPickupRounds gives pd_swap_pickup_mines).
constexpr uint32_t kDefAmmo = 0x1C;          // weapondef ammos[0]
constexpr uint32_t kAmmoTypes = 0x825CDAA8;  // g_AmmoTypes, 12 bytes a type, +0 s32 capacity
constexpr uint32_t kAmmoTypeSize = 12;
constexpr uint32_t kAmmoType = 0x1F;         // AMMOTYPE_1F
constexpr int32_t kCarryMost = 10;           // mines a player can carry (a remote mine's)
constexpr uint32_t kHandLoadedAmmo = 544;    // a hand's s32 loadedammo[0] (its clip)
constexpr uint32_t kPlayerAmmoHeld = 6096;   // the player's s32 ammoheldarr[type] (the reserve)
constexpr uint32_t kEntryAmmoType = 1;       // the multiplayer table entry: its crates' ammo type
// The entry's crate quantities (bytes 2 and 4, after the two ammo types). Type 0x1F can't go
// in a crate, so a Swap Mine slot's crate came out empty: there, but impossible to pick up.
// With quantity 0 setupCreateProps makes no crate at all, as for the Combat Boost. With the
// respawn shuffle on, main.cpp PdMakeCrate still makes it, empty, so that the
// slot can turn into a gun later (pd_weapons.h SetCrateAmmo fills it then).
constexpr uint32_t kEntryAmmoQuantity[2] = {2, 4};
// The entry's byte 5, bit 0x80 ("give weapon"): set, the slot's spawn points get the weapon
// itself lying on the floor (sub_821FE370 makes the object only then, 0x821FE530). Guns have
// it; the remote mine, the grenades and the other mines don't (their slots only fill ammo
// crates), so the Swap Mine's entry, copied from the remote mine's, has to get it.
constexpr uint32_t kEntryFlags = 5;
constexpr uint8_t kEntryGiveWeapon = 0x80;

// The ammo pickup message ("Picked up 3 ..."): a mine pickup is named by its ammo type, which
// sub_8220C778 looks up in the ammo-name table (0x825E2880; rows of 16 bytes {u32 ammo type,
// u16 singular text, u16 plural text, u8 determiners[5], 3 spare}, ending with a 0 row, the
// weapon-name table right after it). Type 0x1F has no row, so the name came out empty. A
// copy with a row for it (the remote mines' row with our texts) goes first, and the lookup
// is handed the copy (hook before its call, main.cpp/perfect_dark_hooks.cpp).
constexpr uint32_t kAmmoNames = 0x825E2880;
constexpr uint32_t kAmmoNameRowSize = 16;
constexpr uint32_t kRemoteMineAmmo = 0x0C;
// The plural, through a borrowed text: weapon 0x3F's name (solo only).
constexpr uint16_t kTextMines = 0x4CE0;
inline const char* const kMinesName = "Swap Mines";
inline uint32_t g_ammo_names = 0;  // the copy (guest address), 0 = none
template <typename Alloc>
inline uint32_t BuildAmmoNames(uint8_t* base, Alloc alloc, uint16_t singular_text) {
  uint32_t rows = 0;  // rows before the end row (the first row's type is 999, not 0)
  while ((rows == 0 || pl::LoadU32(base, kAmmoNames + rows * kAmmoNameRowSize) != 0) && rows < 100) ++rows;
  const uint32_t table = alloc((rows + 2) * kAmmoNameRowSize);
  if (!table) return 0;
  std::memset(base + table, 0, kAmmoNameRowSize);
  for (uint32_t r = 0; r < rows; ++r) {
    if (pl::LoadU32(base, kAmmoNames + r * kAmmoNameRowSize) == kRemoteMineAmmo) {
      std::memcpy(base + table, base + kAmmoNames + r * kAmmoNameRowSize, kAmmoNameRowSize);
    }
  }
  pl::StoreU32(base, table, kAmmoType);
  base[table + 4] = uint8_t(singular_text >> 8);
  base[table + 5] = uint8_t(singular_text);
  base[table + 6] = uint8_t(kTextMines >> 8);
  base[table + 7] = uint8_t(kTextMines);
  std::memcpy(base + table + kAmmoNameRowSize, base + kAmmoNames, rows * kAmmoNameRowSize);
  std::memset(base + table + (rows + 1) * kAmmoNameRowSize, 0, kAmmoNameRowSize);  // the end row
  return table;
}

// Gives the Swap Mine its own Throw (sticky) and Teleport (once, at install; before
// pd_weapon_tuning.h's OwnFunction/OwnAmmo, which then keep these copies).
template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t throw_func = def ? pl::LoadU32(base, def + kDefPrimary) : 0;
  const uint32_t own_throw = throw_func ? alloc(kFuncCopySize) : 0;
  if (own_throw) {
    std::memcpy(base + own_throw, base + throw_func, kFuncCopySize);
    base[own_throw + kFuncName] = uint8_t(kTextThrow >> 8);
    base[own_throw + kFuncName + 1] = uint8_t(kTextThrow);
    pl::StoreU32(base, own_throw + kFuncFlags, pl::LoadU32(base, own_throw + kFuncFlags) | kFuncStickToWall);
    pl::StoreU32(base, def + kDefPrimary, own_throw);
  }
  const uint32_t detonate = def ? pl::LoadU32(base, def + kDefSecondary) : 0;
  const uint32_t teleport = detonate ? alloc(kSpecialSize) : 0;
  if (!teleport) return;
  std::memcpy(base + teleport, base + detonate, kSpecialSize);
  base[teleport + kFuncName] = uint8_t(kTextTeleport >> 8);
  base[teleport + kFuncName + 1] = uint8_t(kTextTeleport);
  pl::StoreU32(base, def + kDefSecondary, teleport);
}

// With its own model files (tools/models/make_swapmine.py, in the override folder), a
// thrown mine is drawn with the pickup's model number `model` too (the throw copy's
// projectile model; pd::custom::OwnModelNumber).
inline void InstallModel(uint8_t* base, uint32_t weapons_table, uint32_t model) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t throw_func = def ? pl::LoadU32(base, def + kDefPrimary) : 0;
  if (throw_func && model) pl::StoreU32(base, throw_func + kFuncThrowModel, model);
}

// Its ammo definition (already its own: pd_weapon_tuning.h OwnAmmo) gets the own type, the
// type a capacity, and its multiplayer table entry (`entry`, 0 if none) that type, no crate
// (crates carry types 1-19 only) and the give-weapon bit, so mines lie on the floor.
inline void InstallAmmo(uint8_t* base, uint32_t weapons_table, uint32_t entry) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t ammo = def ? pl::LoadU32(base, def + kDefAmmo) : 0;
  if (!ammo) return;
  pl::StoreU32(base, ammo + 0, kAmmoType);
  const int16_t clip = int16_t((base[ammo + 8] << 8) | base[ammo + 9]);
  pl::StoreU32(base, kAmmoTypes + kAmmoType * kAmmoTypeSize, uint32_t(std::max(kCarryMost - clip, 0)));
  if (!entry) return;
  base[entry + kEntryAmmoType] = uint8_t(kAmmoType);
  for (const uint32_t q : kEntryAmmoQuantity) base[entry + q] = 0;  // no crate
  base[entry + kEntryFlags] |= kEntryGiveWeapon;
}

// The colour laid over the mines (objects in the world, pickups): cyan, pulsing; the
// oldest of this PC's player's own mines (the next teleport) pulses brighter.
// Both faint: the mine is gunmetal with two thin lines of light, and a strong cyan would hide that.
constexpr uint32_t kMineTint = 0x40E0FF;
constexpr uint32_t kMineTintStrength = 38;      // of 255, at the pulse's peak
constexpr uint32_t kNextMineTintStrength = 100;
constexpr uint32_t kMinePulseFrames = 50;

// ---- The mines ----------------------------------------------------------------------------

// A placed mine (every PC keeps every player's, in throw order).
struct Mine {
  uint32_t obj = 0;
  uint32_t prop = 0;
  int owner = -1;       // this PC's numbering (players 0-7; simulants 8 and up)
  uint32_t frame = 0;   // level frame it was thrown
  int uses_left = 1;
  float thrown_y = 0.0f;  // the height it left the hand at (LandingSpot: floor or ceiling)
  int32_t sync_id = -1;   // the id all its copies share, kept here because a mine that is gone can't be asked
  // The check when it sticks (main.cpp PdSwapStuckTick, on the owner's PC): where it was
  // last frame, for how many frames it hasn't moved, and whether it has been checked.
  pl::Vec last_at{};
  int still_frames = 0;
  bool checked = false;
};
constexpr int kStuckStillFrames = 6;  // not moving for this long: it has stuck to something
inline std::vector<Mine> g_mines;

inline Mine* FindMine(uint32_t obj) {
  for (Mine& m : g_mines) {
    if (m.obj == obj) return &m;
  }
  return nullptr;
}

// True while mine `m` still exists: its object still has its prop, still a Swap Mine, not
// being deleted (an explosion message or our own deletion), and not freed (a freed
// object's prop goes back to 0 or another object).
inline bool MineLive(const uint8_t* base, const Mine& m) {
  if (!m.obj || !m.prop) return false;
  if (pl::LoadU32(base, m.obj + kObjProp) != m.prop || pl::LoadU32(base, m.prop + kPropObj) != m.obj) return false;
  if (base[m.obj + kObjWeaponNum] != kWeapon) return false;
  // Every placed mine was made uncollectable (PdSwapMineMade). A Swap Mine without that flag at
  // the same address is a new object in the freed mine's slot: a dropped Swap Mine (a disarmed
  // or killed holder's), which is a pickup, not a mine.
  if ((pl::LoadU32(base, m.obj + kObjFlags) & kObjFlagUncollectable) == 0) return false;
  return (pl::LoadU32(base, m.obj + kObjHidden) & kHiddenDeleting) == 0;
}

// The level frame (+1) of this PC's player's last own throw (the local throw's hook), 0 =
// none pending: a new mine owned by this PC's player is accepted only from that throw.
inline uint32_t g_local_throw_frame = 0;

// The oldest live mine of player `owner` (nullptr = none).
// The sync id its copies share (the game's, -1 = none).
inline int32_t MineSyncId(const uint8_t* base, const Mine& m) { return int32_t(pl::LoadU32(base, m.prop + kPropSyncId)); }

inline Mine* OldestMine(const uint8_t* base, int owner) {
  for (Mine& m : g_mines) {
    if (m.owner == owner && MineLive(base, m)) return &m;
  }
  return nullptr;
}

// ---- A simulant moved out of the level --------------------------------------------------------
// Rarely a moved simulant finds no floor all the same (PdSwapMoveBot) and drops far under the level at
// once, where nobody can reach it. For half a second after a move it is watched, and put back.
struct MovedBot {
  uint32_t chr = 0;
  pl::Vec from{};          // where it was before
  int16_t from_room = -1;
  float theta = 0.0f;      // degrees
  int frames_left = 30;
};
inline std::vector<MovedBot> g_moved_bots;
constexpr float kFarUnder = -50000.0f;

// ---- Mines that are gone ------------------------------------------------------------------
// A mine can end without an explosion: with the character it stuck to, for one. Nothing told the
// other PCs then, and their copies stayed (free play found up to 8 of one simulant). So the PC that
// runs the thrower names every mine of theirs that is gone, by thrower and sync id, and the others
// delete their copy a second later: mines that did explode have gone by themselves by then.
// (The message can come twice, or before the throw itself: both are harmless.)
constexpr uint8_t kChannel = 17;            // pd_net_msg.h
constexpr float kGoneWait60 = 60.0f;        // before a copy is deleted
constexpr float kGoneRemember60 = 300.0f;   // how long a copy is looked for
struct Gone {
  std::string owner;     // the thrower's name in messages (main.cpp PdGeminiName)
  int32_t sync_id = -1;
  float age60 = 0.0f;
};
inline std::vector<Gone> g_gone_out;  // to send (main.cpp PdSwapGoneTick)
inline std::vector<Gone> g_gone_in;   // received

inline std::vector<uint8_t> EncodeGone(const Gone& g) {
  const uint32_t id = uint32_t(g.sync_id);
  std::vector<uint8_t> out{uint8_t(id >> 24), uint8_t(id >> 16), uint8_t(id >> 8), uint8_t(id)};
  netmsg::PutName(out, g.owner);
  return out;
}
inline bool DecodeGone(const std::vector<uint8_t>& in, Gone* g) {
  if (in.size() < 5) return false;
  g->sync_id = int32_t(uint32_t(in[0]) << 24 | uint32_t(in[1]) << 16 | uint32_t(in[2]) << 8 | in[3]);
  size_t at = 4;
  return netmsg::GetName(in, &at, &g->owner);
}

inline int CountMines(const uint8_t* base, int owner) {
  int n = 0;
  for (const Mine& m : g_mines) n += m.owner == owner && MineLive(base, m) ? 1 : 0;
  return n;
}

// Marks a mine's object for deletion (this PC's copy), as the game's mine branch does after
// an explosion.
inline void DeleteMineCopy(uint8_t* base, const Mine& m) {
  if (!MineLive(base, m)) return;
  pl::StoreU32(base, m.obj + kObjHidden, pl::LoadU32(base, m.obj + kObjHidden) | kHiddenDeleting);
}

// ---- Who holds it -----------------------------------------------------------------------

// True if player `n` (this PC's numbering) holds the Swap Mine now.
inline bool Holds(const uint8_t* base, int n) {
  if (n < 0 || n > 7) return false;
  const uint32_t player = pl::Player(base, n);
  return player && base[player + kPlayerWeapon] == kWeapon;
}

// When each player was last seen holding it (level frame + 1; 0 = never this match), so a
// marked hit sent just after a weapon switch still counts.
inline uint32_t g_held_frame[8] = {};
constexpr uint32_t kHeldGraceFrames = 180;  // 3 s

// The same for simulants (8 and up): its aibot's weapon (pd_chr.h kAibotWeapon).
inline bool BotHolds(const uint8_t* base, int n) {
  if (n < 8 || n > 15) return false;
  const uint32_t aibot = pd::chr::AibotOf(base, pd::chr::ChrOfMpNumber(base, n));
  return aibot && pl::LoadU32(base, aibot + pd::chr::kAibotWeapon) == kWeapon;
}
inline uint32_t g_bot_held_frame[8] = {};

inline bool HeldRecently(const uint8_t* base, int n, uint32_t frame) {
  if (n >= 8 && n <= 15) {
    if (BotHolds(base, n)) return true;
    const uint32_t seen = g_bot_held_frame[n - 8];
    return seen != 0 && frame + 1 - seen <= kHeldGraceFrames;
  }
  if (Holds(base, n)) return true;
  if (n < 0 || n > 7 || g_held_frame[n] == 0) return false;
  return frame + 1 - g_held_frame[n] <= kHeldGraceFrames;
}

// Whether player `n` is alive (this PC's view of it).
inline bool PlayerAlive(const uint8_t* base, int n) {
  if (n < 0 || n > 7) return false;
  const uint32_t player = pl::Player(base, n);
  return player && pl::LoadU32(base, player + kPlayerIsDead) == 0;
}

// The same for a player (0-7) or a simulant (8 and up).
inline bool Alive(const uint8_t* base, int n) {
  if (n < 8) return PlayerAlive(base, n);
  const uint32_t chr = pd::chr::ChrOfMpNumber(base, n);
  if (!chr || pd::chr::IsDown(base, chr)) return false;
  // A simulant waiting to respawn is parked far below the stage (swap-bots saw y -99899):
  // not a place to teleport to or from.
  const uint32_t prop = pd::chr::PropOfChr(base, chr);
  return prop && pd::player::LoadVec(base, prop + pd::player::kPropPos).y > -50000.0f;
}

// ---- The teleport (this PC's player, or on the host a simulant) --------------------------

// A teleport under way: the charge, then the move. `who` is this PC's player (0) or, on
// the host, a simulant (8 and up).
struct Teleport {
  int who = 0;
  uint32_t mine = 0;          // the mine's object
  float left60 = 0.0f;        // charge left, 60ths of a second
  bool fired = false;         // the charge is over: the partner was told, the move follows
  int partner = -1;           // whom it swaps with (-1 = nobody)
  int wait_frames = 0;        // frames left before the move (the partner's PC hears first)
  pl::Vec to{};               // the landing spot (feet)
  int16_t to_room = -1;
  bool to_air = false;        // keep the height (pd_swap_airborne, not on a player)
  pl::Vec anchor{};           // LandingSpot's anchor
};
inline std::vector<Teleport> g_teleports;
constexpr int kPartnerLeadFrames = 3;  // frames between the marked hit and the move

// An explosion due where someone was.
struct Blast {
  pl::Vec at{};
  int16_t rooms[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
  float left60 = 0.0f;
  int32_t source_id = -1;   // the used-up mine's sync id (its copies go with the blast), or -1
  uint32_t mine = 0;        // that mine's object (this PC's copy), 0 = none
  int owner = 0;            // whose blast (credit)
  int tries = 0;
};
inline std::vector<Blast> g_blasts;
constexpr int kBlastMostTries = 600;  // no free explosion slot for 10 s: dropped

// Where a teleport to mine `m` aims (the feet of whoever teleports):
//   - stuck in a player or simulant: where they stand (onto the floor there);
//   - on anything else (the world, a door, an object) it lies flat on a surface, whose
//     normal is the mine's up axis:
//       a floor: on the mine;
//       a ceiling: the head just under it;
//       a wall: a step out along the normal (a player's radius is 30), the eyes at the
//       mine's height (a mine thrown at eye level is a standing teleport; one high on a
//       wall lands in the air there).
// With pd_swap_airborne the height is kept (the player may land in mid-air and fall); else
// the player is stood on the floor under the spot. `anchor` is a point just off the mine's
// surface: a landing spot must be reachable from there in a straight line (no wall or door
// in between), so the safeguard's search (main.cpp PdSwapFindSpot) never lands on the far
// side of the wall the mine is on.
constexpr uint8_t kPropTypeChr = 3;
constexpr uint8_t kPropTypePlayer = 6;
constexpr float kChestHeight = 60.0f;   // from the feet: the height lines are tested at
constexpr float kHeadRoom = 175.0f;     // feet to just over the head (a standing player)
constexpr float kEyeLevel = 159.0f;     // feet to the eyes (a standing player; prop y is at the eyes)
struct Landing {
  pl::Vec feet{};
  pl::Vec anchor{};
  int16_t room = -1;      // the mine's room (tried first for the floor)
  bool on_player = false;
};
inline Landing LandingSpot(const uint8_t* base, const Mine& m) {
  Landing l;
  const uint32_t parent = pl::LoadU32(base, m.prop + kPropParent);
  const uint8_t parent_type = parent ? base[parent] : 0;
  if (parent && (parent_type == kPropTypeChr || parent_type == kPropTypePlayer)) {
    l.feet = l.anchor = pl::LoadVec(base, parent + pl::kPropPos);
    l.room = pl::LoadS16(base, parent + kPropRooms);
    l.on_player = true;
    return l;
  }
  const pl::Vec at = pl::LoadVec(base, m.prop + pl::kPropPos);
  pl::Vec up = pl::LoadVec(base, m.obj + kObjRealRot + 12);
  const float len = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
  if (len > 1e-4f) up = {up.x / len, up.y / len, up.z / len};
  l.room = pl::LoadS16(base, m.prop + kPropRooms);
  if (up.y < -0.7f && at.y <= m.thrown_y) up = {-up.x, -up.y, -up.z};  // upside down on a floor (a simulant's)
  l.anchor = {at.x + up.x * 8.0f, at.y + up.y * 8.0f, at.z + up.z * 8.0f};
  if (up.y > 0.7f) {
    l.feet = {at.x, at.y + 2.0f, at.z};  // a floor
  } else if (up.y < -0.7f) {
    l.feet = {at.x, at.y - kHeadRoom, at.z};  // a ceiling
  } else {
    const float h = std::sqrt(up.x * up.x + up.z * up.z);
    const float k = h > 1e-4f ? 45.0f / h : 0.0f;
    l.feet = {at.x + up.x * k, at.y - kEyeLevel, at.z + up.z * k};  // a wall
  }
  return l;
}

// The safeguard after a landing (main.cpp PdSwapGuardTick; this PC's own player only): for
// kGuardFrames it watches for the player being inside something (a door closing on it), or
// pushing the stick without moving, and then moves it to the nearest clear spot (or back
// where it came from, with that spot's explosion moved to where it was stuck).
constexpr int kGuardFrames = 120;          // 2 s
constexpr int kGuardStuckFrames = 60;      // 1 s pushing without moving
constexpr float kGuardStuckMove = 10.0f;   // units: less than this in kGuardStuckFrames is stuck
struct Guard {
  bool active = false;
  int frames_left = 0;
  pl::Vec origin{};         // feet where the teleport started
  int16_t origin_room = -1;
  pl::Vec anchor{};         // reachability for the search: where it landed
  pl::Vec still_at{};       // position when the stick-push count started
  int pushing_frames = 0;
  int inside_frames = 0;
};
inline Guard g_guard;

// "BLOCKED" on the HUD (seconds left): the teleport found no clear spot near the mine.
inline std::vector<uint32_t> g_shot_mines;  // mines this PC's player shot, to blow up (main.cpp)
inline std::vector<uint32_t> g_blocked_mines;  // mines with no room near them, to blow up (main.cpp)
inline std::atomic<float> g_hud_blocked{0.0f};
inline float g_hud_blocked_left60 = 0.0f;  // game thread

// ---- The give-up key ------------------------------------------------------------------------
// A way out of a spot the safeguard missed: holding pd_giveup_key (a letter or a digit, K by
// default; empty turns it off) for kGiveUpSeconds kills this PC's player, as a fall would
// (a suicide: the game takes the frag off as usual). Any weapon, any match. The app polls the
// key (it knows whether the window has focus); the game thread counts and kills
// (main.cpp PdSwapGiveUpTick).
constexpr float kGiveUpSeconds = 1.5f;
inline std::atomic<bool> g_giveup_down{false};  // app -> game thread: the key is held
inline std::atomic<float> g_hud_giveup{0.0f};   // game thread -> HUD: seconds left while held (0: not held)
inline float g_giveup_held60 = 0.0f;            // game thread: how long it has been held (60ths)
inline bool g_giveup_fired = false;             // game thread: done, until the key is let go
// The key's virtual-key code: one letter or digit, else 0 (off).
inline int GiveUpVk(const std::string& key) {
  if (key.size() != 1) return 0;
  const char c = char(std::toupper(static_cast<unsigned char>(key[0])));
  return ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) ? int(c) : 0;
}

// ---- The swapped player's side ----------------------------------------------------------

// On this PC, its player was swapped by `by` (this PC's numbering): it is disarmed now and
// moved after a few frames (the dropped gun stays where it stood) to `to`, where this PC
// saw `by` when the marked hit arrived. On the host the same for a simulant partner.
struct Swapped {
  int who = 0;          // this PC's player (0) or a simulant (8 and up)
  int by = -1;
  pl::Vec to{};
  int16_t to_room = -1;
  int frames = 0;       // frames until the move
  bool disarmed = false;
};
inline std::vector<Swapped> g_swapped;
constexpr int kSwappedMoveFrames = 6;  // disarm first, move this many frames later

// The swap credit: on the swapped player's PC, which player gets this PC's player's death
// (-1 = none) and for how long.
inline int g_credit_to = -1;
inline float g_credit_left60 = 0.0f;

// Simulants (host): each simulant's wait before its next teleport (main.cpp PdSwapBotsTick).
inline float g_bot_cooldown60[8] = {};
constexpr uint32_t kBotMineReadyFrames = 120;  // a mine must have been placed for 2 s
constexpr float kBotCooldown60 = 240.0f;       // 4 s between a simulant's teleports

// ---- The HUD (drawn on the UI thread: perfect_dark_app.h DrawSwap) ----------------------

// The charge: seconds left (0 = none).
inline std::atomic<float> g_hud_charge{0.0f};
// "Swapped by <name>", seconds left to show it.
inline std::atomic<float> g_hud_swapped{0.0f};
inline float g_hud_swapped_left60 = 0.0f;  // game thread
// Markers on this PC's player's own mines (while it holds the Swap Mine).
struct MineMark {
  float x = 0, y = 0, metres = 0;  // as pd::cham::Marker
  bool behind = false;
  bool next = false;               // the oldest: the next teleport
  int uses = 1;
};
inline std::mutex g_hud_mutex;
inline std::string g_hud_swapped_name;      // under g_hud_mutex
inline std::vector<MineMark> g_hud_marks;   // under g_hud_mutex

// Forgets everything (no match, or a new stage).
inline void Reset() {
  g_mines.clear();
  g_gone_out.clear();
  g_gone_in.clear();
  g_moved_bots.clear();
  std::fill(std::begin(g_held_frame), std::end(g_held_frame), 0u);
  std::fill(std::begin(g_bot_held_frame), std::end(g_bot_held_frame), 0u);
  g_teleports.clear();
  g_blasts.clear();
  g_swapped.clear();
  g_credit_to = -1;
  g_credit_left60 = 0.0f;
  std::fill(std::begin(g_bot_cooldown60), std::end(g_bot_cooldown60), 0.0f);
  g_hud_charge = 0.0f;
  g_hud_swapped = 0.0f;
  g_hud_blocked = 0.0f;
  g_hud_blocked_left60 = 0.0f;
  g_guard = {};
  g_shot_mines.clear();
  g_blocked_mines.clear();
  g_giveup_held60 = 0.0f;
  g_hud_giveup = 0.0f;
  g_hud_swapped_left60 = 0.0f;
  std::lock_guard<std::mutex> lock(g_hud_mutex);
  g_hud_marks.clear();
}

}  // namespace pd::swap
