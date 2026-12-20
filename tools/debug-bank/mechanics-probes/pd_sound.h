// Sounds at a point, heard by every PC (docs/research/mechanics-probes.md, item 12).
//
// The game plays a sound in the world with ps_create (sub_8222B0E8, N64 propsnd.c): the
// sound fades with the distance from the listener and is muffled through walls (the rooms
// it starts in). A bullet's impact (sub_821F8A50) plays its ricochet this way, with no
// prop, only a position and its rooms.
//
// The PC that makes the sound plays it itself and sends {sound, position} to every other
// PC (pd_net_msg.h, channel kChannel), which play it at the same point (main.cpp
// PdPlaySoundAt). Nothing is sent back: a sound is only heard.
//
// A packet: {u16 sound, f32 x y z}.
#pragma once

#include <cstdint>
#include <vector>

#include "pd_motion.h"  // PutF32 / GetF32

namespace pd::sound {

constexpr uint8_t kChannel = 5;  // pd_net_msg.h channel

// Some of the game's sound numbers (the ricochets, sub_8222A4C8 picks one of 0x80B0-0x80B5).
constexpr uint16_t kRicochet = 0x80B0;

struct At {
  uint16_t sound = 0;
  float x = 0, y = 0, z = 0;
};

inline std::vector<uint8_t> Encode(const At& a) {
  std::vector<uint8_t> out{uint8_t(a.sound >> 8), uint8_t(a.sound)};
  for (float f : {a.x, a.y, a.z}) pd::motion::PutF32(out, f);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, At* a) {
  if (in.size() < 14) return false;
  a->sound = uint16_t(in[0] << 8 | in[1]);
  a->x = pd::motion::GetF32(in.data() + 2);
  a->y = pd::motion::GetF32(in.data() + 6);
  a->z = pd::motion::GetF32(in.data() + 10);
  return true;
}

}  // namespace pd::sound
