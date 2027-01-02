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
// How a shot works:
//   1. The game hands the trigger to the gun once a frame (0x820F4190). While it is held the gun
//      is told "not pressed" and the charge grows; on release it is told "pressed" until it fires,
//      so the gun itself knows nothing of charging: it fires an ordinary shot (Charge, below).
//   2. The shooter's PC works out who was hit, as for any gun, and sends one Message, kHit, that
//      names the victim and the level.
//   3. Every PC notes who is stunned (to draw it). The victim's own PC (the host for a simulant)
//      also does the rest: poison, the short circuit, the kill of level 5.
// The Shock Coil is run by its owner's PC: it picks the target, deals the ticks and takes the
// shield. The others only get "the coil is on <name>" and "it is off", to draw the beam.
//
// Fighters are named in the messages as Gemini's are (a gamertag, or "#8" for a simulant),
// because player numbers differ between PCs. A message can arrive twice: each has a number.
//
// Header-only, C++17. The game glue is in main.cpp, "The Charge Dart Rifle".
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "pd_net_msg.h"
#include "pd_ammo.h"
#include "pd_player.h"
#include "pd_weapons.h"

namespace pd::dart {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x48;     // pd_custom_weapons.h: a key card's number (solo only)
constexpr uint8_t kChannel = 10;      // pd_net_msg.h
constexpr uint8_t kFarsight = 22;     // the weapon whose body, shot and reload it has
constexpr uint8_t kCharge = 0, kCoil = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's own name is in pd_custom_weapons.h).
constexpr uint16_t kTextCharge = 0x4CEA;
constexpr uint16_t kTextCoil = 0x4CEB;
constexpr uint16_t kTextCells = 0x4CEE;
inline const char* const kChargeName = "Charge Shot";
inline const char* const kCoilName = "Shock Coil";
inline const char* const kCellsName = "Energy Cells";

// ---- The rules (the host's, pd_dart_* in mod_settings.toml) ---------------------------------
constexpr int kLevels = 5;  // level 1 is index 0 in the arrays below
enum StunMode { kStunFrozen = 0, kStunLook = 1, kStunFire = 2 };  // see Rules::stun_mode

struct Rules {
  // By level.
  float charge[kLevels] = {0.0f, 1.0f, 2.25f, 3.5f, 5.0f};  // held this long, seconds
  int cells[kLevels] = {1, 2, 3, 4, 6};
  float stun[kLevels] = {1.5f, 2.5f, 3.5f, 4.5f, 0.0f};     // seconds
  int poison_ticks[kLevels] = {0, 3, 5, 6, 0};              // one a second
  float poison_damage[kLevels] = {0.0f, 0.25f, 0.3f, 0.3f, 0.0f};  // each tick's
  float damage[kLevels] = {0.0f, 0.0f, 0.0f, 3.0f, 100.0f};  // full health = 8; kKills or more kills
  int blur[kLevels] = {0, 0, 2000, 4000, 0};  // the victim's blurred view (the game's own amount, up to 5000)
  float blur_time = 8.0f;   // a blur of 5000 is gone after this long, seconds; a smaller one sooner
  // The stun: 0 = the victim can do nothing, 1 = look around, slowly, 2 = look and fire.
  int stun_mode = kStunLook;
  int stun_view = 40;       // how fast they turn, %
  float immunity = 3.0f;    // no new stun for this long after one, seconds
  // The extras, each from a level up (0 = never).
  int short_level = 2;      // Short circuit:
  float short_shield = 2.0f;  // the shield it takes (a full one is 8)
  int short_cloak = 1;        // switches a cloak off
  float short_static = 0.5f;  // static on the victim's screen, seconds
  int arc_level = 3;        // Arc: jumps to another enemy near the victim
  int arc_range = 500;
  int burst_level = 5;      // Death burst: stuns everyone near the victim
  int burst_range = 400;
  int burst_self = 1;       // the shooter too
  // The Shock Coil.
  int coil_range = 900;         // locks on to an enemy this near...
  int coil_angle = 12;          // ... and this close to the sight, degrees
  int coil_break_range = 1200;  // lets go past these
  int coil_break_angle = 25;
  float coil_break_wall = 0.3f; // behind a wall for this long, seconds
  int coil_rate = 5;            // ticks a second
  float coil_start = 0.2f;      // a tick's damage at first
  float coil_end = 0.5f;        // and after coil_ramp seconds without a break
  float coil_ramp = 3.0f;
  int coil_leech = 50;          // the shield its owner gets, % of the damage
  float coil_shield = 4.0f;     // up to this much shield
  int coil_ticks_cell = 2;      // ticks a cell lasts
  int coil_blur = 200;          // each tick blurs the victim's view this much more
  bool glass = true;         // a pane of glass stops its arcs, its death burst and the coil
  // The gun.
  int fire_rate = 100;    // %
  int clip = 12;          // cells
  int carry_most = 48;    // cells a player can carry, the clip's included
  int pickup_cells = 24;  // cells in a pickup
  float spread = 2.0f;    // Charge Shot: how much its shots spread (kFuncSpread)
};
constexpr float kKills = 50.0f;  // a level's damage from here on kills, whatever the shield

// Every value of the rules in turn, with how many parts of one the message keeps (100 =
// hundredths). The blob is written, read and compared through this one list.
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  for (int i = 0; i < kLevels; ++i) {
    f(r.charge[i], 100);
    f(r.cells[i], 1);
    f(r.stun[i], 100);
    f(r.poison_ticks[i], 1);
    f(r.poison_damage[i], 100);
    f(r.damage[i], 100);
    f(r.blur[i], 1);
  }
  f(r.stun_mode, 1), f(r.stun_view, 1), f(r.immunity, 100), f(r.blur_time, 100);
  f(r.short_level, 1), f(r.short_shield, 100), f(r.short_cloak, 1), f(r.short_static, 100);
  f(r.arc_level, 1), f(r.arc_range, 1);
  f(r.burst_level, 1), f(r.burst_range, 1), f(r.burst_self, 1);
  f(r.coil_range, 1), f(r.coil_angle, 1), f(r.coil_break_range, 1), f(r.coil_break_angle, 1);
  f(r.coil_break_wall, 100), f(r.coil_rate, 1), f(r.coil_start, 100), f(r.coil_end, 100);
  f(r.coil_ramp, 100), f(r.coil_leech, 1), f(r.coil_shield, 100), f(r.coil_ticks_cell, 1), f(r.coil_blur, 1);
  f(r.glass, 1);
  f(r.fire_rate, 1), f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_cells, 1), f(r.spread, 100);
}

// The host blob: [version], then a u16 (big-endian) for each value.
constexpr uint32_t kBlobKey = 0x44415254;  // "DART"
constexpr uint8_t kBlobVersion = 4;
inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  std::vector<uint8_t> blob{kBlobVersion};
  EachValue(r, [&](const auto& v, int parts) {
    const int u = std::clamp(int(std::lround(float(v) * float(parts))), 0, 0xFFFF);
    blob.push_back(uint8_t(u >> 8));
    blob.push_back(uint8_t(u));
  });
  return blob;
}
inline bool DecodeBlob(const std::vector<uint8_t>& blob, Rules* r) {
  if (blob.size() != EncodeBlob(*r).size() || blob[0] != kBlobVersion) return false;
  size_t at = 1;
  EachValue(*r, [&](auto& v, int parts) {
    const int u = blob[at] << 8 | blob[at + 1];
    at += 2;
    v = std::remove_reference_t<decltype(v)>(float(u) / float(parts));
  });
  return true;
}
inline bool operator==(const Rules& a, const Rules& b) { return EncodeBlob(a) == EncodeBlob(b); }
inline bool operator!=(const Rules& a, const Rules& b) { return !(a == b); }
inline Rules g_rules;

// ---- The weapon's functions ----------------------------------------------------------
// Both are copies of the FarSight's single shot, with names and damage of their own.
constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kDefAmmo = 0x1C;       // weapondef ammos[0]
constexpr uint32_t kDefFlags = 0x4C;      // weapondef flags
constexpr uint32_t kWeaponFlagOneHanded = 0x8;  // others see it held in one hand (0x820FA278 picks the pose)
constexpr uint32_t kWeaponFlagDualWield = 0x1000;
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
  // The DY357 underneath is a one-handed gun that can be held in pairs. The rifle takes both hands,
  // and two rifles don't make a pair.
  pl::StoreU32(base, def + kDefFlags, pl::LoadU32(base, def + kDefFlags) & ~(kWeaponFlagOneHanded | kWeaponFlagDualWield));
  g_func_charge = copy(kDefPrimary, kTextCharge);
  g_func_coil = copy(kDefSecondary, kTextCoil);
}

// A shot itself only touches, or the game would say it hit no one. Its level's damage is dealt by
// the victim's PC (PdDartHit in main.cpp): the game would double it for a hit in the body, and a hit
// message can't carry a kill.
constexpr float kTouch = 0.03f;
constexpr uint32_t kFuncSpread = 0x20;  // f32: 0 = exact, the MagSec 6, the Shotgun 30
inline void ApplyDamage(uint8_t* base) {
  if (g_func_charge) pl::StoreF32(base, g_func_charge + kFuncDamage, kTouch);
  if (g_func_coil) pl::StoreF32(base, g_func_coil + kFuncDamage, kTouch);
  if (g_func_charge) pl::StoreF32(base, g_func_charge + kFuncSpread, g_rules.spread);
}

// ---- Its ammo ------------------------------------------------------------------------------
// A copy of the FarSight's ammo definition, which also says how the gun reloads (its script
// plays animation 0x3EB with the orb, model part 0x28), under a type of ours. Its
// crates: pd_weapons.h kCrateAsPickup.
constexpr uint32_t kAmmoTypes = 0x825CDAA8;  // g_AmmoTypes, 12 bytes a type, +0 s32 capacity
constexpr uint32_t kAmmoTypeSize = 12;
constexpr uint32_t kAmmoType = ammo::kEnergyCells;  // shared with the Plasma Rifle and the Hydra (pd_ammo.h)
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
  base[entry + 2] = pd::weapons::kCrateAsPickup;
  base[entry + 4] = 0;
  base[entry + 5] |= 0x80;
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

// ---- The charge (this PC's player) -----------------------------------------------------------
constexpr uint32_t kHandFunction = 3;      // the hand's gset: the function in use
constexpr uint32_t kHandLoadedAmmo = 544;  // s32 the cells in the clip
constexpr uint32_t kHandState = 1540;      // s32: 0 = idle (N64 HANDSTATE_IDLE)

struct Charge {
  float held60 = 0.0f;  // how long the trigger has been held, 60ths of a second (0 = it isn't)
  int level = 0;        // reached so far, 1-5 (0 = not charging)
  float press60 = 0.0f; // the trigger was let go: the gun is told "pressed" for this long still
};
inline Charge g_charge;
inline int g_fired_level = 1;  // this PC's player's last shot
constexpr float kPress60 = 10.0f;

// The level a charge of `held60` has reached with `loaded` cells in the clip (at least 1).
inline int LevelOf(float held60, int loaded) {
  int level = 1;
  while (level < kLevels && held60 >= g_rules.charge[level] * 60.0f && loaded >= g_rules.cells[level]) ++level;
  return level;
}

// What the gun is told this frame. `idle` = the hand is free to fire.
inline bool ChargeTrigger(bool pressed, bool idle, int loaded, float dt60) {
  Charge& c = g_charge;
  if (c.press60 > 0.0f) {  // firing: until the hand starts the shot
    c.press60 = idle ? c.press60 - dt60 : 0.0f;
    return idle;
  }
  if (!idle) {  // still busy with the last shot, a reload or a switch: a charge is lost
    c = {};
    return false;
  }
  if (loaded < g_rules.cells[0]) {  // no cell for a shot: the gun's own way to reload
    c = {};
    return pressed;
  }
  if (pressed) {
    c.held60 += dt60;
    c.level = LevelOf(c.held60, loaded);
    return false;
  }
  if (c.level > 0) {  // let go
    g_fired_level = c.level;
    c = {};
    c.press60 = kPress60;
    return true;
  }
  return false;
}

// ---- Stunned, poisoned --------------------------------------------------------------------
struct Stun {
  float left60 = 0.0f;    // 60ths of a second left
  float immune60 = 0.0f;  // counts down after the stun
  int level = 1;          // the colour of its sparks
};
inline std::map<std::string, Stun> g_stuns;  // by fighter, on every PC

struct Poison {
  int ticks = 0;  // left
  float next60 = 60.0f;
  float damage = 0.0f;
  std::string by;
};
inline std::map<std::string, Poison> g_poisons;  // only the fighters this PC runs

// Starts a stun, unless they are immune. False if nothing started.
inline bool StartStun(const std::string& who, int level) {
  const float want60 = g_rules.stun[level - 1] * 60.0f;
  Stun& s = g_stuns[who];
  if (want60 <= 0.0f || s.left60 > 0.0f || s.immune60 > 0.0f) return false;
  s = {want60, g_rules.immunity * 60.0f, level};
  return true;
}
inline bool Stunned(const std::string& who) {
  const auto it = g_stuns.find(who);
  return it != g_stuns.end() && it->second.left60 > 0.0f;
}

// This PC's player, for the hooks, the mouse look (the input thread) and the countdown.
inline std::atomic<bool> g_me_stunned{false};
inline std::atomic<float> g_view_factor{1.0f};
inline std::atomic<float> g_hud_seconds{0.0f};
inline std::atomic<uint32_t> g_hud_colour{0xFFFFFF};
// The text by the ammo while this PC's player holds the rifle on its Charge Shot: -1 = none,
// 0 = "Hold to Charge", 1-5 = charging, at that level (drawn in its colour).
inline std::atomic<int> g_hud_charge{-1};
inline std::atomic<uint32_t> g_hud_charge_colour{0xFFFFFF};
inline bool HoldsFire() { return g_me_stunned && g_rules.stun_mode != kStunFire; }
inline float g_static60 = 0.0f;  // static left on this PC's screen

// ---- The blurred view (this PC's player) ----------------------------------------------------
// The game blurs a player's view by an amount in their character, chr+728 (the Tranquilizer's).
// It only lets it fall by 60 a second, so a big one would last over a minute: the rifle's part is
// counted here, falls at its own pace, and is added to whatever other weapons put there.
constexpr uint32_t kChrBlur = 728;  // s16
constexpr float kBlurMost = 4900.0f;  // at 5000 the next Tranquilizer hit kills
inline float g_blur = 0.0f;         // the rifle's part now
inline int g_blur_written = 0;      // ... and what of it is in the character

inline void AddBlur(int amount) { g_blur = std::min(g_blur + float(amount), kBlurMost); }

// Each frame. `chr` = the player's character, 0 while they are dead (the game clears the blur).
inline void BlurFrame(uint8_t* base, uint32_t chr, float dt60) {
  if (!chr) {
    g_blur = 0.0f;
    g_blur_written = 0;
    return;
  }
  if (g_blur <= 0.0f && g_blur_written == 0) return;
  const int others = std::max(0, int(pl::LoadS16(base, chr + kChrBlur)) - g_blur_written);
  g_blur_written = std::clamp(int(g_blur), 0, std::max(0, int(kBlurMost) - others));
  pl::StoreS16(base, chr + kChrBlur, int16_t(others + g_blur_written));
  g_blur = std::max(0.0f, g_blur - 5000.0f / (g_rules.blur_time * 60.0f) * dt60);
}

// The walk's input (r3 of bwalk_apply_move_data sub_821044B8, struct movedata), all s32: the
// digital steps, the sticks, and how many weapons to switch by. At zero the game does everything
// else as ever, so a player stunned in the air still falls.
constexpr uint32_t kMoveInput[] = {20, 36, 40, 44, 48, 168, 172};
constexpr uint32_t kMoveWeaponBack = 76, kMoveWeaponForward = 80;
// How far the view is turned: while aiming, and by the stick (its pitch is squared by the game).
constexpr uint32_t kMoveAimTurn = 112, kMoveStickTurn = 160, kMoveStickPitch = 164;

// ---- The Shock Coil ----------------------------------------------------------------------
struct Coil {
  bool held = false;     // the trigger is
  std::string target;    // empty = none
  float on60 = 0.0f;     // tied for this long
  float next60 = 0.0f;   // until the next tick
  float hidden60 = 0.0f; // behind a wall for this long
  int ticks = 0;
};
constexpr uint16_t kSoundCoil = 0x65;           // the Laser's stream: an electric buzz that loops
constexpr uint32_t kSoundSystem = 0x82644C40;  // what the game hands snd_start first
inline Coil g_coil;  // this PC's player's
inline std::map<std::string, std::string> g_coils;  // owner -> target, on every PC (to draw)

inline float CoilDamage(float on60) {
  const float grown = g_rules.coil_ramp > 0.0f ? std::min(1.0f, on60 / (g_rules.coil_ramp * 60.0f)) : 1.0f;
  return g_rules.coil_start + (g_rules.coil_end - g_rules.coil_start) * grown;
}

// ---- Simulants (the host runs them) ----------------------------------------------------------
struct Bot {
  int level = 1;         // its next shot's; 0 = the Shock Coil
  bool fired = false;    // it just did: time for a new choice
  float since60 = 0.0f;  // since its last shot
  int shown = 0;         // the charge the PCs were told of
  float coil60 = 0.0f;   // how long it still holds the coil
  Coil coil;
};
inline Bot g_bots[8];
inline int g_bot_now = -1;  // whose tick it is (PdDartBotClock)

// The frames a simulant waits between shots (botact_get_shoot_interval60): the game gives only the
// shot's recoil. Ours also charges, and doesn't shoot while its coil is on.
inline int32_t BotShotInterval(int32_t recoil) {
  if (g_bot_now < 0 || g_bot_now >= 8) return recoil + 60;
  const Bot& b = g_bots[g_bot_now];
  if (b.coil60 > 0.0f) return 600;
  return recoil + 30 + int32_t(b.level > 0 ? g_rules.charge[b.level - 1] * 60.0f : 0.0f);
}

// ---- The messages ------------------------------------------------------------------------
enum Kind : uint8_t {
  kCharging = 1,  // `owner` reached `level` (0 = stopped)
  kShot = 2,      // `owner` fired: from `a` to `b`
  kHit = 3,       // `owner`'s shot reached `who`
  kRing = 4,      // a death burst at `a`
  kCoilOn = 5,    // `owner`'s coil is on `who` (empty = off)
};
constexpr uint8_t kFlagArc = 1;    // kHit: jumped from `a` to `who`, only a stun
constexpr uint8_t kFlagBurst = 2;  // kHit: a death burst's, only a stun
struct Message {
  Kind kind = kCharging;
  int level = 0;
  uint8_t flags = 0;
  std::string owner, who;
  pl::Vec a{}, b{};
  std::string from;     // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, uint8_t(m.level), m.flags, uint8_t(m.number >> 8), uint8_t(m.number)};
  for (const pl::Vec& v : {m.a, m.b}) {
    netmsg::PutF32(out, v.x);
    netmsg::PutF32(out, v.y);
    netmsg::PutF32(out, v.z);
  }
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.who);
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  if (in.size() < 5 + 24 + 3 || in[1] > kLevels) return false;
  m->kind = Kind(in[0]);
  m->level = in[1];
  m->flags = in[2];
  m->number = uint16_t(in[3] << 8 | in[4]);
  const uint8_t* p = &in[5];
  for (pl::Vec* v : {&m->a, &m->b}) {
    *v = {netmsg::GetF32(p), netmsg::GetF32(p + 4), netmsg::GetF32(p + 8)};
    p += 12;
  }
  size_t at = 5 + 24;
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->who) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;

// A hit the game just worked out on this PC (multiplayer numbers), for this frame's tick.
struct Hit {
  int attacker = 0, victim = 0, level = 1;
};
inline std::vector<Hit> g_hits;
inline bool g_dealing = false;  // our own damage (poison, the coil's ticks): not a new hit

// ---- How it looks (each PC's own settings) ---------------------------------------------------
// Our textures, all white (tools/models/make_dart.py): a beam, a ring, a spark.
constexpr uint32_t kTexBeam = 0xD84, kTexRing = 0xD85, kTexSpark = 0xD86;
struct Look {
  int beams[kLevels] = {2, 3, 4, 5, 6};
  uint32_t colour[kLevels] = {0xFF8A1E, 0xFFE040, 0xFF3A28, 0x4080FF, 0xB058FF};
  uint32_t coil_colour = 0x9FD8FF;
  float width = 1.0f, jagged = 1.0f, time = 1.0f, glow = 1.0f;
};
inline Look g_look;

// On the held gun's model, in the mesh's units (tools/models/blender/dart_model.py): the intake,
// the middle of each copper coil, and the joint of the cell the reload brings.
constexpr pl::Vec kPort{4.4f, 16.3f, 19.0f};
constexpr float kCoilHeight = 13.7f, kCoilsAt[3] = {35.0f, 41.5f, 48.0f};
constexpr uint32_t kCellJoint = 47;
constexpr float kSparkReach = 14.0f;  // the intake sparks at a cell this near
constexpr float kCellIn60 = 45.0f;    // the flash and the glow running to the front
struct CellIn {
  bool done = false;   // this reload's cell is in
  float age60 = 1000.0f;
};
inline CellIn g_cell_in;

// The rifles in the hands of the characters in view, by chr: where each one's muzzle is.
struct SeenMuzzle {
  pl::Vec at{};
  uint32_t frame = 0;  // the level frame it was noted in
};
inline std::map<uint32_t, SeenMuzzle> g_seen_muzzles;
// The third-person mesh's muzzle (make_dart.py, TP_SCALE and TP_AT: the middle of the prongs).
inline constexpr pl::Vec kSeenMuzzle{-652.6f, -13.0f, -24.0f};

struct Shot {  // the beams of one shot, or an arc
  pl::Vec from{}, to{};
  int level = 1, beams = 1;
  float age60 = 0.0f;
  uint32_t seed = 0;
  std::string owner;  // whose gun its start stays on (an arc: nobody's)
};
struct Ring {
  pl::Vec at{};
  float age60 = 0.0f;
};
constexpr float kShot60 = 21.0f, kRing60 = 30.0f;
inline std::vector<Shot> g_shots;
inline std::vector<Ring> g_rings;
inline std::map<std::string, int> g_charging;  // who is charging, and the level, on every PC
inline float g_clock60 = 0.0f;                 // time, for what flickers

// A number from 0 to 1 that looks random: the same for the same inputs.
inline float Noise(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du;
  h = (h ^ h >> 15) * 0x2C1B3C6Du;
  h = (h ^ h >> 12) * 0x297A2D39u;
  return float((h ^ h >> 15) & 0xFFFF) / 65535.0f;
}

inline void Reset() {
  g_charge = {};
  g_stuns.clear();
  g_poisons.clear();
  g_coil = {};
  g_coils.clear();
  for (Bot& b : g_bots) b = {};
  g_seen.clear();
  g_inbox.clear();
  g_hits.clear();
  g_shots.clear();
  g_seen_muzzles.clear();
  g_rings.clear();
  g_charging.clear();
  g_static60 = 0.0f;
  g_blur = 0.0f;
  g_blur_written = 0;
}

}  // namespace pd::dart
