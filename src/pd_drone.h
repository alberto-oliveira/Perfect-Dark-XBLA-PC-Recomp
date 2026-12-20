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

#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "pd_net_msg.h"
#include "pd_player.h"

namespace pd::drone {

namespace pl = pd::player;

constexpr uint8_t kChannel = 7;      // pd_net_msg.h channel
constexpr uint16_t kModel = 0x1A0;   // MODEL_CHREYESPY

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
  kMove = 1,  // {owner, snap, x y z, speed}: every PC moves its copy toward the point
};

struct Move {
  std::string owner;
  uint8_t snap = 0;  // jump there at once
  float x = 0, y = 0, z = 0;
  float speed = 0;   // units a frame (60 a second)
};

inline std::vector<uint8_t> EncodeMove(const Move& m) {
  std::vector<uint8_t> out{kMove};
  netmsg::PutName(out, m.owner);
  out.push_back(m.snap);
  for (float f : {m.x, m.y, m.z, m.speed}) netmsg::PutF32(out, f);
  return out;
}
inline bool DecodeMove(const std::vector<uint8_t>& in, Move* m) {
  size_t at = 1;
  if (!netmsg::GetName(in, &at, &m->owner) || in.size() < at + 17) return false;
  m->snap = in[at];
  m->x = netmsg::GetF32(in.data() + at + 1);
  m->y = netmsg::GetF32(in.data() + at + 5);
  m->z = netmsg::GetF32(in.data() + at + 9);
  m->speed = netmsg::GetF32(in.data() + at + 13);
  return true;
}

// ---- State on every PC -----------------------------------------------------------------
// Where each owner's drone is heading on this PC.
struct Goal {
  bool active = false;
  float x = 0, y = 0, z = 0;
  float speed = 0;
  bool snap = false;
};
inline std::map<std::string, Goal> g_goal;

// Forget everything (a new level).
inline void Reset() { g_goal.clear(); }

}  // namespace pd::drone
