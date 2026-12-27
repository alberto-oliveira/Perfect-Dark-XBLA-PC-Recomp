// Perfect Dark XBLA PC Recomp - the orb launcher, custom weapon 0x4E ("Pulsar" until it has its name).
//
// It launches an orb that flies and bounces like a grenade, then loses its weight and hangs in the
// air. When it goes off there is a small, weak explosion, and laser shards fly out in every
// direction: the Shredder's shards (pd_shredder.h), in this weapon's colours.
//   - 1st function, Timed (yellow): goes off by itself, a moment after the shot.
//   - 2nd function, Proximity (green): once it floats, goes off when somebody comes near: an enemy,
//     or whoever fired it, as a proximity mine does (their teammates are safe). It has no
//     time limit, but an owner can only have a few out: one more sets off the oldest.
//   - Any shot that hits an orb sets it off. The kills are its owner's, whoever shot it.
//
// The RC-P120's body (its skeleton, animations and reload) on the DY357's rules; the trigger is
// ours, as the PSG's is (pd_psg.h).
//
// The orb is not a game object, only a point that moves by simple rules (Step). Every PC moves its
// own copy, in fixed steps of 1/60 s, so the frame rate doesn't change its path. The PC that runs
// its owner decides everything that matters (whom it hit, when it goes off) and says so in messages;
// they also carry the exact place and speed, so small differences between the PCs never add up.
//
// Header-only, C++17. The game glue is in main.cpp, "The orb launcher".
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "pd_net_msg.h"
#include "pd_player.h"
#include "pd_psg.h"
#include "pd_ricochet.h"  // Vec, Reflect

namespace pd::pulsar {

namespace pl = pd::player;
using ricochet::Vec;

constexpr uint8_t kWeapon = 0x4E;     // pd_custom_weapons.h: the Briefcase's number (solo only)
constexpr uint8_t kChannel = 15;      // pd_net_msg.h
constexpr uint8_t kRcp120 = 13;       // the weapon whose body and reload it has
constexpr uint32_t kAmmoType = 0x19;  // the micro cameras' (solo only)
constexpr uint8_t kTimed = 0, kProximity = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextTimed = 0x4CC5;
constexpr uint16_t kTextProximity = 0x4CC6;
constexpr uint16_t kTextOrbs = 0x4CC7;
inline const char* const kTimedName = "Timed Orb";
inline const char* const kProximityName = "Proximity Orb";
inline const char* const kOrbsName = "Pulsar Orbs";

// ---- The rules (the host's, pd_pulsar_* in mod_settings.toml) ----------------------------------
struct Rules {
  int speed = 1500;          // how fast an orb is launched, units a second
  float floats = 1.0f;       // it loses its weight after this long, seconds
  float fuse = 2.5f;         // a Timed orb goes off after this long
  int sensor = 200;          // a Proximity orb goes off when somebody is this near, units
  float delay = 0.3f;        // this long after it noticed them, seconds
  int most = 3;              // the most Proximity orbs one player has out
  int shootable = 1;         // 1 = any shot sets an orb off
  int shards = 16;
  float shard_damage = 1.0f; // each shard's, before its first bounce (full health = 8)
  int shard_loss = 35;       // what each bounce takes away, % of what was left
  int shard_bounces = 3;
  float blast = 1.0f;        // the explosion's damage
  int blast_reach = 150;     // and how far it reaches
  float touch = 0.5f;        // the damage of an orb that bounces off someone
  int clip = 4;
  int carry_most = 12;       // orbs a player can carry, the clip's included
  int pickup_orbs = 4;
  float wait = 0.8f;         // between two shots, seconds
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.speed, 1), f(r.floats, 100), f(r.fuse, 100), f(r.sensor, 1), f(r.delay, 100), f(r.most, 1), f(r.shootable, 1);
  f(r.shards, 1), f(r.shard_damage, 100), f(r.shard_loss, 1), f(r.shard_bounces, 1);
  f(r.blast, 100), f(r.blast_reach, 1), f(r.touch, 100);
  f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_orbs, 1), f(r.wait, 100);
}
constexpr uint32_t kBlobKey = 0x504C5352;  // "PLSR"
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
inline uint32_t g_func_timed = 0, g_func_proximity = 0;

// At least a clip: every orb goes through the spares on its way into the clip, so with room for none
// (a clip as large as all it carries) the gun could never be loaded.
inline int SpareMost() { return std::max(g_rules.clip, g_rules.carry_most - g_rules.clip); }
inline void ApplyCapacity(uint8_t* base) {
  pl::StoreU32(base, psg::kAmmoTypes + kAmmoType * psg::kAmmoTypeSize, uint32_t(SpareMost()));
}

// The explosion has a row of its own in the game's table (pd_crossbow.h kExplosionTable says what is
// in one): row 15, which nothing uses. It is the smallest one's, with our reach and damage.
constexpr uint32_t kBlastRow = 15, kSmallRow = 22;  // 22: the Phoenix's
constexpr uint32_t kBlastTable = 0x825CBC70, kBlastRowSize = 44;
constexpr uint32_t kRowBlastRadius = 0x14, kRowDamageRadius = 0x18, kRowDamage = 0x28;
inline void InstallBlast(uint8_t* base) {
  const uint32_t own = kBlastTable + kBlastRow * kBlastRowSize;
  std::copy_n(base + kBlastTable + kSmallRow * kBlastRowSize, kBlastRowSize, base + own);
  pl::StoreF32(base, own + kRowBlastRadius, float(g_rules.blast_reach) * 0.6f);
  pl::StoreF32(base, own + kRowDamageRadius, float(g_rules.blast_reach));
  // The game does up to four times this at once, and goes on hurting while the fire burns (at least 0.06
  // a time, some 14 times): divided by 8, someone 70 units away loses about the setting in all.
  pl::StoreF32(base, own + kRowDamage, g_rules.blast / 8.0f);
}

// ---- The orb ------------------------------------------------------------------------------------
constexpr float kRadius = 12.0f;
constexpr float kGravity = 1000.0f;      // units a second, each second: about a grenade's
constexpr float kFade60 = 30.0f;         // its weight goes away over this long
constexpr float kDrag = 0.93f;           // floating, it keeps this much of its speed each 60th of a second
constexpr float kChest = 100.0f;         // it hangs at least this far above the floor
constexpr float kHardBounce = 150.0f;    // slower than this into a surface it only slides along it
constexpr float kTargetRadius = 24.0f;   // a shot this near its middle hits it
constexpr int kSettle60 = 45;            // this long after it began to float, its owner's PC says where it is once more

struct Orb {
  std::string owner;
  uint16_t id = 0;           // with `owner` it names the orb
  uint8_t function = kTimed;
  Vec at{}, speed{};         // units, units a second
  int age60 = 0;             // steps since the shot
  float rise_to = -1.0e6f;   // floating, it comes up to this height
  bool rests = false;        // it lies still on the floor
  int touched60 = 0;         // no other fighter until then
  int triggered60 = -1;      // when it noticed somebody (-1: not yet)
  Vec shown_off{};           // it is drawn this far from where it is: a correction is not seen as a jump
  bool floating() const { return age60 >= int(g_rules.floats * 60.0f); }
};
inline std::vector<Orb> g_orbs;  // of everyone, the oldest first
inline float g_part60 = 0.0f;    // time not yet stepped, less than one step

inline Orb* Find(const std::string& owner, uint16_t id) {
  const auto it = std::find_if(g_orbs.begin(), g_orbs.end(), [&](const Orb& o) { return o.id == id && o.owner == owner; });
  return it == g_orbs.end() ? nullptr : &*it;
}

// One step of 1/60 s. `wall(from, to, &at, &normal)`: the first surface on that line, if any. True: it
// bounced off a surface hard enough to be heard.
template <typename Wall>
inline bool Step(Orb& o, Wall wall) {
  ++o.age60;
  const float floats60 = float(o.age60) - g_rules.floats * 60.0f;
  if (floats60 >= 0.0f) {
    o.rests = false;
    o.speed.y -= kGravity / 60.0f * std::max(0.0f, 1.0f - floats60 / kFade60);
    o.speed = o.speed * kDrag;
    if (o.rise_to > o.at.y) {  // up, slower as it gets there
      const float up = std::min(220.0f, (o.rise_to - o.at.y) * 3.0f);
      o.speed.y += (up - o.speed.y) * 0.2f;
    }
    if (floats60 > kFade60 && ricochet::Length(o.speed) < 2.0f) o.speed = {};
  } else if (!o.rests) {
    o.speed.y -= kGravity / 60.0f;
  }
  const float step = ricochet::Length(o.speed) / 60.0f;
  if (o.rests || step < 0.001f) return false;
  const Vec dir = o.speed * (1.0f / (step * 60.0f));
  Vec hit, normal;
  if (!wall(o.at, o.at + dir * (step + kRadius), &hit, &normal)) {
    o.at = o.at + dir * step;
    return false;
  }
  // It stops short of the surface, and is pushed off it when it came in at a flat angle.
  o.at = o.at + dir * std::max(0.0f, ricochet::Length(hit - o.at) - kRadius);
  const float gap = ricochet::Dot(o.at - hit, normal), push = std::min(3.0f, kRadius - gap);
  Vec other, other_normal;
  if (push > 0.05f && !wall(o.at, o.at + normal * (push + 1.0f), &other, &other_normal)) o.at = o.at + normal * push;
  const float into = -ricochet::Dot(o.speed, normal);
  if (into <= 0.0f) return false;
  const bool hard = into > kHardBounce;
  const Vec along = o.speed + normal * into;
  o.speed = along * (hard ? 0.78f : 0.96f) + normal * (hard ? into * 0.5f : 0.0f);
  o.rests = !hard && !o.floating() && normal.y > 0.7f && ricochet::Length(o.speed) < 40.0f;
  return hard;
}

// It bounces off somebody whose middle is at `body`: away from them, and slower.
inline void BounceOff(Orb& o, Vec body) {
  Vec out{o.at.x - body.x, 0.0f, o.at.z - body.z};
  const float l = ricochet::Length(out);
  out = l > 0.1f ? out * (1.0f / l) : Vec{0.0f, 1.0f, 0.0f};
  if (ricochet::Dot(o.speed, out) < 0.0f) o.speed = ricochet::Reflect(o.speed, out);
  o.speed = o.speed * 0.4f;
  o.touched60 = o.age60 + 20;
}

// Where shard `i` of `count` flies: all of them spread evenly over a ball (each one a turn of the
// golden angle further round and a little lower), the ball turned by the orb's number.
inline Vec ShardDirection(uint32_t seed, int i, int count) {
  const float y = 1.0f - 2.0f * (float(i) + 0.5f) / float(std::max(count, 1));
  const float r = std::sqrt(std::max(0.0f, 1.0f - y * y)), a = float(i) * 2.3999632f + float(seed % 628u) * 0.01f;
  return {std::cos(a) * r, y, std::sin(a) * r};
}

// ---- The trigger (this PC's player) ----------------------------------------------------------------
struct Trigger {
  bool was = false;
  bool blocked = false;  // held since before the gun was ready for it: it has to be let go first
  float wait60 = 0.0f;   // until the next shot
  bool order = false;    // fire (the trigger's hook can't call the game, so the tick does it)
};
inline Trigger g_trigger;

// One look at the trigger. Held, it fires on and on. Returns what the gun is told: a click only when
// the clip is empty, so that it reloads.
inline bool Press(Trigger& t, bool pressed, int orbs, bool idle) {
  const bool down = pressed && !t.was;
  t.was = pressed;
  if (!pressed) t.blocked = false;
  if (!pressed || t.blocked) return false;
  if (orbs <= 0) return down;
  if (idle && t.wait60 <= 0.0f) t.order = true;
  return false;
}

// ---- The messages ------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kFired = 1,      // `owner` launched orb `id` (this message's number)
  kMoves = 2,      // where it is and how fast (after a bounce; as it begins to float)
  kTouched = 3,    // the same, and it bounced off `who`
  kShot = 4,       // `who` shot it: its owner's PC sets it off
  kNoticed = 5,    // a Proximity orb noticed somebody
  kBurst = 6,      // it goes off at `at`
};
struct Message {
  Kind kind = kFired;
  uint8_t function = 0;
  uint16_t id = 0, age60 = 0;
  Vec at{}, speed{};
  float rise_to = -1.0e6f;
  std::string owner, who;
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.function};
  for (const uint16_t v : {m.id, m.age60, m.number}) out.push_back(uint8_t(v >> 8)), out.push_back(uint8_t(v));
  for (const float v : {m.at.x, m.at.y, m.at.z, m.speed.x, m.speed.y, m.speed.z, m.rise_to}) netmsg::PutF32(out, v);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.who);
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 2 + 3 * 2 + 7 * 4;
  if (in.size() < kNames + 3 || in[0] < kFired || in[0] > kBurst || in[1] > kProximity) return false;
  m->kind = Kind(in[0]);
  m->function = in[1];
  size_t at = 2;
  for (uint16_t* v : {&m->id, &m->age60, &m->number}) *v = uint16_t(in[at] << 8 | in[at + 1]), at += 2;
  for (float* v : {&m->at.x, &m->at.y, &m->at.z, &m->speed.x, &m->speed.y, &m->speed.z, &m->rise_to}) {
    *v = netmsg::GetF32(&in[at]);
    if (!std::isfinite(*v)) return false;
    at += 4;
  }
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->who) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;

// Shots of the fighters this PC runs, since the last tick: one may hit an orb.
struct Shot {
  Vec from{}, to{};
  std::string by;
};
inline std::vector<Shot> g_shots;

// ---- How it looks --------------------------------------------------------------------------------------
constexpr uint32_t kColour[2] = {0xFFC21A, 0x35FF5A};  // the lights of each function
constexpr uint32_t kTexBolt[2] = {0xD98, 0xD99}, kTexRing[2] = {0xD9A, 0xD9B};  // tools/models/make_pulsar.py
constexpr uint32_t kTexSkin[2] = {0xD9E, 0xD9F};       // the ball itself
constexpr float kBall = 11.0f;                         // how big it is drawn (kRadius keeps it clear of walls)

// The orb is made like a naval mine: twelve pentagonal metal plates round a ball of light, which shows
// through the gaps between them, and a stud on the middle of each plate. All sizes for a ball of size 1.
constexpr float kCore = 0.86f;        // the ball of light
constexpr float kPlateFoot = 0.84f;   // a plate reaches from here
constexpr float kPlateEdge = 0.96f;   // to here, where its edge is cut off at a slant
constexpr float kPlateTop = 1.0f;
constexpr float kPlateWide = 0.79f;   // 1 = the plates touch each other
constexpr float kStudWide = 0.17f, kStudTop = 0.11f, kStudHigh = 1.24f;
// Where things are in the skin (make_pulsar.py orb_skin): the middle of each quarter.
constexpr float kSkinMetal[2] = {0.25f, 0.25f}, kSkinCore[2] = {0.75f, 0.25f}, kSkinStud[2] = {0.75f, 0.75f};
constexpr float kSkinHalf = 0.22f;    // from there to the quarter's edge
constexpr float kSkinWall = 0.25f, kSkinWallFoot = 0.52f, kSkinWallEdge = 0.98f;  // a plate's side: lit at its foot

// The middles of the twelve plates: the corners of an icosahedron.
inline Vec PlateMiddle(int i) {
  constexpr float a = 0.5257311f, b = 0.8506508f;
  const float s = i & 1 ? -a : a, t = i & 2 ? -b : b;
  if (i < 4) return {s, t, 0.0f};
  if (i < 8) return {0.0f, s, t};
  return {t, 0.0f, s};
}

// How bright an orb's light is now, 0 to 1. It beats: a Timed orb's faster and faster until it goes off,
// a Proximity orb's calmly until it has noticed somebody.
inline float Light(const Orb& o) {
  float beats;
  if (o.function == kTimed) {
    // Its beats a second are 2.5 / (seconds left + 0.2), about 1 at first and 12 at the end; this is their sum.
    const float left = std::max(0.0f, g_rules.fuse - float(o.age60) / 60.0f);
    beats = 2.5f * std::log((g_rules.fuse + 0.2f) / (left + 0.2f));
  } else {
    beats = float(o.triggered60 >= 0 ? (o.age60 - o.triggered60) * 12 : o.age60) / 60.0f;
  }
  return 0.5f - 0.5f * std::cos(beats * 6.2831853f);
}

// The gun in the hands: the RC-P120's joints and parts.
constexpr uint32_t kBodyJoint = 33, kBoltJoint = 34, kMagazineJoint = 39, kSpareJoint = 40;
constexpr uint32_t kMagazinePart = 0x28, kSparePart = 0x29;
constexpr float kKick60 = 16.0f;
inline float g_kick60 = 0.0f;  // after a shot
// Places in its mesh (tools/models/blender/pulsar_model.py): x = left, y = up, z = forward. What we draw
// on the gun is never hidden by it (or by the hand), so all of it lies where nothing comes in front.
constexpr uint32_t kTexGun = 0xD9C;
constexpr pl::Vec kBodyOrigin{0.0f, -0.5f, -3.1f};
// The rack on its top: the orbs from the first to go.
constexpr int kSeats = 4;
constexpr float kRackHigh = 9.45f, kOrbsAt[kSeats] = {1.6f, -1.9f, -5.4f, -8.9f}, kOrbInRack = 1.6f;
constexpr float kRackHalo = 2.6f;
// Its lights: a line along the housing's left edge, and an arc on the left of the two coil rings and the
// mouth (below the charging handle, which hides their tops).
constexpr float kLineWide = 0.10f, kLineGlow = 0.42f;
constexpr pl::Vec kEdgeLine[3] = {{2.69f, 6.98f, -10.9f}, {2.73f, 7.08f, -7.0f}, {2.73f, 7.08f, 1.1f}};
constexpr float kBarrelHigh = 2.6f, kArcFrom = 66.0f, kArcTo = 102.0f;  // degrees: 0 = up, 90 = left
struct Coil {
  float z, radius;
};
constexpr Coil kCoils[3] = {{16.4f, 4.39f}, {19.2f, 4.39f}, {23.46f, 4.91f}};
// The charging handle: how far forward of the body's joint it rests, and how far back it has come when the
// first orb of a reload rises into the rack.
constexpr float kBoltRest = 14.8f, kBoltPulled = 1.5f;

inline float g_slide = 0.0f;               // how far the orbs in the rack still have to move up
inline float g_rise[kSeats] = {};          // how big each of them is, 0 to 1: a new one grows in its seat
inline bool g_full = false;                // in a reload, once the handle has been pulled
inline int g_before = 0;                   // the orbs in the gun when the reload began

struct Lit {  // the light at a gun that has just fired
  std::string owner;
  Vec at{};
  uint8_t function = 0;
  float age60 = 0.0f;
};
constexpr float kLit60 = 9.0f;
inline std::vector<Lit> g_shots_lit;
struct Flash {  // an orb that has just gone off
  Vec at{};
  uint8_t function = 0;
  uint32_t seed = 0;
  float age60 = 0.0f;
};
constexpr float kFlash60 = 22.0f;
inline std::vector<Flash> g_flashes;

inline void Reset() {
  g_orbs.clear();
  g_flashes.clear();
  g_shots_lit.clear();
  g_shots.clear();
  g_part60 = 0.0f;
  g_trigger = {};
  g_seen.clear();
  g_inbox.clear();
}

}  // namespace pd::pulsar
