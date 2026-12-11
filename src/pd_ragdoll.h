// Ragdolls: dying characters go limp and fall as physical bodies (plan: docs/plans/ragdoll.md).
//
// How a character's body is drawn (N64 decomp chr.c chr_tick, lib/model.c):
//   - Each frame, for each character on screen, chr_tick (sub_82111FE0) calls
//     model_set_matrices_with_anim (sub_82191098) at 0x82112DE0. That plays the animation
//     and fills one 4x4 matrix per joint ("Mtxf", 16 big-endian floats) in per-frame
//     graphics memory. The matrices are in CAMERA space: world -> camera is the
//     renderdata's rendermtx (cam_get_world_to_screen_mtxf).
//   - Everything drawn for the character afterwards reads those matrices: the body and
//     head meshes, and the held gun and hat (chr_tick_child, which runs right after).
//   - So a ragdoll does not need its own drawing: our hook right after the call
//     (0x82112DE4) overwrites the matrices with the ragdoll's pose.
//
// Matrix convention (N64): points are ROW vectors, p' = p * M; the translation is the
// last row (m[3][0..2]). So "first A, then B" is A * B.
//
// The model's joints are its node tree (modeldef->rootnode): POSITION nodes (type 2) each
// own a matrix (mtxindex0; mtxindex1/2 are extra matrices of the same joint). The head
// is a separate model file whose nodes are grafted under the body's HEADSPOT node
// (model_attach_head), so one walk of the body's tree covers the head too.
//
// Header-only, like pd_handicap.h. All of this runs on the game thread.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "pd_chr.h"
#include "pd_player.h"

REXCVAR_DECLARE(int32_t, pd_ragdoll_probe);      // TEMP_RAGDOLL_PROBE: bend angle in degrees, 0 = off
REXCVAR_DECLARE(int32_t, pd_ragdoll_probe_mtx);  // TEMP_RAGDOLL_PROBE: which matrix to bend
REXCVAR_DECLARE(bool, pd_ragdoll_log);           // TEMP_RAGDOLL: research logs
REXCVAR_DECLARE(bool, pd_ragdoll_freeze);        // TEMP_RAGDOLL_FREEZE: dying bodies keep their first pose
REXCVAR_DECLARE(bool, pd_ragdoll);               // ragdolls on dying characters

namespace pd::ragdoll {

namespace pl = pd::player;

// ---- Guest structures (N64 decomp include/types.h) -----------------------------------
constexpr uint32_t kModelChr = 0x04;         // model->chr
constexpr uint32_t kModelDef = 0x08;         // model->definition
constexpr uint32_t kDefRootNode = 0x00;      // modeldef->rootnode
constexpr uint32_t kDefSkel = 0x04;          // modeldef->skel (struct skeleton { s16 skel; u16 numjoints; ... })
constexpr uint32_t kDefNumMatrices = 0x0E;   // s16 modeldef->nummatrices
constexpr uint32_t kNodeType = 0x00;         // u16 node->type (low byte = the type)
constexpr uint32_t kNodeRodata = 0x04;       // node->rodata
constexpr uint32_t kNodeParent = 0x08;
constexpr uint32_t kNodeNext = 0x0C;
constexpr uint32_t kNodeChild = 0x14;
constexpr uint32_t kRenderMtx = 96;          // renderdata.rendermtx, renderdata at 96(r1) in chr_tick
constexpr uint32_t kRenderMatrices = 96 + 0x10;  // renderdata.matrices (already advanced past this model)

constexpr uint32_t kNodeChrInfo = 0x01;      // rodata: u16 animpart, s16 mtxindex (+2)
constexpr uint32_t kNodePosition = 0x02;     // rodata: coord pos, u16 part (+12), s16 mtxindexes[3] (+14)
constexpr uint32_t kNodePositionHeld = 0x15; // rodata: coord pos, s16 mtxindex (+12)
constexpr uint32_t kNodeHeadSpot = 0x17;

// chrdata fields used for the death research
constexpr uint32_t kChrLastShooter = 0xEC;   // s16
constexpr uint32_t kChrHitPart = 0x2FD;      // u8
constexpr uint32_t kChrDieExtraSpeed = 0x40; // act_die.extraspeed (coord), while ACT_DIE

// Matrices and the camera matrix live in graphics memory, which can be in the physical
// range (0xA0000000 and up) that pd::chr::Plausible leaves out.
inline bool AnyGuestPtr(uint32_t p) { return p >= 0x10000u && p < 0xFFFF0000u; }

// ---- 4x4 matrices -----------------------------------------------------------------------
struct Mtx {
  float m[4][4];
};

inline Mtx LoadMtx(const uint8_t* base, uint32_t address) {
  Mtx r;
  for (int i = 0; i < 16; ++i) r.m[i / 4][i % 4] = pl::LoadF32(base, address + uint32_t(i) * 4);
  return r;
}
inline void StoreMtx(uint8_t* base, uint32_t address, const Mtx& a) {
  for (int i = 0; i < 16; ++i) pl::StoreF32(base, address + uint32_t(i) * 4, a.m[i / 4][i % 4]);
}

// a * b: with row vectors, applies a first, then b.
inline Mtx Mul(const Mtx& a, const Mtx& b) {
  Mtx r{};
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j)
      for (int k = 0; k < 4; ++k) r.m[i][j] += a.m[i][k] * b.m[k][j];
  return r;
}

// General 4x4 inverse (Gauss-Jordan with partial pivoting). The camera matrix holds a
// scale, so a "transpose the rotation" shortcut would not do. False if singular.
inline bool Inverse(const Mtx& in, Mtx* out) {
  float a[4][8];
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) {
      a[i][j] = in.m[i][j];
      a[i][j + 4] = i == j ? 1.0f : 0.0f;
    }
  for (int c = 0; c < 4; ++c) {
    int pivot = c;
    for (int r = c + 1; r < 4; ++r)
      if (std::fabs(a[r][c]) > std::fabs(a[pivot][c])) pivot = r;
    if (std::fabs(a[pivot][c]) < 1e-12f) return false;
    if (pivot != c)
      for (int j = 0; j < 8; ++j) std::swap(a[c][j], a[pivot][j]);
    const float inv = 1.0f / a[c][c];
    for (int j = 0; j < 8; ++j) a[c][j] *= inv;
    for (int r = 0; r < 4; ++r) {
      if (r == c) continue;
      const float f = a[r][c];
      for (int j = 0; j < 8; ++j) a[r][j] -= f * a[c][j];
    }
  }
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) out->m[i][j] = a[i][j + 4];
  return true;
}

// A rotation about the local X axis (bending forward/back, as N64 xrot), as a 4x4.
inline Mtx RotX(float radians) {
  const float c = std::cos(radians), s = std::sin(radians);
  Mtx r{};
  r.m[0][0] = 1;
  r.m[1][1] = c;
  r.m[1][2] = s;
  r.m[2][1] = -s;
  r.m[2][2] = c;
  r.m[3][3] = 1;
  return r;
}

// ---- The model's node tree -----------------------------------------------------------------
struct Node {
  uint32_t address = 0;
  int type = 0;     // node->type & 0xFF
  int depth = 0;
  int parent = -1;  // index in the list of the nearest ancestor that owns a matrix, -1 none
  int part = -1;    // POSITION: the joint's part number
  int mtx[3] = {-1, -1, -1};  // the matrices this node owns
};

// Walks the tree depth-first (child, then next, then back up), as model_update_matrices
// does. Capped, so a bad pointer cannot loop forever.
inline std::vector<Node> WalkNodes(const uint8_t* base, uint32_t modeldef) {
  std::vector<Node> nodes;
  std::vector<int> owner_stack;  // per depth: the index of the matrix owner above
  uint32_t node = pl::LoadU32(base, modeldef + kDefRootNode);
  int depth = 0;
  while (pd::chr::Plausible(node) && nodes.size() < 512) {
    Node n;
    n.address = node;
    n.type = pl::LoadU32(base, node + kNodeType) >> 16 & 0xFF;  // the u16 at +0, low byte
    n.depth = depth;
    const uint32_t rodata = pl::LoadU32(base, node + kNodeRodata);
    if (pd::chr::Plausible(rodata)) {
      if (n.type == kNodePosition) {
        n.part = uint16_t(pl::LoadS16(base, rodata + 12));
        for (int i = 0; i < 3; ++i) n.mtx[i] = pl::LoadS16(base, rodata + 14 + uint32_t(i) * 2);
      } else if (n.type == kNodePositionHeld) {
        n.mtx[0] = pl::LoadS16(base, rodata + 12);
      } else if (n.type == kNodeChrInfo) {
        n.mtx[0] = pl::LoadS16(base, rodata + 2);
      }
    }
    owner_stack.resize(size_t(depth) + 1, -1);
    n.parent = depth > 0 ? owner_stack[size_t(depth) - 1] : -1;
    nodes.push_back(n);
    owner_stack[size_t(depth)] = n.mtx[0] >= 0 ? int(nodes.size()) - 1 : n.parent;

    const uint32_t child = pl::LoadU32(base, node + kNodeChild);
    if (pd::chr::Plausible(child)) {
      node = child;
      ++depth;
      continue;
    }
    // No child: the next sibling, or the next sibling of the nearest ancestor that has one.
    while (pd::chr::Plausible(node)) {
      const uint32_t next = pl::LoadU32(base, node + kNodeNext);
      if (pd::chr::Plausible(next)) {
        node = next;
        break;
      }
      node = pl::LoadU32(base, node + kNodeParent);
      --depth;
      if (depth < 0) node = 0;
    }
  }
  return nodes;
}

// ---- TEMP_RAGDOLL_PROBE -----------------------------------------------------------------------
// Bends matrix `k` and every matrix under it by `degrees` about k's own X axis. If the
// remastered body bends at the waist and the head follows, the XBLA meshes are skinned
// from these N64 matrices and a ragdoll can drive them (step 1's go/no-go).
//
// For a point drawn with matrix c: p * Mc. Bending about joint k means: go to k's local
// space (* inverse(Mk)), rotate (* R), come back (* Mk). So every affected matrix becomes
// Mc * inverse(Mk) * R * Mk; for c = k that is simply R * Mk.
inline void ProbeBend(uint8_t* base, uint32_t matrices, int nummatrices, const std::vector<Node>& nodes, int k,
                      float degrees) {
  int top = -1;
  for (size_t i = 0; i < nodes.size(); ++i)
    if (nodes[i].mtx[0] == k) top = int(i);
  if (top < 0) return;

  const Mtx mk = LoadMtx(base, matrices + uint32_t(k) * 64);
  Mtx mk_inv;
  if (!Inverse(mk, &mk_inv)) return;
  const Mtx bend = Mul(Mul(mk_inv, RotX(degrees * 3.14159265f / 180.0f)), mk);

  // The subtree of `top`: the nodes after it in walk order, until the depth comes back up.
  std::vector<bool> done(size_t(nummatrices), false);
  for (size_t i = size_t(top); i < nodes.size(); ++i) {
    if (i != size_t(top) && nodes[i].depth <= nodes[size_t(top)].depth) break;
    for (int m : nodes[i].mtx) {
      if (m < 0 || m >= nummatrices || done[size_t(m)]) continue;
      done[size_t(m)] = true;
      const uint32_t at = matrices + uint32_t(m) * 64;
      StoreMtx(base, at, Mul(LoadMtx(base, at), bend));
    }
  }
}

// ---- TEMP_RAGDOLL research logs ---------------------------------------------------------------
// Once per body model: the node tree with each matrix owner, its parent owner and its
// position in the WORLD (the camera matrix undone), next to the chr's prop position.
inline void LogModelOnce(const uint8_t* base, uint32_t chr, uint32_t model, uint32_t modeldef, uint32_t rendermtx,
                         uint32_t matrices, int nummatrices, const std::vector<Node>& nodes) {
  static std::unordered_map<uint32_t, bool> seen;
  if (seen[modeldef]) return;
  seen[modeldef] = true;

  const uint32_t skel = pl::LoadU32(base, modeldef + kDefSkel);
  const int skeltype = pd::chr::Plausible(skel) ? pl::LoadS16(base, skel) : -1;
  const uint32_t prop = pd::chr::PropOfChr(base, chr);
  const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
  REXLOG_INFO("[ragdoll] model {:08X} def {:08X} chr {:08X} skel {} matrices {} nodes {} prop at {:.1f} {:.1f} {:.1f}",
              model, modeldef, chr, skeltype, nummatrices, nodes.size(), at.x, at.y, at.z);

  Mtx render_inv;
  const bool ok = Inverse(LoadMtx(base, rendermtx), &render_inv);
  for (size_t i = 0; i < nodes.size(); ++i) {
    const Node& n = nodes[i];
    if (n.mtx[0] < 0 && n.type != kNodeHeadSpot) continue;
    std::string where = "-";
    if (ok && n.mtx[0] >= 0 && n.mtx[0] < nummatrices) {
      // world = camera-space matrix * inverse(world -> camera)
      const Mtx w = Mul(LoadMtx(base, matrices + uint32_t(n.mtx[0]) * 64), render_inv);
      char text[96];
      std::snprintf(text, sizeof(text), "%.1f %.1f %.1f", w.m[3][0], w.m[3][1], w.m[3][2]);
      where = text;
    }
    REXLOG_INFO("[ragdoll]   node {} depth {} type {:02X} part {} mtx {} {} {} parent-node {} world {}", i, n.depth,
                n.type, n.part, n.mtx[0], n.mtx[1], n.mtx[2], n.parent, where);
  }
}

// Per character: every change of its action (ACT_DIE 4, ACT_DEAD 5 ...), with what the
// death push could be made of: the last shooter, the hit part and act_die's extraspeed.
inline void LogActions(const uint8_t* base) {
  static std::unordered_map<uint32_t, int> last_action;
  for (int i = 0; i < pd::chr::ChrCount(base); ++i) {
    const uint32_t chr = pl::LoadU32(base, pd::chr::kMpAllChrPtrs + uint32_t(i) * 4);
    if (!pd::chr::IsLiveChr(base, chr)) continue;
    const int action = int8_t(base[chr + pd::chr::kChrActionType]);
    auto it = last_action.find(chr);
    if (it != last_action.end() && it->second == action) continue;
    last_action[chr] = action;
    const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
    const pl::Vec push = pl::LoadVec(base, chr + kChrDieExtraSpeed);
    REXLOG_INFO(
        "[ragdoll] frame {} chr {} ({:08X} {}) action {} lastshooter {} hitpart {} extraspeed {:.2f} {:.2f} {:.2f} at "
        "{:.1f} {:.1f} {:.1f}",
        pl::LoadU32(base, pl::kLevelFrames), i, chr, pd::chr::IsBot(base, chr) ? "bot" : "player", action,
        pl::LoadS16(base, chr + kChrLastShooter), int(base[chr + kChrHitPart]), push.x, push.y, push.z, at.x, at.y,
        at.z);
  }
}

// ---- The skeleton of a body model ----------------------------------------------------------------
// Built once per modeldef from its node tree. Every matrix belongs to a joint: the node
// that owns it (a POSITION node's extra matrices, e.g. the elbow's 15 and 16, belong to
// its joint). The ragdoll moves joints; every matrix then follows its joint.
constexpr int kMaxMatrices = 32;
constexpr int kHumanSkel = 9;  // skel->skel of every human body (step 1's log)

struct Skeleton {
  bool ok = false;
  int nummatrices = 0;
  int joint_of[kMaxMatrices];   // matrix -> the primary matrix of its joint (the joint's id)
  int parent_of[kMaxMatrices];  // joint id -> its parent joint's id, -1 for the root
  std::vector<int> joints;      // the joint ids, parents before children
  int root = -1;
};

inline const Skeleton& SkeletonOf(const uint8_t* base, uint32_t modeldef) {
  static std::unordered_map<uint32_t, Skeleton> cache;
  auto it = cache.find(modeldef);
  if (it != cache.end()) return it->second;
  Skeleton& sk = cache[modeldef];
  const uint32_t skel = pl::LoadU32(base, modeldef + kDefSkel);
  sk.nummatrices = pl::LoadS16(base, modeldef + kDefNumMatrices);
  if (!pd::chr::Plausible(skel) || pl::LoadS16(base, skel) != kHumanSkel || sk.nummatrices <= 0 ||
      sk.nummatrices > kMaxMatrices)
    return sk;  // not a human body: it keeps its death animation
  for (int i = 0; i < kMaxMatrices; ++i) sk.joint_of[i] = sk.parent_of[i] = -1;
  const std::vector<Node> nodes = WalkNodes(base, modeldef);
  for (const Node& n : nodes) {
    const int id = n.mtx[0];
    if (id < 0 || id >= sk.nummatrices) continue;
    if (sk.root < 0) sk.root = id;  // the first owner in walk order: the CHRINFO root
    sk.joints.push_back(id);
    sk.parent_of[id] = n.parent >= 0 ? nodes[size_t(n.parent)].mtx[0] : -1;
    for (int m : n.mtx)
      if (m >= 0 && m < sk.nummatrices) sk.joint_of[m] = id;
  }
  for (int m = 0; m < sk.nummatrices; ++m)
    if (sk.joint_of[m] < 0) sk.joint_of[m] = sk.root;  // (none seen; just in case)
  sk.ok = sk.root >= 0 && sk.joints.size() >= 10;
  return sk;
}

// ---- A ragdoll body ------------------------------------------------------------------------------
// The pose is kept in WORLD space, so it stays put while the camera moves:
//   world = camera-space matrix * inverse(rendermtx), and back: camera = world * rendermtx.
// At capture each matrix c is stored relative to its joint j: local[c] = W[c] * inverse(W[j]).
// Later, with the joint's new world matrix J[j], the matrix is local[c] * J[j].
struct Body {
  uint32_t chr = 0;
  uint32_t modeldef = 0;
  bool captured = false;
  uint32_t started = 0;              // level frame of the death
  pl::Vec start_pos;                 // the prop position at the death (a jump = respawn)
  Mtx local[kMaxMatrices];           // matrix relative to its joint (set at capture)
  Mtx joint[kMaxMatrices];           // each joint's current world matrix (by joint id)
};

inline std::unordered_map<uint32_t, Body>& Bodies() {
  static std::unordered_map<uint32_t, Body> bodies;
  return bodies;
}

// The first frame a dying body is on screen: keep its animated pose, in world space.
inline void Capture(const uint8_t* base, Body& b, const Skeleton& sk, uint32_t matrices, const Mtx& render_inv) {
  Mtx world[kMaxMatrices];
  for (int m = 0; m < sk.nummatrices; ++m) world[m] = Mul(LoadMtx(base, matrices + uint32_t(m) * 64), render_inv);
  for (int m = 0; m < sk.nummatrices; ++m) {
    const int j = sk.joint_of[m];
    Mtx joint_inv;
    if (!Inverse(world[j], &joint_inv)) return;  // stays uncaptured; tried again next frame
    b.local[m] = Mul(world[m], joint_inv);
  }
  for (int j : sk.joints) b.joint[j] = world[j];
  b.captured = true;
  if (REXCVAR_GET(pd_ragdoll_log)) {
    REXLOG_INFO("[ragdoll] capture chr {:08X} at frame {} ({} matrices, root at {:.1f} {:.1f} {:.1f})", b.chr,
                pl::LoadU32(base, pl::kLevelFrames), sk.nummatrices, world[sk.root].m[3][0], world[sk.root].m[3][1],
                world[sk.root].m[3][2]);
  }
}

// Every frame the body is on screen: write its pose over the animation's.
inline void WritePose(uint8_t* base, const Body& b, const Skeleton& sk, uint32_t matrices, const Mtx& render) {
  for (int m = 0; m < sk.nummatrices; ++m) {
    const Mtx world = Mul(b.local[m], b.joint[sk.joint_of[m]]);
    StoreMtx(base, matrices + uint32_t(m) * 64, Mul(world, render));
  }
}

// ---- Entry points -------------------------------------------------------------------------------

// chr_tick right after model_set_matrices_with_anim (0x82112DE4): r1 = its stack (the
// renderdata at 96), r22 = the model, r29 = the chr.
inline void OnPose(uint8_t* base, uint32_t r1, uint32_t model, uint32_t chr) {
  const int probe = REXCVAR_GET(pd_ragdoll_probe);
  const bool log = REXCVAR_GET(pd_ragdoll_log);
  auto& bodies = Bodies();
  auto body = bodies.find(chr);
  if (!probe && !log && body == bodies.end()) return;  // the usual case: nothing to do
  if (!pd::chr::Plausible(model) || pl::LoadU32(base, model + kModelChr) != chr) return;  // not a chr's body
  const uint32_t modeldef = pl::LoadU32(base, model + kModelDef);
  if (!pd::chr::Plausible(modeldef)) return;
  const int nummatrices = pl::LoadS16(base, modeldef + kDefNumMatrices);
  // renderdata.matrices has moved past this model's block by now (model_set_matrices);
  // model->matrices (+0x0C) points at its start.
  const uint32_t matrices = pl::LoadU32(base, model + 0x0C);
  const uint32_t rendermtx = pl::LoadU32(base, r1 + kRenderMtx);
  if (nummatrices <= 0 || nummatrices > 128 || !AnyGuestPtr(matrices) || !AnyGuestPtr(rendermtx)) return;

  if (log || probe) {
    const std::vector<Node> nodes = WalkNodes(base, modeldef);
    if (log) LogModelOnce(base, chr, model, modeldef, rendermtx, matrices, nummatrices, nodes);
    if (probe) ProbeBend(base, matrices, nummatrices, nodes, REXCVAR_GET(pd_ragdoll_probe_mtx), float(probe));
  }
  if (body == bodies.end()) return;

  Body& b = body->second;
  const Skeleton& sk = SkeletonOf(base, modeldef);
  if (!sk.ok || sk.nummatrices != nummatrices) return;
  if (b.modeldef != modeldef) {  // a different body model than at capture (should not happen)
    b.modeldef = modeldef;
    b.captured = false;
  }
  const Mtx render = LoadMtx(base, rendermtx);
  Mtx render_inv;
  if (!Inverse(render, &render_inv)) return;
  if (!b.captured) Capture(base, b, sk, matrices, render_inv);
  if (b.captured) WritePose(base, b, sk, matrices, render);
}

// Once per game frame (PdTestPlayerTick): starts a body for each character that begins to
// die (ACT_DIE), ends it when the character is up again, has respawned or is gone.
inline void Tick(uint8_t* base) {
  const bool log = REXCVAR_GET(pd_ragdoll_log);
  if (log) LogActions(base);
  auto& bodies = Bodies();
  const bool on = REXCVAR_GET(pd_ragdoll) && REXCVAR_GET(pd_ragdoll_freeze);  // step 2: statues only
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);

  // End the bodies whose character is no longer dying or dead, has jumped (a respawn) or is gone.
  for (auto it = bodies.begin(); it != bodies.end();) {
    const uint32_t chr = it->first;
    const char* why = nullptr;
    if (!on) why = "off";
    else if (frame < it->second.started) why = "new level";
    else if (!pd::chr::IsLiveChr(base, chr)) why = "gone";
    else if (!pd::chr::IsDown(base, chr)) why = "up";
    else {
      const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
      const float dx = at.x - it->second.start_pos.x, dz = at.z - it->second.start_pos.z;
      if (dx * dx + dz * dz > 300.0f * 300.0f) why = "moved";
    }
    if (why) {
      if (log) REXLOG_INFO("[ragdoll] end chr {:08X} at frame {}: {}", chr, frame, why);
      it = bodies.erase(it);
    } else {
      ++it;
    }
  }
  if (!on) return;

  // Start a body for each character that has just begun to die.
  for (int i = 0; i < pd::chr::ChrCount(base); ++i) {
    const uint32_t chr = pl::LoadU32(base, pd::chr::kMpAllChrPtrs + uint32_t(i) * 4);
    if (!pd::chr::IsLiveChr(base, chr) || bodies.count(chr)) continue;
    if (int8_t(base[chr + pd::chr::kChrActionType]) != 4) continue;  // ACT_DIE
    Body b;
    b.chr = chr;
    b.started = frame;
    b.start_pos = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
    bodies[chr] = b;
    if (log) REXLOG_INFO("[ragdoll] start chr {:08X} ({}) at frame {}", chr, i, frame);
  }
}

}  // namespace pd::ragdoll
