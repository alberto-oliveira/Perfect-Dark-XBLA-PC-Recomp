// Perfect Dark XBLA PC Recomp - the Riposte, custom weapon 0x49.
//
//   - 1st function, Pulse Shot: one accurate shot a click.
//   - 2nd function, Riposte: while the trigger is held a barrier stands in front of its owner. It
//     stops what comes from the front and STORES it. Let go, and it all goes back as one lance.
//
// The K7 Avenger underneath (its skeleton, animations, ammo and rules).
//
// How a hit is stopped:
//   Whoever fired it, a hit reaches the victim's own PC through one function (sub_821274A0), and
//   only there does it cost health. When this PC's player has the barrier up and the attacker is in
//   front, the hook at its entry returns at once: no damage, no push, no blur. So the DEFENDER's
//   PC decides, by what the defender saw. (For a simulant, that PC is the host.)
//   Two kinds of damage don't come as a message but are worked out on the victim's PC: melee and
//   poison go through the barrier (LetThrough below), and a blast loses only a part of its damage.
//
// How the lance works: letting go tells the gun "pressed" once, so it fires an ordinary shot that
// only touches (kTouch). The shooter's PC sees who it hit and sends kHit with the amount; the
// victim's PC deals it, unless a barrier catches it there: then it can be sent back again.
//
// The barrier's rules (Wall) know nothing of the game: they are plain numbers, easy to read and
// to change. Header-only, C++17. The game glue is in main.cpp, "The Riposte".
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

namespace pd::riposte {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x49;   // pd_custom_weapons.h: a key card's number (solo only)
constexpr uint8_t kChannel = 11;    // pd_net_msg.h
constexpr uint8_t kPulse = 0, kRiposte = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextPulse = 0x4CEC;
constexpr uint16_t kTextRiposte = 0x4CED;
inline const char* const kPulseName = "Pulse Shot";
inline const char* const kRiposteName = "Riposte";

// ---- The rules (the host's, pd_riposte_* in mod_settings.toml) ------------------------------
struct Rules {
  float damage = 1.4f;       // a Pulse Shot's (full health = 8; the game doubles a hit in the body)
  int fire_rate = 100;       // %
  int clip = 20;
  float energy = 24.0f;      // what the barrier can stop before it breaks (in damage)
  float drain = 1.5f;        // energy it loses a second while it is up
  float refill = 5.0f;       // energy it gets back a second while it is down...
  float refill_wait = 1.0f;  // ... from this long after it was lowered, seconds
  float broken = 4.0f;       // no barrier for this long after it broke, seconds
  int arc = 60;              // it covers this much to each side, degrees
  float perfect = 0.3f;      // a hit this soon after raising it is a perfect catch, seconds
  int perfect_bonus = 50;    // which stores this much more, %, and costs the barrier nothing
  float cooldown = 0.5f;     // after lowering it, not up again for this long, seconds
  float store = 16.0f;       // the most it stores (in damage)
  int give_back = 60;        // how much of that the lance does, %
  int blast = 50;            // how much of a blast from the front it stops, %
  int walk = 60;             // how fast its owner walks with it up, %
  int sims = 40;             // a simulant that is hit from the front raises it this often, %
};

// Every value of the rules in turn, with how many parts of one the message keeps (100 =
// hundredths). The blob is written, read and compared through this one list.
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.damage, 100), f(r.fire_rate, 1), f(r.clip, 1);
  f(r.energy, 100), f(r.drain, 100), f(r.refill, 100), f(r.refill_wait, 100), f(r.broken, 100);
  f(r.arc, 1), f(r.perfect, 100), f(r.perfect_bonus, 1), f(r.cooldown, 100);
  f(r.store, 100), f(r.give_back, 1), f(r.blast, 1), f(r.walk, 1), f(r.sims, 1);
}

// The host blob: [version], then a u16 (big-endian) for each value.
constexpr uint32_t kBlobKey = 0x5249504F;  // "RIPO"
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

// ---- The weapon's functions -------------------------------------------------------------------
// Both are copies of the K7's shot, made a single one: a click is a shot.
constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kFuncSize = 0x70;
constexpr uint32_t kFuncType = 0x00;      // u32: 1 = a single shot, 0x101 = automatic
constexpr uint32_t kFuncName = 0x04;      // u16 text id
constexpr uint32_t kFuncFlags = 0x10;     // u32
constexpr uint32_t kFlagsBurst = 0xF;     // the K7 fires at least three rounds a press
constexpr uint32_t kFuncDamage = 0x1C;    // f32
constexpr uint32_t kFuncSpread = 0x20;    // f32
constexpr uint32_t kFuncRecoil = 0x24;    // s8 x 4: the recoil's timings, 60ths of a second
constexpr uint32_t kTypeSingle = 1, kTypeMelee = 3;
inline uint32_t g_func_pulse = 0, g_func_riposte = 0;
inline uint32_t g_k7_flags = 0;  // TEMP_RIPOSTE: for the log

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t shot = def ? pl::LoadU32(base, def + kDefPrimary) : 0;
  if (!shot) return;
  g_k7_flags = pl::LoadU32(base, shot + kFuncFlags);
  const auto copy = [&](uint32_t slot, uint16_t text, uint32_t recoil) {
    const uint32_t func = alloc(kFuncSize);
    if (!func) return func;
    std::memcpy(base + func, base + shot, kFuncSize);
    pl::StoreU32(base, func + kFuncType, kTypeSingle);
    pl::StoreS16(base, func + kFuncName, int16_t(text));
    pl::StoreU32(base, func + kFuncFlags, pl::LoadU32(base, func + kFuncFlags) & ~kFlagsBurst);
    pl::StoreF32(base, func + kFuncSpread, 0.5f);
    pl::StoreU32(base, func + kFuncRecoil, recoil);
    pl::StoreU32(base, def + slot, func);
    return func;
  };
  // Recoil: out in 4 frames, back in 10 (then the next click); the lance's is three times as long.
  g_func_pulse = copy(kDefPrimary, kTextPulse, 0x040A0400);
  g_func_riposte = copy(kDefSecondary, kTextRiposte, 0x0C200800);
}

// The lance itself only touches, or the game would say it hit no one; kHit deals its damage.
constexpr float kTouch = 0.03f;
inline void ApplyDamage(uint8_t* base) {
  if (g_func_pulse) pl::StoreF32(base, g_func_pulse + kFuncDamage, g_rules.damage);
  if (g_func_riposte) pl::StoreF32(base, g_func_riposte + kFuncDamage, kTouch);
}

// ---- The barrier ------------------------------------------------------------------------------
struct Wall {
  bool up = false;
  float energy = -1.0f;    // left, in damage (below 0: not set yet, a new one is full)
  float stored = 0.0f;     // caught, in damage
  float up60 = 0.0f;       // up for this long, 60ths of a second
  float down60 = 1000.0f;  // down for this long
  float broken60 = 0.0f;   // broken for this much longer
};

inline bool CanRaise(const Wall& w) {
  return !w.up && w.broken60 <= 0.0f && w.down60 >= g_rules.cooldown * 60.0f && w.energy != 0.0f;
}
inline void Raise(Wall& w) {
  if (w.energy < 0.0f) w.energy = g_rules.energy;
  w.up = true;
  w.up60 = w.stored = 0.0f;
}
// Lowers it, and gives what it had stored.
inline float Lower(Wall& w) {
  const float stored = w.up ? w.stored : 0.0f;
  if (w.up) w.down60 = 0.0f;
  w.up = false;
  w.stored = 0.0f;
  return stored;
}
inline void Break(Wall& w) {
  Lower(w);
  w.energy = 0.0f;
  w.broken60 = g_rules.broken * 60.0f;
}

struct Caught {
  bool perfect = false, broke = false;
};
// A hit of `damage` on a raised barrier. It is stopped whole, even by the energy's last drop.
inline Caught Catch(Wall& w, float damage) {
  Caught c;
  c.perfect = w.up60 <= g_rules.perfect * 60.0f;
  const float took = c.perfect ? damage * (1.0f + float(g_rules.perfect_bonus) / 100.0f) : std::min(damage, w.energy);
  w.stored = std::min(g_rules.store, w.stored + took);
  if (!c.perfect) w.energy -= damage;
  c.broke = w.energy <= 0.0f;
  if (c.broke) Break(w);
  return c;
}
// Time passes. True: it just ran out of energy, and broke.
inline bool Pass(Wall& w, float dt60) {
  if (w.energy < 0.0f || w.energy > g_rules.energy) w.energy = g_rules.energy;
  if (w.up) {
    w.up60 += dt60;
    w.energy -= g_rules.drain * dt60 / 60.0f;
    if (w.energy > 0.0f) return false;
    Break(w);
    return true;
  }
  w.down60 += dt60;
  if (w.broken60 > 0.0f) {
    w.broken60 -= dt60;
    if (w.broken60 <= 0.0f) w.energy = g_rules.energy * 0.5f;  // it comes back half full
  } else if (w.down60 > g_rules.refill_wait * 60.0f) {
    w.energy = std::min(g_rules.energy, w.energy + g_rules.refill * dt60 / 60.0f);
  }
  return false;
}

// ---- The trigger (this PC's player) --------------------------------------------------------------
constexpr uint32_t kHandFunction = 3;      // the hand's gset: the function in use
constexpr uint32_t kHandLoadedAmmo = 544;  // s32 the rounds in the clip
constexpr uint32_t kHandState = 1540;      // s32: 0 = idle (N64 HANDSTATE_IDLE)
constexpr float kLeast = 0.25f;            // less than this stored: nothing is sent back
constexpr float kPress60 = 10.0f;

inline Wall g_wall;           // this PC's player's
inline float g_press60 = 0.0f;  // the lance is due: the gun is told "pressed" for this long still
inline float g_lance = 0.0f;    // its damage
inline bool g_lance_due = false;  // it is yet to be shown

// The lance's damage for what a barrier had stored.
inline float LanceDamage(float stored) { return stored * float(g_rules.give_back) / 100.0f; }

// What the gun is told this frame, with the Riposte function chosen. `idle` = the hand is free.
inline bool BarrierTrigger(bool pressed, bool idle, float dt60) {
  if (g_press60 > 0.0f) {  // the lance is leaving: until the hand starts the shot
    g_press60 = idle ? g_press60 - dt60 : 0.0f;
    return idle;
  }
  if (pressed) {
    if (idle && CanRaise(g_wall)) Raise(g_wall);
    return false;
  }
  const float stored = Lower(g_wall);
  if (stored < kLeast) return false;
  g_lance = LanceDamage(stored);
  g_press60 = kPress60;
  return true;
}

// ---- Hits on this PC's fighters --------------------------------------------------------------------
// chr_damage's entry runs before the hit function on the PC that works a hit out. When that hit is
// one a barrier doesn't stop (melee, poison, one's own), it is noted here for the hit function.
constexpr uint32_t kNoFrame = 0xFFFFFFFF;
inline uint32_t g_let_through = kNoFrame;  // the level frame it was noted in
constexpr float kArmsLength = 120.0f;      // a punch reaches this far, chest to chest

// What the barrier caught since the last message (at most one every 5 frames).
struct Catches {
  float damage = 0.0f;
  bool perfect = false, broke = false, any = false;
  pl::Vec from{};
  float wait60 = 0.0f;
};
inline Catches g_catches;

// ---- Simulants (the host runs them) -------------------------------------------------------------------
struct Bot {
  Wall wall;
  Catches catches;
  float hold60 = 0.0f;    // it keeps the barrier up for this much longer
  std::string attacker;   // who it wants to pay back
};
inline Bot g_bots[8];

// ---- The messages -----------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kUp = 1,      // `owner` raised the barrier
  kDown = 2,    // and lowered it
  kBroke = 3,   // or it broke
  kCaught = 4,  // it caught `amount`, from someone at `a`
  kLance = 5,   // `owner` sent `amount` back: from `a` to `b`
  kHit = 6,     // and it reached `who`
  kBlast = 7,   // `owner`'s explosion at `a` does `amount` to `who`, whose barrier is up
};
constexpr uint8_t kFlagPerfect = 1;
struct Message {
  Kind kind = kUp;
  uint8_t flags = 0;
  float amount = 0.0f;
  float energy = 1.0f, stored = 0.0f;  // the owner's barrier now, 0-1
  std::string owner, who;
  pl::Vec a{}, b{};
  std::string from;     // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.flags, uint8_t(m.number >> 8), uint8_t(m.number)};
  for (const float v : {m.amount, m.energy, m.stored, m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z}) netmsg::PutF32(out, v);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.who);
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 4 + 9 * 4;
  if (in.size() < kNames + 3 || in[0] < kUp || in[0] > kBlast) return false;
  m->kind = Kind(in[0]);
  m->flags = in[1];
  m->number = uint16_t(in[2] << 8 | in[3]);
  const uint8_t* p = &in[4];
  for (float* v : {&m->amount, &m->energy, &m->stored, &m->a.x, &m->a.y, &m->a.z, &m->b.x, &m->b.y, &m->b.z}) {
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

// A lance's hit the game just worked out on this PC (multiplayer numbers), for this frame's tick.
struct Hit {
  int attacker = 0, victim = 0;
};
inline std::vector<Hit> g_hits;

// Explosions hurt others from the PC of whoever set them off, many times a second. When the victim's
// barrier is up, the damage isn't sent as a hit (the victim's PC would take that for a gun's): it
// is added up here, by victim, and sent as a kBlast every few frames.
struct Blast {
  float damage = 0.0f, wait60 = 0.0f;
  int attacker = 0;
  pl::Vec at{};
};
inline std::map<int, Blast> g_blasts;
constexpr float kAtTheBody = 80.0f;  // a blast this near comes from where its owner stands: a rocket goes off on the body it hits
constexpr uint8_t kBlastWeapon = 24;  // what a kill by it counts as: a Rocket Launcher's

// ---- How it looks (each PC's own settings) --------------------------------------------------------
constexpr uint32_t kTexHex = 0xD88;  // the barrier's hexagons, white (tools/models/make_riposte.py)
struct Look {
  uint32_t empty = 0x38E0D0, full = 0xFFA028;  // the barrier's colour with nothing stored, and full
  float barrier = 1.0f;                        // how solid others' barriers look
  float own = 1.0f;                            // and one's own
};
inline Look g_look;

inline uint32_t Mix(uint32_t a, uint32_t b, float t) {
  uint32_t out = 0;
  for (int shift = 16; shift >= 0; shift -= 8) {
    const float x = float(a >> shift & 0xFF), y = float(b >> shift & 0xFF);
    out |= uint32_t(std::clamp(x + (y - x) * std::clamp(t, 0.0f, 1.0f), 0.0f, 255.0f)) << shift;
  }
  return out;
}
inline uint32_t ColourFor(float stored) { return Mix(g_look.empty, g_look.full, stored); }

struct Ripple {  // where a barrier was hit: the way to the attacker from its owner
  pl::Vec way{};
  float age60 = 0.0f, size = 1.0f;
  bool perfect = false;
};
constexpr float kRipple60 = 24.0f, kFade60 = 10.0f, kShatter60 = 26.0f, kLance60 = 26.0f;
struct Shown {  // a fighter's barrier as every PC knows it
  bool up = false, broke = false;
  float energy = 1.0f, stored = 0.0f;
  float since60 = 0.0f;  // since it went up, or down
  std::vector<Ripple> ripples;
};
inline std::map<std::string, Shown> g_shown;
struct Lance {
  pl::Vec from{}, to{};
  float amount = 0.0f, age60 = 0.0f;
  uint32_t seed = 0;
  std::string owner;
};
inline std::vector<Lance> g_lances;

// This PC's player, for the HUD (drawn by another thread).
inline std::atomic<bool> g_hud_on{false};
inline std::atomic<float> g_hud_energy{1.0f}, g_hud_stored{0.0f}, g_hud_broken{0.0f}, g_hud_perfect{0.0f};

inline void Reset() {
  g_wall = {};
  g_press60 = g_lance = 0.0f;
  g_let_through = kNoFrame;
  g_catches = {};
  for (Bot& b : g_bots) b = {};
  g_seen.clear();
  g_inbox.clear();
  g_hits.clear();
  g_shown.clear();
  g_lances.clear();
  g_hud_on = false;
}

}  // namespace pd::riposte
