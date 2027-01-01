// Perfect Dark XBLA PC Recomp - the Hunter, the gun that sends out a flying beetle, custom weapon 0x3E ("Beetle" in
// the code, its working name).
//
// The beetle is flown with the view, and shoots by itself at enemies near it. One is out at a time.
//   - The trigger held: it flies as a missile of the Guided Salvo does (pd_scorpion.h): always ahead, turning towards the point
//     under the sight. But that point is never nearer than the beetle itself (Goal below), so a wall in front of it doesn't
//     pull it back: it slides along walls and goes round corners, and stays on its owner's line of sight.
//     Let go: it hovers.
//   - The aim button held, while it is out: it goes back along exactly the way it came; at its start it lands on the gun.
//   - 1st function, Prowl ("Hunt" in the code): letting go of the trigger leaves it hovering, and it goes on shooting by itself.
//   - 2nd function, Beetle Eyes: with the trigger let go, its owner's view is in the beetle (View below). They look around
//     with it, the trigger shoots lasers from its eyes, and their body stands where it was. The aim button sends it home, and Prowl gives
//     the view back and leaves it hovering. The view can't go in again at once (g_eyes_rest60).
//   - Another gun in hand: it comes home by itself, the shortest way.
//
// Its supply works like mines: a pickup gives some, another pickup more, and one that is destroyed is gone. No ammo type of
// the game is free, so the count is ours (Supply) and only shown as the gun's clip.
//
// The Mauler's body (its skeleton and how it is held) on the DY357's rules, with a trigger of our own as the PSG's.
//
// The beetle is not an object of the game. Its owner's PC (the host, for simulants) flies it, picks its targets, counts the
// hits it takes and remembers its way; it tells the others where it is ten times a second, and they glide after it.
// Whoever is hit takes the damage on the PC that runs them.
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
constexpr uint8_t kHunt = 0, kEyes = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextHunt = 0x4C3C;      // "CamSpy"
constexpr uint16_t kTextEyes = 0x4C3D;      // "DrugSpy"
inline const char* const kHuntName = "Prowl";
inline const char* const kEyesName = "Beetle Eyes";

// ---- The rules (the host's, pd_beetle_* in mod_settings.toml; full health = 8) -------------------------------------
struct Rules {
  int speed = 900;            // units a second (a player runs about 480)
  int back_speed = 1100;
  int range = 4000;           // the farthest from its owner
  int turn = 200;             // how fast it turns, degrees a second (as a missile of the Guided Salvo)
  float shot = 0.45f;         // one shot's damage
  float rate = 1.5f;          // shots a second
  int accuracy = 75;          // % that hit
  int reach = 600;            // it shoots at enemies this near to it
  int hits = 3;               // shots that destroy it
  float laser = 1.0f;         // the damage of a laser that its owner shoots, looking through it
  float laser_rate = 2.0f;    // those lasers a second
  float eyes_rest = 3.0f;     // after they have looked through one, until they can again, seconds
  bool back_shoots = false;   // it shoots by itself on its way back too
  float wait = 0.8f;          // after one is home or lost, until the next can leave, seconds
  int pickup = 2;             // beetles in a pickup
  int most = 6;               // that one can carry, the one outside included
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.speed, 1), f(r.back_speed, 1), f(r.range, 1), f(r.turn, 1), f(r.shot, 100), f(r.rate, 100), f(r.accuracy, 1), f(r.reach, 1), f(r.hits, 1);
  f(r.laser, 100), f(r.laser_rate, 100), f(r.eyes_rest, 100), f(r.back_shoots, 1), f(r.wait, 100), f(r.pickup, 1), f(r.most, 1);
}
constexpr uint32_t kBlobKey = 0x42454554;  // "BEET"
constexpr uint8_t kBlobVersion = 6;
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
inline uint32_t g_func_hunt = 0, g_func_eyes = 0;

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
  bool forward = false;  // it is held: the beetle flies out, or shoots
  bool goes = false;     // the order for the tick: one leaves
};
inline Trigger g_trigger;
// One look at the trigger. `out` = the beetle is outside and listens; `inside` = how many are in the gun.
inline void Press(Trigger& t, bool pressed, bool out, int inside, bool idle) {
  const bool down = pressed && !t.was;
  t.was = pressed;
  if (!pressed) t.blocked = false;
  t.forward = pressed && !t.blocked;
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
constexpr float kLead = 400.0f;       // it is led this far ahead of it along the line of sight
constexpr float kTouchTurns = 4.0f;   // along a wall it turns this many times as fast: there it has no arc to fly
// The direction it wants to fly in. `surface`: how far off the point under the sight is.
inline Vec Wanted(Vec at, Vec eye, Vec dir, float surface, float range) {
  const Vec out = at - eye;
  const float far_off = ricochet::Length(out);
  Vec want = eye + dir * std::min(std::max(surface, far_off + kLead), range) - at;
  // However far the view turns, it doesn't come nearer: it flies round its owner instead. (For that there is the aim button.)
  if (far_off > 1.0f) want = want - out * (std::min(0.0f, ricochet::Dot(want, out)) / (far_off * far_off));
  const float length = ricochet::Length(want);
  return length > 20.0f ? want * (1.0f / length) : Vec{};
}
// `from`, turned towards `to` by `most` radians at most (both of length 1).
inline Vec Turned(Vec from, Vec to, float most) {
  const float angle = std::acos(std::clamp(ricochet::Dot(from, to), -1.0f, 1.0f));
  if (angle <= most) return to;
  Vec across = to - from * ricochet::Dot(to, from);
  float length = ricochet::Length(across);
  if (length < 0.001f) across = {from.z, 0.0f, -from.x}, length = std::max(0.001f, ricochet::Length(across));  // right behind it: to the side
  return from * std::cos(most) + across * (std::sin(most) / length);
}

// ---- The beetles (every PC has all of them: one a fighter) ------------------------------------------------------------
constexpr float kBody = 16.0f;       // it keeps this far off a wall
constexpr float kTarget = 24.0f;     // a shot this near to its middle hits it
constexpr float kOverFloor = 70.0f;  // it stays this high over the floor
constexpr float kLands = 110.0f;     // that near to its owner's chest it is home
constexpr float kNotice60 = 20.0f;   // it looks at a new target for this long before it shoots
constexpr float kSend60 = 6.0f;      // its place is sent this often
constexpr float kSilence60 = 24.0f;  // without news it hangs still after this long

// What it is told to do, by its owner or by the code that flies a simulant's.
enum Order { kHover, kAhead, kBack };
enum State : uint8_t {
  kFlies = 0,   // it is flown, or hovers
  kReturns = 1, // it comes home by itself
  kWatches = 2, // it hovers, and its owner looks through its eyes
};
struct Beetle {
  std::string owner;
  uint8_t id = 0;  // counts its owner's beetles: a late message about an older one is ignored
  State state = kFlies;
  Vec at{}, speed{};       // units, and units a second
  Vec faces{0, 0, 1};
  Vec looks{0, 0, 1};      // kWatches: where its owner looks
  std::string target;      // whom it shoots at
  Vec shown{};             // it is drawn this far beside its place: it glides, and leaves the gun, not the eye
  float age60 = 0.0f, state60 = 0.0f, heard60 = 0.0f;
  uint16_t heard = 0;      // the number of the last message about where it is
  int hits = 0;
  float hurt60 = 100.0f, shot60 = 100.0f;  // since it was hit; since it shot
  float flare60[2] = {100.0f, 100.0f};     // since its left and its right eye shot
  int eye = 0;                             // Hunt: which one is next
  // Only on the PC that flies it:
  cityblock::Trail trail;        // the way it came
  Vec heading{};                 // the direction it flies in (none: it hovered)
  float pace = 0.0f;             // how fast it flies
  bool stopped = false;          // something is in its way,
  bool touches = false;          // or beside it
  Vec outwards{};                // round something on a wall it flies this way first,
  float round = 0.0f;            // for this far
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

// ---- Simulants (the host runs them) ------------------------------------------------------------------------------------
struct Bot {
  std::string target;     // whom its beetle is after
  float home60 = 0.0f;    // until it calls it home
  float wait60 = 0.0f;    // until it sends another
};
inline std::map<std::string, Bot> g_bots;

// ---- The messages --------------------------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kLeaves = 1,  // `owner`'s beetle leaves the gun at `at`, with `speed`
  kMoves = 2,   // it is there, flies with `speed`, and is in state `value` (kWatches: `speed` = where it looks)
  kShoots = 3,  // from `at` at `who`; `value`: 0 = it hits, else a miss to a side picked by it
  kHurt = 4,    // `who` shot it
  kBreaks = 5,  // it is destroyed
  kHome = 6,    // it is back in the gun
  kLost = 7,    // it is gone without a sound: its owner died, or lost the gun
  kLasers = 8,  // its owner shoots its lasers, from between its eyes (`at`) to `speed`; it hits `who` (empty: nobody)
};
struct Message {
  Kind kind = kLeaves;
  uint8_t id = 0, value = 0;
  Vec at{}, speed{};
  std::string owner, who;
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, m.id, m.value, uint8_t(m.number >> 8), uint8_t(m.number)};
  for (const float v : {m.at.x, m.at.y, m.at.z, m.speed.x, m.speed.y, m.speed.z}) netmsg::PutF32(out, v);
  for (const std::string* s : {&m.owner, &m.who, &m.from}) netmsg::PutName(out, *s);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kVectors = 5;
  size_t at = kVectors + 6 * 4;
  if (in.size() < at + 3 || in[0] < kLeaves || in[0] > kLasers) return false;
  m->kind = Kind(in[0]);
  m->id = in[1], m->value = in[2];
  m->number = uint16_t(in[3] << 8 | in[4]);
  const uint8_t* p = &in[kVectors];
  for (float* v : {&m->at.x, &m->at.y, &m->at.z, &m->speed.x, &m->speed.y, &m->speed.z}) {
    *v = netmsg::GetF32(p);
    if (!std::isfinite(*v)) return false;
    p += 4;
  }
  if (m->kind == kMoves && m->value > kWatches) return false;
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->who) && netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_message = 1;
inline uint8_t g_next_id = 1;
inline netmsg::Seen g_seen;  // the messages already used here
inline std::vector<Message> g_inbox;
// Beetles whose end was told before their start, by owner: with lag, messages can change places. The late "leaves" is ignored.
struct Ended {
  uint8_t id = 0;
  float age60 = 0.0f;
};
constexpr float kLate60 = 600.0f;  // no message is later than this
inline std::map<std::string, Ended> g_ended;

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
constexpr uint32_t kEyeColour = 0xFF4FD0;                 // its eyes: an orchid, nearer to pink
constexpr uint16_t kSoundLeave = 0x005B;    // cloak on
constexpr uint16_t kSoundHome = 0x80A6;     // a knife's click
constexpr uint16_t kSoundBreak = 0x8079;    // a knife on metal
constexpr uint16_t kSoundSee = 0x0064;      // a shield being hit: its owner looks through it, or no longer
constexpr uint32_t kSoundsMost = 8;
struct Streak {  // a shot in the air
  Vec from{}, to{};
  float along = 0.0f;
};
constexpr float kStreakSpeed = 6000.0f, kStreakLength = 90.0f;
inline std::vector<Streak> g_streaks;
constexpr float kBeam60 = 11.0f;
struct Beam {  // the two lasers of a shot through its eyes: they stand for a moment, from both eyes to where they meet
  std::string owner;  // whose beetle: they stay at its eyes while it moves
  Vec from[2], to{};
  float age60 = 0.0f;
};
inline std::vector<Beam> g_beams;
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
constexpr Vec kEye{2.2f, 0.95f, 5.6f};     // its left eye; the right one: x the other way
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

// ---- Through its eyes (this PC's player) -----------------------------------------------------------------------------------
// The game puts the camera at the player's eyes once a frame; the hook there (0x821005E0) puts it at the beetle instead. The
// player still turns the view as ever, but their walk's input is empty, their gun isn't drawn, and their own body is.
// Afterwards they look where they looked before.
struct View {
  bool on = false;
  float theta = 0.0f, verta = 0.0f;  // where they looked before
  float next60 = 0.0f;               // until the next laser
};
inline View g_view;
constexpr uint32_t kPlayerVisionMode = 16;      // u16: 2 = the Slayer's picture; 3 = one frame of static, then 0
constexpr uint16_t kVisionStatic = 3;
constexpr uint32_t kBandA = 0xCFA0FFFF, kBandB = 0xF2E6FFFF;  // the picture's lines, RGBA: violet, pale violet
inline float g_eyes_rest60 = 0.0f;              // until the view can go in again,
inline bool g_eyes_waits = false;               // and a beetle hovers there and waits for that
// Its head is drawn before the camera, as a gun would be: seen from just behind it, over it, in the mesh's units.
constexpr float kHeadFrom = 4.2f;               // what of the mesh lies ahead of this is the head, with the eyes and the jaws
constexpr Vec kHeadSeen{0.0f, 2.6f, 1.4f};      // where the camera is in the mesh
constexpr float kHeadBack[2] = {0.2406f, 0.1178f};  // a dark spot of the texture
constexpr float kHeadSize = 1.3f;               // so big that the tips of the jaws are still nearer than any wall (kBody)
constexpr float kHeadKick60 = 10.0f;            // it jolts back for this long after a shot
constexpr float kSightAhead = 14.0f;            // its sight is drawn so far before the camera: nearer than any wall (kBody)
inline bool g_view_drawing = false;             // the picture being drawn is this one

inline void Reset() {
  g_supply = {};
  g_bot_counts.clear();
  g_trigger = {};
  g_aim = {};
  g_beetles.clear();
  g_bots.clear();
  g_seen.clear();
  g_ended.clear();
  g_inbox.clear();
  g_shots.clear();
  g_booms.clear();
  g_streaks.clear();
  g_beams.clear();
  g_sparks.clear();
  g_landings.clear();
  g_look = {};
  g_view = {};
  g_eyes_rest60 = 0.0f;
  g_eyes_waits = false;
}

}  // namespace pd::beetle
