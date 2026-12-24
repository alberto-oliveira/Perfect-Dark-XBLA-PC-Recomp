// Gemini: a custom weapon that binds two lives (docs/plans/gemini.md).
//
// A Maian surgical instrument. Two bound fighters share the damage they take: a part of
// whatever hurts one (any weapon, any attacker, explosions, poison) also reaches the other.
// That second damage is an ECHO, and echoes never echo again. If one of them dies, a SHOCK
// runs down the cord between them and hits the other.
//
//   1st function, Bind:      the first hit marks an enemy, a hit on another one ties the two.
//   2nd function, Self-Bind: one hit ties the enemy to the shooter, both ways.
//
// Who does what (online every player's health lives on their own PC, and the simulants' on
// the host):
//   - The OWNER's PC (whoever fired) sees its hits (main.cpp PdGeminiHitSend), keeps the
//     mark, makes the bond, and ends it when its time is up or the two are too far apart.
//   - Each PC watches the lives it RUNS: its own player's, and on the host the simulants'.
//     Each frame a watched life (health + shield) is compared with the frame before. A drop is
//     the damage taken, whatever its source, so no weapon needs a hook of its own.
//   - A drop on a bound fighter is sent to every PC as an Echo message; the PC that runs the
//     other fighter deals it to them. A death is sent as a Death message in the same way:
//     every PC then shows the shock travelling, and the one that runs the other deals it.
//   - An echo's own damage must not count as a new drop: the life is read again right after
//     dealing it, and the comparison goes on from there.
//
// Fighters are named in the messages, because player numbers differ between PCs (each PC puts
// its own player first): a player by gamertag, a simulant by "#" and its multiplayer number.
//
// Messages can arrive twice (pd_net_msg.h), so each Echo has a number, and a bond remembers
// the ones it has dealt. An owner may also leave the match: every PC counts the bond's time
// too, and drops it a little later than its owner would (kGrace60).
//
// Header-only, like the other weapons' files. The game calls are in main.cpp ("Gemini").
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "pd_net_msg.h"
#include "pd_player.h"

namespace pd::gemini {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x47;         // pd_custom_weapons.h: a key card's number (solo only)
constexpr uint8_t kChannel = 8;           // pd_net_msg.h
constexpr uint32_t kChrShield = 0x180;    // f32 chr->cshield (8 = full)
constexpr uint32_t kPlayerHealth = 228;   // f32 player->bondhealth (1 = full)
constexpr float kFullHealth = 8.0f;       // a full health, in damage
constexpr float kSmallest = 0.01f;        // a smaller drop is rounding, not damage
constexpr float kShock60 = 36.0f;         // the shock's way down the cord, 60ths of a second (0.6 s)
constexpr float kGrace60 = 90.0f;         // how much longer than its owner the other PCs keep a bond

// Texts of solo-only items, replaced at startup.
constexpr uint16_t kTextName = 0x4CE4;    // L_GUN_228 "Key Card"
constexpr uint16_t kTextBind = 0x4CF5;    // L_GUN_245 "Door Decoder"
constexpr uint16_t kTextSelf = 0x4CF6;    // L_GUN_246 "Suicide Pill"
constexpr uint16_t kTextCells = 0x4CE7;   // L_GUN_231 "PresidentScan"
inline const char* const kBindName = "Bind";
inline const char* const kSelfName = "Self-Bind";
inline const char* const kCellsName = "Twin Cells";

// The game's own sounds (N64 sfx numbers), played where the fighters are.
constexpr uint16_t kSoundMark = 0x005B;   // cloak on
constexpr uint16_t kSoundBind = 0x0052;   // an item coming back
constexpr uint16_t kSoundSnap = 0x005C;   // cloak off
constexpr uint16_t kSoundEcho = 0x0064;   // a shield being hit
constexpr uint16_t kSoundShock = 0x808C;  // the CamSpy being hit

// ---- The rules (the host's, pd_gemini_* in mod_settings.toml) -----------------------------
struct Rules {
  int share_pct = 50;      // how much of the damage taken the other one also gets
  int seconds = 15;        // how long a bond lasts
  int mark_seconds = 12;   // Bind: how long the first one stays marked
  int snap = 4000;         // farther apart than this, the bond snaps (units)
  float shock = 3.0f;      // the death shock's damage
  float damage = 0.5f;     // a direct hit's damage
  int fire_rate = 100;     // %
  int pickup_cells = 1;    // twin cells (one = a clip of two shots) in a pickup
};
inline bool operator==(const Rules& a, const Rules& b) { return std::memcmp(&a, &b, sizeof(Rules)) == 0; }
inline bool operator!=(const Rules& a, const Rules& b) { return !(a == b); }
inline Rules g_rules;

// The host blob: [version], then u16s (big-endian) in the order of Rules; damage x100.
constexpr uint32_t kBlobKey = 0x47454D49;  // "GEMI"
constexpr uint8_t kBlobVersion = 1;
constexpr int kBlobValues = 8;
inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const int values[kBlobValues] = {r.share_pct, r.seconds, r.mark_seconds, r.snap, int(r.shock * 100.0f + 0.5f),
                                   int(r.damage * 100.0f + 0.5f), r.fire_rate, r.pickup_cells};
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
  *r = {at(0), at(1), at(2), at(3), float(at(4)) / 100.0f, float(at(5)) / 100.0f, at(6), at(7)};
  return true;
}

// ---- The weapon's functions and ammo --------------------------------------------------
// Both functions are copies of the Phoenix's single shot (weapon 7), with their own names and
// damage. What makes them different is what the owner's PC does with a hit.
constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kDefAmmo = 0x1C;       // weapondef ammos[0]
constexpr uint32_t kFuncSize = 0x70;
constexpr uint32_t kFuncName = 0x04;      // u16 text id
constexpr uint32_t kFuncDamage = 0x1C;    // f32
inline uint32_t g_func_bind = 0, g_func_self = 0;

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
  g_func_bind = copy(kDefPrimary, kTextBind);
  g_func_self = copy(kDefSecondary, kTextSelf);
}

// The rules' damage, into both functions (each frame).
inline void ApplyDamage(uint8_t* base) {
  for (const uint32_t func : {g_func_bind, g_func_self}) {
    if (func) pl::StoreF32(base, func + kFuncDamage, g_rules.damage);
  }
}

// Its ammo: a type of its own, so no crate and no other gun's ammo refills it. AMMOTYPE 0x1C is
// used by no weapon (N64 AMMOTYPE_1C), and types from 20 up never come in crates.
constexpr uint32_t kAmmoTypes = 0x825CDAA8;  // g_AmmoTypes, 12 bytes a type, +0 s32 capacity
constexpr uint32_t kAmmoTypeSize = 12;
constexpr uint32_t kAmmoType = 0x1C;
constexpr int kClip = 2;       // one twin cell: two shots, so one bond of two enemies
constexpr int kCarryMost = 6;  // three cells, the clip's included
constexpr uint32_t kRemoteMineAmmo = 0x0C;

// `entry` = its multiplayer table entry (0 = none): the type, no crate, "gives the weapon".
inline void InstallAmmo(uint8_t* base, uint32_t weapons_table, uint32_t entry) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t ammo = def ? pl::LoadU32(base, def + kDefAmmo) : 0;  // its own copy (OwnAmmo)
  if (!ammo) return;
  pl::StoreU32(base, ammo, kAmmoType);
  pl::StoreU32(base, kAmmoTypes + kAmmoType * kAmmoTypeSize, uint32_t(kCarryMost - kClip));
  if (!entry) return;
  base[entry + 1] = uint8_t(kAmmoType);
  base[entry + 2] = base[entry + 4] = 0;
  base[entry + 5] |= 0x80;
}

// The ammo pickup message's names: a copy of `table` with Gemini's row first (as pd_drone.h).
template <typename Alloc>
inline uint32_t AddAmmoName(uint8_t* base, Alloc alloc, uint32_t table) {
  constexpr uint32_t kRow = 16;
  uint32_t rows = 0;
  while (pl::LoadU32(base, table + rows * kRow) != 0 && rows < 120) ++rows;
  const uint32_t out = alloc((rows + 2) * kRow);
  if (!out) return table;
  std::memset(base + out, 0, (rows + 2) * kRow);
  for (uint32_t r = 0; r < rows; ++r) {
    if (pl::LoadU32(base, table + r * kRow) == kRemoteMineAmmo) std::memcpy(base + out, base + table + r * kRow, kRow);
  }
  pl::StoreU32(base, out, kAmmoType);
  pl::StoreS16(base, out + 4, int16_t(kTextCells));
  pl::StoreS16(base, out + 6, int16_t(kTextCells));
  std::memcpy(base + out + kRow, base + table, rows * kRow);
  return out;
}

// ---- A bond --------------------------------------------------------------------------
// One per owner (whoever tied it), and a fighter is in one bond at most.
struct Bond {
  uint16_t id = 0;        // its owner's count of bonds: tells an old bond's late messages apart
  std::string owner;
  std::string a, b;       // the two bound fighters (a: the amber end, b: the cyan one)
  float left60 = 0.0f;    // 60ths of a second left
  std::set<std::pair<std::string, uint16_t>> dealt;  // the echoes already dealt here (whose, number)
  // One of them died: the shock is on its way to the other.
  std::string dead;       // empty = both live
  float shock60 = 0.0f;   // how long it has been travelling
  pl::Vec from{};         // where the dead one fell (they may respawn before it arrives)
  float pulse60 = 0.0f;   // the last echo's flash on the cord, 60ths left

  bool Has(const std::string& who) const { return who == a || who == b; }
  const std::string& Other(const std::string& who) const { return who == a ? b : a; }
  // Whose kill it is when this bond kills `victim`: its owner's; an owner dying of their own
  // Self-Bind gives it to the one they tied themselves to.
  const std::string& Credit(const std::string& victim) const { return victim == owner ? Other(victim) : owner; }
};
inline std::map<std::string, Bond> g_bonds;  // by owner, the same on every PC

inline Bond* BondOf(const std::string& who) {
  for (auto& [owner, bond] : g_bonds) {
    if (bond.dead.empty() && bond.Has(who)) return &bond;
  }
  return nullptr;
}

// Bind's first hit, waiting for the second.
struct Mark {
  std::string who;
  float left60 = 0.0f;
};
inline std::map<std::string, Mark> g_marks;  // by owner, the same on every PC

// A hit of Gemini's on this PC's own shots (its player's, and on the host the simulants').
struct Hit {
  int attacker = -1, victim = -1;  // multiplayer numbers on this PC
  bool self = false;               // Self-Bind
};
inline std::vector<Hit> g_hits;
inline bool g_dealing = false;  // an echo or a shock is being dealt (PdGeminiDamage)

// ---- The lives this PC runs ----------------------------------------------------------
struct Life {
  uint32_t chr = 0;     // whose reading this is (another chr = start afresh)
  bool alive = false;
  float value = 0.0f;   // health + shield, in damage (8 + 8 = full)
};
inline std::map<std::string, Life> g_lives;  // by fighter's name

inline uint16_t g_next_bond = 1;
inline uint16_t g_next_echo = 1;

// ---- How it looks --------------------------------------------------------------------
constexpr uint32_t kAmber = 0xFF9A20, kCyan = 0x30C8FF;
constexpr uint32_t kTintBound = 45, kTintMarked = 25;  // how strongly the bodies are coloured, %
struct Tint {
  uint32_t colour = 0, strength = 0;
};
inline std::map<uint32_t, Tint> g_tints;  // by chr: set each frame, used by PdHookCustomObjectColour

// The cord: two strands twisting round each other, drawn as short beams (main.cpp
// PdGeminiRenderCords). The pool holds every strand's pieces; a piece's place in it says
// which strand it belongs to, for its colour (PdHookRicoBeamColour).
constexpr int kPieces = 14;                 // per strand
constexpr int kCords = 6;                   // drawn at once
constexpr uint32_t kBeamSize = 44;          // struct beam (pd_ricochet.h)
constexpr int kBeams = kCords * kPieces * 2;
inline uint32_t g_beam_pool = 0;
inline uint8_t g_beam_width[kBeams] = {};   // % of the Laser's beam
inline uint32_t BeamAt(int i) { return g_beam_pool + uint32_t(i) * kBeamSize; }
inline bool IsBeam(uint32_t beam) { return g_beam_pool && beam >= g_beam_pool && beam < BeamAt(kBeams); }
inline int BeamIndex(uint32_t beam) { return int((beam - g_beam_pool) / kBeamSize); }
inline uint32_t BeamColour(int i) { return i % 2 ? kCyan : kAmber; }  // the strands' pieces alternate
inline float g_clock60 = 0.0f;              // turns the twist

// The HUD box (perfect_dark_app.h DrawGemini), written by the game thread each frame.
struct Hud {
  std::string text;       // empty = no box
  float seconds = 0.0f;
  float stretch = -1.0f;  // how close the bond is to snapping, 0-1; -1 = no bar
  bool danger = false;    // this PC's player is one of the bound
};
inline std::mutex g_hud_mutex;
inline Hud g_hud;
inline std::string g_hud_note;        // for a moment under the box ("THE BOND SNAPPED")
inline float g_hud_note60 = 0.0f;
inline void Note(const std::string& text) {
  std::lock_guard lock(g_hud_mutex);
  g_hud_note = text;
  g_hud_note60 = 150.0f;
}

inline void Reset() {
  g_bonds.clear();
  g_marks.clear();
  g_lives.clear();
  g_hits.clear();
  g_tints.clear();
  std::lock_guard lock(g_hud_mutex);
  g_hud = {};
  g_hud_note60 = 0.0f;
}

// ---- Messages ------------------------------------------------------------------------
enum Kind : uint8_t { kBond = 1, kEcho = 2, kMark = 3, kEnd = 4, kDeath = 5 };
enum Why : uint16_t { kTimeUp = 0, kSnapped = 1, kGone = 2 };  // an End's `number`

struct Message {
  uint8_t kind = 0;
  uint16_t bond = 0;      // Bond::id
  std::string owner;      // the bond's (or mark's) owner
  std::string a, b;       // Bond: the two fighters. Echo: a = who was hurt, b = who gets the echo.
                          // Mark: a = who. Death: a = who died, b = the other
  uint16_t number = 0;    // Echo: its number, counted by the PC that runs `a`. End: why
  float value = 0.0f;     // Bond, Mark: seconds. Echo: the damage
};

inline std::vector<uint8_t> Encode(const Message& m) {
  std::vector<uint8_t> out{m.kind, uint8_t(m.bond >> 8), uint8_t(m.bond), uint8_t(m.number >> 8), uint8_t(m.number)};
  netmsg::PutF32(out, m.value);
  netmsg::PutName(out, m.owner);
  netmsg::PutName(out, m.a);
  netmsg::PutName(out, m.b);
  return out;
}

inline bool Decode(const std::vector<uint8_t>& in, Message* m) {
  if (in.size() < 9) return false;
  m->kind = in[0];
  m->bond = uint16_t(in[1] << 8 | in[2]);
  m->number = uint16_t(in[3] << 8 | in[4]);
  m->value = netmsg::GetF32(&in[5]);
  size_t at = 9;
  return netmsg::GetName(in, &at, &m->owner) && netmsg::GetName(in, &at, &m->a) && netmsg::GetName(in, &at, &m->b);
}

inline std::vector<Message> g_inbox;  // received, waiting for this frame's PdGeminiTick

}  // namespace pd::gemini
