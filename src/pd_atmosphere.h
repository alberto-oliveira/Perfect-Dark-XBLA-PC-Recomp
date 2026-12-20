// Perfect Dark XBLA PC Recomp - map atmospheres: Dusk, Night, Blackout and Fog on any arena.
//
// Three modifiers, the host's settings (pd_atmo_time, pd_atmo_lights, pd_atmo_fog, set in
// the Arena Modifiers panel), each of which can be Random:
//   Time    Normal / Dusk / Night
//   Lights  Normal / Blackout (dark, lit for a moment by gunfire and explosions)
//   Fog     Off / On
// The host resolves Random as a match's level loads and sends the result to the joined
// PCs (host blob "ATMO"), so every PC shows the same atmosphere.
//
// How a stage is made to look different (docs/research/stage-files.md "Atmosphere"):
//   - Fog. The remaster draws the N64 distance fog on the BG (walls, floors, terrain).
//     At level load the game picks the stage's fog entry (env_choose_and_apply); we hand
//     it our own entry instead, written over Deep Sea's override entry (stage 0x3AF),
//     which multiplayer never uses. A fog that starts close and has a dark colour is
//     what makes Night and Blackout dark: everything blends toward that colour.
//   - Sky. The skybox isn't fogged, so each atmosphere borrows another stage's skybox.
//   - Objects. Objects, characters and guns aren't fogged either: they are blended
//     toward a shade colour (the shader's FogCol) by its alpha.
//   - Blackout's gunfire light. A room's br_flash jumps when a gun fires there; while
//     it lasts, the fog in the player's room thins and objects brighten.
// Simulants see as usual: their AI doesn't use lighting.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace pd::atmo {

// The settings' values. The last one of each is Random.
enum Time : uint8_t { kTimeNormal = 0, kTimeDusk = 1, kTimeNight = 2, kTimeRandom = 3 };
enum Lights : uint8_t { kLightsNormal = 0, kLightsBlackout = 1, kLightsRandom = 2 };
enum Fog : uint8_t { kFogOff = 0, kFogOn = 1, kFogRandom = 2 };

// A resolved choice (no Random left).
struct Choice {
  uint8_t time = kTimeNormal;
  uint8_t lights = kLightsNormal;
  uint8_t fog = kFogOff;
  bool Any() const { return time != kTimeNormal || lights != kLightsNormal || fog != kFogOff; }
};

inline const char* TimeName(int t) {
  static const char* const kNames[] = {"Normal", "Dusk", "Night", "Random"};
  return kNames[std::clamp(t, 0, 3)];
}
inline const char* LightsName(int l) {
  static const char* const kNames[] = {"Normal", "Blackout", "Random"};
  return kNames[std::clamp(l, 0, 2)];
}
inline const char* FogName(int f) {
  static const char* const kNames[] = {"Off", "On", "Random"};
  return kNames[std::clamp(f, 0, 2)];
}

// "Night + Fog", "Normal" when nothing is on.
inline std::string Describe(const Choice& c) {
  std::string s;
  const auto add = [&](const char* part) { s += (s.empty() ? "" : " + ") + std::string(part); };
  if (c.time != kTimeNormal) add(TimeName(c.time));
  if (c.lights == kLightsBlackout) add("Blackout");
  if (c.fog == kFogOn) add("Fog");
  return s.empty() ? "Normal" : s;
}

// The settings with each Random replaced by one of its choices. `random` gives a number
// (any 32 bits) on each call.
template <typename Rng>
Choice Resolve(int time, int lights, int fog, Rng&& random) {
  Choice c;
  c.time = uint8_t(time >= kTimeRandom ? random() % 3 : std::clamp(time, 0, 2));
  c.lights = uint8_t(lights >= kLightsRandom ? random() % 2 : std::clamp(lights, 0, 1));
  c.fog = uint8_t(fog >= kFogRandom ? random() % 2 : std::clamp(fog, 0, 1));
  return c;
}

// What a choice looks like.
struct Look {
  bool active = false;
  uint32_t sky = 0;  // the stage whose skybox to borrow (0 = the stage's own)
  // The fog, in the live env's units (0x825C1180, written every frame; for our fog
  // table entry, 2 x value - 1000, as Villa turns it back).
  // The fog blends a point toward the fog colour by (depth - fog_lo) / (fog_hi - fog_lo),
  // clamped to 0-1, where depth is the N64's perspective depth, 0-1000: about 850 for a
  // wall a metre away, 970 at 5 m, 1000 far away. A start well below 850 tints even the
  // nearest wall; an end past 1000 keeps the farthest from being fully fogged.
  bool fog = false;
  float fog_lo = 1000.0f, fog_hi = 1000.0f;
  uint8_t r = 0, g = 0, b = 0;
  // The objects' shade colour and how far they are blended toward it.
  bool shade = false;
  float sr = 0, sg = 0, sb = 0, sa = 0;
  bool blackout = false;
};

// The fog table's value for a live one.
inline int16_t TableFog(float live) { return int16_t(std::lround(2.0f * live - 1000.0f)); }

// The values below were picked from screenshots on Villa, Complex, Area 51 and the
// Atrium (scenario atmo).
inline Look LookOf(const Choice& c) {
  Look k;
  if (!c.Any()) return k;
  k.active = true;
  k.blackout = c.lights == kLightsBlackout;
  struct Tint {
    uint8_t r, g, b;
    float sr, sg, sb, sa;  // the objects' shade colour and amount
    float lo, hi;          // the fog
  };
  // By time of day. A metre away / 5 m / far: Dusk 30% / 54% / 60% orange, Night 52% /
  // 77% / 83% dark blue (a wall right in front, about depth 600, stays nearly as it is).
  // Normal has no fog of its own (Fog on adds it).
  static const Tint kTint[] = {
      {150, 155, 165, 0.55f, 0.57f, 0.60f, 0.0f, 1000.0f, 1000.0f},  // Normal
      {150, 80, 45, 0.55f, 0.30f, 0.15f, 0.22f, 700.0f, 1200.0f},    // Dusk
      {12, 16, 36, 0.04f, 0.06f, 0.15f, 0.50f, 600.0f, 1080.0f},     // Night
  };
  const Tint& t = kTint[c.time];
  k.fog = true;
  k.r = t.r, k.g = t.g, k.b = t.b;
  k.shade = t.sa > 0.0f;
  k.sr = t.sr, k.sg = t.sg, k.sb = t.sb, k.sa = t.sa;
  k.fog_lo = t.lo, k.fog_hi = t.hi;
  if (c.fog == kFogOn) {
    // Heavy fog: clear up close, 75% at 5 m, full far away.
    k.fog_lo = std::min(k.fog_lo, 880.0f);
    k.fog_hi = std::min(k.fog_hi, 1000.0f);
    if (c.time == kTimeNormal) k.shade = true, k.sa = 0.30f;
  }
  k.sky = c.time == kTimeDusk ? 0x1C : c.time == kTimeNight ? 0x30 : c.fog == kFogOn ? 0x21 : 0;
  if (k.blackout) {
    // Black from right in front (60% at depth 600, 90% at a metre, full from 5 m); the
    // objects nearly black. The night's dark blue stays.
    const bool night = c.time == kTimeNight;
    k.r = night ? 2 : 0, k.g = night ? 3 : 0, k.b = night ? 8 : 0;
    k.fog_lo = 0.0f;
    k.fog_hi = c.fog == kFogOn ? 900.0f : 950.0f;
    k.shade = true;
    k.sr = 0, k.sg = 0, k.sb = 0, k.sa = 0.82f;
    k.sky = 0x30;  // clear starry night (the red night clouds are bright on the horizon)
  }
  return k;
}

// Blackout: how lit the player's room is by gunfire, 0-1, from its br_flash (about 57
// at a shot, falling by 8 a frame; more for an explosion).
inline float FlashLight(int flash) { return flash <= 0 ? 0.0f : std::min(1.0f, float(flash) / 96.0f); }

// The host blob: version, time, lights, fog.
constexpr uint32_t kBlobKey = 0x41544D4F;  // "ATMO"
constexpr uint8_t kBlobVersion = 1;

inline std::vector<uint8_t> EncodeBlob(const Choice& c) { return {kBlobVersion, c.time, c.lights, c.fog}; }

inline bool DecodeBlob(const std::vector<uint8_t>& data, Choice* out) {
  if (data.size() < 4 || data[0] != kBlobVersion) return false;
  out->time = std::min<uint8_t>(data[1], kTimeNight);
  out->lights = std::min<uint8_t>(data[2], kLightsBlackout);
  out->fog = std::min<uint8_t>(data[3], kFogOn);
  return true;
}

// This match's atmosphere (set at level load, PdAtmoLevelStart in main.cpp).
inline Choice g_choice;
inline Look g_look;
inline float g_flash = 0.0f;  // Blackout: the player's room's gunfire light this frame

}  // namespace pd::atmo
