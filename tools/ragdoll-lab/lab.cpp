// The ragdoll lab: runs the ragdolls' physics (src/pd_ragdoll_physics.h) outside the game, from poses
// recorded in the game, and draws what happens as one picture: a row per death, a column per moment.
//   lab <mesh.txt> <starts.txt> <out.ppm> <scene> [push] [first] [rows] [turns]
// See README.md. Not part of the game's build.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <chrono>

#include "../../src/pd_ragdoll_physics.h"

using namespace pd::ragdoll;

// ---- A small world: boxes, and one slope ----------------------------------------------------------------
struct Box { V3 lo, hi; };
struct Scene : World {
  std::vector<Box> boxes;
  float slope = 0;  // the floor rises by this much per unit of x (0 = flat)
  bool slope_on = false;
  int asked = 0, spare = 1000000;
  int Spare() const override { return spare; }
  bool Floor(const V3& at, float* height) override {
    ++asked;
    bool found = false;
    float best = -1e9f;
    auto take = [&](float y) { if (y <= at.y + 10 && y > best) { best = y; found = true; } };
    if (slope_on) take(at.x * slope);
    for (const Box& b : boxes)
      if (at.x >= b.lo.x && at.x <= b.hi.x && at.z >= b.lo.z && at.z <= b.hi.z) take(b.hi.y);
    *height = best;
    return found;
  }
  bool Ray(const V3& from, const V3& to, V3* hit, V3* normal) override {
    ++asked;
    const V3 d = to - from;
    float best = 1.0f;
    bool found = false;
    const float p[3] = {from.x, from.y, from.z}, v[3] = {d.x, d.y, d.z};
    for (const Box& b : boxes) {
      const float lo[3] = {b.lo.x, b.lo.y, b.lo.z}, hi[3] = {b.hi.x, b.hi.y, b.hi.z};
      float t0 = 0, t1 = 1;
      int axis = -1;
      bool miss = false;
      for (int i = 0; i < 3 && !miss; ++i) {
        if (std::fabs(v[i]) < 1e-9f) { miss = p[i] < lo[i] || p[i] > hi[i]; continue; }
        float a = (lo[i] - p[i]) / v[i], c = (hi[i] - p[i]) / v[i];
        if (a > c) std::swap(a, c);
        if (a > t0) { t0 = a; axis = i; }
        t1 = std::min(t1, c);
        if (t0 > t1) miss = true;
      }
      if (miss || axis < 0 || t0 >= best) continue;
      best = t0;
      found = true;
      *normal = {axis == 0 ? (v[0] > 0 ? -1.f : 1.f) : 0, axis == 1 ? (v[1] > 0 ? -1.f : 1.f) : 0, axis == 2 ? (v[2] > 0 ? -1.f : 1.f) : 0};
    }
    if (slope_on) {
      const float f0 = from.y - from.x * slope, f1 = to.y - to.x * slope;
      if (f0 > 0 && f1 <= 0 && f0 / (f0 - f1) < best) {
        best = f0 / (f0 - f1);
        found = true;
        *normal = Normalize(V3{-slope, 1, 0});
      }
    }
    if (found) *hit = from + d * best;
    return found;
  }
};

Scene MakeScene(const std::string& name) {
  Scene s;
  const Box floor = {{-2000, -100, -2000}, {2000, 0, 2000}};
  if (name == "slope") { s.slope_on = true; s.slope = 0.45f; return s; }
  if (name == "ledge") { s.boxes.push_back({{-2000, -400, -2000}, {25, 0, 2000}}); s.boxes.push_back({{-2000, -400, -2000}, {2000, -150, 2000}}); return s; }
  if (name == "stairs") {  // going down towards +x
    s.boxes.push_back({{-2000, -900, -2000}, {15, 0, 2000}});
    for (int i = 0; i < 12; ++i) s.boxes.push_back({{15.f + 28 * i, -900, -2000}, {43.f + 28 * i, -16.f * (i + 1), 2000}});
    s.boxes.push_back({{15.f + 28 * 12, -900, -2000}, {2000, -16.f * 12, 2000}});
    return s;
  }
  s.boxes.push_back(floor);
  if (name == "wall") s.boxes.push_back({{45, -100, -2000}, {90, 400, 2000}});
  if (name == "corner") { s.boxes.push_back({{45, -100, -2000}, {90, 400, 2000}}); s.boxes.push_back({{-2000, -100, 45}, {2000, 400, 90}}); }
  if (name == "crate") s.boxes.push_back({{35, 0, -40}, {110, 45, 40}});
  return s;
}

// ---- Drawing ----------------------------------------------------------------------------------------------
struct Picture {
  int w, h;
  std::vector<uint8_t> rgb;
  std::vector<float> depth;
  Picture(int w, int h) : w(w), h(h), rgb(size_t(w * h * 3), 40), depth(size_t(w * h), 1e9f) {}
};
struct Camera { V3 at, right, up, ahead; float zoom; int x0, y0, w, h; };
Camera Look(V3 at, V3 target, float zoom, int x0, int y0, int w, int h) {
  Camera c;
  c.at = at;
  c.ahead = Normalize(target - at);
  c.right = Normalize(Cross(c.ahead, {0, 1, 0}));
  c.up = Cross(c.right, c.ahead);
  c.zoom = zoom; c.x0 = x0; c.y0 = y0; c.w = w; c.h = h;
  return c;
}
void Triangle(Picture& pic, const Camera& c, const V3 (&t)[3], const float (&colour)[3], bool grid) {
  V3 s[3];
  for (int i = 0; i < 3; ++i) {
    const V3 d = t[i] - c.at;
    const float z = Dot(d, c.ahead);
    if (z < 5) return;
    s[i] = {c.x0 + c.w * 0.5f + Dot(d, c.right) / z * c.zoom, c.y0 + c.h * 0.5f - Dot(d, c.up) / z * c.zoom, 1 / z};
  }
  const float area = (s[1].x - s[0].x) * (s[2].y - s[0].y) - (s[2].x - s[0].x) * (s[1].y - s[0].y);
  if (std::fabs(area) < 1e-6f) return;
  const V3 n = Normalize(Cross(t[1] - t[0], t[2] - t[0]));
  const float light = 0.35f + 0.65f * std::fabs(Dot(n, Normalize(V3{0.4f, 0.8f, 0.45f})));
  const int xa = std::max(c.x0, int(std::min({s[0].x, s[1].x, s[2].x}))), xb = std::min(c.x0 + c.w - 1, int(std::max({s[0].x, s[1].x, s[2].x})) + 1);
  const int ya = std::max(c.y0, int(std::min({s[0].y, s[1].y, s[2].y}))), yb = std::min(c.y0 + c.h - 1, int(std::max({s[0].y, s[1].y, s[2].y})) + 1);
  for (int y = ya; y <= yb; ++y)
    for (int x = xa; x <= xb; ++x) {
      const float px = x + 0.5f, py = y + 0.5f;
      const float u = ((s[1].x - px) * (s[2].y - py) - (s[2].x - px) * (s[1].y - py)) / area;
      const float v = ((s[2].x - px) * (s[0].y - py) - (s[0].x - px) * (s[2].y - py)) / area;
      const float w = 1 - u - v;
      if (u < 0 || v < 0 || w < 0) continue;
      const float iz = u * s[0].z + v * s[1].z + w * s[2].z, z = 1 / iz;
      const size_t k = size_t(y * pic.w + x);
      if (z >= pic.depth[k]) continue;
      pic.depth[k] = z;
      float l = light;
      if (grid) {
        const V3 p = (t[0] * (u * s[0].z) + t[1] * (v * s[1].z) + t[2] * (w * s[2].z)) * z;
        const int check = int(std::floor(p.x / 25)) + int(std::floor(p.z / 25)) + int(std::floor(p.y / 25 + 0.01f));
        l *= (check & 1) ? 0.85f : 1.0f;
      }
      for (int i = 0; i < 3; ++i) pic.rgb[k * 3 + size_t(i)] = uint8_t(std::clamp(colour[i] * l, 0.0f, 255.0f));
    }
}
void Quad(Picture& pic, const Camera& c, V3 a, V3 b, V3 d, V3 e, const float (&colour)[3]) {
  // Cut into small ones, so that the parts behind the camera are left out cleanly.
  const int n = 16;
  auto at = [&](int i, int k) { const float u = float(i) / n, v = float(k) / n; return (a * (1 - u) + b * u) * (1 - v) + (e * (1 - u) + d * u) * v; };
  for (int i = 0; i < n; ++i)
    for (int k = 0; k < n; ++k) {
      Triangle(pic, c, {at(i, k), at(i + 1, k), at(i + 1, k + 1)}, colour, true);
      Triangle(pic, c, {at(i, k), at(i + 1, k + 1), at(i, k + 1)}, colour, true);
    }
}
void DrawScene(Picture& pic, const Camera& c, const Scene& s, const V3& near) {
  const float grey[3] = {150, 155, 165}, wall[3] = {120, 130, 150};
  const float r = 220;
  if (s.slope_on)
    Quad(pic, c, {near.x - r, (near.x - r) * s.slope, near.z - r}, {near.x + r, (near.x + r) * s.slope, near.z - r},
         {near.x + r, (near.x + r) * s.slope, near.z + r}, {near.x - r, (near.x - r) * s.slope, near.z + r}, grey);
  for (const Box& b : s.boxes) {
    const V3 lo = {std::max(b.lo.x, near.x - r), std::max(b.lo.y, near.y - r), std::max(b.lo.z, near.z - r)};
    const V3 hi = {std::min(b.hi.x, near.x + r), std::min(b.hi.y, near.y + r), std::min(b.hi.z, near.z + r)};
    if (lo.x >= hi.x || lo.y >= hi.y || lo.z >= hi.z) continue;
    Quad(pic, c, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, grey);
    for (float x : {lo.x, hi.x}) if ((x == lo.x) == (c.at.x < x)) Quad(pic, c, {x, lo.y, lo.z}, {x, hi.y, lo.z}, {x, hi.y, hi.z}, {x, lo.y, hi.z}, wall);
    for (float z : {lo.z, hi.z}) if ((z == lo.z) == (c.at.z < z)) Quad(pic, c, {lo.x, lo.y, z}, {hi.x, lo.y, z}, {hi.x, hi.y, z}, {lo.x, hi.y, z}, wall);
  }
}

// ---- The mesh (made by export.py: canonical standing pose) ------------------------------------------------
struct Mesh {
  struct Vert { V3 p; int bone[3]; float weight[3]; };
  std::vector<Vert> verts;
  std::vector<int> index;
  V3 joint[kNumParts];
};
Mesh LoadMesh(const char* path) {
  Mesh m;
  std::FILE* f = std::fopen(path, "r");
  if (!f) { std::puts("no mesh"); std::exit(1); }
  int nv, ni;
  for (V3& j : m.joint) std::fscanf(f, "%f %f %f", &j.x, &j.y, &j.z);
  std::fscanf(f, "%d %d", &nv, &ni);
  m.verts.resize(size_t(nv));
  for (auto& v : m.verts)
    std::fscanf(f, "%f %f %f %d %d %d %f %f %f", &v.p.x, &v.p.y, &v.p.z, &v.bone[0], &v.bone[1], &v.bone[2], &v.weight[0], &v.weight[1], &v.weight[2]);
  m.index.resize(size_t(ni));
  for (int& i : m.index) std::fscanf(f, "%d", &i);
  std::fclose(f);
  return m;
}
void DrawBody(Picture& pic, const Camera& c, const Mesh& m, const Body& b, bool shapes) {
  static std::vector<V3> at;
  at.resize(m.verts.size());
  // The mesh's sides are fixed (A = its left), the body's depend on its model.
  int part_of[kNumParts];
  for (int i = 0; i < kNumParts; ++i) part_of[i] = i;
  if (b.side[kUpperArmA] < 0) for (int i = 0; i < 3; ++i) std::swap(part_of[kUpperArmA + i], part_of[kUpperArmB + i]);
  if (b.side[kThighA] < 0) for (int i = 0; i < 3; ++i) std::swap(part_of[kThighA + i], part_of[kThighB + i]);
  for (size_t i = 0; i < at.size(); ++i) {
    V3 p{};
    for (int k = 0; k < 3; ++k) {
      if (m.verts[i].weight[k] <= 0) continue;
      const int part = m.verts[i].bone[k];
      p += PointAt(b.part[part_of[part]], m.verts[i].p - m.joint[part]) * m.verts[i].weight[k];
    }
    at[i] = p;
  }
  const float suit[3] = {120, 150, 200}, legs[3] = {90, 100, 130}, skin[3] = {230, 180, 150}, shoe[3] = {60, 50, 45};
  if (!shapes)
    for (size_t i = 0; i + 2 < m.index.size(); i += 3) {
      const int bone = m.verts[size_t(m.index[i])].bone[0];
      const auto& col = (bone == kHandA || bone == kHandB) ? skin : (bone == kFootA || bone == kFootB) ? shoe : bone >= kThighA || bone == kPelvis ? legs : suit;
      Triangle(pic, c, {at[size_t(m.index[i])], at[size_t(m.index[i + 1])], at[size_t(m.index[i + 2])]}, col, false);
    }
  // The head (its own model in the game) and, with `shapes`, every capsule: as balls along it.
  auto ball = [&](const V3& p, float r, const float (&col)[3]) {
    const int n = 10;
    auto s = [&](int i, int k) { const float u = 6.2832f * i / n, v = 3.1416f * k / n; return p + V3{r * std::sin(v) * std::cos(u), r * std::cos(v), r * std::sin(v) * std::sin(u)}; };
    for (int i = 0; i < n; ++i) for (int k = 0; k < n; ++k) {
      Triangle(pic, c, {s(i, k), s(i + 1, k), s(i + 1, k + 1)}, col, false);
      Triangle(pic, c, {s(i, k), s(i + 1, k + 1), s(i, k + 1)}, col, false);
    }
  };
  ball(PointAt(b.part[kHead], {0, 9, 1}), 8, skin);
  ball(PointAt(b.part[kHead], {0, 15, 2}), 9, skin);
  ball(PointAt(b.part[kHead], {0, 11, 11}), 2.5f, shoe);  // the nose: which way it faces
  if (shapes)
    for (int i = 0; i < kNumShapes; ++i)
      for (int k = 0; k <= 4; ++k) {
        const V3 p = b.shape_a[i] * (1 - k / 4.f) + b.shape_b[i] * (k / 4.f);
        ball(PointAt(b.part[Shapes()[i].part], p), Shapes()[i].radius, suit);
      }
}

int main(int argc, char** argv) {
  if (argc < 5) { std::puts("lab <mesh.txt> <starts.txt> <out.ppm> <scene> [push] [first] [rows] [turns]"); return 1; }
  const Mesh mesh = LoadMesh(argv[1]);
  const std::string scene_name = argv[4];
  const float push = argc > 5 ? float(std::atof(argv[5])) : 2.0f;
  const int first = argc > 6 ? std::atoi(argv[6]) : 0, rows = argc > 7 ? std::atoi(argv[7]) : 6;
  const float turn = argc > 8 ? float(std::atof(argv[8])) : -1;  // the way every body faces; -1: as it comes
  const bool shapes = std::getenv("LAB_SHAPES") != nullptr;
  std::vector<int> pick;  // LAB_PICK="12 57 ...": these deaths only
  if (const char* list = std::getenv("LAB_PICK"))
    for (const char* p = list; *p;) { char* end; pick.push_back(int(std::strtol(p, &end, 10))); if (end == p) break; p = end; }
  std::vector<Start> starts;
  if (std::FILE* f = std::fopen(argv[2], "r")) {
    Start s;
    auto pose = [&](V3* at, Quat* q) {
      for (int i = 0; i < kNumParts; ++i)
        if (std::fscanf(f, "%f %f %f %f %f %f %f", &at[i].x, &at[i].y, &at[i].z, &q[i].w, &q[i].x, &q[i].y, &q[i].z) != 7) return false;
      return true;
    };
    while (std::fscanf(f, "%f", &s.ticks) == 1 && pose(s.joint, s.turn) && pose(s.joint_before, s.turn_before)) starts.push_back(s);
    std::fclose(f);
  }
  if (starts.empty()) { std::puts("no starts"); return 1; }

  const bool stats = std::getenv("LAB_STATS") != nullptr;  // many deaths, no picture: only what looks wrong
  int restless[kNumParts] = {};
  int odd = 0, never = 0, slept_sum = 0;
  const int moments[] = {0, 8, 16, 26, 40, 60, 100, 300};
  const int columns = 9, cw = 210, ch = 170;  // the last column: at rest, from above
  Picture pic(columns * cw, stats ? 1 : rows * ch);
  double us = 0;
  int ticks = 0, asked = 0;
  for (int row = 0; row < rows; ++row) {
    const int number = pick.empty() ? first + row : pick[size_t(row) % pick.size()];
    Start s = starts[size_t(number) % starts.size()];
    s.seed = uint32_t(number + 1);
    uint32_t seed = s.seed * 77u;
    // The body stands at the origin, feet on the floor, facing as it did (or as asked).
    float feet = 1e9f;
    for (int i : {kFootA, kFootB}) feet = std::min(feet, s.joint[i].y);
    const V3 facing = Rotate(s.turn[kPelvis], {0, 0, 1});
    const Quat round = turn < 0 ? Quat{} : FromRotVec({0, turn * kDeg - std::atan2(facing.x, facing.z), 0});
    const V3 origin = {s.joint[kPelvis].x, feet - 10, s.joint[kPelvis].z};
    for (int i = 0; i < kNumParts; ++i) {
      s.joint[i] = Rotate(round, s.joint[i] - origin);
      s.joint_before[i] = Rotate(round, s.joint_before[i] - origin);
      s.turn[i] = Mul(round, s.turn[i]);
      s.turn_before[i] = Mul(round, s.turn_before[i]);
    }
    Scene scene = MakeScene(scene_name);
    Body b;
    SetUp(b, s);
    const float angle = scene_name == "flat" ? 6.2832f * Random(seed) : 0.6f * (Random(seed) - 0.5f);
    const int hit_parts[] = {kChest, kHead, kChest, kPelvis, kThighA, kUpperArmB, kChest, kChest};
    Hit(b, hit_parts[number % 8], V3{std::cos(angle), 0.05f, std::sin(angle)} * push);
    // "pile": another body lies there already.
    Body under;
    std::vector<Obstacle> obstacles;
    if (scene_name == "pile") {
      Start s2 = starts[size_t(number * 7 + 3) % starts.size()];
      s2.seed = uint32_t(number + 1000);
      float feet2 = 1e9f;
      for (int i : {kFootA, kFootB}) feet2 = std::min(feet2, s2.joint[i].y);
      const V3 origin2 = {s2.joint[kPelvis].x - 40.0f * (Random(seed) - 0.5f), feet2 - 10, s2.joint[kPelvis].z - 40.0f * (Random(seed) - 0.5f)};
      for (int i = 0; i < kNumParts; ++i) s2.joint[i] = s2.joint[i] - origin2, s2.joint_before[i] = s2.joint_before[i] - origin2;
      SetUp(under, s2);
      for (int t = 0; t < 300; ++t) Tick(scene, under, 1.0f, 6);
      AddObstacles(under, obstacles);
    }
    int column = 0;
    int slept = -1;
    float worst_joint = 0, last_energy = 1e9f, most_gain = 0, last_speed = 0;
    for (int t = 0; t <= 300; ++t) {
      if (!stats && column < 8 && t == moments[column]) {
        const V3 p = b.part[kPelvis].x;
        const V3 mid = {p.x, std::max(p.y, 45.0f + (scene_name == "flat" || scene_name == "wall" || scene_name == "corner" ? 0 : p.y - 45)), p.z};
        DrawScene(pic, Look(mid + V3{-190, 95, 190}, mid, 260, column * cw, row * ch, cw - 2, ch - 2), scene, p);
        DrawBody(pic, Look(mid + V3{-190, 95, 190}, mid, 260, column * cw, row * ch, cw - 2, ch - 2), mesh, b, shapes);
        if (!obstacles.empty()) DrawBody(pic, Look(mid + V3{-190, 95, 190}, mid, 260, column * cw, row * ch, cw - 2, ch - 2), mesh, under, shapes);
        ++column;
        if (column == 8) {
          const Camera above = Look(p + V3{-20, 260, 30}, p, 260, column * cw, row * ch, cw - 2, ch - 2);
          DrawScene(pic, above, scene, p);
          DrawBody(pic, above, mesh, b, shapes);
          if (!obstacles.empty()) DrawBody(pic, above, mesh, under, shapes);
        }
      }
      const auto t0 = std::chrono::steady_clock::now();
      scene.asked = 0;
      const bool awake = !b.asleep;
      Tick(scene, b, 1.0f, 6, obstacles);
      if (awake) { us += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count(); ++ticks; asked += scene.asked; }
      if (b.asleep && slept < 0) slept = t;
      float energy = 0;  // kinetic + height: only the muscles may ever raise it
      last_speed = 0;
      for (const Rigid& r : b.part) {
        const V3 l = Rotate(Conj(r.q), r.w);
        energy += 0.5f * Dot(r.v, r.v) / r.inv_mass + 0.5f * ((l.x * l.x + l.z * l.z) / r.inv_across + l.y * l.y / r.inv_along) + kGravity * r.x.y / r.inv_mass;
        last_speed = std::max(last_speed, Length(r.v) + 8 * Length(r.w));
      }
      if (std::getenv("LAB_TRACE") && t > 200 && t < 240) {
        // The fastest part, and what its balls rest on.
        int f = 0;
        const auto fast = [&](int i) { return Length(b.part[i].v) + 8 * Length(b.part[i].w); };
        for (int i = 1; i < kNumParts; ++i) if (fast(i) > fast(f)) f = i;
        std::printf("t %d: part %d v %.2f %.2f %.2f turn %.2f;", t, f, b.part[f].v.x, b.part[f].v.y, b.part[f].v.z, 8 * Length(b.part[f].w));
        for (const Ball& ball : b.balls) {
          const V3 at = PointAt(b.part[ball.part], ball.at);
          int k = 0;
          for (const Plane* plane : {&ball.floor, &ball.wall, &ball.wall2}) {
            const float depth = plane->at + ball.radius - Dot(plane->normal, at);
            if (plane->on && depth > 0.3f) std::printf(" [%d %s %.0f,%.0f,%.0f at %.0f depth %.1f]", ball.part, k == 0 ? "floor" : k == 1 ? "wall" : "wall2", plane->normal.x, plane->normal.y, plane->normal.z, plane->at, depth);
            ++k;
          }
        }
        std::printf("\n");
      }
      most_gain = std::max(most_gain, energy - last_energy);
      last_energy = energy;
      for (int i = 1; i < kNumParts; ++i) worst_joint = std::max(worst_joint, Length(PointAt(b.part[kParent[i]], b.joint_at[i]) - JointOf(b.part[i])));
    }
    // What could look wrong at the end, on whatever it lies.
    std::string wrong;
    auto note = [&](const char* what, float value) { char t[64]; std::snprintf(t, sizeof(t), " %s %.1f", what, value); wrong += t; };
    if (slept < 0) {
      int fastest = 0;
      for (int i = 0; i < kNumParts; ++i) if (Length(b.part[i].v) + 8 * Length(b.part[i].w) > Length(b.part[fastest].v) + 8 * Length(b.part[fastest].w)) fastest = i;
      ++restless[fastest];
      if (last_speed > 0.15f) {
        const Rigid& r = b.part[fastest];
        const V3 l = Rotate(Conj(r.q), r.w);
        const V3 rel = ToRotVec(Mul(Conj(b.part[std::max(0, kParent[fastest])].q), r.q)) * (1 / kDeg);
        char t[160];
        std::snprintf(t, sizeof(t), " [part %d v %.2f %.2f %.2f turn %.3f %.3f %.3f angles %.0f %.0f %.0f]", fastest, r.v.x, r.v.y, r.v.z, l.x, l.y, l.z, rel.x, rel.y, rel.z);
        wrong += t;
      }
    }
    if (worst_joint > 3.5f) note("joint gap", worst_joint);
    if (most_gain > 400) note("energy gained", most_gain);
    if (slept < 0) { ++never; if (last_speed > 0.15f) note("still moving", last_speed); } else slept_sum += slept;
    if (scene_name == "flat") {
      for (int i = 0; i < kNumParts; ++i) if (b.part[i].x.y > 32) note(i >= kThighA ? "leg up" : "part up", b.part[i].x.y);
      if (std::fabs(Rotate(b.part[kPelvis].q, {0, 1, 0}).y) > 0.45f) note("pelvis upright", Rotate(b.part[kPelvis].q, {0, 1, 0}).y);
    }
    float deepest = 0;
    for (const Ball& ball : b.balls)
      for (const Box& box : scene.boxes) {
        const V3 at = PointAt(b.part[ball.part], ball.at);
        const float in = std::min({at.x - box.lo.x, box.hi.x - at.x, at.y - box.lo.y, box.hi.y - at.y, at.z - box.lo.z, box.hi.z - at.z});
        deepest = std::max(deepest, in);
      }
    if (deepest > 0) note("inside a box", deepest);
    float overlap = 0;
    for (size_t i = 0; i < b.pair_distance.size(); ++i) {
      const int s0 = b.pairs[i * 2], s1 = b.pairs[i * 2 + 1];
      const Rigid &p = b.part[Shapes()[s0].part], &q = b.part[Shapes()[s1].part];
      V3 x, y;
      overlap = std::max(overlap, b.pair_distance[i] - SegmentGap(PointAt(p, b.shape_a[s0]), PointAt(p, b.shape_b[s0]), PointAt(q, b.shape_a[s1]), PointAt(q, b.shape_b[s1]), &x, &y));
    }
    if (overlap > 3) note("overlap", overlap);
    float through = 0;
    for (int i = 0; i < kNumShapes; ++i)
      for (const Obstacle& o : obstacles) {
        const Rigid& r = b.part[Shapes()[i].part];
        V3 x, y;
        through = std::max(through, Shapes()[i].radius + o.radius - SegmentGap(PointAt(r, b.shape_a[i]), PointAt(r, b.shape_b[i]), o.a, o.b, &x, &y));
      }
    if (through > 3) note("in the other body", through);
    if (!wrong.empty()) ++odd;
    if (!stats || !wrong.empty()) std::printf("%d: asleep at %d (speed %.2f)%s\n", number, slept, last_speed, wrong.c_str());
  }
  if (stats) for (int i = 0; i < kNumParts; ++i) std::printf("part %d: the fastest at the end %d times\n", i, restless[i]);
  if (stats) std::printf("%d of %d odd, %d not asleep after 300, the others at %d on average\n", odd, rows, never, slept_sum / std::max(1, rows - never));
  std::printf("%.1f us a tick, %.1f questions a tick\n", us / ticks, double(asked) / ticks);
  std::FILE* f = std::fopen(argv[3], "wb");
  std::fprintf(f, "P6\n%d %d\n255\n", pic.w, pic.h);
  std::fwrite(pic.rgb.data(), 1, pic.rgb.size(), f);
  std::fclose(f);
}
