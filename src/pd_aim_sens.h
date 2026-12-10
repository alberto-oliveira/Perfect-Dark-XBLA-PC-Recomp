// Perfect Dark XBLA PC Recomp - aim sensitivity (mouse).
//
// The port's mouse look (perfect_dark_app.h OnMouseLookDelta) turns the view by a fixed
// number of degrees for each count of mouse movement (0.08 x Mouse Sensitivity). This mod
// changes that number in two ways:
//
//   - Aim Sensitivity: while the player aims (holds the Aim button, right mouse button by
//     default), the turn is pd_aim_sensitivity percent of the normal one. 50 = half as fast,
//     for fine shots. It is a percentage, so changing Mouse Sensitivity keeps the ratio.
//
//   - Zoom matching (pd_aim_zoom_match): a zoomed view (the Longshot's 10x/30x/50x, the
//     Farsight, the small zoom some guns have while aiming) shows a narrower slice of the
//     world, so a turn of one degree moves the picture much further across the screen. The
//     turn is scaled down by how much the view is zoomed, so moving the mouse by some
//     distance moves the picture by about the same share of the screen at every zoom.
//
// Both only change how far this PC's own mouse turns the view. Nothing travels over the
// network: in Combat Simulator each PC runs its own player and sends the result, the view
// angles, as the game always does. A gamepad's right stick goes through the game's own
// aiming code and is not affected.
//
// The player fields come from the sniper mod (pd_sniper.h): insightaimmode (player+296,
// 1 while aiming) and zoominfovy (player+6256, the view's vertical field of view in
// degrees: 60 unzoomed).
#pragma once

#include <cmath>
#include <cstdint>

#include <rex/cvar.h>

#include "pd_player.h"
#include "pd_sniper.h"

REXCVAR_DECLARE(int32_t, pd_aim_sensitivity);
REXCVAR_DECLARE(bool, pd_aim_zoom_match);

namespace pd::aimsens {

// The choices the menu row (Settings > Keyboard & Mouse > Aim Sensitivity) offers, in
// percent of Mouse Sensitivity: 10% to 150% in steps of 10. A value typed into
// perfect_dark.toml may be anything in the setting's range; the row then shows the nearest
// choice.
constexpr int kPresets[] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150};
constexpr int kPresetCount = int(sizeof(kPresets) / sizeof(kPresets[0]));

// The preset nearest to `percent` (its index in kPresets).
inline int NearestPreset(int percent) {
  int best = 0;
  for (int i = 1; i < kPresetCount; ++i) {
    if (std::abs(kPresets[i] - percent) < std::abs(kPresets[best] - percent)) best = i;
  }
  return best;
}

// How much a zoomed view's turn is scaled, for a vertical field of view of `fovy` degrees.
//
// What the eye sees is the picture, not the angle: an object 1 degree off the centre of the
// view is drawn at a distance proportional to tan(1 degree) / tan(fovy / 2) from the centre,
// in screen heights. Keeping that the same as in the unzoomed 60 degree view gives
//
//     scale = tan(fovy / 2) / tan(60 / 2)
//
// (about fovy / 60 for small angles: 0.09 at 6 degrees, 0.018 at 1.2 degrees). An unzoomed
// view gives exactly 1, a wider one (never seen in play) is left alone.
inline float ZoomFactor(float fovy) {
  constexpr float kNormalFovY = 60.0f;
  if (!(fovy > 0.0f) || fovy >= kNormalFovY) return 1.0f;
  constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
  const double scale = std::tan(double(fovy) * 0.5 * kDegToRad) / std::tan(double(kNormalFovY) * 0.5 * kDegToRad);
  return float(scale);
}

// What the factor below was made of, for the debug log and the test pipe.
struct Parts {
  bool aiming = false;
  float fovy = 60.0f;
  float aim = 1.0f;   // the Aim Sensitivity part (1 when not aiming)
  float zoom = 1.0f;  // the zoom part (1 when not zoomed or zoom matching is off)
  float factor = 1.0f;
};

// The factor this PC's mouse turn is multiplied by right now. `base` is guest memory;
// the local player is players[0] on every PC. With no player (menus, loading) it is 1.
inline Parts Compute(const uint8_t* base) {
  Parts p;
  const uint32_t me = pd::player::Player(base, 0);
  if (!me) return p;
  p.aiming = pd::sniper::Aiming(base, me);
  p.fovy = pd::sniper::ViewFovY(base, me);  // 60 when the field holds nonsense
  if (p.aiming) {
    // pd_aim_sensitivity is range-checked by the setting itself (10-300).
    p.aim = float(REXCVAR_GET(pd_aim_sensitivity)) / 100.0f;
  }
  // The zoom part is not tied to the Aim button: the view zooms out over a few frames
  // after the button is let go, and following the field of view keeps the turn smooth
  // through those frames instead of jumping back to full speed at once.
  if (REXCVAR_GET(pd_aim_zoom_match)) p.zoom = ZoomFactor(p.fovy);
  p.factor = p.aim * p.zoom;
  return p;
}

inline float Factor(const uint8_t* base) { return Compute(base).factor; }

}  // namespace pd::aimsens
