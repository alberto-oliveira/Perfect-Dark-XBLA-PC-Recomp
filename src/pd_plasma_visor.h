// Perfect Dark XBLA PC Recomp - the Plasma Rifle's visor, the "Containment ring" (pd_plasma.h; docs/plans/plasma-rifle.md).
//
// A ring of plasma held by three clamps, as the canister on the gun. Every part says something:
//   ring      the recharge: a shot breaks it open at the top, and its two ends run round and meet again
//   clamps    the zoom: each step moves them inwards
//   cells     the rounds in the clip; the last three are pale and blink
//   sight     a dot and four short lines; white on an enemy
//   marks     brackets round a moving enemy, and the place ahead of them where the ball meets them
//   arcs      how long a coated enemy still glows
//   circles   this player's residues, also behind walls
//   numbers   the zoom at the lower left, the distance under the sight at the lower right
//
// This file only turns the State below into a list of flat shapes. perfect_dark_app.h (DrawPlasma) draws them over the
// game's picture, and tools/visor_preview.py can paint the same list on a screenshot, which the game's own screenshots
// leave out. Places are in half screen heights from the middle of the picture, y down: the picture is 2 high, and at 16:9
// 3.56 wide. Header-only, C++17, and it needs nothing of the game.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

namespace pd::plasma::visor {

constexpr float kPi = 3.14159265f;
struct P {
  float x = 0.0f, y = 0.0f;
};

// ---- What it shows (written by the game thread each frame, main.cpp PdPlasmaVisor) ----------------------------------------
struct Target {
  P at{};               // an enemy's chest on the screen,
  float size = 0.0f;    // half their height there
  bool marked = false;  // they move, in plain sight:
  P ahead{};            // put the sight here
  bool aimed = false;   // (it is there)
  float coat = 0.0f;    // 0 to 1: how much of their glow is left
};
struct State {
  float open = 0.0f;     // 0 to 1
  float charge = 1.0f;   // 0 to 1
  float ready60 = 99.0f; // since it was charged again
  float zoom = 3.0f;
  int level = 0;         // 0 to 2, and the one before the last step,
  int from = 0;
  float step60 = 99.0f;  // which was this long ago
  int rounds = 10, clip = 10;
  float metres = -1.0f;  // to what is under the sight (-1: too away)
  bool on_enemy = false;
  float hit60 = 99.0f;   // since a ball hit somebody
  bool hit_head = false;
  float clock60 = 0.0f;
  bool moves = true;     // the setting: the ring is alive
  float bright = 1.0f;   // and how bright it all is
  float aspect = 16.0f / 9.0f;
  std::vector<Target> targets;
  std::vector<P> residues;
  // For whoever is coated themselves, whatever they hold:
  float coated = 0.0f;   // 0 to 1: how much is left
  float coated_s = 0.0f; // in seconds
};
inline std::mutex g_mutex;
inline State g_state;  // under g_mutex

// ---- The shapes ------------------------------------------------------------------------------------------------------------
struct Colour {
  float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;
};
inline Colour Rgb(uint32_t rgb, float a) { return {float(rgb >> 16 & 0xFF) / 255.0f, float(rgb >> 8 & 0xFF) / 255.0f, float(rgb & 0xFF) / 255.0f, a}; }
enum Kind { kLine, kClosed, kFill, kShade, kText };
struct Shape {
  Kind kind = kLine;
  std::vector<P> at;             // kLine: through these; kClosed: back to the first; kFill: convex; kText: where (its `align`)
  Colour colour{};
  float wide = 0.0f;             // lines: how wide; text: how high
  std::vector<Colour> corners;   // kShade: four corners, each with its colour
  std::string text;
  float align = 0.0f;            // text: 0 = starts there, 0.5 = its middle, 1 = ends there
};
constexpr uint32_t kGlass = 0x06301A;   // the picture's dark green
constexpr uint32_t kLight = 0x8CFF6A, kDeep = 0x23B450, kPale = 0xE4FFD8, kWhite = 0xFFFFFF;
constexpr float kRing = 0.66f;          // the ring's radius

class Drawing {
 public:
  explicit Drawing(float alpha) : alpha_(alpha) {}
  std::vector<Shape> shapes;

  void Line(std::vector<P> at, uint32_t rgb, float a, float wide, bool closed = false) {
    if (at.size() < 2 || a * alpha_ <= 0.004f) return;
    Shape s;
    s.kind = closed ? kClosed : kLine;
    s.at = std::move(at);
    s.colour = Rgb(rgb, a * alpha_);
    s.wide = wide;
    shapes.push_back(std::move(s));
  }
  // A line that shows on any background: a dark one under it.
  void Clear(const std::vector<P>& at, uint32_t rgb, float a, float wide, bool closed = false) {
    Line(at, 0x000000, a * 0.55f, wide + 0.006f, closed);
    Line(at, rgb, a, wide, closed);
  }
  void Fill(std::vector<P> at, uint32_t rgb, float a) {
    if (a * alpha_ <= 0.004f) return;
    Shape s;
    s.kind = kFill;
    s.at = std::move(at);
    s.colour = Rgb(rgb, a * alpha_);
    shapes.push_back(std::move(s));
  }
  // Four corners, each with its own strength.
  void Shade(const P (&at)[4], uint32_t rgb, const float (&a)[4]) {
    Shape s;
    s.kind = kShade;
    s.at.assign(at, at + 4);
    for (const float v : a) s.corners.push_back(Rgb(rgb, v * alpha_));
    shapes.push_back(std::move(s));
  }
  void Text(P at, const std::string& text, uint32_t rgb, float a, float high, float align) {
    for (const bool shadow : {true, false}) {
      Shape s;
      s.kind = kText;
      const float off = shadow ? 0.003f : 0.0f;
      s.at = {{at.x + off, at.y + off}};
      s.colour = Rgb(shadow ? 0x000000 : rgb, (shadow ? 0.7f : 1.0f) * a * alpha_);
      s.wide = high;
      s.text = text;
      s.align = align;
      shapes.push_back(std::move(s));
    }
  }

 private:
  float alpha_;
};

// Angles: 0 = up, clockwise, in radians.
inline P At(float angle, float r, P middle = {}) { return {middle.x + r * std::sin(angle), middle.y - r * std::cos(angle)}; }
inline std::vector<P> Arc(float a0, float a1, float r, P middle = {}) {
  const int n = std::max(2, int(std::ceil(std::fabs(a1 - a0) * (6.0f + 26.0f * std::sqrt(r)) / kPi * 1.6f)));
  std::vector<P> out;
  for (int i = 0; i <= n; ++i) out.push_back(At(a0 + (a1 - a0) * float(i) / float(n), r, middle));
  return out;
}
// A block that lies along the ring: from angle a0 to a1, from radius r0 to r1.
inline std::vector<P> Block(float a0, float a1, float r0, float r1) { return {At(a0, r0), At(a0, r1), At(a1, r1), At(a1, r0)}; }
inline float Ease(float t) { return t = std::clamp(t, 0.0f, 1.0f), t * t * (3.0f - 2.0f * t); }
// From 0 to 1 with a small overshoot.
inline float Snap(float t) {
  t = std::clamp(t, 0.0f, 1.0f) - 1.0f;
  return 1.0f + 2.9f * t * t * t + 1.9f * t * t;
}

// How away outside the ring the clamps stand, for each step of the zoom.
constexpr float kClampOut[3] = {0.13f, 0.075f, 0.02f};

inline void DrawGlass(Drawing& d, const State& s) {
  // Dark green glass: thin inside the ring, thicker towards the edges, soft corners.
  constexpr int kSides = 48;
  const float away = std::hypot(s.aspect, 1.0f) + 0.02f;
  const float steps[][2] = {{0.0f, 0.10f}, {kRing * 0.9f, 0.13f}, {kRing * 1.25f, 0.36f}, {1.15f, 0.44f}, {away, 0.58f}};
  for (int k = 0; k + 1 < 5; ++k) {
    const float r0 = steps[k][0], r1 = steps[k + 1][0], a0 = steps[k][1], a1 = steps[k + 1][1];
    for (int i = 0; i < kSides; ++i) {
      const float u = 2.0f * kPi * float(i) / kSides, v = 2.0f * kPi * float(i + 1) / kSides;
      const P at[4] = {At(u, r0), At(u, r1), At(v, r1), At(v, r0)};
      d.Shade(at, kGlass, {a0, a1, a1, a0});
    }
  }
}

inline void DrawRing(Drawing& d, const State& s, float ignite) {
  const float beat = s.moves ? 1.0f + 0.05f * std::sin(s.clock60 * 0.07f) : 1.0f;
  const bool whole = s.charge >= 1.0f;
  const float flash = whole ? std::max(0.0f, 1.0f - s.ready60 / 14.0f) : 0.0f;
  const float reach = kPi * (whole ? 1.0f : std::max(0.02f, s.charge)) * ignite;  // each side, from the bottom up
  // Its bed, always whole.
  d.Line(Arc(0.0f, 2.0f * kPi, kRing), 0x000000, 0.45f, 0.022f);
  d.Line(Arc(0.0f, 2.0f * kPi, kRing), kDeep, 0.22f, 0.006f);
  const float a = (whole ? 0.85f : 0.55f) * beat;
  for (const float side : {1.0f, -1.0f}) {
    const std::vector<P> arc = Arc(kPi, kPi - side * reach, kRing);
    d.Line(arc, whole ? kLight : kDeep, a * 0.16f + flash * 0.25f, 0.050f + flash * 0.05f);
    d.Line(arc, whole ? kLight : kDeep, a * 0.30f, 0.026f);
    d.Line(arc, whole ? kLight : kDeep, a, 0.011f);
    if (flash > 0.0f) d.Line(arc, kWhite, flash, 0.006f);
    // The running ends are hot.
    if (!whole) {
      const P tip = At(kPi - side * reach, kRing);
      std::vector<P> dot;
      for (int i = 0; i < 10; ++i) dot.push_back(At(2.0f * kPi * float(i) / 10.0f, 0.013f, tip));
      d.Fill(dot, kPale, 0.95f);
    }
  }
  if (s.hit60 < 22.0f) {  // a hit: a ripple runs off the ring
    const float t = s.hit60 / 22.0f;
    d.Line(Arc(0.0f, 2.0f * kPi, kRing + 0.02f + 0.14f * Ease(t)), s.hit_head ? kWhite : kLight, (s.hit_head ? 0.95f : 0.6f) * (1.0f - t), s.hit_head ? 0.016f : 0.009f);
  }
}

inline void DrawClamps(Drawing& d, const State& s, float in) {
  const int level = std::clamp(s.level, 0, 2), from = std::clamp(s.from, 0, 2);
  const float out = kClampOut[from] + (kClampOut[level] - kClampOut[from]) * Snap(s.step60 / 10.0f) + 0.75f * (1.0f - in);
  for (const float angle : {0.0f, 2.0f * kPi / 3.0f, 4.0f * kPi / 3.0f}) {
    const float r = kRing + out;
    d.Fill(Block(angle - 0.115f, angle + 0.115f, r + 0.010f, r + 0.064f), 0x04140B, 0.85f);
    // The jaw: an arc with two teeth that point at the ring.
    std::vector<P> jaw = Arc(angle - 0.13f, angle + 0.13f, r + 0.010f);
    jaw.insert(jaw.begin(), At(angle - 0.13f, r - 0.022f));
    jaw.push_back(At(angle + 0.13f, r - 0.022f));
    d.Clear(jaw, kLight, 0.9f, 0.008f);
    d.Line(Arc(angle - 0.115f, angle + 0.115f, r + 0.064f), kDeep, 0.8f, 0.005f);
    // One bar lit for each step of the zoom.
    for (int k = 0; k < 3; ++k) {
      const float a = angle + (float(k) - 1.0f) * 0.066f;
      d.Fill(Block(a - 0.024f, a + 0.024f, r + 0.026f, r + 0.048f), k <= level ? kLight : kDeep, k <= level ? 0.95f : 0.28f);
    }
  }
}

inline void DrawCells(Drawing& d, const State& s) {
  // Along the lower edge, inside the ring, between the two lower clamps; they empty from the right.
  const int n = std::clamp(s.clip, 1, 40);
  const float half = 0.62f, step = 2.0f * half / float(n), gap = std::min(0.014f, step * 0.18f);
  const bool low = s.rounds <= 3, blink = !s.moves || std::fmod(s.clock60, 40.0f) < 26.0f;
  for (int k = 0; k < n; ++k) {
    const float a = kPi + half - step * float(k);
    const std::vector<P> cell = Block(a - gap, a - step + gap, kRing - 0.062f, kRing - 0.030f);
    const bool full = k < s.rounds;
    d.Fill(cell, 0x04140B, 0.55f);
    if (full) d.Fill(cell, low ? kPale : kLight, low && !blink ? 0.30f : 0.85f);
    else d.Line(cell, kDeep, 0.45f, 0.003f, true);
  }
}

inline void DrawSight(Drawing& d, const State& s) {
  const uint32_t rgb = s.on_enemy ? kWhite : kLight;
  const float a = s.on_enemy ? 1.0f : 0.85f;
  for (int k = 0; k < 4; ++k) {
    const float angle = float(k) * kPi / 2.0f;
    d.Clear({At(angle, 0.030f), At(angle, k == 2 ? 0.105f : 0.075f)}, rgb, a, 0.005f);
  }
  for (const auto& [r, colour] : {std::pair{0.0085f, 0x000000u}, std::pair{0.0055f, rgb}}) {
    std::vector<P> dot;
    for (int i = 0; i < 10; ++i) dot.push_back(At(2.0f * kPi * float(i) / 10.0f, r));
    d.Fill(dot, colour, a);
  }
}

inline void DrawTarget(Drawing& d, const Target& t) {
  const float r = std::clamp(t.size, 0.035f, 1.2f), w = std::max(0.030f, r * 0.55f);
  if (t.marked) {
    const float arm = std::clamp(r * 0.28f, 0.014f, 0.07f);
    for (int k = 0; k < 4; ++k) {
      const float sx = k & 1 ? 1.0f : -1.0f, sy = k & 2 ? 1.0f : -1.0f;
      d.Clear({{t.at.x + sx * (w - arm), t.at.y + sy * r}, {t.at.x + sx * w, t.at.y + sy * r}, {t.at.x + sx * w, t.at.y + sy * (r - arm)}}, kLight, 0.75f, 0.005f);
    }
    // A dotted line to the place ahead of them, and the diamond on it.
    const float dx = t.ahead.x - t.at.x, dy = t.ahead.y - t.at.y, away = std::hypot(dx, dy), size = 0.022f;
    for (float at = 0.016f; at < away - size; at += 0.026f) {
      const float u = at / away, v = std::min(1.0f, (at + 0.010f) / away);
      d.Clear({{t.at.x + dx * u, t.at.y + dy * u}, {t.at.x + dx * v, t.at.y + dy * v}}, kLight, 0.6f, 0.004f);
    }
    const std::vector<P> diamond{{t.ahead.x, t.ahead.y - size}, {t.ahead.x + size, t.ahead.y}, {t.ahead.x, t.ahead.y + size}, {t.ahead.x - size, t.ahead.y}};
    if (t.aimed) d.Fill(diamond, kPale, 0.55f);
    d.Clear(diamond, t.aimed ? kWhite : kLight, 1.0f, 0.006f, true);
  }
  if (t.coat > 0.0f) {  // the glow's clock, beside them
    const P middle{t.at.x + w + 0.045f, t.at.y - r};
    d.Line(Arc(0.0f, 2.0f * kPi, 0.020f, middle), 0x000000, 0.5f, 0.012f);
    d.Line(Arc(0.0f, 2.0f * kPi * t.coat, 0.020f, middle), kLight, 0.95f, 0.007f);
  }
}

// The green at the edges of a coated player's own screen, and what is left of it.
inline void DrawCoated(Drawing& d, const State& s) {
  const float a = 0.30f * std::min(1.0f, s.coated * 4.0f) * (s.moves ? 0.85f + 0.15f * std::sin(s.clock60 * 0.16f) : 1.0f), x = s.aspect, in = 0.26f;
  const auto edge = [&](P a0, P a1, P b1, P b0) { d.Shade({a0, a1, b1, b0}, kLight, {a, a, 0.0f, 0.0f}); };
  edge({-x, -1}, {x, -1}, {x, -1 + in}, {-x, -1 + in});
  edge({-x, 1}, {x, 1}, {x, 1 - in}, {-x, 1 - in});
  edge({-x, -1}, {-x, 1}, {-x + in, 1}, {-x + in, -1});
  edge({x, -1}, {x, 1}, {x - in, 1}, {x - in, -1});
  const P middle{0.0f, 0.80f};
  d.Line(Arc(0.0f, 2.0f * kPi, 0.055f, middle), 0x000000, 0.5f, 0.018f);
  d.Line(Arc(0.0f, 2.0f * kPi * std::clamp(s.coated, 0.0f, 1.0f), 0.055f, middle), kLight, 0.95f, 0.010f);
  char text[8];
  std::snprintf(text, sizeof text, "%d", int(std::ceil(s.coated_s)));
  d.Text({middle.x, middle.y - 0.030f}, text, kPale, 1.0f, 0.060f, 0.5f);
}

inline std::vector<Shape> Shapes(const State& s) {
  std::vector<Shape> out;
  if (s.coated > 0.0f) {
    Drawing edge(1.0f);
    DrawCoated(edge, s);
    out = std::move(edge.shapes);
  }
  if (s.open <= 0.0f) return out;
  // Opening: the clamps come in first, then the ring is lit between them; the rest fades in with it.
  const float in = Ease(s.open / 0.6f), ignite = Ease((s.open - 0.35f) / 0.65f);
  Drawing glass(in);
  DrawGlass(glass, s);
  Drawing d(std::clamp(s.bright, 0.1f, 1.0f) * in), late(std::clamp(s.bright, 0.1f, 1.0f) * ignite);
  for (const P& r : s.residues) {
    const float size = 0.018f + (s.moves ? 0.003f * std::sin(s.clock60 * 0.12f) : 0.0f);
    late.Clear(Arc(0.0f, 2.0f * kPi, size, r), kLight, 0.8f, 0.005f, true);
  }
  for (const Target& t : s.targets) DrawTarget(late, t);
  DrawRing(d, s, ignite);
  DrawClamps(d, s, in);
  DrawCells(late, s);
  DrawSight(late, s);
  char text[24];
  std::snprintf(text, sizeof text, "%gx", double(s.zoom));
  late.Text({-0.90f, 0.52f}, text, kLight, 0.95f, 0.085f, 1.0f);
  if (s.metres >= 0.0f) std::snprintf(text, sizeof text, "%d m", int(std::lround(s.metres)));
  else std::snprintf(text, sizeof text, "--- m");
  late.Text({0.90f, 0.53f}, text, s.on_enemy ? kWhite : kLight, 0.95f, 0.060f, 0.0f);
  for (Drawing* part : {&glass, &d, &late}) out.insert(out.end(), std::make_move_iterator(part->shapes.begin()), std::make_move_iterator(part->shapes.end()));
  return out;
}

// The list as text, for tools/visor_preview.py: kind, width, align, colour, points, text.
inline std::string Dump(const std::vector<Shape>& shapes) {
  std::string out;
  char part[96];
  for (const Shape& s : shapes) {
    std::snprintf(part, sizeof part, "%d %.4f %.2f %.3f,%.3f,%.3f,%.3f", int(s.kind), s.wide, s.align, s.colour.r, s.colour.g, s.colour.b, s.colour.a);
    out += part;
    for (size_t i = 0; i < s.at.size(); ++i) {
      std::snprintf(part, sizeof part, " %.4f,%.4f", s.at[i].x, s.at[i].y);
      out += part;
      if (i < s.corners.size()) std::snprintf(part, sizeof part, ",%.3f,%.3f,%.3f,%.3f", s.corners[i].r, s.corners[i].g, s.corners[i].b, s.corners[i].a), out += part;
    }
    if (!s.text.empty()) out += " |" + s.text;
    out += "\n";
  }
  return out;
}

}  // namespace pd::plasma::visor
