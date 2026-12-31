// Perfect Dark XBLA PC Recomp - the Hijack, the device and gun thief, custom weapon 0x3B.
//
//   - 1st function, Turn: a shot at an enemy's device (mine, Laptop sentry, drone, orb, emitter, spider) makes it the
//     shooter's, where it stands. On an enemy it makes the gun in their hands faulty for a
//     while: every few seconds it jams for a moment, or goes off by itself. Another gun works.
//   - 2nd function, Snatch: held on a device or on an enemy's gun (one of the game's own), a beam pulls it into the claw. The next pull of
//     the trigger launches it, and it works for the thief: a mine is a proximity mine, a gun hovers and fires.
//
// The Cyclone's body (its skeleton, animations and reload) on the DY357's rules, with a trigger of our own as
// the Pulsar's (pd_pulsar.h): the trigger's hook can't call the game, so it leaves an order and the tick acts.
//
// Who decides: the thief's PC what is aimed at; the PC of a device's owner whether it can still be taken; the
// victim's PC loses the gun; the thief's PC runs the hovering gun. The host stands in for every simulant.
//
// Header-only, C++17. The game glue is in main.cpp, "The Hijack". Plan: docs/plans/hijack.md.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "pd_dart.h"      // Noise
#include "pd_net_msg.h"
#include "pd_player.h"
#include "pd_psg.h"
#include "pd_ricochet.h"  // Vec

namespace pd::hijack {

namespace pl = pd::player;
using ricochet::Vec;

constexpr uint8_t kWeapon = 0x3B;     // pd_custom_weapons.h: the Explosives' number (solo only)
constexpr uint8_t kChannel = 21;      // pd_net_msg.h
constexpr uint8_t kCyclone = 11;      // the weapon whose body and reload it has
constexpr uint32_t kAmmoType = 0x20;  // the ECM Mines' (solo only)
constexpr uint8_t kTurn = 0, kSnatch = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextTurn = 0x4C45;
constexpr uint16_t kTextSnatch = 0x4C83;
constexpr uint16_t kTextCells = 0x4C87;
inline const char* const kTurnName = "Turn";
inline const char* const kSnatchName = "Snatch";
inline const char* const kCellsName = "Rogue Cells";

// ---- The rules (the host's, pd_hijack_* in mod_settings.toml) ----------------------------------
struct Rules {
  int range = 2500;          // Turn's, units
  int pull_range = 1200;     // Snatch's
  float pull_device = 0.5f;  // the beam needs this long for a device, seconds
  float pull_gun = 1.0f;     // and this long for a gun
  float faulty = 30.0f;      // a gun is faulty this long
  float glitch_every = 3.0f; // and has a glitch about this often, seconds: it jams, or goes off by itself
  float glitch_time = 1.0f;  // which lasts this long
  float sentry_wait = 1.5f;  // a sentry that changed sides holds its fire this long
  float mine_arms = 1.5f;    // a mine that changed sides can go off after this long
  float gun_time = 15.0f;    // a hovering gun lasts this long
  float gun_health = 4.0f;   // and takes this much damage (full health = 8)
  int gun_damage = 60;       // its shots, % of the gun's own
  int gun_range = 2000;      // it sees enemies this far
  int speed = 1500;          // of a launch, units a second
  float wait = 0.6f;         // between two shots of Turn, seconds
  int clip = 6;
  int carry_most = 18;       // cells a player can carry, the clip's included
  int pickup_cells = 6;
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.range, 1), f(r.pull_range, 1), f(r.pull_device, 100), f(r.pull_gun, 100), f(r.faulty, 100), f(r.glitch_every, 100), f(r.glitch_time, 100);
  f(r.sentry_wait, 100), f(r.mine_arms, 100);
  f(r.gun_time, 100), f(r.gun_health, 100), f(r.gun_damage, 1), f(r.gun_range, 1);
  f(r.speed, 1), f(r.wait, 100), f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_cells, 1);
}
constexpr uint32_t kBlobKey = 0x48494A4B;  // "HIJK"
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
inline uint32_t g_func_turn = 0, g_func_snatch = 0;

// At least a clip, as pd_pulsar.h SpareMost says.
inline int SpareMost() { return std::max(g_rules.clip, g_rules.carry_most - g_rules.clip); }
inline void ApplyCapacity(uint8_t* base) {
  pl::StoreU32(base, psg::kAmmoTypes + kAmmoType * psg::kAmmoTypeSize, uint32_t(SpareMost()));
}

// ---- The trigger (this PC's player) ----------------------------------------------------------------
struct Trigger {
  bool was = false;
  bool blocked = false;  // held since before the gun was ready for it: it has to be let go first
  float wait60 = 0.0f;   // until the next shot
  bool turn = false;     // the orders for the tick: a shot of Turn,
  bool launch = false;   // the catch leaves,
  bool beam = false;     // the beam is on
};
inline Trigger g_trigger;

// One look at the trigger. Returns what the gun is told: a click only when the clip is empty, so that it reloads.
inline bool Press(Trigger& t, bool pressed, uint8_t function, int cells, bool idle, bool holding) {
  const bool down = pressed && !t.was;
  t.was = pressed;
  t.beam = false;
  if (!pressed) t.blocked = false;
  if (!pressed || t.blocked) return false;
  if (function == kSnatch && holding) {  // launching is free
    if (down && idle) t.launch = t.blocked = true;
    return false;
  }
  if (cells <= 0) return down;
  if (function == kSnatch) {
    t.beam = idle;
  } else if (down && idle && t.wait60 <= 0.0f) {
    t.turn = true;
  }
  return false;
}

// ---- What can be taken ------------------------------------------------------------------------------
enum class Device : uint8_t {
  kNone = 0,
  kMine = 1,    // a mine of the game's kind (Timed, Proximity, Remote, Swap Mine): an object, named by its sync id
  kSentry = 2,  // a Laptop sentry or a Drone: the same
  kOrb = 3,     // a Pulsar's orb, an Arclight's emitter, a Toxious's gas mine: in lists of our own, named by
  kNode = 4,    // owner + number; Turn only
  kGas = 5,
  kGun = 6,     // a fighter's gun
  kSpider = 7,  // an Argos' spider: owner + number too, for both functions
};
struct Target {
  Device device = Device::kNone;
  std::string owner;    // whose it is
  uint32_t id = 0;
  uint8_t weapon = 0;   // the gun in the hand, or what the device was made by
  Vec at{};
  bool operator==(const Target& o) const { return device == o.device && owner == o.owner && id == o.id && weapon == o.weapon; }
};

// Object fields (N64 structs defaultobj, weaponobj and autogunobj; the same offsets on XBLA).
constexpr uint32_t kObjType = 3, kObjFlags = 8, kObjProp = 20, kObjModel = 24, kObjRealRot = 28, kObjHidden = 64;
constexpr uint32_t kObjCopy = 91;      // u8, bit 0x80: a copy of another PC's: it never explodes or aims by itself
constexpr uint32_t kObjWeaponNum = 92, kObjFunction = 95;
constexpr uint32_t kObjTimer240 = 98;  // s16: a mine's fuse in 240ths of a second; 1 = armed, -1 = just an item
constexpr uint32_t kGunTarget = 164, kGunTeams = 168, kGunAmmo = 169;  // a sentry's
constexpr uint8_t kTypeWeapon = 8, kTypeAutogun = 13;
constexpr uint32_t kFlagUncollectable = 0x00100000;
constexpr uint32_t kHiddenDeleting = 4, kHiddenFlying = 0x80;
constexpr uint32_t kPropObj = 4, kPropParent = 24, kPropChild = 28, kPropSyncId = 44;
constexpr uint32_t kChrTeam = 293;     // u8, one bit a team
constexpr uint32_t kModelScale = 20;   // f32 in the model
constexpr uint8_t kTimedMine = 32, kProximityMine = 33, kRemoteMine = 34, kSwapMine = 0x50;
constexpr uint8_t kGrenade = 30, kNBomb = 31, kKnife = 26, kLaptop = 14, kDrone = 0x46;
inline bool IsMine(uint8_t weapon) { return weapon == kTimedMine || weapon == kProximityMine || weapon == kRemoteMine || weapon == kSwapMine; }
// Launched as itself, without hovering.
inline bool IsThrown(uint8_t weapon) { return IsMine(weapon) || weapon == kGrenade || weapon == kNBomb || weapon == kKnife || weapon == kDrone; }
// A gun that can be pulled out of a hand: one of the game's own, from the Falcon 2 to the Remote Mine. Not fists, and
// not our custom weapons: hovering, they could only fire plain bullets. (Their mines and drones that stand somewhere
// are devices, and can be taken.)
inline bool CanSnatch(uint8_t weapon) { return weapon > 1 && weapon <= 34; }

// The proximity mines that are armed: the game's list of 30 weapon objects. A mine whose fuse is set again leaves it
// first, or it would be in there twice (and the second one would stay after the mine is gone).
constexpr uint32_t kProximityList = 0x82643858, kProximityMost = 30;
inline void ForgetProximity(uint8_t* base, uint32_t obj) {
  for (uint32_t i = 0; i < kProximityMost; ++i) {
    if (pl::LoadU32(base, kProximityList + i * 4) == obj) pl::StoreU32(base, kProximityList + i * 4, 0);
  }
}

inline bool Live(const uint8_t* base, uint32_t obj, uint32_t prop) {
  return obj && prop && pl::LoadU32(base, obj + kObjProp) == prop && pl::LoadU32(base, prop + kPropObj) == obj &&
         !(pl::LoadU32(base, obj + kObjHidden) & kHiddenDeleting);
}

// ---- What everybody has caught, the beams and the jams ---------------------------------------------------
struct Catch {
  Device device = Device::kNone;
  uint8_t weapon = 0, function = 0;  // (the function: a spider's kind)
  int rounds = 0;
};
inline std::map<std::string, Catch> g_catches;  // by thief

struct Beam {
  Target on;
  float age60 = 0.0f;
  float heard60 = 0.0f;  // since the last message about it: a beam whose end was lost goes out
};
inline std::map<std::string, Beam> g_beams;  // by thief

// A faulty gun. Its glitches come from `seed` alone, so that every PC sees sparks at the same moments.
struct Fault {
  float left60 = 0.0f;
  float next60 = 0.0f;    // until the next glitch
  float glitch60 = 0.0f;  // the one now lasts this much longer
  uint32_t seed = 0, count = 0;
  bool fires = false;     // in this glitch the gun goes off by itself; otherwise it jams
  bool Jams() const { return glitch60 > 0.0f && !fires; }
  bool Fires() const { return glitch60 > 0.0f && fires; }
};
// By victim and gun: whoever takes another gun has one that works, until they take the faulty one again.
inline std::map<std::pair<std::string, uint8_t>, Fault> g_faults;
inline const Fault* FaultOf(const std::string& who, uint8_t weapon) {
  const auto it = g_faults.find({who, weapon});
  return it == g_faults.end() ? nullptr : &it->second;
}
inline void Tick(Fault& f, float dt60) {
  f.left60 -= dt60;
  f.glitch60 -= dt60;
  f.next60 -= dt60;
  if (f.next60 > 0.0f) return;
  ++f.count;
  f.fires = dart::Noise(f.seed, f.count, 1) < 0.5f;
  f.glitch60 = g_rules.glitch_time * 60.0f;
  // Not like a clock: up to a third earlier or later, and never before this one is over.
  f.next60 = std::max(f.glitch60 + 15.0f, g_rules.glitch_every * 60.0f * (0.67f + 0.66f * dart::Noise(f.seed, f.count, 2)));
}

// The pull of this PC's player: what the beam is on, and for how long.
struct Pull {
  Target on;
  float time60 = 0.0f;
  float asked60 = -1.0f;  // since its owner was asked for it (-1: not yet)
};
inline Pull g_pull;
constexpr float kAnswer60 = 60.0f;  // no answer after this long: it failed

// A device that changed sides: it shines blue.
struct Turned {
  uint32_t obj = 0, prop = 0;
  std::string owner;
  float wait60 = 0.0f;  // a sentry holds its fire this long (on its new owner's PC)
};
inline std::vector<Turned> g_turned;

// ---- The hovering gun ------------------------------------------------------------------------------------
struct Gun {
  std::string owner;
  uint16_t id = 0;
  uint8_t weapon = 0;
  uint32_t obj = 0, prop = 0;  // its picture on this PC, an object of the game (0: could not be made)
  Vec from{}, to{};            // it flies from here to there and stays
  float age60 = 0.0f;
  float yaw = 0.0f, pitch = 0.0f;
  std::string target;          // whom it aims at
  float kick60 = 0.0f;
  // On its owner's PC:
  int rounds = 0;
  float health = 0.0f, wait60 = 0.0f, look60 = 0.0f;
};
inline std::vector<Gun> g_guns;
constexpr float kFlight60 = 36.0f;     // it needs this long to its place
constexpr float kFlightFar = 420.0f;   // which is at most this far away
constexpr int kLeastRounds = 6;        // a gun snatched empty still has these
constexpr float kGunRadius = 28.0f;    // a shot this near its middle hits it

inline Vec GunAt(const Gun& g) {
  const float t = std::min(1.0f, g.age60 / kFlight60), out = 1.0f - (1.0f - t) * (1.0f - t);
  Vec at = g.from + (g.to - g.from) * out;
  at.y += std::sin(g.age60 * 0.05f) * 6.0f * t;
  return at;
}

// How a hovering gun shoots: with the damage of its own function, within limits, at a pace that fits its kind.
struct Fire {
  float damage = 1.0f;
  float every60 = 40.0f;
  int hits = 70;      // %
};
constexpr uint32_t kFuncType = 0;  // u32: the low byte 1 = shoots, the next one: 0 single, 1 automatic, 2 a projectile
inline Fire FireOf(const uint8_t* base, uint8_t weapon, uint32_t weapons_table) {
  if (weapon > 0x2D) return {1.5f, 36.0f, 70};  // our own guns: their functions hold only a token damage
  const uint32_t def = pl::LoadU32(base, weapons_table + weapon * 4u), func = def ? pl::LoadU32(base, def + psg::kDefPrimary) : 0;
  if (!func) return {};
  const uint32_t type = pl::LoadU32(base, func + kFuncType);
  if ((type & 0xFF) != 1) return {1.0f, 40.0f, 70};
  if ((type >> 8 & 0xFF) == 2) return {4.0f, 110.0f, 60};  // launchers
  const float damage = pl::LoadF32(base, func + psg::kFuncDamage);
  if ((type >> 8 & 0xFF) == 1) return {std::clamp(damage, 0.4f, 2.0f), 9.0f, 45};
  if (weapon == 19) return {4.0f, 70.0f, 65};  // the Shotgun: all its pellets
  return {std::clamp(damage, 0.6f, 4.0f), damage > 2.0f ? 80.0f : 32.0f, 70};
}

// ---- The messages ------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kShot = 1,    // `owner` fired Turn: from `a` to `b`
  kAsk = 2,     // `owner` wants `target`: to the PC that decides (`snatch`: into the claw)
  kTaken = 3,   // ... which says yes: it is `owner`'s now
  kJam = 4,     // `owner` made the gun of `target` faulty
  kBeam = 5,    // `owner`'s beam is on `target` (device kNone: it is off)
  kLaunch = 6,  // `owner` launches the catch: from `a`, `b` = its speed (a gun: the place it flies to)
  kRest = 7,    // the launched object `id` lies at `a`, turned `b`
  kFire = 8,    // `owner`'s hovering gun shoots at `target` (`snatch`: it hits); a..b
  kHurt = 9,    // `target.owner` hit `owner`'s hovering gun: `amount`
  kEnd = 10,    // `owner`'s hovering gun `id` is gone, at `a` (`snatch`: shot down)
};
struct Message {
  Kind kind = kShot;
  uint8_t function = 0;
  bool snatch = false;
  uint16_t rounds = 0;
  uint32_t id = 0;
  float amount = 0.0f;
  Vec a{}, b{};
  Target target;
  std::string owner;
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline void Put32(std::vector<uint8_t>& out, uint32_t v) {
  for (int shift = 24; shift >= 0; shift -= 8) out.push_back(uint8_t(v >> shift));
}
inline uint32_t Get32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.function, uint8_t(m.snatch), uint8_t(m.target.device), m.target.weapon,
                           uint8_t(m.rounds >> 8), uint8_t(m.rounds), uint8_t(m.number >> 8), uint8_t(m.number)};
  Put32(out, m.id);
  Put32(out, m.target.id);
  for (const float v : {m.amount, m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z}) netmsg::PutF32(out, v);
  for (const std::string* s : {&m.owner, &m.target.owner, &m.from}) netmsg::PutName(out, *s);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 9 + 2 * 4 + 7 * 4;
  if (in.size() < kNames + 3 || in[0] < kShot || in[0] > kEnd || in[3] > uint8_t(Device::kSpider)) return false;
  m->kind = Kind(in[0]);
  m->function = in[1] & 1;
  m->snatch = in[2] != 0;
  m->target.device = Device(in[3]);
  m->target.weapon = in[4];
  m->rounds = uint16_t(in[5] << 8 | in[6]);
  m->number = uint16_t(in[7] << 8 | in[8]);
  m->id = Get32(&in[9]);
  m->target.id = Get32(&in[13]);
  size_t at = 17;
  for (float* v : {&m->amount, &m->a.x, &m->a.y, &m->a.z, &m->b.x, &m->b.y, &m->b.z}) {
    *v = netmsg::GetF32(&in[at]);
    if (!std::isfinite(*v)) return false;
    at += 4;
  }
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->target.owner) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;

// A gun this PC has to take out of a hand: the game refuses while the hand is busy, so it tries for a while.
struct Taking {
  Message ask;
  float left60 = 45.0f;
};
inline std::vector<Taking> g_taking;

// A launched object that flies on its thief's PC: once it lies still, the others are told where.
struct Flying {
  uint32_t obj = 0, prop = 0, id = 0;
  Vec last{};
  int still = 0;
  float age60 = 0.0f;
};
inline std::vector<Flying> g_flying;

// Shots of the fighters this PC runs, since the last tick: one may hit a hovering gun.
struct Shot {
  Vec from{}, to{};
  std::string by;
  float damage = 1.0f;
};
inline std::vector<Shot> g_shots;

// ---- How it looks --------------------------------------------------------------------------------------
// Its colour says which function is on: blue = Turn, amber = Snatch (and all that comes of it: beams, catches, hovering
// guns). The gun's own lights are painted in its texture, so there is that texture again with amber ones
// (main.cpp PdHijackGunTexture), as for the Scorpion. In other players' hands the gun stays blue.
constexpr uint32_t kBlue = 0x3C7DFF, kPale = 0xCFE0FF;
constexpr uint32_t kAmber = 0xFF8A1E, kAmberPale = 0xFFE2B8, kAmberText = 0xFFC070;
constexpr uint32_t kTexGun = 0xF98, kTexSnatch = 0xF99;  // tools/models/make_hijack.py
inline bool g_amber_gun = false;  // this PC's player holds it in Snatch, and the amber texture is loaded
struct Line {  // a shot of Turn, or of a hovering gun
  Vec a{}, b{};
  std::string owner;    // a shot of Turn starts at this fighter's gun
  bool turn = false;
  uint32_t seed = 0;
  float age60 = 0.0f;
};
constexpr float kTurnLine60 = 16.0f, kGunLine60 = 5.0f;
inline std::vector<Line> g_lines;
struct Flash {
  Vec at{};
  float size = 40.0f, age60 = 0.0f;
  bool amber = false;
};
constexpr float kFlash60 = 18.0f;
constexpr float kHoldAt[3] = {0.0f, 4.8f, 72.0f};        // the claw's middle in the model (hijack_model.py AXIS), where the catch is
constexpr float kBodyOrigin[3] = {0.0f, 1.17f, 42.99f};  // where joint 33 is in the model
constexpr uint32_t kBodyJoint = 33;
constexpr uint32_t kDefShortName = 0x44;                 // u16 in a weapon's definition: its name's text
inline std::vector<Flash> g_flashes;

// The HUD line by the ammo (perfect_dark_app.h DrawHijack), written by the game thread each frame.
struct Hud {
  std::string text;
  uint32_t rgb = 0xFFFFFF;
  float filled = -1.0f;  // a bar under it, 0 to 1 (-1: none)
  bool holds = false;    // this PC's player has the gun in hand
};
// Snatch's marks on the screen: brackets round everything it can take, a cross on a gun that it can't.
// Places and sizes in half screen heights, from the middle, y up.
struct Mark {
  float x = 0.0f, y = 0.0f, size = 0.0f;
  bool can = false;
  bool aimed = false;  // the beam is on it
  std::string name;
};
inline std::vector<Mark> g_marks;  // under g_hud_mutex
inline std::mutex g_hud_mutex;
inline Hud g_hud;
inline std::string g_note;      // for a moment instead of the line ("... TURNED YOUR MINE")
inline float g_note60 = 0.0f;
inline void Note(const std::string& text) { g_note = text, g_note60 = 150.0f; }

inline void Reset() {
  const std::lock_guard<std::mutex> lock(g_hud_mutex);
  g_note60 = 0.0f;
  g_trigger = {};
  g_pull = {};
  g_catches.clear();
  g_beams.clear();
  g_faults.clear();
  g_marks.clear();
  g_turned.clear();
  g_guns.clear();
  g_taking.clear();
  g_flying.clear();
  g_shots.clear();
  g_lines.clear();
  g_flashes.clear();
  g_seen.clear();
  g_inbox.clear();
}

}  // namespace pd::hijack
