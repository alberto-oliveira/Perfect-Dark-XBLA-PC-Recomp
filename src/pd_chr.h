// Characters that are not players: the multiplayer simulants (bots).
//
// In a multiplayer match the game keeps every character, players first and then the
// simulants, in g_MpAllChrPtrs (mp_chr_to_chrindex, sub_821CF108, loops over it). A
// simulant is a chr with an aibot (chr+724): the bot's brain, the N64 `struct aibot`
// (the offsets below are the N64's and were checked in bot_tick_unpaused/chr_shoot).
//
// Simulants live on the host: the host runs their AI and shots (bot_tick sub_820C9150,
// chr_shoot sub_8212EEF0), the joined PCs show copies.
//
// Header-only, like pd_player.h.
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

#include <rex/kernel/xam/netplay.h>

#include "pd_player.h"

namespace pd::chr {

namespace pl = pd::player;

constexpr uint32_t kMpNumChrs = 0x826414F4;     // s32 g_MpNumChrs
constexpr uint32_t kMpAllChrPtrs = 0x826418C0;  // chrdata* g_MpAllChrPtrs[], players then simulants
constexpr int kMaxMpChrs = 16;                  // 8 players + 8 simulants

// chrdata
constexpr uint32_t kChrProp = 28;     // the chr's prop (its position at prop+8)
constexpr uint32_t kChrDamage = 256;  // f32 damage taken (0x100)
constexpr uint32_t kChrBlur = 728;    // s16 blurdrugamount (dizziness)
constexpr uint32_t kChrAibot = 724;   // the aibot, 0 for a player or a solo guard

// aibot (N64 struct aibot)
constexpr uint32_t kAibotAmmoHeld = 28;     // s32* ammoheld[ammo type]
constexpr uint32_t kAibotWeapon = 32;       // s32 the weapon held
constexpr uint32_t kAibotLoadedAmmo = 36;   // s32 loadedammo[2] (one per hand)
constexpr uint32_t kAibotFlags = 76;        // u8: 0x80 inhill, 0x40 melee, 0x20 gunfunc (secondary)
constexpr uint8_t kAibotSecondary = 0x20;

// How many characters the match has (players and simulants).
inline int ChrCount(const uint8_t* base) {
  const int32_t n = int32_t(pl::LoadU32(base, kMpNumChrs));
  return n < 0 ? 0 : (n > kMaxMpChrs ? kMaxMpChrs : n);
}

// Does this PC run the simulants (each frame's work on them)? The host does, and so does
// a PC playing alone; a joined PC only shows them (the host sends where they are). It
// stays "joined" for the whole level: when the host leaves, a joined PC stops being in
// a joined session while it still tears the level down, and its simulants' chrs are
// stale by then (reading their aibots crashed: 0x0E000390, December 2026).
inline bool RunsSimulants(const uint8_t* base) {
  static uint32_t last_frame = 0;
  static bool joined_this_level = false;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) joined_this_level = false;  // a new level started
  last_frame = frame;
  if (rex::kernel::xam::netplay::IsJoinedSession()) joined_this_level = true;
  return !joined_this_level;
}

// A pointer the game could have allocated: its heaps start at 0x40000000 (simulants'
// chrs sit around 0x40DE0000), and its own data is in its image, from 0x82000000. Nothing is
// between 0x80000000 and that. Freed chrs hold garbage such as 0x00400000 or 0x8100FFFC.
inline bool Plausible(uint32_t p) { return p >= 0x40000000u && p < 0xA0000000u && (p < 0x80000000u || p >= 0x82000000u); }

// Is `prop` one of the game's props? They are the entries of one array (g_Vars.maxprops and
// g_Vars.props), so this holds for no garbage, and what it lets through can be read.
constexpr uint32_t kVarsMaxProps = 1368, kVarsProps = 1372, kPropSize = 92;
inline bool IsProp(const uint8_t* base, uint32_t prop) {
  const uint32_t first = pl::LoadU32(base, pl::kGVars + kVarsProps), count = pl::LoadU32(base, pl::kGVars + kVarsMaxProps);
  if (!Plausible(first) || count > 10000u || prop < first) return false;
  const uint32_t from_first = prop - first;
  return from_first % kPropSize == 0 && from_first / kPropSize < count;
}

// Is `chr` a live chr? When a match ends (the host ends it, or a player leaves) the game
// frees the chrs while g_MpAllChrPtrs still lists them for a few frames; reading a freed
// simulant's aibot crashed both the host and the clients (December 2026). A live chr's
// prop points back at it (prop+4). (A freed chr's prop can be any number: IsProp.)
inline bool IsLiveChr(const uint8_t* base, uint32_t chr) {
  if (!Plausible(chr)) return false;
  const uint32_t prop = pl::LoadU32(base, chr + kChrProp);
  return IsProp(base, prop) && pl::LoadU32(base, prop + 4) == chr;
}

// The aibot of a chr, 0 for a player (or a chr that is no longer live).
inline uint32_t AibotOf(const uint8_t* base, uint32_t chr) {
  if (!IsLiveChr(base, chr)) return 0;
  const uint32_t aibot = pl::LoadU32(base, chr + kChrAibot);
  return Plausible(aibot) ? aibot : 0;
}
inline bool IsBot(const uint8_t* base, uint32_t chr) { return AibotOf(base, chr) != 0; }

// The n-th simulant's chr (0 = the first one), or 0 when there are fewer.
inline uint32_t Bot(const uint8_t* base, int n) {
  if (n < 0) return 0;
  for (int i = 0; i < ChrCount(base); ++i) {
    const uint32_t chr = pl::LoadU32(base, kMpAllChrPtrs + uint32_t(i) * 4);
    if (IsBot(base, chr) && n-- == 0) return chr;
  }
  return 0;
}

// Which simulant a chr is (0 = the first), or -1 if it is not one.
inline int BotNumber(const uint8_t* base, uint32_t chr) {
  for (int n = 0;; ++n) {
    const uint32_t bot = Bot(base, n);
    if (!bot) return -1;
    if (bot == chr) return n;
  }
}

inline uint32_t PropOfChr(const uint8_t* base, uint32_t chr) { return chr ? pl::LoadU32(base, chr + kChrProp) : 0; }

// A chr dying or dead (chr+7 actiontype: N64 ACT_DIE 4, ACT_DEAD 5) is not hit by our tests.
constexpr uint32_t kChrActionType = 7;
inline bool IsDown(const uint8_t* base, uint32_t chr) {
  const int8_t action = int8_t(base[chr + kChrActionType]);
  return action == 4 || action == 5;
}

// A simulant's body, for our own hit tests (a vertical capsule like a player's in
// pd_ricochet.h): from its feet (chr+0xB8 ground) up to its height (chr+0x28), at its
// prop's x/z. Out-of-range values fall back to a standing player's size.
constexpr uint32_t kChrHeight = 0x28;
constexpr uint32_t kChrGround = 0xB8;
inline void BotBody(const uint8_t* base, uint32_t chr, pl::Vec* feet, pl::Vec* head) {
  const pl::Vec at = pl::LoadVec(base, PropOfChr(base, chr) + pl::kPropPos);
  float ground = pl::LoadF32(base, chr + kChrGround);
  float height = pl::LoadF32(base, chr + kChrHeight);
  if (!(ground > at.y - 400.0f && ground <= at.y)) ground = at.y - 100.0f;
  if (!(height > 50.0f && height < 400.0f)) height = 185.0f;
  *feet = {at.x, ground, at.z};
  *head = {at.x, ground + height, at.z};
}

// ---- Multiplayer numbers ------------------------------------------------------------
//
// The player-hit message (chr_damage's send sub_822ABD68, the replay sub_821274A0) names
// the attacker and the victim by their multiplayer number: players 0-7, simulants 8 and
// up (8 + the simulant's config slot; the same on every PC). Each chr's config is in
// g_MpAllChrConfigPtrs (0x82642030, parallel to g_MpAllChrPtrs): a player config (216
// bytes each at 0x82641950) or a simulant config (116 bytes each at 0x826414F8). This is
// how mp_chr_to_config_number sub_821CF188 turns one into the other.
constexpr uint32_t kMpAllChrConfigPtrs = 0x82642030;
constexpr uint32_t kBotConfigs = 0x826414F8;
constexpr uint32_t kBotConfigSize = 116;

// The chr with multiplayer number n, or 0.
inline uint32_t ChrOfMpNumber(const uint8_t* base, int n) {
  if (n < 0 || n >= 16) return 0;
  const uint32_t want = n < 8 ? pl::kConfigs + uint32_t(n) * pl::kConfigSize
                              : kBotConfigs + uint32_t(n - 8) * kBotConfigSize;
  for (int i = 0; i < ChrCount(base); ++i) {
    if (pl::LoadU32(base, kMpAllChrConfigPtrs + uint32_t(i) * 4) == want) {
      return pl::LoadU32(base, kMpAllChrPtrs + uint32_t(i) * 4);
    }
  }
  return 0;
}

// The multiplayer number (above) of the chr at index `i` of g_MpAllChrPtrs, as
// mp_chr_to_chrindex gives it (a thrown object's owner bits: the players first, in this
// PC's numbering, then the simulants). -1 if none.
inline int MpNumberOfChrIndex(const uint8_t* base, int i) {
  if (i < 0 || i >= ChrCount(base)) return -1;
  const uint32_t cfg = pl::LoadU32(base, kMpAllChrConfigPtrs + uint32_t(i) * 4);
  if (cfg >= kBotConfigs && cfg < kBotConfigs + 8 * kBotConfigSize) return 8 + int((cfg - kBotConfigs) / kBotConfigSize);
  return i;  // a player: its chr index is its player number
}

// The other way: the chr index of multiplayer number n (what an explosion's owner and
// player_die_by_shooter's shooter are), or -1.
inline int ChrIndexOfMpNumber(const uint8_t* base, int n) {
  if (n < 8) return n;
  for (int i = 0; i < ChrCount(base); ++i) {
    if (MpNumberOfChrIndex(base, i) == n) return i;
  }
  return -1;
}

// One line describing simulant n: position, weapon and function, clip, damage taken, blur.
inline std::string DescribeBot(const uint8_t* base, int n) {
  const uint32_t chr = Bot(base, n);
  const uint32_t prop = PropOfChr(base, chr);
  if (!prop) return "no bot " + std::to_string(n);
  const uint32_t aibot = AibotOf(base, chr);
  const pl::Vec pos = pl::LoadVec(base, prop + pl::kPropPos);
  char text[256];
  std::snprintf(text, sizeof(text),
                "bot %d (chr %08X) at %.1f %.1f %.1f weapon %d %s clip %d/%d damage %.2f blur %d cloaked %d", n, chr, pos.x,
                pos.y, pos.z, int(pl::LoadU32(base, aibot + kAibotWeapon)),
                (base[aibot + kAibotFlags] & kAibotSecondary) ? "secondary" : "primary",
                int(pl::LoadU32(base, aibot + kAibotLoadedAmmo)), int(pl::LoadU32(base, aibot + kAibotLoadedAmmo + 4)),
                pl::LoadF32(base, chr + kChrDamage), int(pl::LoadS16(base, chr + kChrBlur)),
                (pl::LoadU32(base, chr + 0x14) & 0x20000000) ? 1 : 0);  // chr->hidden CHRHFLAG_CLOAKED
  return text;
}

}  // namespace pd::chr
