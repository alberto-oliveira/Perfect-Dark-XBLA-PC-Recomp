// Perfect Dark XBLA PC Recomp - the Beetle, the gun that sends out a flying beetle, custom weapon 0x3E.
//
// The beetle turns when its owner turns their view, and shoots by itself at enemies near it. One is out at a time.
//   - The trigger held: it flies ahead, from where it is and along the arena's axes. A view turned by more than `turn` degrees
//     to a side turns it by a right angle to that side, at the next opening (Heading below, and main.cpp BeetleSteer). So it goes round corners.
//     Let go: it hovers.
//   - The aim button held, while it is out: it goes back along exactly the way it came; at its start it lands on the gun.
//   - 1st function, Hunt: letting go of the trigger leaves it hovering.
//   - 2nd function, Snapback: letting go sends it back along the way it came as a laser, through doors, crates and glass, and
//     hurts every enemy on that way once. The way (pd_cityblock.h Trail) ends where it left, or on the gun if that is near.
//   - Another gun in hand: it comes home by itself, the shortest way and without the laser.
//
// Its supply works like mines: a pickup gives some, another pickup more, and one that is destroyed is gone. No ammo type of
// the game is free, so the count is ours (Supply) and only shown as the gun's clip.
//
// The Mauler's body (its skeleton and how it is held) on the DY357's rules, with a trigger of our own as the PSG's.
//
// The beetle is not an object of the game. Its owner's PC (the host, for simulants) flies it, picks its targets, counts the
// hits it takes and remembers its way; it tells the others where it is ten times a second, and they glide after it.
// The laser's way is sent once, and every PC runs the laser along it. Whoever is hit takes the damage on the PC that runs them.
//
// Header-only, C++17. The game glue is in main.cpp, "The Beetle". Plan: docs/plans/beetle.md.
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

#include "pd_cityblock.h"
#include "pd_net_msg.h"
#include "pd_player.h"
#include "pd_psg.h"
#include "pd_ricochet.h"  // Vec

namespace pd::beetle {

namespace pl = pd::player;
using ricochet::Vec;

constexpr uint8_t kWeapon = 0x3E;    // pd_custom_weapons.h: the Tracer Bug's number (solo only)
constexpr uint8_t kChannel = 23;     // pd_net_msg.h
constexpr uint8_t kMauler = 6;       // the weapon whose body it has
constexpr uint8_t kHunt = 0, kSnapback = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextHunt = 0x4C3C;      // "CamSpy"
constexpr uint16_t kTextSnapback = 0x4C3D;  // "DrugSpy"
inline const char* const kHuntName = "Hunt";
inline const char* const kSnapbackName = "Snapback";

// ---- The rules (the host's, pd_beetle_* in mod_settings.toml; full health = 8) -------------------------------------
struct Rules {
  int speed = 900;            // units a second (a player runs about 480)
  int back_speed = 1100;
  int range = 4000;           // the longest way out
  bool grid = true;           // it turns by right angles; false: it follows the view smoothly
  int turn = 25;              // the view turned this far, degrees, turns it
  float shot = 0.45f;         // one shot's damage
  float rate = 3.0f;          // shots a second
  int accuracy = 75;          // % that hit
  int reach = 600;            // it shoots at enemies this near to it
  int hits = 3;               // shots that destroy it
  float laser = 4.0f;         // the laser's damage
  float warning = 0.3f;       // the laser's line is shown this long before it runs, seconds
  int laser_speed = 5000;
  int laser_reach = 45;       // to the middle of a body beside it
  float wait = 0.8f;          // after one is home or lost, until the next can leave, seconds
  int pickup = 2;             // beetles in a pickup
  int most = 6;               // that one can carry, the one outside included
  bool path = true;           // its owner sees the way home before they call it
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.speed, 1), f(r.back_speed, 1), f(r.range, 1), f(r.grid, 1), f(r.turn, 1), f(r.shot, 100), f(r.rate, 100), f(r.accuracy, 1), f(r.reach, 1), f(r.hits, 1);
  f(r.laser, 100), f(r.warning, 100), f(r.laser_speed, 1), f(r.laser_reach, 1), f(r.wait, 100), f(r.pickup, 1), f(r.most, 1), f(r.path, 1);
}
constexpr uint32_t kBlobKey = 0x42454554;  // "BEET"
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
inline uint32_t g_func_hunt = 0, g_func_snapback = 0;

// ---- The supply ------------------------------------------------------------------------------------------------------
// The ammo definition says type 0 ("no ammo") and "no reserve": the HUD shows only the clip, the game never reloads the
// gun, never takes it for empty (PdHookShredShells), and always lets it be picked up again. The clip is written by our tick.
constexpr uint32_t kAmmoFlags = 0x10, kAmmoFlagNoReserve = 1;
template <typename Alloc>
inline void InstallAmmo(uint8_t* base, uint32_t weapons_table, uint32_t entry, Alloc alloc) {
  psg::InstallAmmo(base, weapons_table, kWeapon, kMauler, 0, 0, alloc);
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4u), ammo = def ? pl::LoadU32(base, def + psg::kDefAmmo) : 0;
  if (ammo) pl::StoreU32(base, ammo + kAmmoFlags, pl::LoadU32(base, ammo + kAmmoFlags) | kAmmoFlagNoReserve);
  if (entry) base[entry + 1] = base[entry + 2] = base[entry + 3] = base[entry + 4] = 0;  // no crates for it
}
struct Supply {
  int count = 0;       // how many this PC's player has, the one outside included
  bool owned = false;  // the gun was theirs a moment ago
  int picked = 0;      // pickups since then (the pickup's hook)
  bool lost = false;   // the last one that was out never came home: the next one climbs out of the grip
  uint8_t other = 1;   // the last other gun in hand: it comes back when the last beetle is gone (1 = bare hands)
};
inline Supply g_supply;
inline std::map<std::string, int> g_bot_counts;  // the same for simulants (the host)

// ---- The trigger and the aim button (this PC's player) -----------------------------------------------------------------
constexpr float kLeast60 = 16.0f;  // a tap sends it out for this long
struct Trigger {
  bool was = false;
  bool blocked = false;  // held since before the gun was ready for it: it has to be let go first
  float wait60 = 0.0f;   // until the next one can leave
  bool forward = false;  // it is held: the beetle flies out
  bool goes = false;     // the orders for the tick: one leaves,
  bool laser = false;    // or it comes home as the laser
};
inline Trigger g_trigger;
// One look at the trigger. `out` = the beetle is outside and listens; `inside` = how many are in the gun.
inline void Press(Trigger& t, bool pressed, uint8_t function, bool out, int inside, bool idle) {
  const bool down = pressed && !t.was, up = !pressed && t.was && !t.blocked;
  t.was = pressed;
  if (!pressed) t.blocked = false;
  t.forward = pressed && !t.blocked;
  if (up && function == kSnapback && (out || t.goes)) t.laser = true;
  if (out || !down || t.blocked || inside <= 0) return;
  if (!idle || t.wait60 > 0.0f) t.was = false;  // not ready yet: a held trigger counts once it is
  else t.goes = true;
}

// The aim button. The game has just worked out whether the player aims (player + 296, at 0x820F34A0). While the beetle is
// out the button is ours, and the game is told that nobody aims. There are two settings for it: hold, where the game's
// answer is the button itself, and toggle, where each press turns the answer round. As we always leave a 0 behind, a 1 is
// then a press.
struct Aim {
  bool out = false;    // the beetle was out at the last look
  bool stale = false;  // pressed since before it left, or before it landed: that press doesn't count
  bool back = false;   // the beetle comes back
};
inline Aim g_aim;
// Returns what the game is told.
inline bool TakeAim(Aim& a, bool aims, bool toggles, bool out) {
  if (out != a.out) {
    a.stale = aims || (!out && a.back && !toggles);
    a.back = false;
    a.out = out;
    if (toggles) a.stale = false;  // (the 0 we leave behind is enough)
    if (out) return false;
  }
  if (!aims) a.stale = false;
  if (!out) return aims && !a.stale;
  if (a.stale) return false;
  a.back = toggles ? a.back != aims : aims;
  return false;
}

// ---- Steering --------------------------------------------------------------------------------------------------------
// Only the direction of the view counts, not the point under the sight: the beetle flies that way from where it is.
//
// On the grid it has six ways to go: four level ones (0 = +z, 1 = +x, 2 = -z, 3 = -x), up and down. Nobody has to look exactly
// along one: a view that turns by more than `turn` degrees off the way takes the next one to that side, and the beetle keeps that
// one until the view is back again, or has come round to the new way and leaves it by as much.
constexpr int kUp = 4, kDown = 5;
inline Vec WayOf(int way) {
  constexpr Vec kWays[6] = {{0, 0, 1}, {1, 0, 0}, {0, 0, -1}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
  return kWays[way];
}
struct Heading {
  int way = -1;            // the way it flies (-1: not known yet)
  int level = 0;           // the level way that the view asks for,
  float least = 0.0f, most = 0.0f;  // and between which angles from it, degrees, the view may be without asking for the next one
  bool steep = false;      // the view asks for up or down
  Vec free{};              // the direction it flies
};
constexpr float kFreeTurn = 200.0f;  // off the grid it turns this fast, degrees a second (as a Guided Salvo)
// The view's angle from its level way, degrees: more = towards the next number.
inline float Off(const Heading& h, Vec dir) { return std::remainder(std::atan2(dir.x, dir.z) * 57.29578f - 90.0f * float(h.level), 360.0f); }
// The next level way to one side (1 or -1).
inline void Side(Heading& h, int side, float turn) {
  constexpr float kBackBy = 10.0f;  // the view has to come back this much further than it went
  h.level = (h.level + side + 4) % 4;
  if (side > 0) h.least = h.most - 90.0f - kBackBy, h.most = turn;
  else h.most = h.least + 90.0f + kBackBy, h.least = -turn;
}
// The way that a view along `dir` asks for.
inline int Ask(Heading& h, Vec dir, float turn) {
  const float pitch = std::asin(std::clamp(dir.y, -1.0f, 1.0f)) * 57.29578f;
  if (h.way < 0) {  // it starts: the nearest way
    h.level = (int(std::lround(std::atan2(dir.x, dir.z) * 57.29578f / 90.0f)) + 4) % 4;
    const float off = Off(h, dir);
    h.least = std::min(off, 0.0f) - turn;
    h.most = std::max(off, 0.0f) + turn;
  }
  for (int i = 0; i < 4; ++i) {
    const float off = Off(h, dir);
    if (off > h.most) Side(h, 1, turn);
    else if (off < h.least) Side(h, -1, turn);
    else break;
  }
  if (std::abs(Off(h, dir)) < turn * 0.6f) h.least = -turn, h.most = turn;
  h.steep = std::abs(pitch) > turn + (h.steep ? 0.0f : 5.0f);
  return !h.steep ? h.level : pitch > 0.0f ? kUp : kDown;
}

// ---- The beetles (every PC has all of them: one a fighter) ------------------------------------------------------------
constexpr float kBody = 16.0f;       // it keeps this far off a wall
constexpr float kTarget = 24.0f;     // a shot this near to its middle hits it
constexpr float kOpening = 300.0f;   // flying past, it turns to a side when this much is free there (less is a niche),
constexpr float kNook = 80.0f;       // when its own way has ended, when this much is,
constexpr float kHalfWide = 24.0f;   // an opening is as wide as this to both sides of the beetle
constexpr float kBetween = 20.0f;    // a view so many degrees off its way lies between two ways
constexpr float kOverFloor = 70.0f;  // it stays this high over the floor
constexpr float kLands = 110.0f;     // that near to its owner's chest it is home
constexpr float kLinked = 300.0f;    // the laser runs on to the gun if that is this near to where the beetle left,
constexpr float kLinkStraight = 120.0f;  // and without a corner if it is this near
constexpr float kNotice60 = 20.0f;   // it looks at a new target for this long before it shoots
constexpr float kSend60 = 6.0f;      // its place is sent this often
constexpr float kSilence60 = 24.0f;  // without news it hangs still after this long
constexpr float kFade60 = 18.0f;     // the laser fades for this long after its run

// What it is told to do, by its owner or by the code that flies a simulant's.
enum Order { kHover, kAhead, kBack };
enum State : uint8_t {
  kFlies = 0,   // it is flown, or hovers
  kReturns = 1, // it comes home by itself
  kLaser = 2,   // it is the laser: first the warning line, then the run
};
struct Beetle {
  std::string owner;
  uint8_t id = 0;  // counts its owner's beetles: a late message about an older one is ignored
  State state = kFlies;
  Vec at{}, speed{};       // units, and units a second
  Vec faces{0, 0, 1};
  std::string target;      // whom it shoots at
  Vec shown{};             // it is drawn this far beside its place: it glides, and leaves the gun, not the eye
  float age60 = 0.0f, state60 = 0.0f, heard60 = 0.0f;
  uint16_t heard = 0;      // the number of the last message about where it is
  int hits = 0;
  float hurt60 = 100.0f, shot60 = 100.0f;  // since it was hit; since it shot
  // The laser.
  std::vector<Vec> path;
  float length = 0.0f, run = 0.0f, was_run = 0.0f;  // how long the path is, and how far the beam has come
  // Only on the PC that flies it:
  cityblock::Trail trail;        // the way it came
  Heading heading;
  float pace = 0.0f;             // how fast it flies
  bool stopped = false;          // something is in its way
  std::set<std::string> cut;     // whom the laser has hit
  float seen60 = 0.0f, next60 = 0.0f, send60 = 0.0f;
  std::vector<Vec> route;        // the way it takes by itself: home, or a simulant's to its target
  float route_far = 0.0f;        // how far along it it is
  float route60 = 0.0f;          // since it was worked out
};
inline std::map<std::string, Beetle> g_beetles;  // by owner
inline Beetle* Find(const std::string& owner) {
  const auto it = g_beetles.find(owner);
  return it == g_beetles.end() ? nullptr : &it->second;
}
inline void Enter(Beetle& b, State state) {
  b.state = state;
  b.state60 = 0.0f;
  b.route.clear();
}

// How far the laser has come after `state60`, up to its end.
inline float Run(const Beetle& b) {
  return std::clamp((b.state60 - g_rules.warning * 60.0f) * float(g_rules.laser_speed) / 60.0f, 0.0f, b.length);
}

// ---- Simulants (the host runs them) ------------------------------------------------------------------------------------
struct Bot {
  std::string target;     // whom its beetle is after
  float laser60 = 0.0f;   // until it calls it home
  float wait60 = 0.0f;    // until it sends another
};
inline std::map<std::string, Bot> g_bots;

// ---- The messages --------------------------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kLeaves = 1,  // `owner`'s beetle leaves the gun at `at`, with `speed`
  kMoves = 2,   // it is there, flies with `speed`, and is in state `value`
  kShoots = 3,  // from `at` at `who`; `value`: 0 = it hits, else a miss to a side picked by it
  kHurt = 4,    // `who` shot it
  kBreaks = 5,  // it is destroyed
  kHome = 6,    // it is back in the gun
  kLost = 7,    // it is gone without a sound: its owner died, or lost the gun
  kCalled = 8,  // it goes home as the laser, along `points`
  kCuts = 9,    // the laser hits `who`; `at` = where it came from
};
constexpr size_t kPointsMost = 18;  // (netmsg::kMaxData)
struct Message {
  Kind kind = kLeaves;
  uint8_t id = 0, value = 0;
  Vec at{}, speed{};
  std::vector<Vec> points;
  std::string owner, who;
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.id, m.value, uint8_t(m.points.size()), uint8_t(m.number >> 8), uint8_t(m.number)};
  for (const float v : {m.at.x, m.at.y, m.at.z, m.speed.x, m.speed.y, m.speed.z}) netmsg::PutF32(out, v);
  for (const Vec& p : m.points) {  // whole units, two bytes each: a way has many corners
    for (const float v : {p.x, p.y, p.z}) {
      const int u = std::clamp(int(std::lround(v)), -32767, 32767);
      out.push_back(uint8_t(u >> 8));
      out.push_back(uint8_t(u));
    }
  }
  for (const std::string* s : {&m.owner, &m.who, &m.from}) netmsg::PutName(out, *s);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kVectors = 6, kPoints = kVectors + 6 * 4;
  if (in.size() < kPoints || in[0] < kLeaves || in[0] > kCuts || in[3] > kPointsMost) return false;
  size_t at = kPoints + size_t(in[3]) * 6;
  if (in.size() < at + 3) return false;
  m->kind = Kind(in[0]);
  m->id = in[1], m->value = in[2];
  m->number = uint16_t(in[4] << 8 | in[5]);
  const uint8_t* p = &in[kVectors];
  for (float* v : {&m->at.x, &m->at.y, &m->at.z, &m->speed.x, &m->speed.y, &m->speed.z}) {
    *v = netmsg::GetF32(p);
    if (!std::isfinite(*v)) return false;
    p += 4;
  }
  m->points.clear();
  for (size_t k = 0; k < in[3]; ++k) {
    float v[3];
    for (float& f : v) f = float(int16_t(p[0] << 8 | p[1])), p += 2;
    m->points.push_back({v[0], v[1], v[2]});
  }
  if ((m->kind == kCalled && m->points.size() < 2) || (m->kind == kMoves && m->value > kReturns)) return false;
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->who) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline uint8_t g_next_id = 1;
inline std::set<std::pair<std::string, uint16_t>> g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;

// Shots of fighters this PC runs, and explosions, since the last tick: did they hit a beetle?
struct Shot {
  Vec from{}, to{};
  std::string by;
};
struct Boom {
  Vec at{};
  float radius = 0.0f;
};
inline std::vector<Shot> g_shots;
inline std::vector<Boom> g_booms;

// ---- How it looks and sounds ----------------------------------------------------------------------------------------------
constexpr uint32_t kColour = 0xA64BFF, kPale = 0xE8CCFF;  // violet, with more red in it than the PSG's
constexpr uint16_t kSoundLeave = 0x005B;    // cloak on
constexpr uint16_t kSoundHome = 0x80A6;     // a knife's click
constexpr uint16_t kSoundBreak = 0x8079;    // a knife on metal
constexpr uint16_t kSoundWarn = 0x0064;     // a shield being hit: all along the way when it is called, so whoever stands there hears it
constexpr uint16_t kSoundLaser = 0x808C;    // the CamSpy being hit: at every corner as the laser comes past
constexpr uint32_t kSoundsMost = 8;
struct Streak {  // a shot in the air
  Vec from{}, to{};
  float along = 0.0f;
};
constexpr float kStreakSpeed = 6000.0f, kStreakLength = 90.0f;
inline std::vector<Streak> g_streaks;
struct Spark {
  Vec at{};
  float size = 20.0f, age60 = 0.0f;
};
constexpr float kSpark60 = 16.0f;
inline std::vector<Spark> g_sparks;

// The mesh (pd_beetle_mesh.h, tools/models/blender/beetle_model.py, whose numbers these are): x = its left, y = up, z = ahead,
// about its middle. In the air it is drawn kWorldSize times as big as on the gun.
constexpr uint32_t kTexGun = 0xF9F, kTexBeetle = 0xFA0;  // tools/models/make_beetle.py
constexpr float kWorldSize = 1.8f;
constexpr float kDrawRadius = 20.0f;       // it fits into this, in the mesh's units
constexpr Vec kHinge{1.0f, 1.9f, 2.2f};    // where the left wing case turns; the right one: x the other way
// A direction of a wing case that is open by `share`, 0 to 1: it swings out and up.
inline Vec CaseTurn(Vec v, float side, float share) {
  const float up = 38.0f / 57.29578f * share, out = -side * 62.0f / 57.29578f * share;
  v = {v.x, v.y * std::cos(up) - v.z * std::sin(up), v.y * std::sin(up) + v.z * std::cos(up)};
  return {v.x * std::cos(out) + v.z * std::sin(out), v.y, v.z * std::cos(out) - v.x * std::sin(out)};
}

struct Landing {  // back in reach of its owner's gun: it glides the rest of the way
  std::string owner;
  Vec from{}, faces{};
  float age60 = 0.0f;
};
constexpr float kGlide60 = 9.0f;
inline std::vector<Landing> g_landings;

// The gun in the hands (first person). Its mesh is all on the Mauler's body joint, but for the beetle, which has the joints
// of the Mauler's magazines: the game code poses them every frame.
constexpr uint32_t kBodyJoint = 33, kBeetleJoint = 37, kLeftCaseJoint = 34, kRightCaseJoint = 38;
constexpr Vec kBodyRest{0.0f, 1.1f, -1.7f}, kBeetleRest{0.0f, -1.7f, 12.0f};  // where the joints rest in the mesh
constexpr Vec kLeftCaseRest{0.0f, 9.8f, -0.7f}, kRightCaseRest{10.0f, -6.2f, 10.8f};
constexpr Vec kSeat{0.0f, 5.0f, 9.6f};     // the beetle's middle on the gun,
constexpr float kSeatRise = 7.0f;          // with its head up by so many degrees
constexpr Vec kFront{0.0f, 6.9f, 23.0f};   // between the tips of the claws
constexpr float kKick60 = 9.0f, kSettle60 = 26.0f, kClimb60 = 42.0f;
struct GunLook {
  bool known = false;       // posed this frame
  Vec perch{}, front{};     // the beetle's middle on the gun, and the point between the tips of its claws, in the world
  bool sits = false;        // one is on it
  float kick60 = 0.0f;      // since one left (counts down)
  float knock = 0.0f;       // the jolt of one that lands
  float sits60 = 1000.0f;   // since this one took its place,
  bool climbs = false;      // coming up out of the grip, not landing
  float open = 0.0f;        // its wing cases, 0 to 1
};
inline GunLook g_look;

struct Fade {  // a laser that has arrived
  std::vector<Vec> points;
  float age60 = 0.0f;
};
inline std::vector<Fade> g_fades;

// The way home as this PC's player sees it before they call it.
struct Preview {
  std::vector<Vec> points;
};
inline Preview g_preview;

inline void Reset() {
  g_supply = {};
  g_bot_counts.clear();
  g_trigger = {};
  g_aim = {};
  g_beetles.clear();
  g_bots.clear();
  g_seen.clear();
  g_inbox.clear();
  g_shots.clear();
  g_booms.clear();
  g_streaks.clear();
  g_sparks.clear();
  g_fades.clear();
  g_landings.clear();
  g_look = {};
  g_preview = {};
}

}  // namespace pd::beetle
