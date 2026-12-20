// A drone (docs/research/mechanics-probes.md "Drone"): probe code (TEMP_DRONE).
//
// The carrier is the Laptop Gun's sentry (an autogun object, type 13), which already has
// what a drone needs: one per player (a new throw blows up the old one), its own
// targeting and firing (only the owner's copy picks a target and does damage, the other
// PCs' copies follow its aim and firing), damage taken from shots (obj +0x4C, destroyed
// at +0x4E, 1000 for a sentry) and a lock range (aimdist +0x84: enemies farther away, on
// the floor plan, are not engaged).
//
// What the game does not do is move a sentry. The owner's PC decides where its drone goes
// and sends each move {owner, point, speed} (pd_net_msg.h, channel kChannel); every PC
// (the owner's too) moves its own copy there in a straight line at that speed: the
// position, an upright rotation, then obj_onmoved(obj, geometry, rooms) (sub_822123D0,
// N64 propobj.c), which finds the rooms the object is in from its position.
//
// A drone is named by its owner's gamertag: the sentry's owner bits (obj +0x40 >> 28) are
// the owner's player number ON THAT PC (the host's sentry is slot 0 on the host, slot 1
// on a client: drone-probe), so they cannot name it in a packet.
//
// A packet: {u8 snap, f32 x y z, f32 speed, the owner's gamertag}. snap = jump there at once.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "pd_motion.h"  // PutF32 / GetF32

namespace pd::drone {

constexpr uint8_t kChannel = 7;  // pd_net_msg.h channel

// Object fields (N64 struct defaultobj / autogunobj).
constexpr uint8_t kObjTypeAutogun = 13;
constexpr uint32_t kObjType = 0x03;       // u8
constexpr uint32_t kObjFlags = 0x08;      // u32
constexpr uint32_t kObjRealRot = 0x1C;    // f32[3][3]
constexpr uint32_t kObjHidden = 0x40;     // u32, owner bits >> 28
constexpr uint32_t kObjProjectile = 0x48; // the flight record while thrown
constexpr uint32_t kObjDamage = 0x4C;     // s16
constexpr uint32_t kObjMaxDamage = 0x4E;  // s16
constexpr uint32_t kGunFiring = 0x5E;     // s8
constexpr uint32_t kGunAimDist = 0x84;    // f32
constexpr uint32_t kGunTarget = 0xA4;     // the prop it aims at (owner's copy only)

struct Move {
  std::string owner;
  uint8_t snap = 0;
  float x = 0, y = 0, z = 0;
  float speed = 0;  // units a frame (60 a second)
};

inline std::vector<uint8_t> Encode(const Move& m) {
  std::vector<uint8_t> out{m.snap};
  for (float f : {m.x, m.y, m.z, m.speed}) pd::motion::PutF32(out, f);
  out.insert(out.end(), m.owner.begin(), m.owner.end());
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Move* m) {
  if (in.size() < 17) return false;
  m->snap = in[0];
  m->x = pd::motion::GetF32(in.data() + 1);
  m->y = pd::motion::GetF32(in.data() + 5);
  m->z = pd::motion::GetF32(in.data() + 9);
  m->speed = pd::motion::GetF32(in.data() + 13);
  m->owner.assign(in.begin() + 17, in.end());
  return true;
}

// Where each owner's drone is heading on this PC.
struct Goal {
  bool active = false;
  float x = 0, y = 0, z = 0;
  float speed = 0;
  bool snap = false;
};
inline std::map<std::string, Goal> g_goal;

}  // namespace pd::drone
