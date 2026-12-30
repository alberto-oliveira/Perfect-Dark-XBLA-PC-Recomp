// Perfect Dark XBLA PC Recomp - the Hydra, custom weapon 0x4D: a Maian gun whose laser chains.
//
//   - 1st function, Chain Shot: the laser hits an enemy, then hops on to the nearest one, and on. It goes
//     to those it hasn't hit yet first; when there are none left it comes back (A, B, A, B...).
//   - 2nd function, Hydra Mark: an orb that marks an enemy. Whenever another enemy of the shooter's comes
//     near the marked one, a chain strikes them both. A mark holds a number of chains, and is gone after the
//     last. It strikes the shooter too (pd_hydra_mark_owner): marking somebody close by has a price.
//   - Holding the trigger charges either one: every step is worth more hops (or chains) and costs a cell.
//
// The Callisto's body (its skeleton, animations and reload) and shot, made a single one.
//
// Who decides what:
//   - The shooter's PC (the host for a simulant) works out whom the shot hit, as for any gun, and then runs
//     the chain: it looks for the next enemy when each hop is due, so people can run out of reach.
//   - The victim's PC (the host for a simulant) deals the damage, and says whether a mark holds: only one
//     PC decides that, so two marks at the same moment can't end differently on two PCs.
//   - The marking shooter's PC watches who comes near the marked. The others count along and draw.
//
// Fighters are named in the messages as Gemini's are (a gamertag, or "#8" for a simulant), because player
// numbers differ between PCs. A message can arrive twice: each has a number.
//
// Header-only, C++17. The game glue is in main.cpp, "The Hydra".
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
#include "pd_psg.h"  // the clip and the ammo types' addresses

namespace pd::hydra {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x4D;     // pd_custom_weapons.h: the Suitcase's number (solo only)
constexpr uint8_t kChannel = 16;      // pd_net_msg.h
constexpr uint8_t kCallisto = 12;     // the weapon whose body, shot and reload it has
constexpr uint32_t kAmmoType = 0x18;  // the tracer bugs' (solo only)
constexpr uint8_t kChain = 0, kMark = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextChain = 0x4CC1;
constexpr uint16_t kTextMark = 0x4CC2;
constexpr uint16_t kTextCells = 0x4CC3;
inline const char* const kChainName = "Chain Shot";
inline const char* const kMarkName = "Hydra Mark";
inline const char* const kCellsName = "Hydra Cells";

// ---- The rules (the host's, pd_hydra_* in mod_settings.toml) ------------------------------------------
constexpr int kStepsMost = 6;
struct Rules {
  // The charge.
  int steps = 3;             // how many steps
  float step_time = 0.6f;    // the trigger is held this long for each, seconds
  int cells = 1;             // a tap of Chain Shot costs this many cells
  int step_cells = 1;        // and each step this many more
  // Chain Shot. (Full health = 8.)
  float hit = 2.0f;          // the shot's own damage
  float hit_step = 0.5f;     // and this much more with each step of the charge
  float hop = 1.5f;          // each hop's damage
  int hops = 2;              // hops of a tap
  int hops_step = 2;         // and more with each step
  int reach = 500;           // how far it hops, units
  float every = 0.12f;       // the time between two hops, seconds
  // Hydra Mark.
  float mark_hit = 1.0f;     // the shot's own damage
  float mark_near = 2.0f;    // a chain's, to the one who came near
  float mark_bearer = 1.0f;  // and to the marked one
  int mark_chains = 2;       // chains of a tap
  int mark_step = 1;         // and more with each step
  int mark_reach = 400;      // it strikes somebody this near, units
  float mark_every = 1.0f;   // the time between two chains, seconds
  float mark_time = 20.0f;   // a mark lasts this long, seconds
  int mark_cells = 1;        // a tap costs this many cells
  int mark_step_cells = 1;   // and each step this many more
  int mark_speed = 3000;     // how fast its orb flies, units a second
  bool mark_owner = true;    // its chains strike the shooter too, when they come near
  bool glass = true;         // a pane of glass stops its chains
  // The gun.
  float wait = 0.4f;         // between two shots, seconds
  int clip = 12;
  int carry_most = 48;       // cells a player can carry, the clip's included
  int pickup_cells = 24;
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.steps, 1), f(r.step_time, 100), f(r.cells, 1), f(r.step_cells, 1);
  f(r.hit, 100), f(r.hit_step, 100), f(r.hop, 100), f(r.hops, 1), f(r.hops_step, 1), f(r.reach, 1), f(r.every, 100);
  f(r.mark_hit, 100), f(r.mark_near, 100), f(r.mark_bearer, 100), f(r.mark_chains, 1), f(r.mark_step, 1);
  f(r.mark_reach, 1), f(r.mark_every, 100), f(r.mark_time, 100);
  f(r.mark_cells, 1), f(r.mark_step_cells, 1), f(r.mark_speed, 1), f(r.mark_owner, 1), f(r.glass, 1);
  f(r.wait, 100), f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_cells, 1);
}
constexpr uint32_t kBlobKey = 0x48594452;  // "HYDR"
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

// What a charge of `step` steps (0 = a tap) is worth.
inline int CellsOf(uint8_t function, int step) {
  const bool mark = function == kMark;
  return std::clamp(mark ? g_rules.mark_cells : g_rules.cells, 1, std::max(1, g_rules.clip)) + step * (mark ? g_rules.mark_step_cells : g_rules.step_cells);
}
inline int HopsOf(int step) { return g_rules.hops + step * g_rules.hops_step; }
inline int ChainsOf(int step) { return g_rules.mark_chains + step * g_rules.mark_step; }
inline float HitOf(int step) { return g_rules.hit + float(step) * g_rules.hit_step; }

// ---- The weapon's functions and ammo --------------------------------------------------------------------
// Both are copies of the Callisto's shot, made a single one: a press is a shot (as pd_riposte.h does with
// the K7's).
constexpr uint32_t kDefPrimary = 0x14, kDefSecondary = 0x18;  // weapondef functions[]
constexpr uint32_t kDefFlags = 0x4C;      // weapondef flags
constexpr uint32_t kFuncSize = 0x70;
constexpr uint32_t kFuncType = 0x00;      // u32: 1 = a single shot, 0x101 = automatic
constexpr uint32_t kFuncName = 0x04;      // u16 text id
constexpr uint32_t kFuncFlags = 0x10;     // u32
constexpr uint32_t kFlagsBurst = 0xF;      // several shots a press
constexpr uint32_t kFuncDamage = 0x1C;    // f32
constexpr uint32_t kFuncSpread = 0x20;    // f32
constexpr uint32_t kFuncRecoil = 0x24;    // s8 x 4: the recoil's timings, 60ths of a second (out, back, recovery, -1)
constexpr uint32_t kRecoil = 0x040A00FF;  // out in 4 frames, back in 10
constexpr float kRecoil60 = 14.0f;
inline uint32_t g_func_chain = 0, g_func_mark = 0;

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t callisto = pl::LoadU32(base, weapons_table + kCallisto * 4);
  const uint32_t shot = callisto ? pl::LoadU32(base, callisto + kDefPrimary) : 0;
  if (!def || !shot) return;
  const auto copy = [&](uint32_t slot, uint16_t text) {
    const uint32_t func = alloc(kFuncSize);
    if (!func) return func;
    std::memcpy(base + func, base + shot, kFuncSize);
    pl::StoreU32(base, func + kFuncType, 1);
    pl::StoreS16(base, func + kFuncName, int16_t(text));
    pl::StoreU32(base, func + kFuncFlags, pl::LoadU32(base, func + kFuncFlags) & ~kFlagsBurst);
    pl::StoreF32(base, func + kFuncSpread, 0.5f);
    pl::StoreU32(base, func + kFuncRecoil, kRecoil);
    pl::StoreU32(base, def + slot, func);
    return func;
  };
  // The Callisto's flags with its body (the DY357's would make it a one-handed gun, held in pairs).
  pl::StoreU32(base, def + kDefFlags, pl::LoadU32(base, callisto + kDefFlags));
  g_func_chain = copy(kDefPrimary, kTextChain);
  g_func_mark = copy(kDefSecondary, kTextMark);
}

// A shot itself only touches, or the game would say it hit no one: kHit deals its damage.
constexpr float kTouch = 0.03f;
inline void ApplyDamage(uint8_t* base) {
  if (g_func_chain) pl::StoreF32(base, g_func_chain + kFuncDamage, kTouch);
  if (g_func_mark) pl::StoreF32(base, g_func_mark + kFuncDamage, kTouch);
}
// The wait between two shots as a fire rate (pd_weapon_tuning.h; 100% = the recoil's length).
inline int FireRate() { return int(std::lround(100.0f * kRecoil60 / std::max(1.0f, g_rules.wait * 60.0f))); }

// At least a clip beside the clip's: every cell goes through the spares (pd_pulsar.h SpareMost).
inline int SpareMost() { return std::max(g_rules.clip, g_rules.carry_most - g_rules.clip); }
inline void ApplyCapacity(uint8_t* base) {
  pl::StoreU32(base, psg::kAmmoTypes + kAmmoType * psg::kAmmoTypeSize, uint32_t(SpareMost()));
}

// ---- The charge (this PC's player; as pd_dart.h's) ---------------------------------------------------------
struct Charge {
  bool held = false;     // the trigger is
  float held60 = 0.0f;   // for this long, 60ths of a second
  int step = 0;          // reached so far (0 = none yet)
  float press60 = 0.0f;  // the trigger was let go: the gun is told "pressed" for this long still
  bool blocked = false;  // held since before the gun was ready for it: it has to be let go first
};
inline Charge g_charge;
inline int g_fired_step = 0;    // of this PC's player's last shot
inline bool g_shot_due = false;  // let go, and not fired yet (the game may make its shot more than once)
constexpr float kPress60 = 10.0f;

// The step a charge has reached with `loaded` cells in the clip.
inline int StepOf(uint8_t function, float held60, int loaded) {
  int step = 0;
  while (step < g_rules.steps && held60 >= float(step + 1) * g_rules.step_time * 60.0f && loaded >= CellsOf(function, step + 1)) ++step;
  return step;
}

// What the gun is told this frame. `idle` = the hand is free to fire.
inline bool Trigger(uint8_t function, bool pressed, bool idle, int loaded, float dt60) {
  Charge& c = g_charge;
  if (c.press60 > 0.0f) {  // firing: until the hand starts the shot
    c.press60 = idle ? c.press60 - dt60 : 0.0f;
    return idle;
  }
  if (!pressed) c.blocked = false;
  if (!idle) {  // busy with the last shot, a reload or a switch: a charge is lost
    c.held = false;
    c.held60 = 0.0f;
    c.step = 0;
    return false;
  }
  if (loaded < 1) {  // the gun's own way to reload
    c = {};
    return pressed;
  }
  if (loaded < CellsOf(function, 0)) {  // too few, and no spare ones to load (PdHydraTrigger): nothing
    c = {};
    return false;
  }
  if (pressed && !c.blocked) {
    c.held = true;
    c.held60 += dt60;
    c.step = StepOf(function, c.held60, loaded);
    return false;
  }
  if (!c.held) return false;
  g_fired_step = c.step;  // let go
  g_shot_due = true;
  c = {};
  c.press60 = kPress60;
  return false;  // a frame later: the game also drops the trigger as it changes the function (PdHydraTrigger)
}
inline void LoseCharge(bool blocked) {
  g_charge = {};
  g_charge.blocked = blocked;
}

// ---- The gun's own lights (tools/models/blender/hydra_model.py; its mesh's coordinates: left, up, forward) ------
constexpr uint32_t kTexGun = 0xD94;                     // its texture: there when the model files are
constexpr uint32_t kBodyJoint = 33, kOrbJoint = 40;
constexpr pl::Vec kBodyOrigin{0.0f, -0.69f, -0.13f};
constexpr pl::Vec kMouth{0.0f, 4.3f, 27.5f};
struct Pit {
  pl::Vec top, floor;   // the middle of its opening, and of its floor
  float size;           // half as wide as the opening
};
constexpr Pit kPits[3] = {{{2.93f, 8.59f, -17.49f}, {1.58f, 8.13f, -16.77f}, 0.74f},  // on its left side, from behind (the script prints them)
                          {{2.98f, 9.99f, -11.02f}, {1.67f, 9.08f, -11.17f}, 0.90f},
                          {{3.15f, 9.49f, -5.30f}, {1.86f, 8.54f, -5.40f}, 0.95f}};
constexpr pl::Vec kSeenMuzzle{-211.0f, -13.5f, 20.0f};  // the mouth in the third-person mesh

// ---- The chains (on the PC that runs their shooter) ----------------------------------------------------------
struct Chain {
  std::string owner;
  std::string on;               // whom it is on now
  pl::Vec at{};                 // where they were last (they may be gone by the next hop)
  std::set<std::string> hit;    // everyone it hit so far
  int left = 0;                 // hops
  int done = 0;
  float next60 = 0.0f;          // until the next hop
};
inline std::vector<Chain> g_chains;

// Somebody a chain could hop to. The best is one it hasn't hit yet, and of those the nearest.
struct Candidate {
  std::string who;
  pl::Vec at{};
  float away = 0.0f;
};
inline bool Better(const Chain& c, const Candidate& a, const Candidate& b) {
  const bool had_a = c.hit.count(a.who) != 0, had_b = c.hit.count(b.who) != 0;
  return had_a != had_b ? had_b : a.away < b.away;
}

// ---- The marks (on every PC, by who bears it) ------------------------------------------------------------------
struct Mark {
  std::string owner;
  int left = 0;           // chains
  int most = 0;
  float age60 = 0.0f;
  float quiet60 = 0.0f;   // no chain for this long yet
  float flash60 = 0.0f;   // it has just struck
};
inline std::map<std::string, Mark> g_marks;

// The PC that runs `who` decides: a mark takes hold if they bear none, or one of the same shooter's.
inline bool CanMark(const std::string& who, const std::string& owner) {
  const auto it = g_marks.find(who);
  return it == g_marks.end() || it->second.owner == owner;
}

// ---- Simulants (the host runs them): Chain Shot only --------------------------------------------------------------
struct Bot {
  int step = 0;          // its next shot's charge
  bool fired = false;    // it just did: time for a new choice
  float since60 = 0.0f;  // since its last shot
  int shown = -1;        // the charge the PCs were told of (-1 = none)
};
inline Bot g_bots[8];
inline int BotInterval(int n, int recoil) {
  const int step = n >= 0 && n < 8 ? g_bots[n].step : 0;
  return recoil + int((g_rules.wait + 0.4f + float(step) * g_rules.step_time) * 60.0f);
}

// ---- The messages ----------------------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kCharging = 1,  // `owner` is charging, at step `value` (255 = stopped)
  kShot = 2,      // `owner` fired: from `a` to `b`; with `function` 1 an orb, on its way to `who` (or nobody)
  kHit = 3,       // `owner`'s shot reached `who`: `damage`; a mark of `value` chains if `function` is 1
  kHop = 4,       // the chain hopped from `a` to `who` at `b`: `damage`; `value` = which hop
  kFizzle = 5,    // it found nobody: from `a` into the floor at `b`
  kMarked = 6,    // `who` now bears `owner`'s mark, `value` chains
  kStrike = 7,    // a mark on `other` (at `a`) struck `who` (at `b`); `value` chains are left
};
constexpr uint8_t kStopped = 255;
struct Message {
  Kind kind = kCharging;
  uint8_t function = 0, value = 0;
  float damage = 0.0f;
  std::string owner, who, other;
  pl::Vec a{}, b{};
  std::string from;     // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.function, m.value, uint8_t(m.number >> 8), uint8_t(m.number)};
  for (const float v : {m.damage, m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z}) netmsg::PutF32(out, v);
  for (const std::string* s : {&m.owner, &m.who, &m.other, &m.from}) netmsg::PutName(out, *s);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 5 + 7 * 4;
  if (in.size() < kNames + 4 || in[0] < kCharging || in[0] > kStrike || in[1] > kMark) return false;
  m->kind = Kind(in[0]);
  m->function = in[1];
  m->value = in[2];
  m->number = uint16_t(in[3] << 8 | in[4]);
  size_t at = 5;
  for (float* v : {&m->damage, &m->a.x, &m->a.y, &m->a.z, &m->b.x, &m->b.y, &m->b.z}) {
    *v = netmsg::GetF32(&in[at]);
    if (!std::isfinite(*v)) return false;
    at += 4;
  }
  for (std::string* s : {&m->owner, &m->who, &m->other, &m->from}) {
    if (!netmsg::GetName(in, &at, s)) return false;
  }
  return true;
}
inline uint16_t g_next_message = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;

// A hit the game just worked out on this PC (multiplayer numbers), for this frame's tick.
struct Hit {
  int attacker = 0, victim = 0, step = 0;
  uint8_t function = kChain;
};
inline std::vector<Hit> g_hits;

// Hydra Mark's orb. Whom it hits is known as it is fired, as with any gun, but the mark takes hold only as the
// orb gets there.
inline float Flight60(const pl::Vec& a, const pl::Vec& b) {
  const float x = b.x - a.x, y = b.y - a.y, z = b.z - a.z;
  return std::clamp(std::sqrt(x * x + y * y + z * z) / float(std::max(1, g_rules.mark_speed)) * 60.0f, 3.0f, 120.0f);
}
struct Fired {            // this PC's player's last orb: the shot and its hit come from two hooks, so it waits
  bool due = false;       // a frame for its hit before the others are told
  int frames = 0;
  Message shot;
};
inline Fired g_fired;
struct Landing {
  Message hit;            // to be sent
  float left60 = 0.0f;    // in this long
};
inline std::vector<Landing> g_landings;

// ---- On the screen (read by the drawing thread) --------------------------------------------------------------------------
inline std::atomic<int> g_hud_charge{-1};   // the text by the ammo: -1 none, 0 "Hold to Charge", else how many hops or chains
inline std::atomic<bool> g_hud_marks{false};  // chains, not hops
inline std::atomic<int> g_hud_short{0};     // too few cells for a shot: it needs this many
inline std::atomic<int> g_hud_marked{0};    // this PC's player bears a mark: its chains
constexpr uint32_t kColour = 0xFF2FA8;      // hot magenta
constexpr uint32_t kPale = 0xFFB4E2;        // its core

// ---- How it looks ------------------------------------------------------------------------------------------------------------
struct Beam {
  pl::Vec from{}, to{};
  std::string owner;   // the gun its start stays on (a hop: nobody's)
  std::string who;     // whom its end stays on
  float strong = 1.0f; // each hop is brighter
  float age60 = 0.0f;
  uint32_t seed = 0;
};
struct Orb {            // a mark on its way
  pl::Vec from{}, to{};
  std::string owner, who;
  int motes = 0;        // it brings the mark's motes, one for each chain
  float age60 = 0.0f, flight60 = 1.0f;
};
constexpr float kBurst60 = 14.0f;  // it bursts for this long where it ends
inline std::vector<Orb> g_orbs;
constexpr float kBeam60 = 20.0f;
constexpr size_t kMostBeams = 24;  // the oldest go: eight guns' chains at once
inline std::vector<Beam> g_beams;
inline std::map<std::string, int> g_charging;  // who is charging, and the step, on every PC

inline void Reset() {
  LoseCharge(true);
  g_chains.clear();
  g_marks.clear();
  for (Bot& b : g_bots) b = {};
  g_seen.clear();
  g_inbox.clear();
  g_hits.clear();
  g_fired = {};
  g_landings.clear();
  g_orbs.clear();
  g_beams.clear();
  g_charging.clear();
}

}  // namespace pd::hydra
