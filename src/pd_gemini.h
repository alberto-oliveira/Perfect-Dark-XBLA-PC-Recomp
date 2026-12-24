// Gemini: a custom weapon that binds two lives (docs/plans/gemini.md).
//
// Two bound fighters share the damage they take: a part of whatever hurts one (any weapon,
// any attacker, explosions, poison) also reaches the other. That second damage is an ECHO,
// and echoes never echo again.
//
// Who does what (online every player's health lives on their own PC, and the simulants' on
// the host):
//   - Each PC watches the lives it RUNS: its own player's, and on the host the simulants'.
//     Each frame a watched life (health + shield) is compared with the frame before. A drop is
//     the damage taken, whatever its source, so no weapon needs a hook of its own.
//   - A drop on a bound fighter is sent to every PC as an Echo message; the PC that runs the
//     other fighter deals it to them.
//   - An echo's own damage must not count as a new drop: the life is read again right after
//     dealing it, and the comparison goes on from there.
//
// Fighters are named in the messages, because player numbers differ between PCs (each PC puts
// its own player first): a player by gamertag, a simulant by "#" and its multiplayer number.
//
// Messages can arrive twice (pd_net_msg.h), so each Echo has a number, and a bond remembers
// the ones it has dealt.
//
// Header-only, like the other weapons' files. The game calls are in main.cpp ("Gemini").
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "pd_net_msg.h"
#include "pd_player.h"

namespace pd::gemini {

constexpr uint8_t kChannel = 8;           // pd_net_msg.h
constexpr uint32_t kChrShield = 0x180;    // f32 chr->cshield (8 = full)
constexpr uint32_t kPlayerHealth = 228;   // f32 player->bondhealth (1 = full)
constexpr float kFullHealth = 8.0f;       // a full health, in damage
constexpr float kSmallest = 0.01f;        // a smaller drop is rounding, not damage

struct Rules {
  float share = 0.5f;      // how much of the damage taken the other one also gets
  float seconds = 15.0f;   // how long a bond lasts
};
inline Rules g_rules;

// ---- A bond --------------------------------------------------------------------------
// One per owner (whoever tied it), and a fighter is in one bond at most.
struct Bond {
  uint16_t id = 0;        // its owner's count of bonds: tells an old bond's late messages apart
  std::string owner;
  std::string a, b;       // the two bound fighters
  float left60 = 0.0f;    // 60ths of a second left
  std::set<std::pair<std::string, uint16_t>> dealt;  // the echoes already dealt here (whose, number)

  bool Has(const std::string& who) const { return who == a || who == b; }
  const std::string& Other(const std::string& who) const { return who == a ? b : a; }
};
inline std::map<std::string, Bond> g_bonds;  // by owner, the same on every PC

inline Bond* BondOf(const std::string& who) {
  for (auto& [owner, bond] : g_bonds) {
    if (bond.Has(who)) return &bond;
  }
  return nullptr;
}

// ---- The lives this PC runs ----------------------------------------------------------
struct Life {
  uint32_t chr = 0;     // whose reading this is (another chr = start afresh)
  bool alive = false;
  float value = 0.0f;   // health + shield, in damage (8 + 8 = full)
};
inline std::map<std::string, Life> g_lives;  // by fighter's name

inline uint16_t g_next_bond = 1;
inline uint16_t g_next_echo = 1;

inline void Reset() {
  g_bonds.clear();
  g_lives.clear();
}

// ---- Messages ------------------------------------------------------------------------
enum Kind : uint8_t { kBond = 1, kEcho = 2 };

struct Message {
  uint8_t kind = 0;
  uint16_t bond = 0;      // Bond::id
  std::string owner;      // the bond's owner
  std::string a, b;       // Bond: the two fighters. Echo: a = who was hurt, b = who gets the echo
  uint16_t number = 0;    // Echo: its number, counted by the PC that runs `a`
  float value = 0.0f;     // Bond: its seconds. Echo: the damage
};

inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, uint8_t(m.bond >> 8), uint8_t(m.bond), uint8_t(m.number >> 8), uint8_t(m.number)};
  netmsg::PutF32(out, m.value);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.a);
  netmsg::PutName(out, m.b);
  return out;
}

inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  if (in.size() < 9) return false;
  m->kind = in[0];
  m->bond = uint16_t(in[1] << 8 | in[2]);
  m->number = uint16_t(in[3] << 8 | in[4]);
  m->value = netmsg::GetF32(&in[5]);
  size_t at = 9;
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->a) && netmsg::GetName(in, &at, &m->b);
}

inline std::vector<Message> g_inbox;  // received, waiting for this frame's PdGeminiTick

}  // namespace pd::gemini
