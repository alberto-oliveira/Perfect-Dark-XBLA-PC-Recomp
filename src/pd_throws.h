// Thrown and launched weapons under packet loss: one throw or shot makes one object.
//
// A throw reaches the other PCs as a message, which the game sends again every 0.5 s until it hears
// that it arrived (sub_822ABC28 asks for that: 500 ms). When only the receipt is lost, the message
// arrives twice, and the game made the object twice: the second had no owner to end it.
// The thrower gives every throw a sync id of its own, which is in the message. So a PC remembers the
// throws it made in the last seconds, and skips one with the same thrower, weapon and id.
// A shot that makes a projectile (a bolt, a rocket, a grenade) has no id. But its message holds where it
// started and its directions, 9 numbers: the same shooter, weapon and numbers to the last bit, about
// 0.5 s later, is the same message again (measured with 5% loss: 55 of 1061 came twice, all of them
// 0.46 to 0.54 s later).
// (Hooks PdHookThrowRepeated and PdHookShotRepeated, on the game thread.)
#pragma once

#include <chrono>
#include <cstdint>
#include <cstring>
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

constexpr size_t kShotBytes = 36;  // the 9 numbers
struct Shot {
  int player = 0;
  uint32_t weapon = 0, function = 0;
  uint8_t numbers[kShotBytes] = {};
  std::chrono::steady_clock::time_point at;
};
inline std::vector<Shot> g_shots;
// A message can be lost more than once, so it is looked for a few times 0.5 s. Sooner than kSoonest
// can't be a repeat: a fast weapon fired by someone standing still.
constexpr auto kSoonest = std::chrono::milliseconds(300);
constexpr auto kLatest = std::chrono::milliseconds(2200);

inline bool RepeatedShot(int player, uint32_t weapon, uint32_t function, const uint8_t* numbers) {
  const auto now = std::chrono::steady_clock::now();
  std::erase_if(g_shots, [&](const Shot& s) { return now - s.at > kLatest; });
  for (const Shot& s : g_shots) {
    if (s.player != player || s.weapon != weapon || s.function != function || now - s.at < kSoonest) continue;
    if (std::memcmp(s.numbers, numbers, kShotBytes) != 0) continue;
    REXLOG_INFO("[throws] player {}'s shot of weapon {:02X} came twice: skipped", player, weapon);
    return true;
  }
  Shot s{player, weapon, function, {}, now};
  std::memcpy(s.numbers, numbers, kShotBytes);
  g_shots.push_back(s);
  return false;
}

}  // namespace pd::throws
