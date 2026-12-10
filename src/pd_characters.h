// Character customization: the multiplayer characters' heads and bodies, and the
// simulant configs (docs/plans/character-custom.md).
//
// Head and body mixing. The N64 let any head go on any body (Player Setup >
// Character: a head carousel and a body carousel). The XBLA kept both carousels
// but added a "character group" check, sub_821D6CC0(mpheadnum, mpbodynum): it
// returns 1 when the head and the body belong to the same group (Joanna, Elvis
// and the Maians, Carrington, the generic women, the generic men...). The head
// carousel hides every head of another group, and changing a simulant's body
// resets its head when the groups differ. With pd_mix_heads on, a hook at the
// start of that check answers 1 (perfect_dark_hooks.cpp PdHookMixHeads), so every
// head is offered with every body, as on the N64.
//
// Online, nothing more is needed: the head (+15) and the body (+16) travel as two
// separate fields, for players (sub_821D28A0) and simulants (sub_8228DF58).
//
// Header-only, like pd_handicap.h.
#pragma once

#include <cstdint>
#include <string>

#include "pd_chr.h"
#include "pd_player.h"

namespace pd::characters {

namespace pl = pd::player;

// ---- Addresses (XBLA, checked against the code) ------------------------------------
// Player configs: 8 x 216 bytes (index < 8 = a human); simulant configs: 8 x 116
// bytes. Both start with the N64 mpchrconfig: name (15 bytes, ends with "\n"),
// then the head at +15 and the body at +16.
constexpr uint32_t kPlayerConfigs = 0x82641950;
constexpr uint32_t kPlayerConfigSize = 216;
constexpr uint32_t kBotConfigs = pd::chr::kBotConfigs;  // 0x826414F8
constexpr uint32_t kBotConfigSize = pd::chr::kBotConfigSize;  // 116
constexpr uint32_t kConfigName = 0;
constexpr uint32_t kConfigNameSize = 15;
constexpr uint32_t kConfigHead = 15;  // u8 mpheadnum (an index into g_MpHeads)
constexpr uint32_t kConfigBody = 16;  // u8 mpbodynum (an index into g_MpBodies)
constexpr uint32_t kConfigTeam = 17;
constexpr uint32_t kBotConfigType = 111;        // u8 personality (BOTTYPE_*)
constexpr uint32_t kBotConfigDifficulty = 112;  // u8 0 Meat .. 5 Dark

// g_MpSetup (0x82641898) +22: the u16 slot mask, N64 chrslots: bits 0-3 the local
// players, bit 4 + n = simulant n (mp_create_bot_from_profile sub_821CE8E0 sets it).
constexpr uint32_t kMpSetup = 0x82641898;
constexpr uint32_t kMpSetupSlots = kMpSetup + 22;

// The menus: g_Menus[g_MpPlayerNum] (0x826384B0, 8636 bytes each) +8552 is the
// simulant the Edit Simulant dialog is editing (read by its Difficulty handler
// sub_821D8050).
constexpr uint32_t kMenus = 0x826384B0;
constexpr uint32_t kMenuSize = 8636;
constexpr uint32_t kMenuEditedBot = 8552;
constexpr uint32_t kMpPlayerNum = 0x82641454;

inline uint32_t PlayerConfig(int i) { return kPlayerConfigs + uint32_t(i) * kPlayerConfigSize; }
inline uint32_t BotConfig(int n) { return kBotConfigs + uint32_t(n) * kBotConfigSize; }

inline uint16_t SlotMask(const uint8_t* base) {
  return uint16_t(base[kMpSetupSlots] << 8 | base[kMpSetupSlots + 1]);
}
inline bool BotInUse(const uint8_t* base, int n) { return (SlotMask(base) >> (4 + n)) & 1; }

// The simulant the Edit Simulant dialog is editing.
inline int EditedBot(const uint8_t* base) {
  const uint32_t mpplayer = pl::LoadU32(base, kMpPlayerNum);
  if (mpplayer > 3) return -1;
  const uint32_t n = pl::LoadU32(base, kMenus + mpplayer * kMenuSize + kMenuEditedBot);
  return n < 8 ? int(n) : -1;
}

// A config's name, without its "\n".
inline std::string ConfigName(const uint8_t* base, uint32_t config) {
  std::string name;
  for (uint32_t i = 0; i < kConfigNameSize; ++i) {
    const char c = char(base[config + kConfigName + i]);
    if (c == '\0' || c == '\n') break;
    name += c;
  }
  return name;
}

// One line per character, for the simdump test command and the F3 log:
// "player 0 'Zqhost' head 12 body 3" / "sim 2 'PreySim' head 40 body 7 type 6 diff 2".
inline std::string DescribePlayerConfig(const uint8_t* base, int i) {
  const uint32_t c = PlayerConfig(i);
  return "player " + std::to_string(i) + " '" + ConfigName(base, c) + "' head " +
         std::to_string(base[c + kConfigHead]) + " body " + std::to_string(base[c + kConfigBody]);
}
inline std::string DescribeBotConfig(const uint8_t* base, int n) {
  const uint32_t c = BotConfig(n);
  return "sim " + std::to_string(n) + (BotInUse(base, n) ? "" : " (unused)") + " '" + ConfigName(base, c) +
         "' head " + std::to_string(base[c + kConfigHead]) + " body " + std::to_string(base[c + kConfigBody]) +
         " type " + std::to_string(base[c + kBotConfigType]) + " diff " + std::to_string(base[c + kBotConfigDifficulty]);
}

}  // namespace pd::characters
