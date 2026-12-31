// Perfect Dark XBLA PC Recomp - the Argos R1, custom weapon 0x3A: a launcher whose spiders attack
// whoever LOOKS at them.
//
//   - 1st function, Watcher (red eye): sticks to a floor, a wall or a ceiling, and burns whoever looks
//     at it with a continuous laser.
//   - 2nd function, Hunter (green eye): waits on the floor and runs at whoever looks at it. It swerves
//     when their crosshair comes near, stops a moment after they look away, and close by it crouches,
//     leaps, explodes and poisons.
//   - Only its owner's enemies wake a spider. A few shots or any explosion destroy it.
//
// The Tranquilizer's body (its skeleton, animations and reload) on the DY357's rules; the trigger is ours, as
// the Pulsar's is (pd_pulsar.h).
//
// ---- Who decides what ------------------------------------------------------------------------------
// The spiders are not game objects: every PC keeps the same list, named by owner and number.
//   - Each PC knows only what its OWN player looks at (the host also knows it for the simulants). It
//     tells everyone: kLooks, kLooksAway.
//   - The PC of the spider's owner decides where it lands, whom it attacks (the first who looked) and
//     when it is destroyed.
//   - The laser hurts on the victim's PC, so that looking away works at once.
//   - A Hunter is moved by the PC of whoever it chases: the crosshair it runs from is exact only there.
//     That PC says where the spider is ten times a second. If its player dies or leaves, the owner's PC
//     puts the spider back to sleep where it last was.
//
// Header-only, C++17. The game glue is in main.cpp, "The Argos R1".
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
#include "pd_ricochet.h"  // Vec, Reflect

namespace pd::argos {

namespace pl = pd::player;
using ricochet::Vec;

constexpr uint8_t kWeapon = 0x3A;     // pd_custom_weapons.h: the AutoSurgeon's number (solo only)
constexpr uint8_t kChannel = 20;      // pd_net_msg.h
constexpr uint8_t kBody28 = 28;       // the Tranquilizer: the weapon whose body and reload it has
constexpr uint32_t kAmmoType = 0x16;  // the Psychosis Gun's (solo only)
constexpr uint8_t kWatcher = 0, kHunter = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextWatcher = 0x4C43;  // "Suitcase"
constexpr uint16_t kTextHunter = 0x4C44;   // "Disguise"
constexpr uint16_t kTextSpiders = 0x4C48;  // "Suicide Pill"
inline const char* const kWatcherName = "Watcher";
inline const char* const kHunterName = "Hunter";
inline const char* const kSpidersName = "Argos Spiders";

// ---- The rules (the host's, pd_argos_* in mod_settings.toml) -------------------------------------
struct Rules {
  int most = 2;              // spiders one player has out; one more and the oldest folds up
  int size = 80;             // how big a spider is, % of its model
  int hits = 2;              // shots that destroy one
  int angle = 15;            // looking at it: it is this near the middle of the view, degrees
  int range = 2000;          // a Watcher is woken from this far, units
  int sight = 1500;          // a Hunter from this far
  float warning = 0.4f;      // between waking and attacking, seconds
  float laser = 1.0f;        // the laser's damage a second at first (full health = 8)
  float laser_full = 2.5f;   // and after `laser_grows`
  float laser_grows = 2.0f;  // seconds
  int laser_bots = 50;       // its damage to simulants, %: they can't choose to look away
  int run = 550;             // how fast a Hunter runs, units a second
  float stops = 1.0f;        // it stops this long after its target looked away, seconds
  int swerve = 8;            // it swerves when the crosshair is this near, degrees
  float pause = 0.25f;       // and stands still this long after it, seconds
  int pounce = 250;          // it crouches and leaps from this near, units
  float crouch = 0.35f;      // seconds
  float blast = 2.0f;        // the explosion's damage
  int blast_reach = 220;
  int shards = 8;            // the lasers that fly out of it (the Pulsar's, which has 16; these don't bounce)
  float shard_damage = 0.7f; // each one's; about three hit whoever it leapt at
  int poison_ticks = 4;      // one a second
  float poison = 0.4f;       // each tick's damage
  int speed = 1500;          // how fast a spider is launched, units a second
  float wait = 0.8f;         // between two launches, seconds
  int clip = 1;              // one egg in the ring
  int carry_most = 6;        // spiders a player can carry, the clip's included
  int pickup = 2;
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.most, 1), f(r.size, 1), f(r.hits, 1), f(r.angle, 1), f(r.range, 1), f(r.sight, 1), f(r.warning, 100);
  f(r.laser, 100), f(r.laser_full, 100), f(r.laser_grows, 100), f(r.laser_bots, 1);
  f(r.run, 1), f(r.stops, 100), f(r.swerve, 1), f(r.pause, 100), f(r.pounce, 1), f(r.crouch, 100);
  f(r.blast, 100), f(r.blast_reach, 1), f(r.shards, 1), f(r.shard_damage, 100), f(r.poison_ticks, 1), f(r.poison, 100);
  f(r.speed, 1), f(r.wait, 100), f(r.clip, 1), f(r.carry_most, 1), f(r.pickup, 1);
}
constexpr uint32_t kBlobKey = 0x4152474F;  // "ARGO"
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
inline uint32_t g_func_watcher = 0, g_func_hunter = 0;

// At least a clip beside the clip's: every spider goes through the spares (pd_pulsar.h SpareMost).
inline int SpareMost() { return std::max(g_rules.clip, g_rules.carry_most - g_rules.clip); }
inline void ApplyCapacity(uint8_t* base) {
  pl::StoreU32(base, psg::kAmmoTypes + kAmmoType * psg::kAmmoTypeSize, uint32_t(SpareMost()));
}

// The Hunter's explosion has a row of its own in the game's table (as pd_pulsar.h InstallBlast): row 5,
// which only the firing range's targets use. It is a small one, like the Pulsar's: the lasers do the rest.
constexpr uint32_t kBlastRow = 5, kLikeRow = 22;  // 22: the Phoenix's
constexpr uint32_t kBlastTable = 0x825CBC70, kBlastRowSize = 44;
constexpr uint32_t kRowBlastRadius = 0x14, kRowDamageRadius = 0x18, kRowDamage = 0x28;
inline void InstallBlast(uint8_t* base) {
  const uint32_t own = kBlastTable + kBlastRow * kBlastRowSize;
  std::copy_n(base + kBlastTable + kLikeRow * kBlastRowSize, kBlastRowSize, base + own);
  pl::StoreF32(base, own + kRowBlastRadius, float(g_rules.blast_reach) * 0.6f);
  pl::StoreF32(base, own + kRowDamageRadius, float(g_rules.blast_reach));
  pl::StoreF32(base, own + kRowDamage, g_rules.blast / 8.0f);  // it burns on: in all about the setting (pd_pulsar.h)
}

// ---- The spider ------------------------------------------------------------------------------------
constexpr float kGravity = 1000.0f;     // units a second, each second
constexpr float kMiddle = 12.0f;        // its middle is this far above what it stands on, at full size
constexpr float kTargetRadius = 26.0f;  // a shot this near its middle hits it, at full size
constexpr float kDrawRadius = 45.0f;    // all of it, its lights too, is this near its feet, at full size
constexpr size_t kDrawWhole = 24;       // the most that are drawn whole at once; of the others only the lights
inline float Size() { return float(g_rules.size) / 100.0f; }
constexpr float kKeepsLooking = 1.2f;   // the angle is this much wider for whoever looks already

enum State : uint8_t {
  kFlies,     // launched
  kSleeps,
  kNotices,   // somebody looks at it: the eye opens
  kAttacks,   // a Watcher burns, a Hunter runs
  kCrouches,  // a Hunter, just before the leap
  kLeaps,
};

struct Spider {
  std::string owner;
  uint16_t id = 0;             // with `owner` it names the spider
  uint8_t function = kWatcher;
  State state = kFlies;
  float since60 = 0.0f;        // in this state
  Vec at{}, speed{};           // its feet; units, units a second
  Vec normal{0.0f, 1.0f, 0.0f};  // of what it stands on
  int age60 = 0;               // steps since the launch
  int touched60 = 0;           // it bounces off no other fighter until then
  bool halted = false;         // it hit something here; its owner's PC has not said yet where it stuck
  Vec shown_off{};             // it is drawn this far from where it is: a correction is not seen as a jump
  int hits = 0;                // shots so far (counted by its owner's PC)
  bool turned = false;         // the CI Rogue has made it somebody else's: a blue light shows it
  float blind60 = 0.0f;        // nobody can wake it for so long, because of that
  std::string target;          // whom it attacks
  std::vector<std::string> lookers;  // who looks at it, the first one first

  // On the PC that runs its target:
  float burn60 = 0.0f;         // how long the laser has burned them
  float tick60 = 0.0f;         // until its next bite
  float away60 = 0.0f;         // how long they have not looked at the Hunter
  float swerve60 = 0.0f, pause60 = 0.0f, calm60 = 0.0f;  // left of the swerve, of the pause after it, until the next
  float zig60 = 0.0f;          // until the next turn of its zigzag
  float side = 1.0f;           // which way it swerves or zigzags
  float stuck60 = 0.0f;        // how long it has come no nearer
  float nearest = 1.0e6f;
  int tell60 = 0;              // steps until the next word to the other PCs
  float heard60 = 0.0f;        // elsewhere: since the last word from there

  // How it looks:
  float eye = 0.0f;            // how far its eye is open, 0 to 1
  float walk = 0.0f;           // how far it has walked, for its legs
  float stands = 0.0f;         // 0 lies flat, 1 stands
  Vec faces{0.0f, 0.0f, 1.0f};
  float light = -1.0f;         // how bright its metal is, from its room's lights (-1: not looked up yet)
};
// The metal's brightness in a room of brightness 0 to 1: it never goes quite black, or it couldn't be seen in time.
inline float Shade(float room) { return 0.30f + 0.70f * std::clamp(room, 0.0f, 1.0f); }
inline std::vector<Spider> g_spiders;  // of everyone, the oldest first
inline float g_part60 = 0.0f;          // time not yet stepped, less than one step

inline Spider* Find(const std::string& owner, uint16_t id) {
  const auto it = std::find_if(g_spiders.begin(), g_spiders.end(), [&](const Spider& s) { return s.id == id && s.owner == owner; });
  return it == g_spiders.end() ? nullptr : &*it;
}
inline Vec Middle(const Spider& s) { return s.at + s.normal * (kMiddle * Size()); }
inline bool Landed(const Spider& s) { return s.state != kFlies; }
inline float Reach(const Spider& s) { return float(s.function == kHunter ? g_rules.sight : g_rules.range); }
inline void Enter(Spider& s, State state) {
  s.state = state;
  s.since60 = 0.0f;
}

// One step of 1/60 s in the air. `wall(from, to, &at, &normal)`: the first surface on that line, if
// any. True: it has landed. A Hunter only lands on a floor: off a wall or a ceiling it falls.
template <typename Wall>
inline bool Fly(Spider& s, Wall wall) {
  ++s.age60;
  s.speed.y -= kGravity / 60.0f;
  const float step = ricochet::Length(s.speed) / 60.0f;
  if (step < 0.001f) return false;
  constexpr float kBody = 6.0f;
  const Vec dir = s.speed * (1.0f / (step * 60.0f));
  Vec hit, normal;
  if (!wall(s.at, s.at + dir * (step + kBody), &hit, &normal)) {
    s.at = s.at + dir * step;
    return false;
  }
  if (s.function == kHunter && normal.y < 0.7f) {
    s.at = hit + normal * (kBody + 4.0f);
    s.speed = {normal.x * 60.0f, std::min(0.0f, s.speed.y * 0.2f), normal.z * 60.0f};
    return false;
  }
  s.at = hit + normal * 0.5f;
  s.normal = normal;
  s.speed = {};
  return true;
}
// It bounces off somebody whose middle is at `body`.
inline void BounceOff(Spider& s, Vec body) {
  Vec out{s.at.x - body.x, 0.0f, s.at.z - body.z};
  const float l = ricochet::Length(out);
  out = l > 0.1f ? out * (1.0f / l) : Vec{0.0f, 1.0f, 0.0f};
  if (ricochet::Dot(s.speed, out) < 0.0f) s.speed = ricochet::Reflect(s.speed, out);
  s.speed = s.speed * 0.3f;
  s.touched60 = s.age60 + 20;
}

// The laser's damage a second after it has burned somebody for `burn60`.
inline float LaserDamage(float burn60) {
  const float t = std::clamp(burn60 / std::max(1.0f, g_rules.laser_grows * 60.0f), 0.0f, 1.0f);
  return g_rules.laser + (g_rules.laser_full - g_rules.laser) * t;
}

// ---- Running -----------------------------------------------------------------------------------------
constexpr float kStepUp = 45.0f;       // it climbs a step this high
constexpr float kDropMost = 400.0f;    // and jumps down no further than this,
constexpr float kDropLittle = 120.0f;  // or this, unless its target is down there: it could not climb out of a hole
constexpr float kGivesUp60 = 90.0f;    // this long without coming nearer, it stands and waits

// Where a Hunter wants to run in this step: the direction (level, 1 long), and how fast as a part of
// its speed; 0 = it stands still. `to` = its target, from its place; `aim_off` = how far the target's
// crosshair is from it, degrees; `random()` = 0 to 1.
template <typename Random>
inline float Steer(Spider& s, Vec to, float aim_off, Vec* dir, Random random) {
  const float l = std::hypot(to.x, to.z);
  if (l < 1.0f) return 0.0f;
  const Vec ahead{to.x / l, 0.0f, to.z / l}, across{-ahead.z, 0.0f, ahead.x};
  s.calm60 = std::max(0.0f, s.calm60 - 1.0f);
  if (s.swerve60 > 0.0f) {  // off to one side, faster
    if ((s.swerve60 -= 1.0f) <= 0.0f) s.pause60 = g_rules.pause * 60.0f;
    *dir = ahead * 0.3f + across * (s.side * 0.954f);
    return 1.35f;
  }
  if (s.pause60 > 0.0f) {  // now is the time to shoot it
    s.pause60 -= 1.0f;
    s.calm60 = 30.0f;      // it needs this long before it can swerve again
    return 0.0f;
  }
  if (aim_off < float(g_rules.swerve) && s.calm60 <= 0.0f) {
    s.side = random() < 0.5f ? -1.0f : 1.0f;
    s.swerve60 = 12.0f + 6.0f * random();
  }
  if ((s.zig60 -= 1.0f) <= 0.0f) {
    s.zig60 = 12.0f + 16.0f * random();
    s.side = -s.side;
  }
  constexpr float kZig = 0.45f;  // about 24 degrees to either side
  const float n = 1.0f / std::sqrt(1.0f + kZig * kZig);
  *dir = ahead * n + across * (s.side * kZig * n);
  return 1.0f;
}

// One step along `dir`, `length` units. `floor(point, &height)`: the floor under a point; `wall` as for
// Fly; `drop` = how far it may jump down. If the way is blocked it tries further and further to either side. False: there is no way.
template <typename Floor, typename Wall>
inline bool Walk(Spider& s, Vec dir, float length, float drop, Floor floor, Wall wall) {
  constexpr float kTurns[7] = {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.9f, -1.9f};  // radians
  constexpr float kBody = 20.0f, kHigh = 24.0f;  // how far ahead it looks, and how high above its feet
  for (const float turn : kTurns) {
    const float c = std::cos(turn * s.side), n = std::sin(turn * s.side);
    const Vec way{dir.x * c - dir.z * n, 0.0f, dir.x * n + dir.z * c};
    const Vec next = s.at + way * length;
    float height = 0.0f;
    if (!floor(Vec{next.x, s.at.y + kStepUp, next.z}, &height) || height < s.at.y - drop) continue;
    // Clear at its body's height, following the slope.
    const float rise = std::clamp(height - s.at.y, -kStepUp, kStepUp);
    Vec hit, normal;
    if (wall(s.at + Vec{0.0f, kHigh, 0.0f}, next + way * kBody + Vec{0.0f, kHigh + rise, 0.0f}, &hit, &normal) && normal.y < 0.7f) continue;
    s.at.x = next.x;
    s.at.z = next.z;
    s.faces = way;
    s.walk += length;
    if (height >= s.at.y - 12.0f) {  // the ground, or a small step
      s.at.y = height;
      s.speed.y = 0.0f;
    }
    return true;
  }
  return false;
}
// It falls to the floor at `height`, if it is above it.
inline void Fall(Spider& s, float height) {
  if (s.at.y <= height) {
    s.at.y = height;
    s.speed.y = 0.0f;
    return;
  }
  s.speed.y -= kGravity / 60.0f;
  s.at.y = std::max(height, s.at.y + s.speed.y / 60.0f);
}

// The leap: the speed that takes it from `from` to `to` in `seconds`.
constexpr float kLeapSeconds = 0.4f, kLeapMost60 = 60.0f, kLeapHits = 45.0f, kLeapFrom = 10.0f;
inline Vec LeapSpeed(Vec from, Vec to, float seconds) {
  const Vec way = to - from;
  return {way.x / seconds, way.y / seconds + 0.5f * kGravity * seconds, way.z / seconds};
}

// ---- Poison ------------------------------------------------------------------------------------------
struct Poison {
  int ticks = 0;
  float next60 = 60.0f;
  std::string by;
};
inline std::map<std::string, Poison> g_poisons;  // only the fighters this PC runs

// ---- The trigger (this PC's player; as pd_pulsar.h's) ------------------------------------------------
struct Trigger {
  bool was = false;
  bool blocked = false;  // held since before the gun was ready for it: it has to be let go first
  float wait60 = 0.0f;   // until the next launch
  bool order = false;    // launch (the trigger's hook can't call the game, so the tick does it)
};
inline Trigger g_trigger;
// One look at the trigger. Returns what the gun is told: a click only when the clip is empty, so it reloads.
inline bool Press(Trigger& t, bool pressed, int loaded, bool idle) {
  const bool down = pressed && !t.was;
  t.was = pressed;
  if (!pressed) t.blocked = false;
  if (!pressed || t.blocked) return false;
  if (loaded <= 0) return down;
  if (idle && t.wait60 <= 0.0f) t.order = true;
  return false;
}

// ---- The launcher in the hands ------------------------------------------------------------------------
// The Tranquilizer's joints and parts, with our eggs for its capsules (tools/models/blender/argos_model.py says how it is
// made; places in the mesh's units, x to the left, y up, z ahead). The ring that holds the egg hangs on a joint that the
// game's gun has no part on, so our code puts it in its place.
constexpr uint32_t kBodyJoint = 33, kEggJoint = 36, kRingJoint = 37, kHandEggJoint = 38;
constexpr uint32_t kEggPart = 0x29, kHandEggPart = 0x2A;
constexpr Vec kEggRest{0.0f, 6.0f, 7.25f};    // where joint 36 rests
constexpr Vec kEggMiddle{0.0f, 0.5f, 0.35f};  // the egg's middle, from its joint
constexpr float kEggEye = 3.8f;               // its eye, this far along y from the middle
constexpr float kEggKnee = 2.75f;             // the balls at its knees, this far from its axis
constexpr Vec kFangBall{4.85f, 3.3f, 8.8f};   // the light on the left fang, from the body's joint (which rests at y -2.5)
constexpr float kOut60 = 6.0f, kOutFar = 22.0f;  // a launched egg flies out of the ring: how long, how far
constexpr float kNext60 = 15.0f;                 // and the next one grows in it, when the clip has more

// ---- The messages -------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kFired = 1,      // `owner` launched spider `id` (this message's number) from `at`
  kMoves = 2,      // where it is and how fast (off somebody in its way)
  kStuck = 3,      // it has landed at `at`, on a surface facing `speed`
  kLooks = 4,      // `who` looks at it
  kLooksAway = 5,  // and no longer
  kWakes = 6,      // it attacks `who` (from its owner's PC)
  kRuns = 7,       // where the Hunter is and how fast it runs (from its target's PC)
  kStops = 8,      // it goes back to sleep at `at`
  kCrouch = 9,     // it crouches at `at`, facing `speed`
  kLeap = 10,      // it leaps from `at` with `speed`
  kBurst = 11,     // it goes off at `at`
  kHit = 12,       // `who` shot it
  kBreaks = 13,    // it is destroyed
  kFolds = 14,     // its owner has too many: it folds up and is gone
};
inline const char* const kKindNames[] = {"", "fired", "moves", "stuck", "looks", "looks away", "wakes", "runs", "stops", "crouches", "leaps", "burst", "hit", "breaks", "folds"};  // for the flight recorder
struct Message {
  Kind kind = kFired;
  uint8_t function = 0;
  uint16_t id = 0, age60 = 0;
  Vec at{}, speed{};
  std::string owner, who;
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.function};
  for (const uint16_t v : {m.id, m.age60, m.number}) out.push_back(uint8_t(v >> 8)), out.push_back(uint8_t(v));
  for (const float v : {m.at.x, m.at.y, m.at.z, m.speed.x, m.speed.y, m.speed.z}) netmsg::PutF32(out, v);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.who);
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 2 + 3 * 2 + 6 * 4;
  if (in.size() < kNames + 3 || in[0] < kFired || in[0] > kFolds || in[1] > kHunter) return false;
  m->kind = Kind(in[0]);
  m->function = in[1];
  size_t at = 2;
  for (uint16_t* v : {&m->id, &m->age60, &m->number}) *v = uint16_t(in[at] << 8 | in[at + 1]), at += 2;
  for (float* v : {&m->at.x, &m->at.y, &m->at.z, &m->speed.x, &m->speed.y, &m->speed.z}) {
    *v = netmsg::GetF32(&in[at]);
    if (!std::isfinite(*v)) return false;
    at += 4;
  }
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->who) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;
constexpr uint32_t kSoundsMost = 6;   // lasers heard at once
constexpr int kTellEvery60 = 6;       // ten times a second
constexpr float kSilence60 = 90.0f;   // nothing heard of a Hunter for so long: its owner's PC takes it back

// Shots of the fighters this PC runs, and all explosions, since the last tick: they may hit a spider.
struct Shot {
  Vec from{}, to{};
  std::string by;
};
inline std::vector<Shot> g_shots;
struct Boom {
  Vec at{};
  float radius = 0.0f;
};
inline std::vector<Boom> g_booms;

// ---- How it looks ---------------------------------------------------------------------------------------
constexpr uint32_t kTexGun = 0xF9B, kTexSpider = 0xF9C;  // tools/models/make_argos.py
constexpr uint32_t kColour[2] = {0xFF2A1A, 0x3CFF4A};    // the eye of each function

// Its body and legs, in units: x = to its left, y = up, z = ahead, from the point it stands on.
constexpr int kLegs = 8;
constexpr Vec kSpiderEye{0.0f, 0.6f, 11.4f};  // the middle of its lens, from its body's (argos_spider_model.py EYE)
constexpr float kLensHigh = 3.0f;             // from there to the glass
constexpr float kKneeGap = 1.3f;  // the ball of light at a knee: the metal ends this far from its middle
inline float BodyHigh(float stands) { return 4.0f + 7.0f * stands; }
struct Leg {
  Vec hip, knee, foot;
};
// Leg `i`: 0-3 on the left from front to back, 4-7 on the right. `stands` 0 = flat on the ground, 1 = up;
// `walk` = how far it has walked. While four feet stand still, the other four move ahead through the air.
inline Leg LegAt(int i, float stands, float walk, bool moving) {
  const float side = i < 4 ? 1.0f : -1.0f;
  const int row = i % 4;
  constexpr float kAhead[4] = {10.0f, 3.5f, -3.5f, -10.0f};   // the hips
  constexpr float kReach[4] = {17.0f, 6.0f, -7.0f, -18.0f};   // the feet
  constexpr float kWide[4] = {16.0f, 20.0f, 20.0f, 16.0f};
  constexpr float kStride = 22.0f;                            // units a full round of the legs
  const float body = BodyHigh(stands) - 1.4f;  // the hips are a little below its middle
  Leg leg;
  leg.hip = {side * 4.6f, body, kAhead[row]};
  leg.foot = {side * kWide[row], 0.0f, kReach[row]};
  if (moving) {
    const bool second = (row + (i < 4 ? 0 : 1)) % 2 != 0;
    float t = walk / kStride + (second ? 0.5f : 0.0f);
    t -= std::floor(t);
    // The first half on the ground (it slides back under the body), the second in the air.
    const float swing = t < 0.5f ? 1.0f - 4.0f * t : -1.0f + 4.0f * (t - 0.5f);
    leg.foot.z += swing * kStride * 0.25f;
    if (t >= 0.5f) leg.foot.y = 5.0f * std::sin((t - 0.5f) * 6.2831853f);
  }
  leg.knee = (leg.hip + leg.foot) * 0.5f;
  leg.knee.x += side * 2.0f;
  leg.knee.y = leg.hip.y + 3.0f + 6.0f * stands;
  return leg;
}

struct Lit {  // the light at a gun that has just fired
  std::string owner;
  Vec at{};
  uint8_t function = 0;
  float age60 = 0.0f;
};
constexpr float kLit60 = 9.0f;
inline std::vector<Lit> g_shots_lit;
struct Spark {  // a spider that has just been destroyed or has folded up
  Vec at{};
  uint8_t function = 0;
  bool broken = false;
  float age60 = 0.0f;
};
constexpr float kSpark60 = 24.0f;
inline std::vector<Spark> g_sparks;
constexpr float kKick60 = 14.0f;
inline float g_kick60 = 0.0f;  // after a launch

inline void Reset() {
  g_spiders.clear();
  g_poisons.clear();
  g_shots_lit.clear();
  g_sparks.clear();
  g_shots.clear();
  g_booms.clear();
  g_part60 = 0.0f;
  g_trigger = {};
  g_seen.clear();
  g_inbox.clear();
}

}  // namespace pd::argos
