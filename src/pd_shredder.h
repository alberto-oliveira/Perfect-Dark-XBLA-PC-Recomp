// Perfect Dark XBLA PC Recomp - the Shredder (after Turok 2's), custom weapon 0x52.
//
// A Shotgun underneath (its pump, reload, shells and animations) with two shells of its own:
//   - 1st function, Scatter: one bolt that splits into smaller, weaker shards where it hits a
//     surface; each shard then ricochets on its own.
//   - 2nd function, Ricochet: one strong bolt that ricochets off walls, losing energy at each
//     bounce, until its energy is gone. It costs two shells of the clip.
// Every ricochet sends a round energy wave over the surface. The wave is only seen: the bolts
// do the damage.
//
// How a shot works:
//   1. The game fires the gun as any other: its sound, flash, recoil and the DIRECT hit (the
//      line from the eye to whatever it meets) are the game's own. Only its tracer is hidden.
//   2. Where that shot ended, the shooter's PC (the host for a simulant) starts a Bolt, and
//      sends one message with the start of it (Launch) to every other PC.
//   3. Every PC moves its bolts itself (main.cpp PdShredTick). A bolt looks for its next wall
//      when it gets to one, so nothing has to be planned (or reserved) in advance. The walls
//      are the same everywhere and nothing is random, so every PC sees the same paths.
//   4. A bolt that has bounced (or a shard) hits whoever it meets, its own shooter too. Every
//      PC ends the bolt there; only the PC that launched it deals the damage.
//
// Header-only, C++17: the rules, the paths and the message. The game glue (settings, walls,
// drawing) is in main.cpp, "The Shredder".
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "pd_net_msg.h"
#include "pd_player.h"
#include "pd_ricochet.h"  // Vec, Reflect

namespace pd::shredder {

namespace pl = pd::player;
using ricochet::Vec;

constexpr uint8_t kWeapon = 0x52;     // pd_custom_weapons.h: the Screwdriver's number (solo only)
constexpr uint8_t kChannel = 9;       // pd_net_msg.h
constexpr uint8_t kScatter = 0, kRicochet = 1;  // its functions

// Texts of solo-only items, replaced at startup.
constexpr uint16_t kTextScatter = 0x4CF3;
constexpr uint16_t kTextRicochet = 0x4CF4;
inline const char* const kScatterName = "Scatter";
inline const char* const kRicochetName = "Ricochet";

// ---- The rules (the host's, pd_shred_* in mod_settings.toml) ------------------------------
struct Rules {
  float damage = 4.5f;        // Ricochet: a direct hit's (full health = 8)
  int loss = 25;              // the damage each bounce takes away, % of what was left
  int bounces = 8;            // how many times it bounces
  int shells = 2;             // how many shells it costs
  float split_damage = 3.0f;  // Scatter: a direct hit's
  int shards = 8;             // how many shards it splits into
  float shard_damage = 1.0f;  // each shard's, before its first bounce
  int shard_loss = 35;        // as `loss`
  int shard_bounces = 5;
  int speed = 100;            // how far a bolt moves in a 60th of a second, units
  int fire_rate = 100;        // %
  int clip = 9;               // shells
  float spread = 2.0f;        // Ricochet: how much its shots spread (kFuncSpread)
  float split_spread = 4.0f;  // Scatter: the same
};
inline bool operator==(const Rules& a, const Rules& b) { return std::memcmp(&a, &b, sizeof(Rules)) == 0; }
inline bool operator!=(const Rules& a, const Rules& b) { return !(a == b); }
inline Rules g_rules;

// The host blob: [version], then u16s (big-endian) in the order of Rules; damages x100.
constexpr uint32_t kBlobKey = 0x53485244;  // "SHRD"
constexpr uint8_t kBlobVersion = 2;
constexpr int kBlobValues = 14;
inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const auto hundredths = [](float f) { return int(f * 100.0f + 0.5f); };
  const int values[kBlobValues] = {hundredths(r.damage), r.loss, r.bounces, r.shells, hundredths(r.split_damage),
                                   r.shards, hundredths(r.shard_damage), r.shard_loss, r.shard_bounces, r.speed,
                                   r.fire_rate, r.clip, hundredths(r.spread), hundredths(r.split_spread)};
  std::vector<uint8_t> blob{kBlobVersion};
  for (const int v : values) {
    const int u = std::clamp(v, 0, 0xFFFF);
    blob.push_back(uint8_t(u >> 8));
    blob.push_back(uint8_t(u));
  }
  return blob;
}
inline bool DecodeBlob(const std::vector<uint8_t>& blob, Rules* r) {
  if (blob.size() < 1 + kBlobValues * 2 || blob[0] != kBlobVersion) return false;
  const auto at = [&](int i) { return int(blob[1 + i * 2] << 8 | blob[2 + i * 2]); };
  *r = {float(at(0)) / 100.0f, at(1), at(2), at(3), float(at(4)) / 100.0f, at(5),
        float(at(6)) / 100.0f, at(7), at(8), at(9), at(10), at(11),
        float(at(12)) / 100.0f, float(at(13)) / 100.0f};
  return true;
}

// ---- The weapon's functions ----------------------------------------------------------
// Both are copies of the Shotgun's single shot, with a name and damage of their own and no
// spread: one bolt that goes where the sight points. (The Shotgun fires six pellets only when
// the weapon's number is exactly 19, so the Shredder fires one.) Its second function is not the
// Shotgun's double blast, so the mod asks for Ricochet's two shells itself
// (perfect_dark_hooks.cpp PdHookShredShells, main.cpp PdShredShot).
constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kFuncSize = 0x70;
constexpr uint32_t kFuncName = 0x04;      // u16 text id
constexpr uint32_t kFuncDamage = 0x1C;    // f32
constexpr uint32_t kFuncSpread = 0x20;    // f32: 0 = exact, the MagSec 6, the Shotgun 30
constexpr uint32_t kHandLoadedAmmo = 544; // s32 the hand's loadedammo[0]: the shells in the clip
inline uint32_t g_func_ricochet = 0, g_func_scatter = 0;

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t shot = def ? pl::LoadU32(base, def + kDefPrimary) : 0;
  if (!shot) return;
  const auto copy = [&](uint32_t slot, uint16_t text) {
    const uint32_t func = alloc(kFuncSize);
    if (!func) return func;
    std::memcpy(base + func, base + shot, kFuncSize);
    pl::StoreS16(base, func + kFuncName, int16_t(text));
    pl::StoreU32(base, def + slot, func);
    return func;
  };
  g_func_scatter = copy(kDefPrimary, kTextScatter);
  g_func_ricochet = copy(kDefSecondary, kTextRicochet);
}

// The rules' direct damage and spread, into the functions (each frame).
inline void ApplyDamage(uint8_t* base) {
  if (g_func_ricochet) pl::StoreF32(base, g_func_ricochet + kFuncDamage, g_rules.damage);
  if (g_func_scatter) pl::StoreF32(base, g_func_scatter + kFuncDamage, g_rules.split_damage);
  if (g_func_ricochet) pl::StoreF32(base, g_func_ricochet + kFuncSpread, g_rules.spread);
  if (g_func_scatter) pl::StoreF32(base, g_func_scatter + kFuncSpread, g_rules.split_spread);
}

// A simulant only waits a shot's recoil before the next one (48 frames: no pump). A player with the
// trigger held fires every 75 frames, pump included: the same for them.
inline int32_t BotShotInterval(int32_t recoil) {
  return std::max(recoil, 75 * 100 / std::max(1, int(g_rules.fire_rate)));
}

// The sounds at a surface: the Laser's two wall-hit sounds (bgun_play_bg_hit_sound sub_821771C8).
constexpr uint16_t kSoundRicochet = 0x5B, kSoundShard = 0x5C;
constexpr int kShardSoundsMost = 2;  // in one frame: eight at once are only a noise

// The shot's sound: the Shotgun's blast (the game plays it, it only gets a pitch) with an energy
// gun's shot laid over it (played where the bolt starts). Each PC's own choice.
constexpr uint32_t kFuncSound = 0x3A;  // s16, in a function: its shot's sound
constexpr int kSoundLooks = 5;         // pd_shred_sound: 0 = the blast alone, else one of these guns'
constexpr uint8_t kSoundGuns[kSoundLooks] = {0, 29, 6, 7, 12};  // -, Laser, Mauler, Phoenix, Callisto
constexpr float kRicochetPitch = 0.85f;  // Ricochet's two shells sound heavier than Scatter's one
inline int g_sound = 1;
inline float g_pitch = 1.15f;
inline float PitchOf(uint8_t function) { return g_pitch * (function == kRicochet ? kRicochetPitch : 1.0f); }

// ---- Bolts ---------------------------------------------------------------------------
struct Bolt {
  bool shard = false;
  uint8_t function = 0;      // the shot's
  bool heard = false;        // its shot's sound has been played (a shard has none)
  bool splits = false;       // a Scatter shot on its way to its first surface
  bool deals_damage = false; // launched by this PC
  uint32_t shooter = 0;      // the shooter's prop on this PC (0 = not known here)
  int bounce = 0;            // how many surfaces it left (0 = still on its way from the muzzle)
  int most_bounces = 0;
  // What it does and how it looks: the Shredder's own, or another weapon's shards (pd_pulsar.h).
  uint8_t weapon = kWeapon;
  float damage = 0.0f;       // before its first bounce
  int loss = 0;              // the damage each bounce takes away, % of what was left
  uint8_t skin = 0;          // 0 = the Shredder's blue, 1 and 2 = the orb launcher's yellow and green
  float energy = 1.0f;       // what is left of it: scales the damage and the brightness

  Vec pos{}, dir{};          // its head, and where it goes (unit)
  Vec aimed{};               // the way the shot was aimed: what its first bounce reflects
  float to_go = 0.0f;        // how far its next surface is
  bool wall = false;         // it ends there on a surface (else it fades out in the air)
  Vec normal{};              // that surface's normal and room
  int16_t room = -1;

  // Its tail: the points it went through, oldest first, without the head. The comet is drawn
  // along them, so it bends round the walls it bounced off.
  std::vector<Vec> path;
  bool ended = false;        // its head stopped: the tail still catches up
  float caught_up = 0.0f;    // how much of the tail is gone since then
};
constexpr size_t kBoltsMost = 256;  // more shots than anyone can fire at once
inline std::vector<Bolt> g_bolts;

inline float Energy(int loss_pct, int bounces) {
  return std::pow(1.0f - float(std::clamp(loss_pct, 0, 100)) / 100.0f, float(bounces));
}

// The damage of a bolt that hits someone after it bounced, or of a shard.
inline float DamageOf(const Bolt& b) { return b.damage * b.energy; }

inline Vec Unit(Vec v) {
  const float l = ricochet::Length(v);
  return l > 0.0001f ? v * (1.0f / l) : Vec{0, 1, 0};
}
inline Vec Cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

// Two directions at right angles to `d` and to each other.
inline void Across(Vec d, Vec* u, Vec* v) {
  *u = Unit(Cross(std::abs(d.y) < 0.9f ? Vec{0, 1, 0} : Vec{1, 0, 0}, d));
  *v = Cross(d, *u);
}

// Where shard `i` of `count` flies: they open like a flower around the direction the whole bolt
// would have bounced to, every other one wider. None goes into the surface (normal `n`).
inline Vec ShardDirection(Vec bounced, Vec n, int i, int count) {
  constexpr float kPi = 3.14159265f;
  constexpr float kNarrow = 20.0f * kPi / 180.0f, kWide = 45.0f * kPi / 180.0f;
  Vec u, v;
  Across(bounced, &u, &v);
  const float around = 2.0f * kPi * float(i) / float(std::max(count, 1));
  const float tilt = i % 2 ? kWide : kNarrow;
  Vec d = bounced * std::cos(tilt) + (u * std::cos(around) + v * std::sin(around)) * std::sin(tilt);
  const float out = ricochet::Dot(d, n);
  constexpr float kLeastOut = 0.15f;  // at least ~9 degrees off the surface
  if (out < kLeastOut) d = d + n * (kLeastOut - out);
  return Unit(d);
}

// ---- Energy waves --------------------------------------------------------------------
// A ring lying on the surface that grows and fades.
struct Wave {
  Vec at{}, normal{};
  float age60 = 0.0f;
  float size = 0.0f;      // its radius when it has grown, units
  float strength = 1.0f;  // how bright it starts
  uint8_t skin = 0;       // as Bolt::skin
};
constexpr float kWave60 = 26.0f;         // how long it lasts, 60ths of a second
constexpr float kWaveSize = 130.0f;      // a full-strength bolt's
constexpr float kWaveSizeShard = 55.0f;
constexpr size_t kWavesMost = 96;
inline std::vector<Wave> g_waves;
inline void AddWave(Vec at, Vec normal, float size, float strength, uint8_t skin = 0) {
  if (g_waves.size() >= kWavesMost) g_waves.erase(g_waves.begin());
  g_waves.push_back({at, normal, 0.0f, size, strength, skin});
}

// ---- The message: a shot starts ----------------------------------------------------------
struct Launch {
  std::string from;       // the gamertag of the PC that sends it, and its count of shots: a
  uint16_t number = 0;    // message that arrives twice is used once
  uint8_t function = 0;
  bool wall = false;      // the shot ended on a surface (else on someone, or in the air)
  int16_t room = -1;      // the room of that surface
  Vec muzzle{}, at{};     // where it starts, where it ended
  Vec dir{}, normal{};    // the way it flew, the surface's normal
};

inline std::vector<uint8_t> Encode(const Launch& m) {
  std::vector<uint8_t> out{uint8_t(m.number >> 8), uint8_t(m.number), uint8_t((m.function & 1) | (m.wall ? 2 : 0)),
                           uint8_t(uint16_t(m.room) >> 8), uint8_t(m.room)};
  for (const Vec& v : {m.muzzle, m.at, m.dir, m.normal}) {
    netmsg::PutF32(out, v.x);
    netmsg::PutF32(out, v.y);
    netmsg::PutF32(out, v.z);
  }
  netmsg::PutName(out, m.from);
  return out;
}
inline bool Decode(const std::vector<uint8_t>& in, Launch* m) {
  if (in.size() < 5 + 48 + 1) return false;
  m->number = uint16_t(in[0] << 8 | in[1]);
  m->function = in[2] & 1;
  m->wall = (in[2] & 2) != 0;
  m->room = int16_t(in[3] << 8 | in[4]);
  const uint8_t* p = &in[5];
  for (Vec* v : {&m->muzzle, &m->at, &m->dir, &m->normal}) {
    *v = {netmsg::GetF32(p), netmsg::GetF32(p + 4), netmsg::GetF32(p + 8)};
    p += 12;
  }
  size_t at = 5 + 48;
  return netmsg::GetName(in, &at, &m->from);
}
inline uint16_t g_next_launch = 1;                          // this PC's count
inline std::set<std::pair<std::string, uint16_t>> g_seen;   // the launches already used here

inline void Reset() {
  g_bolts.clear();
  g_waves.clear();
  g_seen.clear();
}

// ---- How it looks (each PC's own settings) -------------------------------------------------
// The bolt is a comet: a bright head and a tapering tail, as the Mauler's and the Callisto's
// (their texture, 0x085A, is green, and a tint can't make green blue). pd_shred_beam_look:
//   0  the Cyclone's comet (0x0007), blue already;
//   1  the Mauler's comet painted electric blue (tools/models/make_shredder.py, slot 0xD24);
//   2  the same with a longer, whiter core (slot 0xD25).
// The waves' ring: slot 0xD26. (The glow at a bolt's head is the game's own.)
constexpr int kLooks = 3;
constexpr uint32_t kTexCyclone = 0x0007;
constexpr uint32_t kTexBlue = 0xD24, kTexCore = 0xD25, kTexRing = 0xD26;
inline int g_look = 0;
inline float g_width = 18.0f;    // half the bolt's width, units
inline float g_length = 700.0f;  // units
inline float g_wave_scale = 1.0f;
inline uint32_t g_tint = 0xFFFFFF;  // white = the texture's own colours
constexpr float kShardWidth = 0.5f, kShardLength = 0.5f;  // of the whole bolt's

// ---- The gun in the hands (first person) ---------------------------------------------------
// Two parts of our model move by code (main.cpp ShredPoseGun), on joints the Shotgun has and its
// own mesh doesn't use (tools/models/make_shredder.py gives them the body's resting place):
//   - a shot spins the drum, which slows down and stops a chamber further on (two for Ricochet's two
//     shells); each shell loaded turns it one chamber;
//   - a shot throws the front (barrel, housing, top bar) back towards the drum.
// The Shotgun's animations move the left hand and the pump. Our pump hangs lower, under the big
// housing, and has less room to go back before it meets the drum, so both are corrected.
// Lengths are in the mesh's units (the gun is 59 long).
constexpr uint32_t kBodyJoint = 33, kPumpJoint = 34, kDrumJoint = 35, kBarrelJoint = 36;
constexpr uint32_t kArmFirst = 17, kArmLast = 32, kWristJoint = 18;  // the left arm
constexpr Vec kBodyRest{-0.02f, 8.67f, -25.22f};  // where the body's joint rests, in the mesh
constexpr Vec kPumpRest{-0.02f, 9.84f, 0.0f};     // and the pump's
constexpr Vec kWristRest{6.0f, 6.5f, 1.7f};       // and the left wrist, holding the Shotgun's pump
constexpr Vec kDrumAxis{0.0f, 12.4f, 0.0f};       // a point on the line (along the gun) the drum turns about
constexpr float kChamber = 6.2831853f / 10.0f;    // ten chambers
constexpr float kArmDown = 3.0f;                  // how much lower the hand holds our pump
constexpr float kPumpTravel = 0.45f;              // how much of the Shotgun's pump stroke (7.1) ours makes
constexpr float kRecoil = 4.5f;                   // how far a shot throws the front back
constexpr float kRecoilBack60 = 2.5f, kRecoilHome60 = 20.0f;  // how long it takes, 60ths: back, and home again

struct GunLook {
  float shot60 = 1000.0f;  // since this PC's player's last shot
  float turned = 0.0f;     // the drum, in chambers
  int want = 0;            // where it is going
  int shells = -1;         // in the clip when last seen; -1: the gun was just drawn
};
inline GunLook g_gun;

// How far back the barrel is, 0 to 1: thrown back at once, then pushed home evenly.
inline float Recoil(float shot60) {
  if (shot60 < kRecoilBack60) return shot60 / kRecoilBack60;
  const float t = std::min(1.0f, (shot60 - kRecoilBack60) / kRecoilHome60);
  return 1.0f - t * t * (3.0f - 2.0f * t);
}

// One frame of the drum: `shells` in the clip now. The Shotgun's animation throws the gun up after a
// shot, and the drum is back in sight only some 50 60ths later: a turn of one chamber would be over by
// then. So a shot sends it half a turn further (its ten sides look alike), and it stops in sight.
constexpr int kSpin = 5;                            // chambers
constexpr float kDrumSlows = 0.04f, kDrumLeast = 0.05f;  // a 60th: the share of what is left; chambers, at least
inline void TickDrum(GunLook& g, int shells, float dt60) {
  if (g.shells >= 0 && shells != g.shells) g.want += std::abs(shells - g.shells) + (shells < g.shells ? kSpin : 0);
  g.shells = shells;
  const float left = float(g.want) - g.turned;
  g.turned += std::min(left, std::max(kDrumLeast, left * kDrumSlows) * dt60);
  if (g.turned >= 10.0f) g.turned -= 10.0f, g.want -= 10;  // a whole turn
}

}  // namespace pd::shredder
