// Perfect Dark XBLA PC Recomp - the mod menu: the custom weapons' and simulants' settings,
// changed in game (an overlay panel, PdModMenuDialog in perfect_dark_app.h).
//
// The settings are the ones listed in pd_weapon_settings.h Sections(). The game re-reads
// them every frame, and a host sends the [host] ones to the joined PCs whenever they change,
// so a change made here takes effect at once, for everyone when the host makes it.
//
// Two threads are involved:
//   - the UI thread draws the panel and handles its keys;
//   - the game thread reads the cvars (REXCVAR_GET) every frame, without a lock.
// Setting a string cvar from the UI thread while the game thread reads it would be a data
// race, so the panel never touches the cvars itself:
//   - it pushes its edits ({name, value}) into a queue (PushEdit);
//   - Frame(), on the game thread once a frame, applies them (rex::cvar::SetFlagByName) and,
//     while the panel is open, publishes a snapshot of every value for the panel to show.
// Both sides take g_mutex, and Frame() drains and publishes under one hold, so a snapshot
// newer than the one the panel saw when it pushed an edit always includes that edit.
//
// This file is the model only: what the rows are, how a value steps and how it is shown.
// It has no ImGui code. Header-only, C++17.
#pragma once

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "pd_weapon_settings.h"

namespace pd::mod_menu {

namespace ws = pd::weapon_settings;

// ---- The rows ------------------------------------------------------------------------

enum class Kind { Bool, Number, Colour, Choice };

// One row of the panel: a setting of Sections(), its section, and its cvar.
struct Row {
  int section;                        // index in ws::Sections()
  const ws::Setting* setting;
  const rex::cvar::FlagEntry* flag;   // its cvar (type, default); never null here
  Kind kind;
};

inline Kind KindOf(const ws::Setting& s, const rex::cvar::FlagEntry& flag) {
  using rex::cvar::FlagType;
  if (flag.type == FlagType::Boolean) return Kind::Bool;
  if (flag.type == FlagType::String) return s.menu.choices ? Kind::Choice : Kind::Colour;
  return Kind::Number;
}

// Every row, in the order of Sections(), built once. A setting whose cvar is not in this
// build is left out. (The cvar registry is filled before main() and never changes after,
// so reading it from either thread is safe.)
inline const std::vector<Row>& Rows() {
  static const std::vector<Row> rows = [] {
    std::vector<Row> out;
    const auto& sections = ws::Sections();
    for (int i = 0; i < int(sections.size()); ++i) {
      for (const ws::Setting& s : sections[i].settings) {
        const rex::cvar::FlagEntry* flag = rex::cvar::GetFlagInfo(s.name);
        if (flag) out.push_back({i, &s, flag, KindOf(s, *flag)});
      }
    }
    return out;
  }();
  return rows;
}

// ---- Stepping a value ----------------------------------------------------------------

// The colour names of pd::custom_weapons::ParseTint, in the order Left/Right cycle them.
inline const std::vector<std::string>& ColourNames() {
  static const std::vector<std::string> names = {"red",  "orange", "yellow", "green", "cyan", "teal",
                                                 "blue", "purple", "pink",   "white", "off"};
  return names;
}

// A Choice row's choices: its space-separated `choices` text, split.
inline std::vector<std::string> ChoicesOf(const ws::Setting& s) {
  std::vector<std::string> out;
  std::string word;
  for (const char* c = s.menu.choices ? s.menu.choices : ""; ; ++c) {
    if (*c == ' ' || *c == '\0') {
      if (!word.empty()) out.push_back(word);
      word.clear();
      if (*c == '\0') break;
    } else {
      word += *c;
    }
  }
  return out;
}

// The next entry of `list` after `value` (delta +1) or before it (delta -1), wrapping round.
// A value that is not in the list (a #RRGGBB, an explosion type typed by hand) moves onto
// the list's first entry going right, its last going left.
inline std::string CycleList(const std::vector<std::string>& list, const std::string& value, int delta) {
  if (list.empty()) return value;
  const auto it = std::find(list.begin(), list.end(), value);
  if (it == list.end()) return delta > 0 ? list.front() : list.back();
  const int n = int(list.size());
  const int i = int(it - list.begin());
  return list[((i + delta) % n + n) % n];
}

// A number as the cvar wants it: an integer for an int cvar, else the shortest form ("0.5").
inline std::string NumberText(const rex::cvar::FlagEntry& flag, double v) {
  char text[32];
  if (flag.type == rex::cvar::FlagType::Double) {
    std::snprintf(text, sizeof(text), "%g", v);
  } else {
    std::snprintf(text, sizeof(text), "%lld", static_cast<long long>(std::llround(v)));
  }
  return text;
}

// The value after one press of Left (delta -1) or Right (+1).
//   - Bool: flips.
//   - Number: the next step on the grid min, min+step, ... going that way, kept within
//     min..max. A value off the grid (set by hand) moves onto the grid first: 37 with a step
//     of 5 goes to 40 (right) or 35 (left).
//   - Colour / Choice: the next name in the list.
inline std::string Step(const Row& row, const std::string& value, int delta) {
  const ws::Menu& m = row.setting->menu;
  switch (row.kind) {
    case Kind::Bool:
      return value == "true" ? "false" : "true";
    case Kind::Colour:
      return CycleList(ColourNames(), value, delta);
    case Kind::Choice:
      return CycleList(ChoicesOf(*row.setting), value, delta);
    case Kind::Number:
    default: {
      if (m.step <= 0) return value;
      const double v = std::strtod(value.c_str(), nullptr);
      const double k = (v - m.min) / m.step;  // how many steps above min (maybe not whole)
      constexpr double kEps = 1e-6;
      const double next_k = delta > 0 ? std::floor(k + kEps) + 1 : std::ceil(k - kEps) - 1;
      const double next = std::clamp(m.min + next_k * m.step, m.min, m.max);
      return NumberText(*row.flag, next);
    }
  }
}

// ---- Showing a value -----------------------------------------------------------------

// The value as the panel shows it: "On"/"Off", "150%", "15 s", "3x", "2000 ms", "4°", or the
// name as it is ("purple", "#40FF40", "large").
inline std::string Shown(const Row& row, const std::string& value) {
  if (row.kind == Kind::Bool) return value == "true" ? "On" : "Off";
  if (row.kind != Kind::Number) return value.empty() ? "(none)" : value;
  char text[48];
  std::snprintf(text, sizeof(text), "%g", std::strtod(value.c_str(), nullptr));
  std::string out = text;
  const std::string unit = row.setting->menu.unit ? row.setting->menu.unit : "";
  if (unit == "s" || unit == "ms") out += " ";  // "15 s", "2000 ms"; but "150%", "3x", "4°"
  return out + unit;
}

// Whether `value` is the cvar's default (doubles compared as numbers: "15" == "15.000000").
inline bool IsDefault(const Row& row, const std::string& value) {
  if (row.kind == Kind::Number) {
    return std::fabs(std::strtod(value.c_str(), nullptr) -
                     std::strtod(row.flag->default_value.c_str(), nullptr)) < 1e-9;
  }
  return value == row.flag->default_value;
}

// ---- The queue and the snapshot (shared by the two threads) --------------------------

struct Edit {
  std::string name, value;
};

// What the panel shows: every row's value (index = Rows() index) and this PC's role.
struct Snapshot {
  std::vector<std::string> values;
  bool joined = false;    // in someone else's match: the [host] rows are the host's
  bool hosting = false;
  uint64_t version = 0;   // goes up with each snapshot Frame() publishes
};

inline std::mutex g_mutex;
inline std::vector<Edit> g_edits;        // UI -> game thread, under g_mutex
inline bool g_save_wanted = false;       // UI -> game thread, under g_mutex
inline Snapshot g_snapshot;              // game -> UI thread, under g_mutex
inline std::atomic<bool> g_open{false};  // the panel is open (snapshots are published only then)

// UI thread: queue one change. Returns the snapshot version the panel had then: the change
// shows in every snapshot after it.
inline uint64_t PushEdit(const std::string& name, const std::string& value) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_edits.push_back({name, value});
  return g_snapshot.version;
}

// UI thread: ask for perfect_dark.toml to be written (once, when the panel closes).
inline void RequestSave() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_save_wanted = true;
}

// UI thread: a copy of the latest snapshot.
inline Snapshot ReadSnapshot() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_snapshot;
}

// Game thread, once a frame (main.cpp PdModMenuFrame). `joined` / `hosting` are this PC's
// role (netplay::IsJoinedSession / IsHostingSession). Applies the queued edits and, while
// the panel is open, publishes a snapshot. Returns true when the settings should be saved.
//
// On a joined PC an edit of a [host] setting is refused: the host's value is the one used,
// so changing this PC's own copy would only show a number that does nothing. (The panel
// does not offer those rows there either; this is the second line.)
inline bool Frame(bool joined, bool hosting) {
  std::lock_guard<std::mutex> lock(g_mutex);
  for (const Edit& e : g_edits) {
    const auto& rows = Rows();
    const auto it = std::find_if(rows.begin(), rows.end(),
                                 [&](const Row& r) { return e.name == r.setting->name; });
    if (it == rows.end()) continue;  // not a setting of the menu
    if (joined && it->setting->host) {
      REXLOG_INFO("[modmenu] {} not changed: the host decides it", e.name);
      continue;
    }
    const std::string old_value = rex::cvar::GetFlagByName(e.name);
    if (rex::cvar::SetFlagByName(e.name, e.value)) {
      REXLOG_INFO("[modmenu] {} {} -> {}", e.name, old_value, rex::cvar::GetFlagByName(e.name));
    } else {
      REXLOG_WARN("[modmenu] {} = {} refused by the cvar", e.name, e.value);
    }
  }
  g_edits.clear();
  const bool save = g_save_wanted;
  g_save_wanted = false;
  if (g_open.load()) {
    const auto& rows = Rows();
    g_snapshot.values.resize(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) g_snapshot.values[i] = rows[i].flag->getter();
    g_snapshot.joined = joined;
    g_snapshot.hosting = hosting;
    ++g_snapshot.version;
  }
  return save;
}

// ---- The open key --------------------------------------------------------------------

// pd_mod_menu_key's virtual-key code: "F1".."F12", one letter or one digit; else 0 (off).
// F4 (the SDK's settings overlay), F7 (its achievements), F9 (the developer settings
// panel) and F12 (screenshots) are taken, so they are refused too.
inline int KeyVk(const std::string& key) {
  std::string k;
  for (const char c : key) k += char(std::toupper(static_cast<unsigned char>(c)));
  if (k.size() == 1 && ((k[0] >= 'A' && k[0] <= 'Z') || (k[0] >= '0' && k[0] <= '9'))) return int(k[0]);
  if (k.size() >= 2 && k[0] == 'F') {
    const int n = std::atoi(k.c_str() + 1);
    if (n >= 1 && n <= 12 && k == "F" + std::to_string(n) && n != 4 && n != 7 && n != 9 && n != 12) {
      return 0x70 + n - 1;  // VK_F1 = 0x70
    }
  }
  return 0;
}

// ---- Test pipe input -----------------------------------------------------------------

// "modmenu <up|down|left|right|next|prev|confirm|back|reset|resetsection>" (perfect_dark_app.h TickTestPipe)
// queues a key press here; the panel takes one a frame, as if it had been pressed. Both
// run on the UI thread, so no lock.
enum class Key { Up, Down, Left, Right, Next, Prev, Confirm, Back, ResetRow, ResetSection };
inline std::deque<Key> g_test_keys;

}  // namespace pd::mod_menu
