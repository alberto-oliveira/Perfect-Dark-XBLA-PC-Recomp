// Perfect Dark XBLA PC Recomp - the PSG (Portable Singularity Generator), custom weapon 0x4A.
//
//   - 1st function, Orb: hold the trigger and a dark orb flies straight ahead. Let go (or it meets
//     a wall) and it stops there. Press again and it comes back, through walls. It hurts each
//     enemy it touches once on the way out and once on the way back.
//   - 2nd function, Collapse: the orb becomes a black hole. It drags everyone near it in, its
//     owner too, then bursts. With no orb out: hold to send one, let go and it collapses there.
//   - An orb costs one cell. Called back, it gives the cell to its owner again; a collapse uses it up.
//
// The Reaper's body (its skeleton, animations and reload) on the DY357's rules, as the Charge Dart
// Rifle does with the FarSight. The gun underneath never fires a shot: the trigger is ours (Press).
//
// The orb is not a game object, only a point that moves by simple rules (Move). Its owner's PC
// decides what happens to it: it finds the walls and the fighters it touches, and tells the others
// when its state changes. In between, every PC moves its own copy by the same rules.
//
// Damage and the pull are the business of the PC that runs the fighter: each PC drags its own
// player and works out what the burst does to them. The host does it for the simulants.
//
// Header-only, C++17. The game glue is in main.cpp, "The PSG".
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "pd_net_msg.h"
#include "pd_player.h"
#include "pd_weapons.h"

namespace pd::psg {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x4A;   // pd_custom_weapons.h: a key card's number (solo only)
constexpr uint8_t kChannel = 12;    // pd_net_msg.h
constexpr uint8_t kReaper = 20;     // the weapon whose body and reload it has

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextOrb = 0x4CC9;
constexpr uint16_t kTextCollapse = 0x4CCA;
constexpr uint16_t kTextCells = 0x4CCB;
inline const char* const kOrbName = "Orb";
inline const char* const kCollapseName = "Collapse";
inline const char* const kCellsName = "Singularity Cell";

// ---- The rules (the host's, pd_psg_* in mod_settings.toml) ----------------------------------
struct Rules {
  float touch = 2.0f;        // the orb's damage to an enemy it touches (full health = 8)
  int speed = 900;           // how fast it flies, units a second
  int back_speed = 1400;     // and comes back
  int range = 3000;          // the farthest it flies
  int idle = 20;             // left alone for this long it comes back by itself, seconds
  float pull_time = 1.2f;    // a collapse drags for this long, seconds
  int pull_radius = 500;     // from this far
  int pull_speed = 700;      // how fast at its centre, units a second
  int pull_edge = 150;       // and at the edge of its radius
  float burst = 8.0f;        // the burst's damage, the same everywhere in its radius: 8 or more kills, shield or not
  int burst_radius = 250;
  bool glass = true;         // a pane of glass stops the pull and the burst
  int clip = 3;              // cells
  int carry_most = 9;        // cells a player can carry, the clip's included
  int pickup_cells = 6;      // cells in a pickup
};

// Every value of the rules in turn, with how many parts of one the message keeps (100 =
// hundredths). The blob is written, read and compared through this one list.
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.touch, 100), f(r.speed, 1), f(r.back_speed, 1), f(r.range, 1), f(r.idle, 1);
  f(r.pull_time, 100), f(r.pull_radius, 1), f(r.pull_speed, 1), f(r.pull_edge, 1);
  f(r.burst, 100), f(r.burst_radius, 1), f(r.glass, 1);
  f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_cells, 1);
}

// The host blob: [version], then a u16 (big-endian) for each value.
constexpr uint32_t kBlobKey = 0x5053474E;  // "PSGN"
constexpr uint8_t kBlobVersion = 2;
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

// ---- The weapon's functions and ammo --------------------------------------------------------
constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kDefAmmo = 0x1C;       // weapondef ammos[0]
constexpr uint32_t kDefFlags = 0x4C;      // weapondef flags
constexpr uint32_t kFuncSize = 0x70;
constexpr uint32_t kFuncName = 0x04;      // u16 text id
constexpr uint32_t kFuncDamage = 0x1C;    // f32
inline uint32_t g_func_orb = 0, g_func_collapse = 0;

// Both functions are copies of the DY357's shot with names of their own. A player never fires them:
// the game only needs them for the names and to know that the gun uses ammo. A simulant's shot
// does nothing by itself, but it sends that simulant's orb (main.cpp PdPsgBotShot).
// (These three steps take the weapon and the gun whose body it has: the Thunder Fence, pd_fence.h,
// is made in the same way.)
template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, uint8_t weapon, uint8_t body, uint16_t text_first,
                             uint16_t text_second, uint32_t* first, uint32_t* second, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + weapon * 4);
  const uint32_t reaper = pl::LoadU32(base, weapons_table + body * 4);
  const uint32_t shot = def ? pl::LoadU32(base, def + kDefPrimary) : 0;
  if (!shot || !reaper) return;
  const auto copy = [&](uint32_t slot, uint16_t text) {
    const uint32_t func = alloc(kFuncSize);
    if (!func) return func;
    std::memcpy(base + func, base + shot, kFuncSize);
    pl::StoreS16(base, func + kFuncName, int16_t(text));
    pl::StoreF32(base, func + kFuncDamage, 0.0f);
    pl::StoreU32(base, def + slot, func);
    return func;
  };
  // The Reaper's flags with its body: held in both hands, never in pairs, and drawn with its
  // animation (the DY357 skips that one; the body would stay in its rest pose, out of sight).
  pl::StoreU32(base, def + kDefFlags, pl::LoadU32(base, reaper + kDefFlags));
  *first = copy(kDefPrimary, text_first);
  *second = copy(kDefSecondary, text_second);
}

constexpr uint32_t kAmmoTypes = 0x825CDAA8;  // g_AmmoTypes, 12 bytes a type, +0 s32 capacity
constexpr uint32_t kAmmoTypeSize = 12;
constexpr uint32_t kAmmoType = 0x1B;         // no weapon uses it
constexpr uint32_t kAmmoDefSize = 0x14;
constexpr uint32_t kRemoteMineAmmo = 0x0C;
constexpr uint32_t kPlayerAmmoHeld = 6096;   // the player's s32 ammoheldarr[type] (the reserve)

// Its ammo: a copy of the Reaper's definition, which also says how the gun reloads (its script takes
// the canister out and puts a new one in), under a type of its own. Before pd::tuning::OwnAmmo,
// which then keeps this copy. `entry` = its row of the multiplayer weapon table;
// its crates: pd_weapons.h kCrateAsPickup. (The Thunder Fence, Scorpion and Pulsar use this too.)
template <typename Alloc>
inline void InstallAmmo(uint8_t* base, uint32_t weapons_table, uint8_t weapon, uint8_t body, uint32_t type, uint32_t entry, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + weapon * 4);
  const uint32_t reaper = pl::LoadU32(base, weapons_table + body * 4);
  const uint32_t from = reaper ? pl::LoadU32(base, reaper + kDefAmmo) : 0;
  const uint32_t ammo = def && from ? alloc(kAmmoDefSize) : 0;
  if (!ammo) return;
  std::memcpy(base + ammo, base + from, kAmmoDefSize);
  pl::StoreU32(base, ammo, type);
  pl::StoreU32(base, def + kDefAmmo, ammo);
  if (!entry) return;
  base[entry + 1] = uint8_t(type);
  base[entry + 2] = pd::weapons::kCrateAsPickup;
  base[entry + 4] = 0;
  base[entry + 5] |= 0x80;
}

// How many cells fit beside the clip's (each frame: a setting).
inline int SpareMost() { return std::max(0, g_rules.carry_most - g_rules.clip); }
inline void ApplyCapacity(uint8_t* base) {
  pl::StoreU32(base, kAmmoTypes + kAmmoType * kAmmoTypeSize, uint32_t(SpareMost()));
}

// The ammo pickup message's names: a copy of `table` with the cells' row first (as pd_dart.h).
template <typename Alloc>
inline uint32_t AddAmmoName(uint8_t* base, Alloc alloc, uint32_t table, uint32_t type, uint16_t text) {
  constexpr uint32_t kRow = 16;
  uint32_t rows = 0;
  while (pl::LoadU32(base, table + rows * kRow) != 0 && rows < 120) ++rows;
  const uint32_t out = alloc((rows + 2) * kRow);
  if (!out) return table;
  std::memset(base + out, 0, (rows + 2) * kRow);
  for (uint32_t r = 0; r < rows; ++r) {
    if (pl::LoadU32(base, table + r * kRow) == kRemoteMineAmmo) std::memcpy(base + out, base + table + r * kRow, kRow);
  }
  pl::StoreU32(base, out, type);
  pl::StoreS16(base, out + 4, int16_t(text));
  pl::StoreS16(base, out + 6, int16_t(text));
  std::memcpy(base + out + kRow, base + table, rows * kRow);
  return out;
}

// ---- The orb --------------------------------------------------------------------------------
enum State : uint8_t {
  kOut = 0,       // flying away
  kStopped = 1,   // standing still
  kBack = 2,      // coming back
  kCollapse = 3,  // a black hole
};
struct Orb {
  State state = kOut;
  pl::Vec at{}, dir{};
  pl::Vec was{};           // where it was a frame ago
  float left = 0.0f;       // kOut: how far it may still fly
  float state60 = 0.0f;    // in this state for this long, 60ths of a second
  uint32_t seed = 0;       // for its look
  // Only on its owner's PC:
  std::set<std::string> touched;  // whom it hurt since it was sent, or since it turned back
  float quiet60 = 0.0f;           // left alone for this long
};
inline std::map<std::string, Orb> g_orbs;  // by owner: one each

constexpr float kRadius = 18.0f;     // the orb's
constexpr float kHome = 45.0f;       // this close to its owner it is back
constexpr float kFirstStep = 60.0f;  // it appears this far in front of the eyes

inline void Enter(Orb& o, State state, pl::Vec at) {
  o.state = state;
  o.at = o.was = at;
  o.state60 = o.quiet60 = 0.0f;
  o.touched.clear();
}

inline float Length(pl::Vec v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

// Time passes for an orb: where it flies. `home` = its owner's chest. (It ends at `left`, but only
// a message from its owner's PC changes its state.)
inline void Move(Orb& o, float dt60, pl::Vec home) {
  o.state60 += dt60;
  o.was = o.at;
  if (o.state == kOut) {
    const float step = std::min(o.left, float(g_rules.speed) * dt60 / 60.0f);
    o.at = {o.at.x + o.dir.x * step, o.at.y + o.dir.y * step, o.at.z + o.dir.z * step};
    o.left -= step;
  } else if (o.state == kBack) {
    const pl::Vec way{home.x - o.at.x, home.y - o.at.y, home.z - o.at.z};
    const float far_off = Length(way), step = std::min(far_off, float(g_rules.back_speed) * dt60 / 60.0f);
    if (far_off < 0.01f) return;
    const float t = step / far_off;
    o.at = {o.at.x + way.x * t, o.at.y + way.y * t, o.at.z + way.z * t};
  }
}

// The pull's speed `away` from the hole, units per 60th of a second: strongest at the centre,
// weakest at the edge, none past it. It never overshoots the centre.
inline float PullSpeed(float away) {
  const float radius = float(std::max(1, g_rules.pull_radius));
  if (away >= radius) return 0.0f;
  const float t = away / radius;
  return std::min(away * 0.5f, (float(g_rules.pull_speed) * (1.0f - t) + float(g_rules.pull_edge) * t) / 60.0f);
}
constexpr float kKills = 8.0f;  // from this much on the burst kills, whatever the shield
inline float BurstDamage(float away) { return away < float(g_rules.burst_radius) ? g_rules.burst : 0.0f; }

// ---- The trigger (this PC's player) -----------------------------------------------------------
constexpr uint32_t kHandFunction = 3;      // the hand's gset: the function in use
constexpr uint32_t kHandLoadedAmmo = 544;  // s32 the cells in the clip
constexpr uint32_t kHandState = 1540;      // s32: 0 = idle (N64 HANDSTATE_IDLE)

// What the trigger asks for. The trigger's hook can't call the game, so the tick does it.
enum Order : uint8_t { kNothing = 0, kSendIt = 1, kStopIt = 2, kCallIt = 3, kCollapseIt = 4 };
struct Trigger {
  bool was = false;      // pressed the last time
  bool sending = false;  // this press sent the orb: letting go stops it (or collapses it)
  Order order = kNothing;
};
inline Trigger g_trigger;

// One look at the trigger. `mine` = this player's orb (nullptr: none), `cells` = in the clip,
// `idle` = the hand is free. Returns what the gun is told: a click only when there is
// nothing to send, so that the game reloads (or changes to another gun).
inline bool Press(Trigger& t, bool pressed, bool collapse, const Orb* mine, int cells, bool idle) {
  const bool down = pressed && !t.was, up = !pressed && t.was;
  t.was = pressed;
  if (up && t.sending) {
    t.sending = false;
    t.order = collapse ? kCollapseIt : kStopIt;
    return false;
  }
  if (!down) return false;
  if (mine) {
    if (mine->state == kStopped || mine->state == kOut) t.order = collapse ? kCollapseIt : kCallIt;
    return false;
  }
  if (cells <= 0) return true;
  if (!idle) {       // still drawing or reloading: a held trigger counts once the gun is ready
    t.was = false;
    return false;
  }
  t.sending = true;
  t.order = kSendIt;
  return false;
}

// ---- Simulants (the host runs them) ------------------------------------------------------------------
struct Bot {
  bool collapses = false;  // what it means to do with this orb: a black hole, or only a pass through
  int target = -1;         // whom it is after (their multiplayer number)
};
inline Bot g_bots[8];

// ---- The messages --------------------------------------------------------------------------------
enum Kind : uint8_t {
  kSent = 1,       // `owner` sent an orb from `a` towards `b` (where it would end)
  kState = 2,      // it is now in `state`, at `a`
  kGone = 3,       // it is back in the gun, or lost (its owner died)
  kTouched = 4,    // it touched `who`
};
struct Message {
  Kind kind = kSent;
  uint8_t state = 0;
  std::string owner, who;
  pl::Vec a{}, b{};
  std::string from;     // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.state, uint8_t(m.number >> 8), uint8_t(m.number)};
  for (const float v : {m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z}) netmsg::PutF32(out, v);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.who);
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 4 + 6 * 4;
  if (in.size() < kNames + 3 || in[0] < kSent || in[0] > kTouched || in[1] > kCollapse) return false;
  m->kind = Kind(in[0]);
  m->state = in[1];
  m->number = uint16_t(in[2] << 8 | in[3]);
  const uint8_t* p = &in[4];
  for (float* v : {&m->a.x, &m->a.y, &m->a.z, &m->b.x, &m->b.y, &m->b.z}) {
    *v = netmsg::GetF32(p);
    if (!std::isfinite(*v)) return false;
    p += 4;
  }
  size_t at = kNames;
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->who) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;

// ---- How it looks (each PC's own) -------------------------------------------------------------------
constexpr uint32_t kTexCore = 0xD8C, kTexRim = 0xD8D, kTexDisc = 0xD8E;  // tools/models/make_psg.py
constexpr float kRimScale = 2.0f;   // the rim's texture is this much wider than the core (its RIM_AT = 1 / 2)
struct Look {
  uint32_t colour = 0x8A5CFF;
};
inline Look g_look;
struct Burst {
  pl::Vec at{};
  float age60 = 0.0f;
  uint32_t seed = 0;
};
constexpr float kBurst60 = 34.0f;
inline std::vector<Burst> g_bursts;

// The way an orb came: each PC keeps the points itself, and they fade where they are.
struct TrailPoint {
  pl::Vec at{};
  float along = 0.0f;  // how far the orb had come, units (the trail winds round it by this)
  float age60 = 0.0f;
};
constexpr float kTrail60 = 48.0f;     // a point lasts this long
constexpr float kTrailStep = 14.0f;   // and is this far from the one before it, at least
inline std::map<std::string, std::vector<TrailPoint>> g_trails;  // by owner
inline void AgeTrails(float dt60) {
  for (auto it = g_trails.begin(); it != g_trails.end();) {
    for (TrailPoint& p : it->second) p.age60 += dt60;
    std::erase_if(it->second, [](const TrailPoint& p) { return p.age60 >= kTrail60; });
    it = it->second.empty() ? g_trails.erase(it) : std::next(it);
  }
}
// The orb of `owner` is now at o.at: a point for it. A gap (a new orb) starts a new trail.
inline void LeaveTrail(const std::string& owner, const Orb& o) {
  if (o.state != kOut && o.state != kBack) return;
  std::vector<TrailPoint>& t = g_trails[owner];
  const float step = t.empty() ? kTrailStep : Length({o.at.x - t.back().at.x, o.at.y - t.back().at.y, o.at.z - t.back().at.z});
  if (step > 400.0f) t.clear();
  if (step >= kTrailStep || t.empty()) t.push_back({o.at, t.empty() ? 0.0f : t.back().along + step, 0.0f});
}

// ---- The gun in the hands: its black hole and its canister (tools/models/blender/psg_model.py) ----------
// Places in the mesh's units. The canister is a part of the gun; the reload has a second one in the left hand.
constexpr uint32_t kBodyJoint = 33;
constexpr uint32_t kRotorJoint = 35;  // the hub with the two prongs: our code turns it round the line through the hole
constexpr uint32_t kCanisterJoint = 44, kHandJoint = 47, kCanisterPart = 0x2A, kHandPart = 0x2B;
constexpr pl::Vec kBodyOrigin{-13.4f, 4.3f, -3.4f};
constexpr pl::Vec kRotorOrigin{12.4f, -7.2f, 28.4f};
constexpr pl::Vec kCanisterOrigin{0.0f, 6.0f, -8.8f};  // the hand's: the same, with x as far left as its canister is
constexpr pl::Vec kHoleAt{0.0f, 3.0f, 24.5f};          // between the prongs
constexpr float kTipOut = 5.0f;                        // each prong's emitter ends this far to its side
constexpr pl::Vec kLights[2] = {{13.7f, 6.3f, -2.7f}, {9.3f, 4.2f, -3.9f}};  // the lamps on a handle and its arm; the right ones: -x
constexpr float kBayY = 0.6f, kBays[3] = {2.0f, -1.5f, -5.0f};  // the canister's bays, the front one first

// What the front of the gun shows: a black hole pinned between the prongs by a beam from each. The
// hole leaves with a shot; a new one grows when a cell is there for it. The prongs turn round it:
// slowly while it is there, fast while the orb is out, wildly as it collapses, not at all when empty.
struct Front {
  float angle = 0.0f;      // how far the prongs have turned, radians
  float speed = 1.0f;      // how fast they turn, 1 = at rest with a hole
  float hole60 = 100.0f;   // a hole has been there for this long (0: none)
  float line = 0.0f;       // 1: this gun's orb collapses, and the emitters burn
  float reload60 = 0.0f;   // a reload is under way for this long
  float lift = 0.0f;       // how far the gun is raised for it, 0 to 1
  float clock60 = 0.0f;    // when it was last looked at
};
inline Front g_front;
constexpr float kSpin = 0.022f;  // radians per 60th of a second at speed 1: once round in about 5 seconds
constexpr float kSpinOut = 6.0f, kSpinCollapse = 14.0f;  // the speeds with the orb out, and as it collapses
constexpr float kReloadLift = 9.0f;   // in the view's units
constexpr float kLiftEnd60 = 114.0f;  // the new canister is almost in: it comes down, or the sleeve's open end would show

inline void TickFront(Front& r, float clock60, const Orb* mine, int cells, bool reloading) {
  const float dt = std::clamp(clock60 - r.clock60, 0.0f, 6.0f);
  r.clock60 = clock60;
  r.hole60 = cells > 0 && !reloading && !mine ? r.hole60 + dt : 0.0f;
  r.reload60 = reloading ? r.reload60 + dt : 0.0f;
  r.lift = std::clamp(r.lift + (reloading && r.reload60 < kLiftEnd60 ? dt / 30.0f : -dt / 26.0f), 0.0f, 1.0f);
  const bool burns = mine && mine->state == kCollapse;
  r.line = std::clamp(r.line + (burns ? dt / 9.0f : -dt / 30.0f), 0.0f, 1.0f);
  const float want = burns ? kSpinCollapse : mine ? kSpinOut : cells > 0 && !reloading ? 1.0f : 0.0f;
  r.speed += (want - r.speed) * std::min(1.0f, dt * 0.07f);  // it takes a moment to get there
  r.angle = std::fmod(r.angle + kSpin * r.speed * dt, 6.2831853f);
}

inline void Reset() {
  g_orbs.clear();
  g_bursts.clear();
  g_trails.clear();
  g_trigger = {};
  for (Bot& b : g_bots) b = {};
  g_seen.clear();
  g_inbox.clear();
}

}  // namespace pd::psg
