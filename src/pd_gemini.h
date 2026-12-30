// Gemini: a custom weapon that binds two lives (docs/plans/gemini.md, gemini-rework.md).
//
// A Maian surgical instrument. Two bound fighters share the damage they take: a part of
// whatever hurts one (any weapon, any attacker, explosions, poison) also reaches the other.
// That second damage is an ECHO, and echoes never echo again. If one of them dies, a SHOCK
// runs to the other.
//
//   1st function, Bind:  whoever it hits is tied to the shooter. With someone tied already, the
//                        shooter's own end moves to the enemy hit: those two are bound. A hit on
//                        a third enemy starts again, and the old bond is gone.
//   2nd function, Sever: the function button cuts the shooter's bond at once, and the enemies on
//                        it are shocked. The gun never changes its function (OwnFunctionButton).
//
// So a bond is one of two kinds, told apart by Bond::Self() (each rule is a host setting):
//   - Between two ENEMIES: they can't hurt each other while it lasts (pair_immune). Each can die
//     through the other, so they are better off protecting one another.
//   - Between an enemy and its OWNER, who is favoured: the enemy can't hurt them (self_immune),
//     nothing that hurts the enemy reaches them (self_echo, self_shock), and hurting the enemy
//     gives them a shield (self_leech). The enemy still gets a share of whatever hurts the owner,
//     and can run to snap the bond.
//
// Who does what (online every player's health lives on their own PC, and the simulants' on
// the host):
//   - The OWNER's PC (whoever fired) sees its hits (main.cpp PdGeminiHitSend), makes the
//     bond, severs it, and ends it when its time is up or the two are too far apart.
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
// Messages can arrive twice (pd_net_msg.h), so each Echo has a number, a bond remembers the ones
// it has dealt, and a bond that is over doesn't come back (g_last_bond). An owner may also leave the match: every PC counts the bond's time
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
constexpr float kShock60 = 36.0f;         // a death's shock on its way to the other, 60ths of a second (0.6 s)
constexpr float kSever60 = 24.0f;         // a severed bond's, from the middle to both ends
constexpr float kGrace60 = 90.0f;         // how much longer than its owner the other PCs keep a bond

// Texts of solo-only items, replaced at startup.
constexpr uint16_t kTextName = 0x4CE4;    // L_GUN_228 "Key Card"
constexpr uint16_t kTextBind = 0x4CF5;    // L_GUN_245 "Door Decoder"
constexpr uint16_t kTextSever= 0x4CF6;    // L_GUN_246 "Suicide Pill"
constexpr uint16_t kTextCells = 0x4CE7;   // L_GUN_231 "PresidentScan"
inline const char* const kBindName = "Bind";
inline const char* const kSeverName = "Sever";
inline const char* const kCellsName = "Twin Cells";

// The game's own sounds (N64 sfx numbers), played where the fighters are.
constexpr uint16_t kSoundMark = 0x005B;   // cloak on (other weapons use it)
constexpr uint16_t kSoundBind = 0x0052;   // an item coming back
constexpr uint16_t kSoundSnap = 0x005C;   // cloak off
constexpr uint16_t kSoundEcho = 0x0064;   // a shield being hit
constexpr uint16_t kSoundShock = 0x808C;  // the CamSpy being hit

// ---- The rules (the host's, pd_gemini_* in mod_settings.toml) -----------------------------
struct Rules {
  int share_pct = 50;      // how much of the damage taken the other one also gets
  int seconds = 45;        // how long a bond between two enemies lasts
  int snap = 4000;         // farther apart than this, a bond snaps (units)
  float shock = 3.0f;      // the death shock's damage
  float sever = 2.0f;      // Sever: the damage to each enemy on the bond
  float damage = 0.25f;    // a direct hit's damage
  int fire_rate = 100;     // %
  int pickup_cells = 1;    // twin cells (one = a clip of two shots) in a pickup
  int pair_immune = 1;     // two enemies: they can't hurt each other
  // An enemy tied to the owner:
  int self_immune = 1;     // they can't hurt the owner
  int self_leech = 50;     // the shield the owner gets, % of the damage they do to the enemy
  int self_echo = 0;       // how much of the enemy's damage reaches the owner, %
  float self_shock = 0.0f; // the shock's damage to the owner when the enemy dies
  int self_seconds = 45;   // how long it lasts
};
inline bool operator==(const Rules& a, const Rules& b) { return std::memcmp(&a, &b, sizeof(Rules)) == 0; }
inline bool operator!=(const Rules& a, const Rules& b) { return !(a == b); }
inline Rules g_rules;

// The host blob: [version], then u16s (big-endian) in the order of Rules; damages x100.
constexpr uint32_t kBlobKey = 0x47454D49;  // "GEMI"
constexpr uint8_t kBlobVersion = 3;
constexpr int kBlobValues = 14;
inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const int values[kBlobValues] = {r.share_pct, r.seconds, r.snap, int(r.shock * 100.0f + 0.5f), int(r.sever * 100.0f + 0.5f),
                                   int(r.damage * 100.0f + 0.5f), r.fire_rate, r.pickup_cells,
                                   r.pair_immune, r.self_immune, r.self_leech, r.self_echo,
                                   int(r.self_shock * 100.0f + 0.5f), r.self_seconds};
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
  *r = {at(0), at(1), at(2), float(at(3)) / 100.0f, float(at(4)) / 100.0f, float(at(5)) / 100.0f, at(6), at(7),
        at(8), at(9), at(10), at(11), float(at(12)) / 100.0f, at(13)};
  return true;
}

// ---- The weapon's functions and ammo --------------------------------------------------
// Both functions are copies of the Phoenix's single shot (weapon 7), with their own names and
// damage. The second one is never fired: it is there for its name, and so that the game takes the
// function button (OwnFunctionButton).
constexpr uint32_t kDefPrimary = 0x14;    // weapondef functions[0]
constexpr uint32_t kDefSecondary = 0x18;  // weapondef functions[1]
constexpr uint32_t kDefAmmo = 0x1C;       // weapondef ammos[0]
constexpr uint32_t kFuncSize = 0x70;
constexpr uint32_t kFuncName = 0x04;      // u16 text id
constexpr uint32_t kFuncDamage = 0x1C;    // f32
inline uint32_t g_func_bind = 0, g_func_sever = 0;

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
  g_func_sever = copy(kDefSecondary, kTextSever);
}

// The rules' damage, into both functions (each frame).
inline void ApplyDamage(uint8_t* base) {
  for (const uint32_t func : {g_func_bind, g_func_sever}) {
    if (func) pl::StoreF32(base, func + kFuncDamage, g_rules.damage);
  }
}

// Its ammo: a type of its own, so no crate and no other gun's ammo refills it. AMMOTYPE 0x1C is
// used by no weapon (N64 AMMOTYPE_1C), and it is meant to be scarce: no crates.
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
  std::string a, b;       // the two bound fighters. a: the amber end, the owner's own until they hit a
                          // second enemy. b: the cyan one, the first enemy hit
  float left60 = 0.0f;    // 60ths of a second left
  float age60 = 0.0f;     // since it was tied: the cord shows for a moment
  float struck60[2] = {}; // a, b: an echo has just hit them, 60ths left of their mark's swelling
  std::map<std::string, float> silent60;  // the players on it that other PCs run: since their last sign of life
  std::set<std::pair<std::string, uint16_t>> dealt;  // the echoes already dealt here (whose, number)

  bool Self() const { return owner == a; }  // its owner is one of the two
  bool Has(const std::string& who) const { return who == a || who == b; }
  const std::string& Other(const std::string& who) const { return who == a ? b : a; }
  void Struck(const std::string& who) { struck60[who == a ? 0 : 1] = kStruck60; }
  // Whose kill it is when this bond kills `victim`: its owner's; an owner dying of their own
  // bond gives it to the one they tied themselves to.
  const std::string& Credit(const std::string& victim) const { return victim == owner ? Other(victim) : owner; }
  static constexpr float kStruck60 = 24.0f;
};
// A player who leaves the match keeps their body and their player number on the other PCs, so a bond
// would never notice. Each player on a bond (or owning one) sends a sign of life every kHereEvery60;
// after kLeft60 of silence they count as gone. An owner gets longer: every PC judges that by itself.
constexpr float kHereEvery60 = 60.0f, kLeft60 = 300.0f, kOwnerLeft60 = 480.0f;
inline float g_here60 = 0.0f;                           // since this PC's player last sent theirs

inline std::map<std::string, Bond> g_bonds;             // by owner, the same on every PC
inline std::map<std::string, uint16_t> g_last_bond;     // by owner: the last one heard of
// With lag, messages overtake each other: is this bond later than all of its owner's heard of so far?
inline bool Newer(const std::string& owner, uint16_t id) {
  const auto last = g_last_bond.find(owner);
  return last == g_last_bond.end() || int16_t(uint16_t(id - last->second)) > 0;  // (the count may wrap round)
}

inline Bond* BondOf(const std::string& who) {
  for (auto& [owner, bond] : g_bonds) {
    if (bond.Has(who)) return &bond;
  }
  return nullptr;
}

// What is left of a bond that ended in a shock, until the shock arrives. A death's runs from the
// dead one to the other, a severed bond's from the middle to both ends.
struct Shock {
  Bond bond;
  std::string dead;       // empty = severed
  pl::Vec from{};         // where the dead one fell (they may respawn before it arrives), or the middle
  float age60 = 0.0f;

  float Arrives60() const { return dead.empty() ? kSever60 : kShock60; }
  // Is this one of the two hit by it? A severed bond never shocks its owner.
  bool Hits(const std::string& who) const { return dead.empty() ? bond.Has(who) && who != bond.owner : who == bond.Other(dead); }
};
inline std::vector<Shock> g_shocks;

// A Bind hit on this PC's own shots (its player's, and on the host the simulants').
struct Hit {
  int attacker = -1, victim = -1;  // multiplayer numbers on this PC
};
inline std::vector<Hit> g_hits;
inline bool g_dealing = false;  // an echo or a shock is being dealt (PdGeminiDamage)
inline bool g_sever = false;    // this PC's player pressed the function button

// Finds the function button: the game keeps "2nd function" as a bit of the player's settings, and
// this is called with it just before the gun reads it. The bit is taken back every time, so the gun
// never changes its function, and finding it set means the button was just pressed. `held`: the gun
// was in hand before this frame too (else the bit is only an older choice).
inline void OwnFunctionButton(uint8_t* bits, uint8_t bit, bool held, bool mine) {
  if ((*bits & bit) && held && mine) g_sever = true;
  *bits &= uint8_t(~bit);
}

// Who last hurt a bound fighter, noted on the PC that runs them just before the damage lands:
// a drop seen within kBlame60 of it is theirs (the shield an owner gets for hurting the enemy tied to them).
struct Blame {
  std::string attacker;
  float at60 = 0.0f;  // g_clock60 then
};
constexpr float kBlame60 = 10.0f;
inline std::map<std::string, Blame> g_blame;  // by victim
constexpr float kMostShield = 8.0f;           // a full shield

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
inline float g_clock60 = 0.0f;              // real time: turns the twist
inline float g_mark_size = 1.0f;            // the marks over the heads (pd_gemini_mark_size, this PC's own setting)
constexpr float kFlash60 = 30.0f;           // the cord shows for this long after a bond is tied

// A shot that a bond's immunity stopped: a spark of both colours on whoever it hit.
struct Stopped {
  std::string who;
  float age60 = 0.0f;
};
constexpr float kStopped60 = 14.0f;
inline std::vector<Stopped> g_stopped;
inline void NoteStopped(const std::string& who) {
  for (const Stopped& s : g_stopped) {
    if (s.who == who && s.age60 < 5.0f) return;  // an automatic gun: not one for each bullet
  }
  if (g_stopped.size() < 16) g_stopped.push_back({who});
}

// A shot of Gemini's: two sparks, amber and cyan, wind round each other from the muzzle to
// where it hit, leave a fading trail, and open into a ring there. The game makes a tracer beam
// for every shot it shows (anyone's, on every PC): PdHookBeamCreate notes its two ends
// here, and PdHookBeamColour hides the game's own.
struct Shot {
  pl::Vec from{}, to{};
  float age60 = 0.0f;
};
constexpr size_t kShotsMost = 8;
constexpr float kShotSpeed = 110.0f;        // units a 60th
constexpr float kShotFlight60 = 9.0f;       // but never longer than this on its way
constexpr float kShotFade60 = 20.0f;        // the trail and the ring after it arrived
inline std::vector<Shot> g_shots;
inline void NoteShot(const pl::Vec& from, const pl::Vec& to) {
  for (const Shot& s : g_shots) {           // one shot fills two beams (its hand's, its fireslot's)
    if (s.age60 < 1.0f && std::abs(s.to.x - to.x) + std::abs(s.to.y - to.y) + std::abs(s.to.z - to.z) < 5.0f) return;
  }
  if (g_shots.size() >= kShotsMost) g_shots.erase(g_shots.begin());
  g_shots.push_back({from, to});
}

// The HUD line by the ammo (perfect_dark_app.h DrawGemini), written by the game thread each frame.
struct Hud {
  std::vector<std::pair<std::string, uint32_t>> words;  // each with its colour; none = no line
  bool holds = false;     // this PC's player has the gun in hand
  bool close = false;     // the bond is about to snap: the line blinks
};
inline std::mutex g_hud_mutex;
inline Hud g_hud;
inline std::string g_hud_note;        // for a moment instead of the line ("BOND SNAPPED")
inline float g_hud_note60 = 0.0f;
// The picture's edges light up (left amber, right cyan) when an echo or a shock hits this PC's
// player: 1 = full, fades out.
inline float g_hud_flash = 0.0f;
inline void Flash(float strength) {
  std::lock_guard lock(g_hud_mutex);
  g_hud_flash = std::max(g_hud_flash, strength);
}
inline void Note(const std::string& text) {
  std::lock_guard lock(g_hud_mutex);
  g_hud_note = text;
  g_hud_note60 = 120.0f;
}

inline void Reset() {
  g_bonds.clear();
  g_last_bond.clear();
  g_shocks.clear();
  g_stopped.clear();
  g_sever = false;
  g_lives.clear();
  g_hits.clear();
  g_blame.clear();
  g_shots.clear();
  std::lock_guard lock(g_hud_mutex);
  g_hud = {};
  g_hud_note60 = g_hud_flash = 0.0f;
}

// ---- Messages ------------------------------------------------------------------------
enum Kind : uint8_t { kBond = 1, kEcho = 2, kSever = 3, kEnd = 4, kDeath = 5, kLeech = 6, kHere = 7 };
enum Why : uint16_t { kTimeUp = 0, kSnapped = 1, kGone = 2 };  // an End's `number`

struct Message {
  uint8_t kind = 0;
  uint16_t bond = 0;      // Bond::id
  std::string owner;      // the bond's owner
  std::string a, b;       // Bond: the two fighters. Echo: a = who was hurt, b = who gets the echo.
                          // Death: a = who died, b = the other
                          // Leech: a = who was hurt (the partner), b = who gets the shield (the owner)
                          // Here: a = whose sign of life
  uint16_t number = 0;    // Echo, Leech: its number, counted by the PC that runs `a`. End: why
  float value = 0.0f;     // Bond: seconds. Echo: the damage. Leech: the shield
  float waited60 = 0.0f;  // (not sent) here before its bond's own message: for how long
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

constexpr float kWaitMost60 = 120.0f;  // Message::waited60
inline std::vector<Message> g_inbox;  // received, waiting for this frame's PdGeminiTick

}  // namespace pd::gemini
