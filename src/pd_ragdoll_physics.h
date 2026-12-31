// The physics of the ragdolls (pd_ragdoll.h puts it into the game; plan: docs/plans/ragdoll-rework.md).
//
// This file knows nothing about the game: it only needs somewhere to ask for floors and walls
// (struct World). So it can also be built outside the game, to look at many deaths at once
// (tools/ragdoll-lab/).
//
// The idea
// - A body is 15 rigid PARTS (pelvis, chest, head, and per arm and leg three more), each with a
//   mass, a position and an orientation. Each part hangs on its parent by a JOINT.
// - Each joint has LIMITS taken from a human body: a knee only folds backwards, an elbow only
//   forwards, a shoulder swings inside a cone.
// - Each joint also has a MUSCLE: a weak spring towards a relaxed lying pose. It is strong at the
//   moment of death and fades within a second. Without it a dying body drops straight down like
//   a string puppet and stays folded in a heap.
// - Every part has capsules around it (SHAPES), which rest on floors, stop at walls, and keep
//   limbs out of each other.
//
// How it is solved ("extended position based dynamics", XPBD: Mueller et al. 2020, "Detailed
// Rigid Body Simulation with Extended Position Based Dynamics"). A game tick (1/60 s) is cut into
// kSubsteps small steps, and each of them:
//   1. moves every part by its speed, as if it were alone;
//   2. corrects positions and orientations until the rules hold again (joints joined, limits kept,
//      nothing inside a floor);
//   3. reads the new speeds off how far each part really moved.
// It cannot blow up, as forces are never computed: a rule that is broken is just put right.
//
// Units: the game's (about 1 cm), and ticks (1/60 s) for time. The coordinates of a part are the
// same for every body and limb, whatever the model's own joint axes are: standing straight with the
// arms hanging, x = the body's left, y = up, z = the way it faces. The origin is the part's joint
// (a forearm's is the elbow). So a rotation between two parts that is "zero" means standing straight.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pd::ragdoll {

// ---- Vectors and quaternions ---------------------------------------------------------------------
struct V3 {
  float x = 0, y = 0, z = 0;
};
inline V3 operator+(const V3& a, const V3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(const V3& a, const V3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator-(const V3& a) { return {-a.x, -a.y, -a.z}; }
inline V3 operator*(const V3& a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline V3& operator+=(V3& a, const V3& b) { return a = a + b; }
inline V3& operator-=(V3& a, const V3& b) { return a = a - b; }
inline float Dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(const V3& a, const V3& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Length(const V3& a) { return std::sqrt(Dot(a, a)); }
inline V3 Normalize(const V3& a, const V3& otherwise = {0, 1, 0}) {
  const float l = Length(a);
  return l > 1e-6f ? a * (1.0f / l) : otherwise;
}

// A rotation. Rotate(q, v) turns v; Mul(a, b) turns by b first, then by a.
struct Quat {
  float w = 1, x = 0, y = 0, z = 0;
};
inline Quat Mul(const Quat& a, const Quat& b) {
  return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
          a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
inline Quat Conj(const Quat& q) { return {q.w, -q.x, -q.y, -q.z}; }  // the opposite rotation
inline Quat Normalize(const Quat& q) {
  const float l = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
  if (l < 1e-9f) return {};
  return {q.w / l, q.x / l, q.y / l, q.z / l};
}
inline V3 Rotate(const Quat& q, const V3& v) {
  const V3 u = {q.x, q.y, q.z};
  const V3 t = Cross(u, v) * 2.0f;
  return v + t * q.w + Cross(u, t);
}
// A rotation as one vector: its direction is the axis, its length the angle in radians.
inline Quat FromRotVec(const V3& r) {
  const float angle = Length(r);
  if (angle < 1e-6f) return Normalize(Quat{1, r.x * 0.5f, r.y * 0.5f, r.z * 0.5f});
  const float s = std::sin(angle * 0.5f) / angle;
  return {std::cos(angle * 0.5f), r.x * s, r.y * s, r.z * s};
}
inline V3 ToRotVec(Quat q) {
  if (q.w < 0) q = {-q.w, -q.x, -q.y, -q.z};  // the short way round
  const V3 u = {q.x, q.y, q.z};
  const float s = Length(u);
  if (s < 1e-6f) return u * 2.0f;
  return u * (2.0f * std::atan2(s, q.w) / s);
}

// ---- The body -----------------------------------------------------------------------------------
// Parents come before their children. A and B are the two sides; which one is the left depends on
// the model, so each body finds out (Body::side).
enum Part : int {
  kPelvis, kChest, kHead,
  kUpperArmA, kForearmA, kHandA, kUpperArmB, kForearmB, kHandB,
  kThighA, kShinA, kFootA, kThighB, kShinB, kFootB,
  kNumParts,
};
constexpr int kParent[kNumParts] = {-1, kPelvis, kChest, kChest, kUpperArmA, kForearmA, kChest, kUpperArmB, kForearmB,
                                    kPelvis, kThighA, kShinA, kPelvis, kThighB, kShinB};

constexpr float kDeg = 3.14159265f / 180.0f;

// What there is to know about a kind of part and the joint it hangs on. Angles in degrees, for the
// left side (the right one is its mirror image).
//
// A joint's angles are a rotation vector from "standing straight": x = bend (a limb's end goes back
// for plus, forward for minus; the chest and head bend forward for plus), z = sideways (a limb moves
// away from the body for plus), y = twist about the part's own length.
// The limits: `bend`, `side` and `twist` either way from `centre`.
struct PartInfo {
  float mass;                 // kg
  float centre_y, centre_z;   // the centre of mass, from the joint
  float length, radius;       // for its inertia (how hard it is to turn)
  V3 centre;                  // the middle of the joint's range {bend, twist, side}
  float bend, side, twist;    // how far it can go from there
  V3 relaxed;                 // where the muscle pulls: a body lying at ease
  float strength;             // the muscle's torque per radian that about holds the part's weight
};
inline const PartInfo& Info(int part) {
  //                                mass  centre y,z  len  rad   range centre        bend side twist  relaxed          strength
  static const PartInfo pelvis   = {14,   0, 0,       24,  12,   {0, 0, 0},          0,   0,   0,     {0, 0, 0},       0};
  static const PartInfo chest    = {28,   22, 1,      44,  13,   {15, 0, 0},         38,  24,  28,    {-4, 0, 0},      240};
  static const PartInfo head     = {5,    12, 2,      24,  10,   {0, 0, 0},          42,  35,  55,    {0, 0, 0},       18};
  static const PartInfo upperarm = {2.8f, -10, 0,     22,  6,    {-40, 0, 50},       90,  80,  70,    {5, 0, 35},      32};
  static const PartInfo forearm  = {1.8f, -11, 0,     24,  5,    {-65, 0, 0},        65,  4,   5,     {-35, 0, 0},     9};
  static const PartInfo hand     = {0.8f, -6, 0,      12,  6,    {0, 0, 0},          50,  22,  80,    {-10, 0, 0},     1.5f};
  static const PartInfo thigh    = {9,    -19, 0,     42,  9,    {-45, 0, 10},       63,  25,  35,    {-8, 15, 9},     150};
  static const PartInfo shin     = {4,    -18, 0,     41,  7,    {68, 0, 0},         68,  4,   6,     {14, 0, 0},      40};
  static const PartInfo foot     = {1.6f, -5, 4,      20,  7,    {12, 0, 0},         32,  12,  10,    {25, 0, 0},      4};
  switch (part) {
    case kPelvis: return pelvis;
    case kChest: return chest;
    case kHead: return head;
    case kUpperArmA: case kUpperArmB: return upperarm;
    case kForearmA: case kForearmB: return forearm;
    case kHandA: case kHandB: return hand;
    case kThighA: case kThighB: return thigh;
    case kShinA: case kShinB: return shin;
    default: return foot;
  }
}

// The capsules (a line from a to b with a radius) around the parts, measured on the game's bodies. A
// limb's ends at its next joint, whose place differs from body to body: `to_child` puts b there.
struct Shape {
  int part;
  V3 a, b;
  float radius;
  int to_child;  // -1: b as given
};
constexpr int kNumShapes = 17;
inline const Shape* Shapes() {
  static const Shape shapes[kNumShapes] = {
      {kPelvis, {-6, -3, 0}, {6, -3, 0}, 10.5f, -1},
      {kChest, {-7, 9, 1}, {7, 9, 1}, 10.5f, -1},     // belly
      {kChest, {-9, 28, 1}, {9, 28, 1}, 11.0f, -1},   // ribs and shoulder blades
      {kHead, {0, 9, 2}, {0, 15, 3}, 9.5f, -1},
      {kUpperArmA, {0, -2, 0}, {0, 0, 0}, 5.0f, kForearmA},
      {kUpperArmB, {0, -2, 0}, {0, 0, 0}, 5.0f, kForearmB},
      {kForearmA, {0, 0, 0}, {0, 0, 0}, 4.2f, kHandA},
      {kForearmB, {0, 0, 0}, {0, 0, 0}, 4.2f, kHandB},
      {kHandA, {0, -4, 0.5f}, {0, -8, 0.5f}, 3.5f, -1},
      {kHandB, {0, -4, 0.5f}, {0, -8, 0.5f}, 3.5f, -1},
      {kThighA, {0, -5, 0}, {0, 0, 0}, 8.0f, kShinA},
      {kThighB, {0, -5, 0}, {0, 0, 0}, 8.0f, kShinB},
      {kShinA, {0, 0, 0}, {0, 0, 0}, 6.0f, kFootA},
      {kShinB, {0, 0, 0}, {0, 0, 0}, 6.0f, kFootB},
      {kFootA, {0, -5, -3}, {0, -6, 14}, 4.0f, -1},
      {kFootB, {0, -5, -3}, {0, -6, 14}, 4.0f, -1},
      {kPelvis, {-6, 5, 0}, {6, 5, 0}, 10.0f, -1},    // the waist
  };
  return shapes;
}

// ---- The world ------------------------------------------------------------------------------------
struct World {
  virtual ~World() = default;
  // How many more questions may be asked this tick (they cost the game real time).
  virtual int Spare() const = 0;
  // The height of the highest floor under (or just above) `at`; false if there is none.
  virtual bool Floor(const V3& at, float* height) = 0;
  // Is the way from `from` to `to` blocked? Then where, and the surface's normal.
  virtual bool Ray(const V3& from, const V3& to, V3* hit, V3* normal) = 0;
};

struct Plane {
  bool on = false;
  V3 normal;
  float at = 0;  // the plane is the points p with Dot(normal, p) == at
};

// The edge of a step or a crate that a limb lies across: the balls at the limb's ends don't feel it.
struct Edge {
  bool on = false;
  V3 at, along;  // a point of it, and its direction
  V3 out;        // away from the solid side
};

// ---- One body's state --------------------------------------------------------------------------------
struct Rigid {
  V3 x;            // the centre of mass
  Quat q;
  V3 v, w;         // speed and turning speed, per tick
  V3 x0;           // before this substep
  Quat q0;
  V3 com;          // the centre of mass from the joint, in the part's coordinates
  float inv_mass = 0;
  float inv_across = 0, inv_along = 0;  // 1 / inertia: about axes across the part's length, and about its length
};

// The end of a capsule, as a ball: what floors and walls push on. Floors and walls are asked for once
// in a while and kept as planes, so the substeps don't ask the game.
struct Ball {
  int part;
  V3 at;           // in the part's coordinates (from the joint)
  float radius;
  V3 asked;        // where it was when its planes were found
  int age = 1000;  // ticks since then
  Plane floor, wall, wall2;
  Edge edge;       // only for the far end of a limb's capsule, for the whole capsule
};

// A capsule of another body, which this one may not go through. For a tick it stands still.
struct Obstacle {
  V3 a, b;
  float radius;
};
struct Touch {     // a capsule of this body, and an obstacle near it
  int shape;
  Obstacle other;
};

struct Body {
  Rigid part[kNumParts];
  V3 joint_at[kNumParts];     // each part's joint, in its PARENT's coordinates
  float side[kNumParts];      // +1 for the left limbs, -1 for the right ones
  V3 relaxed[kNumParts];      // the muscle's target (rotation vector, radians)
  V3 shape_a[kNumShapes], shape_b[kNumShapes];
  std::vector<Ball> balls;
  std::vector<uint8_t> pairs;            // shapes that may not overlap: shape 1, shape 2, ...
  std::vector<float> pair_distance;      // ... and how far apart they must be now
  std::vector<int> close;                // the pairs close enough to touch during this tick
  std::vector<Touch> others;             // the other bodies' capsules near this one's, for this tick
  float age = 0;              // ticks since the death
  int still = 0;              // ticks since it last moved a visible distance ...
  V3 still_at[kNumParts], still_front[kNumParts];  // ... from here (each part's joint, and a point in front of it)
  bool asleep = false;
  V3 safe;                    // where the pelvis was last, known to be on this side of every wall
};

// ---- Helpers on parts --------------------------------------------------------------------------------
inline V3 InvInertia(const Rigid& r, const V3& v) {
  const V3 along = Rotate(r.q, {0, 1, 0});
  return v * r.inv_across + along * ((r.inv_along - r.inv_across) * Dot(along, v));
}
inline V3 PointAt(const Rigid& r, const V3& local) { return r.x + Rotate(r.q, local - r.com); }
inline V3 JointOf(const Rigid& r) { return PointAt(r, {0, 0, 0}); }
inline void Turn(Rigid& r, const V3& by) {
  // A small turn: q += half (0, by) * q.
  const Quat d = Mul(Quat{0, by.x, by.y, by.z}, r.q);
  r.q = Normalize(Quat{r.q.w + 0.5f * d.w, r.q.x + 0.5f * d.x, r.q.y + 0.5f * d.y, r.q.z + 0.5f * d.z});
}
// How easily a push along n at `arm` (from the centre of mass) moves that point.
inline float Ease(const Rigid& r, const V3& arm, const V3& n) {
  const V3 rn = Cross(arm, n);
  return r.inv_mass + Dot(rn, InvInertia(r, rn));
}
inline void Push(Rigid& r, const V3& arm, const V3& p) {  // moves the part by the push p at `arm`
  r.x += p * r.inv_mass;
  Turn(r, InvInertia(r, Cross(arm, p)));
}

// The same without giving it speed (a speed is the way since x0 and q0): for putting right what was
// wrong already, which would throw the part off otherwise.
inline void PushQuietly(Rigid& r, const V3& arm, const V3& p) {
  const V3 x = r.x;
  const Quat q = r.q;
  Push(r, arm, p);
  r.x0 += r.x - x;
  r.q0 = Mul(Mul(r.q, Conj(q)), r.q0);
}

// ---- Setting a body up ----------------------------------------------------------------------------------
struct Start {
  V3 joint[kNumParts];         // where each joint is
  Quat turn[kNumParts];        // each part's orientation (from standing straight, facing +z)
  V3 joint_before[kNumParts];  // the same, `ticks` earlier: the body keeps its movement
  Quat turn_before[kNumParts];
  float ticks = 1;
  uint32_t seed = 0;           // a little variety, the same on every PC that gives the same seed
};

inline float Random(uint32_t& seed) {  // 0 to 1
  seed = seed * 1664525u + 1013904223u;
  return float(seed >> 8 & 0xFFFF) / 65535.0f;
}

// Which capsules may touch: not those of a part and its parent, which always overlap at the joint, nor
// a part and its grandparent where the joint between is too short to keep them apart.
inline bool MayCollide(int p, int q) {
  if (p > q) std::swap(p, q);
  if (p == q || kParent[q] == p) return false;
  auto is = [&](int a, int b) { return p == a && q == b; };
  if (is(kThighA, kThighB)) return true;
  if (is(kPelvis, kHead) || is(kPelvis, kUpperArmA) || is(kPelvis, kUpperArmB)) return false;
  if (is(kChest, kThighA) || is(kChest, kThighB)) return true;
  if (kParent[q] >= 0 && kParent[kParent[q]] == p && (q == kHandA || q == kHandB || q == kFootA || q == kFootB)) return false;
  return true;
}

inline float SegmentGap(const V3& a0, const V3& a1, const V3& b0, const V3& b1, V3* pa, V3* pb);

inline void SetUp(Body& b, const Start& s) {
  uint32_t seed = s.seed * 2654435761u + 12345u;
  for (int i = 0; i < kNumParts; ++i) {
    const PartInfo& info = Info(i);
    Rigid& r = b.part[i];
    r.com = {0, info.centre_y, info.centre_z};
    r.inv_mass = 1.0f / info.mass;
    const float across = info.mass * (info.length * info.length / 12.0f + info.radius * info.radius / 4.0f);
    const float along = info.mass * info.radius * info.radius / 2.0f;
    r.inv_across = 1.0f / across;
    r.inv_along = 1.0f / std::max(along, across * 0.25f);  // very thin parts spin too easily to solve well
    r.q = r.q0 = s.turn[i];
    r.x = r.x0 = s.joint[i] + Rotate(r.q, r.com);
    // The movement it had: from the pose `ticks` earlier.
    const V3 before = s.joint_before[i] + Rotate(s.turn_before[i], r.com);
    r.v = (r.x - before) * (1.0f / s.ticks);
    r.w = ToRotVec(Mul(s.turn[i], Conj(s.turn_before[i]))) * (1.0f / s.ticks);
    b.joint_at[i] = kParent[i] < 0 ? V3{} : Rotate(Conj(s.turn[kParent[i]]), s.joint[i] - s.joint[kParent[i]]);
  }
  // Which side is which: from the hips and shoulders, passed on to the limb's other parts.
  for (int i = 0; i < kNumParts; ++i) {
    const int p = kParent[i];
    const bool limb = i > kHead;
    b.side[i] = !limb ? 1.0f : (p == kPelvis || p == kChest) ? (b.joint_at[i].x >= 0 ? 1.0f : -1.0f) : b.side[p];
  }
  // The relaxed pose, a little different for each body.
  for (int i = 0; i < kNumParts; ++i) {
    V3 r = Info(i).relaxed;
    if (i == kUpperArmA || i == kUpperArmB) r = {r.x - 50.0f * Random(seed), 0, r.z - 15.0f + 60.0f * Random(seed)};
    if (i == kForearmA || i == kForearmB) r.x -= -20.0f + 60.0f * Random(seed);
    if (i == kThighA || i == kThighB) r = {r.x - 25.0f * Random(seed) * Random(seed), r.y, r.z + 10.0f * Random(seed)};
    if (i == kShinA || i == kShinB) r.x += 50.0f * Random(seed) * Random(seed);
    if (i == kHead) r = {r.x, 70.0f * (Random(seed) - 0.5f), 0};
    if (i == kChest) r = {r.x, 16.0f * (Random(seed) - 0.5f), 10.0f * (Random(seed) - 0.5f)};
    b.relaxed[i] = V3{r.x, r.y * b.side[i], r.z * b.side[i]} * kDeg;
  }
  // The capsules, their ends as balls, and the pairs that must stay apart.
  b.balls.clear();
  for (int i = 0; i < kNumShapes; ++i) {
    const Shape& shape = Shapes()[i];
    b.shape_a[i] = shape.a;
    b.shape_b[i] = shape.to_child >= 0 ? b.joint_at[shape.to_child] : shape.b;
    for (const V3& end : {b.shape_a[i], b.shape_b[i]}) {
      Ball ball;
      ball.part = shape.part;
      ball.at = end;
      ball.radius = shape.radius;
      b.balls.push_back(ball);
    }
  }
  b.pairs.clear();
  b.pair_distance.clear();
  for (int i = 0; i < kNumShapes; ++i)
    for (int k = i + 1; k < kNumShapes; ++k) {
      if (!MayCollide(Shapes()[i].part, Shapes()[k].part)) continue;
      const Rigid &p = b.part[Shapes()[i].part], &q = b.part[Shapes()[k].part];
      V3 pa, pb;
      const float gap = SegmentGap(PointAt(p, b.shape_a[i]), PointAt(p, b.shape_b[i]), PointAt(q, b.shape_a[k]),
                                   PointAt(q, b.shape_b[k]), &pa, &pb);
      b.pairs.push_back(uint8_t(i));
      b.pairs.push_back(uint8_t(k));
      // Capsules that overlap in the pose it died in are let be, then moved apart slowly (Tick).
      b.pair_distance.push_back(std::min(gap, Shapes()[i].radius + Shapes()[k].radius));
    }
  b.safe = b.part[kPelvis].x;
  b.age = 0;
  b.still = 0;
  b.asleep = false;
}

// A push on the whole body, for the hit that killed it: `speed` is what the body gets on the whole
// (units per tick); the part that was hit gets more, its neighbours a little more.
inline void Hit(Body& b, int part, const V3& speed) {
  for (int i = 0; i < kNumParts; ++i) {
    float k = 0.55f;
    if (i == part) k += 1.0f;
    else if (part >= 0 && (kParent[i] == part || kParent[part] == i)) k += 0.5f;
    if (i >= kThighA) k *= 0.55f;  // the feet stand on the floor: the body goes over them
    b.part[i].v += speed * k;
  }
}

// ---- The rules ------------------------------------------------------------------------------------------

// A turn of `child` against `parent` by the rotation vector `by` (world), shared by their inertia.
// `softness` 0 = at once, more = like a spring of strength 1 / softness (per substep squared).
inline void TurnApart(Rigid& parent, Rigid& child, const V3& by, float softness) {
  const float angle = Length(by);
  if (angle < 1e-6f) return;
  const V3 n = by * (1.0f / angle);
  const float wp = Dot(n, InvInertia(parent, n)), wc = Dot(n, InvInertia(child, n));
  const V3 p = n * (angle / (wp + wc + softness));
  Turn(child, InvInertia(child, p));
  Turn(parent, -InvInertia(parent, p));
}

// Splits a joint's rotation into a swing (the part's length moves: a vector in the x-z plane) and
// then a twist about its own length (y).
inline void SwingTwist(const Quat& q, V3* swing, float* twist) {
  Quat t = {q.w, 0, q.y, 0};
  const float l = std::sqrt(t.w * t.w + t.y * t.y);
  t = l > 1e-6f ? Quat{t.w / l, 0, t.y / l, 0} : Quat{};
  *swing = ToRotVec(Mul(q, Conj(t)));  // q = swing * twist
  *twist = ToRotVec(t).y;
}

// Keeps joint `i` within its limits, and lets its muscle pull.
inline void SolveAngles(Body& b, int i, float muscle_softness) {
  Rigid &parent = b.part[kParent[i]], &child = b.part[i];
  const PartInfo& info = Info(i);
  const float side = b.side[i];
  const Quat now = Mul(Conj(parent.q), child.q);  // the child as its parent sees it

  if (muscle_softness > 0) {
    const V3 off = ToRotVec(Mul(FromRotVec(b.relaxed[i]), Conj(now)));
    TurnApart(parent, child, Rotate(parent.q, off), muscle_softness);
  }

  const Quat centre = FromRotVec(V3{info.centre.x, info.centre.y * side, info.centre.z * side} * kDeg);
  const Quat rel = Mul(Conj(centre), Mul(Conj(parent.q), child.q));
  V3 swing;
  float twist;
  SwingTwist(rel, &swing, &twist);
  const float bend = info.bend * kDeg, out = info.side * kDeg, turn = info.twist * kDeg;
  const V3 kept = {std::clamp(swing.x, -bend, bend), 0, std::clamp(swing.z, -out, out)};
  const float kept_twist = std::clamp(twist, -turn, turn);
  if (kept.x == swing.x && kept.z == swing.z && kept_twist == twist) return;
  const Quat allowed = Mul(FromRotVec(kept), FromRotVec({0, kept_twist, 0}));
  // In the coordinates turned by `centre`. Only a part of the way in one substep: joints that are at
  // several limits at once would tremble otherwise.
  const V3 by = ToRotVec(Mul(allowed, Conj(rel))) * 0.4f;
  TurnApart(parent, child, Rotate(parent.q, Rotate(centre, by)), 0.0f);
}

// Puts joint `i` together again: the child's origin on its place on the parent.
inline void SolveJoint(Body& b, int i) {
  Rigid &parent = b.part[kParent[i]], &child = b.part[i];
  const V3 arm_p = Rotate(parent.q, b.joint_at[i] - parent.com), arm_c = Rotate(child.q, -child.com);
  const V3 gap = (parent.x + arm_p) - (child.x + arm_c);
  const float l = Length(gap);
  if (l < 1e-6f) return;
  const V3 n = gap * (1.0f / l);
  const V3 p = n * (l / (Ease(parent, arm_p, n) + Ease(child, arm_c, n)));
  Push(child, arm_c, p);
  Push(parent, arm_p, -p);
}

// Keeps a ball on the right side of a plane, with friction. True if they touch.
constexpr float kFriction = 0.75f;
constexpr float kMostPushOut = 2.5f;  // units per tick: something deep inside comes out gently
inline bool SolvePlane(Rigid& r, const V3& local, float radius, const Plane& plane, float h) {
  const V3 arm = Rotate(r.q, local - r.com);
  const V3 at = r.x + arm;
  float depth = plane.at + radius - Dot(plane.normal, at);
  if (depth <= 0) return false;
  // How far the ball went in during this substep is undone at once; what was there before, slowly.
  V3 before = r.x0 + Rotate(r.q0, local - r.com);
  const float old = std::max(0.0f, plane.at + radius - Dot(plane.normal, before));
  const float slowly = std::min({old, depth, kMostPushOut * h});
  depth = std::max(0.0f, depth - old);
  if (slowly > 0) {
    PushQuietly(r, arm, plane.normal * (slowly / Ease(r, arm, plane.normal)));
    before = r.x0 + Rotate(r.q0, local - r.com);
  }
  if (depth > 0) Push(r, arm, plane.normal * (depth / Ease(r, arm, plane.normal)));
  depth += slowly;  // for the friction
  // Friction: undo the slide along the plane, at most in proportion to the push.
  const V3 now = r.x + Rotate(r.q, local - r.com);
  V3 slide = now - before;
  slide -= plane.normal * Dot(plane.normal, slide);
  const float l = Length(slide);
  if (l > 1e-6f) {
    const V3 n = slide * (1.0f / l);
    const V3 arm2 = now - r.x;
    Push(r, arm2, n * (-std::min(l, kFriction * depth) / Ease(r, arm2, n)));
  }
  return true;
}

// The closest points of two line segments; returns their distance.
inline float SegmentGap(const V3& a0, const V3& a1, const V3& b0, const V3& b1, V3* pa, V3* pb) {
  const V3 d1 = a1 - a0, d2 = b1 - b0, r = a0 - b0;
  const float a = Dot(d1, d1), e = Dot(d2, d2), f = Dot(d2, r);
  float s = 0, t = 0;
  if (a < 1e-6f) {
    t = e < 1e-6f ? 0 : std::clamp(f / e, 0.0f, 1.0f);
  } else {
    const float c = Dot(d1, r);
    if (e < 1e-6f) {
      s = std::clamp(-c / a, 0.0f, 1.0f);
    } else {
      const float k = Dot(d1, d2), den = a * e - k * k;
      if (den > 1e-6f) s = std::clamp((k * f - c * e) / den, 0.0f, 1.0f);
      t = (k * s + f) / e;
      if (t < 0) {
        t = 0;
        s = std::clamp(-c / a, 0.0f, 1.0f);
      } else if (t > 1) {
        t = 1;
        s = std::clamp((k - c) / a, 0.0f, 1.0f);
      }
    }
  }
  *pa = a0 + d1 * s;
  *pb = b0 + d2 * t;
  return Length(*pa - *pb);
}

// Keeps two capsules (of one body, or of two) at least `distance` apart.
inline void SolveCapsules(Rigid& p, const V3& pa0, const V3& pa1, Rigid& q, const V3& qa0, const V3& qa1, float distance,
                          float h) {
  V3 on_p, on_q;
  const float gap = SegmentGap(PointAt(p, pa0), PointAt(p, pa1), PointAt(q, qa0), PointAt(q, qa1), &on_p, &on_q);
  if (gap >= distance) return;
  const V3 n = gap > 1e-4f ? (on_p - on_q) * (1.0f / gap) : V3{0, 1, 0};
  const float depth = std::min(distance - gap, kMostPushOut * h);
  const V3 arm_p = on_p - p.x, arm_q = on_q - q.x;
  const V3 push = n * (depth / (Ease(p, arm_p, n) + Ease(q, arm_q, n)));
  Push(p, arm_p, push);
  Push(q, arm_q, -push);
}

// Keeps a limb's capsule (from a to b) on the outer side of an edge. True if they touch.
constexpr float kEdgeLength = 200.0f;
inline bool SolveEdge(Rigid& r, const V3& a, const V3& b, float radius, const Edge& edge, float h) {
  V3 on_limb, on_edge;
  const V3 reach = edge.along * kEdgeLength;
  float gap = SegmentGap(PointAt(r, a), PointAt(r, b), edge.at - reach, edge.at + reach, &on_limb, &on_edge);
  V3 n = gap > 1e-3f ? (on_limb - on_edge) * (1.0f / gap) : edge.out;
  if (Dot(n, edge.out) < 0) n = -n, gap = -gap;  // the limb's middle line is on the solid side
  if (gap >= radius) return false;
  // From here on it is a plane through the edge.
  return SolvePlane(r, r.com + Rotate(Conj(r.q), on_limb - r.x), radius, {true, n, Dot(n, on_edge)}, h);
}

// Keeps a body's capsule out of another body's.
inline bool SolveOther(Body& b, const Touch& touch, float h) {
  const Shape& shape = Shapes()[touch.shape];
  Rigid& r = b.part[shape.part];
  V3 here, there;
  const float gap = SegmentGap(PointAt(r, b.shape_a[touch.shape]), PointAt(r, b.shape_b[touch.shape]), touch.other.a,
                               touch.other.b, &here, &there);
  const float distance = shape.radius + touch.other.radius;
  if (gap >= distance) return false;
  const V3 n = gap > 1e-3f ? (here - there) * (1.0f / gap) : V3{0, 1, 0};
  return SolvePlane(r, r.com + Rotate(Conj(r.q), here - r.x), distance, {true, n, Dot(n, there)}, h);
}

// The capsules of `other`, for the bodies next to it.
inline void AddObstacles(const Body& other, std::vector<Obstacle>& list) {
  for (int i = 0; i < kNumShapes; ++i) {
    const Rigid& r = other.part[Shapes()[i].part];
    list.push_back({PointAt(r, other.shape_a[i]), PointAt(r, other.shape_b[i]), Shapes()[i].radius});
  }
}

// ---- Floors and walls ------------------------------------------------------------------------------------
inline void KeepPlane(Plane& plane, const V3& hit, V3 normal, const V3& from) {
  if (Dot(normal, from - hit) < 0) normal = -normal;  // facing the side we came from
  plane = {true, normal, Dot(normal, hit)};
}

// A ray along a limb, from its joint (`from`) to its end (`at`), met the surface `in`. If the ray back
// meets another surface, the limb goes through the corner between the two: that is their edge.
inline bool FindEdge(World& world, const V3& from, const V3& at, const Plane& in, Edge* edge) {
  V3 hit, normal;
  if (world.Spare() <= 0 || !world.Ray(at, from, &hit, &normal)) return false;
  Plane back;
  KeepPlane(back, hit, normal, at);
  const V3 line = Cross(in.normal, back.normal);
  const float sine = Length(line), cosine = Dot(in.normal, back.normal);
  if (sine < 0.5f || cosine < -0.8f || cosine > 0.8f) return false;  // the two sides of a thin wall, or one surface
  // The point of both planes that is nearest to the limb's middle.
  const V3 mid = (from + at) * 0.5f;
  const float da = in.at - Dot(in.normal, mid), db = back.at - Dot(back.normal, mid), den = 1.0f - cosine * cosine;
  edge->on = true;
  edge->at = mid + in.normal * ((da - cosine * db) / den) + back.normal * ((db - cosine * da) / den);
  edge->along = line * (1.0f / sine);
  edge->out = Normalize(in.normal + back.normal);
  return true;
}

// Asks for the floor under, and the walls near, the balls that moved most since they last asked.
inline void FindPlanes(World& world, Body& b, int most) {
  // The pelvis first: from where it was last known to be free to where it is now. All other balls
  // are asked from the inside of the body outwards, so they rely on it.
  Rigid& pelvis = b.part[kPelvis];
  if (Length(pelvis.x - b.safe) > 1.0f && world.Spare() > 0) {
    V3 hit, normal;
    const V3 way = Normalize(pelvis.x - b.safe);
    if (world.Ray(b.safe, pelvis.x + way * 4.0f, &hit, &normal)) {
      if (Dot(normal, way) > 0) normal = -normal;
      // Through a wall: the whole body is put back, and its speed into the wall is lost.
      const float back = Dot(normal, hit - pelvis.x) + 4.0f;
      for (Rigid& r : b.part) {
        r.x += normal * std::max(0.0f, back);
        const float into = Dot(r.v, normal);
        if (into < 0) r.v -= normal * into;
      }
    }
    b.safe = pelvis.x;
  }
  // The others in turn: those that moved most first, and all of them now and then.
  static thread_local std::vector<std::pair<float, int>> order;
  order.clear();
  for (int i = 0; i < int(b.balls.size()); ++i) {
    Ball& ball = b.balls[i];
    ++ball.age;
    const float moved = Length(PointAt(b.part[ball.part], ball.at) - ball.asked);
    if (moved > 1.0f || ball.age > 20) order.push_back({moved + float(ball.age) * 0.25f, i});
  }
  std::sort(order.begin(), order.end(), [](auto& x, auto& y) { return x.first > y.first; });
  for (int n = 0; n < int(order.size()) && n < most && world.Spare() >= 3; ++n) {
    Ball& ball = b.balls[order[n].second];
    const Rigid& r = b.part[ball.part];
    const V3 at = PointAt(r, ball.at);
    const V3 moving = r.v + Cross(r.w, at - r.x);
    ball.asked = at;
    ball.age = 0;
    // The floor: a height, flat. Its slope comes from the rays below, when one of them meets it.
    // A floor above the ball's middle is the next step of a stair, which is a wall for the ball
    // (the rays), unless it is the floor it already lies on and has sunk into.
    float height;
    const auto height_here = [&](const Plane& f) { return (f.at - f.normal.x * at.x - f.normal.z * at.z) / f.normal.y; };
    const bool known = world.Floor(at, &height) && (!ball.floor.on || height < at.y + 1.0f);
    if (known && !(ball.floor.on && std::fabs(height_here(ball.floor) - height) < 1.5f)) ball.floor = {true, {0, 1, 0}, height};
    // What a ray met: a floor counts if it is the one under the ball (this gives the slope), or if
    // the ball's middle is already behind it; the rest are walls.
    const auto keep = [&](const Plane& found, Plane& wall) {
      if (found.normal.y < 0.6f) wall = found;
      else if (Dot(found.normal, at) < found.at || !ball.floor.on ||
               std::fabs(height_here(found) - height_here(ball.floor)) < 2.0f)
        ball.floor = found;
    };
    // A wall between the inside of the body and the ball: from the part's joint (the torso: from
    // the pelvis) to the ball's far side.
    V3 from = ball.part == kPelvis || ball.part == kChest ? pelvis.x : JointOf(b.part[ball.part]);
    if (Length(at - from) < 1.0f && kParent[ball.part] >= 0) from = JointOf(b.part[kParent[ball.part]]);
    const V3 out = Normalize(at - from);
    V3 hit, normal;
    ball.wall.on = false;
    const bool limb_end = order[n].second % 2 == 1 && Shapes()[order[n].second / 2].to_child >= 0;
    if (world.Ray(from, at + out * (ball.radius + 3.0f), &hit, &normal)) {
      Plane found;
      KeepPlane(found, hit, normal, from);
      const bool past = Dot(found.normal, at) < found.at;
      if (!(limb_end && past && (ball.edge.on || FindEdge(world, from, at, found, &ball.edge)))) keep(found, ball.wall);
    }
    // A wall ahead of it; a wall it already knows is looked for again.
    const V3 ahead = ball.wall2.on ? -ball.wall2.normal : Normalize(moving);
    if (ball.wall2.on || Length(moving) > 0.3f) {
      ball.wall2.on = false;
      if (world.Ray(at, at + ahead * (ball.radius + 4.0f + 4.0f * Length(moving)), &hit, &normal)) {
        Plane found;
        KeepPlane(found, hit, normal, at);
        keep(found, ball.wall2);
      }
    }
  }
}

// ---- One tick ----------------------------------------------------------------------------------------------
constexpr int kSubsteps = 8;
constexpr float kGravity = 0.2778f;     // units per tick per tick: the game's own
constexpr float kMuscleStart = 1.6f;    // the muscles at the moment of death: 1 = about holds the part's weight
constexpr float kMuscleEnd = 0.22f;     // ... once limp: enough to unfold a heap, too little to move a body
constexpr float kMuscleFade = 28.0f;    // ticks it takes to fade
constexpr float kJointDrag = 0.06f;     // turning speed a joint loses per tick (flesh, clothes)
constexpr float kSettleDrag = 0.35f;    // ... and one that hardly moves any more, so that a body comes to rest
constexpr float kAirDrag = 0.004f;
constexpr float kCalmFrom = 140.0f;     // from this age on a body that lies there is brought to a stop ...
constexpr float kCalmTicks = 90.0f;     // ... which takes this long
constexpr float kCalmSpeed = 1.0f;      // "lies there": its pelvis and chest are slower than this
constexpr float kStillMove = 1.2f;      // units: a smaller move is "still"
constexpr int kSleepTicks = 30;

inline void Substep(Body& b, float h, float gravity) {
  for (Rigid& r : b.part) {
    r.x0 = r.x;
    r.q0 = r.q;
    r.v.y -= gravity * h;
    r.x += r.v * h;
    Turn(r, r.w * h);
  }
  // How strong the muscles are now. The legs give way sooner than the rest.
  const float fade = std::exp(-b.age / kMuscleFade), leg_fade = std::exp(-b.age / (kMuscleFade * 0.35f));
  bool touching[kNumParts] = {};
  const float late = std::clamp((b.age - 90.0f) * 0.003f, 0.0f, 0.3f);  // from 1.5 s on the body stiffens
  for (int i = 1; i < kNumParts; ++i) {
    const float f = i >= kThighA ? leg_fade : fade;
    const float strength = Info(i).strength * (kMuscleEnd + (kMuscleStart - kMuscleEnd) * f);
    SolveAngles(b, i, 1.0f / (strength * h * h));
    SolveJoint(b, i);
  }
  for (int i : b.close) {
    const int s = b.pairs[size_t(i) * 2], t = b.pairs[size_t(i) * 2 + 1];
    SolveCapsules(b.part[Shapes()[s].part], b.shape_a[s], b.shape_b[s], b.part[Shapes()[t].part], b.shape_a[t],
                  b.shape_b[t], b.pair_distance[size_t(i)], h);
  }
  for (size_t i = 0; i < b.balls.size(); ++i) {
    Ball& ball = b.balls[i];
    Rigid& r = b.part[ball.part];
    for (const Plane* plane : {&ball.floor, &ball.wall, &ball.wall2})
      if (plane->on && SolvePlane(r, ball.at, ball.radius, *plane, h)) touching[ball.part] = true;
    if (ball.edge.on && SolveEdge(r, b.shape_a[i / 2], b.shape_b[i / 2], ball.radius, ball.edge, h)) touching[ball.part] = true;
  }

  for (const Touch& touch : b.others)
    if (SolveOther(b, touch, h)) touching[Shapes()[touch.shape].part] = true;
  // The joints once more: a limb caught between two things may not be pulled off.
  for (int i = 1; i < kNumParts; ++i) SolveJoint(b, i);

  // The speeds, from what really happened.
  const bool lying = touching[kPelvis] || touching[kChest];
  for (int i = 0; i < kNumParts; ++i) {
    Rigid& r = b.part[i];
    r.v = (r.x - r.x0) * (1.0f / h);
    r.w = ToRotVec(Mul(r.q, Conj(r.q0))) * (1.0f / h);
    // Drag: a little from the air; more on a floor, and much more once it hardly moves there (it
    // sticks instead of creeping on).
    float drag = kAirDrag;
    if (touching[i]) drag += 0.04f + 0.6f * std::max(0.0f, 1.0f - (Length(r.v) + 8.0f * Length(r.w)) / 0.6f);
    if (lying) drag += late * 0.5f;
    r.v = r.v * (1.0f - drag * h);
    r.w = r.w * (1.0f - drag * h);
  }
  // No bouncing: a ball that touches a plane doesn't leave it faster than it came.
  for (Ball& ball : b.balls)
    for (const Plane* plane : {&ball.floor, &ball.wall, &ball.wall2}) {
      if (!plane->on) continue;
      Rigid& r = b.part[ball.part];
      const V3 arm = Rotate(r.q, ball.at - r.com);
      if (Dot(plane->normal, r.x + arm) > plane->at + ball.radius + 0.01f) continue;
      const float leaving = Dot(plane->normal, r.v + Cross(r.w, arm));
      if (leaving <= 0) continue;
      const V3 p = plane->normal * (-leaving / Ease(r, arm, plane->normal));
      r.v += p * r.inv_mass;
      r.w += InvInertia(r, Cross(arm, p));
    }
  // The joints' drag: a part's turning against its parent dies away.
  for (int i = 1; i < kNumParts; ++i) {
    Rigid &parent = b.part[kParent[i]], &child = b.part[i];
    const V3 apart = child.w - parent.w;
    const float speed = Length(apart);
    if (speed < 1e-6f) continue;
    const V3 n = apart * (1.0f / speed);
    const float slow = std::max(0.0f, 1.0f - speed / 0.08f);  // 1: not turning, 0: turning by 5 degrees a tick or more
    const V3 p = n * (-speed * std::min(1.0f, (kJointDrag + late + kSettleDrag * slow) * h) /
                      (Dot(n, InvInertia(parent, n)) + Dot(n, InvInertia(child, n))));
    child.w += InvInertia(child, p);
    parent.w -= InvInertia(parent, p);
  }
}

// One tick (1/60 s). `questions` = how many balls may ask for their floors and walls this tick.
// `obstacles`: the capsules of the bodies nearby.
inline void Tick(World& world, Body& b, float gravity_scale, int questions, const std::vector<Obstacle>& obstacles = {}) {
  if (b.asleep) return;
  b.others.clear();
  for (int i = 0; i < kNumShapes && !obstacles.empty(); ++i) {
    const Rigid& r = b.part[Shapes()[i].part];
    const V3 x = PointAt(r, b.shape_a[i]), y = PointAt(r, b.shape_b[i]);
    const float margin = Shapes()[i].radius + 3.0f + 1.5f * Length(r.v) + 20.0f * Length(r.w);
    V3 here, there;
    for (const Obstacle& o : obstacles)
      if (SegmentGap(x, y, o.a, o.b, &here, &there) < o.radius + margin) b.others.push_back({i, o});
  }
  FindPlanes(world, b, b.age < 1 ? int(b.balls.size()) : questions);
  // Which capsules are near each other (most are not: no need to look at them every substep).
  b.close.clear();
  for (size_t i = 0; i < b.pair_distance.size(); ++i) {
    const int s = b.pairs[i * 2], t = b.pairs[i * 2 + 1];
    const Shape &a = Shapes()[s], &c = Shapes()[t];
    b.pair_distance[i] = std::min(a.radius + c.radius, b.pair_distance[i] + 0.4f);
    const Rigid &p = b.part[a.part], &q = b.part[c.part];
    const float reach = b.pair_distance[i] + 0.5f * (Length(b.shape_b[s] - b.shape_a[s]) + Length(b.shape_b[t] - b.shape_a[t]));
    const V3 apart = PointAt(p, (b.shape_a[s] + b.shape_b[s]) * 0.5f) - PointAt(q, (b.shape_a[t] + b.shape_b[t]) * 0.5f);
    const float margin = 3.0f + Length(p.v - q.v) * 2.0f + 10.0f * (Length(p.w) + Length(q.w));
    if (Length(apart) < reach + margin) b.close.push_back(int(i));
  }
  // A limb that has moved away from its edge forgets it.
  for (size_t i = 0; i < b.balls.size(); ++i) {
    Ball& ball = b.balls[i];
    if (!ball.edge.on) continue;
    const Rigid& r = b.part[ball.part];
    const V3 reach = ball.edge.along * kEdgeLength;
    V3 on_limb, on_edge;
    const float gap = SegmentGap(PointAt(r, b.shape_a[i / 2]), PointAt(r, b.shape_b[i / 2]), ball.edge.at - reach,
                                 ball.edge.at + reach, &on_limb, &on_edge);
    const V3 end = PointAt(r, ball.at), start = PointAt(r, b.shape_a[i / 2]);
    if (gap > ball.radius + 4.0f || Length(on_limb - end) < 0.5f || Length(on_limb - start) < 0.5f) ball.edge.on = false;
  }
  V3 x[kNumParts];
  Quat q[kNumParts];
  for (int i = 0; i < kNumParts; ++i) x[i] = b.part[i].x, q[i] = b.part[i].q;
  for (int i = 0; i < kSubsteps; ++i) Substep(b, 1.0f / kSubsteps, kGravity * gravity_scale);
  b.age += 1;
  // The rules can pull against each other for ever (a hand caught under the chest, on the edge of a
  // step), which shows as a slow creeping or a tremble. So a body that lies there moves less and less
  // of what they ask for, until it is still.
  const float calm = std::clamp((b.age - kCalmFrom) / kCalmTicks, 0.0f, 1.0f);
  if (calm > 0 && Length(b.part[kPelvis].x - x[kPelvis]) < kCalmSpeed && Length(b.part[kChest].x - x[kChest]) < kCalmSpeed) {
    for (int i = 0; i < kNumParts; ++i) {
      Rigid& r = b.part[i];
      r.x = r.x + (x[i] - r.x) * calm;
      r.q = Mul(FromRotVec(ToRotVec(Mul(r.q, Conj(q[i]))) * (1.0f - calm)), q[i]);
      r.v = r.v * (1.0f - calm);
      r.w = r.w * (1.0f - calm);
    }
  }
  // Asleep once no part has gone a visible distance for a while (trembling in place doesn't count).
  bool moved = false;
  for (int i = 0; i < kNumParts && !moved; ++i)
    moved = Length(JointOf(b.part[i]) - b.still_at[i]) > kStillMove ||
            Length(PointAt(b.part[i], {0, 0, 10}) - b.still_front[i]) > kStillMove * 1.5f;
  if (moved) {
    b.still = 0;
    for (int i = 0; i < kNumParts; ++i) {
      b.still_at[i] = JointOf(b.part[i]);
      b.still_front[i] = PointAt(b.part[i], {0, 0, 10});
    }
  } else if (++b.still >= kSleepTicks) {
    b.asleep = true;
  }
}

// What a sleeping body lay on is gone: it moves again (but the muscles stay limp).
inline void Wake(Body& b) {
  b.asleep = false;
  b.still = 0;
  b.age = std::min(b.age, 100.0f);
}

}  // namespace pd::ragdoll
