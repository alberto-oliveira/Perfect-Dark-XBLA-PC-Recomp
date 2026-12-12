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

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/ppc/context.h>  // PPCContext, for calling the game's functions
#include <rex/logging.h>

#include "generated/default/perfect_dark_init.h"  // the game's functions (collision)
#include "pd_chr.h"
#include "pd_player.h"

REXCVAR_DECLARE(int32_t, pd_ragdoll_probe);      // TEMP_RAGDOLL_PROBE: bend angle in degrees, 0 = off
REXCVAR_DECLARE(int32_t, pd_ragdoll_probe_mtx);  // TEMP_RAGDOLL_PROBE: which matrix to bend
REXCVAR_DECLARE(bool, pd_ragdoll_log);           // TEMP_RAGDOLL: research logs
REXCVAR_DECLARE(bool, pd_ragdoll_freeze);        // TEMP_RAGDOLL_FREEZE: dying bodies keep their first pose
REXCVAR_DECLARE(bool, pd_ragdoll);               // ragdolls on dying characters
REXCVAR_DECLARE(int32_t, pd_ragdoll_gravity);    // % of the game's gravity
REXCVAR_DECLARE(int32_t, pd_ragdoll_max);        // bodies moving at once
REXCVAR_DECLARE(int32_t, pd_ragdoll_push);       // % of the death animation's speed the body keeps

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

// ---- Players ------------------------------------------------------------------------------------
// bool player->isdead: a u32 (big-endian, so its low byte is +3). N64 0xD8, but XBLA's player
// has 8 more bytes before it: player_die_by_shooter (sub_820FD1F0) stores 1 at +224.
constexpr uint32_t kPlayerIsDead = 0xE0;

// The player whose body `chr` is, 0 for a simulant.
inline uint32_t PlayerOfChr(const uint8_t* base, uint32_t chr) {
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pl::Player(base, n);
    if (player && pl::PropOf(base, player) == pd::chr::PropOfChr(base, chr)) return player;
  }
  return 0;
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
    const uint32_t player = PlayerOfChr(base, chr);
    const int dead = player ? (base[player + kPlayerIsDead + 3] ? 1 : 0) : 0;
    const int action = int8_t(base[chr + pd::chr::kChrActionType]) * 8 + dead;  // a change of either is logged
    auto it = last_action.find(chr);
    if (it != last_action.end() && it->second == action) continue;
    last_action[chr] = action;
    const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
    const pl::Vec push = pl::LoadVec(base, chr + kChrDieExtraSpeed);
    REXLOG_INFO(
        "[ragdoll] frame {} chr {} ({:08X} {}) action {} isdead {} lastshooter {} hitpart {} extraspeed {:.2f} {:.2f} {:.2f} at "
        "{:.1f} {:.1f} {:.1f}",
        pl::LoadU32(base, pl::kLevelFrames), i, chr, pd::chr::IsBot(base, chr) ? "bot" : "player", action / 8, action & 7,
        pl::LoadS16(base, chr + kChrLastShooter), int(base[chr + kChrHitPart]), push.x, push.y, push.z, at.x, at.y,
        at.z);
  }
}

// The physics knows a human body by these slots. Each body model maps them to its own joint
// ids (matrix numbers): the neck, waist and shoulders are fixed by the game
// (chr_handle_joint_positioned: 0 neck, 1 waist, 2 and 3 shoulders), the root is the
// CHRINFO node, and the limbs are found from the tree (each shoulder's child is its elbow,
// whose child is the hand; the root's other children are the hips, then knees, then feet).
// Which side A is depends on the model (step 1: elbow 5 hangs under shoulder 2 in one body
// model, under 3 in another); the physics doesn't care.
enum : int {
  kNeck, kWaist, kShoulderA, kShoulderB, kRoot,
  kElbowA, kHandA, kElbowB, kHandB,
  kHipA, kKneeA, kFootA, kHipB, kKneeB, kFootB,
  kNumJoints,
};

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
  int id[kNumJoints];           // physics slot -> joint id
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
  // The physics slots: the fixed joints, then the limbs found from the tree.
  auto only_child = [&](int j) {  // the one joint whose parent is j, -1 if none or several
    int found = -1;
    for (int c : sk.joints)
      if (sk.parent_of[c] == j) {
        if (found >= 0) return -1;
        found = c;
      }
    return found;
  };
  sk.ok = sk.root >= 0 && sk.nummatrices >= 15;
  if (!sk.ok) return sk;
  sk.id[kNeck] = 0;
  sk.id[kWaist] = 1;
  sk.id[kShoulderA] = 2;
  sk.id[kShoulderB] = 3;
  sk.id[kRoot] = sk.root;
  sk.id[kElbowA] = only_child(2);
  sk.id[kHandA] = only_child(sk.id[kElbowA]);
  sk.id[kElbowB] = only_child(3);
  sk.id[kHandB] = only_child(sk.id[kElbowB]);
  std::vector<int> hips;
  for (int c : sk.joints)
    if (sk.parent_of[c] == sk.root && c != 1) hips.push_back(c);
  if (hips.size() != 2 || sk.parent_of[1] != sk.root || sk.parent_of[0] != 1 || sk.parent_of[2] != 1 ||
      sk.parent_of[3] != 1) {
    sk.ok = false;
    return sk;
  }
  sk.id[kHipA] = hips[0];
  sk.id[kKneeA] = only_child(hips[0]);
  sk.id[kFootA] = only_child(sk.id[kKneeA]);
  sk.id[kHipB] = hips[1];
  sk.id[kKneeB] = only_child(hips[1]);
  sk.id[kFootB] = only_child(sk.id[kKneeB]);
  for (int slot = 0; slot < kNumJoints; ++slot)
    if (sk.id[slot] < 0) sk.ok = false;
  if (REXCVAR_GET(pd_ragdoll_log)) {  // TEMP_RAGDOLL
    std::string map;
    for (int slot = 0; slot < kNumJoints; ++slot) map += " " + std::to_string(sk.id[slot]);
    REXLOG_INFO("[ragdoll] skeleton {:08X}: {} slots{}", modeldef, sk.ok ? "ok" : "NOT ok", map);
  }
  return sk;
}

// ---- A ragdoll body ------------------------------------------------------------------------------
// The pose is kept in WORLD space, so it stays put while the camera moves:
//   world = camera-space matrix * inverse(rendermtx), and back: camera = world * rendermtx.
// At capture each matrix c is stored relative to its joint j: local[c] = W[c] * inverse(W[j]).
// Later, with the joint's new world matrix J[j], the matrix is local[c] * J[j].
constexpr int kLeadFrames = 8;  // the death animation's lead-in (about 0.13 s)

struct Body {
  uint32_t chr = 0;
  uint32_t modeldef = 0;
  bool captured = false;
  uint32_t started = 0;              // level frame of the death
  uint32_t player = 0;               // the player, for a player's body (0 for a simulant)
  // The lead-in: the death animation plays for kLeadFrames on-screen frames, so the hit's
  // reaction (picked by the game from the hit, the same on every PC) gives the ragdoll its
  // starting speed. lead_pos keeps the joints' last animated positions (by joint id).
  int lead = 0;
  uint32_t lead_frame = 0;
  pl::Vec lead_pos[kMaxMatrices];
  pl::Vec vel[kMaxMatrices];         // speed at capture, units per 60th (by joint id)
  pl::Vec last_pos;                  // the prop position last frame (a sudden jump = a respawn)
  Mtx local[kMaxMatrices];           // matrix relative to its joint (set at capture)
  Mtx joint[kMaxMatrices];           // each joint's current world matrix (by joint id)
  Mtx rest[kMaxMatrices];            // each joint's world matrix at capture (by joint id)
  // Physics (step 3), by slot (kNeck ...): each joint is a particle.
  int id[kNumJoints];                // slot -> joint id (the skeleton's map)
  pl::Vec p[kNumJoints];             // position now
  pl::Vec prev[kNumJoints];          // position one step ago (Verlet: velocity = p - prev)
  float ground = 0;                  // the floor's height under the body
  bool physics = false;              // set up (the first tick after the capture)
  // Collision (step 5), by slot: each joint's own floor, and where it was asked.
  float floor[kNumJoints];
  pl::Vec floor_at[kNumJoints];
  bool floor_asked[kNumJoints];
  int16_t rooms[8];                  // the rooms the body is in, -1 ended (for the queries)
  uint32_t rooms_frame = 0;
  bool asleep = false;
  int still = 0;                     // steps in a row with hardly any movement
  float knee_side = 1.0f;            // +1 or -1: turns the pelvis frame's z into "forward" (KneeHinge)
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
  for (int j : sk.joints) b.joint[j] = b.rest[j] = world[j];
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  const float frames = float(std::clamp(int(frame - b.lead_frame), 1, 10));
  for (int j : sk.joints) {
    const pl::Vec at = {world[j].m[3][0], world[j].m[3][1], world[j].m[3][2]};
    b.vel[j] = b.lead > 0 ? pl::Vec{(at.x - b.lead_pos[j].x) / frames, (at.y - b.lead_pos[j].y) / frames,
                                    (at.z - b.lead_pos[j].z) / frames}
                          : pl::Vec{};
  }
  for (int slot = 0; slot < kNumJoints; ++slot) b.id[slot] = sk.id[slot];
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

// ---- Physics (step 3) ------------------------------------------------------------------------------
// A Verlet ragdoll: every joint is a particle, and velocity is implicit (position now minus
// position one step ago). Each step:
//   1. move every particle by its velocity (a little damped) plus gravity;
//   2. a few times over, push particles back to the distances they had at capture (the
//      "constraints": bones, and braces that keep the pelvis and chest rigid);
//   3. keep particles above the floor, with friction.
// The joints' rotations are then rebuilt from where the particles are (RebuildJoints).
//
constexpr float kGravity = 0.2778f;  // units per step per step: the game's own (player walk tick, 0x82002C7C)
constexpr float kDamping = 0.99f;    // velocity kept per step (air drag)
constexpr float kFriction = 0.6f;    // horizontal velocity lost per step on the floor
constexpr int kIterations = 4;       // constraint passes per step
constexpr float kRadius = 6.0f;      // a joint's distance from the skin (keeps limbs above the floor)
constexpr float kNeckRadius = 14.0f; // the head is round and big
constexpr float kKneeKick = 1.5f;     // units per step: the knees' kick forward at the start
constexpr float kTopple = 1.0f;       // units per step: the upper body's push backward at the start
constexpr float kSleepMove = 0.05f;  // a step's largest particle move that counts as still
constexpr int kSleepSteps = 30;      // half a second still: the body sleeps

// A distance rule between two joints: at least `min` and at most `max` times the length at
// capture. Bones and braces are min = max = 1 (rigid); limits leave room.
struct Link {
  int a, b;
  float min, max;
};
inline const std::vector<Link>& Links() {
  static const std::vector<Link> links = [] {
    std::vector<Link> l;
    auto rigid = [&](std::initializer_list<int> group) {  // every pair in the group
      std::vector<int> g(group);
      for (size_t i = 0; i < g.size(); ++i)
        for (size_t k = i + 1; k < g.size(); ++k) l.push_back({g[i], g[k], 1.0f, 1.0f});
    };
    rigid({kRoot, kWaist, kHipA, kHipB});                 // the pelvis
    rigid({kWaist, kNeck, kShoulderA, kShoulderB});       // the chest
    for (auto [a, b] : {std::pair{kShoulderA, kElbowA}, {kElbowA, kHandA}, {kShoulderB, kElbowB},
                        {kElbowB, kHandB}, {kHipA, kKneeA}, {kKneeA, kFootA}, {kHipB, kKneeB}, {kKneeB, kFootB}})
      l.push_back({a, b, 1.0f, 1.0f});                    // the limb bones
    // Limits: the spine bends only so far, and arms and legs never fold flat.
    l.push_back({kNeck, kRoot, 0.75f, 1.02f});
    l.push_back({kNeck, kHipA, 0.7f, 1.05f});
    l.push_back({kNeck, kHipB, 0.7f, 1.05f});
    l.push_back({kShoulderA, kHandA, 0.45f, 1.0f});
    l.push_back({kShoulderB, kHandB, 0.45f, 1.0f});
    l.push_back({kHipA, kFootA, 0.55f, 1.0f});
    l.push_back({kHipB, kFootB, 0.55f, 1.0f});
    // Twist: the chest and the pelvis share only the waist particle, which alone would let
    // the chest spin freely about the spine. Shoulder-to-hip braces allow bending (the
    // distances shrink together) but little twist (one side grows while the other shrinks).
    l.push_back({kShoulderA, kHipA, 0.75f, 1.05f});
    l.push_back({kShoulderB, kHipB, 0.75f, 1.05f});
    l.push_back({kShoulderA, kHipB, 0.8f, 1.05f});
    l.push_back({kShoulderB, kHipA, 0.8f, 1.05f});
    // Spacing (no max): limbs keep out of each other and of the chest, so a body that drops
    // where it stood doesn't end in a heap of overlapping limbs.
    constexpr float kFar = 100.0f;
    l.push_back({kKneeA, kKneeB, 0.6f, kFar});
    l.push_back({kFootA, kFootB, 0.5f, kFar});
    for (int knee : {kKneeA, kKneeB}) l.push_back({knee, kNeck, 0.55f, kFar});
    for (int foot : {kFootA, kFootB}) {
      l.push_back({foot, kNeck, 0.5f, kFar});
      l.push_back({foot, kWaist, 0.5f, kFar});
    }
    for (int hand : {kHandA, kHandB}) l.push_back({hand, kRoot, 0.35f, kFar});
    return l;
  }();
  return links;
}

inline pl::Vec Sub(const pl::Vec& a, const pl::Vec& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline pl::Vec Add(const pl::Vec& a, const pl::Vec& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline pl::Vec Scale(const pl::Vec& a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float Dot(const pl::Vec& a, const pl::Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline pl::Vec Cross(const pl::Vec& a, const pl::Vec& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Length(const pl::Vec& a) { return std::sqrt(Dot(a, a)); }
inline pl::Vec Normalize(const pl::Vec& a) {
  const float l = Length(a);
  return l > 1e-6f ? Scale(a, 1.0f / l) : pl::Vec{0, 1, 0};
}
inline pl::Vec Translation(const Mtx& m) { return {m.m[3][0], m.m[3][1], m.m[3][2]}; }

// The z axis of the pelvis frame (the way RebuildJoints builds it): up = root to waist,
// sideways = hip A to hip B.
inline pl::Vec PelvisZ(const Body& b) {
  return Normalize(Cross(Normalize(Sub(b.p[kWaist], b.p[kRoot])), Sub(b.p[kHipB], b.p[kHipA])));
}

// The first tick after the capture: particles at the captured joints, at rest, then a push
// (for now: away from this PC's player, so the body falls; step 4 brings the real push).
inline void SetUpPhysics(const uint8_t* base, Body& b) {
  for (int j = 0; j < kNumJoints; ++j) b.p[j] = b.prev[j] = Translation(b.rest[b.id[j]]);
  // The floor under the body: a simulant's chr+0xB8, a player's vv_ground (player+120).
  // A body blown into the air has its floor far below its feet, which is fine; only a
  // value above the feet or absurdly far down is not believed.
  b.ground = b.player ? pl::LoadF32(base, b.player + pl::kGround) : pl::LoadF32(base, b.chr + pd::chr::kChrGround);
  const float feet = std::min(b.p[kFootA].y, b.p[kFootB].y);
  if (!(b.ground > feet - 1000.0f && b.ground < feet + 30.0f)) b.ground = feet - kRadius;
  for (int j = 0; j < kNumJoints; ++j) {
    b.floor[j] = b.ground;  // until each joint's own floor is asked (UpdateFloors)
    b.floor_asked[j] = false;
  }
  const uint32_t prop = pd::chr::PropOfChr(base, b.chr);
  bool ended = false;
  for (int i = 0; i < 8; ++i) {
    const int16_t room = (ended || i == 7) ? int16_t(-1) : pl::LoadS16(base, prop + pl::kPropRooms + uint32_t(i) * 2);
    if (room < 0) ended = true;
    b.rooms[i] = room;
  }

  // The starting speed: the death animation's, scaled by pd_ragdoll_push. A speed is a
  // difference p - prev, so prev is set back by it.
  const float push = float(REXCVAR_GET(pd_ragdoll_push)) / 100.0f;
  for (int j = 0; j < kNumJoints; ++j) b.prev[j] = Sub(b.p[j], Scale(b.vel[b.id[j]], push));
  // Limp legs: the knees always get a little kick forward (the way the body faces: its
  // root's local z axis), so a body that died standing still folds instead of balancing
  // on straight legs and toppling slowly like a plank.
  const Mtx& root = b.rest[b.id[kRoot]];
  pl::Vec forward = Normalize({root.m[2][0], 0.0f, root.m[2][2]});
  for (int j : {kKneeA, kKneeB}) b.prev[j] = Sub(b.prev[j], Scale(forward, kKneeKick));
  // ...and the upper body tips the other way, so the body topples over its folding knees
  // instead of dropping straight down onto them.
  for (int j : {kNeck, kShoulderA, kShoulderB}) b.prev[j] = Add(b.prev[j], Scale(forward, kTopple));
  // The knees' hinge (KneeHinge) needs "forward" from the particles alone: the pelvis
  // frame's z axis, or its opposite, whichever agrees with the root's forward now.
  b.knee_side = Dot(PelvisZ(b), forward) >= 0 ? 1.0f : -1.0f;
  b.physics = true;
  if (REXCVAR_GET(pd_ragdoll_log)) {
    const pl::Vec v = b.vel[b.id[kWaist]];
    REXLOG_INFO("[ragdoll] physics chr {:08X}: ground {:.1f} (chr+0xB8 {:.1f}), feet {:.1f}, root {:.1f}, waist speed "
                "{:.2f} {:.2f} {:.2f} (lead-in {} frames)",
                b.chr, b.ground, pl::LoadF32(base, b.chr + pd::chr::kChrGround), feet, b.p[kRoot].y, v.x, v.y, v.z,
                b.lead);
  }
}

// Knees bend one way only: the knee stays in front of the line from its hip to its foot.
// A knee behind it is moved forward onto the line, and its hip and foot back a little.
inline void KneeHinge(Body& b) {
  const pl::Vec forward = Scale(PelvisZ(b), b.knee_side);
  for (auto [hip, knee, foot] : {std::tuple{kHipA, kKneeA, kFootA}, {kHipB, kKneeB, kFootB}}) {
    const pl::Vec mid = Scale(Add(b.p[hip], b.p[foot]), 0.5f);
    const float behind = -Dot(Sub(b.p[knee], mid), forward);
    if (behind <= 0) continue;
    b.p[knee] = Add(b.p[knee], Scale(forward, behind * 0.75f));
    b.p[hip] = Sub(b.p[hip], Scale(forward, behind * 0.125f));
    b.p[foot] = Sub(b.p[foot], Scale(forward, behind * 0.125f));
  }
}

inline void SatisfyLinks(Body& b) {
  for (const Link& l : Links()) {
    const float rest = Length(Sub(Translation(b.rest[b.id[l.a]]), Translation(b.rest[b.id[l.b]])));
    const pl::Vec d = Sub(b.p[l.b], b.p[l.a]);
    const float len = Length(d);
    if (len < 1e-4f) continue;
    const float target = std::clamp(len, rest * l.min, rest * l.max);
    if (target == len) continue;
    // Move both ends half the error each, along the line between them.
    const pl::Vec fix = Scale(d, 0.5f * (len - target) / len);
    b.p[l.a] = Add(b.p[l.a], fix);
    b.p[l.b] = Sub(b.p[l.b], fix);
  }
  KneeHinge(b);
}

// ---- Collision (step 5) -----------------------------------------------------------------------------
// The game's own collision queries (N64 lib/collision.c), with points and room lists in
// guest memory below the game's stack (scratch). They cost real time (the sniper found the
// line test too slow for every dot every frame), so each frame has a budget shared by all
// bodies, a joint's floor is asked again only every few frames or after it moved, and a
// joint's path is line-tested only when it moved enough in that step.
constexpr int kQueryBudget = 64;     // queries per frame for all bodies together
constexpr int kFloorEvery = 4;       // frames between a joint's floor queries (staggered)
constexpr float kFloorMove = 8.0f;   // ...or sooner, once it moved this far
constexpr float kWallMove = 0.75f;   // a step shorter than this is not line-tested
constexpr int kRoomsEvery = 15;      // frames between room list refreshes

struct Collide {
  PPCContext& ctx;
  uint8_t* base;
  uint32_t scratch;  // 0x400 below the game's stack: points at +0, +16, +32, +48, rooms at +64
  int queries = 0;   // this frame's
  bool Spare() const { return queries < kQueryBudget; }
  PPCContext Call() {
    PPCContext call = ctx;
    call.r1.u64 = scratch - 0x200;  // the game's functions get stack below our scratch
    return call;
  }
  void StoreRooms(const int16_t* rooms) {
    for (int i = 0; i < 8; ++i) pl::StoreS16(base, scratch + 64 + uint32_t(i) * 2, rooms[i]);
  }
};

// The rooms around `at`, searched outwards from the body's rooms (sub_82108488, as the
// simulants' code uses it). The list is kept if the search finds nothing.
inline void RefreshRooms(Collide& cd, Body& b, const pl::Vec& at) {
  pl::StoreVec(cd.base, cd.scratch, at);
  cd.StoreRooms(b.rooms);
  PPCContext call = cd.Call();
  call.r3.u64 = 0;
  call.r4.u64 = cd.scratch;
  call.r5.u64 = cd.scratch + 64;
  sub_82108488(call, cd.base);
  ++cd.queries;
  if (pl::LoadS16(cd.base, cd.scratch + 64) < 0) return;
  for (int i = 0; i < 8; ++i) b.rooms[i] = pl::LoadS16(cd.base, cd.scratch + 64 + uint32_t(i) * 2);
}

// The floor under `at` (cd_find_ground_at_cyl_ct sub_820E7CE8: the highest floor in a
// small cylinder), asked from a little above, so a joint that sank in still finds it.
// -100000 when there is none.
inline float FloorUnder(Collide& cd, const Body& b, const pl::Vec& at) {
  pl::StoreVec(cd.base, cd.scratch, {at.x, at.y + 30.0f, at.z});
  cd.StoreRooms(b.rooms);
  PPCContext call = cd.Call();
  call.r3.u64 = cd.scratch;
  call.f1.f64 = 5.0;  // the cylinder's radius
  call.r5.u64 = cd.scratch + 64;
  call.r6.u64 = 0;
  call.r7.u64 = 0;
  sub_820E7CE8(call, cd.base);
  ++cd.queries;
  return float(call.f1.f64);
}

// Is the way from `from` to `to` blocked by a wall, floor or door? If so, where and the
// surface's normal (cd_test_los_oobok_findclosest_autoflags sub_820E4E88, then
// cd_get_obstacle_pos sub_820DDDC0 and cd_get_obstacle_normal sub_820E7070, as the
// Detonator's scorch marks use them).
inline bool Blocked(Collide& cd, const Body& b, const pl::Vec& from, const pl::Vec& to, pl::Vec* hit, pl::Vec* normal) {
  constexpr uint32_t kSurfaces = 0x20 | 0x02 | 0x10;  // CDTYPE_BG (walls, floors), DOORS, PATHBLOCKER (glass)
  pl::StoreVec(cd.base, cd.scratch, from);
  pl::StoreVec(cd.base, cd.scratch + 16, to);
  cd.StoreRooms(b.rooms);
  PPCContext call = cd.Call();
  call.r3.u64 = cd.scratch;
  call.r4.u64 = cd.scratch + 64;
  call.r5.u64 = cd.scratch + 16;
  call.r6.u64 = kSurfaces;
  sub_820E4E88(call, cd.base);
  ++cd.queries;
  if (call.r3.s32 != 0) return false;  // 0 = it hit something
  call.r3.u64 = cd.scratch + 32;
  call.r4.u64 = 0;
  call.r5.u64 = 0;
  sub_820DDDC0(call, cd.base);
  call.r3.u64 = cd.scratch + 48;
  sub_820E7070(call, cd.base);
  *hit = pl::LoadVec(cd.base, cd.scratch + 32);
  *normal = Normalize(pl::LoadVec(cd.base, cd.scratch + 48));
  return true;
}

// Keeps each joint's floor up to date, within the budget.
inline void UpdateFloors(Collide& cd, Body& b, uint32_t frame) {
  for (int j = 0; j < kNumJoints && cd.Spare(); ++j) {
    const pl::Vec d = Sub(b.p[j], b.floor_at[j]);
    const bool due = !b.floor_asked[j] || (frame + uint32_t(j)) % kFloorEvery == 0 ||
                     d.x * d.x + d.z * d.z > kFloorMove * kFloorMove || std::fabs(d.y) > kFloorMove;
    if (!due) continue;
    const float f = FloorUnder(cd, b, b.p[j]);
    b.floor_at[j] = b.p[j];
    b.floor_asked[j] = true;
    if (f > -99999.0f) b.floor[j] = f;  // none found (outside the rooms): keep the last one
  }
}

inline void Step(Collide& cd, Body& b, float gravity) {
  float moved = 0;
  pl::Vec before[kNumJoints];
  for (int j = 0; j < kNumJoints; ++j) {
    before[j] = b.p[j];
    const pl::Vec v = Scale(Sub(b.p[j], b.prev[j]), kDamping);
    b.prev[j] = b.p[j];
    b.p[j] = Add(b.p[j], v);
    b.p[j].y -= gravity;
  }
  // Walls and doors: a joint whose step crosses a surface stops on it, and loses its speed
  // into it (prev is moved so the velocity p - prev keeps only the part along the surface).
  for (int j = 0; j < kNumJoints && cd.Spare(); ++j) {
    if (Length(Sub(b.p[j], before[j])) < kWallMove) continue;
    pl::Vec hit, n;
    if (!Blocked(cd, b, before[j], b.p[j], &hit, &n)) continue;
    if (Dot(n, Sub(b.p[j], before[j])) > 0) n = Scale(n, -1.0f);  // face the way it came from
    const pl::Vec v = Sub(b.p[j], b.prev[j]);
    const pl::Vec along = Sub(v, Scale(n, Dot(v, n)));
    b.p[j] = Add(hit, Scale(n, 2.0f));
    b.prev[j] = Sub(b.p[j], Scale(along, 0.5f));
  }
  for (int i = 0; i < kIterations; ++i) {
    SatisfyLinks(b);
    for (int j = 0; j < kNumJoints; ++j) {
      const float floor = b.floor[j] + (j == kNeck ? kNeckRadius : kRadius);
      if (b.p[j].y < floor) {
        b.p[j].y = floor;
        // Friction: drag prev towards p horizontally, which takes away sliding speed.
        b.prev[j].x += (b.p[j].x - b.prev[j].x) * kFriction;
        b.prev[j].z += (b.p[j].z - b.prev[j].z) * kFriction;
      }
    }
  }
  for (int j = 0; j < kNumJoints; ++j) moved = std::max(moved, Length(Sub(b.p[j], b.prev[j])));
  b.still = moved < kSleepMove ? b.still + 1 : 0;
  if (b.still >= kSleepSteps) b.asleep = true;
}

// ---- Rebuilding the joints' rotations from the particles ---------------------------------------------
// 3x3 rotations in the row-vector convention (v' = v * R), kept in a Mtx's upper-left corner.

// The rotation that turns unit vector `from` into unit vector `to` by the shortest way.
inline Mtx Arc(const pl::Vec& from, const pl::Vec& to) {
  Mtx r{};
  r.m[3][3] = 1;
  const pl::Vec k = Cross(from, to);
  const float s = Length(k), c = Dot(from, to);
  float col[3][3];  // the column-vector form, built with Rodrigues' formula
  if (s < 1e-6f) {
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) col[i][j] = i == j ? 1.0f : 0.0f;
    // (opposite vectors would need a half turn; a joint never flips in one step)
  } else {
    const float kx[3][3] = {{0, -k.z, k.y}, {k.z, 0, -k.x}, {-k.y, k.x, 0}};
    float kx2[3][3] = {};
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j)
        for (int t = 0; t < 3; ++t) kx2[i][j] += kx[i][t] * kx[t][j];
    const float f = (1 - c) / (s * s);
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) col[i][j] = (i == j ? 1.0f : 0.0f) + kx[i][j] + kx2[i][j] * f;
  }
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) r.m[i][j] = col[j][i];  // transposed: row vectors
  return r;
}

// An orthonormal frame from a main direction and a sideways one, as the rows of a Mtx.
inline Mtx Frame(const pl::Vec& main, const pl::Vec& side) {
  const pl::Vec x = Normalize(main);
  const pl::Vec z = Normalize(Cross(x, side));
  const pl::Vec y = Cross(z, x);
  Mtx f{};
  f.m[0][0] = x.x; f.m[0][1] = x.y; f.m[0][2] = x.z;
  f.m[1][0] = y.x; f.m[1][1] = y.y; f.m[1][2] = y.z;
  f.m[2][0] = z.x; f.m[2][1] = z.y; f.m[2][2] = z.z;
  f.m[3][3] = 1;
  return f;
}
inline Mtx Transpose3(const Mtx& a) {
  Mtx t = a;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) t.m[i][j] = a.m[j][i];
  return t;
}

// Every joint's world matrix from the particles: its rest matrix turned by R (how its bone
// or frame has turned since the capture), placed at its particle.
inline void RebuildJoints(Body& b) {
  Mtx turn[kNumJoints];
  auto rest_pos = [&](int j) { return Translation(b.rest[b.id[j]]); };
  // A bone from j to its child c: the shortest turn from the rest direction to today's.
  auto bone = [&](int j, int c) {
    turn[j] = Arc(Normalize(Sub(rest_pos(c), rest_pos(j))), Normalize(Sub(b.p[c], b.p[j])));
  };
  // A block with a main and a sideways direction: R = transpose(F_rest) * F_now.
  auto block = [&](int j, int up, int sa, int sb) {
    const Mtx f0 = Frame(Sub(rest_pos(up), rest_pos(j)), Sub(rest_pos(sb), rest_pos(sa)));
    const Mtx f1 = Frame(Sub(b.p[up], b.p[j]), Sub(b.p[sb], b.p[sa]));
    turn[j] = Mul(Transpose3(f0), f1);
  };
  block(kRoot, kWaist, kHipA, kHipB);
  block(kWaist, kNeck, kShoulderA, kShoulderB);
  turn[kNeck] = turn[kWaist];  // the head rides on the chest
  bone(kShoulderA, kElbowA);
  bone(kElbowA, kHandA);
  turn[kHandA] = turn[kElbowA];  // stiff wrists
  bone(kShoulderB, kElbowB);
  bone(kElbowB, kHandB);
  turn[kHandB] = turn[kElbowB];
  bone(kHipA, kKneeA);
  bone(kKneeA, kFootA);
  turn[kFootA] = turn[kKneeA];  // stiff ankles
  bone(kHipB, kKneeB);
  bone(kKneeB, kFootB);
  turn[kFootB] = turn[kKneeB];

  for (int j = 0; j < kNumJoints; ++j) {
    Mtx m = b.rest[b.id[j]];
    m.m[3][0] = m.m[3][1] = m.m[3][2] = 0;
    m = Mul(m, turn[j]);  // the joint's axes (rows) turned
    m.m[3][0] = b.p[j].x;
    m.m[3][1] = b.p[j].y;
    m.m[3][2] = b.p[j].z;
    m.m[3][3] = 1;
    b.joint[b.id[j]] = m;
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
  if (!b.captured) {
    const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
    if (b.lead < kLeadFrames || frame == b.lead_frame) {
      // Still in the lead-in: the animation draws; keep where the joints are.
      if (frame != b.lead_frame) {
        for (int j : sk.joints) {
          const Mtx w = Mul(LoadMtx(base, matrices + uint32_t(j) * 64), render_inv);
          b.lead_pos[j] = {w.m[3][0], w.m[3][1], w.m[3][2]};
        }
        b.lead_frame = frame;
        ++b.lead;
      }
      return;
    }
    Capture(base, b, sk, matrices, render_inv);
  }
  if (b.captured) WritePose(base, b, sk, matrices, render);
}

// Once per game frame (TickOnce): starts a body for each character that begins to
// die (ACT_DIE), ends it when the character is up again, has respawned or is gone.
inline void Tick(PPCContext& ctx, uint8_t* base) {
  const bool log = REXCVAR_GET(pd_ragdoll_log);
  if (log) LogActions(base);
  auto& bodies = Bodies();
  const bool on = REXCVAR_GET(pd_ragdoll);
  const bool freeze = REXCVAR_GET(pd_ragdoll_freeze);  // TEMP_RAGDOLL_FREEZE: statues, no physics
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);

  // End the bodies whose character is no longer dying or dead, has jumped (a respawn) or is gone.
  for (auto it = bodies.begin(); it != bodies.end();) {
    const uint32_t chr = it->first;
    const char* why = nullptr;
    if (!on) why = "off";
    else if (frame < it->second.started) why = "new level";
    else if (!pd::chr::IsLiveChr(base, chr)) why = "gone";
    else if (it->second.player ? !base[it->second.player + kPlayerIsDead + 3] : !pd::chr::IsDown(base, chr)) why = "up";
    else if (!it->second.player) {
      // A player's respawn clears isdead (above), but a dead player's prop can jump while
      // the player is still dead, so this test is for simulants only.
      // A respawn puts the character elsewhere in one frame. (A body's prop may also slide a
      // long way while the death animation plays, which is not a respawn: so the test is
      // the move since last frame, not since the death.)
      const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
      const float dx = at.x - it->second.last_pos.x, dz = at.z - it->second.last_pos.z;
      if (dx * dx + dz * dz > 200.0f * 200.0f) why = "moved";
      it->second.last_pos = at;
    }
    if (why) {
      if (log) REXLOG_INFO("[ragdoll] end chr {:08X} at frame {}: {}", chr, frame, why);
      it = bodies.erase(it);
    } else {
      ++it;
    }
  }
  if (!on) return;

  // Physics: one step per 60th of a second of game time (lvupdate60freal, g_Vars+76).
  const float freal = pl::LoadF32(base, pl::kGVars + 76);
  const int steps = std::clamp(int(freal + 0.5f), 0, 4);
  Collide cd{ctx, base, ctx.r1.u32 - 0x400};
  const float gravity = kGravity * float(REXCVAR_GET(pd_ragdoll_gravity)) / 100.0f;

  // pd_ragdoll_max: beyond it, the oldest moving bodies stop where they are (asleep).
  {
    std::vector<Body*> moving;
    for (auto& [chr, b] : bodies)
      if (b.captured && !b.asleep) moving.push_back(&b);
    const size_t max = size_t(std::max(1, int(REXCVAR_GET(pd_ragdoll_max))));
    if (moving.size() > max) {
      std::sort(moving.begin(), moving.end(), [](const Body* x, const Body* y) { return x->started < y->started; });
      for (size_t i = 0; i + max < moving.size(); ++i) {
        moving[i]->asleep = true;
        if (log) REXLOG_INFO("[ragdoll] chr {:08X} stopped: more than {} bodies moving", moving[i]->chr, max);
      }
    }
  }
  const auto t0 = std::chrono::steady_clock::now();
  int awake = 0;
  for (auto& [chr, b] : bodies) {
    if (!b.captured || freeze) continue;
    if (!b.physics) SetUpPhysics(base, b);
    if (b.asleep) continue;
    ++awake;
    if (frame - b.rooms_frame >= kRoomsEvery && cd.Spare()) {
      RefreshRooms(cd, b, b.p[kWaist]);
      b.rooms_frame = frame;
    }
    if (steps > 0) UpdateFloors(cd, b, frame);
    for (int i = 0; i < steps; ++i) Step(cd, b, gravity);
    RebuildJoints(b);
    if (b.asleep && log) {
      float low = 1e9f, flo = 1e9f, fhi = -1e9f;
      for (int j = 0; j < kNumJoints; ++j) {
        low = std::min(low, b.p[j].y);
        flo = std::min(flo, b.floor[j]);
        fhi = std::max(fhi, b.floor[j]);
      }
      const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
      REXLOG_INFO("[ragdoll] asleep chr {:08X} at frame {}: ground {:.1f}, joints' floors {:.1f} to {:.1f}, lowest joint "
                  "{:.1f}, root {:.1f} {:.1f} {:.1f}, prop {:.1f} {:.1f} {:.1f}",
                  chr, frame, b.ground, flo, fhi, low, b.p[kRoot].x, b.p[kRoot].y, b.p[kRoot].z, at.x, at.y, at.z);
    }
  }

  // TEMP_RAGDOLL: the cost, every 2 s while any body is awake.
  {
    static double total_us = 0, max_us = 0;
    static int frames = 0, queries = 0, max_awake = 0;
    const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
    if (awake > 0) {
      total_us += us;
      max_us = std::max(max_us, us);
      queries += cd.queries;
      max_awake = std::max(max_awake, awake);
      if (++frames >= 120) {
        if (log)
          REXLOG_INFO("[ragdoll] cost: {:.0f} us a frame on average, {:.0f} at most, {:.1f} queries a frame, up to {} bodies awake",
                      total_us / frames, max_us, double(queries) / frames, max_awake);
        total_us = max_us = 0;
        frames = queries = max_awake = 0;
      }
    }
  }

  // Start a body for each character that has just begun to die: a simulant goes to
  // ACT_DIE; a player keeps ACT_BONDMULTI (25) and its player->isdead is set instead.
  for (int i = 0; i < pd::chr::ChrCount(base); ++i) {
    const uint32_t chr = pl::LoadU32(base, pd::chr::kMpAllChrPtrs + uint32_t(i) * 4);
    if (!pd::chr::IsLiveChr(base, chr) || bodies.count(chr)) continue;
    const uint32_t player = PlayerOfChr(base, chr);
    if (player ? !base[player + kPlayerIsDead + 3] : int8_t(base[chr + pd::chr::kChrActionType]) != 4) continue;
    Body b;
    b.chr = chr;
    b.player = player;
    b.started = frame;
    b.last_pos = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
    bodies[chr] = b;
    if (log) REXLOG_INFO("[ragdoll] start chr {:08X} ({}{}) at frame {}", chr, i, player ? ", a player" : "", frame);
  }
}

// From chr_tick's start, which runs once per character per frame: Tick once per level frame.
inline void TickOnce(PPCContext& ctx, uint8_t* base) {
  static uint32_t last = 0xFFFFFFFF;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame == last) return;
  last = frame;
  Tick(ctx, base);
}

}  // namespace pd::ragdoll
