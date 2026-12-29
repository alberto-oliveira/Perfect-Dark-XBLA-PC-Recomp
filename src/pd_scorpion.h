// Perfect Dark XBLA PC Recomp - the Scorpion, custom weapon 0x4C, after Turok 2's Scorpion Launcher.
//
//   - 1st function, Seeker Salvo: one pull of the trigger fires three weak missiles. Each goes after an
//     enemy near the sight: a different one if there are enough. A bracket marks them before the shot.
//   - 2nd function, Guided Salvo: the three follow the point under the shooter's sight until they hit.
//   - A salvo costs one pack.
//
// The Rocket Launcher's body (its skeleton, animations and reload) on the DY357's rules, and the trigger
// is ours: as the PSG (pd_psg.h), which has the steps that make such a weapon.
//
// The missiles are not game objects, only points that fly by simple rules (Fly). Every PC moves its own
// copy. The PC that runs the shooter (the host for a simulant) decides the rest: whom they seek, what
// they hit. It tells the others when they are fired and when one explodes, and in between, about ten
// times a second, where they are, so that the copies never drift apart.
//
// A blast is one of the game's own explosions, made by the shooter's PC, with a row of our own in the
// game's table of explosion types. So damage, scorch marks and who gets the kill work as they always do.
//
// Header-only, C++17. The game glue is in main.cpp, "The Scorpion".
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "pd_crossbow.h"
#include "pd_net_msg.h"
#include "pd_player.h"
#include "pd_psg.h"

namespace pd::scorpion {

namespace pl = pd::player;
using Vec = pl::Vec;

constexpr uint8_t kWeapon = 0x4C;          // pd_custom_weapons.h: a key card's number (solo only)
constexpr uint8_t kChannel = 14;           // pd_net_msg.h
constexpr uint8_t kRocketLauncher = 0x18;  // the weapon whose body and reload it has
constexpr uint32_t kAmmoType = 0x10;       // the game's "homing rockets": no weapon uses it
constexpr int kMissiles = 3;               // in a salvo

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextSeeker = 0x4CD1;
constexpr uint16_t kTextGuided = 0x4CD2;
constexpr uint16_t kTextPacks = 0x4CD3;
inline const char* const kSeekerName = "Seeker Salvo";
inline const char* const kGuidedName = "Guided Salvo";
inline const char* const kPacksName = "Scorpion Missiles";

// ---- The rules (the host's, pd_scorp_* in mod_settings.toml) ---------------------------------
struct Rules {
  float damage = 0.3f;     // one missile's, as the game counts explosions (the Detonator's scale)
  int blast_radius = 120;  // reaches this far at once
  int reach = 220;         // and this far in all
  int speed = 1300;        // units a second
  int turn = 120;          // how fast a seeking missile turns, degrees a second
  int turn_guided = 200;   // and a guided one
  int cone = 35;           // enemies this near the sight are sought, degrees
  int range = 3000;        // and this near, units
  float life = 5.0f;       // a missile explodes after this long, seconds
  float wait = 1.0f;       // between two salvos, seconds
  int clip = 2;            // packs
  int carry_most = 8;      // packs a player can carry, the clip's included
  int pickup_packs = 2;
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.damage, 100), f(r.blast_radius, 1), f(r.reach, 1), f(r.speed, 1), f(r.turn, 1), f(r.turn_guided, 1);
  f(r.cone, 1), f(r.range, 1), f(r.life, 100), f(r.wait, 100), f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_packs, 1);
}
constexpr uint32_t kBlobKey = 0x53435250;  // "SCRP"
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
inline uint32_t g_func_seeker = 0, g_func_guided = 0;

inline int SpareMost() { return std::max(0, g_rules.carry_most - g_rules.clip); }
inline void ApplyCapacity(uint8_t* base) {
  pl::StoreU32(base, psg::kAmmoTypes + kAmmoType * psg::kAmmoTypeSize, uint32_t(SpareMost()));
}

// The missiles' own explosion type: row 19 of the game's table, which nothing uses. It looks as the
// medium explosion (row 21) does; its strength is ours. As the Detonator's row (pd_crossbow.h InstallOwnRow).
constexpr uint32_t kOwnType = 19;
constexpr uint32_t kLookType = crossbow::kExplosionMedium;
inline void InstallOwnRow(uint8_t* base) {
  using namespace crossbow;
  const uint32_t own = kExplosionTable + scorpion::kOwnType * kExplosionRowSize;
  std::memcpy(base + own, base + kExplosionTable + kLookType * kExplosionRowSize, kExplosionRowSize);
  StoreRowF32(base, own + kRowBlastRadius, float(g_rules.blast_radius));
  StoreRowF32(base, own + kRowDamageRadius, float(g_rules.reach));
  StoreRowF32(base, own + kRowDamage, g_rules.damage);
}

// ---- A little vector arithmetic -------------------------------------------------------------------
inline Vec Add(Vec a, Vec b, float times = 1.0f) { return {a.x + b.x * times, a.y + b.y * times, a.z + b.z * times}; }
inline Vec Sub(Vec a, Vec b) { return Add(a, b, -1.0f); }
inline float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Length(Vec v) { return std::sqrt(Dot(v, v)); }
inline Vec Unit(Vec v) {
  const float l = Length(v);
  return l > 0.0001f ? Vec{v.x / l, v.y / l, v.z / l} : Vec{0.0f, 0.0f, 1.0f};
}
constexpr float kDegree = 0.01745329f;

// The direction `dir`, turned towards `want` by `most` radians at most (both of length 1).
inline Vec Turn(Vec dir, Vec want, float most) {
  const float angle = std::acos(std::clamp(Dot(dir, want), -1.0f, 1.0f));
  if (angle <= most) return want;
  if (angle > 3.1f) want = Unit(Add(want, {0.3f, 0.2f, -0.3f}));  // right behind: any way round will do
  // The part of `want` across `dir`: the way to turn.
  const Vec across = Unit(Add(want, dir, -Dot(dir, want)));
  return Unit(Add({dir.x * std::cos(most), dir.y * std::cos(most), dir.z * std::cos(most)}, across, std::sin(most)));
}

// The three sit at the corners of a triangle round the line of fire: where missile `i` of the salvo is,
// as a direction across `dir` (one up, one down on each side).
inline Vec Corner(Vec dir, int i) {
  const float flat = std::max(0.01f, std::hypot(dir.x, dir.z));
  const Vec right{-dir.z / flat, 0.0f, dir.x / flat};
  const Vec up{-dir.y * dir.x / flat, flat, -dir.y * dir.z / flat};
  const float a = (90.0f + 120.0f * float(i)) * kDegree;
  return Add({right.x * std::cos(a), right.y * std::cos(a), right.z * std::cos(a)}, up, std::sin(a));
}

// ---- The missiles -----------------------------------------------------------------------------------
constexpr float kSpreadSeeker = 9.0f, kSpreadGuided = 5.0f;  // they leave this far apart, degrees
constexpr float kLead = 25.0f;      // a seeker may leave the tube turned this far towards its target, degrees
constexpr float kFree60 = 8.0f;     // they fly this long before they steer, so that one sees them spread
constexpr float kApart = 16.0f;     // units each stays off the exact point, so that they don't fly as one
constexpr float kMissileRadius = 8.0f;
constexpr float kTold60 = 6.0f;     // the shooter's PC tells where they are this often, 60ths of a second

struct TrailPoint {
  Vec at{};
  float age60 = 0.0f;
};
struct Missile {
  bool flying = true;
  Vec at{}, was{}, dir{};
  std::string target;       // whom it seeks; empty: nobody (any more)
  // It is drawn this far from `at`, less and less: from the muzzle to the line of fire at first, and
  // after each message that moves it, so that nobody sees it jump.
  Vec off{};
  std::vector<TrailPoint> trail;
};
struct Salvo {
  std::string owner;
  uint16_t id = 0;          // its owner's PC's count of messages: with `owner` it names the salvo
  bool guided = false;
  bool has_goal = false;    // guided: the shooter still steers
  Vec goal{};               // to this point
  Vec heading{};            // the way it was fired
  float age60 = 0.0f, told60 = 0.0f;
  uint16_t last_told = 0;   // the number of the newest message about where they are
  Missile m[kMissiles];
  bool Flying() const { return m[0].flying || m[1].flying || m[2].flying; }
};
inline std::vector<Salvo> g_salvos;  // of everyone

// The way missile `i` leaves: spread out from the line of fire, a seeker already turned a little
// towards its target (`to` = where that is; nullptr: it has none).
inline Vec FirstDir(Vec aim, int i, bool guided, const Vec* to_dir) {
  Vec dir = to_dir ? Turn(aim, *to_dir, kLead * kDegree) : aim;
  const float spread = (guided ? kSpreadGuided : kSpreadSeeker) * kDegree;
  return Unit(Add(dir, Corner(aim, i), std::tan(spread)));
}

// Time passes for a missile. `goal`: the point it steers to; nullptr: back to the way the salvo was fired
// (`heading`), or with none it flies straight on.
inline void Fly(Missile& m, float dt60, const Vec* goal, const Vec* heading, float turn_degrees) {
  const float most = turn_degrees * kDegree * dt60 / 60.0f;
  if (goal) m.dir = Turn(m.dir, Unit(Sub(*goal, m.at)), most);
  else if (heading) m.dir = Turn(m.dir, *heading, most);
  m.was = m.at;
  m.at = Add(m.at, m.dir, float(g_rules.speed) * dt60 / 60.0f);
  const float keep = std::pow(0.88f, dt60);
  m.off = {m.off.x * keep, m.off.y * keep, m.off.z * keep};
}

// ---- Sharing out the targets ------------------------------------------------------------------------
struct Candidate {
  std::string who;
  float angle = 0.0f;  // off the sight, radians
};
// Whom the three seek: the nearest to the sight first. Three enemies: one each; two: the nearest gets
// two; one: all three.
inline std::vector<std::string> Share(std::vector<Candidate> found) {
  if (found.empty()) return {};
  std::sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) { return a.angle < b.angle; });
  const size_t n = std::min<size_t>(found.size(), kMissiles);
  std::vector<std::string> out;
  for (size_t i = 0; i < kMissiles; ++i) out.push_back(found[i % n].who);
  return out;
}
inline std::vector<std::string> g_marked;  // whom a salvo fired now would seek (this PC's player; for the brackets)

// ---- The trigger (this PC's player) ------------------------------------------------------------------
enum Order : uint8_t { kNothing = 0, kFireSeeker = 1, kFireGuided = 2 };
struct Trigger {
  bool was = false;
  float wait60 = 0.0f;  // until the next shot
  Order order = kNothing;
};
inline Trigger g_trigger;

// One look at the trigger: `packs` = in the clip. Returns what the gun is told: a click only when the
// clip is empty, so that it reloads.
inline bool Press(Trigger& t, bool pressed, bool guided, int packs, bool idle) {
  const bool down = pressed && !t.was;
  t.was = pressed;
  if (!down) return false;
  if (packs <= 0) return true;
  if (!idle || t.wait60 > 0.0f) {  // a held trigger counts once the gun is ready
    t.was = false;
    return false;
  }
  t.order = guided ? kFireGuided : kFireSeeker;
  return false;
}

// ---- The messages --------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kFired = 1,   // `owner` fired salvo `id` from points[0] along points[1] (value 1: guided, points[2] the goal); names: whom they seek
  kWhere = 2,   // where salvo `id` is: value = bits of those that fly (1, 2, 4) and 8 if it is steered; points: the goal, then each one's place and direction
  kBlown = 3,   // missile `value` of salvo `id` is gone, at points[0]
  kBurst = 4,   // its blast, when the game had no room for another explosion: every PC deals it to those it runs
};
struct Message {
  Kind kind = kFired;
  uint8_t value = 0;
  uint16_t id = 0, number = 0;  // `number`: the sender's count of messages
  std::string owner, from;      // `from`: the gamertag of the PC that sends it
  std::vector<Vec> points;
  std::vector<std::string> names;
};
constexpr size_t kPointsMost = 7, kNamesMost = 3;
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.value, uint8_t(m.id >> 8), uint8_t(m.id), uint8_t(m.number >> 8), uint8_t(m.number),
                           uint8_t(m.points.size()), uint8_t(m.names.size())};
  for (const Vec& p : m.points) netmsg::PutF32(out, p.x), netmsg::PutF32(out, p.y), netmsg::PutF32(out, p.z);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.from);
  for (const std::string& n : m.names) netmsg::PutName(out, n);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  if (in.size() < 8 || in[0] < kFired || in[0] > kBurst || in[6] > kPointsMost || in[7] > kNamesMost) return false;
  m->kind = Kind(in[0]);
  m->value = in[1];
  m->id = uint16_t(in[2] << 8 | in[3]);
  m->number = uint16_t(in[4] << 8 | in[5]);
  size_t at = 8;
  if (in.size() < at + in[6] * 12u) return false;
  m->points.resize(in[6]);
  for (Vec& p : m->points) {
    for (float* v : {&p.x, &p.y, &p.z}) {
      *v = netmsg::GetF32(&in[at]);
      if (!std::isfinite(*v)) return false;
      at += 4;
    }
  }
  if (!netmsg::GetName(in, &at, &m->owner) || !netmsg::GetName(in, &at, &m->from)) return false;
  m->names.resize(in[7]);
  for (std::string& n : m->names) {
    if (!netmsg::GetName(in, &at, &n)) return false;
  }
  constexpr size_t kPoints[] = {0, 3, 7, 1, 1};  // each kind's
  return m->points.size() == kPoints[m->kind] && (m->kind != kFired || m->names.size() == kMissiles);
}
inline uint16_t g_next_message = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here (not kWhere's: Salvo::last_told)
inline std::vector<Message> g_inbox;

// ---- Blasts that wait ----------------------------------------------------------------------------------
// The game has room for six explosions at a time. A blast that finds none free tries again for a few
// frames; then it goes without a picture of the game's (kBurst).
struct Blast {
  std::string owner;
  Vec at{};
  int tries = 0;
};
constexpr int kTriesMost = 10;
inline std::vector<Blast> g_blasts;
// What such a burst does to somebody whose chest is `away` from it (8 = full health): about as the game's.
inline float BurstDamage(float away) {
  const float t = 1.0f - away / float(std::max(1, g_rules.reach));
  return t > 0.0f ? g_rules.damage * 12.0f * t * t : 0.0f;
}
// It is seen as a ball of light, and heard as the medium explosion.
struct Burst {
  Vec at{};
  float age60 = 0.0f;
};
constexpr float kBurst60 = 26.0f;
constexpr uint16_t kSoundBurst = 0x809F;
inline std::vector<Burst> g_bursts;

// ---- How it looks (each PC's own) -----------------------------------------------------------------------
// Its colour says which function is on, as the Pulsar's: green = Seeker, blue = Guided. The lights are drawn in
// it. The green panels and lines of the gun itself are painted in its texture, so there is that texture again with
// blue ones, and a hook where the game takes a mesh's texture puts it in the place of the green one
// (main.cpp PdScorpGunTexture). In other players' hands the gun stays green, whichever function they use.
constexpr uint32_t kTexGun = 0xD93, kTexGuided = 0xD02;  // tools/models/make_scorpion.py
constexpr uint32_t kMissileSkins[2] = {0xD92, 0xD03};    // of a missile in the air, by function
constexpr float kTrail60 = 42.0f;         // a point of the smoke lasts this long
constexpr float kTrailStep = 20.0f;       // and is this far from the one before it, at least
struct Look {
  uint32_t colour[2] = {0x7CFF4A, 0x4AB4FF};  // by function
  bool blue_gun = false;                      // this PC's player holds it in the Guided function, and its texture is loaded
};
inline Look g_look;

// A missile's shape, for a lathe (main.cpp LatheShape): how far each ring is from the tail, its radius,
// and its row in the skin, 0 to 1 (make_scorpion.py PARTS).
constexpr float kMissileShape[][3] = {{0.0f, 1.0f, 0.01f},  {0.2f, 2.3f, 0.05f},  {2.6f, 2.0f, 0.13f},  {2.8f, 3.4f, 0.15f}, {5.2f, 3.4f, 0.23f},
                                      {5.6f, 2.9f, 0.25f},  {7.4f, 2.9f, 0.31f},  {7.8f, 3.3f, 0.33f},  {17.0f, 3.3f, 0.65f}, {18.2f, 3.3f, 0.71f},
                                      {21.5f, 2.7f, 0.82f}, {24.0f, 1.6f, 0.92f}, {25.4f, 0.4f, 0.98f}};
constexpr float kMissileMiddle = 12.0f;   // from its tail to the point that flies

// The engines' sound: the hoverbike's, which goes on until it is stopped. One for each salvo in the air.
constexpr uint16_t kSoundEngine = 0x1B4;
constexpr uint32_t kSoundsMost = 8;       // salvos heard at a time

// ---- The gun in the hands -------------------------------------------------------------------------------
// Its three prongs each fire one missile. The two cells on its deck (a mesh's units, scorpion_model.py CELLS): each glows while its pack is in
// the gun. The one in front goes dark first.
constexpr float kCellsAt[2] = {0.2f, 7.2f};
constexpr float kCellsHigh = 9.2f, kMiddleX = 8.7f, kTubesHigh = 3.25f, kTubesOut = 4.9f, kTubesEnd = 57.0f;
constexpr float kKick60 = 16.0f, kFlash60 = 7.0f;
constexpr float kOldPack60 = 22.0f;       // in a reload the old pack stays this long; then the hand brings the new one
struct Gun {
  float kick60 = 0.0f;       // left of the kick
  float loaded60 = 0.0f;     // since the pack in the chamber went in; 0: none is
  float reload60 = 0.0f;     // since the reload began
  bool reloading = false, filled = false;
  int packs_before = 0;      // as it began
};
inline Gun g_gun;

inline void AgeTrail(Missile& m, float dt60) {
  for (TrailPoint& p : m.trail) p.age60 += dt60;
  std::erase_if(m.trail, [](const TrailPoint& p) { return p.age60 >= kTrail60; });
  const Vec now = Add(m.at, m.off);
  if (m.flying && (m.trail.empty() || Length(Sub(now, m.trail.back().at)) >= kTrailStep)) m.trail.push_back({now, 0.0f});
}

inline void Reset() {
  g_salvos.clear();
  g_blasts.clear();
  g_bursts.clear();
  g_marked.clear();
  g_trigger = {};
  g_gun = {};
  g_seen.clear();
  g_inbox.clear();
}

}  // namespace pd::scorpion
