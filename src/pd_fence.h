// Perfect Dark XBLA PC Recomp - the Thunder Fence, custom weapon 0x4B.
//
//   - 1st function, Node: fires a spike that sticks in a wall, a floor or a ceiling, and shocks an
//     enemy it passes. Nodes of one owner that are near each other, with nothing between them, join
//     into an electric fence. It stops enemies' bodies and shocks them back; its owner and
//     teammates walk through, and shots pass both ways.
//   - 2nd function, Overload: lightning runs along all the owner's fences, hits the enemies beside
//     them and jumps on from enemy to enemy. The nodes burn out. With no node out it fires one that
//     discharges where it lands.
//   - Anyone can shoot a node to pieces. It also burns out with time, or when its owner has too many.
//
// The Devastator's body (its skeleton, animations and reload) on the DY357's rules; the trigger is
// ours, as the PSG's is (pd_psg.h).
//
// A node is not a game object: every PC keeps the same list of them (g_nodes) from the same messages,
// and works out by itself which ones join (Link). So all PCs agree on where the fences are.
// Each PC stops its own player at them (Clip) and tells the others; the host does it for the simulants.
//
// Header-only, C++17. The game glue is in main.cpp, "The Thunder Fence".
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "pd_net_msg.h"
#include "pd_player.h"
#include "pd_psg.h"

namespace pd::fence {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x4B;    // pd_custom_weapons.h: a key card's number (solo only)
constexpr uint8_t kChannel = 13;     // pd_net_msg.h
constexpr uint8_t kDevastator = 23;  // the weapon whose body and reload it has
constexpr uint32_t kAmmoType = 0x1E; // no weapon uses it

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextNode = 0x4CCD;
constexpr uint16_t kTextOverload = 0x4CCE;
constexpr uint16_t kTextNodes = 0x4CCF;
inline const char* const kNodeName = "Node";
inline const char* const kOverloadName = "Overload";
inline const char* const kNodesName = "Fence Nodes";

// ---- The rules (the host's, pd_fence_* in mod_settings.toml) ---------------------------------
struct Rules {
  int reach = 600;           // nodes this near each other join
  int nodes = 4;             // the most one owner has out: one more burns out the oldest
  int height = 200;          // how far a fence reaches up from the floor
  float touch = 1.5f;        // what the fence does to an enemy who touches it (full health = 8)
  float touch_every = 0.75f; // once in this many seconds
  int push = 6;              // how hard it shocks them back (0 = not)
  float overload = 5.0f;     // the lightning's damage
  int beside = 150;          // to enemies this near a fence
  int jumps = 3;             // then it jumps on, from each to the next one
  int jump_reach = 400;      // this far
  int jump_keeps = 65;       // each jump keeps this much of the damage, percent
  int node_hits = 3;         // shots a node takes
  int node_life = 45;        // and how long it lasts, seconds
  int stops = 0;             // whom fences stop: 0 = enemies, 1 = everyone but their owner, 2 = everyone
  int clip = 8;
  int carry_most = 24;       // nodes a player can carry, the clip's included
  int pickup_nodes = 8;
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.reach, 1), f(r.nodes, 1), f(r.height, 1), f(r.touch, 100), f(r.touch_every, 100), f(r.push, 1);
  f(r.overload, 100), f(r.beside, 1), f(r.jumps, 1), f(r.jump_reach, 1), f(r.jump_keeps, 1);
  f(r.node_hits, 1), f(r.node_life, 1), f(r.stops, 1);
  f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_nodes, 1);
}
constexpr uint32_t kBlobKey = 0x46454E43;  // "FENC"
constexpr uint8_t kBlobVersion = 1;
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
inline uint32_t g_func_node = 0, g_func_overload = 0;

inline int SpareMost() { return std::max(0, g_rules.carry_most - g_rules.clip); }
inline void ApplyCapacity(uint8_t* base) {
  pl::StoreU32(base, psg::kAmmoTypes + kAmmoType * psg::kAmmoTypeSize, uint32_t(SpareMost()));
}

// ---- The nodes -----------------------------------------------------------------------------------
constexpr float kFlight = 4200.0f;    // how fast a node flies, units a second
constexpr float kRange = 3000.0f;     // and how far at most
constexpr float kStick = 9.0f;        // its middle stays this far out of the wall
constexpr float kTargetRadius = 18.0f;  // a shot this near its middle hits it
constexpr float kWait60 = 24.0f;      // between two shots

struct Node {
  std::string owner;
  uint16_t id = 0;          // its owner's PC's count of messages: with `owner` it names the node
  pl::Vec from{}, at{};     // where it was fired from, and where it sticks
  pl::Vec dir{};            // the way it flew: into the wall
  float floor = 0.0f;       // the height of the floor under it
  float flight60 = 0.0f;    // how long it flies, 60ths of a second
  float age60 = 0.0f;       // since it was fired
  int hits = 0;
  bool discharges = false;  // an Overload's: it goes off where it lands
  bool stuck() const { return age60 >= flight60; }
};
inline std::vector<Node> g_nodes;  // of everyone, the oldest first

inline float Dist(pl::Vec a, pl::Vec b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

// One fence: between two nodes of `owner`. A curtain that hangs from the line between them down to
// the floor, and stands `height` up from the floor.
struct Fence {
  std::string owner;
  uint16_t ids[2] = {};
  pl::Vec a{}, b{};
  float bottom[2] = {}, top[2] = {};  // at a and at b
  bool against_us = false;            // it stops this PC's player
  float age60 = 0.0f;                 // it has stood for this long
  float flash60 = 0.0f;               // somebody touched it a moment ago
  uint32_t seed = 0;
};
inline std::vector<Fence> g_fences;

inline void Shape(Fence& f, const Node& a, const Node& b) {
  const Node* ends[2] = {&a, &b};
  f.a = a.at;
  f.b = b.at;
  for (int e = 0; e < 2; ++e) {
    f.bottom[e] = ends[e]->floor;
    f.top[e] = std::max(ends[e]->at.y, ends[e]->floor + float(g_rules.height));
  }
}

// ---- Stopping a body --------------------------------------------------------------------------------
constexpr float kBody = 34.0f;   // a fighter's middle stays this far from a fence
constexpr float kEnds = 14.0f;   // and is stopped this far past its ends too

// How far a fighter's middle is from a fence, seen from above, on which side (the sign), and where
// along it (0 = a, 1 = b). False: the fence is level with a point, so it stops nobody.
inline bool Beside(const Fence& f, float x, float z, float* side, float* along, float* length) {
  const float dx = f.b.x - f.a.x, dz = f.b.z - f.a.z, l = std::hypot(dx, dz);
  if (l < 20.0f) return false;
  *length = l;
  *along = ((x - f.a.x) * dx + (z - f.a.z) * dz) / (l * l);
  *side = ((x - f.a.x) * dz - (z - f.a.z) * dx) / l;
  return true;
}

// Takes the part of a move (`mx`, `mz`) of somebody at `x`, `z`, from `feet` to `head`, that would
// carry them into or through the fence; the rest is left, so they slide along it. Whoever is
// already in it can always walk out on the side they are on. True: it stopped them.
inline bool Clip(const Fence& f, float x, float z, float feet, float head, float* mx, float* mz) {
  float side, along, length;
  if (!Beside(f, x, z, &side, &along, &length)) return false;
  const float nx = (f.b.z - f.a.z) / length, nz = -(f.b.x - f.a.x) / length;  // towards the positive side
  const float into = *mx * nx + *mz * nz, sign = side < 0.0f ? -1.0f : 1.0f;
  const float now = side * sign, then = now + into * sign;  // how far off, before and after the move
  const float keep = std::min(now, kBody);
  if (then >= keep) return false;
  // Where along the fence it would be reached.
  const float t = now > kBody ? std::clamp((now - kBody) / (now - then), 0.0f, 1.0f) : 0.0f;
  const float ax = (f.b.x - f.a.x) / length, az = (f.b.z - f.a.z) / length;
  const float at = along + (*mx * ax + *mz * az) * t / length, past = kEnds / length;
  if (at < -past || at > 1.0f + past) return false;
  const float k = std::clamp(at, 0.0f, 1.0f);
  if (feet > f.top[0] + (f.top[1] - f.top[0]) * k || head < f.bottom[0] + (f.bottom[1] - f.bottom[0]) * k - 10.0f) return false;
  const float back = (keep - then) * sign;
  *mx += nx * back;
  *mz += nz * back;
  return true;
}

// ---- The trigger (this PC's player) ----------------------------------------------------------------
enum Order : uint8_t { kNothing = 0, kFireIt = 1, kFireDischarge = 2, kOverloadIt = 3 };
struct Trigger {
  bool was = false;
  float wait60 = 0.0f;  // until the next shot
  Order order = kNothing;
};
inline Trigger g_trigger;

// One look at the trigger: `mine` = this player's nodes that stick, `cells` = in the clip. Returns
// what the gun is told: a click only when the clip is empty, so that it reloads.
inline bool Press(Trigger& t, bool pressed, bool overload, int mine, int cells, bool idle) {
  const bool down = pressed && !t.was;
  t.was = pressed;
  if (!down) return false;
  if (overload && mine > 0) {
    t.order = kOverloadIt;
    return false;
  }
  if (cells <= 0) return true;
  if (!idle || t.wait60 > 0.0f) {  // a held trigger counts once the gun is ready
    t.was = false;
    return false;
  }
  t.order = overload ? kFireDischarge : kFireIt;
  return false;
}

// ---- The messages ------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kFired = 1,     // `owner` fired node `id` from `a` to `b` (value 1: it discharges there)
  kNodeHit = 2,   // `who` shot node `id` of `owner`
  kTouched = 3,   // `who` ran into a fence of `owner` at `a`
  kOverload = 4,  // `owner`'s nodes discharge
  kStruck = 5,    // the lightning of `owner` hits `who`, from `a` to `b`, for `value` (hundredths)
  kFizzled = 6,   // a node of `owner` did not stick, at `a`
};
struct Message {
  Kind kind = kFired;
  uint16_t id = 0, value = 0;
  std::string owner, who;
  pl::Vec a{}, b{};
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind};
  for (const uint16_t v : {m.id, m.value, m.number}) out.push_back(uint8_t(v >> 8)), out.push_back(uint8_t(v));
  for (const float v : {m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z}) netmsg::PutF32(out, v);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.who);
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 1 + 3 * 2 + 6 * 4;
  if (in.size() < kNames + 3 || in[0] < kFired || in[0] > kFizzled) return false;
  m->kind = Kind(in[0]);
  size_t at = 1;
  for (uint16_t* v : {&m->id, &m->value, &m->number}) *v = uint16_t(in[at] << 8 | in[at + 1]), at += 2;
  for (float* v : {&m->a.x, &m->a.y, &m->a.z, &m->b.x, &m->b.y, &m->b.z}) {
    *v = netmsg::GetF32(&in[at]);
    if (!std::isfinite(*v)) return false;
    at += 4;
  }
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->who) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;

// ---- What happened since the last tick, for the tick to deal with ----------------------------------------
// (The hooks that find these can't send messages.)
struct Shot {
  pl::Vec from{}, to{};
  std::string by;
};
inline std::vector<Shot> g_shots;  // shots of the fighters this PC runs: they may hit a node
struct Contact {
  std::string who, owner;
  uint16_t ids[2] = {};
  pl::Vec at{};
  float push_x = 0.0f, push_z = 0.0f;  // away from the fence
};
inline std::vector<Contact> g_contacts;
inline std::map<std::string, float> g_shocked60;  // who was shocked, and how long they are safe from the next one

// Simulants (the host runs them): stopped by a fence, one steps back for a moment.
struct Bot {
  float back60 = 0.0f, back_x = 0.0f, back_z = 0.0f;
  float next60 = 0.0f;  // until it looks again whether to overload
};
inline Bot g_bots[8];
// This PC's player, just shocked back: for a moment the shock moves them, whatever the stick says.
constexpr float kBack60 = 12.0f;
struct Back {
  float left60 = 0.0f, x = 0.0f, z = 0.0f;
  uint32_t frame = 0;  // the last frame it moved them (the walk can ask more than once a frame)
};
inline Back g_back;

// ---- The gun in the hands (make_fence.py; its mesh's coordinates: x = left, y = up, z = forward) ------
constexpr uint32_t kBodyJoint = 33, kForkJoint = 35, kDrumJoint = 37, kNodeJoint = 38;
constexpr uint32_t kDrumPart = 0x2A;                       // the carousel in the gun (a reload hides it)
constexpr pd::player::Vec kBodyOrigin{0.0f, -4.0f, -17.0f}, kForkOrigin{0.0f, 5.8f, 4.5f};  // where each joint is
constexpr pd::player::Vec kDrumOrigin{3.8f, 0.0f, -2.6f}, kNodeOrigin{5.1f, 0.0f, -2.6f};
constexpr pd::player::Vec kDrumAt{10.3f, 0.0f, -2.6f};     // the carousel's middle
constexpr float kNodesAt = 4.9f, kNodesHigh = 3.7f;        // its nodes' tips: how far out, how high
constexpr pd::player::Vec kForkTip{4.2f, 6.2f, 42.4f};     // the left ball of the fork; the right one: -x
constexpr float kPower60 = 26.0f, kKick60 = 14.0f;
struct Gun {
  float turn = 0.0f;      // the carousel's, degrees
  bool known = false;     // it has been set once
  float power60 = 0.0f;   // after a reload: the arc that runs from the carousel to the fork
  float kick60 = 0.0f;    // after a shot
  bool reloading = false;
};
inline Gun g_gun;
// Where the carousel wants to be with `cells` nodes left: the one that goes next (the last) at the gun.
inline float DrumTurn(int cells) { return 180.0f - 45.0f * float(std::clamp(cells, 0, 8) - 1); }

// A node in the world, on a lathe: how far along it (0 = the wall, 1 = the tip), its radius (1 = kNodeWide).
// Its skin is texture kNodeSkin, make_fence.py's NODE.
constexpr uint32_t kNodeSkin = 0xD91;
constexpr float kNodeLong = 24.0f, kNodeWide = 6.0f;
constexpr float kNodeShape[][2] = {{0.0f, 0.25f},  {0.19f, 0.50f}, {0.22f, 0.60f}, {0.29f, 1.00f}, {0.38f, 0.95f},
                                   {0.44f, 0.55f}, {0.50f, 0.55f}, {0.57f, 0.85f}, {0.67f, 0.80f}, {0.73f, 0.50f},
                                   {0.83f, 0.50f}, {0.86f, 0.42f}, {0.95f, 0.36f}, {1.00f, 0.03f}};

// Where a node fired now would land, and which of this player's nodes it would join (their own screen only).
struct Preview {
  bool on = false;
  pd::player::Vec at;
  std::vector<pd::player::Vec> joins;
};
inline Preview g_preview;

// ---- How it looks (each PC's own) ---------------------------------------------------------------------
struct Look {
  uint32_t own = 0x4FA8FF;      // fences this player can walk through
  uint32_t against = 0xFF4A2A;  // fences that stop them
};
inline Look g_look;
struct Bolt {  // the lightning's way to one of its victims; or a node's last spark (a == b)
  pl::Vec a{}, b{};
  float age60 = 0.0f;
  bool against_us = false;
  uint32_t seed = 0;
};
constexpr float kBolt60 = 26.0f;
inline std::vector<Bolt> g_bolts;
struct Dying {  // a fence that overloads
  Fence fence;
  float age60 = 0.0f;
};
constexpr float kDying60 = 30.0f;
inline std::vector<Dying> g_dying;

inline void Reset() {
  g_nodes.clear();
  g_fences.clear();
  g_bolts.clear();
  g_dying.clear();
  g_shots.clear();
  g_contacts.clear();
  g_shocked60.clear();
  g_trigger = {};
  for (Bot& b : g_bots) b = {};
  g_back = {};
  g_gun = {};
  g_preview = {};
  g_seen.clear();
  g_inbox.clear();
}

}  // namespace pd::fence
