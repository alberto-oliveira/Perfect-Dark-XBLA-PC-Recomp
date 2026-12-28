#pragma once
// Character customization: the simulant roster (step 7).
//
// Saved simulants and squads, kept in a TOML file beside the exe (setting
// pd_sims_roster, default simulants.toml), on the host's PC only: the host
// builds the simulant list, and every other PC hears of the simulants the usual way.
//
//   [[simulant]]                  one saved simulant: its look, difficulty,
//   name = "Ripley"               personality and everything Behaviours holds
//   head = 34
//   body = 27
//   difficulty = 2                0 Meat .. 5 Dark
//   personality = 0               config +111 (the N64 BOTTYPE_*)
//   switches = 31                 a bit per behaviour (pd_sim_profiles.h)
//   traits = [8, 11, 5, -1]       targeting, speed, weapons, nerve (-1 = as its personality)
//   tuning = [100, 100, 100]      aim error, reaction time, run speed (%)
//   favourite = 0                 a weapon number (0 = none)
//
//   [[squad]]                     a named group of saved simulants
//   name = "Aliens"
//   members = ["Ripley", "Hicks"]
//
// Saving a simulant under a name already in the file replaces that entry.
// Adding one goes through the game's own steps (perfect_dark_app.h AddSavedSim):
// a free slot, mp_create_bot_from_profile, then these fields over the profile's.
//
// A friends release can bring saved simulants of its own (resources\modpack\simulants.toml):
// MergePack adds them to the player's roster when the game starts.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include <toml++/toml.hpp>

#include "pd_sim_profiles.h"

namespace pd::sim_roster {

namespace sp = pd::sim_profiles;

struct Saved {
  std::string name;
  int head = 0;
  int body = 0;
  int difficulty = 2;
  int personality = 0;
  sp::Profile profile;  // switches, traits, tuning, favourite (its name = `name`)
};

struct Squad {
  std::string name;
  std::vector<std::string> members;
};

struct Roster {
  std::vector<Saved> simulants;
  std::vector<Squad> squads;
};

inline std::mutex g_mutex;
inline Roster g_roster;
inline std::filesystem::path g_loaded_path;
inline std::filesystem::file_time_type g_loaded_time{};
inline bool g_broken = false;  // the file is there, but could not be read

// The file: an absolute setting as is, a relative one beside the exe; in a release
// (the exe in resources\runtime) in resources\userdata, with the saves, so backing up
// userdata keeps it.
inline std::filesystem::path PathOf(const std::string& setting) {
  std::filesystem::path p(setting.empty() ? std::string("simulants.toml") : setting);
  if (p.is_absolute()) return p;
  wchar_t exe[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  const auto folder = std::filesystem::path(exe).parent_path();
  if (_wcsicmp(folder.filename().c_str(), L"runtime") == 0) return folder.parent_path() / L"userdata" / p;
  return folder / p;
}

inline int IntOr(const toml::node_view<const toml::node>& v, int fallback) {
  return int(v.value_or<int64_t>(fallback));
}

// Reads the file (again only when it changed). A missing file is an empty roster; a
// broken one is logged and read as empty, and is left alone until the next save.
inline void LoadLocked(const std::filesystem::path& path) {
  std::error_code ec;
  const auto time = std::filesystem::last_write_time(path, ec);
  if (path == g_loaded_path && !ec && time == g_loaded_time) return;
  g_loaded_path = path;
  g_loaded_time = ec ? std::filesystem::file_time_type{} : time;
  g_roster = {};
  g_broken = false;
  if (ec) return;  // no file yet
  toml::table file;
  try {
    file = toml::parse_file(path.string());
  } catch (const toml::parse_error& err) {
    REXLOG_WARN("[roster] {} could not be read: {}", path.string(), err.description());
    g_broken = true;
    return;
  }
  const toml::table& t = file;
  if (const toml::array* sims = t["simulant"].as_array()) {
    for (const toml::node& n : *sims) {
      const toml::table* e = n.as_table();
      if (!e) continue;
      const toml::node_view<const toml::node> v{e};
      Saved s;
      s.name = sp::CleanName(v["name"].value_or<std::string>(""));
      if (s.name.empty()) continue;
      s.head = IntOr(v["head"], 0);
      s.body = IntOr(v["body"], 0);
      s.difficulty = std::clamp(IntOr(v["difficulty"], 2), 0, 5);
      s.personality = std::clamp(IntOr(v["personality"], 0), 0, 12);
      s.profile.name = s.name;
      s.profile.switches = uint8_t(IntOr(v["switches"], sp::kAllBehaviours) & sp::kAllBehaviours);
      for (int i = 0; i < sp::kTraitCount; ++i) s.profile.traits[i] = IntOr(v["traits"][i], sp::kAsType);
      s.profile.traits_type = s.personality;
      for (int i = 0; i < sp::kTuningCount; ++i) {
        s.profile.tuning[i] = std::clamp(IntOr(v["tuning"][i], 100), sp::kTuningMin, sp::kTuningMax);
      }
      s.profile.favourite = IntOr(v["favourite"], 0);
      g_roster.simulants.push_back(s);
    }
  }
  if (const toml::array* squads = t["squad"].as_array()) {
    for (const toml::node& n : *squads) {
      const toml::table* e = n.as_table();
      if (!e) continue;
      Squad q;
      q.name = sp::CleanName((*e)["name"].value_or<std::string>(""));
      if (const toml::array* m = (*e)["members"].as_array()) {
        for (const toml::node& member : *m) {
          if (auto name = member.value<std::string>()) q.members.push_back(*name);
        }
      }
      if (!q.name.empty() && !q.members.empty()) g_roster.squads.push_back(q);
    }
  }
  REXLOG_INFO("[roster] {}: {} simulants, {} squads", path.string(), g_roster.simulants.size(),
              g_roster.squads.size());
}

// Writes the roster: under a temporary name first, then renamed over the file, so a
// cut-off write never leaves half a roster.
inline bool SaveLocked(const std::filesystem::path& path) {
  toml::array sims;
  for (const Saved& s : g_roster.simulants) {
    toml::array traits, tuning;
    for (int t : s.profile.traits) traits.push_back(t);
    for (int t : s.profile.tuning) tuning.push_back(t);
    sims.push_back(toml::table{{"name", s.name},
                               {"head", s.head},
                               {"body", s.body},
                               {"difficulty", s.difficulty},
                               {"personality", s.personality},
                               {"switches", int(s.profile.switches)},
                               {"traits", traits},
                               {"tuning", tuning},
                               {"favourite", s.profile.favourite}});
  }
  toml::array squads;
  for (const Squad& q : g_roster.squads) {
    toml::array members;
    for (const std::string& m : q.members) members.push_back(m);
    squads.push_back(toml::table{{"name", q.name}, {"members", members}});
  }
  toml::table file;
  file.insert("simulant", sims);
  file.insert("squad", squads);
  const std::filesystem::path tmp = path.wstring() + L".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << "# Saved simulants and squads (Game Setup > Simulants). Written by the game.\n\n" << file << "\n";
    if (!out) return false;
  }
  if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
    DeleteFileW(tmp.c_str());
    return false;
  }
  std::error_code ec;
  g_loaded_path = path;
  g_loaded_time = std::filesystem::last_write_time(path, ec);
  return true;
}

// A copy of the roster as the file has it now.
inline Roster Load(const std::string& setting) {
  std::lock_guard<std::mutex> lock(g_mutex);
  LoadLocked(PathOf(setting));
  return g_roster;
}

inline const Saved* FindLocked(const std::string& name) {
  for (const Saved& s : g_roster.simulants) {
    if (s.name == name) return &s;
  }
  return nullptr;
}

// Saves (or replaces) one simulant; returns false if the file could not be written.
inline bool SaveSimulant(const std::string& setting, const Saved& sim) {
  std::lock_guard<std::mutex> lock(g_mutex);
  const auto path = PathOf(setting);
  LoadLocked(path);
  bool replaced = false;
  for (Saved& s : g_roster.simulants) {
    if (s.name == sim.name) {
      s = sim;
      replaced = true;
    }
  }
  if (!replaced) g_roster.simulants.push_back(sim);
  return SaveLocked(path);
}

// Saves a squad with its members (each member saved, or replaced, as a simulant).
inline bool SaveSquad(const std::string& setting, const std::string& name, const std::vector<Saved>& members) {
  std::lock_guard<std::mutex> lock(g_mutex);
  const auto path = PathOf(setting);
  LoadLocked(path);
  Squad q{sp::CleanName(name), {}};
  for (const Saved& m : members) {
    bool replaced = false;
    for (Saved& s : g_roster.simulants) {
      if (s.name == m.name) {
        s = m;
        replaced = true;
      }
    }
    if (!replaced) g_roster.simulants.push_back(m);
    q.members.push_back(m.name);
  }
  if (q.name.empty() || q.members.empty()) return false;
  bool replaced = false;
  for (Squad& s : g_roster.squads) {
    if (s.name == q.name) {
      s = q;
      replaced = true;
    }
  }
  if (!replaced) g_roster.squads.push_back(q);
  return SaveLocked(path);
}

// Adds a release's own roster to the player's: only the simulants and squads whose names the
// player's file doesn't have, so what the player saved is never changed, and the next starts
// find nothing to add. The player's file is written only when something was added, and never
// when it could not be read (a typo made by hand must not cost the player the whole file).
inline void MergePack(const std::string& setting, const std::filesystem::path& pack_file) {
  std::error_code ec;
  if (!std::filesystem::exists(pack_file, ec)) return;
  std::lock_guard<std::mutex> lock(g_mutex);
  LoadLocked(pack_file);  // the one reader, on the pack's file first...
  const Roster pack = g_roster;
  const auto path = PathOf(setting);
  LoadLocked(path);  // ...then on the player's, which stays loaded
  if (g_broken) return;
  int simulants = 0, squads = 0;
  for (const Saved& s : pack.simulants) {
    if (FindLocked(s.name)) continue;
    g_roster.simulants.push_back(s);
    ++simulants;
  }
  for (const Squad& q : pack.squads) {
    const bool have = std::any_of(g_roster.squads.begin(), g_roster.squads.end(),
                                  [&](const Squad& mine) { return mine.name == q.name; });
    if (have) continue;
    g_roster.squads.push_back(q);
    ++squads;
  }
  if (!simulants && !squads) return;
  std::filesystem::create_directories(path.parent_path(), ec);
  const bool ok = SaveLocked(path);
  REXLOG_INFO("[roster] from this release: {} simulants and {} squads added{}", simulants, squads,
              ok ? "" : ", but the file could not be written");
}

// A squad's members, as saved simulants (a member no longer in the file is skipped).
inline std::vector<Saved> SquadMembers(const std::string& setting, const std::string& squad) {
  std::lock_guard<std::mutex> lock(g_mutex);
  LoadLocked(PathOf(setting));
  std::vector<Saved> out;
  for (const Squad& q : g_roster.squads) {
    if (q.name != squad) continue;
    for (const std::string& m : q.members) {
      if (const Saved* s = FindLocked(m)) out.push_back(*s);
    }
  }
  return out;
}

}  // namespace pd::sim_roster
