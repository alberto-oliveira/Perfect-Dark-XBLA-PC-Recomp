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

// The aibot of a chr, 0 for a player.
inline uint32_t AibotOf(const uint8_t* base, uint32_t chr) { return chr ? pl::LoadU32(base, chr + kChrAibot) : 0; }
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

// One line describing simulant n: position, weapon and function, clip, damage taken, blur.
inline std::string DescribeBot(const uint8_t* base, int n) {
  const uint32_t chr = Bot(base, n);
  const uint32_t prop = PropOfChr(base, chr);
  if (!prop) return "no bot " + std::to_string(n);
  const uint32_t aibot = AibotOf(base, chr);
  const pl::Vec pos = pl::LoadVec(base, prop + pl::kPropPos);
  char text[256];
  std::snprintf(text, sizeof(text),
                "bot %d (chr %08X) at %.1f %.1f %.1f weapon %d %s clip %d/%d damage %.2f blur %d", n, chr, pos.x,
                pos.y, pos.z, int(pl::LoadU32(base, aibot + kAibotWeapon)),
                (base[aibot + kAibotFlags] & kAibotSecondary) ? "secondary" : "primary",
                int(pl::LoadU32(base, aibot + kAibotLoadedAmmo)), int(pl::LoadU32(base, aibot + kAibotLoadedAmmo + 4)),
                pl::LoadF32(base, chr + kChrDamage), int(pl::LoadS16(base, chr + kChrBlur)));
  return text;
}

// ---- Test tools: a simulant made to hold one weapon (TEMP_BOTS) ----------------------
//
// `botgive <bot> <weapon> [function]` gives a simulant a weapon and makes it hold it:
// its weapon choice (botinv_tick) is skipped while g_forced[n] is set
// (PdHookBotInvTick), so it keeps firing that weapon at whoever it attacks.
struct Forced {
  int weapon = 0;  // 0 = not forced
  int function = 0;
};
inline Forced g_forced[8];

inline bool IsForced(const uint8_t* base, uint32_t chr) {
  const int n = BotNumber(base, chr);
  return n >= 0 && n < 8 && g_forced[n].weapon != 0;
}

}  // namespace pd::chr
