// Perfect Dark XBLA PC Recomp - map atmospheres: Dusk, Night, Blackout and Fog on any arena.
//
// Three modifiers, the host's settings (pd_atmo_time, pd_atmo_lights, pd_atmo_fog, set in
// the Arena Modifiers panel), each of which can be Random:
//   Time    Normal / Dusk / Night
//   Lights  Normal / Blackout (dark, lit for a moment by gunfire and explosions)
//   Fog     Off / On, with its amount (pd_atmo_fog_amount, 10-100%, no Random)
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
// Also here, for its panel row and its byte in the blob: the Gunfire Light (pd_light_gunfire,
// lighting plan step 2), which lights the player's room for a moment at each shot.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

namespace pd::atmo {

// The settings' values. The last one of each is Random.
enum Time : uint8_t { kTimeNormal = 0, kTimeDusk = 1, kTimeNight = 2, kTimeRandom = 3 };
enum Lights : uint8_t { kLightsNormal = 0, kLightsBlackout = 1, kLightsRandom = 2 };
enum Fog : uint8_t { kFogOff = 0, kFogOn = 1, kFogRandom = 2 };

// How thick Fog On is, % (pd_atmo_fog_amount): 100 is the heaviest, 10 a light haze.
constexpr int kFogAmountDefault = 60;
inline int FogAmount(int pct) { return std::clamp((pct + 5) / 10 * 10, 10, 100); }

// A resolved choice (no Random left).
struct Choice {
  uint8_t time = kTimeNormal;
  uint8_t lights = kLightsNormal;
  uint8_t fog = kFogOff;
  uint8_t fog_amount = kFogAmountDefault;  // %, used when fog is On
  // Lighting (docs/plans/lighting.md): gunfire and explosions light the room for a moment
  // (pd_light_gunfire). Not part of the atmosphere itself: Any() doesn't count it.
  uint8_t gunfire = 1;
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

// "Night + Fog 60%", "Normal" when nothing is on.
inline std::string Describe(const Choice& c) {
  std::string s;
  const auto add = [&](const char* part) { s += (s.empty() ? "" : " + ") + std::string(part); };
  if (c.time != kTimeNormal) add(TimeName(c.time));
  if (c.lights == kLightsBlackout) add("Blackout");
  if (c.fog == kFogOn) add(("Fog " + std::to_string(c.fog_amount) + "%").c_str());
  return s.empty() ? "Normal" : s;
}

// The settings with each Random replaced by one of its choices. `random` gives a number
// (any 32 bits) on each call. The fog amount and the lighting settings have no Random.
template <typename Rng>
Choice Resolve(int time, int lights, int fog, int fog_amount, int gunfire, Rng&& random) {
  Choice c;
  c.fog_amount = uint8_t(FogAmount(fog_amount));
  c.gunfire = uint8_t(gunfire != 0);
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
  const float amount = c.fog_amount / 100.0f;
  if (c.fog == kFogOn) {
    // At 100%: clear up close, 75% at 5 m, full far away (lo 880, hi 1000). Less moves
    // the start back and the end past 1000, so far away stays partly clear: at 60%, about
    // 30% at 5 m and 55% far away; at 30%, 5% and 25%.
    k.fog_lo = std::min(k.fog_lo, 1000.0f - 120.0f * amount);
    k.fog_hi = std::min(k.fog_hi, 1000.0f + 150.0f * (1.0f - amount));
    if (c.time == kTimeNormal) k.shade = true, k.sa = 0.30f * amount;
  }
  // Night: the dark starfield of stage 0x34 (the clear starry night, 0x30, has a city skyline
  // and a moon drawn in its texture, out of place on Villa).
  k.sky = c.time == kTimeDusk ? 0x1C : c.time == kTimeNight ? 0x34 : c.fog == kFogOn ? 0x21 : 0;
  if (k.blackout) {
    // Black from right in front (60% at depth 600, 90% at a metre, full from 5 m); the
    // objects nearly black. The night's dark blue stays.
    const bool night = c.time == kTimeNight;
    k.r = night ? 2 : 0, k.g = night ? 3 : 0, k.b = night ? 8 : 0;
    k.fog_lo = 0.0f;
    k.fog_hi = c.fog == kFogOn ? 950.0f - 50.0f * amount : 950.0f;
    k.shade = true;
    k.sr = 0, k.sg = 0, k.sb = 0, k.sa = 0.82f;
    k.sky = 0x34;  // the dark starfield (the red night clouds are bright on the horizon)
  }
  return k;
}

// Blackout: how lit the player's room is by gunfire, 0-1, from its br_flash (about 57
// at a shot, falling by 8 a frame; more for an explosion).
inline float FlashLight(int flash) { return flash <= 0 ? 0.0f : std::min(1.0f, float(flash) / 96.0f); }

// ---- Gunfire Light (pd_light_gunfire) ------------------------------------------------
// Outside Blackout, a shot or an explosion in the player's room lights it for a moment.
// The only light we can add to walls and floors is the BG's fog (see LookOf), so the
// flash is made from it:
//   - On a stage whose fog doesn't show (most arenas, and Normal time), the fog is turned
//     round: with its start PAST its end, the blend (depth - start) / (end - start) is
//     strongest right in front and fades to nothing a few metres away, as a light near
//     the player would. Its colour is a warm, bright one.
//   - Where a fog shows (Dusk, Night, Fog, a foggy stage), the flash thins it instead,
//     as Blackout's does: what's near comes out of the fog for a moment.
// Objects (characters, guns) are blended a little toward warm white with the same flash,
// unless the game already shades them (a room with its lights off, a cloak).

// The live fog's values (the live env at 0x825C1180).
struct LiveFog {
  float lo = 1000.0f, hi = 2000.0f;
  uint8_t r = 0, g = 0, b = 0;
};

// How lit the player's room is, 0-1, from its br_flash (about 57 at a shot).
inline float GunfireFlash(int flash) { return flash <= 0 ? 0.0f : std::min(1.0f, float(flash) / 57.0f); }

// The flash's tuning (TEMP_LIGHT cvars set them while it is tuned).
struct GunfireTuning {
  float range = 700.0f;               // depth units: full light at 1000 - range, none at 1000
  uint8_t r = 255, g = 196, b = 140;  // the light's colour
  float objects = 0.15f;              // how far objects go toward warm white at full flash
  float thin = 0.2f;                  // a visible fog: how far its start moves toward its end
};
inline GunfireTuning g_gunfire_tuning;

// Is a fog visible on this stage? (Its start is well before the far end of the view.)
inline bool FogShows(const LiveFog& f) { return f.lo < 990.0f && f.hi > f.lo; }

// This frame's fog for a flash of `flash` (0-1) over the stage's fog `base`.
inline LiveFog GunfireFog(const LiveFog& base, float flash) {
  if (flash <= 0.0f) return base;
  LiveFog out = base;
  if (FogShows(base)) {  // thin it: the start moves part of the way to the end
    out.lo = base.lo + (base.hi - base.lo) * g_gunfire_tuning.thin * flash;
    return out;
  }
  // Turned round: strength flash x (1000 - depth) / range, so 0 from 1000 on.
  const GunfireTuning& t = g_gunfire_tuning;
  out.lo = 1000.0f;
  out.hi = 1000.0f - t.range / flash;
  out.r = t.r, out.g = t.g, out.b = t.b;
  return out;
}

// The host blob: version, time, lights, fog, fog amount (%), gunfire light.
// Version 2 (no gunfire byte) is still read: its host has no Gunfire Light.
constexpr uint32_t kBlobKey = 0x41544D4F;  // "ATMO"
constexpr uint8_t kBlobVersion = 3;

inline std::vector<uint8_t> EncodeBlob(const Choice& c) {
  return {kBlobVersion, c.time, c.lights, c.fog, c.fog_amount, c.gunfire};
}

inline bool DecodeBlob(const std::vector<uint8_t>& data, Choice* out) {
  if (data.size() < 5 || (data[0] != 2 && data[0] != kBlobVersion)) return false;
  if (data[0] == kBlobVersion && data.size() < 6) return false;
  out->time = std::min<uint8_t>(data[1], kTimeNight);
  out->lights = std::min<uint8_t>(data[2], kLightsBlackout);
  out->fog = std::min<uint8_t>(data[3], kFogOn);
  out->fog_amount = uint8_t(FogAmount(data[4]));
  out->gunfire = data[0] == kBlobVersion ? uint8_t(data[5] != 0) : 0;
  return true;
}

// This match's atmosphere (set at level load, PdAtmoLevelStart in main.cpp).
inline Choice g_choice;
inline Look g_look;
inline float g_flash = 0.0f;  // Blackout: the player's room's gunfire light this frame

// ---- The Arena Modifiers panel (PdArenaModsDialog in perfect_dark_app.h) -----------
// Its rows are the settings, then "Randomise all". As for the mod menu (see
// pd_mod_menu.h), the panel runs on the UI thread and never sets a cvar itself: it queues
// its changes, and PanelFrame, on the game thread once a frame, applies them, publishes
// the values for the panel to show, and saves perfect_dark.toml when the panel asks.

// A row's value is an index 0..count-1. For a choice (step 0) the cvar holds the index
// (with `random`, the last value is Random); for a number (step > 0) the cvar holds
// (index + 1) * step and there is no Random.
struct PanelRow {
  const char* label;
  const char* cvar;
  int count;
  int step;
  int def;  // the default's index
  bool random;  // the last value is Random (Randomise all sets it)
};
constexpr int kSettingRows = 5;
inline constexpr PanelRow kPanelRows[kSettingRows] = {
    {"Time of day", "pd_atmo_time", 4, 0, 0, true},
    {"Lights", "pd_atmo_lights", 3, 0, 0, true},
    {"Fog", "pd_atmo_fog", 3, 0, 0, true},
    {"Fog amount", "pd_atmo_fog_amount", 10, 10, kFogAmountDefault / 10 - 1, false},  // 10-100%
    {"Gunfire light", "pd_light_gunfire", 2, 0, 1, false},                           // Off / On
};
constexpr int kRandomiseRow = kSettingRows;  // the row after the settings
constexpr int kPanelRowCount = kSettingRows + 1;

inline bool HasRandom(int row) { return kPanelRows[row].random; }
inline int IndexToCvar(int row, int index) {
  const PanelRow& r = kPanelRows[row];
  return r.step ? (index + 1) * r.step : index;
}
inline int CvarToIndex(int row, int value) {
  const PanelRow& r = kPanelRows[row];
  return std::clamp(r.step ? value / r.step - 1 : value, 0, r.count - 1);
}

inline std::string ValueName(int row, int value) {
  if (row == 3) return std::to_string(IndexToCvar(row, value)) + "%";
  if (row == 4) return value ? "On" : "Off";
  return row == 0 ? TimeName(value) : row == 1 ? LightsName(value) : FogName(value);
}

// One line on what the selected value does.
inline const char* ValueHelp(int row, int value) {
  static const char* const kTime[] = {
      "The arena as it is.",
      "An orange sunset sky; an orange haze over everything, thicker with distance.",
      "A dark starry sky; the arena in dark blue, darker with distance.",
      "Normal, Dusk or Night, picked by the host's game at each match.",
  };
  static const char* const kLights[] = {
      "The lights as they are.",
      "Lights out: you see only what is close, until gunfire or an explosion lights the room "
      "for a moment.",
      "Normal or Blackout, picked by the host's game at each match.",
  };
  static const char* const kFog[] = {
      "No fog.",
      "Heavy fog: clear up close, thick from about 5 m. Players and objects are only greyed a "
      "little, so they stand out in it.",
      "Off or On, picked by the host's game at each match.",
  };
  if (row == 0) return kTime[std::clamp(value, 0, 3)];
  if (row == 1) return kLights[std::clamp(value, 0, 2)];
  if (row == 2) return kFog[std::clamp(value, 0, 2)];
  if (row == 3) return "How thick the fog is when Fog is on: 100% is the heaviest, 10% a light haze.";
  if (row == 4)
    return value ? "Gunfire and explosions light up the room around you for a moment (Blackout has its own)."
                 : "Gunfire doesn't light the room (as the game was).";
  return "Time, Lights and Fog on Random: each match gets its own atmosphere.";
}

struct PanelEdit {
  int row;
  int value;
};

inline std::mutex g_panel_mutex;
inline std::vector<PanelEdit> g_panel_edits;  // UI -> game thread, under g_panel_mutex
inline bool g_panel_save = false;             // UI -> game thread, under g_panel_mutex
// Game -> UI thread: the settings' indexes, this PC's role, and the match's atmosphere
// (time | lights << 4 | fog << 8 | fog amount << 16, with bit 12 while a match runs).
inline std::atomic<int> g_panel_values[kSettingRows] = {};
inline std::atomic<bool> g_panel_joined{false};
inline std::atomic<bool> g_panel_hosting{false};
inline std::atomic<int> g_panel_match{0};
// "arenamods <key>" (the test pipe): queued presses, one a frame (UI thread only).
enum class PanelKey { Up, Down, Left, Right, Confirm, Back, Reset };
inline std::deque<PanelKey> g_panel_test_keys;

// UI thread.
inline void PushPanelEdit(int row, int value) {
  std::lock_guard<std::mutex> lock(g_panel_mutex);
  g_panel_edits.push_back({row, value});
}
inline void RequestPanelSave() {
  std::lock_guard<std::mutex> lock(g_panel_mutex);
  g_panel_save = true;
}

// Game thread, once a frame (main.cpp PdNoteGameFrame). Returns true when the settings
// should be saved. A joined PC doesn't change them: the host's settings are the ones used.
inline bool PanelFrame(bool joined, bool hosting) {
  std::lock_guard<std::mutex> lock(g_panel_mutex);
  for (const PanelEdit& e : g_panel_edits) {
    if (joined || e.row < 0 || e.row >= kSettingRows) continue;
    const PanelRow& r = kPanelRows[e.row];
    const int value = std::clamp(e.value, 0, r.count - 1);
    rex::cvar::SetFlagByName(r.cvar, std::to_string(IndexToCvar(e.row, value)));
    REXLOG_INFO("[atmo] panel: {} = {} ({})", r.cvar, rex::cvar::GetFlagByName(r.cvar), ValueName(e.row, value));
  }
  g_panel_edits.clear();
  for (int i = 0; i < kSettingRows; ++i) {
    g_panel_values[i] = CvarToIndex(i, std::atoi(rex::cvar::GetFlagByName(kPanelRows[i].cvar).c_str()));
  }
  g_panel_joined = joined;
  g_panel_hosting = hosting;
  const bool save = g_panel_save;
  g_panel_save = false;
  return save;
}

}  // namespace pd::atmo
