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
#include <random>
#include <string>
#include <vector>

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

// ---- The head and body tables ------------------------------------------------------
// g_MpHeads: 4-byte entries {s16 head, u8 feature that unlocks it, pad}, 73 offered.
// g_MpBodies: 8-byte entries {s16 body, s16 name text, s16 default head, u8 feature, pad},
// 61 offered. g_HeadsAndBodies: 20-byte entries, one per head or body model; the XBLA's
// "character group" is 4 bits of its first u16 ((u16 >> 9) & 0xF).
constexpr uint32_t kMpHeads = 0x825DCC08;
constexpr int kMpHeadCount = 73;
constexpr uint32_t kMpBodies = 0x825DCE78;
constexpr int kMpBodyCount = 61;
constexpr uint32_t kHeadsAndBodies = 0x825F53B0;
// challenge_is_feature_unlocked (sub_8219C168): feature 0 is always there, else bit 0 of
// the byte at 0x826382A0 + feature.
constexpr uint32_t kFeatureUnlocked = 0x826382A0;

inline uint16_t LoadU16(const uint8_t* base, uint32_t address) {
  return uint16_t(base[address] << 8 | base[address + 1]);
}
inline int GroupOfModel(const uint8_t* base, uint16_t model) {
  return (LoadU16(base, kHeadsAndBodies + uint32_t(model) * 20) >> 9) & 0xF;
}
inline int HeadGroup(const uint8_t* base, int mphead) {
  return GroupOfModel(base, LoadU16(base, kMpHeads + uint32_t(mphead) * 4));
}
inline int BodyGroup(const uint8_t* base, int mpbody) {
  return GroupOfModel(base, LoadU16(base, kMpBodies + uint32_t(mpbody) * 8));
}
inline bool FeatureUnlocked(const uint8_t* base, uint8_t feature, bool all_unlocked) {
  return feature == 0 || all_unlocked || (base[kFeatureUnlocked + feature] & 1);
}
inline bool HeadUnlocked(const uint8_t* base, int mphead, bool all_unlocked) {
  return FeatureUnlocked(base, base[kMpHeads + uint32_t(mphead) * 4 + 2], all_unlocked);
}
inline bool BodyUnlocked(const uint8_t* base, int mpbody, bool all_unlocked) {
  return FeatureUnlocked(base, base[kMpBodies + uint32_t(mpbody) * 8 + 6], all_unlocked);
}

// ---- A random look ---------------------------------------------------------------------
// An unlocked body, then an unlocked head nobody else in the match wears (the game's
// own mp_create_bot_from_profile also avoids heads in use): any head when mixing is
// on, else one of the body's group. Written into simulant n's config.
inline std::mt19937& Rng() {
  static std::mt19937 rng{std::random_device{}()};
  return rng;
}

inline bool RandomizeLook(uint8_t* base, int n, bool mix, bool all_unlocked) {
  if (n < 0 || n >= 8) return false;
  std::vector<int> bodies;
  for (int b = 0; b < kMpBodyCount; ++b) {
    if (BodyUnlocked(base, b, all_unlocked)) bodies.push_back(b);
  }
  if (bodies.empty()) return false;
  const int body = bodies[std::uniform_int_distribution<size_t>(0, bodies.size() - 1)(Rng())];

  // The heads the other characters in the setup wear.
  std::vector<bool> used(kMpHeadCount, false);
  const uint16_t slots = SlotMask(base);
  for (int i = 0; i < 4; ++i) {
    if ((slots >> i) & 1) {
      const int h = base[PlayerConfig(i) + kConfigHead];
      if (h < kMpHeadCount) used[h] = true;
    }
  }
  for (int m = 0; m < 8; ++m) {
    if (m != n && BotInUse(base, m)) {
      const int h = base[BotConfig(m) + kConfigHead];
      if (h < kMpHeadCount) used[h] = true;
    }
  }
  std::vector<int> heads, any_heads;
  for (int h = 0; h < kMpHeadCount; ++h) {
    if (!HeadUnlocked(base, h, all_unlocked)) continue;
    if (!mix && HeadGroup(base, h) != BodyGroup(base, body)) continue;
    any_heads.push_back(h);
    if (!used[h]) heads.push_back(h);
  }
  if (heads.empty()) heads = any_heads;  // every fitting head is taken: share one
  if (heads.empty()) return false;
  const int head = heads[std::uniform_int_distribution<size_t>(0, heads.size() - 1)(Rng())];

  base[BotConfig(n) + kConfigHead] = uint8_t(head);
  base[BotConfig(n) + kConfigBody] = uint8_t(body);
  return true;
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
