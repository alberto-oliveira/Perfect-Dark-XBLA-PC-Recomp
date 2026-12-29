// Perfect Dark XBLA PC Recomp - the Toxious N5, the gas weapon, custom weapon 0x39.
//
//   - 1st function, the gas mine: it flies in an arc, sticks to the first surface it hits (floor, wall,
//     ceiling), and a moment later fills the place with green gas. Nobody sees through the gas: no name
//     tags, no reaction of the crosshair, and simulants lose their target. It poisons its owner and their
//     enemies, except whoever has a Toxious in their hands (that isn't written anywhere in the game).
//   - 2nd function, the igniter: a flare that hurts little. Gas that it touches goes up in green fire, and the
//     place then burns on for some seconds. The fire hurts everybody in it but its owner's teammates (the owner
//     too). By default explosions light the gas as well; a setting adds every other shot.
//
// The SuperDragon's body (its skeleton, animations and BOTH its supplies and reloads) on the DY357's rules:
// the mines take the grenade launcher's ammo slot and reload, the igniter the rifle's magazine. The mine's
// trigger is ours, as the Pulsar's is (pd_pulsar.h); the igniter is an ordinary shot of the game.
//
// Neither the mine nor the cloud is a game object. Every PC keeps its own copy (g_mines) and moves it by the
// same rules, in fixed steps of 1/60 s. The PC that runs the mine's owner decides what matters: where it
// sticks and when it burns. Each PC hurts only the fighters it runs itself.
//
// A cloud is a list of puffs, round balls of gas. Everything asks those same puffs: the drawing, who is
// poisoned, who is hidden, what a shot lights. So what a player sees is what counts.
//
// Header-only, C++17. The game glue is in main.cpp, "The gas weapon".
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "pd_net_msg.h"
#include "pd_player.h"
#include "pd_psg.h"
#include "pd_ricochet.h"  // Vec, Reflect

namespace pd::gas {

namespace pl = pd::player;
using ricochet::Vec;

constexpr uint8_t kWeapon = 0x39;     // pd_custom_weapons.h: the Door Decoder's number (solo only)
constexpr uint8_t kChannel = 18;      // pd_net_msg.h
constexpr uint8_t kSuperDragon = 18;  // the weapon whose body and reloads it has
constexpr uint32_t kAmmoType = 0x17;  // the mines': no weapon of the game uses it
constexpr uint32_t kPistolAmmo = 1;   // the igniter's: the Falcon 2's rounds
constexpr uint8_t kMine = 0, kIgniter = 1;  // its functions

// Texts of solo-only items, replaced at startup (the weapon's name is in pd_custom_weapons.h).
constexpr uint16_t kTextMine = 0x4CBF;     // the Night Vision's description
constexpr uint16_t kTextIgniter = 0x4CBC;  // the Disruptor's description
constexpr uint16_t kTextMines = 0x4C93;    // "Magazine Extension"
inline const char* const kMineName = "Gas Mine";
inline const char* const kIgniterName = "Igniter";
inline const char* const kMinesName = "Gas Mines";

// ---- The rules (the host's, pd_gas_* in mod_settings.toml) -------------------------------------
enum Lights { kAnyShot = 0, kOwnAndBlasts = 1, kOwnOnly = 2 };  // what sets the gas on fire
struct Rules {
  int radius = 350;          // how far the gas goes from its mine, units
  float opens = 0.5f;        // the mine opens this long after it stuck, seconds
  float grows = 1.5f;        // and the gas has its full size this long after that
  float lasts = 12.0f;       // it stays this long at its full size
  float thins = 1.0f;        // and is gone this long after that
  float poison = 1.0f;       // damage a second inside (full health = 8)
  int near_to = 150;         // gas hides nobody who is this near, units
  int lights = kOwnAndBlasts;  // Lights
  float fire = 4.0f;         // the damage of the fire's burst in the middle of the cloud
  float fire_edge = 2.0f;    // and at its edge
  float burns = 2.5f;        // the place burns on this long after the burst, seconds
  float burn = 3.0f;         // and hurts this much a second
  int most = 1;              // clouds one player has out; one more and the oldest thins out
  float shot = 0.5f;         // the igniter's own damage
  int speed = 1400;          // how fast a mine is thrown, units a second
  float wait = 0.8f;         // between two mines, seconds
  int clip = 2;
  int carry_most = 6;        // mines a player can carry, the clip's included
  int pickup_mines = 2;
  int rounds = 8;            // the igniter's magazine
};

// Every value in turn, with how many parts of one the message keeps (as pd_psg.h EachValue).
template <typename R, typename F>
inline void EachValue(R& r, F f) {
  f(r.radius, 1), f(r.opens, 100), f(r.grows, 100), f(r.lasts, 100), f(r.thins, 100), f(r.poison, 100), f(r.near_to, 1);
  f(r.lights, 1), f(r.fire, 100), f(r.fire_edge, 100), f(r.burns, 100), f(r.burn, 100), f(r.most, 1), f(r.shot, 100), f(r.speed, 1), f(r.wait, 100);
  f(r.clip, 1), f(r.carry_most, 1), f(r.pickup_mines, 1), f(r.rounds, 1);
}
constexpr uint32_t kBlobKey = 0x4741534D;  // "GASM"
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

// ---- The weapon's functions and ammo -------------------------------------------------------------
constexpr uint32_t kDefPrimary = 0x14, kDefSecondary = 0x18;  // weapondef functions[]
constexpr uint32_t kDefAmmo = 0x1C, kDefAmmo2 = 0x20;         // weapondef ammos[]
constexpr uint32_t kDefToSecond = 0x0C, kDefToFirst = 0x10;   // the scripts played as the function changes
constexpr uint32_t kDefFlags = 0x4C;
constexpr uint32_t kFuncSize = 0x70, kAmmoDefSize = 0x14;
constexpr uint32_t kFuncName = 0x04;       // u16 text id
constexpr uint32_t kFuncAmmoIndex = 0x07;  // s8: which of the weapon's two ammos it uses
constexpr uint32_t kFuncFire = 0x0C;       // its fire animation's script
constexpr uint32_t kFuncDamage = 0x1C;     // f32
constexpr uint32_t kAmmoClip = 0x08;       // s16
constexpr uint32_t kHandMines = 544, kHandRounds = 548;  // hand: s32 loaded rounds of each ammo
constexpr uint32_t kFuncSound = 0x3A;      // u16: its shot's sound
constexpr uint32_t kFalcon = 2;
inline uint32_t g_func_mine = 0, g_func_igniter = 0, g_ammo_rounds = 0;

// The first function is only a name for the game (a player's trigger never reaches it). The second is the
// Falcon 2's shot with the SuperDragon's movement. `entry` = the weapon's row in the multiplayer table.
template <typename Alloc>
inline void Install(uint8_t* base, uint32_t weapons_table, uint32_t entry, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t dragon = pl::LoadU32(base, weapons_table + kSuperDragon * 4);
  const uint32_t falcon = pl::LoadU32(base, weapons_table + kFalcon * 4);
  if (!def || !dragon || !falcon) return;
  const uint32_t shot = pl::LoadU32(base, falcon + kDefPrimary), burst = pl::LoadU32(base, dragon + kDefPrimary);
  const uint32_t grenade = pl::LoadU32(base, dragon + kDefSecondary);
  pl::StoreU32(base, def + kDefFlags, pl::LoadU32(base, dragon + kDefFlags));  // held in both hands, never a pair
  const auto copy = [&](uint32_t slot, uint16_t text, uint8_t ammo, uint32_t moves_like, float damage) {
    const uint32_t func = alloc(kFuncSize);
    if (!func) return func;
    std::memcpy(base + func, base + shot, kFuncSize);
    pl::StoreS16(base, func + kFuncName, int16_t(text));
    base[func + kFuncAmmoIndex] = ammo;
    pl::StoreU32(base, func + kFuncFire, pl::LoadU32(base, moves_like + kFuncFire));
    pl::StoreF32(base, func + kFuncDamage, damage);
    pl::StoreU32(base, def + slot, func);
    return func;
  };
  g_func_mine = copy(kDefPrimary, kTextMine, 0, grenade, 0.0f);
  g_func_igniter = copy(kDefSecondary, kTextIgniter, 1, burst, g_rules.shot);
  if (g_func_igniter) pl::StoreS16(base, g_func_igniter + kFuncSound, 0);  // the flare has a sound of ours (kSoundFlare)
  // The SuperDragon's first function is the rifle, ours the launcher: its two change scripts swap places.
  pl::StoreU32(base, def + kDefToSecond, pl::LoadU32(base, dragon + kDefToFirst));
  pl::StoreU32(base, def + kDefToFirst, pl::LoadU32(base, dragon + kDefToSecond));
  // So do its two ammos, each with its own reload, under types of ours.
  const auto ammo = [&](uint32_t slot, uint32_t from, uint32_t type) {
    const uint32_t out = alloc(kAmmoDefSize);
    if (!out) return out;
    std::memcpy(base + out, base + pl::LoadU32(base, dragon + from), kAmmoDefSize);
    pl::StoreU32(base, out, type);
    pl::StoreU32(base, def + slot, out);
    return out;
  };
  ammo(kDefAmmo, kDefAmmo2, kAmmoType);
  g_ammo_rounds = ammo(kDefAmmo2, kDefAmmo, kPistolAmmo);
  if (!entry) return;
  base[entry + 1] = uint8_t(kAmmoType);
  base[entry + 2] = pd::weapons::kCrateAsPickup;
  base[entry + 3] = uint8_t(kPistolAmmo);  // its crates hold rounds too (pd_weapons.h SetCrateAmmo)
  base[entry + 4] = 24;
  base[entry + 5] |= 0x80;
}

// At least a clip beside the clip's: every mine goes through the spares (pd_pulsar.h SpareMost).
inline int SpareMost() { return std::max(g_rules.clip, g_rules.carry_most - g_rules.clip); }
inline void ApplyEachFrame(uint8_t* base) {
  pl::StoreU32(base, psg::kAmmoTypes + kAmmoType * psg::kAmmoTypeSize, uint32_t(SpareMost()));
  if (g_func_igniter) pl::StoreF32(base, g_func_igniter + kFuncDamage, g_rules.shot);
  if (g_ammo_rounds) pl::StoreS16(base, g_ammo_rounds + kAmmoClip, int16_t(g_rules.rounds));
}

// A burning cloud's fire is one of the game's explosions, for its look, sound and shaking; it hurts nobody (the fire's
// damage is ours). It is a row of its own in the game's table (as pd_pulsar.h InstallBlast), so nothing else changes.
//
// It lasts as on the N64: until its duration is over the game puts a new ball of fire wherever an old one has died, up
// to 40 at a time. The XBLA version cut every row's duration to a quarter (upstream v0.9.2 puts them all back). Ours is
// as long as the place burns. The game would scatter the balls in a box round the middle; main.cpp PdGasShapeFire
// moves each into the burning gas.
constexpr uint32_t kBlastRow = 10, kLikeRow = 21;  // 21: the SuperDragon grenade's
constexpr uint32_t kBlastTable = 0x825CBC70, kBlastRowSize = 44;
constexpr uint32_t kRowWide = 0x00, kRowTall = 0x04, kRowWider = 0x08, kRowTaller = 0x0C;  // f32: the box, and its growth each 1/60 s
constexpr uint32_t kRowBall = 0x10, kRowDamageRadius = 0x18, kRowDamage = 0x28;            // f32: a ball's size
constexpr uint32_t kRowDuration = 0x1C;                                                    // s16, in 1/60 s
constexpr uint32_t kRowRate = 0x1E;  // s16: a frame brings 1 + rate * (age / duration) new balls, from the 8th on
constexpr float kShortest60 = 45.0f;     // the SuperDragon grenade's on the N64
constexpr float kBallPart = 0.30f;       // a ball's size, as a part of the cloud's radius
inline void InstallBlast(uint8_t* base) {  // each frame: it follows the rules
  const uint32_t own = kBlastTable + kBlastRow * kBlastRowSize;
  const float radius = float(g_rules.radius);
  std::copy_n(base + kBlastTable + kLikeRow * kBlastRowSize, kBlastRowSize, base + own);
  pl::StoreF32(base, own + kRowWide, radius * 0.7f);  // the rooms in this box are the ones it is drawn in
  pl::StoreF32(base, own + kRowTall, radius * 0.4f);
  pl::StoreF32(base, own + kRowWider, 0.0f);
  pl::StoreF32(base, own + kRowTaller, 0.0f);
  pl::StoreF32(base, own + kRowBall, radius * kBallPart);
  const float lasts60 = std::max(kShortest60, g_rules.burns * 60.0f);
  pl::StoreS16(base, own + kRowDuration, int16_t(lasts60));
  pl::StoreS16(base, own + kRowRate, int16_t(lasts60 / 4.0f));  // 3 a frame at first
  pl::StoreF32(base, own + kRowDamageRadius, 0.0f);
  pl::StoreF32(base, own + kRowDamage, 0.0f);
}
// The game's record of an explosion: its prop, then 40 balls of 24 bytes.
constexpr uint32_t kBalls = 40, kBallSize = 24, kBallAt = 16, kBallFrame = 36;  // f32[3]; s16, 0: none
constexpr float kCatches60 = 35.0f;     // balls that come this soon after the spark are partly grown already
constexpr uint32_t kExplosionBoxes = 983;                                       // u8: how many boxes cut its balls off

// ---- The mine and its cloud -------------------------------------------------------------------------
constexpr float kBody = 4.0f;        // half its thickness: it stops this far from a surface
constexpr float kGravity = 1000.0f;  // units a second, each second
constexpr int kPuffs = 44;
constexpr int kTurns = 5;            // a puff's way has at most this many straight parts
constexpr float kPuffPart = 0.40f;   // a puff's size, as a part of the cloud's radius
constexpr float kSmallest = 45.0f;   // no puff is smaller, however tight the place
constexpr float kBurn60 = 34.0f;     // the burst; from then on the fire hurts whoever is in it
constexpr float kGasFades60 = 18.0f; // gas that the fire has reached is gone after this
constexpr float kSpread60 = 12.0f;   // the fire needs this long from one end of a cloud to the other

// One ball of gas. It drifts from the mine to its place along `way`, which turns at walls: so gas goes
// round corners and along corridors, and never through a wall.
struct Puff {
  std::vector<Vec> way;    // from the mine to its place
  float length = 0.0f;     // of the way
  float size = 0.0f;       // its radius when it is there
  float burns60 = -1.0f;   // when the fire reaches it, counted from the spark
  float spin = 0.0f;
};

struct Mine {
  std::string owner;
  uint16_t id = 0;           // with `owner` it names the mine
  Vec at{}, speed{};         // units, units a second
  int age60 = 0;             // steps since it was thrown
  int touched60 = 0;         // it bounces off no other fighter until then
  Vec shown_off{};           // it is drawn this far from where it is: a correction is not seen as a jump
  bool halted = false;       // it hit something here; its owner's PC has not said yet where it stuck
  bool stuck = false;
  Vec normal{0.0f, 1.0f, 0.0f};  // of the surface it is on
  float stuck60 = 0.0f;      // since it stuck
  float thin60 = -1.0f;      // since it began to thin out early (-1: it did not)
  std::vector<Puff> puffs;   // made one after another before the mine opens
  int poison_beats = 0;      // how often its poison has worked
  bool heard_open = false;
  float caught60 = 0.0f;     // a simulant's: how long an enemy has been in it (main.cpp GasBotsIgnite)
  // On fire:
  float lit60 = -1.0f;       // since the spark (-1: not yet)
  Vec spark{};
  float strength = 1.0f;     // how much gas there was to burn, 0 to 1
  std::set<std::string> burned;      // whom this PC has already hurt
  std::set<std::string> passed_on;   // the clouds it has already lit ("owner/id")
  bool boomed = false;
};
constexpr float kBotWaits60 = 60.0f;  // so long does a simulant wait before it lights a cloud with an enemy in it
inline std::vector<Mine> g_mines;  // everyone's, the oldest first
inline float g_part60 = 0.0f;      // time not yet stepped, less than one step

inline Mine* Find(const std::string& owner, uint16_t id) {
  const auto it = std::find_if(g_mines.begin(), g_mines.end(), [&](const Mine& m) { return m.id == id && m.owner == owner; });
  return it == g_mines.end() ? nullptr : &*it;
}

// How far the gas has come out, 0 to 1, and how thick it is, 0 to 1.
inline float Grown(const Mine& m) {
  if (!m.stuck) return 0.0f;
  const float t = std::clamp((m.stuck60 / 60.0f - g_rules.opens) / std::max(0.05f, g_rules.grows), 0.0f, 1.0f);
  return 1.0f - (1.0f - t) * (1.0f - t);  // fast at first
}
inline float EndsAt60() { return (g_rules.opens + g_rules.grows + g_rules.lasts) * 60.0f; }
inline float Thick(const Mine& m) {
  float thin60 = m.stuck60 - EndsAt60();
  if (m.thin60 >= 0.0f) thin60 = std::max(thin60, m.thin60);
  return std::clamp(1.0f - thin60 / std::max(1.0f, g_rules.thins * 60.0f), 0.0f, 1.0f);
}
inline bool Gone(const Mine& m) { return m.lit60 >= 0.0f ? m.lit60 > kBurn60 + kSpread60 + g_rules.burns * 60.0f : m.stuck && Thick(m) <= 0.0f; }
// Is there gas that hides, poisons and burns?
inline bool Gassy(const Mine& m) { return m.stuck && m.lit60 < 0.0f && Grown(m) > 0.02f && Thick(m) > 0.25f; }

// Where a puff is now: `grown` of its way.
inline Vec PuffAt(const Puff& p, float grown) {
  float go = p.length * grown;
  for (size_t i = 0; i + 1 < p.way.size(); ++i) {
    const Vec part = p.way[i + 1] - p.way[i];
    const float l = ricochet::Length(part);
    if (go <= l) return l > 0.01f ? p.way[i] + part * (go / l) : p.way[i];
    go -= l;
  }
  return p.way.empty() ? Vec{} : p.way.back();
}
inline float PuffSize(const Puff& p, float grown) { return p.size * (0.35f + 0.65f * grown); }

// Puff `i` of a cloud. `wall(from, to, &at, &normal)`: the first surface on that line, if any. The same
// numbers on every PC, so the same cloud (the walls are the same too).
template <typename Wall>
inline Puff MakePuff(const Mine& m, int i, Wall wall) {
  Puff p;
  const uint32_t seed = uint32_t(m.id) * 7919u + 17u;
  const float radius = float(g_rules.radius), size = std::max(kSmallest, radius * kPuffPart);
  // Directions spread evenly over a ball, distances so that the ball is filled evenly.
  const float y = 1.0f - 2.0f * (float(i) + 0.5f) / float(kPuffs), r = std::sqrt(std::max(0.0f, 1.0f - y * y));
  const float a = float(i) * 2.3999632f + float(seed % 628u) * 0.01f;
  Vec dir{std::cos(a) * r, y, std::sin(a) * r};
  if (ricochet::Dot(dir, m.normal) < 0.0f) dir = ricochet::Reflect(dir, m.normal);  // away from its surface
  const float part = std::cbrt((float((i * 17 + int(seed)) % kPuffs) + 0.5f) / float(kPuffs));
  float left = std::max(0.0f, radius - size * 0.5f) * part;
  Vec at = m.at + m.normal * 12.0f;
  p.way.push_back(at);
  p.spin = a;
  for (int turn = 0; turn < kTurns && left > 1.0f; ++turn) {
    constexpr float kOff = 14.0f;  // it turns this far before the wall
    Vec hit, normal;
    if (!wall(at, at + dir * (left + kOff), &hit, &normal)) {
      at = at + dir * left;
      p.length += left;
      p.way.push_back(at);
      break;
    }
    const float go = std::clamp(ricochet::Length(hit - at) - kOff, 0.0f, left);
    at = at + dir * go;
    p.length += go;
    left = (left - go) * 0.9f;
    p.way.push_back(at);
    dir = ricochet::Reflect(dir, normal);
  }
  // Away from what is close to it, so that no surface cuts through its thick middle; and as big as the place
  // then allows, for a ball that reaches through a wall would be seen, and felt, on its other side.
  const Vec axes[3] = {{1, 0, 0}, {0, 0, 1}, {0, 1, 0}};
  float room = size;
  for (int k = 0; k < 3; ++k) {
    const auto free = [&](Vec way) {
      Vec hit, normal;
      return wall(at, at + way * size, &hit, &normal) ? ricochet::Length(hit - at) : size;
    };
    const float ahead = free(axes[k]), behind = free(axes[k] * -1.0f), want = size * 0.6f;
    float shift = 0.0f;
    if (ahead < want) shift = -std::min(want - ahead, std::max(0.0f, (behind - ahead) * 0.5f));
    if (behind < want) shift = std::min(want - behind, std::max(0.0f, (ahead - behind) * 0.5f));
    at = at + axes[k] * shift;
    room = std::min(room, std::min(ahead - shift, behind + shift) * 1.15f);
  }
  p.length += ricochet::Length(at - p.way.back());
  p.way.push_back(at);
  p.size = std::clamp(room, kSmallest, size);
  return p;
}

// The nearest point of the line a-b to `p`: how far away it is.
inline float Away(Vec a, Vec b, Vec p) {
  const Vec d = b - a;
  const float l2 = ricochet::Dot(d, d), t = l2 > 0.0f ? std::clamp(ricochet::Dot(p - a, d) / l2, 0.0f, 1.0f) : 0.0f;
  return ricochet::Length(a + d * t - p);
}

// Is `at` in this cloud?
inline bool Inside(const Mine& m, Vec at) {
  if (!Gassy(m)) return false;
  const float grown = Grown(m);
  for (const Puff& p : m.puffs) {
    if (ricochet::Length(PuffAt(p, grown) - at) < PuffSize(p, grown) * 0.85f) return true;
  }
  return false;
}
// Is `at` in the flames that burn on after the burst?
inline bool InFlames(const Mine& m, Vec at) {
  if (m.lit60 < 0.0f) return false;
  const float grown = Grown(m);
  for (const Puff& p : m.puffs) {
    const float since = m.lit60 - p.burns60;
    if (since < kBurn60 || since > kBurn60 + g_rules.burns * 60.0f) continue;
    if (ricochet::Length(PuffAt(p, grown) - at) < PuffSize(p, grown) * 0.75f) return true;
  }
  return false;
}
// Does the line a-b go through its gas? `spark` = the first such puff's place, seen from `a`.
inline bool Crosses(const Mine& m, Vec a, Vec b, Vec* spark) {
  if (!Gassy(m)) return false;
  const float grown = Grown(m);
  float nearest = 1.0e9f;
  for (const Puff& p : m.puffs) {
    const Vec at = PuffAt(p, grown);
    if (Away(a, b, at) >= PuffSize(p, grown) * 0.8f) continue;
    const float d = ricochet::Length(at - a);
    if (d < nearest) nearest = d, *spark = at;
  }
  return nearest < 1.0e9f;
}
// Is `b` hidden from `a` by any gas? At least two puffs thick: one alone is easily seen through.
inline bool Hides(Vec a, Vec b) {
  if (g_mines.empty() || ricochet::Length(b - a) < float(g_rules.near_to)) return false;
  for (const Mine& m : g_mines) {
    if (!Gassy(m) || Thick(m) < 0.5f) continue;
    if (Away(a, b, m.at) > float(g_rules.radius) * 1.5f) continue;
    const float grown = Grown(m);
    int through = 0;
    for (const Puff& p : m.puffs) through += Away(a, b, PuffAt(p, grown)) < PuffSize(p, grown) * 0.75f;
    if (through >= 2) return true;
  }
  return false;
}
// The spark at `from`: when the fire reaches each puff.
inline void Light(Mine& m, Vec from) {
  m.strength = Grown(m) * Thick(m);
  const float grown = Grown(m), across = std::max(1.0f, float(g_rules.radius) * 2.0f);
  for (Puff& p : m.puffs) p.burns60 = kSpread60 * std::min(1.0f, ricochet::Length(PuffAt(p, grown) - from) / across);
  m.spark = from;
  m.lit60 = 0.0f;
}
// What the fire does to somebody at `at`.
inline float FireDamage(const Mine& m, Vec at) {
  const float t = std::clamp(ricochet::Length(at - m.at) / std::max(1.0f, float(g_rules.radius)), 0.0f, 1.0f);
  return (g_rules.fire + (g_rules.fire_edge - g_rules.fire) * t) * m.strength;
}

// One step of a flying mine, 1/60 s. True: it is on a surface now (`normal` is set).
template <typename Wall>
inline bool Step(Mine& m, Wall wall) {
  ++m.age60;
  m.speed.y -= kGravity / 60.0f;
  const float step = ricochet::Length(m.speed) / 60.0f;
  if (step < 0.001f) return false;
  const Vec dir = m.speed * (1.0f / (step * 60.0f));
  Vec hit, normal;
  if (!wall(m.at, m.at + dir * (step + kBody), &hit, &normal)) {
    m.at = m.at + dir * step;
    return false;
  }
  m.at = hit + normal * 1.0f;
  m.normal = normal;
  m.speed = {};
  return true;
}
// It bounces off somebody whose middle is at `body`.
inline void BounceOff(Mine& m, Vec body) {
  Vec out{m.at.x - body.x, 0.0f, m.at.z - body.z};
  const float l = ricochet::Length(out);
  out = l > 0.1f ? out * (1.0f / l) : Vec{0.0f, 1.0f, 0.0f};
  if (ricochet::Dot(m.speed, out) < 0.0f) m.speed = ricochet::Reflect(m.speed, out);
  m.speed = m.speed * 0.3f;
  m.touched60 = m.age60 + 20;
}

// ---- The trigger (this PC's player; as pd_pulsar.h's) -----------------------------------------------
struct Trigger {
  bool was = false;
  bool blocked = false;  // held since before the gun was ready for it: it has to be let go first
  float wait60 = 0.0f;   // until the next mine
  bool order = false;    // throw (the trigger's hook can't call the game, so the tick does it)
};
inline Trigger g_trigger;
// One look at the trigger. Returns what the gun is told: a click only when the clip is empty, so it reloads.
inline bool Press(Trigger& t, bool pressed, int mines, bool idle) {
  const bool down = pressed && !t.was;
  t.was = pressed;
  if (!pressed) t.blocked = false;
  if (!pressed || t.blocked) return false;
  if (mines <= 0) return down;
  if (idle && t.wait60 <= 0.0f) t.order = true;
  return false;
}

// ---- The messages --------------------------------------------------------------------------------------
enum Kind : uint8_t {
  kThrown = 1,  // `owner` threw mine `id` (this message's number)
  kMoves = 2,   // where it is and how fast (off somebody; or its door has moved away)
  kStuck = 3,   // it sticks at `at`, on a surface facing `speed`
  kHot = 4,     // a shot or a blast of `who` went through its gas at `at`: the owner's PC lights it
  kLit = 5,     // it burns, from `at`
  kThins = 6,   // its owner has too many out: it thins out
  kFlare = 7,   // no mine's: `owner` fired the Igniter from `at` to `speed`
};
struct Message {
  Kind kind = kThrown;
  uint16_t id = 0, age60 = 0;
  Vec at{}, speed{};
  std::string owner, who;
  std::string from;  // the gamertag of the PC that sends it, and its count of messages
  uint16_t number = 0;
};
inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind};
  for (const uint16_t v : {m.id, m.age60, m.number}) out.push_back(uint8_t(v >> 8)), out.push_back(uint8_t(v));
  for (const float v : {m.at.x, m.at.y, m.at.z, m.speed.x, m.speed.y, m.speed.z}) netmsg::PutF32(out, v);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.who);
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  constexpr size_t kNames = 1 + 3 * 2 + 6 * 4;
  if (in.size() < kNames + 3 || in[0] < kThrown || in[0] > kFlare) return false;
  m->kind = Kind(in[0]);
  size_t at = 1;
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

// Shots of the fighters this PC runs, and all explosions, since the last tick: they may light a cloud.
struct Shot {
  Vec from{}, to{};
  std::string by;
  bool igniter = false;
};
inline std::vector<Shot> g_shots;

// The Igniter's flares, everyone's: the bullet hurts at once, the flare is seen and lights the gas it touches. It goes
// out where it hits.
struct Flare {
  std::string owner;
  Vec from{}, to{};
  Vec off{};             // it is drawn this far from its line at first: it leaves the gun, not the eye
  float gone = 0.0f;     // how far it has flown, units
  float age60 = 0.0f, rest60 = 0.0f;  // since it was fired; since it landed
};
constexpr float kFlareSpeed60 = 115.0f;  // units each 1/60 s
constexpr float kFlareSmoke60 = 45.0f;   // its smoke stays in the air so long
inline std::vector<Flare> g_flares;
inline std::vector<Shot> g_flares_due;   // fired here since the last tick
inline float Way(const Flare& f) { return ricochet::Length(f.to - f.from); }
inline Vec FlareAt(const Flare& f, float gone) {
  const float way = std::max(1.0f, Way(f));
  return f.from + (f.to - f.from) * (std::clamp(gone, 0.0f, way) / way);
}
inline bool Out(const Flare& f) { return f.rest60 > kFlareSmoke60; }
struct Boom {
  Vec at{};
  float radius = 0.0f;
};
inline std::vector<Boom> g_booms;
inline bool ShotLights(bool igniter) { return igniter || g_rules.lights == kAnyShot; }
inline bool BlastLights() { return g_rules.lights != kOwnOnly; }

// ---- How it looks ----------------------------------------------------------------------------------------
constexpr uint32_t kTexGun = 0xD9D, kTexPuff = 0xF83, kTexMine = 0xF84;  // tools/models/make_gas.py

// Green fire: every second one of the game's 50 pictures of an explosion, turned green (make_gas.py), in slots that
// no stage draws (tools/models/slot_users.py): 0xF85-0xF92 and 0xD32-0xD3C. See pd_phantom.h, "Cyan fire", for how the game is given them.
constexpr uint32_t kFireFrames = 25;
constexpr uint32_t FireSlot(uint32_t i) { return i < 14 ? 0xF85 + i : 0xD32 + (i - 14); }
constexpr uint32_t FireDonor(uint32_t i) { return 0xE1F + i * 2; }
inline uint32_t g_fire_table = 0;  // guest address of the table for the game's explosions (0: not installed)
template <class Alloc>
inline bool InstallFire(uint8_t* base, bool have_slots, Alloc alloc) {
  if (!have_slots) return false;
  if (!g_fire_table) g_fire_table = alloc(kFireFrames * 2 * 8);
  if (!g_fire_table) return false;
  for (uint32_t i = 0; i < kFireFrames * 4; ++i) pl::StoreU32(base, g_fire_table + i * 4, FireSlot(i / 4));
  return true;
}

constexpr uint32_t kGreen = 0x55982C, kLamp = 0x7CFF3C;
// The gun (tools/models/blender/gas_model.py, in the mesh's units). The canister lies across it, on top of the front
// grip: its glass goes from kCanLow (right) to kCanHigh (left). Joint 40 is the launcher's magazine, that grip with
// the canister; part 0x2B shows it, 0x29 the one in the hand during a reload. The gas in it is on joint 41, that of
// the canister in the hand: ours to move until the hand has one. The Igniter's magazine is on joint 39. The one the
// hand brings (joint 42, part 0x28) has no shape of its own: joint 39 goes where it is, and joint 42 moves the mine
// in the launcher.
constexpr uint32_t kCanJoint = 40, kGasJoint = 41, kCanPart = 0x2B, kSpareCanPart = 0x29;
constexpr uint32_t kBodyJoint = 33, kMagJoint = 39, kMineJoint = 42, kSpareMagPart = 0x28;
constexpr float kCanLow = -5.0f, kCanHigh = 5.0f;
constexpr Vec kCanAxis{0.0f, 2.3f, 61.0f};            // the axis's y and z
// The left arm (joints 17 to 32) rests further forward in the game's animations, and takes the magazine further back:
// GasPoseGun moves it to where our grip is. `kWristRests` = joint 18 at rest, seen from the body's joint.
constexpr uint32_t kArmFirst = 17, kArmLast = 32, kWristJoint = 18;
constexpr Vec kWristRests{3.5f, -3.4f, 30.4f};
constexpr float kHandBack = 8.0f, kHandForward = 4.2f;
constexpr Vec kCanOrigin{0.0f, -1.567f, 55.248f};     // where joint 40 rests
constexpr Vec kBodyOrigin{0.0f, -3.092f, 29.182f};    // and joint 33
constexpr Vec kMinePlace{0.4f, 1.2f, 79.2f};          // the vent of the mine in the launcher
constexpr float kMineRises60 = 22.0f;                 // the next mine comes up out of the drum in this time
constexpr float kMineDeep = 5.2f;                     // from so far below
constexpr float kPuffAlpha = 0.62f, kHazeAlpha = 0.55f;
// Sounds of the game's.
constexpr uint16_t kSoundThrow = 0x8073;  // a grenade launcher
constexpr uint16_t kSoundFlare = 0x8053;  // a rocket launcher, played higher
constexpr float kPitchFlare = 1.7f;
constexpr float kPitchBurns = 0.55f;      // the gas's hiss, lower: the place burns on
constexpr uint16_t kSoundStick = 0x005C;  // cloak off: a short click
constexpr uint16_t kSoundOpen = 0x0037;   // the gas of the G5 Building
constexpr uint16_t kSoundFire = 0x0001;   // a rocket leaving

// The mine on the lathe: along its axis, its radius, its row in the skin. A flat foot, a body with a slanted
// edge, and the window, which rises as it opens.
constexpr float kMineSize = 0.6f;
inline std::vector<std::array<float, 3>> MineShape(float open) {
  const float up = 2.5f * open;
  std::vector<std::array<float, 3>> rings{{-1.0f, 11.0f, 0.02f}, {1.5f, 12.0f, 0.12f}, {4.5f, 12.0f, 0.30f}, {6.5f, 9.0f, 0.48f}, {6.5f, 6.5f, 0.55f},
          {6.5f, 6.0f, 0.60f}, {8.0f + up, 6.0f, 0.78f}, {9.5f + up, 3.5f, 0.92f}, {9.8f + up, 0.0f, 1.0f}};
  for (auto& ring : rings) ring[0] *= kMineSize, ring[1] *= kMineSize;
  return rings;
}

struct Lit {  // the smoke at a gun that has just fired: green after a mine, hot after a flare
  std::string owner;
  Vec at{}, dir{};
  bool flare = false;
  float age60 = 0.0f;
};
constexpr float kLit60 = 24.0f;
inline std::vector<Lit> g_shots_lit;
constexpr float kKick60 = 16.0f;
inline float g_kick60 = 0.0f;  // of the gun in the hands, after a mine

inline void Reset() {
  g_mines.clear();
  g_shots.clear();
  g_booms.clear();
  g_shots_lit.clear();
  g_flares.clear();
  g_flares_due.clear();
  g_part60 = 0.0f;
  g_trigger = {};
  g_seen.clear();
  g_inbox.clear();
}

}  // namespace pd::gas
