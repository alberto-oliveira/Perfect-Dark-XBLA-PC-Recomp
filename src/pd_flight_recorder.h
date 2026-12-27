// Perfect Dark XBLA PC Recomp - the flight recorder of the unattended test matches
// (docs/plans/free-play.md). Off unless a test script says `auto record`.
//
// Each copy writes what it sees to logs\freeplay-<process id>.jsonl, one JSON object a line:
//   {"t":<ms>, "e":"snap", ...}   four times a second: every fighter, and what is in the world
//   {"t":<ms>, "e":"<event>", ..} when something happens: a match starts, a death, a hit, ...
// `t` is the PC's clock. The copies run on one PC, so tools/freeplay/analyze.py can lay their
// files side by side: where they disagree, the match is not the same on every PC.
//
// The values are gathered in main.cpp, PdRecorderTick. Header-only, C++17.
#pragma once

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>

namespace pd::recorder {

struct Recorder {
  bool on = false;
  std::FILE* file = nullptr;
  std::mutex mutex;  // a crash handler or another thread may write too

  static int64_t Now() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
  }

  bool Open(const std::string& path) {
    if (!file) file = std::fopen(path.c_str(), "wb");
    on = file != nullptr;
    return on;
  }

  // One event; `rest` is the inside of the JSON object after "e": `"who":"Zqhost","n":3`, or "".
  void Write(const char* event, const std::string& rest) {
    if (!on) return;
    std::lock_guard lock(mutex);
    std::fprintf(file, "{\"t\":%lld,\"e\":\"%s\"%s%s}\n", static_cast<long long>(Now()), event,
                 rest.empty() ? "" : ",", rest.c_str());
    std::fflush(file);  // a crash must not take the last lines with it
  }
};

inline Recorder g_recorder;
inline uint32_t g_most_corners = 0, g_most_commands = 0;  // bytes of the frame's drawing buffers in use, since the last snapshot
inline bool g_death_noted = false;  // who caused this death is written already

}  // namespace pd::recorder
