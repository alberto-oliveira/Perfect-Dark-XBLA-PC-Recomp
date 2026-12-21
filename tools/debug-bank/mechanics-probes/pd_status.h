// Status effects: something done to a player for a while, which that player's OWN PC
// applies (docs/research/mechanics-probes.md, items 14 and 15). Another PC asks for one
// with a packet (pd_net_msg.h, channel kChannel) naming the player by gamertag.
//
//   kInvert  the mouse look turns the other way (both axes), for `seconds`
//            (perfect_dark_app.h, the mouse look step)
//   kJam     the gun does not fire, for `seconds`: the trigger given to the gun tick is
//            0 (hook at 0x820F4190, the call to bgun_tick_gameplay; it also sends the
//            shots to the other PCs, so none go out)
//   kBlind   a white flash over the picture, for `seconds` (full for the first half,
//            then fading) (perfect_dark_app.h DrawStatusBlind)
//   kShield  `amount` shield added at once (chr_set_shield, as Chronos' stolen time):
//            life steal is a kShield sent to the shooter's own PC
//   kSize    the player's size times `amount` for `seconds`: applied by EVERY PC (each
//            draws that player's model scaled: chr+0x20 model, +0x14 scale), and by the
//            player's own PC to its eye height too (main.cpp PdSizeTick)
//   kDamage  `amount` damage at once, credited to `owner` (a kill is theirs): what a chain
//            hit sends to each player it jumps to (main.cpp PdChainHit)
//
// A packet: {u8 type, f32 seconds, f32 amount, u8 name length, the target's gamertag,
// then (when there is one) u8 owner length, the owner's gamertag}.
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "pd_motion.h"  // PutF32 / GetF32, LocalName

namespace pd::status {

constexpr uint8_t kChannel = 4;  // pd_net_msg.h channel

enum Type : uint8_t { kInvert = 1, kJam = 2, kBlind = 3, kShield = 4, kSize = 5, kDamage = 6 };

struct Request {
  uint8_t type = 0;
  float seconds = 0;
  float amount = 0;
  std::string target;
  std::string owner;  // who is credited (kDamage); empty for the others
};

inline std::vector<uint8_t> Encode(const Request& r) {
  std::vector<uint8_t> out{r.type};
  pd::motion::PutF32(out, r.seconds);
  pd::motion::PutF32(out, r.amount);
  out.push_back(uint8_t(r.target.size()));
  out.insert(out.end(), r.target.begin(), r.target.end());
  if (!r.owner.empty()) {
    out.push_back(uint8_t(r.owner.size()));
    out.insert(out.end(), r.owner.begin(), r.owner.end());
  }
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Request* r) {
  if (in.size() < 10 || in.size() < 10u + in[9]) return false;
  r->type = in[0];
  r->seconds = pd::motion::GetF32(in.data() + 1);
  r->amount = pd::motion::GetF32(in.data() + 5);
  r->target.assign(in.begin() + 10, in.begin() + 10 + in[9]);
  const size_t at = 10u + in[9];  // the owner, if the packet has one
  r->owner.clear();
  if (in.size() > at && in.size() >= at + 1 + in[at]) r->owner.assign(in.begin() + at + 1, in.begin() + at + 1 + in[at]);
  return true;
}

// Sizes are kept by every PC, for any player (by gamertag).
struct Size {
  std::string name;
  float factor = 1.0f;
  float left60 = 0;
};
inline std::vector<Size> g_sizes;
inline void ApplySize(const Request& r) {
  for (Size& z : g_sizes) {
    if (z.name == r.target) {
      z.factor = r.amount;
      z.left60 = r.seconds * 60.0f;
      return;
    }
  }
  g_sizes.push_back({r.target, r.amount, r.seconds * 60.0f});
}

// ---- This PC's player's effects (game thread, except the atomics) --------------------
struct State {
  float invert60 = 0, jam60 = 0, blind60 = 0, blind_total60 = 0;
  float shield_due = 0;  // added on the next tick (main.cpp)
  // Damage to take on the next tick, each credited to its owner (main.cpp PdStatusTick).
  std::vector<std::pair<float, std::string>> damage_due;
};
inline State g_state;
// Read by the input thread (mouse look) and the UI thread (the flash).
inline std::atomic<bool> g_invert{false};
inline std::atomic<bool> g_jammed{false};
inline std::atomic<float> g_blind_alpha{0.0f};

inline void Apply(const Request& r) {
  State& s = g_state;
  const float t60 = r.seconds * 60.0f;
  switch (r.type) {
    case kInvert: s.invert60 = std::max(s.invert60, t60); break;
    case kJam: s.jam60 = std::max(s.jam60, t60); break;
    case kBlind:
      s.blind60 = std::max(s.blind60, t60);
      s.blind_total60 = std::max(s.blind_total60, s.blind60);
      break;
    case kShield: s.shield_due += r.amount; break;
    case kDamage: s.damage_due.emplace_back(r.amount, r.owner); break;
    default: break;
  }
}

// Once a frame (real time: a slowed player's effects don't last longer). `alive` false
// clears every effect (a death ends them).
inline void Tick(float dt60, bool alive) {
  State& s = g_state;
  if (!alive) s = {};
  s.invert60 = std::max(0.0f, s.invert60 - dt60);
  s.jam60 = std::max(0.0f, s.jam60 - dt60);
  s.blind60 = std::max(0.0f, s.blind60 - dt60);
  if (s.blind60 <= 0.0f) s.blind_total60 = 0;
  g_invert = s.invert60 > 0.0f;
  g_jammed = s.jam60 > 0.0f;
  // Full white for the first half, then fading out.
  g_blind_alpha = s.blind_total60 > 0.0f ? std::min(1.0f, 2.0f * s.blind60 / s.blind_total60) : 0.0f;
}

// The mouse look's sign (perfect_dark_app.h).
inline float LookSign() { return g_invert.load() ? -1.0f : 1.0f; }

}  // namespace pd::status
