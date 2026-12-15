// Character customization: custom outfits (new bodies), docs/plans/outfits.md.
//
// An outfit is a copy of one of the game's multiplayer bodies (its donor) with its own
// model: the donor's N64 body file linked to a copy of the donor's XBLA mesh, whose
// sub-meshes draw the outfit's own textures. tools/outfits/outfit_files.py makes
// outfit i's files in the override folder (so pd_file_override must be on):
//   file 0x2D0 + 2i   the donor's N64 body file, linked to the mesh below
//   file 0x2D1 + 2i   the donor's XBLA mesh, drawing texture slots 0xD40 + 4i ...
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
//   - the menus' 3D character loads the outfit's file instead of the donor's.
// A PC without an outfit's files draws the donor body; a number past the outfits listed
// draws the first donor. Every PC in a match needs the same outfits.
//
// Hooks (perfect_dark_hooks.cpp, toml "Outfits"):
//   body getters sub_821CD9E0/DA78/DAA8/DAD8 (entries)  an outfit number -> its donor's
//   body count sub_821CD9C0 (blr)                        the carousel offers the outfits
//   body carousel op 21 (0x821D5B3C)                     61-63 not offered, outfits are
//   player spawn 0x820F6744, simulant spawn 0x820CA08C   note the outfit being spawned
//   chr model setup sub_82144DB8 (entry)                 the outfit's model
//   menu 3D character 0x821C2F08                         the outfit's file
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
constexpr uint32_t kFirstTexture = 0xD40;  // 4 per outfit (outfit_files.py)
constexpr uint32_t kGameBodies = 61;       // the carousel's own count (62 with the XBLA flag)
constexpr uint8_t kDefaultDonor = 16;      // Mr Blonde

// g_MpBodies (0x825DCE78): 8-byte entries {s16 body, s16 name text, s16 default head,
// u8 feature, pad}; g_HeadsAndBodies (0x825F53B0): 20-byte entries, +2 u16 N64 file.
constexpr uint32_t kMpBodies = 0x825DCE78;
constexpr uint32_t kHeadsAndBodies = 0x825F53B0;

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

// The N64 body file outfit `slot` is drawn from: its own copy when the override folder
// has it, else its donor's (g_HeadsAndBodies[donor's body].file).
inline uint32_t FileOf(const uint8_t* base, int slot) {
  const uint32_t own = kFirstFile + 2 * uint32_t(slot);
  if (slot < Count() && pd::fileoverride::FindFile(pd::fileoverride::Get(), own)) return own;
  const uint32_t body = uint32_t(int16_t(LoadU16(base, kMpBodies + uint32_t(OutfitOf(slot).donor) * 8)));
  return LoadU16(base, kHeadsAndBodies + body * 20 + 2);
}

}  // namespace pd::outfits
