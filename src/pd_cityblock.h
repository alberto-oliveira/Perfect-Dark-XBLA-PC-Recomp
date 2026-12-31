// Perfect Dark XBLA PC Recomp - a way through the arena in "city blocks": straight pieces along the world's axes (x, y, z)
// with right-angled corners, as a taxi drives through a town. Made for the Beetle's laser (pd_beetle.h).
//
// The arenas have a net of points that the simulants walk along (pd_autopilot.h, Graph). Its shortest way from one place to
// another is a zigzag of slanted steps. Square() turns that list of stops into right angles:
//   - From where it stands, it looks for the farthest stop that it can reach with one turn (or two, if the height differs
//     too) without touching a wall. It tries the last stop first, then halves the distance.
//   - If not even the next stop can be reached like that (stairs, slanted corridors), it takes that one step as it is.
// Whether something is in the way is the caller's business: `clear` says if a straight line between two points is free.
//
// Header-only, C++17, no game code.
#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "pd_ricochet.h"  // Vec

namespace pd::cityblock {

using ricochet::Vec;
using Clear = std::function<bool(Vec, Vec)>;

struct Way {
  std::vector<Vec> points;  // the corners, with both ends
  bool walkable = false;    // there is a way to walk: it never goes through a wall
  int slanted = 0;          // steps that could not be squared
};
inline float Length(const std::vector<Vec>& points) {
  float sum = 0.0f;
  for (size_t i = 1; i < points.size(); ++i) sum += ricochet::Length(points[i] - points[i - 1]);
  return sum;
}
// The place `along` units down the line, and in `leg` the number of the piece it is on.
inline Vec At(const std::vector<Vec>& points, float along, size_t* leg = nullptr) {
  for (size_t i = 1; i < points.size(); ++i) {
    const Vec step = points[i] - points[i - 1];
    const float length = ricochet::Length(step);
    if (leg) *leg = i - 1;
    if (along <= length && length > 0.0f) return points[i - 1] + step * (std::max(0.0f, along) / length);
    along -= length;
  }
  return points.empty() ? Vec{} : points.back();
}

inline float& Axis(Vec& v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

// From a to b along the axes: the corners between them and b, added to `out`. An axis on which they are nearly level isn't
// worth a corner: it is taken along on the longest piece, which then slants a little. `last` = the axis of the piece
// before (-1: none): going on along it saves a corner. False: no order of the pieces is free of walls.
inline bool Turn(Vec a, Vec b, const Clear& clear, int* last, std::vector<Vec>* out) {
  Vec way = b - a;
  int longest = 0;
  for (int i = 1; i < 3; ++i) {
    if (std::abs(Axis(way, i)) > std::abs(Axis(way, longest))) longest = i;
  }
  const float worth = std::max(40.0f, 0.07f * std::abs(Axis(way, longest)));
  std::vector<int> axes{longest};
  Vec pieces[3]{};
  for (int i = 0; i < 3; ++i) {
    const bool own = i == longest || std::abs(Axis(way, i)) > worth;
    if (own && i != longest) axes.push_back(i);
    Axis(pieces[own ? i : longest], i) += Axis(way, i);
  }
  std::sort(axes.begin(), axes.end());
  // Every order of the pieces, those that go on straight first.
  std::vector<std::vector<int>> orders;
  do orders.push_back(axes);
  while (std::next_permutation(axes.begin(), axes.end()));
  std::stable_sort(orders.begin(), orders.end(), [&](const auto& x, const auto& y) { return (x[0] == *last) > (y[0] == *last); });
  for (const std::vector<int>& order : orders) {
    Vec at = a;
    std::vector<Vec> corners;
    bool free = true;
    for (const int axis : order) {
      const Vec next = at + pieces[axis];
      if (!(free = clear(at, next))) break;
      corners.push_back(next);
      at = next;
    }
    if (!free) continue;
    out->insert(out->end(), corners.begin(), corners.end());
    *last = order.back();
    return true;
  }
  return false;
}

// Takes out points that are no corners: two at the same place, one in the middle of a straight piece, or one where the way
// only turns back on itself.
inline void Tidy(std::vector<Vec>* points) {
  std::vector<Vec> out;
  for (const Vec& p : *points) {
    if (!out.empty() && ricochet::Length(p - out.back()) < 1.0f) continue;
    if (out.size() >= 2) {
      const Vec before = out.back() - out[out.size() - 2], next = p - out.back();
      if (std::abs(ricochet::Dot(before, next)) > 0.9995f * ricochet::Length(before) * ricochet::Length(next)) out.pop_back();
    }
    out.push_back(p);
  }
  *points = std::move(out);
}

// The way along `stops`, of which each can be reached from the one before it on foot.
inline Way Square(const std::vector<Vec>& stops, const Clear& clear) {
  Way way;
  if (stops.size() < 2) return way;
  way.walkable = true;
  way.points = {stops[0]};
  int last = -1;
  for (size_t i = 0; i + 1 < stops.size();) {
    size_t j = stops.size() - 1;
    while (!Turn(stops[i], stops[j], clear, &last, &way.points)) {
      if (j == i + 1) {
        way.points.push_back(stops[j]);  // as it is
        ++way.slanted;
        last = -1;
        break;
      }
      j = i + (j - i) / 2;
    }
    i = j;
  }
  Tidy(&way.points);
  return way;
}

// Without a way to walk: three straight pieces, whatever is between.
inline Way Blind(Vec a, Vec b) {
  Way way;
  int last = -1;
  way.points = {a};
  Turn(a, b, [](Vec, Vec) { return true; }, &last, &way.points);
  Tidy(&way.points);
  return way;
}

}  // namespace pd::cityblock
