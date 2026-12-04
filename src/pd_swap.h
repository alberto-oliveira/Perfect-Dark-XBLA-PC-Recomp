// Perfect Dark XBLA PC Recomp - the swap gun (working name "Transposer").
//
// A gun that swaps places:
//   - Primary: a crossbow bolt. A bolt that hits a player "tags" them (it stays lodged in
//     them, as a crossbow bolt does).
//   - Secondary, "Swap": a countdown starts (2 s by default). Both players see it, and the
//     target sees where the shooter is. When it runs out, the target drops their gun and
//     the two players change places. The target is turned around (with a frame of static);
//     the shooter faces where the target was looking. The target's dropped gun is left
//     where the shooter lands, ready to be picked up ("pickpocket").
//   - Counterplay: if the shooter (or the target) dies during the countdown, nothing happens.
//   - Translocator: with no player tagged, the secondary takes the shooter to their newest
//     bolt stuck in a wall or floor (after a shorter countdown).
//   - Swap credit: if the target dies within a few seconds of the swap (a fall, someone
//     else's shot, their own explosion), the shooter gets the kill.
//
// A custom weapon (pd_custom_weapons.h): the crossbow underneath (its bolt, ammo and
// animations), drawn as the Callisto NTG, with the remote mine's Detonate as its
// secondary function (pd_custom_weapons.h kFuncMineDetonate).
//
// How it works online. Each PC moves only its own player (a player's position comes from
// its own PC), so a swap is two teleports: the shooter's PC moves the shooter to where it
// sees the target, and the target's PC moves the target to where it sees the shooter, both
// when their own countdown ends. Both PCs must therefore know about the tag and the press:
//   - The tag. A bolt's hit is decided on the shooter's PC (chr_damage), which sends the
//     player hit to every PC (sub_822ABD68). The message has only a few flag bits
//     (docs/research/custom-weapons.md, "Swap gun"): disarm (1 bit) and a blur code
//     (2 bits). Chronos already uses "disarm + blur code 1-3", and an Unarmed disarm punch
//     sends "disarm + 0". A swap bolt's hit is sent as "disarm + 0" too; the target's PC
//     tells it from a punch by the attacker's weapon (a swap gun holder cannot punch).
//     The target's PC notes the tag and clears the disarm flag before the game reads it.
//   - The press. The secondary is the remote mine's Detonate: pressing it calls
//     sub_8220D220(player), which sets the player's bit in g_PlayersDetonatingMines. Every
//     PC replays a remote player's press through the same function. A hook there (on
//     every PC) notes the press of a swap gun holder and leaves the mine bit unset, so the
//     holder's remote mines don't blow up.
//
// Player numbers: each PC numbers the players itself, with its own player first (0), so
// "player 2" means different players on different PCs. Every number in this file is this
// PC's numbering (the hit message and the press arrive in it). Simulants are 8 and up
// (multiplayer chr numbers, pd_chr.h).
//
// Header-only, C++17. The game glue (settings, hooks, the teleports) is in main.cpp and
// perfect_dark_hooks.cpp; the hook sites in perfect_dark_config.toml, "Swap gun".
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "pd_chr.h"
#include "pd_player.h"

namespace pd::swap {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x50;        // the custom weapon's number (pd_custom_weapons.h)
constexpr uint8_t kWeaponCrossbow = 27;  // its base weapon
constexpr uint8_t kWeaponCallisto = 12;  // its look
constexpr uint8_t kWeaponBolt = 86;      // a crossbow bolt's own weapon number (its gset)

// Player fields (XBLA).
constexpr uint32_t kPlayerIsDead = 224;   // s32 isdead
constexpr uint32_t kPlayerWeapon = 5544;  // s8 the weapon held
constexpr uint32_t kPlayerVisionMode = 16;  // u16 visionmode (3 = one frame of static)
constexpr uint32_t kGVarsMpRunning = pl::kGVars + 1336;  // s32 g_Vars.normmplayerisrunning
constexpr uint32_t kClockFreal = pl::kGVars + 76;         // f32 lvupdate60freal: 60ths of a second this frame

// The chr fields player_die reads to credit a kill (N64 chrdata, the same offsets on XBLA:
// player_die sub_820FE100 reads them): the last shooter's player number, and a timer that
// must be above 0 for it to count. The game never sets them in multiplayer.
constexpr uint32_t kChrLastShooter = 236;  // s16
constexpr uint32_t kChrTimeShooter = 238;  // s16

// ---- Rules (the host's online) ----------------------------------------------------------

struct Rules {
  float countdown = 2.0f;      // seconds from the press to the swap
  int32_t blur = 1200;         // the target's blur during the countdown (0-5000)
  bool disarm = true;          // the target drops their gun just before the swap
  bool turnaround = true;      // the target is turned around after the swap
  float anchor_delay = 1.0f;   // translocator: seconds from the press to the jump (0 = no translocator)
  float credit_window = 5.0f;  // swap credit: seconds after a swap the shooter gets the target's death (0 = off)
  int32_t power = 100;         // the bolt's damage, % (pd_weapon_tuning.h)
  int32_t fire_rate = 100;     // how soon it fires again, %
  int32_t clip = 0;            // its clip (0 = the crossbow's)
};
inline Rules g_rules;

inline bool operator!=(const Rules& a, const Rules& b) {
  return a.countdown != b.countdown || a.blur != b.blur || a.disarm != b.disarm || a.turnaround != b.turnaround ||
         a.anchor_delay != b.anchor_delay || a.credit_window != b.credit_window || a.power != b.power ||
         a.fire_rate != b.fire_rate || a.clip != b.clip;
}

// The host blob (as the other custom weapons'): [version], then u16s (big-endian):
// countdown x10, blur, disarm (0/1), turnaround (0/1), anchor delay x10, credit window
// x10, power %, fire rate %, clip.
constexpr uint32_t kBlobKey = 0x53574150;  // "SWAP"
constexpr uint8_t kBlobVersion = 1;
constexpr int kBlobValues = 9;

inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const int32_t values[] = {int32_t(r.countdown * 10.0f + 0.5f), r.blur, r.disarm ? 1 : 0, r.turnaround ? 1 : 0,
                            int32_t(r.anchor_delay * 10.0f + 0.5f), int32_t(r.credit_window * 10.0f + 0.5f),
                            r.power, r.fire_rate, r.clip};
  std::vector<uint8_t> blob{kBlobVersion};
  for (const int32_t v : values) {
    const uint32_t u = uint32_t(std::clamp(v, 0, 0xFFFF));
    blob.push_back(uint8_t(u >> 8));
    blob.push_back(uint8_t(u));
  }
  return blob;
}
inline bool DecodeBlob(const std::vector<uint8_t>& blob, Rules* r) {
  if (blob.size() < 1 + kBlobValues * 2 || blob[0] != kBlobVersion) return false;
  auto at = [&](int i) { return int32_t((blob[1 + i * 2] << 8) | blob[2 + i * 2]); };
  r->countdown = float(at(0)) / 10.0f;
  r->blur = at(1);
  r->disarm = at(2) != 0;
  r->turnaround = at(3) != 0;
  r->anchor_delay = float(at(4)) / 10.0f;
  r->credit_window = float(at(5)) / 10.0f;
  r->power = at(6);
  r->fire_rate = at(7);
  r->clip = at(8);
  return true;
}

// ---- Its secondary: "Swap" -------------------------------------------------------------

// The secondary is a copy of the remote mine's Detonate (pd_custom_weapons.h
// kFuncMineDetonate: the same special function, so pressing it still calls sub_8220D220),
// named "Swap" through a borrowed text: L_GUN_141, the Data Uplink's "Connect" (solo only).
constexpr uint16_t kTextSwap = 0x4C8D;
inline const char* const kSwapName = "Swap";
// The primary (the crossbow's "Sedate" bolt) is renamed "Tag": its own copy, named through
// L_GUN_140, the "Jamming Device" (solo only).
constexpr uint16_t kTextTag = 0x4C8C;
inline const char* const kTagName = "Tag";
constexpr uint32_t kDefPrimary = 0x14;      // weapondef functions[0]
constexpr uint32_t kFuncCopySize = 0x70;    // struct funcdef_shootprojectile is 0x62 bytes
constexpr uint32_t kDefSecondary = 0x18;    // weapondef functions[1]
constexpr uint32_t kSpecialSize = 0x20;     // struct funcdef_special
constexpr uint32_t kFuncName = 0x04;        // u16 its name's text id

// Gives the swap gun its own copy of Detonate, named Swap, and of the bolt, named Tag (once,
// at install; before pd_weapon_tuning.h's OwnFunction, which then keeps this copy).
template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t bolt = def ? pl::LoadU32(base, def + kDefPrimary) : 0;
  const uint32_t tag = bolt ? alloc(kFuncCopySize) : 0;
  if (tag) {
    std::memcpy(base + tag, base + bolt, kFuncCopySize);
    base[tag + kFuncName] = uint8_t(kTextTag >> 8);
    base[tag + kFuncName + 1] = uint8_t(kTextTag);
    pl::StoreU32(base, def + kDefPrimary, tag);
  }
  const uint32_t detonate = def ? pl::LoadU32(base, def + kDefSecondary) : 0;
  const uint32_t swap = detonate ? alloc(kSpecialSize) : 0;
  if (!swap) return;
  std::memcpy(base + swap, base + detonate, kSpecialSize);
  base[swap + kFuncName] = uint8_t(kTextSwap >> 8);
  base[swap + kFuncName + 1] = uint8_t(kTextSwap);
  pl::StoreU32(base, def + kDefSecondary, swap);
}

// The colour laid over the swap gun's bolts (as the Detonator's are red): cyan.
constexpr uint32_t kBoltTint = 0x40E0FF;
constexpr uint32_t kBoltTintStrength = 200;  // of 255

// ---- Bolts ------------------------------------------------------------------------------

// The swap gun's bolts, by object (every PC makes its own copy of each bolt when it replays
// the shot). Filled where the Detonator's are (main.cpp PdXbowBoltCreated). A bolt's hit
// carries the bolt's own gset (weapon 86), which is the object's +92 (pd_crossbow.h
// kObjWeaponNum): the hit's gset - 92 is the bolt. Emptied at each stage start.
inline std::set<uint32_t> g_bolts;

// ---- Who holds it -----------------------------------------------------------------------

// True if player `n` (this PC's numbering) holds the swap gun now.
inline bool Holds(const uint8_t* base, int n) {
  if (n < 0 || n > 7) return false;
  const uint32_t player = pl::Player(base, n);
  return player && base[player + kPlayerWeapon] == kWeapon;
}

// When each player was last seen holding it (level frame + 1; 0 = never this match), so a
// bolt still flying after its shooter switched weapon still counts.
inline uint32_t g_held_frame[8] = {};
constexpr uint32_t kHeldGraceFrames = 180;  // 3 s

inline bool HeldRecently(const uint8_t* base, int n, uint32_t frame) {
  if (Holds(base, n)) return true;
  if (n < 0 || n > 7 || g_held_frame[n] == 0) return false;
  return frame + 1 - g_held_frame[n] <= kHeldGraceFrames;
}

// ---- Tags -------------------------------------------------------------------------------

// The shooter's side: whom this PC's player tagged last (-1 = nobody), and when (level frame).
inline int g_my_target = -1;
inline uint32_t g_my_target_frame = 0;

// The target's side: which players have tagged this PC's player (by attacker number; 0 = no tag).
inline uint32_t g_tagged_by[16] = {};

// Simulants (the host moves them): which players tagged each simulant, by simulant (its
// number - 8) and attacker. Each player has one tag at a time: a new tag by the same
// attacker replaces it (ForgetBotTags).
inline uint32_t g_bot_tagged_by[8][16] = {};
inline void ForgetBotTags(int attacker) {
  if (attacker < 0 || attacker >= 16) return;
  for (auto& row : g_bot_tagged_by) row[attacker] = 0;
}

// The translocator: this PC's player's newest bolt stuck in a wall or floor (0 = none), and
// the frame it landed. Found each frame among this PC's copies of its own bolts (its own
// copy is the one that counts: only this PC moves this player).
inline uint32_t g_anchor = 0;
inline uint32_t g_anchor_frame = 0;

// ---- Swaps under way ----------------------------------------------------------------------

// A countdown this PC runs. `shooter`/`target` in this PC's numbering. This PC's player (0)
// is one of them, or the target is a simulant (8 and up) this PC (the host) moves. An
// anchor jump has no target (-1).
struct Pending {
  int shooter = -1;
  int target = -1;
  bool anchor = false;     // a translocator jump to g_anchor
  float left60 = 0.0f;     // 60ths of a second left
  bool disarmed = false;   // the target's disarm is done (a few frames before the swap)
  // Where the other player is, followed every frame until the swap. Both PCs teleport when
  // their own countdown ends, but they heard the press at slightly different times: the PC
  // that swaps second may already see the other player at their NEW place (the other PC
  // swapped first). So once the other player jumps more than kJump in one frame (their
  // teleport), the place seen just before is kept (`frozen`).
  pl::Vec other_pos{};
  int16_t other_room = -1;
  float other_theta = 0.0f;
  bool seen = false;
  bool frozen = false;
};
// Units in one frame that mean a teleport, not a walk. Another PC's player moves smoothly
// towards each new position it sends, so a teleport shows as a few big steps (test swap-r1:
// a 283-unit jump arrived in steps, none of them 200); running is well under 20 a frame.
constexpr float kJump = 40.0f;
inline std::vector<Pending> g_pending;
constexpr float kDisarmLead60 = 6.0f;  // the disarm comes this many 60ths before the swap

// The swap credit: on the target's PC, after a swap, which player gets this PC's player's
// death (-1 = none) and for how long.
inline int g_credit_to = -1;
inline float g_credit_left60 = 0.0f;

// ---- The HUD (drawn on the UI thread: perfect_dark_app.h DrawSwap) ----------------------

// The countdown box: seconds left (0 = none), and whether this PC's player is the target.
inline std::atomic<float> g_hud_seconds{0.0f};
inline std::atomic<bool> g_hud_target{false};
inline std::atomic<bool> g_hud_anchor{false};
// The shooter's "TAGGED <name>" box (this PC's player holds the gun and has a tag).
inline std::atomic<bool> g_hud_tagged{false};
// Names for the boxes, and the marker on the shooter for the target (as the Chameleon's).
inline std::mutex g_hud_mutex;
inline std::string g_hud_other_name;   // under g_hud_mutex: the other player in the countdown
inline std::string g_hud_tagged_name;  // under g_hud_mutex: whom this PC's player tagged
inline bool g_hud_mark = false;        // under g_hud_mutex: a marker on the shooter
inline float g_hud_mark_x = 0, g_hud_mark_y = 0, g_hud_mark_metres = 0;  // as pd::cham::Marker
inline bool g_hud_mark_behind = false;

// ---- The rules of a press -------------------------------------------------------------

// Whether player `n` is alive (this PC's view of it).
inline bool PlayerAlive(const uint8_t* base, int n) {
  if (n < 0 || n > 7) return false;
  const uint32_t player = pl::Player(base, n);
  return player && pl::LoadU32(base, player + kPlayerIsDead) == 0;
}

// The same for a player (0-7) or a simulant (8 and up).
inline bool Alive(const uint8_t* base, int n) {
  if (n < 8) return PlayerAlive(base, n);
  const uint32_t chr = pd::chr::ChrOfMpNumber(base, n);
  return chr && !pd::chr::IsDown(base, chr);
}

inline Pending NewPending(int shooter, int target, bool anchor, float seconds) {
  Pending p;
  p.shooter = shooter;
  p.target = target;
  p.anchor = anchor;
  p.left60 = seconds * 60.0f;
  return p;
}

// Player `shooter` pressed Swap (this PC saw it: its own press or a replayed one). Starts
// this PC's part of it, if this PC's player is in it. Returns a short description for the
// log ("" = nothing for this PC). `frame` is the level frame.
inline std::string OnPress(const uint8_t* base, int shooter, uint32_t frame) {
  if (shooter == 0) {
    // This PC's player pressed: the newest of its tag (on a live target) and its anchor.
    const bool tag = g_my_target >= 0 && Alive(base, g_my_target);
    const bool anchor = g_anchor != 0 && g_rules.anchor_delay > 0.0f;
    if (tag && (!anchor || g_my_target_frame >= g_anchor_frame)) {
      g_pending.push_back(NewPending(0, g_my_target, false, g_rules.countdown));
      const int target = g_my_target;
      g_my_target = -1;
      return "swap with player " + std::to_string(target);
    }
    if (anchor) {
      g_pending.push_back(NewPending(0, -1, true, g_rules.anchor_delay));
      return "jump to the anchor bolt";
    }
    return "";
  }
  // Another player pressed: this PC's player is their target if they tagged it.
  if (shooter < 16 && g_tagged_by[shooter] != 0 && PlayerAlive(base, 0)) {
    g_tagged_by[shooter] = 0;
    g_pending.push_back(NewPending(shooter, 0, false, g_rules.countdown));
    return "swapped by player " + std::to_string(shooter);
  }
  // ... or, on the host, a simulant they tagged: the host moves the simulant.
  if (shooter < 16 && pd::chr::RunsSimulants(base)) {
    for (int b = 0; b < 8; ++b) {
      if (!g_bot_tagged_by[b][shooter] || !Alive(base, 8 + b)) continue;
      ForgetBotTags(shooter);
      g_pending.push_back(NewPending(shooter, 8 + b, false, g_rules.countdown));
      return "swaps simulant " + std::to_string(b);
    }
  }
  return "";
}

// Forgets everything (no match, or a new stage).
inline void Reset() {
  g_bolts.clear();
  std::fill(std::begin(g_held_frame), std::end(g_held_frame), 0u);
  g_my_target = -1;
  std::fill(std::begin(g_tagged_by), std::end(g_tagged_by), 0u);
  for (auto& row : g_bot_tagged_by) std::fill(std::begin(row), std::end(row), 0u);
  g_anchor = 0;
  g_anchor_frame = 0;
  g_pending.clear();
  g_credit_to = -1;
  g_credit_left60 = 0.0f;
  g_hud_seconds = 0.0f;
  g_hud_tagged = false;
}

}  // namespace pd::swap
