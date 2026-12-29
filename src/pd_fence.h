// Perfect Dark XBLA PC Recomp - the Thunder Fence, custom weapon 0x4B. The game calls it the
// "Arclight MKII" (its name since 2026-12-27); the code, its settings and files keep the old name.
//
//   - 1st function, Emitter: fires a small mine that sticks to a wall, a floor or a ceiling and raises
//     an antenna; it shocks an enemy it passes. Emitters of one owner that are near each other, with
//     nothing between them, join antenna to antenna by an electric beam. It stops enemies' bodies and
//     shocks them back; its owner and teammates walk through, and shots pass both ways. It stops only
//     who touches it: whoever is all above or below it gets by.
//   - 2nd function, Overload: the antennas pull lightning down, each emitter sends out a wave and
//     explodes. It hits the enemies beside the beams and the emitters, and jumps on from enemy to
//     enemy. With no emitter out it fires one that goes off where it lands.
//   - An owner has three out, a clip's worth. A fourth shot blows up the three before it, as a second
//     Laptop Gun does the first. One also blows up when it is shot to pieces, or with time.
//
// (In the code an emitter is a "node", its name before the user's first hands-on.)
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
inline const char* const kNodeName = "Emitter";
inline const char* const kOverloadName = "Overload";
inline const char* const kNodesName = "Arclight Emitters";

// ---- The rules (the host's, pd_fence_* in mod_settings.toml) ---------------------------------
struct Rules {
  int reach = 600;           // nodes this near each other join
  int nodes = 3;             // the most one owner has out: one more blows up the others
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
  float blast = 1.5f;        // what an emitter does to enemies as it blows up without an Overload
  int blast_reach = 130;     // to those this near
  int stops = 0;             // whom fences stop: 0 = enemies, 1 = everyone but their owner, 2 = everyone
  bool glass = true;         // a pane of glass stops the fences, the lightning and the blasts
  int clip = 3;
  int carry_most = 12;       // nodes a player can carry, the clip's included
  int pickup_nodes = 3;
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.reach, 1), f(r.nodes, 1), f(r.touch, 100), f(r.touch_every, 100), f(r.push, 1);
  f(r.overload, 100), f(r.beside, 1), f(r.jumps, 1), f(r.jump_reach, 1), f(r.jump_keeps, 1);
  f(r.node_hits, 1), f(r.node_life, 1), f(r.blast, 100), f(r.blast_reach, 1), f(r.stops, 1), f(r.glass, 1);
  f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_nodes, 1);
}
constexpr uint32_t kBlobKey = 0x46454E43;  // "FENC"
constexpr uint8_t kBlobVersion = 3;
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
constexpr float kTall = 30.5f;        // its antenna's tip, where the beams start, is this far out of the wall
constexpr float kTargetRadius = 16.0f;  // a shot this near it (from its foot to its tip) hits it
constexpr float kWait60 = 24.0f;      // between two shots

struct Node {
  std::string owner;
  uint16_t id = 0;          // its owner's PC's count of messages: with `owner` it names the node
  pl::Vec from{}, foot{};   // where it was fired from, and where it sticks
  pl::Vec up{};             // the way its antenna points: straight out of the wall or the floor
  pl::Vec at{};             // the antenna's tip
  float flight60 = 0.0f;    // how long it flies, 60ths of a second
  float age60 = 0.0f;       // since it was fired
  int hits = 0;
  bool discharges = false;  // an Overload's: it goes off where it lands
  bool stuck() const { return age60 >= flight60; }
};
inline std::vector<Node> g_nodes;  // of everyone, the oldest first

inline float Dist(pl::Vec a, pl::Vec b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

// One fence: the beam between the antennas of two nodes of `owner`. It is `kThick` high.
constexpr float kThick = 14.0f;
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
    f.bottom[e] = ends[e]->at.y - kThick * 0.5f;
    f.top[e] = ends[e]->at.y + kThick * 0.5f;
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
  if (feet > f.top[0] + (f.top[1] - f.top[0]) * k || head < f.bottom[0] + (f.bottom[1] - f.bottom[0]) * k) return false;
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
  kFired = 1,     // `owner` fired node `id` from `a` to its foot `b` (value 1: it discharges there)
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
  pl::Vec a{}, b{}, up{};  // (`up`: a fired node's)
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind};
  for (const uint16_t v : {m.id, m.value, m.number}) out.push_back(uint8_t(v >> 8)), out.push_back(uint8_t(v));
  for (const float v : {m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z, m.up.x, m.up.y, m.up.z}) netmsg::PutF32(out, v);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.who);
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 1 + 3 * 2 + 9 * 4;
  if (in.size() < kNames + 3 || in[0] < kFired || in[0] > kFizzled) return false;
  m->kind = Kind(in[0]);
  size_t at = 1;
  for (uint16_t* v : {&m->id, &m->value, &m->number}) *v = uint16_t(in[at] << 8 | in[at + 1]), at += 2;
  for (float* v : {&m->a.x, &m->a.y, &m->a.z, &m->b.x, &m->b.y, &m->b.z, &m->up.x, &m->up.y, &m->up.z}) {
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
constexpr uint32_t kDrumPart = 0x2A;                       // the magazine in the gun (a reload hides it)
constexpr pd::player::Vec kBodyOrigin{0.0f, -4.0f, -17.0f}, kForkOrigin{0.0f, 5.8f, 4.5f};  // where each joint is
constexpr pd::player::Vec kNodeOrigin{5.1f, 0.0f, -2.6f};
constexpr float kMinesAt[3] = {-9.2f, -3.4f, 2.4f}, kMinePitch = 5.8f;  // its mines, along the gun: the last one goes first
constexpr float kMinesOut = 9.6f, kMinesHigh = 2.7f;       // and where their lamps are
constexpr pd::player::Vec kForkTip{1.5f, 2.95f, 39.4f};    // the left rail's electrode; the right one's: -x
constexpr float kPower60 = 26.0f, kKick60 = 14.0f;
struct Gun {
  float slide = 0.0f;     // how far its mines have moved up, mesh units
  bool known = false;     // it has been set once
  float power60 = 0.0f;   // after a reload: the arc that runs from the magazine to the rails' tips
  float kick60 = 0.0f;    // after a shot
  bool reloading = false;
};
inline Gun g_gun;
// How far the mines want to move up with `cells` left, so that the next one is where the last one was.
inline float MineSlide(int cells) { return kMinePitch * float(3 - std::clamp(cells, 1, 3)); }

// A node in the world, on a lathe: {how far out of the wall, its radius, how far down its skin (0 to 1)}.
// Its skin is texture kNodeSkin, make_fence.py's NODE. From the ring kLid on it is the antenna, which
// rises once the mine sticks.
constexpr uint32_t kNodeSkin = 0xD91;
constexpr float kNodeShape[][3] = {{0.0f, 11.0f, 0.01f}, {0.6f, 13.0f, 0.04f}, {4.0f, 13.0f, 0.26f}, {4.8f, 11.6f, 0.29f}, {4.8f, 11.6f, 0.31f},
                                   {6.4f, 9.6f, 0.42f},  {7.8f, 5.6f, 0.54f},  {7.8f, 5.6f, 0.56f},  {8.4f, 4.2f, 0.64f},  {8.4f, 2.0f, 0.67f},
                                   {14.0f, 1.6f, 0.72f}, {14.2f, 2.6f, 0.74f}, {16.4f, 2.6f, 0.77f}, {16.6f, 1.1f, 0.78f}, {28.6f, 0.8f, 0.88f},
                                   {28.8f, 1.8f, 0.91f}, {30.5f, 2.5f, 0.94f}, {32.4f, 1.8f, 0.97f}, {33.4f, 0.1f, 0.99f}};
constexpr float kLid = 8.4f, kRise60 = 14.0f;

// Where a node fired now would land, and which of this player's nodes it would join (their own screen only).
struct Preview {
  bool on = false;
  pd::player::Vec foot, up, at;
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
struct Blast {  // a node that blows up: by itself, or (`strike`) by the lightning its antenna pulls down
  pl::Vec at{}, foot{}, up{};
  float sky = 0.0f;  // how far above its tip the lightning starts: the ceiling, or high in the air
  bool strike = false, against_us = false;
  uint32_t seed = 0;
  float age60 = 0.0f;
};
constexpr float kBlast60 = 44.0f, kStrike60 = 7.0f;  // how long all of it lasts; the explosion comes this long after the strike
constexpr float kSkyMost = 700.0f;
inline std::vector<Blast> g_blasts;

inline void Reset() {
  g_nodes.clear();
  g_fences.clear();
  g_bolts.clear();
  g_dying.clear();
  g_blasts.clear();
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
