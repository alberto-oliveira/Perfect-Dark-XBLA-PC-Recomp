// Perfect Dark XBLA PC Recomp - the Riposte, custom weapon 0x49: the "Warden" to the players (the
// code, settings and files keep its first name).
//
//   - 1st function, Pulse Shot: one accurate shot a click.
//   - 2nd function, Barrier: while the trigger is held a barrier stands in front of its owner. It
//     stops what comes from the front and STORES it. Let go, and it all goes back as one lance.
//   - The barrier lives on the ROUNDS in the clip: time and what it stops use them up. With none
//     left it breaks, what it stored is lost, and the gun has to be reloaded.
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
inline const char* const kRiposteName = "Barrier";

// ---- The rules (the host's, pd_riposte_* in mod_settings.toml) ------------------------------
struct Rules {
  float damage = 1.4f;       // a Pulse Shot's (full health = 8; the game doubles a hit in the body)
  int fire_rate = 100;       // %
  int clip = 20;
  float absorb = 1.2f;       // the damage one round stops (a full clip of 20: 24)
  float drain = 1.5f;        // rounds the barrier uses up a second while it is up
  int arc = 60;              // it covers this much to each side, degrees
  float perfect = 0.3f;      // a hit this soon after raising it is a perfect catch, seconds
  int perfect_bonus = 50;    // which stores this much more, %, and costs no rounds
  float cooldown = 0.5f;     // after lowering it, not up again for this long, seconds
  float store = 16.0f;       // the most it stores (in damage)
  int give_back = 60;        // how much of that the lance does, %
  int blast = 50;            // how much of a blast from the front it stops, %
  int walk = 60;             // how fast its owner walks with it up, %
  int sims = 40;             // a simulant that is hit from the front raises it this often, %
  float spread = 1.0f;       // Pulse Shot: how much its shots spread (kFuncSpread)
};

// Every value of the rules in turn, with how many parts of one the message keeps (100 =
// hundredths). The blob is written, read and compared through this one list.
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.damage, 100), f(r.fire_rate, 1), f(r.clip, 1);
  f(r.absorb, 100), f(r.drain, 100);
  f(r.arc, 1), f(r.perfect, 100), f(r.perfect_bonus, 1), f(r.cooldown, 100);
  f(r.store, 100), f(r.give_back, 1), f(r.blast, 1), f(r.walk, 1), f(r.sims, 1), f(r.spread, 100);
}

// The host blob: [version], then a u16 (big-endian) for each value.
constexpr uint32_t kBlobKey = 0x5249504F;  // "RIPO"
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
// A weapon's aim settings (pd_plasma.h says more). The flag: the first bullet of a burst spreads only a quarter as far.
constexpr uint32_t kDefAim = 0x24, kAimSize = 0x20, kAimFlags = 0x1C, kAimFirstBullet = 4;
constexpr uint32_t kFuncRecoil = 0x24;    // s8 x 4: the recoil's timings, 60ths of a second
constexpr uint32_t kTypeSingle = 1, kTypeMelee = 3;
inline uint32_t g_func_pulse = 0, g_func_riposte = 0;

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t shot = def ? pl::LoadU32(base, def + kDefPrimary) : 0;
  if (!shot) return;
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
  // Recoil: out in 4 frames, back in 10, and no click counts before that (the last byte, -1; with 0
  // there the gun fires as fast as you click): 60 / 14 = 4.3 shots a second. pd_weapon_tuning.h
  // makes the fire rate setting out of these. The lance's recoil is three times as long.
  g_func_pulse = copy(kDefPrimary, kTextPulse, 0x040A00FF);
  g_func_riposte = copy(kDefSecondary, kTextRiposte, 0x0C200800);
  // With the K7's aim settings every Pulse Shot would count as the first bullet of a burst (sub_8217C1E0). A copy without
  // that flag: the spread is what the setting says, and the K7 keeps its own.
  const uint32_t aim = pl::LoadU32(base, def + kDefAim), own = aim ? alloc(kAimSize) : 0;
  if (!own) return;
  std::memcpy(base + own, base + aim, kAimSize);
  pl::StoreU32(base, own + kAimFlags, pl::LoadU32(base, own + kAimFlags) & ~kAimFirstBullet);
  pl::StoreU32(base, def + kDefAim, own);
}

// The lance itself only touches, or the game would say it hit no one; kHit deals its damage.
constexpr float kTouch = 0.03f;
inline void ApplyDamage(uint8_t* base) {
  if (g_func_pulse) pl::StoreF32(base, g_func_pulse + kFuncDamage, g_rules.damage);
  if (g_func_riposte) pl::StoreF32(base, g_func_riposte + kFuncDamage, kTouch);
  if (g_func_pulse) pl::StoreF32(base, g_func_pulse + kFuncSpread, g_rules.spread);
}

// ---- The barrier ------------------------------------------------------------------------------
struct Wall {
  bool up = false;
  bool broke = false;      // it ended by breaking
  float rounds = 0.0f;     // left in the clip, with the part of a round that is not used up yet
  int seen = -1;           // the clip as Sync last left it (-1: not looked at yet)
  float stored = 0.0f;     // caught, in damage
  float up60 = 0.0f;       // up for this long, 60ths of a second
  float down60 = 1000.0f;  // down for this long
};

// Brings the barrier and the gun's clip together: `loaded` = the rounds the game says are in it.
// If the game changed them (a shot, a reload), its number counts. Returns what the clip must hold.
// The game only knows whole rounds, so one that is partly used up still counts as one.
inline int Sync(Wall& w, int loaded) {
  if (loaded != w.seen) w.rounds = float(std::max(0, loaded));
  w.seen = int(std::ceil(w.rounds));
  return w.seen;
}

inline bool CanRaise(const Wall& w) { return !w.up && w.down60 >= g_rules.cooldown * 60.0f && w.rounds > 0.0f; }
inline void Raise(Wall& w) {
  w.up = true;
  w.broke = false;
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
  w.rounds = 0.0f;
  w.broke = true;
}

struct Caught {
  bool perfect = false, broke = false;
};
// A hit of `damage` on a raised barrier. It is stopped whole, even by the last round.
inline Caught Catch(Wall& w, float damage) {
  Caught c;
  c.perfect = w.up60 <= g_rules.perfect * 60.0f;
  const float took = c.perfect ? damage * (1.0f + float(g_rules.perfect_bonus) / 100.0f) : std::min(damage, w.rounds * g_rules.absorb);
  w.stored = std::min(g_rules.store, w.stored + took);
  if (!c.perfect) w.rounds = std::max(0.0f, w.rounds - damage / std::max(0.01f, g_rules.absorb));
  c.broke = w.rounds <= 0.0f;
  if (c.broke) Break(w);
  return c;
}
// Time passes. Up, it uses rounds; with none left it breaks.
inline void Pass(Wall& w, float dt60) {
  if (!w.up) {
    w.down60 += dt60;
    return;
  }
  w.up60 += dt60;
  w.rounds -= g_rules.drain * dt60 / 60.0f;
  if (w.rounds <= 0.0f) Break(w);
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
  float energy = 1.0f, stored = 0.0f;  // the owner's barrier now, 0-1 (energy = how full the clip is)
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

// The gun's four blades, by where their tips are: a line of light runs from each to a corner of the
// barrier. In the meshes of make_riposte.py (riposte_model.py, BLADES and TP_SCALE): the first-person
// gun's body joint is at kBodyOrigin, the gun's middle at x = 24.
constexpr pl::Vec kBodyOrigin{21.78f, -2.60f, -18.20f};
constexpr pl::Vec kBladeTips[4] = {{28.11f, 2.78f, 26.2f}, {28.03f, -1.92f, 26.2f}, {19.97f, -1.92f, 26.2f}, {19.89f, 2.78f, 26.2f}};
constexpr float kSeenScale = 9.40f;
constexpr pl::Vec kSeenAt{-67.5f, -2.5f, 23.3f}, kMuzzle{24.0f, 0.5f, 29.2f};
// A point of the first-person mesh in the third-person one, which lies muzzle along -x.
inline pl::Vec SeenPoint(pl::Vec p) {
  return {-p.z * kSeenScale + kSeenAt.x, -(p.x - 24.0f) * kSeenScale + kSeenAt.y, p.y * kSeenScale + kSeenAt.z};
}
struct SeenBlades {
  pl::Vec at[4];
  uint32_t frame = 0;  // the level frame they were noted in
};
inline std::map<uint32_t, SeenBlades> g_seen_blades;  // by chr: the guns others hold

struct Lance {
  pl::Vec from{}, to{};
  float amount = 0.0f, age60 = 0.0f;
  uint32_t seed = 0;
  std::string owner;
};
inline std::vector<Lance> g_lances;

// This PC's player, for the HUD (drawn by another thread).
inline std::atomic<bool> g_hud_on{false};
inline std::atomic<float> g_hud_stored{0.0f}, g_hud_broken{0.0f}, g_hud_perfect{0.0f};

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
  g_seen_blades.clear();
  g_hud_on = false;
}

}  // namespace pd::riposte
