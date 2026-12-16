// Character customization: custom outfits (new bodies), docs/plans/outfits.md.
//
// An outfit is a copy of one of the game's multiplayer bodies (its donor) with its own
// model: the donor's N64 body file linked to a copy of the donor's XBLA mesh, whose
// sub-meshes draw the outfit's own textures. tools/outfits/outfit_files.py makes
// outfit i's files in the override folder (so pd_file_override must be on):
//   file 0x2D0 + 2i   the donor's N64 body file, linked to the mesh below
//   file 0x2D1 + 2i   the donor's XBLA mesh, drawing the outfit's 4 texture slots: the
//                     4i-th to (4i+3)-th streamed slots from 0xD40 up (outfit_files.py
//                     skips the resident ones: their size can't be changed)
//   file 0x2F0 + 2i   (optional) the donor's first-person hands (N64 file), linked to:
//   file 0x2F1 + 2i   a copy of the hands' XBLA mesh, drawing some of the same slots
// and outfits.toml (same folder) lists them in order:
//
//   [[outfit]]
//   name = "ADM coat"
//   donor = 16        # the donor's MP body number (16 = Mr Blonde)
//
// Outfit i is MP body number 64 + i: the number a config keeps (+16), the network sends
// and the gamer profile saves (7 bits). The game's own numbers stop at 63 (0-60 the
// bodies, 61 an XBLA hidden body, 62 nothing, 63 Dr Caroll). Everywhere but the model,
// an outfit IS its donor: the MP body getters answer for the donor (so the chr's body
// number, hands, height and group are the donor's), and only the model is swapped:
//   - player and simulant spawn note "this spawn wears outfit i" where they read the
//     config's body, and chr model setup (sub_82144DB8, N64
//     body_instantiate_model_to_addr) takes the outfit's model as the body modeldef;
//   - the menus' 3D character loads the outfit's file instead of the donor's;
//   - the first-person gun load takes the outfit's own hands, when it has them;
//   - the body name getter answers with the outfit's name (a borrowed text id, which
//     perfect_dark_app.h fills with the name once the game's text is loaded).
// A PC without an outfit's files draws the donor body; a number past the outfits listed
// draws the first donor. Every PC in a match needs the same outfits.
//
// Hooks (perfect_dark_hooks.cpp, toml "Outfits"):
//   body getters sub_821CD9E0/DAA8/DAD8 (entries)       an outfit number -> its donor's
//   body name getter sub_821CDA78 (entry)                the outfit's own name
//   body count sub_821CD9C0 (blr)                        the carousel offers the outfits
//   body carousel op 21 (0x821D5B3C)                     61-63 not offered, outfits are
//   player spawn 0x820F6744, simulant spawn 0x820CA08C   note the outfit being spawned
//   chr model setup sub_82144DB8 (entry)                 the outfit's model
//   menu 3D character 0x821C2F08                         the outfit's file
//   first-person hands 0x8217B2F8, 0x821721D8            the outfit's hand file
//   Perfect Head reset sub_821D0AE8 (entry)              forget the stage's models
//
// Header-only, like pd_perfect_heads.h.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

#include <toml++/toml.hpp>

#include "pd_file_override.h"

namespace pd::outfits {

constexpr uint32_t kFirst = 64;      // outfit i = MP body 64 + i
constexpr int kSlots = 16;
constexpr uint32_t kFirstFile = 0x2D0;
constexpr uint32_t kFirstTexture = 0xD40;  // 4 streamed slots per outfit from here (outfit_files.py)
constexpr uint32_t kFirstHandFile = 0x2F0; // N64 hands 0x2F0 + 2i, their mesh 0x2F1 + 2i

// Text ids the outfits' names borrow (one per slot). The game's whole text table is
// loaded all the time, so any id works whose text XBLA never shows: these are lines of
// the N64 PerfectHead Game Boy Camera dialogs (multiplayer menu bank), each one used
// only there ("Camera Setup", "Take A Picture Now", ...; not the shared "OK"/"Cancel"),
// next to the Game Boy Pak lines the custom maps borrow (pd_custom_maps.h).
constexpr uint16_t kNameTexts[kSlots] = {0x5130, 0x5135, 0x5136, 0x513D, 0x513E, 0x513F, 0x5141, 0x5142,
                                          0x5143, 0x5147, 0x5148, 0x514A, 0x514B, 0x514D, 0x514E, 0x5150};
constexpr uint32_t kGameBodies = 61;       // the carousel's own count (62 with the XBLA flag)
constexpr uint8_t kDefaultDonor = 16;      // Mr Blonde

// g_MpBodies (0x825DCE78): 8-byte entries {s16 body, s16 name text, s16 default head,
// u8 feature, pad}; g_HeadsAndBodies (0x825F53B0): 20-byte entries, +2 u16 N64 file,
// +16 u16 first-person hand file.
constexpr uint32_t kMpBodies = 0x825DCE78;
constexpr uint32_t kHeadsAndBodies = 0x825F53B0;

// The player whose gun is being loaded: g_Vars.currentplayer (g_Vars 0x82648BF8 +1192);
// its +112 is its player config index (configs at 0x82641950, 216 bytes, +16 MP body),
// as player_choose_body_and_head (sub_820F6650) reads them.
constexpr uint32_t kCurrentPlayer = 0x82648BF8 + 1192;
constexpr uint32_t kPlayerConfigIndex = 112;
constexpr uint32_t kPlayerConfigs = 0x82641950;
constexpr uint32_t kPlayerConfigSize = 216;
constexpr uint32_t kConfigBody = 16;

struct Outfit {
  std::string name;
  uint8_t donor = kDefaultDonor;  // an MP body number (0-60)
};

inline std::mutex g_mutex;
inline std::vector<Outfit> g_outfits;
// Each outfit's model in the current stage (0 = not loaded yet). Only the game thread
// spawns, so this is only touched there.
inline std::array<uint32_t, kSlots> g_modeldefs{};

// Reads outfits.toml from the override folder (at startup, with the override files).
inline void Load(const std::filesystem::path& folder, bool enabled) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_outfits.clear();
  if (!enabled) return;
  const auto path = folder / L"outfits.toml";
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) return;
  try {
    const toml::table file = toml::parse_file(path.string());
    if (const toml::array* list = file["outfit"].as_array()) {
      for (const toml::node& n : *list) {
        const toml::table* t = n.as_table();
        if (!t || int(g_outfits.size()) >= kSlots) continue;
        Outfit o;
        o.name = (*t)["name"].value_or<std::string>("Outfit " + std::to_string(g_outfits.size() + 1));
        const int64_t donor = (*t)["donor"].value_or<int64_t>(kDefaultDonor);
        o.donor = uint8_t(donor >= 0 && donor < int64_t(kGameBodies) ? donor : kDefaultDonor);
        g_outfits.push_back(o);
      }
    }
  } catch (const toml::parse_error& err) {
    REXLOG_WARN("[outfits] {} could not be read: {}", path.string(), err.description());
    g_outfits.clear();
    return;
  }
  REXLOG_INFO("[outfits] {} outfits in {}", g_outfits.size(), path.string());
}

inline int Count() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return int(g_outfits.size());
}
inline Outfit OutfitOf(int slot) {
  std::lock_guard<std::mutex> lock(g_mutex);
  return slot >= 0 && slot < int(g_outfits.size()) ? g_outfits[size_t(slot)] : Outfit{"", kDefaultDonor};
}

// An MP body number that is an outfit: its slot, else -1.
inline int SlotOfBody(uint32_t mpbody) {
  return mpbody >= kFirst && mpbody < kFirst + uint32_t(kSlots) ? int(mpbody - kFirst) : -1;
}

// What the game should see for an MP body number: an outfit's donor, else the number.
inline uint32_t GameBody(uint32_t mpbody) {
  const int slot = SlotOfBody(mpbody);
  return slot >= 0 ? OutfitOf(slot).donor : mpbody;
}

inline uint32_t LoadU16(const uint8_t* base, uint32_t a) {
  return uint32_t(base[a]) << 8 | base[a + 1];
}

// The donor's g_HeadsAndBodies entry for outfit `slot`.
inline uint32_t DonorEntry(const uint8_t* base, int slot) {
  const uint32_t body = uint32_t(int16_t(LoadU16(base, kMpBodies + uint32_t(OutfitOf(slot).donor) * 8)));
  return kHeadsAndBodies + body * 20;
}

// The N64 body file outfit `slot` is drawn from: its own copy when the override folder
// has it, else its donor's (g_HeadsAndBodies[donor's body].file).
inline uint32_t FileOf(const uint8_t* base, int slot) {
  const uint32_t own = kFirstFile + 2 * uint32_t(slot);
  if (slot < Count() && pd::fileoverride::FindFile(pd::fileoverride::Get(), own)) return own;
  return LoadU16(base, DonorEntry(base, slot) + 2);
}

// The first-person hand file of outfit `slot`: its own when the override folder has it,
// else 0 (the game keeps the donor's).
inline uint32_t HandFileOf(int slot) {
  const uint32_t own = kFirstHandFile + 2 * uint32_t(slot);
  return slot >= 0 && slot < Count() && pd::fileoverride::FindFile(pd::fileoverride::Get(), own) ? own : 0;
}

// The outfit the current player wears (its config's body), or -1. Read where the gun
// load picks the hands.
inline int CurrentPlayerOutfit(const uint8_t* base) {
  auto u32 = [&](uint32_t a) { return LoadU16(base, a) << 16 | LoadU16(base, a + 2); };
  const uint32_t player = u32(kCurrentPlayer);
  if (!player) return -1;
  const uint32_t index = u32(player + kPlayerConfigIndex);
  if (index >= 8) return -1;  // 8 player configs
  const int slot = SlotOfBody(base[kPlayerConfigs + index * kPlayerConfigSize + kConfigBody]);
  return slot < Count() ? slot : -1;
}

}  // namespace pd::outfits
