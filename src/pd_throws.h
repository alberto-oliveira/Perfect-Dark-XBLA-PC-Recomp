// Thrown weapons under packet loss: one throw makes one object.
//
// A throw reaches the other PCs as a message, which the game sends again every 0.5 s until it hears
// that it arrived (sub_822ABC28 asks for that: 500 ms). When only the receipt is lost, the message
// arrives twice, and the game made the object twice: the second had no owner to end it.
// The thrower gives every throw a sync id of its own, which is in the message. So a PC remembers the
// throws it made in the last seconds, and skips one with the same thrower, weapon and id.
// (Hook PdHookThrowRepeated, on the game thread.)
#pragma once

#include <chrono>
#include <cstdint>
#include <vector>

#include <rex/logging.h>

namespace pd::throws {

struct Throw {
  int player = 0;
  uint32_t weapon = 0;
  int32_t sync_id = -1;
  std::chrono::steady_clock::time_point at;
};
inline std::vector<Throw> g_recent;
constexpr auto kRemember = std::chrono::seconds(10);  // an id is only used again much later

inline bool Repeated(int player, uint32_t weapon, int32_t sync_id) {
  if (sync_id == -1) return false;  // no id: nothing to tell it by
  const auto now = std::chrono::steady_clock::now();
  std::erase_if(g_recent, [&](const Throw& t) { return now - t.at > kRemember; });
  for (const Throw& t : g_recent) {
    if (t.player != player || t.weapon != weapon || t.sync_id != sync_id) continue;
    REXLOG_INFO("[throws] player {}'s weapon {:02X} (id {:08X}) came twice: skipped", player, weapon, uint32_t(sync_id));
    return true;
  }
  g_recent.push_back({player, weapon, sync_id, now});
  return false;
}

}  // namespace pd::throws
