// Perfect Dark XBLA PC Recomp - the Cuckoo (weapon 0x43) and its Cuckoo Clock (weapon 0x45).
//
// A cuckoo lays its egg in another bird's nest and leaves that bird to raise it. The Cuckoo is
// an egg launcher, and its egg is a clock bomb:
//   - Primary, "Egg": an aimed, sticky egg. An egg that sticks in a player "cuckoos" them. One
//     that lands on a wall or a floor stays there as a NEST for a while (pd_cuckoo_nest_life);
//     the first other player who comes near it is cuckooed by the egg's owner.
//   - Secondary, "Brood": a lobbed egg that bounces about and hatches after a moment
//     (pd_cuckoo_brood_delay). Everyone near it with a clear line to it is cuckooed, the
//     shooter too. It takes more than one egg (pd_cuckoo_brood_cost).
//   - Cuckooed: the player's hands now hold a ticking Cuckoo Clock (weapon 0x45, made from
//     the Combat Knife). They can't put it away, they run faster, and when its time is up
//     (pd_cuckoo_fuse) it strikes: a big explosion where they stand. Its kills (the carrier
//     included) go to whoever gave them the clock.
//   - Passing it on: the Clock can only punch (its "slash", with almost no damage). A punch
//     that lands gives the clock to the player it hits, with a fresh, shorter time
//     (pd_cuckoo_pass_fuse); the passer gets their own weapon back. Nobody can hand it straight
//     back to the player who just handed it to them, except the first victim, who may give it
//     back to the egg's shooter (revenge; pd_cuckoo_revenge).
//   - A carrier who dies before the time is up (shot, fallen) blows up at once, with the same
//     credit.
//
// Why someone would rather cuckoo than kill: one egg takes the victim's gun away at once and
// turns them into a bomb that must run at someone ELSE; the strike is usually several kills,
// all credited to the shooter (or to whoever passed it last).
//
// How it works online (who decides what):
//   - Eggs are thrown weapon objects (as the Swap Mine's mines, pd_swap.h): every PC makes its
//     own copy of each, at the same address, with the same sync id, and a landed egg lies on
//     the same spot on every PC. So each PC decides about ITS OWN player only (and the host
//     about the simulants), from its own copies: an egg stuck in its player, its player near a
//     nest, its player in a Brood's radius. Nothing has to be sent for that.
//   - A used egg is removed on every PC with a harmless explosion (type 15: no damage) whose
//     message carries the egg's sync id: each PC deletes its copy (explosion_create). A Brood
//     egg is not: each PC hatches its own copy, then deletes it.
//   - The carry belongs to the carrier's own PC: it gives its player the Clock, keeps it in
//     the hands, counts the time and makes the explosion (sent to every PC by the game). The
//     game hurts players with an explosion only on the PC whose player owns it, so the
//     carrier owns it; for 1.5 s the hits it sends are relabelled as the giver's (hook at
//     0x8212A598), and the carrier dies with the giver as the shooter: the kills are the
//     giver's.
//   - The pass is a real punch. The puncher's PC sees its own punch land (chr_damage, attacker
//     = its player, the Clock's gset): it is free. The victim's PC hears the hit (melee hits
//     reach the victim's PC: research T2): a hit from someone holding the Clock gives it the
//     clock. The no-pass-back rule is checked on both sides with facts both PCs have.
//   - Everyone sees who carries a clock: the weapon held is sent with each player's state,
//     so every PC draws a brass dial marker over each carrier from that.
//
// Player numbers: each PC numbers the players itself, its own player first (0); simulants are
// 8 and up (pd_chr.h). Every number in this file is this PC's numbering.
//
// Header-only, C++17. The game glue (hooks, the carry, the eggs) is in main.cpp ("The
// Cuckoo") and perfect_dark_hooks.cpp; the hook sites in perfect_dark_config.toml, "The Cuckoo".
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "pd_chr.h"
#include "pd_player.h"

namespace pd::cuckoo {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x43;      // the Cuckoo (the Research Tape's number, solo only)
constexpr uint8_t kClock = 0x45;       // the Cuckoo Clock (a key card's number, solo only)
constexpr uint8_t kDevastator = 0x17;  // the Cuckoo's base: its look, animations and ammo
constexpr uint8_t kKnife = 0x1A;       // the Clock's base: its slash
constexpr uint8_t kRemoteMine = 0x22;  // whose throw the eggs are copies of

// Player fields (XBLA).
constexpr uint32_t kPlayerIsDead = 224;   // s32 isdead
constexpr uint32_t kPlayerWeapon = 5544;  // s8 the weapon held
constexpr uint32_t kPlayerSwitchTo = 5546;  // s8 the weapon being switched to
constexpr uint32_t kPlayerVisionMode = 16;  // u16 visionmode (3 = one frame of static)
constexpr uint32_t kGVarsMpRunning = pl::kGVars + 1336;  // s32 g_Vars.normmplayerisrunning
constexpr uint32_t kGVarsCurrentPlayer = pl::kGVars + 1188;
constexpr uint32_t kClockFreal = pl::kGVars + 76;  // f32 lvupdate60freal: 60ths of a second this frame

// Object and prop fields (N64 layout; as pd_swap.h).
constexpr uint32_t kObjType = 3;   // u8 (OBJTYPE_WEAPON = 8)
constexpr uint8_t kObjTypeWeapon = 8;
constexpr uint32_t kObjFlags = 8;  // u32 obj->flags
constexpr uint32_t kObjFlagUncollectable = 0x00100000;  // OBJFLAG_UNCOLLECTABLE
constexpr uint32_t kObjProp = 20;
constexpr uint32_t kObjHidden = 64;     // owner in bits 28-31; 4 = deleting
constexpr uint32_t kObjWeaponNum = 92;
constexpr uint32_t kObjGunFunc = 95;   // u8 the function that threw it (the gset's)
constexpr uint32_t kHiddenDeleting = 4;
constexpr uint32_t kPropObj = 4;
constexpr uint32_t kPropParent = 24;
constexpr uint32_t kPropSyncId = 44;    // s32, -1 = none
constexpr uint32_t kPropRooms = 58;     // s16 rooms[], ending in -1
constexpr uint8_t kPropTypeChr = 3;
constexpr uint8_t kPropTypePlayer = 6;
constexpr uint32_t kPropChr = 4;        // a player's or simulant's prop: its chr

// ---- Rules (the host's online) ----------------------------------------------------------

struct Rules {
  float fuse = 12.0f;         // seconds an egg gives its victim
  float pass_fuse = 7.0f;     // seconds a pass gives the one who gets it
  int32_t speed = 130;        // % of normal movement while carrying (100-200)
  uint32_t blast = 12;        // the strike's explosion type (12 = big; 13 = rocket, bigger)
  int32_t punch_range = 110;  // units the Clock's punch reaches (the knife's slash: 70)
  int32_t nest_radius = 110;  // units from a nest that set it off
  float nest_life = 20.0f;    // seconds a nest stays
  int32_t max_nests = 3;      // nests a player can have at once (the oldest goes)
  int32_t brood_radius = 260; // units around a hatching Brood egg
  float brood_delay = 1.5f;   // seconds from the throw to the hatch
  int32_t brood_cost = 2;     // eggs a Brood takes
  bool revenge = true;        // the first victim may pass it back to the egg's shooter
  int32_t pickup_eggs = 4;    // eggs from picking the Cuckoo up (a clip)
};
inline Rules g_rules;

inline bool operator!=(const Rules& a, const Rules& b) {
  return a.fuse != b.fuse || a.pass_fuse != b.pass_fuse || a.speed != b.speed || a.blast != b.blast ||
         a.punch_range != b.punch_range || a.nest_radius != b.nest_radius || a.nest_life != b.nest_life ||
         a.max_nests != b.max_nests || a.brood_radius != b.brood_radius || a.brood_delay != b.brood_delay ||
         a.brood_cost != b.brood_cost || a.revenge != b.revenge || a.pickup_eggs != b.pickup_eggs;
}

// The host blob (as the other custom weapons'): [version], then u16s (big-endian), in the
// order of Rules; seconds x10.
constexpr uint32_t kBlobKey = 0x4355434B;  // "CUCK"
constexpr uint8_t kBlobVersion = 1;
constexpr int kBlobValues = 13;

inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const int32_t values[kBlobValues] = {int32_t(r.fuse * 10.0f + 0.5f),
                                       int32_t(r.pass_fuse * 10.0f + 0.5f),
                                       r.speed,
                                       int32_t(r.blast),
                                       r.punch_range,
                                       r.nest_radius,
                                       int32_t(r.nest_life * 10.0f + 0.5f),
                                       r.max_nests,
                                       r.brood_radius,
                                       int32_t(r.brood_delay * 10.0f + 0.5f),
                                       r.brood_cost,
                                       r.revenge ? 1 : 0,
                                       r.pickup_eggs};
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
  r->fuse = float(at(0)) / 10.0f;
  r->pass_fuse = float(at(1)) / 10.0f;
  r->speed = at(2);
  r->blast = uint32_t(at(3));
  r->punch_range = at(4);
  r->nest_radius = at(5);
  r->nest_life = float(at(6)) / 10.0f;
  r->max_nests = at(7);
  r->brood_radius = at(8);
  r->brood_delay = float(at(9)) / 10.0f;
  r->brood_cost = at(10);
  r->revenge = at(11) != 0;
  r->pickup_eggs = at(12);
  return true;
}

// ---- Its functions --------------------------------------------------------------------------
//
// The Cuckoo is a Devastator underneath (its model, its hand position, its animations and its
// ammo: Devastator grenades are its eggs), with two throws of its own instead of the
// Devastator's shots: copies of the remote mine's throw (funcdef_throw), which aims at the
// crosshair (FUNCFLAG_CALCULATETRAJECTORY). A gun with a throw is nothing new for the game: the
// Laptop Gun's sentry is one. The throw waits for the fire animation's attack frame, so each
// copy plays the Devastator's own shot animation.
//   Egg: sticks to whatever it hits first (FUNCFLAG_STICKTOWALL, the Swap Mine's way).
//   Brood: doesn't stick; it is thrown as a grenade is (no aim at the crosshair), bounces and
//   comes to rest.
// The Clock is a Combat Knife underneath (its slash is a melee hit, which reaches the victim's
// PC), with both functions the same copy of the slash: almost no damage, a longer reach, and no
// ammo, so it can never run out and be put away.
constexpr uint16_t kTextEgg = 0x4C8E;    // L_GUN_142 "Identify Targets" (solo only)
constexpr uint16_t kTextBrood = 0x4C8F;  // L_GUN_143 "Wear Disguise" (solo only)
constexpr uint16_t kTextPass = 0x4C90;   // L_GUN_144 "Place Explosives" (solo only)
inline const char* const kEggName = "Egg";
inline const char* const kBroodName = "Brood";
inline const char* const kPassName = "Pass It On";

constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kDefAmmo = 0x1C;       // weapondef ammos[0], ammos[1]
constexpr uint32_t kFuncCopySize = 0x70;
constexpr uint32_t kFuncType = 0x00;      // s32 (low byte: INVENTORYFUNCTYPE_*)
constexpr uint32_t kFuncName = 0x04;      // u16 text id
constexpr uint32_t kFuncAmmoIndex = 0x07; // s8: -1 = no ammo
constexpr uint32_t kFuncNoise = 0x08;     // noisesettings*
constexpr uint32_t kFuncFireAnim = 0x0C;  // guncmd* fire animation
constexpr uint32_t kFuncFlags = 0x10;     // u32
constexpr uint32_t kThrowModel = 0x14;    // s32 funcdef_throw.projectilemodelnum
constexpr uint32_t kThrowActivate = 0x18; // s16 activatetime60
constexpr uint32_t kThrowRecovery = 0x1C; // s32 recoverytime60
constexpr uint32_t kMeleeDamage = 0x14;   // f32 funcdef_melee.damage
constexpr uint32_t kMeleeRange = 0x18;    // f32 funcdef_melee.range
constexpr uint32_t kFlagStickToWall = 0x100;
constexpr uint32_t kFlagCalcTrajectory = 0x00800000;
constexpr uint32_t kFlagNoMuzzleFlash = 0x2000;
constexpr uint32_t kFlagNoAutoAim = 0x40;
constexpr float kPassDamage = 0.02f;      // the punch's damage (a knife slash's is 2)

// The functions the Cuckoo and the Clock got (guest addresses; 0 = not made).
inline uint32_t g_func_egg = 0;
inline uint32_t g_func_brood = 0;
inline uint32_t g_func_pass = 0;

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t devastator = pl::LoadU32(base, weapons_table + kDevastator * 4);
  const uint32_t mine = pl::LoadU32(base, weapons_table + kRemoteMine * 4);
  const uint32_t mine_throw = mine ? pl::LoadU32(base, mine + kDefPrimary) : 0;
  const uint32_t shot = devastator ? pl::LoadU32(base, devastator + kDefPrimary) : 0;
  if (def && mine_throw && shot) {
    const auto make = [&](uint16_t text, bool sticky, int32_t recovery60) {
      const uint32_t f = alloc(kFuncCopySize);
      if (!f) return 0u;
      std::memcpy(base + f, base + mine_throw, kFuncCopySize);
      base[f + kFuncName] = uint8_t(text >> 8);
      base[f + kFuncName + 1] = uint8_t(text);
      base[f + kFuncAmmoIndex] = 0;  // the Devastator's grenades (ammos[0])
      pl::StoreU32(base, f + kFuncNoise, pl::LoadU32(base, shot + kFuncNoise));
      pl::StoreU32(base, f + kFuncFireAnim, pl::LoadU32(base, shot + kFuncFireAnim));
      uint32_t flags = kFlagNoAutoAim | kFlagNoMuzzleFlash;
      if (sticky) flags |= kFlagStickToWall | kFlagCalcTrajectory;
      pl::StoreU32(base, f + kFuncFlags, flags);
      pl::StoreS16(base, f + kThrowActivate, -1);  // no timer: the mod times the eggs itself
      pl::StoreU32(base, f + kThrowRecovery, uint32_t(recovery60));
      return f;
    };
    g_func_egg = make(kTextEgg, true, 24);
    g_func_brood = make(kTextBrood, false, 40);
    if (g_func_egg) pl::StoreU32(base, def + kDefPrimary, g_func_egg);
    if (g_func_brood) pl::StoreU32(base, def + kDefSecondary, g_func_brood);
  }
  // The Clock: both functions one copy of the knife's slash.
  const uint32_t clock = pl::LoadU32(base, weapons_table + kClock * 4);
  const uint32_t slash = clock ? pl::LoadU32(base, clock + kDefPrimary) : 0;
  if (!clock || !slash) return;
  g_func_pass = alloc(kFuncCopySize);
  if (!g_func_pass) return;
  std::memcpy(base + g_func_pass, base + slash, kFuncCopySize);
  base[g_func_pass + kFuncName] = uint8_t(kTextPass >> 8);
  base[g_func_pass + kFuncName + 1] = uint8_t(kTextPass);
  base[g_func_pass + kFuncAmmoIndex] = 0xFF;  // -1: no ammo
  pl::StoreF32(base, g_func_pass + kMeleeDamage, kPassDamage);
  pl::StoreU32(base, clock + kDefPrimary, g_func_pass);
  pl::StoreU32(base, clock + kDefSecondary, g_func_pass);
  pl::StoreU32(base, clock + kDefAmmo, 0);      // no ammo at all (the knife's throwing knives)
  pl::StoreU32(base, clock + kDefAmmo + 4, 0);
}

// The eggs' own model (tools/models/make_cuckoo.py, in the override folder): model number
// kEggModel, a solo-only object of a gun's scale, now loads the egg's file; both throws make
// their eggs with it. Without the files (pd_file_override off), the eggs keep the remote
// mine's model.
constexpr uint32_t kEggModel = 0x1A6;
constexpr uint16_t kEggFile = 0x293, kEggMesh = 0x294;
constexpr uint32_t kMineModel = 0x115;    // the remote mine's thrown/pickup model
constexpr uint32_t kModelStates = 0x825F42E8;  // 8 bytes a model: u32 loaded, u16 file id, u16 scale

inline bool InstallEggModel(uint8_t* base, bool have_files) {
  if (!have_files || !g_func_egg || !g_func_brood) return false;
  pl::StoreS16(base, kModelStates + kEggModel * 8 + 4, int16_t(kEggFile));
  pl::StoreS16(base, kModelStates + kEggModel * 8 + 6, pl::LoadS16(base, kModelStates + kMineModel * 8 + 6));
  pl::StoreU32(base, g_func_egg + kThrowModel, kEggModel);
  pl::StoreU32(base, g_func_brood + kThrowModel, kEggModel);
  return true;
}

// The Clock's reach follows the rules (written each frame).
inline void ApplyRules(uint8_t* base) {
  if (g_func_pass) pl::StoreF32(base, g_func_pass + kMeleeRange, float(std::clamp(g_rules.punch_range, 30, 400)));
}

// ---- The eggs --------------------------------------------------------------------------------

enum class EggKind : uint8_t { kEgg, kBrood };

// An egg (every PC keeps every player's, in throw order).
struct Egg {
  uint32_t obj = 0;
  uint32_t prop = 0;
  int owner = -1;        // this PC's numbering (players 0-7; simulants 8 and up)
  EggKind kind = EggKind::kEgg;
  uint32_t frame = 0;    // level frame it was made on this PC
  float age60 = 0.0f;    // 60ths of a second since then
  pl::Vec last_at{};
  int still_frames = 0;  // frames it hasn't moved (landed: kStillFrames)
  uint32_t stuck_in = 0; // the player's prop it was last seen stuck in (0 = none)
  bool popped = false;   // used here (its copy deleted; the list lets it go when it is gone)
};
constexpr int kStillFrames = 6;
inline std::vector<Egg> g_eggs;

// The function (0 = Egg, 1 = Brood) of the next object the thrown-projectile maker makes (its
// entry hook reads the gset; -1 = not the Cuckoo).
inline int g_making_function = -1;

inline Egg* FindEgg(uint32_t obj) {
  for (Egg& e : g_eggs) {
    if (e.obj == obj) return &e;
  }
  return nullptr;
}

// True while egg `e` still exists: its object still has its prop, is still a Cuckoo egg, is
// not being deleted and was not freed (a freed object's prop goes back to 0 or another one).
inline bool EggLive(const uint8_t* base, const Egg& e) {
  if (!e.obj || !e.prop) return false;
  if (pl::LoadU32(base, e.obj + kObjProp) != e.prop || pl::LoadU32(base, e.prop + kPropObj) != e.obj) return false;
  if (base[e.obj + kObjWeaponNum] != kWeapon) return false;
  if ((pl::LoadU32(base, e.obj + kObjFlags) & kObjFlagUncollectable) == 0) return false;  // a dropped Cuckoo there now
  return (pl::LoadU32(base, e.obj + kObjHidden) & kHiddenDeleting) == 0;
}

// The prop egg `e` is stuck in (a player's or a simulant's), or 0.
inline uint32_t StuckIn(const uint8_t* base, const Egg& e) {
  const uint32_t parent = pl::LoadU32(base, e.prop + kPropParent);
  if (!parent) return 0;
  const uint8_t type = base[parent];
  return type == kPropTypeChr || type == kPropTypePlayer ? parent : 0;
}

// A nest: an Egg (not a Brood) that has come to rest on something that isn't a player.
inline bool IsNest(const uint8_t* base, const Egg& e) {
  return e.kind == EggKind::kEgg && e.still_frames >= kStillFrames && !StuckIn(base, e);
}

inline void DeleteEggCopy(uint8_t* base, const Egg& e) {
  if (!EggLive(base, e)) return;
  pl::StoreU32(base, e.obj + kObjHidden, pl::LoadU32(base, e.obj + kObjHidden) | kHiddenDeleting);
}

// The colour laid over eggs (objects, pickups): a warm cream, a little pulsing.
constexpr uint32_t kEggTint = 0xFFE8B0;

// ---- Who holds what ---------------------------------------------------------------------------

inline bool PlayerHolds(const uint8_t* base, int n, uint8_t weapon) {
  if (n < 0 || n > 7) return false;
  const uint32_t player = pl::Player(base, n);
  return player && base[player + kPlayerWeapon] == weapon;
}
inline bool BotHolds(const uint8_t* base, int n, uint8_t weapon) {
  if (n < 8 || n > 15) return false;
  const uint32_t aibot = pd::chr::AibotOf(base, pd::chr::ChrOfMpNumber(base, n));
  return aibot && pl::LoadU32(base, aibot + pd::chr::kAibotWeapon) == weapon;
}
inline bool Holds(const uint8_t* base, int n, uint8_t weapon) {
  return n < 8 ? PlayerHolds(base, n, weapon) : BotHolds(base, n, weapon);
}

// When each player (0-7) and simulant (8-15) was last seen holding the Clock (level frame + 1;
// 0 = not lately): a punch's hit may arrive just after the puncher put the Clock away.
inline uint32_t g_clock_seen[16] = {};
constexpr uint32_t kClockGraceFrames = 60;  // 1 s
inline bool HeldClockRecently(const uint8_t* base, int n, uint32_t frame) {
  if (n < 0 || n > 15) return false;
  if (Holds(base, n, kClock)) return true;
  return g_clock_seen[n] != 0 && frame + 1 - g_clock_seen[n] <= kClockGraceFrames;
}

// ---- The carry (this PC's player; on the host, simulants too) --------------------------------

// What this PC's player last gave each one (0-15), so a pass straight back can be refused on
// both sides: kNone, kByEgg (they were cuckooed by our egg: revenge may come back), kByPunch.
enum class Gave : uint8_t { kNone, kByEgg, kByPunch };
inline Gave g_gave[16] = {};
inline uint32_t g_gave_frame[16] = {};  // level frame + 1 it was given (it is forgotten a while after)
constexpr uint32_t kGaveFrames = 180;   // 3 s: a pass takes a moment to show on the receiver

// True while the mod's own chr_damage call (the strike's kill) runs: not a punch.
inline bool g_striking = false;

// The strike's credit. Online an explosion hurts players only on the PC whose player owns it
// (cuckoo-pass: one owned by the giver, made on the carrier's PC, hurt nobody), so the strike
// is the carrier's own explosion; for a moment after it, the hits this PC sends with its
// player as the attacker (the explosion's: the carrier is dead by then) name the giver
// instead, so the kills are theirs (main.cpp PdCuckooHitSend).
inline int g_strike_credit = -1;
inline float g_strike_left60 = 0.0f;
constexpr float kStrikeCredit60 = 90.0f;  // 1.5 s

struct Carry {
  bool on = false;
  int giver = -1;            // who gave it (the credit)
  bool by_egg = true;        // got it from an egg (else from a punch)
  float left60 = 0.0f;       // time left, 60ths of a second
  int8_t prev_weapon = 0;    // the weapon held before (given back after a pass)
  uint32_t frames = 0;       // frames since it started
};

// A start waiting for the player tick (the game's give/equip calls run there).
struct Start {
  bool due = false;
  int giver = -1;
  bool by_egg = true;
  float fuse = 0.0f;  // seconds
  const char* why = "";
};

// This PC's player.
inline Carry g_carry;
inline Start g_start;
inline int g_pass_to = -1;            // a punch of ours landed on this one: free next tick
inline bool g_remove_clock = false;   // the Clock is still in the inventory, to take out
inline int8_t g_give_back = 0;        // the weapon to switch back to after a pass (0 = none)

// The move clock factor while carrying (main.cpp PdSlowMoveClock scales by it).
inline float g_speed_factor = 1.0f;

// ---- Simulants (the host's) ---------------------------------------------------------------------
//
// The host looks after the simulants as each PC looks after its player: the eggs that hit
// them, their carry, their punches. A carrying simulant holds the Clock as if unarmed
// (pd_custom_weapons.h BotAs), so it runs at its target and punches; its weapon choice
// (botinv_tick) is skipped meanwhile, so it keeps the Clock.
struct BotCarry {
  Carry carry;
  Start start;
  int pass_to = -1;          // its punch landed on this one: passed next tick
  int gave_to = -1;          // who it last gave the clock to (no straight pass-back)
  bool gave_by_punch = false;
  uint32_t gave_frame = 0;   // level frame + 1
  bool remove = false;       // the Clock still in its inventory, to take out
  int strike_credit = -1;    // its strike's hits go as this one's (as g_strike_credit)
  float strike_left60 = 0.0f;
};
inline BotCarry g_bots[8];

// Whether simulant `bot` (0-7) takes the clock from a punch by `attacker`.
inline bool BotPassAllowed(const BotCarry& b, int attacker, uint32_t frame) {
  if (attacker != b.gave_to || frame + 1 - b.gave_frame > kGaveFrames * 4) return true;
  if (b.gave_by_punch) return false;
  return g_rules.revenge;
}

// Whether this PC's player may take the clock from a punch by someone it gave the clock to
// itself (`gave` = g_gave[that one]): not straight back after a pass; after an egg only with
// pd_cuckoo_revenge.
inline bool PassAllowed(Gave gave) {
  if (gave == Gave::kByPunch) return false;
  if (gave == Gave::kByEgg && !g_rules.revenge) return false;
  return true;
}

// The same rule on the puncher's side: this PC's player (carrying) may pass the clock to
// `victim` unless `victim` gave it to them, except an egg's victim passing back (revenge).
inline bool PassAllowedTo(int victim, const Carry& c) {
  if (victim != c.giver) return true;
  return c.by_egg && g_rules.revenge;
}

// How far `at` is from a standing player whose prop is at `eye` (a player's prop sits at eye
// height: its body runs from about 170 below to just above).
inline float DistanceToBody(const pl::Vec& at, const pl::Vec& eye) {
  const float y = std::clamp(at.y, eye.y - 170.0f, eye.y + 10.0f);
  const float dx = at.x - eye.x, dy = at.y - y, dz = at.z - eye.z;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// ---- The HUD (drawn on the UI thread: perfect_dark_app.h DrawCuckoo) --------------------------

inline std::atomic<float> g_hud_fuse{0.0f};      // this PC's player's time left (0 = not carrying)
inline std::atomic<float> g_hud_fuse_full{1.0f}; // the time it started with
inline std::atomic<float> g_hud_note{0.0f};      // seconds left to show the note below
inline float g_hud_note_left60 = 0.0f;           // game thread
struct CarrierMark {
  float x = 0, y = 0, metres = 0;  // as pd::cham::Marker
  bool behind = false;
  float seen = 0.0f;  // seconds this PC has seen them carrying
};
inline std::mutex g_hud_mutex;
inline std::string g_hud_note_text;              // under g_hud_mutex ("CUCKOOED by X", "PASSED to X")
inline std::string g_hud_giver;                  // under g_hud_mutex: who gave this PC's player the clock
inline std::vector<CarrierMark> g_hud_marks;     // under g_hud_mutex: other carriers on screen
inline float g_carrier_seen60[16] = {};          // game thread: how long each one has carried (this PC's view)

inline void Note(const std::string& text, float seconds = 2.5f) {
  g_hud_note_left60 = seconds * 60.0f;
  std::lock_guard<std::mutex> lock(g_hud_mutex);
  g_hud_note_text = text;
}

// Forgets everything (no match, or a new stage).
inline void Reset() {
  g_eggs.clear();
  g_making_function = -1;
  std::fill(std::begin(g_clock_seen), std::end(g_clock_seen), 0u);
  std::fill(std::begin(g_gave), std::end(g_gave), Gave::kNone);
  std::fill(std::begin(g_gave_frame), std::end(g_gave_frame), 0u);
  std::fill(std::begin(g_carrier_seen60), std::end(g_carrier_seen60), 0.0f);
  g_carry = {};
  g_start = {};
  for (BotCarry& b : g_bots) b = {};
  g_strike_credit = -1;
  g_strike_left60 = 0.0f;
  g_pass_to = -1;
  g_remove_clock = false;
  g_give_back = 0;
  g_speed_factor = 1.0f;
  g_hud_fuse = 0.0f;
  g_hud_note = 0.0f;
  g_hud_note_left60 = 0.0f;
  std::lock_guard<std::mutex> lock(g_hud_mutex);
  g_hud_note_text.clear();
  g_hud_giver.clear();
  g_hud_marks.clear();
}

}  // namespace pd::cuckoo
