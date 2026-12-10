// Character customization: what this mod adds to each simulant
// (docs/plans/character-custom.md). One Profile per simulant slot (0-7, the slot of
// the simulant config at 0x826414F8 + n * 116, the same n as Edit Simulant's).
//
// Names. The game makes every simulant's name itself, from its personality and
// difficulty ("PreySim", "NormalSim:2"): mp_generate_bot_names (sub_821CEEF0) runs
// whenever the simulants change, at match start, and on each joined PC when the
// host's setup arrives. A name typed on the host would be overwritten at once, and
// the joined PCs would never see it. So:
//   - the host keeps the typed names here (g_local), and a hook at the end of
//     sub_821CEEF0 (PdHookSimNames) writes them over the generated ones;
//   - the host sends them to the joined PCs in a host blob ("SIMN"), and each
//     joined PC writes the host's names (g_from_host) over its own generated ones,
//     in the same hook and as soon as they arrive.
//
// The menus and the blob run on the UI thread, the hook on the game's thread:
// g_mutex guards the names.
//
// Header-only, like pd_handicap.h.
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <mutex>
#include <random>
#include <string>
#include <vector>

#include "pd_characters.h"

namespace pd::sim_profiles {

namespace chars = pd::characters;

constexpr int kSlots = 8;
constexpr size_t kMaxName = 14;  // the config holds 15 bytes: 14 characters and "\n"

// Behaviour switches (step 4): one bit per behaviour of pd_sims.h. A behaviour runs
// for a simulant when its global pd_sims_* setting is on AND the simulant's bit is.
// Host only: the host runs every simulant's brain, so nothing here is sent.
enum Behaviour : int { kRetaliate, kSidestep, kRetreat, kLoseTrack, kWeaponsByRange, kBehaviourCount };
constexpr uint8_t kAllBehaviours = (1 << kBehaviourCount) - 1;
inline const char* BehaviourName(int b) {
  static const char* const kNames[kBehaviourCount] = {"Retaliate", "Sidestep", "Retreat", "Lose Track",
                                                       "Weapons by Range"};
  return b >= 0 && b < kBehaviourCount ? kNames[b] : "?";
}

// Tuning (step 5): percentages of what the simulant's difficulty gives it (100 = as the
// game has it), in steps of 10.
//   aim:      its aiming error (how far off it shoots, how long it takes to zero in)
//   reaction: the delay between seeing a target and shooting
//   speed:    its run speed
enum Tuning : int { kAim, kReaction, kSpeed, kTuningCount };
constexpr int kTuningMin = 50, kTuningMax = 200, kTuningStep = 10;
// A favourite weapon's score is multiplied by this (main.cpp PdSimsScoreWeapon): enough
// to beat most others at a fair distance, not enough to keep a pistol against a rocket.
constexpr float kFavouriteFactor = 1.5f;

struct Profile {
  std::string name;                 // empty = the game's own name
  uint8_t switches = kAllBehaviours;  // bit b = Behaviour b allowed
  int tuning[kTuningCount] = {100, 100, 100};
  int favourite = 0;  // a weapon number (N64 numbering, custom ones included), 0 = none
};

inline std::mutex g_mutex;
inline Profile g_local[kSlots];      // this PC's own edits (the host's, or offline)
inline std::string g_from_host[kSlots];  // joined PC: the names the host sent
inline std::atomic<bool> g_joined{false};  // set by the UI tick: use g_from_host
inline std::string g_generated[kSlots];    // the game's own names, as last made

// The slot of a simulant config (aibot +4 points at it), -1 if it is not one.
inline int SlotOfConfig(uint32_t config) {
  if (config < chars::kBotConfigs) return -1;
  const uint32_t off = config - chars::kBotConfigs;
  return off % chars::kBotConfigSize == 0 && off / chars::kBotConfigSize < uint32_t(kSlots)
             ? int(off / chars::kBotConfigSize)
             : -1;
}

inline std::mt19937& Rng() {
  static std::mt19937 rng{std::random_device{}()};
  return rng;
}

inline bool Allows(int slot, Behaviour b) {
  if (slot < 0 || slot >= kSlots) return true;
  std::lock_guard<std::mutex> lock(g_mutex);
  return (g_local[slot].switches >> b) & 1;
}
inline void SetSwitch(int slot, Behaviour b, bool on) {
  if (slot < 0 || slot >= kSlots) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  uint8_t& sw = g_local[slot].switches;
  sw = on ? uint8_t(sw | (1 << b)) : uint8_t(sw & ~(1 << b));
}
// Randomize: each behaviour on or off, as a coin toss.
inline void RandomizeSwitches(int slot) {
  if (slot < 0 || slot >= kSlots) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_local[slot].switches = uint8_t(std::uniform_int_distribution<int>(0, kAllBehaviours)(Rng()));
}

inline int TuningOf(int slot, Tuning t) {
  if (slot < 0 || slot >= kSlots) return 100;
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_local[slot].tuning[t];
}
inline void SetTuning(int slot, Tuning t, int percent) {
  if (slot < 0 || slot >= kSlots) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_local[slot].tuning[t] = std::clamp(percent, kTuningMin, kTuningMax);
}
inline int FavouriteOf(int slot) {
  if (slot < 0 || slot >= kSlots) return 0;
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_local[slot].favourite;
}
inline void SetFavourite(int slot, int weapon) {
  if (slot < 0 || slot >= kSlots) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_local[slot].favourite = weapon;
}

// For simdump: what this mod adds to simulant n ("switches 1F aim 100 react 100 speed
// 100 fav 0").
inline std::string Describe(int slot) {
  if (slot < 0 || slot >= kSlots) return {};
  std::lock_guard<std::mutex> lock(g_mutex);
  const Profile& p = g_local[slot];
  char text[96];
  std::snprintf(text, sizeof(text), "switches %02X aim %d react %d speed %d fav %d", p.switches, p.tuning[kAim],
                p.tuning[kReaction], p.tuning[kSpeed], p.favourite);
  return text;
}

// A name as the game can show it: printable ASCII only, at most 14 characters.
inline std::string CleanName(const std::string& text) {
  std::string out;
  for (const char c : text) {
    if (c >= 0x20 && c < 0x7F && out.size() < kMaxName) out += c;
  }
  // No leading or trailing spaces ("  " would look like no name at all).
  while (!out.empty() && out.back() == ' ') out.pop_back();
  size_t start = 0;
  while (start < out.size() && out[start] == ' ') ++start;
  return out.substr(start);
}

inline void SetLocalName(int n, const std::string& name) {
  if (n < 0 || n >= kSlots) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_local[n].name = CleanName(name);
}
inline std::string LocalName(int n) {
  if (n < 0 || n >= kSlots) return {};
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_local[n].name;
}

// A name into a config: up to 14 characters, "\n", zeros to the end of the field.
inline void WriteName(uint8_t* base, uint32_t config, const std::string& name) {
  const size_t len = std::min(name.size(), kMaxName);
  std::memset(base + config + chars::kConfigName, 0, chars::kConfigNameSize);
  std::memcpy(base + config + chars::kConfigName, name.data(), len);
  base[config + chars::kConfigName + len] = '\n';
}

// Writes the custom names over the generated ones in the simulant configs. Called at
// the end of mp_generate_bot_names, and by the UI tick when the host's names arrive
// or a name is typed.
//
// The config may hold the game's own name or one this wrote earlier (g_written): a
// name that is not ours is the game's, and is kept in g_generated, so a custom name
// that is cleared goes back to the game's at once, without waiting for the game to
// make its names again. A slot the host has emptied (Remove Simulant) forgets its
// name, so the next simulant there starts with the game's own.
inline std::string g_written[kSlots];  // the custom name last written into each config

inline void ApplyNames(uint8_t* base) {
  std::lock_guard<std::mutex> lock(g_mutex);
  const bool joined = g_joined.load();
  for (int n = 0; n < kSlots; ++n) {
    if (!chars::BotInUse(base, n)) {
      if (!joined) g_local[n] = {};
      g_written[n].clear();
      continue;
    }
    const uint32_t config = chars::BotConfig(n);
    const std::string current = chars::ConfigName(base, config);
    if (g_written[n].empty() || current != g_written[n]) g_generated[n] = current;
    const std::string& name = joined ? g_from_host[n] : g_local[n].name;
    if (name.empty()) {
      if (!g_written[n].empty() && current == g_written[n]) WriteName(base, config, g_generated[n]);
      g_written[n].clear();
      continue;
    }
    WriteName(base, config, name);
    g_written[n] = name;
  }
}

// ---- The host blob ("SIMN") ----------------------------------------------------------
// Byte 0: format version. Byte 1: a mask of the slots that have a name. Then, for each
// of those slots in order: a length byte and the name. 8 x 15 + 2 = 122 bytes at most,
// under the SDK's 192.
constexpr uint32_t kBlobKey = 0x53494D4E;  // "SIMN"
constexpr uint8_t kBlobVersion = 1;

inline std::vector<uint8_t> EncodeBlob() {
  std::lock_guard<std::mutex> lock(g_mutex);
  std::vector<uint8_t> out{kBlobVersion, 0};
  for (int n = 0; n < kSlots; ++n) {
    const std::string& name = g_local[n].name;
    if (name.empty()) continue;
    out[1] |= uint8_t(1 << n);
    out.push_back(uint8_t(name.size()));
    out.insert(out.end(), name.begin(), name.end());
  }
  return out;
}

// Joined PC: stores the host's names. False if the blob is from another version.
inline bool DecodeBlob(const std::vector<uint8_t>& blob) {
  if (blob.size() < 2 || blob[0] != kBlobVersion) return false;
  std::string names[kSlots];
  size_t at = 2;
  for (int n = 0; n < kSlots; ++n) {
    if (!(blob[1] & (1 << n))) continue;
    if (at >= blob.size()) return false;
    const size_t len = blob[at++];
    if (len > kMaxName || at + len > blob.size()) return false;
    names[n] = CleanName(std::string(blob.begin() + long(at), blob.begin() + long(at + len)));
    at += len;
  }
  std::lock_guard<std::mutex> lock(g_mutex);
  for (int n = 0; n < kSlots; ++n) g_from_host[n] = names[n];
  return true;
}

inline void ForgetHostNames() {
  std::lock_guard<std::mutex> lock(g_mutex);
  for (auto& name : g_from_host) name.clear();
}

}  // namespace pd::sim_profiles
