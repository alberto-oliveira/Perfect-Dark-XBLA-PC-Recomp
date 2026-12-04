// Custom maps (docs/plans/custom-maps.md): new multiplayer stages made by
// tools/maps (a Python exporter), played online like the game's own arenas.
//
// Each map is a folder in DataFiles\custom_maps (a release: modpack\custom_maps):
//   map.txt     settings, one "key = value" per line (name, slot, mechanics...)
//   bg.bin      rooms, portals and display lists       (N64 bg file)
//   tiles.bin   collision                              (N64 tiles file)
//   pads.bin    pads and the bots' waypoints           (N64 pads file)
//   setup.bin   spawns, weapons, doors, lifts, AI lists (N64 setup file)
//
// How a map gets into the game: it takes one of the game's unused TEST stage
// slots (kSlots: stages whose files are all stubs, each with files of its own).
// Its four files are served under that slot's file ids with the loose-file
// serving of the custom gun models (pd_file_override.h: the size table patch +
// the serve hook), so the game loads it exactly like a real arena: the bg,
// tiles and pads files by stage, and the setup as the stage's MULTIPLAYER setup.
// The Arena menu lists the maps in a "Custom Maps" group (PerfectDarkApp::
// PdArenaListHandler), and choosing one goes through the game's own handler, so
// the stage number reaches the joined PCs the usual way.
//
// Online every PC needs the same map files: the host sends a fingerprint of
// them (blob "MAPS") and a joined PC with different ones is warned.
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include <rex/logging.h>

#include "pd_file_override.h"

namespace pd::maps {

// A free stage slot (XBLA g_Stages, checked in tools/maps/pdmap/stages.py): the
// stage number and its file ids. The order is the order maps take them.
struct Slot {
  uint8_t stage;
  uint16_t bg, tiles, pads, setup, mpsetup;
};
inline constexpr Slot kSlots[] = {
    {0x3A, 0x002A, 0x01E8, 0x01E7, 0x01E5, 0x01E6},  // N64 STAGE_TEST_MP2
    {0x3E, 0x002E, 0x01F8, 0x01F7, 0x01F5, 0x01F6},  // MP6
    {0x3F, 0x002F, 0x01FC, 0x01FB, 0x01F9, 0x01FA},  // MP7
    {0x40, 0x0030, 0x0200, 0x01FF, 0x01FD, 0x01FE},  // MP8
    {0x46, 0x0036, 0x0218, 0x0217, 0x0215, 0x0216},  // MP14
    {0x48, 0x0038, 0x0220, 0x021F, 0x021D, 0x021E},  // MP16
    {0x49, 0x0039, 0x0224, 0x0223, 0x0221, 0x0222},  // MP17
    {0x4A, 0x003A, 0x0228, 0x0227, 0x0225, 0x0226},  // MP18
};
inline constexpr int kMaxMaps = int(sizeof(kSlots) / sizeof(kSlots[0]));

// Text ids the maps' names borrow (the lobby and the match show an arena's name
// by text id). All are in the multiplayer menu bank (40), next to the arenas'
// own names, so they are loaded whenever arena names are: 0x5081 is "Rooftop",
// a cut arena; the others are N64 Controller Pak / Game Boy Pak strings, which
// XBLA never shows.
inline constexpr uint16_t kNameTexts[kMaxMaps] = {0x5081, 0x515A, 0x515B, 0x515C, 0x515D, 0x5137, 0x5138, 0x5139};

struct Map {
  std::string folder;                          // its folder name
  std::string name;                            // shown in the menus
  Slot slot{};
  uint16_t name_text = 0;                      // the borrowed text id
  uint32_t name_guest = 0;                     // guest copy of the name (menus that take a string)
  std::map<std::string, std::string> settings; // everything in map.txt
  uint32_t fingerprint = 0;
};

struct State {
  std::vector<Map> maps;
  uint32_t fingerprint = 0;  // of all maps (online check)
};

inline State& Get() {
  static State state;
  return state;
}

inline std::string Trim(std::string s) {
  const auto not_space = [](unsigned char c) { return !std::isspace(c); };
  s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
  s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
  return s;
}

inline bool ReadFile(const std::filesystem::path& path, std::vector<uint8_t>* out) {
  std::error_code ec;
  const auto size = std::filesystem::file_size(path, ec);
  if (ec || size == 0) return false;
  FILE* f = _wfopen(path.c_str(), L"rb");
  if (!f) return false;
  out->resize(size_t(size));
  const size_t got = std::fread(out->data(), 1, out->size(), f);
  std::fclose(f);
  return got == out->size();
}

// map.txt: "key = value" lines; '#' starts a comment.
inline std::map<std::string, std::string> ReadSettings(const std::filesystem::path& path) {
  std::map<std::string, std::string> out;
  std::vector<uint8_t> data;
  if (!ReadFile(path, &data)) return out;
  std::string text(data.begin(), data.end());
  size_t start = 0;
  while (start < text.size()) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    std::string line = text.substr(start, end - start);
    start = end + 1;
    if (const size_t hash = line.find('#'); hash != std::string::npos) line.resize(hash);
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    out[Trim(line.substr(0, eq))] = Trim(line.substr(eq + 1));
  }
  return out;
}

inline uint32_t Fnv(uint32_t hash, const void* data, size_t n) {
  const uint8_t* p = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < n; ++i) hash = (hash ^ p[i]) * 16777619u;
  return hash;
}

// Reads every map folder (called once at start-up, before the game opens its
// files) and hands their files to the loose-file serving.
inline void Load(const std::filesystem::path& folder, bool enabled) {
  State& s = Get();
  s.maps.clear();
  if (!enabled) return;
  std::error_code ec;
  std::vector<std::filesystem::path> dirs;
  for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
    if (entry.is_directory()) dirs.push_back(entry.path());
  }
  std::sort(dirs.begin(), dirs.end());  // the same order on every PC
  std::vector<bool> slot_taken(kMaxMaps, false);
  uint32_t all = 2166136261u;
  for (const auto& dir : dirs) {
    Map m;
    m.folder = dir.filename().string();
    m.settings = ReadSettings(dir / L"map.txt");
    m.name = m.settings.count("name") ? m.settings["name"] : m.folder;
    // The slot: map.txt's "slot = 0x3A" if free, else the first free one.
    int slot = -1;
    if (m.settings.count("slot")) {
      const unsigned want = unsigned(std::strtoul(m.settings["slot"].c_str(), nullptr, 0));
      for (int i = 0; i < kMaxMaps; ++i) {
        if (kSlots[i].stage == want && !slot_taken[i]) slot = i;
      }
    }
    for (int i = 0; slot < 0 && i < kMaxMaps; ++i) {
      if (!slot_taken[i]) slot = i;
    }
    if (slot < 0) {
      REXLOG_WARN("[maps] {}: no free stage slot left (at most {} maps); skipped", m.folder, kMaxMaps);
      continue;
    }
    const struct {
      const wchar_t* file;
      uint16_t id;
    } files[] = {{L"bg.bin", kSlots[slot].bg},
                 {L"tiles.bin", kSlots[slot].tiles},
                 {L"pads.bin", kSlots[slot].pads},
                 {L"setup.bin", kSlots[slot].mpsetup}};
    std::vector<std::vector<uint8_t>> contents(4);
    bool ok = true;
    for (int i = 0; i < 4; ++i) {
      if (!ReadFile(dir / files[i].file, &contents[i])) {
        REXLOG_WARN("[maps] {}: missing or empty {}; skipped", m.folder,
                    std::filesystem::path(files[i].file).string());
        ok = false;
      }
    }
    if (!ok) continue;
    slot_taken[slot] = true;
    m.slot = kSlots[slot];
    m.name_text = kNameTexts[slot];
    uint32_t hash = 2166136261u;
    hash = Fnv(hash, m.name.data(), m.name.size());
    for (int i = 0; i < 4; ++i) {
      hash = Fnv(hash, contents[i].data(), contents[i].size());
      pd::fileoverride::AddMapFile(files[i].id, std::move(contents[i]));
    }
    // The settings count too (mechanics live there).
    for (const auto& [k, v] : m.settings) {
      hash = Fnv(hash, k.data(), k.size());
      hash = Fnv(hash, v.data(), v.size());
    }
    m.fingerprint = hash;
    all = Fnv(all, &hash, sizeof(hash));
    REXLOG_INFO("[maps] {} \"{}\": stage 0x{:02X} (files bg 0x{:04X}, tiles 0x{:04X}, pads 0x{:04X}, setup 0x{:04X}), "
                "fingerprint {:08X}",
                m.folder, m.name, m.slot.stage, m.slot.bg, m.slot.tiles, m.slot.pads, m.slot.mpsetup, hash);
    s.maps.push_back(std::move(m));
  }
  s.fingerprint = s.maps.empty() ? 0 : all;
  REXLOG_INFO("[maps] {} custom map(s) in {} (fingerprint {:08X})", s.maps.size(), folder.string(), s.fingerprint);
}

// The map using stage number `stage`, or nullptr (an arena or a solo stage).
inline const Map* FindByStage(uint32_t stage) {
  for (const Map& m : Get().maps) {
    if (m.slot.stage == stage) return &m;
  }
  return nullptr;
}

// Where a stage is in the map list, or -1.
inline int IndexOfStage(uint32_t stage) {
  const auto& maps = Get().maps;
  for (size_t i = 0; i < maps.size(); ++i) {
    if (maps[i].slot.stage == stage) return int(i);
  }
  return -1;
}

inline int Count() { return int(Get().maps.size()); }

}  // namespace pd::maps
