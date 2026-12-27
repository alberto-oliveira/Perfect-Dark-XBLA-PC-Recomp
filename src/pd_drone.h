// The Drone (docs/plans/drone.md): a weapon that deploys a small flying drone which
// patrols where it was deployed (primary, Patrol) or escorts its owner (secondary, Guard),
// and attacks enemies with beams modelled on the Laser's.
//
// ---- The carrier: the Laptop Gun's sentry ----------------------------------------------
// The drone is a Laptop sentry (an autogun object, type 13, OBJFLAG_THROWNLAPTOP) wearing
// the single-player CamSpy's model. The sentry already gives us what a networked object
// needs: every PC makes its own copy when the throw is replayed, one per player (a new
// throw blows up the old one), and a slot that names its owner.
//
// What the game does not do is move a sentry. The owner's PC decides where its drone goes
// and sends each move {owner, point, speed} (pd_net_msg.h, channel kChannel); every PC
// (the owner's too) moves its own copy there in a straight line at that speed: the
// position, then obj_onmoved(obj, geometry, rooms) (sub_822123D0, N64 propobj.c), which
// finds the rooms the object is in from its position. (Proven in the mechanics probes,
// docs/research/mechanics-probes.md "Drone".)
//
// ---- Its look: the CamSpy's model ------------------------------------------------------
// laptop_deploy makes the sentry with the model its throw function names
// (funcdef_throw +0x14, projectilemodelnum). The drone's throw is our own copy of the
// Laptop's, naming MODEL_CHREYESPY (0x1A0). So a drone is recognised on EVERY PC the same
// way: an autogun whose modelnum (obj +4) is kModel.
// The sentry's matrix code (autogun_init_matrices) reads the sentry model's parts without
// checking them, so a drone takes the generic object path instead (hook at obj_init_matrices'
// autogun check: PdHookDroneMatrices).
//
// ---- Naming ----------------------------------------------------------------------------
// A drone is named by its owner's gamertag: the sentry's owner bits (obj +0x40 >> 28) are
// the owner's player number ON THAT PC (each PC numbers its own player 0), so they cannot
// name it in a packet.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <deque>
#include <string>
#include <vector>

#include "pd_chameleon.h"  // Marker: a world point on the screen
#include "pd_net_msg.h"
#include "pd_player.h"

namespace pd::drone {

namespace pl = pd::player;

constexpr uint8_t kChannel = 7;      // pd_net_msg.h channel
constexpr uint16_t kModel = 0x1A0;   // MODEL_CHREYESPY
// Its own look (tools/models/make_drone.py, in the override folder): the CamSpy repainted a
// light steel with a glowing red-orange lens (the plain CamSpy is near black: hard to see).
// Model 0x1A0's file becomes kOwnFile (a copy of 0x771 linking mesh kOwnMesh) when both are
// there (InstallModel); else the game's own CamSpy.
constexpr uint16_t kOwnFile = 0x299;
constexpr uint16_t kOwnMesh = 0x29A;
constexpr uint32_t kModelStates = 0x825F42E8;  // g_ModelStates: 8 bytes a model, +4 u16 file id
inline bool InstallModel(uint8_t* base, bool have_files) {
  if (!have_files) return false;
  pl::StoreS16(base, kModelStates + kModel * 8 + 4, int16_t(kOwnFile));
  return true;
}

// Object fields (N64 struct defaultobj / autogunobj; the same offsets on XBLA).
constexpr uint8_t kObjTypeAutogun = 13;
constexpr uint32_t kObjType = 0x03;       // u8
constexpr uint32_t kObjModelNum = 0x04;   // s16
constexpr uint32_t kObjFlags = 0x08;      // u32
constexpr uint32_t kObjRealRot = 0x1C;    // f32[3][3]
constexpr uint32_t kObjHidden = 0x40;     // u32, owner bits >> 28
constexpr uint32_t kObjProjectile = 0x48; // the flight record while thrown
constexpr uint32_t kObjDamage = 0x4C;     // s16
constexpr uint32_t kObjMaxDamage = 0x4E;  // s16
constexpr uint32_t kGunFiring = 0x5E;     // s8
constexpr uint32_t kGunAimDist = 0x84;    // f32
constexpr uint32_t kGunTarget = 0xA4;     // the prop it aims at (owner's copy only)
constexpr uint32_t kFlagThrownLaptop = 0x00080000;

// The object list: g_Vars +1376 is the first active prop, +32 the next one.
constexpr uint32_t kPropList = pl::kGVars + 1376;
constexpr uint32_t kPropNext = 32;
constexpr uint8_t kPropTypeObj = 1;

// Is `obj` a drone (on any PC)?
inline bool IsDrone(const uint8_t* base, uint32_t obj) {
  return obj && base[obj + kObjType] == kObjTypeAutogun && (pl::LoadU32(base, obj + kObjFlags) & kFlagThrownLaptop) &&
         uint16_t(pl::LoadS16(base, obj + kObjModelNum)) == kModel;
}

// The gamertag of players[n] on this PC (its config's; a remote one ends in a line break,
// so the copy stops at the first control character). 0 is this PC's own player.
inline std::string NameOf(const uint8_t* base, int n) {
  std::string name;
  const uint32_t tag = pl::kConfigs + uint32_t(n) * pl::kConfigSize + pl::kConfigGamertag;
  for (uint32_t i = 0; i < 32 && base[tag + i] >= 0x20; ++i) name += char(base[tag + i]);
  return name;
}

// The owner's player number on this PC.
inline int OwnerSlot(const uint8_t* base, uint32_t obj) { return int(pl::LoadU32(base, obj + kObjHidden) >> 28); }

// Every drone on this PC: fn(prop, obj, owner slot).
template <typename Fn>
inline void ForEachDrone(const uint8_t* base, Fn fn) {
  uint32_t prop = pl::LoadU32(base, kPropList);
  for (int i = 0; prop && i < 4000; ++i, prop = pl::LoadU32(base, prop + kPropNext)) {
    if (base[prop] != kPropTypeObj) continue;
    const uint32_t obj = pl::LoadU32(base, prop + 4);
    if (IsDrone(base, obj)) fn(prop, obj, OwnerSlot(base, obj));
  }
}

// ---- Messages (channel kChannel) -------------------------------------------------------
// The first byte says what follows.
enum Kind : uint8_t {
  kMove = 1,    // {owner, snap, x y z, speed, yaw}: every PC moves its copy toward the point
  kAttack = 2,  // {owner, what, target}: every PC draws (and hears) the drone's fire
  kHit = 3,     // {owner, damage, shooter}: a shot at the owner's drone (to its owner's PC)
  kDestroyed = 4,  // {owner}: the owner's drone was shot down: every PC frees its copy
};

// A move. The owner's PC sends one every few frames: a point a little ahead on the drone's
// path and the speed to get there in time, so every copy (the owner's too) follows the same
// short straight lines; and the way the drone faces.
struct Move {
  std::string owner;
  uint8_t snap = 0;  // jump there at once
  float x = 0, y = 0, z = 0;
  float speed = 0;   // units a frame (60 a second)
  float yaw = 0;     // radians: 0 = facing +z, the way a chr's theta counts
};

inline std::vector<uint8_t> EncodeMove(const Move& m) {
  std::vector<uint8_t> out{kMove};
  netmsg::PutName(out, m.owner);
  out.push_back(m.snap);
  for (float f : {m.x, m.y, m.z, m.speed, m.yaw}) netmsg::PutF32(out, f);
  return out;
}
inline bool DecodeMove(const std::vector<uint8_t>& in, Move* m) {
  size_t at = 1;
  if (!netmsg::GetName(in, &at, &m->owner) || in.size() < at + 21) return false;
  m->snap = in[at];
  m->x = netmsg::GetF32(in.data() + at + 1);
  m->y = netmsg::GetF32(in.data() + at + 5);
  m->z = netmsg::GetF32(in.data() + at + 9);
  m->speed = netmsg::GetF32(in.data() + at + 13);
  m->yaw = netmsg::GetF32(in.data() + at + 17);
  return true;
}

// An attack (the owner's PC decides, every PC shows it). The target is named the same way on
// every PC: a player by gamertag, a simulant by "#" and its multiplayer number (8 and up:
// its config slot). Players' numbers are NOT the same on every PC (each puts its own player
// first): naming them by number drew the beams to the wrong player (the user's hands-on).
// Values 0 and 1 were Patrol's stream (on/off), removed after the second hands-on.
enum What : uint8_t {
  kPulse = 2,   // one blast (both modes)
};
struct Attack {
  std::string owner;
  uint8_t what = kPulse;
  std::string target;  // empty = none
  uint8_t miss = 0;    // a blast: 0 = it hits, else it misses, to the side this picks
};
inline std::vector<uint8_t> EncodeAttack(const Attack& a) {
  std::vector<uint8_t> out{kAttack};
  netmsg::PutName(out, a.owner);
  out.push_back(a.what);
  out.push_back(a.miss);
  netmsg::PutName(out, a.target);
  return out;
}
inline bool DecodeAttack(const std::vector<uint8_t>& in, Attack* a) {
  size_t at = 1;
  if (!netmsg::GetName(in, &at, &a->owner) || in.size() < at + 2) return false;
  a->what = in[at];
  a->miss = in[at + 1];
  at += 2;
  return netmsg::GetName(in, &at, &a->target);
}
// A missed blast passes this far beside the target's chest, on the side `miss` picks.
constexpr float kMissBy = 45.0f;

// A hit on a drone. The game registers no shot on a flying sentry, so the shooter's PC tests
// each of its shots against every other player's drone (a sphere of kHitRadius at its copy)
// and sends the hit to the drone's owner, whose PC keeps its health.
constexpr float kHitRadius = 40.0f;     // the CamSpy at kDrawScale 2.5 is about 50 across (a little generous)
struct Hit {
  std::string owner, shooter;
  float damage = 0;
};
inline std::vector<uint8_t> EncodeHit(const Hit& h) {
  std::vector<uint8_t> out{kHit};
  netmsg::PutName(out, h.owner);
  netmsg::PutF32(out, h.damage);
  netmsg::PutName(out, h.shooter);
  return out;
}
inline bool DecodeHit(const std::vector<uint8_t>& in, Hit* h) {
  size_t at = 1;
  if (!netmsg::GetName(in, &at, &h->owner) || in.size() < at + 4) return false;
  h->damage = netmsg::GetF32(in.data() + at);
  at += 4;
  return netmsg::GetName(in, &at, &h->shooter);
}
inline std::vector<uint8_t> EncodeDestroyed(const std::string& owner) {
  std::vector<uint8_t> out{kDestroyed};
  netmsg::PutName(out, owner);
  return out;
}
inline std::vector<std::string> g_destroyed_in;  // owners whose drone was shot down (freed at the next tick)
inline std::vector<Hit> g_hits_out;    // this PC's shots that hit a drone, sent at the next tick
inline std::vector<Hit> g_hits_in;     // hits on this PC's own drone, applied at the next tick
struct Spark {
  pl::Vec at{}, dir{};
};
inline std::vector<Spark> g_sparks;    // where this PC's shots hit drones (sparks at the next tick)
constexpr uint32_t kExplosionLaptop = 3;  // the Laptop sentry's own (EXPLOSIONTYPE_LAPTOP)
// Explosions (noted by the explosion hook on every PC; the owner's PC checks its drone):
// the type's damage x kBoomScale at the centre, falling to 0 at the type's damage radius
// (g_ExplosionTypes: a rocket's 4 within 280 kills it; the Laptop's 0.5 within 100 wounds).
constexpr uint32_t kExplosionRadius = 0x18;  // f32 damageradius
constexpr uint32_t kExplosionDamage = 0x28;  // f32 damage
constexpr float kBoomScale = 4.0f;
struct Boom {
  pl::Vec at{};
  float radius = 0, damage = 0;
  int type = 0;
};
inline std::vector<Boom> g_booms;  // this frame's new explosions

// ---- State on every PC -----------------------------------------------------------------
// Where each owner's drone is heading on this PC, and the way it should face.
struct Goal {
  bool active = false;
  float x = 0, y = 0, z = 0;
  float speed = 0;
  bool snap = false;
  float yaw = 0;
  float shown_yaw = 0;  // the way this copy faces now (it turns toward `yaw`)
  bool turned = false;  // shown_yaw is set
  float silent = 0;     // seconds since the owner's last move (kOwnerGone: they left)
};
// An owner's PC sends a move every kSendFrames for as long as its drone exists. A drone
// whose owner has sent nothing for this long has lost its owner (they left the match: the
// game keeps their player slot), and every PC frees its copy.
constexpr float kOwnerGone = 5.0f;

// The CamSpy's size: laptop_deploy gives the sentry 1.5; a little bigger is easier to see
// (the user's hands-on, 2026-12-20).
constexpr float kDrawScale = 2.5f;

// Turns an object to face `yaw` (radians, about the vertical), upright: its rotation's
// rows are the model's x, y and z axes in the world, each as long as its scale (as the
// Phantom's PointAlong). The CamSpy's lens looks along its model's +z.
inline void SetYaw(uint8_t* base, uint32_t obj, float yaw) {
  const float scale = kDrawScale;
  const float c = std::cos(yaw), sn = std::sin(yaw);
  const pl::Vec rows[3] = {{c, 0.0f, -sn}, {0.0f, 1.0f, 0.0f}, {sn, 0.0f, c}};
  for (uint32_t r = 0; r < 3; ++r) {
    pl::StoreVec(base, obj + kObjRealRot + r * 12, pl::Vec{rows[r].x * scale, rows[r].y * scale, rows[r].z * scale});
  }
}

// The shortest turn from `from` to `to`, radians (-pi..pi).
inline float AngleDiff(float from, float to) {
  float d = std::fmod(to - from, 6.2831853f);
  if (d > 3.14159265f) d -= 6.2831853f;
  if (d < -3.14159265f) d += 6.2831853f;
  return d;
}
inline std::map<std::string, Goal> g_goal;

// ---- The weapon ------------------------------------------------------------------------
// Weapon 0x46 (a key card's number, solo only), made from the Slayer (25: its model, hand
// position, animations and its clip of one; the user's choice, 2026-12-20: it looks like it
// launches something). The remote mine's detonator sits in the left hand
// (pd_custom_weapons.h). Its two functions are our own:
//   - Deploy (primary): a copy of the Laptop's deploy throw (its secondary) that makes the
//     sentry with the CamSpy's model (projectilemodelnum = kModel), with the Slayer shot's
//     fire animation and noise; DISCARDWEAPON cleared, so the gun stays (the throw then takes
//     its round from the clip, loadedammo[ammoindex]: the Remote Turret's finding).
//   - Change Mode (secondary): a copy of the remote mine's Detonate (a special function:
//     pressing it calls sub_8220D220 on every PC, as the Swap Mine's Teleport). The press
//     sets no mine bit for a Drone holder (no remote mine goes off), and on the owner's PC
//     it switches the drone between Patrol and Guard (main.cpp PdDronePress).
// The mode is the owner's (only its PC decides the moves), so it is never sent.
// The game's throw code only makes a sentry for weapon 14: its Laptop check sees 14 for the
// Drone (PdHookDroneDeployCheck), on every PC (a remote throw is replayed with the
// thrower's weapon number and function).
constexpr uint8_t kWeapon = 0x46;
constexpr uint8_t kLaptop = 14;
constexpr uint8_t kSlayer = 25;
constexpr uint8_t kRemoteMine = 34;
constexpr uint16_t kTextName = 0x4CDE;    // L_GUN_222 "Comms Rider" (solo only)
constexpr uint16_t kTextDeploy = 0x4CDA;  // L_GUN_218 "Data Uplink" (solo only)
constexpr uint16_t kTextMode = 0x4CDB;    // L_GUN_219 "President Scanner" (solo only)
constexpr uint16_t kTextDrones = 0x4CDF;  // L_GUN_223 (solo only): the plural, "Drones"
inline const char* const kName = "Drone";
inline const char* const kDeployName = "Deploy";
inline const char* const kModeName = "Change Mode";
inline const char* const kDronesName = "Drones";

constexpr uint32_t kDefPrimary = 0x14;     // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;   // weapondef functions[1]
constexpr uint32_t kFuncCopySize = 0x70;
constexpr uint32_t kSpecialSize = 0x20;    // struct funcdef_special (Detonate)
constexpr uint32_t kFuncName = 0x04;       // u16 text id
constexpr uint32_t kFuncAmmoIndex = 0x07;  // s8
constexpr uint32_t kFuncNoise = 0x08;      // noisesettings*
constexpr uint32_t kFuncFireAnim = 0x0C;   // guncmd* fire animation
constexpr uint32_t kFuncFlags = 0x10;      // u32
constexpr uint32_t kThrowModel = 0x14;     // s32 funcdef_throw.projectilemodelnum
constexpr uint32_t kFlagDiscardWeapon = 0x00040000;
constexpr uint32_t kFlagNoMuzzleFlash = 0x2000;

inline uint32_t g_func_deploy = 0;
inline uint32_t g_func_mode = 0;

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t laptop = pl::LoadU32(base, weapons_table + kLaptop * 4);
  const uint32_t slayer = pl::LoadU32(base, weapons_table + kSlayer * 4);
  const uint32_t mine = pl::LoadU32(base, weapons_table + kRemoteMine * 4);
  const uint32_t throw_func = laptop ? pl::LoadU32(base, laptop + kDefSecondary) : 0;
  const uint32_t rocket = slayer ? pl::LoadU32(base, slayer + kDefPrimary) : 0;
  const uint32_t detonate = mine ? pl::LoadU32(base, mine + kDefSecondary) : 0;
  if (!def || !throw_func || !rocket || !detonate) return;
  const auto name = [&](uint32_t f, uint16_t text) {
    base[f + kFuncName] = uint8_t(text >> 8);
    base[f + kFuncName + 1] = uint8_t(text);
  };
  g_func_deploy = alloc(kFuncCopySize);
  if (g_func_deploy) {
    std::memcpy(base + g_func_deploy, base + throw_func, kFuncCopySize);
    name(g_func_deploy, kTextDeploy);
    base[g_func_deploy + kFuncAmmoIndex] = 0;  // the clip (ammos[0]: the drones)
    pl::StoreU32(base, g_func_deploy + kFuncNoise, pl::LoadU32(base, rocket + kFuncNoise));
    pl::StoreU32(base, g_func_deploy + kFuncFireAnim, pl::LoadU32(base, rocket + kFuncFireAnim));
    pl::StoreU32(base, g_func_deploy + kFuncFlags,
                 (pl::LoadU32(base, g_func_deploy + kFuncFlags) & ~kFlagDiscardWeapon) | kFlagNoMuzzleFlash);
    pl::StoreU32(base, g_func_deploy + kThrowModel, kModel);
    pl::StoreU32(base, def + kDefPrimary, g_func_deploy);
  }
  g_func_mode = alloc(kSpecialSize);
  if (g_func_mode) {
    std::memcpy(base + g_func_mode, base + detonate, kSpecialSize);
    name(g_func_mode, kTextMode);
    pl::StoreU32(base, def + kDefSecondary, g_func_mode);
  }
}

// Its ammo: a type of its own (the user's design: rockets never give drones). AMMOTYPE 0x1D
// is used by no weapon (a scan of g_Weapons' ammo definitions: the Swap Mine took 0x1F,
// Chronos 0x11), and it is meant to be scarce: no crates. A pickup gives one drone
// (PdCustomPickupRounds); a player carries at most kCarryMost.
constexpr uint32_t kDefAmmo = 0x1C;          // weapondef ammos[0]
constexpr uint32_t kAmmoTypes = 0x825CDAA8;  // g_AmmoTypes, 12 bytes a type, +0 s32 capacity
constexpr uint32_t kAmmoTypeSize = 12;
constexpr uint32_t kAmmoType = 0x1D;
constexpr int32_t kCarryMost = 3;
constexpr uint32_t kHandLoadedAmmo = 544;    // a hand's s32 loadedammo[0] (its clip)
constexpr uint32_t kPlayerAmmoHeld = 6096;   // the player's s32 ammoheldarr[type] (the reserve)
constexpr uint32_t kEntryAmmoType = 1;       // the multiplayer table entry: its crates' ammo type
constexpr uint32_t kEntryAmmoQuantity[2] = {2, 4};
constexpr uint32_t kEntryFlags = 5;
constexpr uint8_t kEntryGiveWeapon = 0x80;

// Its ammo definition (already its own copy: pd_weapon_tuning.h OwnAmmo) gets the type, the
// type a capacity, and its multiplayer table entry (`entry`, 0 if none) that type, no crate
// and the give-weapon bit (as pd_swap.h InstallAmmo).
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

// The ammo pickup message's names: a copy of `table` (an ammo-name table: rows of 16 bytes
// {u32 ammo type, u16 singular, u16 plural, u8 determiners[5], 3 spare}, the first row's
// type non-zero, ending with a 0 row) with the Drone's row first (the remote mine's row
// with our texts). pd_swap.h BuildAmmoNames made the table the hook hands the game.
constexpr uint32_t kRemoteMineAmmo = 0x0C;
template <typename Alloc>
inline uint32_t AddAmmoName(uint8_t* base, Alloc alloc, uint32_t table) {
  constexpr uint32_t kRow = 16;
  uint32_t rows = 0;
  while (pl::LoadU32(base, table + rows * kRow) != 0 && rows < 120) ++rows;
  const uint32_t out = alloc((rows + 2) * kRow);
  if (!out) return table;
  std::memset(base + out, 0, kRow);
  for (uint32_t r = 0; r < rows; ++r) {
    if (pl::LoadU32(base, table + r * kRow) == kRemoteMineAmmo) std::memcpy(base + out, base + table + r * kRow, kRow);
  }
  pl::StoreU32(base, out, kAmmoType);
  base[out + 4] = uint8_t(kTextName >> 8);
  base[out + 5] = uint8_t(kTextName);
  base[out + 6] = uint8_t(kTextDrones >> 8);
  base[out + 7] = uint8_t(kTextDrones);
  std::memcpy(base + out + kRow, base + table, rows * kRow);
  std::memset(base + out + (rows + 1) * kRow, 0, kRow);  // the end row
  return out;
}

// ---- The launcher in the hands ---------------------------------------------------------
// Its model (blender/drone_launcher_model.py) holds a folded drone in an open cradle, on the joint
// of what the Slayer loads: a propulsor (joint 35, what the hand throws away and brings) with the drone
// in front of it (joint 34, which the game never moves). main.cpp DronePoseLauncher keeps the drone on the
// propulsor, hides it while the launcher is empty, and lets it run along the rail when it is deployed; the
// propulsor stays behind, spent.
constexpr uint32_t kLauncherBody = 33, kLauncherDrone = 34, kLauncherPropulsor = 35;  // joints
constexpr float kDroneSeatY = 90.7f, kDroneSeatZ = -128.4f;  // the propulsor's joint from the body's, in the model's units
constexpr float kRailLength = 480.0f;     // how far it runs along the rail before it is gone
constexpr float kRail60 = 8.0f;           // in how many 60ths of a second
constexpr float kNext60 = 40.0f, kNextIn60 = 22.0f;  // with more drones: when the next one slides in, and for how long
constexpr float kNextFrom = 260.0f;       // from how far behind
constexpr float kHandBrings60 = 72.0f;    // a reload: from here on the hand has a new pair (before, the spent propulsor)
constexpr float kDrop60 = 14.0f;          // with more drones: the spent propulsor falls out behind just before the next pair
constexpr float kGunFlash60 = 16.0f;      // the propulsor's flash
constexpr float kRailEnd = 47.0f, kRailTop = -1.0f;  // the rail's front end in the mesh (z, y): where a drone leaves
constexpr float kDroneJoint = 100.2f;     // the drone's joint ahead of the propulsor's, in the model's units
constexpr float kPropulsorZ = -16.5f, kPropulsorY = 1.6f;  // the propulsor's light

struct Launcher {
  float since_deploy60 = 1000.0f;  // since this PC's player deployed a drone
  float reload60 = 0.0f;           // since the reload began
  bool known = false;              // held, and posed in this frame
  uint32_t frame = 0;              // the level frame `end` is from
  pl::Vec body[4] = {};            // joint 33's rows in the world
  pl::Vec end{};                   // the rail's front end in the world
};
// The body's joint in the mesh.
constexpr pl::Vec kLauncherOrigin{0.0f, -9.1f, 2.8f};
inline Launcher g_launcher;

// A point of the launcher's mesh in the world.
inline pl::Vec LauncherPoint(const Launcher& l, float x, float y, float z) {
  const float a = (x - kLauncherOrigin.x) * 10.0f, b = (y - kLauncherOrigin.y) * 10.0f, c = (z - kLauncherOrigin.z) * 10.0f;
  return {l.body[3].x + l.body[0].x * a + l.body[1].x * b + l.body[2].x * c,
          l.body[3].y + l.body[0].y * a + l.body[1].y * b + l.body[2].y * c,
          l.body[3].z + l.body[0].z * a + l.body[1].z * b + l.body[2].z * c};
}
// The middle of light k (0-2) in the window on an arm (side 1 = left, -1 = right).
inline pl::Vec WindowLight(int side, int k) { return {float(side) * (6.55f - 0.02f * float(k)), 0.85f, 1.0f + 3.1f * float(k)}; }

// How many drones this PC's player has left (the clip and the reserve).
inline int32_t DronesLeft(const uint8_t* base, uint32_t player, uint32_t hand) {
  return int32_t(pl::LoadU32(base, hand + kHandLoadedAmmo)) +
         int32_t(pl::LoadU32(base, player + kPlayerAmmoHeld + kAmmoType * 4));
}

// ---- The rules (host settings, pd_drone_* in perfect_dark.toml) ------------------------
// Distances in units (a player is ~200 tall), speeds in units a 60th of a second (a
// running player covers ~6), damage in the game's units (8 = a player's full health).
struct Rules {
  float health = 6.0f;           // the drone's hit points
  int patrol_radius = 500;       // how far from where it was deployed it patrols
  int lock_range = 700;          // an enemy this close (and in sight) is locked on
  int lose_range = 1100;         // a locked enemy this far away is lost
  float chase_speed = 4.0f;      // while chasing
  float patrol_speed = 8.0f;     // between patrol points
  int guard_radius = 700;        // Guard: enemies this close to the owner are attacked
  float patrol_damage = 1.0f;    // Patrol's blast: damage a pulse
  float patrol_interval = 1.5f;  // seconds between Patrol's pulses
  int patrol_accuracy = 60;      // % of Patrol's blasts that hit (the others fly by)
  float blast_damage = 1.0f;     // Guard's blast: damage a pulse
  float blast_interval = 1.5f;   // seconds between Guard's pulses
  int blast_accuracy = 60;       // % of Guard's blasts that hit
  int sees_cloaked = 1;          // 1 = it sees cloaked players (a still Chameleon holder); an
                                 // int, not a bool: the struct is compared with memcmp
};
inline bool operator==(const Rules& a, const Rules& b) {
  return std::memcmp(&a, &b, sizeof(Rules)) == 0;
}
inline bool operator!=(const Rules& a, const Rules& b) { return !(a == b); }
inline Rules g_rules;

// The host blob: [version], then u16s (big-endian) in the order of Rules; seconds, speeds
// and damage x10.
constexpr uint32_t kBlobKey = 0x44524E45;  // "DRNE"
constexpr uint8_t kBlobVersion = 3;  // 2: no cooldown, blast accuracy; 3: Patrol's pulses, cloak
constexpr int kBlobValues = 14;

inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const auto x10 = [](float v) { return int32_t(v * 10.0f + 0.5f); };
  const int32_t values[kBlobValues] = {x10(r.health),       r.patrol_radius, r.lock_range,
                                       r.lose_range,        x10(r.chase_speed),  x10(r.patrol_speed),
                                       r.guard_radius,      x10(r.patrol_damage), x10(r.patrol_interval),
                                       r.patrol_accuracy,   x10(r.blast_damage),  x10(r.blast_interval),
                                       r.blast_accuracy,    r.sees_cloaked};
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
  const auto at = [&](int i) { return int32_t(blob[1 + i * 2] << 8 | blob[2 + i * 2]); };
  r->health = float(at(0)) / 10.0f;
  r->patrol_radius = at(1);
  r->lock_range = at(2);
  r->lose_range = at(3);
  r->chase_speed = float(at(4)) / 10.0f;
  r->patrol_speed = float(at(5)) / 10.0f;
  r->guard_radius = at(6);
  r->patrol_damage = float(at(7)) / 10.0f;
  r->patrol_interval = float(at(8)) / 10.0f;
  r->patrol_accuracy = at(9);
  r->blast_damage = float(at(10)) / 10.0f;
  r->blast_interval = float(at(11)) / 10.0f;
  r->blast_accuracy = at(12);
  r->sees_cloaked = at(13) != 0;
  return true;
}

// ---- How it flies (the owner's PC) ----------------------------------------------------
// The owner's PC flies the drone as the CamSpy flies: a velocity that eases toward where it
// wants to be (accelerating, slowing on arrival), a hover height above the floor and a slow
// bob up and down. Every kSendFrames it sends where the drone will be kSendFrames later.
constexpr float kHover = 120.0f;         // above the floor (the CamSpy's: 80-160; a player's eyes: ~145)
// Patrol points are at a random height in this band over their floor (it moves in x, y and z).
constexpr float kHoverLow = 60.0f;
constexpr float kHoverHigh = 240.0f;
constexpr float kAccel = 0.08f;          // of the velocity's gap closed each 60th
constexpr float kArrive = 0.08f;         // speed near a goal: distance x this (slows on arrival)
constexpr float kBobHeight = 5.0f;       // the bob, up and down
constexpr float kBobSeconds = 4.0f;      // one bob
constexpr float kTurn = 0.08f;           // radians a 60th it turns at most
constexpr float kSendFrames = 6.0f;      // 10 moves a second
// Leaving the launcher: from the rail's front end, the way the owner looks, fast at first.
constexpr float kLaunchSpeed = 17.0f;    // units a 60th; the easing (kAccel) takes it down
constexpr float kLaunchFar = 320.0f;     // where it is headed
constexpr float kLaunch60 = 36.0f;       // for how long, before it looks for targets or patrols
constexpr float kArrived = 12.0f;        // this close to a patrol point = there
constexpr float kPastWall = 40.0f;       // a patrol point needs this much clear room past it
constexpr float kStepHeight = 150.0f;    // a patrol point's floor may differ this much from the anchor's

// Targets (pd_drone.h's rules give the ranges and the chase speed).
constexpr float kScanSeconds = 0.25f;    // how often it looks for a target
constexpr float kLoseSeconds = 3.0f;     // a target out of sight this long is lost
constexpr float kKeepAway = 150.0f;      // the distance it keeps from its target
constexpr float kBody = 25.0f;          // how far ahead of a step it must be clear (its size)
constexpr float kClearSide = 32.0f;     // PdDroneKeepClear: walls kept this far from its centre, sideways
constexpr float kClearUpDown = 24.0f;   // and above and below (its bob is kBobHeight)
constexpr float kAimHeight = 0.7f;       // of a body's height: where it looks at (the chest)
// Guard: it follows its owner, just above their head and a little behind them. While the
// owner is out of sight it flies along the trail of where they went (a point every
// kTrailSeconds), and it jumps to them when it is far behind (kRegroup) or has no trail
// point in sight for kLoseSeconds.
constexpr float kGuardHeight = 240.0f;   // above the owner's floor: clear of their head (~200)
constexpr float kGuardBehind = 70.0f;
constexpr float kTrailSeconds = 0.25f;
constexpr size_t kTrailMax = 40;         // 10 s of trail
constexpr float kRegroup = 1500.0f;

// kHold/kZip: patrol (hover, then zip to a new point); kChase: after a target (both modes);
// kFollow: Guard, with its owner.
enum class State : uint8_t { kHold, kZip, kChase, kFollow };
inline const char* StateName(State s) {
  switch (s) {
    case State::kHold: return "hold";
    case State::kZip: return "zip";
    case State::kChase: return "chase";
    default: return "follow";
  }
}

struct Brain {
  uint32_t obj = 0;      // the drone this is about (0 = none)
  pl::Vec pos{};         // where the drone is (without the bob)
  pl::Vec vel{};         // units a 60th
  pl::Vec anchor{};      // the patrol's centre (on its floor + kHover)
  float anchor_ground = 0.0f;
  pl::Vec goal{};        // where it is going
  State state = State::kHold;
  float hold = 0.0f;     // seconds left to hover before the next zip
  float yaw = 0.0f;
  float launch60 = 0.0f; // 60ths left of leaving the launcher
  pl::Vec launch_to{};   // ... and where to
  float age = 0.0f;      // seconds since deployed (the bob's clock)
  float send_due = 0.0f; // 60ths until the next move is sent
  bool guard = false;    // its function, fixed at the throw (the Drone is gone from the hand)
  uint32_t throw_id = 0; // Mine::throws when it took off
  // Targets
  uint32_t target = 0;   // the chr it is after (0 = none)
  pl::Vec seen{};        // where it last saw the target (its chest)
  float unseen = 0.0f;   // seconds the target has been out of sight
  float scan = 0.0f;     // seconds until the next look for a target
  // Guard
  std::deque<pl::Vec> trail;  // where the owner went (oldest first)
  float trail_due = 0.0f;
  float lost_owner = 0.0f;    // seconds with no trail point in sight
  // Attacks
  float blast_due = 0.0f;     // seconds until it may blast again
  // Toughness
  float hp = 0.0f;            // health left (the host's pd_drone_health at take-off)
  bool blown = false;         // prop_explode made: it goes (PdDroneOwnerTick sees it gone)
};
inline Brain g_brain;

// ---- How its fire looks (every PC) ----------------------------------------------------
// Both modes fire the Laser's blast (pulses): Patrol and Guard have their own damage, rate
// and accuracy (the stream Patrol had was dropped after the second hands-on). Each PC draws
// them from its own copy of the drone to its own copy of the target, as beams of our own
// (the Phantom's rays' way: beam_render in the player's render), in the drone's colour.
constexpr float kBlastRange = 1500.0f;   // a blast's reach
constexpr float kPulseSpeed = 45.0f;     // units a 60th a blast's streak travels
constexpr float kPulseLength = 90.0f;    // a blast's streak
// Orange-red. The beam texture's glow is blue: the amber (0xFFA020) turned it green at the
// edges (the user's hands-on); with less green in the colour the glow stays warm.
constexpr uint32_t kBeamColour = 0xFF5A1E;
constexpr int kPulseWidth = 150;        // % of the Laser's beam widths
constexpr uint32_t kFuncSound = 0x3A;    // funcdef +0x3A: the shot's sound (u16)

struct Pulse {
  pl::Vec from{}, to{};    // a miss: `to` is past the target, beside it
  float head = 0.0f;       // how far the streak's head has gone
  bool sounded = false;
};
struct Shown {
  std::vector<Pulse> pulses;
  struct Due {
    std::string target;
    uint8_t miss = 0;
  };
  std::vector<Due> pulses_due;  // blasts still to be made (at the next tick: it needs the drone)
};
inline std::map<std::string, Shown> g_shown;  // by owner
// Where each drone object was at the end of this PC's last frame (PdDroneTick). A new drone
// blows up the old one in laptop_deploy, and on the owner's PC the throw has already moved
// the old object to the launch point by then: the blast goes here instead.
inline std::map<uint32_t, pl::Vec> g_last_pos;  // by object

constexpr int kBeams = 24;
constexpr uint32_t kBeamSize = 44;       // struct beam (pd_ricochet.h kBeamSize)
inline uint32_t g_beam_pool = 0;
inline uint32_t BeamAt(int i) { return g_beam_pool + uint32_t(i) * kBeamSize; }
inline bool IsBeam(uint32_t beam) { return g_beam_pool && beam >= g_beam_pool && beam < BeamAt(kBeams); }

// ---- This PC's own drone (the owner's side) --------------------------------------------
enum class Mode : uint8_t { kPatrol = 0, kGuard = 1 };

struct Mine {
  uint32_t prop = 0, obj = 0;  // 0 = no drone out
  Mode mode = Mode::kPatrol;    // the drone's mode (Change Mode switches it; a new drone keeps it)
  uint32_t throws = 0;          // counts the throws (a new throw may reuse the object)
  bool flown = false;           // the brain has ended the out drone's flight
  bool press = false;           // a Change Mode press waiting for the player tick
  bool remove = false;          // the empty Drone leaves the inventory (PdDroneTick)
  bool owned = false;           // this player had the Drone (since it last left)
  float empty_for = 0.0f;       // seconds with no drones left and none out
};
inline Mine g_mine;

// The HUD line (drawn on the UI thread: perfect_dark_app.h DrawDrone).
inline std::atomic<bool> g_hud_on{false};         // this PC's player holds the Drone
inline std::atomic<int> g_hud_mode{0};            // the selected function (Mode)
inline std::atomic<bool> g_hud_out{false};        // a drone of its is out (a throw replaces it)
inline std::atomic<float> g_hud_destroyed{0.0f};  // seconds left to show "DRONE DESTROYED"
inline std::atomic<float> g_hud_none{0.0f};       // seconds left to show "NO DRONE OUT"
inline std::atomic<int> g_hud_left{0};            // drones left (the clip and the reserve)
// Where the drone out is on the screen: shown, through walls, only while the Drone is held.
inline std::mutex g_hud_mutex;
inline pd::cham::Marker g_hud_marker;             // under g_hud_mutex
inline std::atomic<bool> g_hud_marked{false};

// Forget everything (a new level).
inline void Reset() {
  g_goal.clear();
  g_shown.clear();
  g_hits_out.clear();
  g_hits_in.clear();
  g_sparks.clear();
  g_booms.clear();
  g_destroyed_in.clear();
  g_mine = {};
  g_brain = {};
}

}  // namespace pd::drone
