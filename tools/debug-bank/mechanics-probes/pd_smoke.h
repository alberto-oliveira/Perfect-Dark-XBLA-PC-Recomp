// Smoke at a point, seen by every PC (docs/research/mechanics-probes.md, item 11).
//
// The game makes smoke with smoke_create_simple(pos, rooms, type) (sub_821601C0, which
// goes on to smoke_create sub_8215FC78; N64 smoke.c): an explosion makes its smoke this
// way. Smoke is only drawn: each PC makes its own, so the PC that makes a smoke makes it
// itself and sends {type, position} to every other PC (pd_net_msg.h, channel kChannel),
// which make it at the same point (main.cpp PdSmokeAt).
//
// The game's tables: the smoke types (g_SmokeTypes) are 36-byte rows at 0x825CD3E8; the
// smokes are 1612 bytes each, `count` at 0x8262E2C8 and the array's pointer at 0x8262E2CC.
//
// A packet: {u8 type, f32 x y z}.
#pragma once

#include <cstdint>
#include <vector>

#include "pd_motion.h"  // PutF32 / GetF32

namespace pd::smoke {

constexpr uint8_t kChannel = 6;  // pd_net_msg.h channel

constexpr uint32_t kTypes = 0x825CD3E8;
constexpr uint32_t kTypeSize = 36;
constexpr uint32_t kCount = 0x8262E2C8;
constexpr uint32_t kArrayPtr = 0x8262E2CC;
constexpr uint32_t kSmokeSize = 1612;

struct At {
  uint8_t type = 0;
  float x = 0, y = 0, z = 0;
};

inline std::vector<uint8_t> Encode(const At& a) {
  std::vector<uint8_t> out{a.type};
  for (float f : {a.x, a.y, a.z}) pd::motion::PutF32(out, f);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, At* a) {
  if (in.size() < 13) return false;
  a->type = in[0];
  a->x = pd::motion::GetF32(in.data() + 1);
  a->y = pd::motion::GetF32(in.data() + 5);
  a->z = pd::motion::GetF32(in.data() + 9);
  return true;
}

}  // namespace pd::smoke
