// Perfect Dark XBLA PC Recomp - the lighting mod's renderer settings (docs/plans/lighting.md).
//
// Two local settings (Settings > Graphics), each a pass in our renderer (pd_native_gpu.cpp):
//   Ambient Occlusion (pd_light_ao: Off / Low / High)
//     Corners, creases and the ground under things are darkened a little, as the light
//     that reaches them is partly blocked. It is computed from the scene's depth alone
//     (screen-space ambient occlusion): half size, then blurred and multiplied onto the 3D
//     world just before the first-person gun and the HUD are drawn.
//   Shadow Lift (color_shadow_lift: Off / Light / Normal / Heavy)
//     The dark tones raised along a soft curve in the output pass (the opposite of Black
//     Level, beside which it sits), so dark corners show more without greying the blacks.
//
// The game thread decides each frame how strong the AO may be (PdLightFrame in main.cpp):
// none outside a match, in a zoomed view (scopes) or a vision mode (night vision, IR,
// the X-ray), and half under Night or Blackout, which are meant to stay dark. The
// renderer only reads that number.
#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>

namespace pd::light {

// The AO's levels: how strongly an occluded spot is darkened.
constexpr int kAoLevels = 3;
inline constexpr float kAoStrength[kAoLevels] = {0.0f, 0.6f, 1.0f};  // Off, Low, High
inline constexpr const char* kAoNames[kAoLevels] = {"Off", "Low", "High"};

inline float AoStrength(int level) { return kAoStrength[std::clamp(level, 0, kAoLevels - 1)]; }

// Game thread -> renderer: this frame's AO strength (0 = no pass at all), and when it was
// set. The game thread sets it only on its player's turn in a match, so a value older than
// kAoFreshMs (the match is over: menus, the lobby) counts as 0.
inline std::atomic<float> g_ao_strength{0.0f};
inline std::atomic<int64_t> g_ao_set_ms{0};
constexpr int64_t kAoFreshMs = 250;

inline int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
inline void SetAo(float strength) {
  g_ao_strength = strength;
  g_ao_set_ms = NowMs();
}
// The renderer's read.
inline float AoNow() { return NowMs() - g_ao_set_ms.load() > kAoFreshMs ? 0.0f : g_ao_strength.load(); }

// Shadow Lift: how much of it applies this frame (game thread -> renderer): a quarter under
// Night or Blackout in a match, all of it otherwise (menus included).
inline std::atomic<float> g_lift_scale{1.0f};
inline float LiftScaleNow() { return NowMs() - g_ao_set_ms.load() > kAoFreshMs ? 1.0f : g_lift_scale.load(); }

// Why the AO isn't drawn this frame (for the TEMP_LIGHT log), 0 when it is.
enum AoSkip : int { kAoDrawn = 0, kAoOff, kAoNoMatch, kAoZoomed, kAoVision };
inline std::atomic<int> g_ao_skip{kAoOff};
inline const char* AoSkipName(int why) {
  static const char* const kNames[] = {"drawn", "off", "no match", "zoomed", "vision mode"};
  return kNames[std::clamp(why, 0, 4)];
}

}  // namespace pd::light
