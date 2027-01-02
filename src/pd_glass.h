// Perfect Dark XBLA PC Recomp - glass: does a pane stand between two points?
//
// The game keeps a pane of glass as an object of its own kind, and its line tests (cd_test_los) are
// no good for the custom weapons' shots there (measured 2026-12-29):
//   - a search for walls and doors doesn't know glass at all;
//   - a pane that lies flat (Grid's glass floor) is marked as a floor and not as a wall, and the test
//     misses some spots of it even when it asks for floors;
//   - for a standing pane the "surface direction" it gives is always straight up, so whatever
//     bounced off one climbed it.
// So this looks at the panes themselves. Once a frame Collect() lists the ones that are there, and
// Between() tests a line against their exact shapes. A broken pane keeps its object and its shape,
// since it grows back after 20 seconds; until then the game has it switched off (prop+1, bit 4).
//
// An object's collision ("geo", obj+68, N64 struct geo):
//   type 1, a flat piece:   {u8 1, u8 corners, u16 flags, ...} +16: f32 x, y, z of each corner
//   type 2, a standing one: {u8 2, u8 corners, u16 flags}, +4 f32 top, +8 f32 bottom,
//                           +12: f32 x, z of each corner, seen from above. The Atrium's glass roof
//                           is of this type too, with its top and bottom at the same height.
//
// Header-only, C++17.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "pd_drone.h"
#include "pd_player.h"
#include "pd_ricochet.h"

namespace pd::glass {

namespace pl = pd::player;
using ricochet::Vec;

constexpr uint8_t kObjGlass = 0x2A, kObjTintedGlass = 0x2F;  // obj+3, the kind of object (N64 OBJTYPE_*)
constexpr uint32_t kObjHidden2 = 16, kNoCollision = 0x400;   // the bit the game skips an object's geo for (0x8220BF10)
constexpr uint32_t kObjGeo = 68;
constexpr uint8_t kPropEnabled = 4;                          // prop+1: off while a pane is broken
constexpr int kCornersMost = 8;

struct Pane {
  uint32_t obj = 0;              // the game's object
  bool flat = false;
  int corners = 0;
  Vec corner[kCornersMost];      // a standing one's: y = 0
  float top = 0.0f, bottom = 0.0f;  // a standing one's
};
inline std::vector<Pane> g_panes;

// The panes that are there now, from the game's list of props in use.
inline void Collect(const uint8_t* base) {
  g_panes.clear();
  uint32_t prop = pl::LoadU32(base, drone::kPropList);
  for (int i = 0; prop && i < 4000; ++i, prop = pl::LoadU32(base, prop + drone::kPropNext)) {
    if (base[prop] != drone::kPropTypeObj || !(base[prop + 1] & kPropEnabled)) continue;
    const uint32_t obj = pl::LoadU32(base, prop + 4);
    if (!obj || (base[obj + 3] != kObjGlass && base[obj + 3] != kObjTintedGlass)) continue;
    const uint32_t geo = pl::LoadU32(base, obj + kObjGeo);
    if (!geo || (pl::LoadU32(base, obj + kObjHidden2) & kNoCollision)) continue;
    Pane p;
    p.obj = obj;
    p.flat = base[geo] == 1;
    p.corners = base[geo + 1];
    if ((!p.flat && base[geo] != 2) || p.corners < 3 || p.corners > kCornersMost) continue;
    for (int c = 0; c < p.corners; ++c) {
      if (p.flat) {
        const pl::Vec v = pl::LoadVec(base, geo + 16 + uint32_t(c) * 12);
        p.corner[c] = {v.x, v.y, v.z};
      } else {
        p.corner[c] = {pl::LoadF32(base, geo + 12 + uint32_t(c) * 8), 0.0f, pl::LoadF32(base, geo + 16 + uint32_t(c) * 8)};
      }
    }
    if (!p.flat) {
      p.top = pl::LoadF32(base, geo + 4);
      p.bottom = pl::LoadF32(base, geo + 8);
    }
    g_panes.push_back(p);
  }
}

inline Vec Cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

// Where the line from `a` to `b` meets the flat piece with these corners: how far along (0-1), or 2 = not
// at all. `normal`: the way the piece faces, of any length.
inline float MeetsFlat(const Vec* corner, int corners, Vec a, Vec b, Vec* normal) {
  // Its corners may repeat, so it takes the first two edges that make an angle.
  Vec n{};
  for (int i = 1; i + 1 < corners && ricochet::Length(n) < 0.001f; ++i) {
    n = Cross(corner[i] - corner[0], corner[i + 1] - corner[0]);
  }
  const Vec way = b - a;
  const float against = ricochet::Dot(way, n);
  if (std::fabs(against) < 1.0e-6f) return 2.0f;  // along the piece
  const float t = ricochet::Dot(corner[0] - a, n) / against;
  if (t < 0.0f || t > 1.0f) return 2.0f;
  const Vec at = a + way * t;
  // Inside: on the same side of every edge.
  bool left = false, right = false;
  for (int i = 0; i < corners; ++i) {
    const Vec from = corner[i], to = corner[(i + 1) % corners];
    const float side = ricochet::Dot(Cross(to - from, at - from), n);
    if (side > 0.0f) left = true;
    if (side < 0.0f) right = true;
  }
  if (left && right) return 2.0f;
  *normal = n;
  return t;
}

// Where the line from `a` to `b` first meets pane `p`, as MeetsFlat().
inline float Meets(const Pane& p, Vec a, Vec b, Vec* normal) {
  if (p.flat) return MeetsFlat(p.corner, p.corners, a, b, normal);
  const Vec way = b - a;
  float first = 2.0f;
  // A standing one: each of its sides is an upright rectangle over one edge.
  for (int i = 0; i < p.corners; ++i) {
    const Vec from = p.corner[i], edge = p.corner[(i + 1) % p.corners] - from;
    const float across = way.x * edge.z - way.z * edge.x;
    if (std::fabs(across) < 1.0e-6f) continue;  // no edge, or the line runs along it
    const float dx = from.x - a.x, dz = from.z - a.z;
    const float t = (dx * edge.z - dz * edge.x) / across;   // how far along the line
    const float k = (dx * way.z - dz * way.x) / across;     // and along the edge
    const float y = a.y + way.y * t;
    if (t < 0.0f || t > 1.0f || k < 0.0f || k > 1.0f || y < p.bottom || y > p.top || t >= first) continue;
    first = t;
    *normal = {edge.z, 0.0f, -edge.x};
  }
  // And its top and its bottom.
  for (const float height : {p.top, p.bottom}) {
    Vec corner[kCornersMost], n{};
    for (int i = 0; i < p.corners; ++i) corner[i] = {p.corner[i].x, height, p.corner[i].z};
    const float t = MeetsFlat(corner, p.corners, a, b, &n);
    if (t >= first) continue;
    first = t;
    *normal = n;
  }
  return first;
}

// The first pane between two points. `at`, `normal` (or null): where, and the way it faces there, unit,
// towards `a`.
inline bool Between(Vec a, Vec b, Vec* at = nullptr, Vec* normal = nullptr) {
  float first = 2.0f;
  Vec faces{};
  for (const Pane& p : g_panes) {
    Vec n{};
    const float t = Meets(p, a, b, &n);
    if (t < first) {
      first = t;
      faces = n;
    }
  }
  if (first > 1.0f) return false;
  if (at) *at = a + (b - a) * first;
  if (normal) {
    faces = faces * (1.0f / std::max(ricochet::Length(faces), 0.001f));
    *normal = ricochet::Dot(b - a, faces) > 0.0f ? faces * -1.0f : faces;
  }
  return true;
}

// The point of a flat piece with these corners that is nearest to `from`.
inline Vec NearestOnFlat(const Vec* corner, int corners, Vec from) {
  // Straight above or below the piece: the foot of the perpendicular.
  Vec n{};
  for (int i = 1; i + 1 < corners && ricochet::Length(n) < 0.001f; ++i) n = Cross(corner[i] - corner[0], corner[i + 1] - corner[0]);
  const float size = ricochet::Length(n);
  if (size >= 0.001f) {
    n = n * (1.0f / size);
    const Vec foot = from - n * ricochet::Dot(from - corner[0], n);
    Vec faces{};
    if (MeetsFlat(corner, corners, foot + n, foot - n, &faces) <= 1.0f) return foot;
  }
  // Beside it: the nearest point of its edges.
  Vec best = corner[0];
  for (int i = 0; i < corners; ++i) {
    const Vec edge = corner[(i + 1) % corners] - corner[i];
    const float length2 = ricochet::Dot(edge, edge);
    const float along = length2 > 0.0f ? std::clamp(ricochet::Dot(from - corner[i], edge) / length2, 0.0f, 1.0f) : 0.0f;
    const Vec at = corner[i] + edge * along;
    if (ricochet::Length(at - from) < ricochet::Length(best - from)) best = at;
  }
  return best;
}

// The point of pane `p` that is nearest to `from`.
inline Vec Nearest(const Pane& p, Vec from) {
  if (p.flat) return NearestOnFlat(p.corner, p.corners, from);
  // A standing one: seen from above first (its corners have y = 0), then the height.
  Vec at = NearestOnFlat(p.corner, p.corners, {from.x, 0.0f, from.z});
  at.y = std::clamp(from.y, std::min(p.bottom, p.top), std::max(p.bottom, p.top));
  return at;
}

}  // namespace pd::glass
