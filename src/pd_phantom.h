// Perfect Dark XBLA PC Recomp - the Phantom (weapon 0x43) and its Wraith Hands (weapon 0x45).
//
// The Phantom fires a slow orb. Whoever it hits becomes THE GHOST (one at a time in a match):
//   - The ghost's hands hold the Wraith Hands (weapon 0x45, made from the Combat Knife): it
//     can't put them away and can only punch, but its punches are strong and each one that
//     lands sets off a small coloured blast at the victim (pd_phantom_punch_blast).
//   - The ghost moves faster, gets a full shield, takes no harm from explosions, is partly
//     see-through (a cloak that never drops), is always on the radar, and walks through doors,
//     windows and objects (only the level's walls stop it: main.cpp PdPhantomWalkTypes). Its
//     function button is a PHASE STEP: a jump a little way straight ahead, through whatever is
//     there, onto the floor on the far side (main.cpp PdPhantomStep).
//   - It has a clock (pd_phantom_time). Each kill it makes is a SOUL (and adds a little time).
//     With enough souls (pd_phantom_souls) it is cured: its weapons come back, and the player
//     who gave the last soul comes back from the dead as the next ghost. If the clock runs
//     out first, the ghost dies, and the kill goes to whoever made it a ghost (the "applier").
//   - Exorcise (the Phantom's secondary): a shot that only harms the ghost, and kills it at once.
//
// Why someone would make a ghost instead of killing: the ghost hunts the others (its kills
// are its own, but it must make them quickly), and when the clock runs out its death is the
// applier's kill; when it is cured, the next ghost owes its curse to the last ghost.
//
// How it works online (who decides what):
//   - Who the ghost is: every PC sees it, because the weapon each player holds is sent to
//     every PC: whoever holds the Wraith Hands is the ghost. A PC only lets its own player
//     become the ghost when nobody holds them.
//   - Orbs are thrown weapon objects (as the Swap Mine's mines and the Cuckoo's eggs): every
//     PC has its own copy at the same place with the same sync id, so each PC sees an orb
//     stuck in its own player (and the host in a simulant) and decides about that one only.
//   - The ghost's own PC runs its clock, its cure, its death at the end of the clock (credited
//     to the applier) and its punches' blasts (it owns them, so they hurt the others).
//   - The damage rules (no harm from explosions, Exorcise) are applied by whichever PC works
//     out the damage; every PC knows who the ghost is, so they agree.
//   - Souls: every PC hears of every death (mpstats_record_death runs on each PC), so each one
//     counts the ghost's kills the same way: the ghost's PC knows when it is cured, and the
//     last victim's PC knows its player is the next ghost.
//
// Player numbers: each PC numbers the players itself, its own player first (0); simulants are
// 8 and up (pd_chr.h). Every number in this file is this PC's numbering.
//
// Header-only, C++17. The game glue is in main.cpp ("The Phantom") and perfect_dark_hooks.cpp;
// the hook sites in perfect_dark_config.toml, "The Phantom".
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "pd_chr.h"
#include "pd_player.h"

namespace pd::phantom {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x43;      // the Phantom (the Research Tape's number, solo only)
constexpr uint8_t kHands = 0x45;       // the Wraith Hands (a key card's number, solo only)
constexpr uint8_t kRocketLauncher = 0x18;  // the Phantom's base: its look, animations and ammo
constexpr uint8_t kKnife = 0x1A;       // the Hands' base: its slash
constexpr uint8_t kRemoteMine = 0x22;  // whose throw the orbs are copies of
constexpr uint8_t kFalcon = 0x02;      // whose shot Exorcise is a copy of

// Player fields (XBLA).
constexpr uint32_t kPlayerIsDead = 224;     // s32 isdead
constexpr uint32_t kPlayerWeapon = 5544;    // s8 the weapon held
constexpr uint32_t kPlayerSwitchTo = 5546;  // s8 the weapon being switched to
constexpr uint32_t kGVarsMpRunning = pl::kGVars + 1336;
constexpr uint32_t kGVarsCurrentPlayer = pl::kGVars + 1188;
constexpr uint32_t kClockFreal = pl::kGVars + 76;  // f32: 60ths of a second this frame

// Object and prop fields (N64 layout; as pd_swap.h).
constexpr uint32_t kObjType = 3;
constexpr uint8_t kObjTypeWeapon = 8;
constexpr uint32_t kObjFlags = 8;
constexpr uint32_t kObjFlagUncollectable = 0x00100000;
constexpr uint32_t kObjProp = 20;
constexpr uint32_t kObjHidden = 64;  // owner in bits 28-31; 4 = deleting
constexpr uint32_t kObjWeaponNum = 92;
constexpr uint32_t kObjGunFunc = 95;
constexpr uint32_t kHiddenDeleting = 4;
constexpr uint32_t kPropObj = 4;
constexpr uint32_t kPropParent = 24;
constexpr uint32_t kPropSyncId = 44;
constexpr uint32_t kPropRooms = 58;
constexpr uint8_t kPropTypeChr = 3;
constexpr uint8_t kPropTypePlayer = 6;
constexpr uint32_t kChrShield = 0x180;  // f32 chr->cshield

// ---- Rules (the host's online) -------------------------------------------------------------

struct Rules {
  float time = 60.0f;          // seconds a ghost has to gather its souls
  int32_t souls = 2;           // souls (kills) that cure it
  float soul_time = 10.0f;     // seconds each soul adds to its clock
  int32_t speed = 130;         // % of normal movement (100-200)
  float punch_damage = 3.0f;   // a punch's damage (full health is 8; a knife slash is 2)
  int32_t punch_range = 90;    // units a punch reaches (the knife's slash: 70)
  uint32_t punch_blast = 22;   // the blast a landed punch sets off (22 = the Phoenix's; 0 = none)
  int32_t cloak = 60;          // how see-through the ghost is, % (0 = not at all)
  float shield = 8.0f;         // the shield it gets (8 = full)
  int32_t pickup_orbs = 1;     // orbs from picking the Phantom up
  bool applier_kills = true;   // each soul also gives the applier a kill
  bool pass_doors = true;      // the ghost walks through doors, windows and objects
  int32_t step = 200;          // how far the phase step goes, units (0 = no phase step)
  bool wall_sight = true;      // the ghost sees the others through walls
  int32_t orb_speed = 700;     // how fast an orb flies, units a second (straight: no gravity)
  float step_cooldown = 4.0f;  // seconds between phase steps
  uint32_t view = 2;           // how the ghost sees: 0 off, 1 slayer, 2 xray ("The ghost's view")
};
inline Rules g_rules;

inline bool operator==(const Rules& a, const Rules& b) {
  return a.time == b.time && a.souls == b.souls && a.soul_time == b.soul_time && a.speed == b.speed &&
         a.punch_damage == b.punch_damage && a.punch_range == b.punch_range && a.punch_blast == b.punch_blast &&
         a.cloak == b.cloak && a.shield == b.shield && a.pickup_orbs == b.pickup_orbs &&
         a.applier_kills == b.applier_kills && a.pass_doors == b.pass_doors && a.step == b.step &&
         a.wall_sight == b.wall_sight && a.orb_speed == b.orb_speed && a.step_cooldown == b.step_cooldown &&
         a.view == b.view;
}
inline bool operator!=(const Rules& a, const Rules& b) { return !(a == b); }

// The host blob: [version], then u16s (big-endian) in the order of Rules; seconds, damage and
// shield x10.
constexpr uint32_t kBlobKey = 0x50484E54;  // "PHNT"
// 2: orb_speed; 3: pass_doors, step, step_cooldown (no wall phasing); 4: view (the host's since 2026-12-22)
constexpr uint8_t kBlobVersion = 4;
constexpr int kBlobValues = 17;

inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const auto x10 = [](float v) { return int32_t(v * 10.0f + 0.5f); };
  const int32_t values[kBlobValues] = {x10(r.time),        r.souls,       x10(r.soul_time),
                                       r.speed,            x10(r.punch_damage), r.punch_range,
                                       int32_t(r.punch_blast), r.cloak,   x10(r.shield),
                                       r.pickup_orbs,      r.applier_kills ? 1 : 0, r.pass_doors ? 1 : 0,
                                       r.step,             r.wall_sight ? 1 : 0,
                                       r.orb_speed,        x10(r.step_cooldown),
                                       int32_t(r.view)};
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
  r->time = float(at(0)) / 10.0f;
  r->souls = at(1);
  r->soul_time = float(at(2)) / 10.0f;
  r->speed = at(3);
  r->punch_damage = float(at(4)) / 10.0f;
  r->punch_range = at(5);
  r->punch_blast = uint32_t(at(6));
  r->cloak = at(7);
  r->shield = float(at(8)) / 10.0f;
  r->pickup_orbs = at(9);
  r->applier_kills = at(10) != 0;
  r->pass_doors = at(11) != 0;
  r->step = at(12);
  r->wall_sight = at(13) != 0;
  r->orb_speed = at(14);
  r->step_cooldown = float(at(15)) / 10.0f;
  r->view = uint32_t(std::min(at(16), 2));
  return true;
}

// ---- Its functions -----------------------------------------------------------------------------
//
// The Phantom is a Rocket Launcher underneath (its model, hand position, animations and ammo:
// one rocket is one orb, a clip of one), with functions of its own:
//   Haunt (primary): a copy of the remote mine's throw (funcdef_throw), sticky
//   (FUNCFLAG_STICKTOWALL): an orb that hits a player sticks in them, which is how each PC
//   sees the hit. One that sticks anywhere else fizzles. No auto-aim. It flies as a slow ray
//   (see "The ray" below): straight along the aim, at the rules' orb speed.
//   Exorcise (secondary): a copy of the Falcon's shot (a bullet: the hit is worked out on the
//   shooter's PC), with the Rocket Launcher's fire animation. It does no damage to anyone but the
//   ghost, and kills the ghost (main.cpp PdPhantomDamage).
// The Wraith Hands are a Combat Knife underneath (a melee hit reaches the victim's PC), with
// both functions one copy of the slash: the rules' damage and reach, and no ammo, so they can
// never run out and be put away.
constexpr uint16_t kTextHaunt = 0x4C8E;     // L_GUN_142 "Identify Targets" (solo only)
constexpr uint16_t kTextExorcise = 0x4C8F;  // L_GUN_143 "Wear Disguise" (solo only)
constexpr uint16_t kTextPunch = 0x4C90;     // L_GUN_144 "Place Explosives" (solo only)
inline const char* const kHauntName = "Haunt";
inline const char* const kExorciseName = "Exorcise";
inline const char* const kPunchName = "Wraith Strike";

constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kDefAmmo = 0x1C;       // weapondef ammos[0], ammos[1]
constexpr uint32_t kFuncCopySize = 0x70;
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
constexpr int32_t kHauntRecovery60 = 90;  // 1.5 s between orbs

inline uint32_t g_func_haunt = 0;
inline uint32_t g_func_exorcise = 0;
inline uint32_t g_func_punch = 0;

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t launcher = pl::LoadU32(base, weapons_table + kRocketLauncher * 4);
  const uint32_t mine = pl::LoadU32(base, weapons_table + kRemoteMine * 4);
  const uint32_t falcon = pl::LoadU32(base, weapons_table + kFalcon * 4);
  const uint32_t mine_throw = mine ? pl::LoadU32(base, mine + kDefPrimary) : 0;
  const uint32_t rocket = launcher ? pl::LoadU32(base, launcher + kDefPrimary) : 0;
  const uint32_t falcon_shot = falcon ? pl::LoadU32(base, falcon + kDefPrimary) : 0;
  const auto name = [&](uint32_t f, uint16_t text) {
    base[f + kFuncName] = uint8_t(text >> 8);
    base[f + kFuncName + 1] = uint8_t(text);
  };
  if (def && mine_throw && rocket) {
    g_func_haunt = alloc(kFuncCopySize);
    if (g_func_haunt) {
      std::memcpy(base + g_func_haunt, base + mine_throw, kFuncCopySize);
      name(g_func_haunt, kTextHaunt);
      base[g_func_haunt + kFuncAmmoIndex] = 0;  // the Rocket Launcher's rockets (ammos[0]) are the orbs
      pl::StoreU32(base, g_func_haunt + kFuncNoise, pl::LoadU32(base, rocket + kFuncNoise));
      pl::StoreU32(base, g_func_haunt + kFuncFireAnim, pl::LoadU32(base, rocket + kFuncFireAnim));
      pl::StoreU32(base, g_func_haunt + kFuncFlags,
                   kFlagNoAutoAim | kFlagNoMuzzleFlash | kFlagStickToWall);  // no lob: it flies straight
      pl::StoreS16(base, g_func_haunt + kThrowActivate, -1);  // no timer: the mod ends each orb
      pl::StoreU32(base, g_func_haunt + kThrowRecovery, uint32_t(kHauntRecovery60));
      pl::StoreU32(base, def + kDefPrimary, g_func_haunt);
    }
  }
  if (def && falcon_shot && rocket) {
    g_func_exorcise = alloc(kFuncCopySize);
    if (g_func_exorcise) {
      std::memcpy(base + g_func_exorcise, base + falcon_shot, kFuncCopySize);
      name(g_func_exorcise, kTextExorcise);
      base[g_func_exorcise + kFuncAmmoIndex] = 0;  // costs an orb
      pl::StoreU32(base, g_func_exorcise + kFuncFireAnim, pl::LoadU32(base, rocket + kFuncFireAnim));
      pl::StoreU32(base, def + kDefSecondary, g_func_exorcise);
    }
  }
  const uint32_t hands = pl::LoadU32(base, weapons_table + kHands * 4);
  const uint32_t slash = hands ? pl::LoadU32(base, hands + kDefPrimary) : 0;
  if (!hands || !slash) return;
  g_func_punch = alloc(kFuncCopySize);
  if (!g_func_punch) return;
  std::memcpy(base + g_func_punch, base + slash, kFuncCopySize);
  name(g_func_punch, kTextPunch);
  base[g_func_punch + kFuncAmmoIndex] = 0xFF;  // -1: no ammo
  pl::StoreU32(base, hands + kDefPrimary, g_func_punch);
  pl::StoreU32(base, hands + kDefSecondary, g_func_punch);
  pl::StoreU32(base, hands + kDefAmmo, 0);  // no ammo at all (the knife's throwing knives)
  pl::StoreU32(base, hands + kDefAmmo + 4, 0);
}

// The orbs' own model (tools/models/make_phantom.py, in the override folder): the Rocket
// Launcher's rocket in glowing cyan. Model number kOrbModel, a solo-only object of a gun's
// scale, loads the orb's file. Without the files the orbs keep the remote mine's model, and
// are hidden in flight (only their ray shows).
constexpr uint32_t kOrbModel = 0x1A6;
constexpr uint16_t kOrbFile = 0x293, kOrbMesh = 0x294;
constexpr uint32_t kMineModel = 0x115;
constexpr uint32_t kModelStates = 0x825F42E8;  // 8 bytes a model: u32 loaded, u16 file id, u16 scale
inline bool g_orb_model = false;               // the rocket model is in use

inline bool InstallOrbModel(uint8_t* base, bool have_files) {
  if (!have_files || !g_func_haunt) return false;
  pl::StoreS16(base, kModelStates + kOrbModel * 8 + 4, int16_t(kOrbFile));
  pl::StoreS16(base, kModelStates + kOrbModel * 8 + 6, pl::LoadS16(base, kModelStates + kMineModel * 8 + 6));
  pl::StoreU32(base, g_func_haunt + kThrowModel, kOrbModel);
  g_orb_model = true;
  return true;
}

// A rocket flies nose first. A thrown object turns each tick by its projectile's spin matrix
// (propobj.c: realrot = realrot x projectile->mtx): the orb's is made the identity (no spin),
// and its realrot (obj+0x1C, three rows: the model's x, y and z axes in the world, each as long
// as the object's scale) is set so its z axis (the rocket's nose) points along its flight.
constexpr uint32_t kObjRealRot = 0x1C;
constexpr uint32_t kProjSpinMtx = 0x20;  // Mtxf (4 x 4 floats)

inline void StopSpin(uint8_t* base, uint32_t proj) {
  for (uint32_t k = 0; k < 16; ++k) pl::StoreF32(base, proj + kProjSpinMtx + k * 4, k % 5 == 0 ? 1.0f : 0.0f);
}

inline void PointAlong(uint8_t* base, uint32_t obj, pl::Vec v) {
  const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
  if (len < 0.001f) return;
  const pl::Vec z{v.x / len, v.y / len, v.z / len};
  // x = up x z (level, to the side), y = z x x (up, as far as the flight allows).
  pl::Vec x{z.z, 0.0f, -z.x};
  const float xl = std::sqrt(x.x * x.x + x.z * x.z);
  x = xl > 0.001f ? pl::Vec{x.x / xl, 0.0f, x.z / xl} : pl::Vec{1.0f, 0.0f, 0.0f};  // straight up or down
  const pl::Vec y{z.y * x.z - z.z * x.y, z.z * x.x - z.x * x.z, z.x * x.y - z.y * x.x};
  const pl::Vec row0 = pl::LoadVec(base, obj + kObjRealRot);
  const float scale = std::sqrt(row0.x * row0.x + row0.y * row0.y + row0.z * row0.z);
  const pl::Vec rows[3] = {x, y, z};
  for (uint32_t r = 0; r < 3; ++r) {
    pl::StoreVec(base, obj + kObjRealRot + r * 12, pl::Vec{rows[r].x * scale, rows[r].y * scale, rows[r].z * scale});
  }
}

// The punch's damage and reach follow the rules (written each frame).
inline void ApplyRules(uint8_t* base) {
  if (!g_func_punch) return;
  pl::StoreF32(base, g_func_punch + kMeleeRange, float(std::clamp(g_rules.punch_range, 30, 400)));
  pl::StoreF32(base, g_func_punch + kMeleeDamage, std::clamp(g_rules.punch_damage, 0.1f, 50.0f));
}

// ---- The orbs ------------------------------------------------------------------------------------

// An orb (every PC keeps every player's, in throw order).
struct Orb {
  uint32_t obj = 0;
  uint32_t prop = 0;
  int owner = -1;        // this PC's numbering (players 0-7; simulants 8 and up)
  uint32_t frame = 0;    // level frame it was made on this PC
  float age60 = 0.0f;
  pl::Vec last_at{};
  pl::Vec start_at{};    // where it was thrown from (its ray's tail never reaches behind it)
  int still_frames = 0;  // frames it hasn't moved
  bool popped = false;   // used here (its copy deleted)
  // Its speed after the last projectile tick (main.cpp PdPhantomOrbMoved): a change means it
  // hit something (a wall or the floor turns it, or bounces it away: it has no gravity).
  pl::Vec speed{};
  bool speed_known = false;
  bool hit = false;      // it hit something: hidden and stopped, nose still along its flight
};
constexpr int kStillFrames = 6;
// A simulant throws an orb about once a second (its clip and the throw's recovery don't hold
// it back): only one of every kBotOrbEvery of its throws is kept. Every PC sees every throw
// in the same order, so every PC keeps the same ones.
constexpr int kBotOrbEvery = 5;
inline int g_bot_orbs[8] = {};
inline std::vector<Orb> g_orbs;

inline bool OrbLive(const uint8_t* base, const Orb& o) {
  if (!o.obj || !o.prop) return false;
  if (pl::LoadU32(base, o.obj + kObjProp) != o.prop || pl::LoadU32(base, o.prop + kPropObj) != o.obj) return false;
  if (base[o.obj + kObjWeaponNum] != kWeapon) return false;
  if ((pl::LoadU32(base, o.obj + kObjFlags) & kObjFlagUncollectable) == 0) return false;  // a dropped Phantom
  return (pl::LoadU32(base, o.obj + kObjHidden) & kHiddenDeleting) == 0;
}

// The player's or simulant's prop orb `o` is stuck in, or 0.
inline uint32_t StuckIn(const uint8_t* base, const Orb& o) {
  const uint32_t parent = pl::LoadU32(base, o.prop + kPropParent);
  if (!parent) return 0;
  const uint8_t type = base[parent];
  return type == kPropTypeChr || type == kPropTypePlayer ? parent : 0;
}

inline void DeleteOrbCopy(uint8_t* base, const Orb& o) {
  if (!OrbLive(base, o)) return;
  pl::StoreU32(base, o.obj + kObjHidden, pl::LoadU32(base, o.obj + kObjHidden) | kHiddenDeleting);
}

// ---- The ray ----------------------------------------------------------------------------------
//
// An orb flies as a slow ray: a straight line at the rules' orb speed, drawn as a wide cyan
// laser streak whose head is the orb (its ball hidden).
//   - The throw: bgun_create_thrown_projectile (sub_8217EEA8) works out the velocity from the
//     aim direction (gundir, at 96(r1)) into 112(r1) just before it makes the projectile
//     (0x8217F328). For a Phantom, a hook there (main.cpp PdPhantomThrowVelocity) aims the orb
//     from where it is made (the muzzle) at the crosshair's target: the first thing on the aim
//     line from the eye (a line test, kAimCdTypes), else a point kAimFar along it. Its speed is
//     the rules' orb speed (in units a 60th of a second), with no lob and none of the
//     thrower's own movement. This runs on the thrower's PC; the others make their copy from
//     its message (position and velocity), so they get the same line. A simulant's throw is
//     its own lob: it keeps it.
//   - In flight: the projectile is POWERED (no gravity: propobj.c's projectile tick), set on
//     every PC as the orb is made (main.cpp PdPhantomOrbMade), and its object invisible
//     (OBJFLAG2_INVISIBLE, this PC only: each PC sets it on its own copy).
//   - The streak: a Laser beam of our own per live orb, rebuilt each frame from the orb back
//     along its flight (pd_phantom_ray_length units, shorter at first, never behind the
//     muzzle) and drawn with the Shredder's bolts (main.cpp PdPhantomRenderRays); the beam colour
//     hook paints it cyan and widens it (pd_phantom_ray_width).
constexpr uint32_t kObjFlags2 = 12;
constexpr uint32_t kObjFlag2Invisible = 0x80000;
constexpr uint32_t kObjProjectile = 0x48;  // struct projectile* (a thrown object)
constexpr uint32_t kProjFlags = 0x00;
constexpr uint32_t kProjSpeed = 0x04;      // coord: units moved a 60th of a second
constexpr uint32_t kProjAccel = 0x10;      // coord
constexpr uint32_t kProjMissileYAccel = 0x1C;
constexpr uint32_t kProjPowerLimit = 0xB2;  // s16 powerlimit240: -1 = powered for ever
constexpr uint32_t kProjFlagPowered = 0x10;
constexpr uint32_t kThrowGunDir = 96;      // bgun_create_thrown_projectile's stack: the aim,
constexpr uint32_t kThrowVelocity = 112;   // the velocity it passes on,
constexpr uint32_t kThrowSpawnPos = 128;   // where the projectile starts
constexpr uint32_t kThrowSpawnRooms = 320; // and its rooms (RoomNum[8])
constexpr uint32_t kThrowMuzzle = 144;     // the muzzle: its first step (nextsteppos), after
constexpr float kAimSkip = 35.0f;          // the aim's line test starts past the thrower's body (radius 30)
constexpr float kAimFar = 10000.0f;        // with nothing on the aim line: a point this far along it
constexpr float kAimMinDist = 60.0f;       // a target closer to the muzzle: straight along the aim
// What the aim's line test stops at: CDTYPE_BG | DOORS | OBJS | PLAYERS | CHRS.
constexpr uint32_t kAimCdTypes = 0x20 | 0x02 | 0x01 | 0x04 | 0x08;

constexpr int kRayBeams = 8;             // one streak per live orb, at most this many drawn
constexpr uint32_t kRayBeamSize = 44;    // struct beam (pd_ricochet.h kBeamSize)
inline uint32_t g_ray_pool = 0;          // guest address of the ray beams
inline uint32_t RayBeam(int i) { return g_ray_pool + uint32_t(i) * kRayBeamSize; }
inline bool IsRay(uint32_t beam) { return g_ray_pool && beam >= g_ray_pool && beam < RayBeam(kRayBeams); }
// This PC's look of the rays (pd_phantom_ray_length / _width; not the host's).
inline float g_ray_length = 300.0f;
inline int g_ray_width = 250;            // % of the Laser's beam width
constexpr uint32_t kRayColour = 0x70E8FF;  // the Phantom's cyan (as its blasts)

// ---- The ghost's view ------------------------------------------------------------------------
//
// So the ghost sees at once that it is not like the others (and walks through walls), its own
// PC draws its picture differently. Which picture is a rule (pd_phantom_ghost_view, the host's
// online, Rules::view: each view plays very differently):
//   - xray (default): the X-ray view (the Chameleon's hooks: perfect_dark_hooks.cpp
//     PdHookChamXray...), in cyan and blue, seeing through walls only as far as
//     pd_phantom_xray_range (shorter than the Chameleon's; PdHookChamXrayRange).
//   - slayer: the Slayer rocket's interlace picture (lv.c: bands of colour rolling
//     down the screen, each row stretched a little), in the Phantom's cyan. The level render
//     (sub_8218AB68) draws it when the player's visionmode is 2 (the check at 0x8218BA40); for
//     this PC's ghost a hook there takes that branch anyway (only the drawing: visionmode
//     itself is left alone). The interlace (sub_82156898) sets each band's colour (yellow
//     0xFFFF00FF, pale yellow 0xFFFFBFFF) just before gDPSetEnvColor at 0x82156A60: a hook
//     there makes them cyan and pale cyan while it draws for the ghost.
//   - off: the normal picture (the HUD's cold vignette still shows).
enum class GhostView { kOff, kSlayer, kXray };  // = Rules::view 0, 1, 2
inline GhostView g_ghost_view = GhostView::kXray;
inline int g_xray_range = 1000;      // units the ghost's X-ray sees through walls (pd_phantom_xray_range)
inline bool g_view_drawing = false;  // the interlace now drawing is the ghost's (its colours)
constexpr uint32_t kViewBandA = 0x30E0FFFF, kViewBandB = 0xB0F8FFFF;  // RGBA: cyan, pale cyan
constexpr uint32_t kSlayerBandA = 0xFFFF00FF;                          // the Slayer's yellow band
// X-ray colours (bg.c: the walls' colour channels by shift, 24 R, 16 G, 8 B; chr.c: the props'
// by index, 0 R, 1 G, 2 B): walls green near to blue, then cyan; players blue to green.
constexpr uint8_t kXrayEcol[3] = {16, 8, 16}, kXrayEpcol[3] = {2, 1, 0};

// ---- Exorcise's tracer ------------------------------------------------------------------------
// Exorcise is a copy of the Falcon's shot, but bgun_create_fx (sub_82174CC0) makes a tracer only
// for the weapons in its switch (on r26 at 0x82174E38): there the Phantom answers as the Falcon
// (perfect_dark_hooks.cpp PdHookBeamAsBase; its Haunt is a throw, which never gets that far).
// As the Chameleon's (pd_chameleon.h, "Tracers"): beam_create_for_hand fills the shot's beams
// with the Laser's number (29: its texture and streak), they are noted, and beam_render gives
// them the Phantom's cyan and pd_phantom_exorcise_width (this PC's look).
constexpr uint32_t kTracerTextureWeapon = 29;
constexpr uint32_t kTracerAsWeapon = 2;      // the Falcon: in the tracer switch
constexpr uint32_t kTracerColour = 0x70E8FF;  // the Phantom's cyan
inline int g_tracer_width = 200;              // % of the Laser's beam width
inline std::set<uint32_t> g_tracer_beams;     // beam addresses
inline bool g_tracer_filling = false;
inline void NoteTracer(uint32_t beam) {
  if (g_tracer_filling) {
    g_tracer_beams.insert(beam);
  } else {
    g_tracer_beams.erase(beam);
  }
}
inline bool IsTracer(uint32_t beam) { return g_tracer_beams.count(beam) != 0; }

// ---- The orb's end: a harmless cyan burst --------------------------------------------------------
// An orb is popped where it stopped (in its victim, or on a wall or the floor): an explosion
// sent to every PC with the orb's sync id, so each PC deletes its copy (main.cpp
// PdPhantomPopOrb). Its type is the CamSpy's self-destruct (2: a small fireball, never used in
// a multiplayer match), made harmless at install: no damage, no damage or push radius, a
// little bigger. It is drawn in the Phantom's cyan fire ("Cyan fire" below), or without its
// files tinted cyan (main.cpp PdPhantomBlastColour).
constexpr uint32_t kImpactType = 2;
constexpr uint32_t kExplosionTypes = 0x825CBC70;  // g_ExplosionTypes: 44 bytes a type
constexpr uint32_t kExplosionTypeSize = 44;
inline void InstallImpact(uint8_t* base) {
  const uint32_t t = kExplosionTypes + kImpactType * kExplosionTypeSize;
  pl::StoreF32(base, t + 0x00, 36.0f);  // rangeh (20): how far the flames spread
  pl::StoreF32(base, t + 0x04, 36.0f);  // rangev (20)
  pl::StoreF32(base, t + 0x10, 55.0f);  // innersize (30)
  pl::StoreF32(base, t + 0x14, 0.0f);   // blastradius (50): pushes nothing
  pl::StoreF32(base, t + 0x18, 0.0f);   // damageradius (50): reaches no one
  pl::StoreF32(base, t + 0x28, 0.0f);   // damage (0.125)
}

// ---- Cyan fire ----------------------------------------------------------------------------------
// An explosion's flames are drawn from 50 animation frames, one texture each: explosion_render
// (sub_8214A1A8) sets two textures per frame (the same one twice) from the table the pointer at
// kFireTablePointer gives (u32 texture numbers in pairs: 0xE1F, 0xE1F, 0xE20, 0xE20, ... 0xE50).
// The fire is orange through and through, so a colour word can only tint it green-cyan. With
// make_phantom.py's files, cyan copies of the 50 frames are in texture slots FireSlot(i) (from
// 0xD50 up, past the faces' 0xD20-0xD31; slots from 0xD00 up are never loaded in a multiplayer
// match), and the Phantom's explosions (the orb's burst, the ghost's punch blasts) are drawn
// from a table of our own that names them (main.cpp PdPhantomFireTable, hooked after
// explosion_render's two loads of the pointer).
//   - The game's 50 frames are resident (loaded at start-up); ours are streamed, and a streamed
//     texture is loaded only once something asks for it: tex_request (sub_82263688(manager,
//     number); the mesh loader asks for its sub-meshes' textures with it). Drawing one doesn't.
//     main.cpp PdPhantomWantFire asks for ours as the stage's texture setup (sub_8224B310)
//     ends, and again for each new Phantom explosion (one the game has let go of since, after
//     a while unused, comes back; one still loaded costs nothing).
//   - Slots loaded at start-up (resident) can't be taken over (pd_file_override.h): 0xD72 and
//     0xD74 are, so they are skipped.
constexpr uint32_t kFireTablePointer = 0x826499A4;
constexpr uint32_t kTexManager = 0x82655BE0;   // the texture manager (tex_request's r3)
constexpr uint32_t kFireFrames = 50;
constexpr uint32_t kFireFirstTexture = 0xE1F;  // the game's frames (make_phantom.py reads them)
inline uint32_t FireSlot(uint32_t i) {         // ours: 0xD50-0xD83 without 0xD72 and 0xD74
  uint32_t slot = 0xD50 + i;
  if (slot >= 0xD72) ++slot;
  if (slot >= 0xD74) ++slot;
  return slot;
}
inline uint32_t g_fire_table = 0;              // guest address of our table (0: not installed)

// `have_slots`: every one of the 50 slots is in the override folder.
template <class Alloc>
inline bool InstallFire(uint8_t* base, bool have_slots, Alloc alloc) {
  if (!have_slots) return false;
  if (!g_fire_table) g_fire_table = alloc(kFireFrames * 8);
  if (!g_fire_table) return false;
  for (uint32_t i = 0; i < kFireFrames; ++i) {
    pl::StoreU32(base, g_fire_table + i * 8, FireSlot(i));
    pl::StoreU32(base, g_fire_table + i * 8 + 4, FireSlot(i));
  }
  return true;
}

// ---- Who holds what ------------------------------------------------------------------------------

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

// How far `at` is from a standing body whose prop is at `eye` (a player's prop sits at eye
// height: its body runs from about 170 below to just above).
inline float DistanceToBody(const pl::Vec& at, const pl::Vec& eye) {
  const float y = std::clamp(at.y, eye.y - 170.0f, eye.y + 10.0f);
  const float dx = at.x - eye.x, dy = at.y - y, dz = at.z - eye.z;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// ---- The ghost ------------------------------------------------------------------------------------

// The ghost as every PC sees it (main.cpp PdPhantomFrame, each frame): who holds the Wraith
// Hands (-1 = nobody), since when, and the souls it has gathered (counted on every PC from the
// deaths each one hears of).
struct Watch {
  int ghost = -1;
  int applier = -1;         // who made it the ghost (as this PC learnt it: g_pending_applier)
  float seen60 = 0.0f;      // how long this PC has seen it as the ghost
  int souls = 0;
  float bonus60 = 0.0f;     // the time its souls added
  int gone_frames = 0;      // frames it has been seen without the Hands while alive
};
// A live ghost seen without its Hands for this long has stopped being the ghost (shorter, it is
// a weapon switch the player tick is undoing).
constexpr int kGoneFrames = 60;

// 60ths of a second this level frame, read once a frame by main.cpp PdPhantomFrame: the player
// tick runs while the game's clock is scaled for the ghost's speed (PdSlowMoveClock), so the
// clock read there would run 30% fast.
inline float g_dt60 = 1.0f;

// The last ghost (this PC's numbering; -1 = none yet): a punch's blast outlives a cure by a
// moment, and is still drawn as the ghost's.
inline int g_last_ghost = -1;

// Explosion fields (XBLA; explosion_create sub_821476E8 writes them): its type and its owner's
// chr index.
constexpr uint32_t kExplosionType = 980;   // u8
constexpr uint32_t kExplosionOwner = 982;  // s8 chr index
// The ghost's blasts are drawn in this colour (explosion_render's colour word, RGBA, which
// multiplies the flames' texture: white = as made).
constexpr uint32_t kBlastColour = 0x70E8FFFF;
inline Watch g_watch;

// The heir: the last soul of a cured ghost, the next ghost once it respawns (-1 = none). Every
// PC counts the souls, so every PC knows it; until it is the ghost (or kHeirWait60 passes)
// nobody else becomes one.
inline int g_heir = -1;
inline int g_heir_of = -1;  // the ghost whose last soul it was (still seen as the ghost a moment)
inline float g_heir_left60 = 0.0f;
constexpr float kHeirWait60 = 20.0f * 60.0f;
inline bool NoGhostNorHeir() { return g_watch.ghost < 0 && g_heir < 0; }

// Who would be the applier if player or simulant `n` became the ghost now: the owner of an orb
// this PC saw stuck in them, or the ghost whose last soul they were (-1 = nobody known). Every
// PC sees the same orbs and the same deaths, so every PC agrees.
inline int g_pending_applier[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

// The deaths this PC heard of (mpstats_record_death's hook: chr indexes), handled in the
// player tick, where the game's functions can be called.
struct Death {
  int32_t attacker = -1;
  int32_t victim = -1;
};
inline std::vector<Death> g_deaths;

// The punches of the ghost that landed (chr_damage's hook), each one a blast at its victim,
// made in the player tick: {attacker, victim} in this PC's numbering.
struct Blast {
  int attacker = -1;
  int victim = -1;
};
inline std::vector<Blast> g_blasts;

// The ghosts this PC has to banish (an Exorcise hit reached it marked: main.cpp
// PdPhantomHitEntry), each {attacker, victim} in this PC's numbering; done in the player tick.
inline std::vector<Blast> g_exorcised;

// This PC's player's own ghost (or, on the host, a simulant's).
struct Ghost {
  bool on = false;
  int applier = -1;          // who made it the ghost (its death at the end of the clock is theirs)
  float left60 = 0.0f;       // time left, 60ths of a second
  int8_t prev_weapon = 0;    // the weapon held before (given back when cured)
  uint32_t frames = 0;
  float step_wait60 = 0.0f;  // until the next phase step, 60ths of a second
};
// Set when this one stops being the ghost without dying (cured, or a second ghost by
// accident): its weapon comes back and the Hands go, in the player tick.
inline bool g_cure_due = false;
// A start waiting for the player tick (the game's give/equip calls run there).
struct Start {
  bool due = false;
  int applier = -1;
  bool on_respawn = false;   // the last soul: it starts when the player is alive again
  const char* why = "";
};
inline Ghost g_ghost;
inline Start g_start;
inline bool g_remove_hands = false;  // the Hands still in the inventory, to take out
inline bool g_dying = false;         // the mod's own chr_damage call (the clock's end) runs

// Walking through doors, windows and objects (main.cpp PdPhantomWalkTypes): the collision
// types bwalk_try_delta_nopush tests a move against (its `checktypes`, CDTYPE_*) lose these for
// this PC's ghost. Only the level's walls (CDTYPE_BG) and the bodies stay.
constexpr uint32_t kCdObjs = 0x01, kCdDoors = 0x02, kCdPathBlocker = 0x10;  // PATHBLOCKER: glass and the like
constexpr uint32_t kWalkPassTypes = kCdObjs | kCdDoors | kCdPathBlocker;

// The phase step (main.cpp PdPhantomStep): the Hands' function button (its press seen where
// its bit is cleared: perfect_dark_hooks.cpp PdHookPhantomKeepFunction) moves this PC's ghost
// pd_phantom_step units straight ahead, through whatever is there, onto a floor near its feet's
// height with room for a standing player. If there is none that far, a little shorter (down to
// kStepShortest of it); with none at all, nothing happens (and no cooldown).
inline bool g_step_pressed = false;
constexpr float kStepShortest = 0.5f;  // the shortest step tried, a fraction of pd_phantom_step
constexpr int kStepTries = 6;          // lengths tried, from the full step down to the shortest
constexpr float kStepUp = 45.0f;       // the floor on the far side: at most this far above the feet
constexpr float kStepDown = 150.0f;    // and at most this far below them

// The move clock factor while a ghost (main.cpp PdSlowMoveClock scales by it).
inline float g_speed_factor = 1.0f;

struct BotGhost {
  Ghost ghost;
  Start start;
};
inline BotGhost g_bots[8];

// ---- The HUD (drawn on the UI thread: perfect_dark_app.h DrawPhantom) ---------------------------

inline std::atomic<float> g_hud_left{0.0f};   // this PC's player's time left (0 = not a ghost)
inline std::atomic<float> g_hud_step{-1.0f};  // seconds until its phase step is ready (0 = ready, -1 = none)
inline std::atomic<int> g_hud_souls{0};
inline std::atomic<int> g_hud_needed{2};
inline std::atomic<float> g_hud_note{0.0f};   // seconds left to show the note
inline float g_hud_note_left60 = 0.0f;
inline std::atomic<float> g_hud_other_left{0.0f};  // another ghost's time (this PC's guess; 0 = none)
// A body to mark on screen (as pd::cham::Marker): the ghost, for everyone else; everyone
// else, for the ghost (its "soul sight", through walls).
struct Mark {
  float x = 0, y = 0, metres = 0;
  bool behind = false;
  bool ghost = false;
};
inline std::mutex g_hud_mutex;
inline std::string g_hud_note_text;   // under g_hud_mutex
inline std::string g_hud_other_name;  // under g_hud_mutex: the ghost, when it isn't this PC's player
inline std::vector<Mark> g_hud_marks; // under g_hud_mutex

inline void Note(const std::string& text, float seconds = 2.5f) {
  g_hud_note_left60 = seconds * 60.0f;
  std::lock_guard<std::mutex> lock(g_hud_mutex);
  g_hud_note_text = text;
}

inline void Reset() {
  g_orbs.clear();
  std::fill(std::begin(g_bot_orbs), std::end(g_bot_orbs), 0);
  g_watch = {};
  g_heir = -1;
  g_heir_left60 = 0.0f;
  std::fill(std::begin(g_pending_applier), std::end(g_pending_applier), -1);
  g_deaths.clear();
  g_blasts.clear();
  g_exorcised.clear();
  g_ghost = {};
  g_start = {};
  for (BotGhost& b : g_bots) b = {};
  g_remove_hands = false;
  g_cure_due = false;
  g_speed_factor = 1.0f;
  g_hud_left = 0.0f;
  g_hud_step = -1.0f;
  g_step_pressed = false;
  g_hud_other_left = 0.0f;
  g_hud_note = 0.0f;
  g_hud_note_left60 = 0.0f;
  std::lock_guard<std::mutex> lock(g_hud_mutex);
  g_hud_note_text.clear();
  g_hud_other_name.clear();
  g_hud_marks.clear();
}

}  // namespace pd::phantom
