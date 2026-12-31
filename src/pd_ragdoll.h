// Ragdolls: dying characters go limp and fall as physical bodies (plans: docs/plans/ragdoll.md, the
// first version; docs/plans/ragdoll-rework.md, this one).
//
// This file is the part that knows the game: it reads a dying character's pose, finds out what hit
// it, answers the physics' questions about floors and walls, and writes the pose back. The physics
// itself (rigid parts, joints with limits, muscles) is in pd_ragdoll_physics.h, which knows nothing
// about the game.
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
#include <chrono>  // TEMP_RAGDOLL
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/ppc/context.h>  // PPCContext, for calling the game's functions
#include <rex/logging.h>

#include "generated/default/perfect_dark_init.h"  // the game's functions (collision)
#include "pd_chr.h"
#include "pd_player.h"
#include "pd_ragdoll_physics.h"

REXCVAR_DECLARE(bool, pd_ragdoll);               // ragdolls on dying characters
REXCVAR_DECLARE(int32_t, pd_ragdoll_gravity);    // % of the game's gravity
REXCVAR_DECLARE(int32_t, pd_ragdoll_max);        // bodies moving at once
REXCVAR_DECLARE(int32_t, pd_ragdoll_hit);        // % of the push of the hit that killed
REXCVAR_DECLARE(bool, pd_ragdoll_log);           // TEMP_RAGDOLL: a log line for each death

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

constexpr uint32_t kNodeChrInfo = 0x01;      // rodata: u16 animpart, s16 mtxindex (+2)
constexpr uint32_t kNodePosition = 0x02;     // rodata: coord pos, u16 part (+12), s16 mtxindexes[3] (+14)
constexpr uint32_t kNodePositionHeld = 0x15; // rodata: coord pos, s16 mtxindex (+12)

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

// ---- The skeleton of a body model ----------------------------------------------------------------
// Built once per modeldef from its node tree. Every matrix belongs to a joint: the node that owns it
// (a POSITION node's extra matrices, e.g. the elbow's 15, belong to its joint; the remastered meshes
// don't draw with those). Each joint is one part of the physics' body, and every matrix then follows
// its part.
//
// The game fixes the neck, waist and shoulders (chr_handle_joint_positioned: 0 neck, 1 waist, 2 and
// 3 shoulders); the root is the CHRINFO node; the limbs are found from the tree (each shoulder's child
// is its elbow, whose child is the hand; the root's other children are the hips, then knees, feet).
constexpr int kMaxMatrices = 32;
constexpr int kHumanSkel = 9;  // skel->skel of every human body

struct Skeleton {
  bool ok = false;
  int nummatrices = 0;
  int id[kNumParts];           // part -> its joint's matrix
  int part_of[kMaxMatrices];   // matrix -> the part it follows
  // A limb's bone lies along its joint's own x axis, one way or the other depending on the side and
  // the model: +1 if it goes towards +x. 0: the torso and the head, whose axes are the standing body's.
  float along[kNumParts];
};

// By modeldef. Emptied at each new level, which may load another model at the same address.
inline std::unordered_map<uint32_t, Skeleton>& Skeletons() {
  static std::unordered_map<uint32_t, Skeleton> skeletons;
  return skeletons;
}

inline const Skeleton& SkeletonOf(const uint8_t* base, uint32_t modeldef) {
  auto& cache = Skeletons();
  auto it = cache.find(modeldef);
  if (it != cache.end()) return it->second;
  Skeleton& sk = cache[modeldef];
  const uint32_t skel = pl::LoadU32(base, modeldef + kDefSkel);
  sk.nummatrices = pl::LoadS16(base, modeldef + kDefNumMatrices);
  if (!pd::chr::Plausible(skel) || pl::LoadS16(base, skel) != kHumanSkel || sk.nummatrices < 15 ||
      sk.nummatrices > kMaxMatrices)
    return sk;  // not a human body: it keeps its death animation

  // The joints: their parents, and which way each is from its parent (its x in the parent's axes).
  int joint_of[kMaxMatrices], parent[kMaxMatrices], root = -1;
  float x_in_parent[kMaxMatrices] = {};
  for (int i = 0; i < kMaxMatrices; ++i) joint_of[i] = parent[i] = -1;
  std::vector<int> joints;
  const std::vector<Node> nodes = WalkNodes(base, modeldef);
  for (const Node& n : nodes) {
    const int id = n.mtx[0];
    if (id < 0 || id >= sk.nummatrices) continue;
    if (root < 0) root = id;  // the first owner in walk order: the CHRINFO root
    joints.push_back(id);
    parent[id] = n.parent >= 0 ? nodes[size_t(n.parent)].mtx[0] : -1;
    if (n.type == kNodePosition) x_in_parent[id] = pl::LoadF32(base, pl::LoadU32(base, n.address + kNodeRodata));
    for (int m : n.mtx)
      if (m >= 0 && m < sk.nummatrices) joint_of[m] = id;
  }
  auto only_child = [&](int j) {  // the one joint whose parent is j, -1 if none or several
    int found = -1;
    for (int c : joints)
      if (j >= 0 && parent[c] == j) {
        if (found >= 0) return -1;
        found = c;
      }
    return found;
  };
  std::vector<int> hips;
  for (int c : joints)
    if (parent[c] == root && c != 1) hips.push_back(c);
  if (root < 0 || hips.size() != 2 || parent[1] != root || parent[0] != 1 || parent[2] != 1 || parent[3] != 1) return sk;
  sk.id[kPelvis] = root;
  sk.id[kChest] = 1;
  sk.id[kHead] = 0;
  const int limb[4] = {kUpperArmA, kUpperArmB, kThighA, kThighB};
  const int first[4] = {2, 3, hips[0], hips[1]};
  for (int l = 0; l < 4; ++l) {
    sk.id[limb[l]] = first[l];
    sk.id[limb[l] + 1] = only_child(first[l]);
    sk.id[limb[l] + 2] = only_child(sk.id[limb[l] + 1]);
  }
  for (int part = 0; part < kNumParts; ++part)
    if (sk.id[part] < 0) return sk;
  for (int part = 0; part < kNumParts; ++part) {
    const bool limb_end = part == kHandA || part == kHandB || part == kFootA || part == kFootB;
    if (part <= kHead) sk.along[part] = 0;
    else if (limb_end) sk.along[part] = sk.along[part - 1];  // no child to tell: as the part above it
    else sk.along[part] = x_in_parent[sk.id[part + 1]] >= 0 ? 1.0f : -1.0f;
  }
  for (int m = 0; m < sk.nummatrices; ++m) {
    sk.part_of[m] = kPelvis;
    for (int part = 0; part < kNumParts; ++part)
      if (sk.id[part] == joint_of[m]) sk.part_of[m] = part;
  }
  sk.ok = true;
  return sk;
}

// ---- A character's pose -----------------------------------------------------------------------------
// The orientation of a part (from "standing straight, facing +z") out of its joint's world matrix,
// whose rows are the joint's axes.
inline Quat TurnOf(const Mtx& w, float along) {
  const V3 row_x = Normalize(V3{w.m[0][0], w.m[0][1], w.m[0][2]});
  const V3 row_y = Normalize(V3{w.m[1][0], w.m[1][1], w.m[1][2]});
  // Where the standing body's x, y and z point now. A limb hangs down (-y) along its bone.
  const V3 z = Normalize(V3{w.m[2][0], w.m[2][1], w.m[2][2]});
  const V3 y = along == 0.0f ? row_y : -(row_x * along);
  const V3 x = Cross(y, z);
  // The quaternion of the rotation that takes the axes there (from its largest part, for precision).
  if (x.x + y.y + z.z > 0) return Normalize(Quat{1 + x.x + y.y + z.z, y.z - z.y, z.x - x.z, x.y - y.x});
  if (x.x > y.y && x.x > z.z) return Normalize(Quat{y.z - z.y, 1 + x.x - y.y - z.z, y.x + x.y, z.x + x.z});
  if (y.y > z.z) return Normalize(Quat{z.x - x.z, y.x + x.y, 1 + y.y - x.x - z.z, z.y + y.z});
  return Normalize(Quat{x.y - y.x, z.x + x.z, z.y + y.z, 1 + z.z - x.x - y.y});
}

struct Pose {
  float time = -1000;  // on our clock
  V3 joint[kNumParts];
  Quat turn[kNumParts];
};

// Our clock: ticks (1/60 s) of game time since the start.
inline float& Clock() {
  static float clock = 0;
  return clock;
}

// ---- A ragdoll --------------------------------------------------------------------------------------
// The pose is kept in WORLD space, so it stays put while the camera moves:
//   world = camera-space matrix * inverse(rendermtx), and back: camera = world * rendermtx.
// At the start each matrix m is stored relative to its part's joint matrix: local[m] = W[m] * inverse(W[j]).
// Later, with the joint's new world matrix J[j], the matrix is local[m] * J[j].
struct Ragdoll {
  uint32_t chr = 0;
  uint32_t player = 0;               // the player, for a player's body (0 for a simulant)
  uint32_t modeldef = 0;
  uint32_t started = 0;              // level frame of the death
  float died = 0;                    // ... and on our clock
  bool moving = false;               // the physics has it: from the first time it is on screen
  pl::Vec last_pos;                  // the prop position last frame (a sudden jump = a respawn)
  Body body;
  Quat start[kNumParts];             // each part's orientation at the start
  Mtx start_joint[kNumParts];        // each part's joint matrix at the start
  Mtx joint[kNumParts];              // ... and now
  Mtx local[kMaxMatrices];
  int16_t rooms[8];                  // the rooms the body is in, -1 ended (for the collision queries)
  float rooms_time = -1000;
  float bed = 0;                     // the height of the floor it fell asleep on
  float drawn = 0;                   // TEMP_RAGDOLL: when it was last drawn
  uint32_t looked = 0;               // when that floor was last looked at (level frame)
};

inline std::unordered_map<uint32_t, Ragdoll>& Ragdolls() {
  static std::unordered_map<uint32_t, Ragdoll> ragdolls;
  return ragdolls;
}

// ---- What hit it --------------------------------------------------------------------------------------
// The game doesn't keep this for a multiplayer death (it plays a death animation picked at random),
// so the hits are noted as they come in, for the push.
struct LastHit {
  float time = -1000;
  V3 speed;             // what the hit gives the body, units per tick
  int part = kChest;    // the part hit; A = the body's left side here, B = its right side
};
inline std::unordered_map<uint32_t, LastHit>& Hits() {  // by chr
  static std::unordered_map<uint32_t, LastHit> hits;
  return hits;
}
inline LastHit& HitOf(uint32_t chr) { return Hits()[chr]; }

// The game's hit parts (N64 HITPART_*).
inline int PartOfHit(uint32_t hitpart) {
  static const int parts[] = {kChest, kFootA, kShinA, kThighA, kFootB, kShinB, kThighB, kPelvis, kHead,
                              kHandA, kForearmA, kUpperArmA, kHandB, kForearmB, kUpperArmB, kChest};
  return hitpart < 16 ? parts[hitpart] : kChest;
}

inline void AddHit(uint32_t chr, const V3& way, float damage, int part) {
  const float length = Length(way);
  if (!(length > 1e-3f && length < 1e6f)) return;
  LastHit& hit = HitOf(chr);
  if (Clock() - hit.time > 4.0f) hit = {};  // hits of the same moment (a shotgun's pellets) add up
  hit.time = Clock();
  hit.part = part;
  // A pistol's bullet (damage about 1) gives the body 2 units per tick, 1.2 m/s.
  hit.speed += way * ((1.2f + 0.8f * std::clamp(damage, 0.0f, 4.0f)) / length);
  constexpr float kMostSpeed = 5.0f;
  const float speed = Length(hit.speed);
  if (speed > kMostSpeed) hit.speed = hit.speed * (kMostSpeed / speed);
}

// chr_damage's entry (0x82128200): the PC that works the hit out knows its way and the part it met.
inline void NoteDamage(const uint8_t* base, uint32_t chr, uint32_t vector, uint32_t hitpart, double damage) {
  if (!pd::chr::Plausible(chr) || !AnyGuestPtr(vector)) return;
  const pl::Vec way = pl::LoadVec(base, vector);
  AddHit(chr, {way.x, way.y, way.z}, float(damage), PartOfHit(hitpart));
}

// The character with this number in the match: 0-7 players, 8 and up simulants. The game finds it by
// its configuration (sub_821CF3D0, sub_821CF150).
constexpr uint32_t kMpConfigs = 0x82642030;  // the configuration of each character, in g_MpAllChrPtrs' order
constexpr uint32_t kPlayerConfigs = 0x82641950, kPlayerConfigSize = 216;
constexpr uint32_t kSimulantConfigs = 0x826414F8, kSimulantConfigSize = 116;
inline uint32_t ChrOfNumber(const uint8_t* base, int number) {
  if (number < 0 || number >= 16) return 0;
  const uint32_t config = number < 8 ? kPlayerConfigs + uint32_t(number) * kPlayerConfigSize
                                     : kSimulantConfigs + uint32_t(number - 8) * kSimulantConfigSize;
  for (int i = 0; i < pd::chr::ChrCount(base); ++i) {
    if (pl::LoadU32(base, kMpConfigs + uint32_t(i) * 4) != config) continue;
    const uint32_t chr = pl::LoadU32(base, pd::chr::kMpAllChrPtrs + uint32_t(i) * 4);
    return pd::chr::IsLiveChr(base, chr) ? chr : 0;
  }
  return 0;
}

// The player-hit function's entry (0x821274A0): the other PCs only learn who hit whom, and how hard.
inline void NoteHitMessage(const uint8_t* base, int attacker, int victim, double health) {
  const uint32_t from = ChrOfNumber(base, attacker), to = ChrOfNumber(base, victim);
  if (!from || !to || from == to) return;
  const pl::Vec a = pl::LoadVec(base, pd::chr::PropOfChr(base, from) + pl::kPropPos);
  const pl::Vec b = pl::LoadVec(base, pd::chr::PropOfChr(base, to) + pl::kPropPos);
  AddHit(to, {b.x - a.x, (b.y - a.y) * 0.5f, b.z - a.z}, float(health) * 8.0f, kChest);  // 8: a full life in damage
}

// The explosion close to `at`, if there is one. Every PC sees the explosions, but only the PC of who
// set one off is told that it was the explosion that killed.
constexpr uint8_t kPropTypeExplosion = 7;
constexpr uint32_t kPropExplosion = 4;    // prop -> its explosion's record; a freed prop keeps its type but loses this
constexpr uint32_t kExplosionAge = 976;   // s16, ticks: it goes on burning long after the blast
constexpr int kBlastTicks = 40;
constexpr float kBlastReach = 500.0f;
inline bool BlastNear(const uint8_t* base, const V3& at, V3* where) {
  const uint32_t first = pl::LoadU32(base, pl::kGVars + pd::chr::kVarsProps);
  const uint32_t count = pl::LoadU32(base, pl::kGVars + pd::chr::kVarsMaxProps);
  if (!pd::chr::Plausible(first) || count > 10000u) return false;
  float nearest = kBlastReach;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t prop = first + i * pd::chr::kPropSize;
    const uint32_t explosion = pl::LoadU32(base, prop + kPropExplosion);
    if (base[prop] != kPropTypeExplosion || !AnyGuestPtr(explosion)) continue;
    if (pl::LoadS16(base, explosion + kExplosionAge) > kBlastTicks) continue;
    const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
    const float distance = Length(V3{p.x, p.y, p.z} - at);
    if (!(distance < nearest)) continue;
    nearest = distance;
    *where = {p.x, p.y, p.z};
  }
  return nearest < kBlastReach;
}

// The push that the death gives the body.
inline void PushBody(const uint8_t* base, Ragdoll& r) {
  Body& b = r.body;
  const float strength = float(REXCVAR_GET(pd_ragdoll_hit)) / 100.0f;
  const LastHit& hit = HitOf(r.chr);
  // Else: a fall, poison, the give-up key. With a slow connection a hit can be known well before the
  // death it caused.
  const bool was_hit = r.died - hit.time < 30.0f;
  V3 blast;
  // Also without a hit: nobody is told about somebody's own rocket.
  const bool blown = BlastNear(base, b.part[kChest].x, &blast);
  if (blown) {
    // Every part away from the blast and up, the near ones faster, so that the body also turns.
    for (Rigid& part : b.part) {
      const V3 way = part.x - blast;
      const float close = std::clamp(1.0f - Length(way) / (kBlastReach + 100.0f), 0.0f, 1.0f);
      part.v += (Normalize(way) * (9.0f * close) + V3{0, 0.5f + 3.0f * close, 0}) * strength;
    }
  } else if (was_hit) {
    // Which side the body calls A depends on its model; the hit says A for the left.
    int part = hit.part;
    if (part > kHead) {
      const bool is_a = (part - kUpperArmA) / 3 % 2 == 0;  // the limbs, three parts each: A, B, A, B
      const int side_a = is_a ? part : part - 3;
      if (b.side[side_a] < 0) part = is_a ? part + 3 : side_a;
    }
    Hit(b, part, hit.speed * strength);
  }
  if (REXCVAR_GET(pd_ragdoll_log)) {  // TEMP_RAGDOLL
    const V3 v = b.part[kChest].v, at = b.part[kPelvis].x;
    REXLOG_INFO("[ragdoll] start chr {:08X}{} {:.0f} ticks after the death at {:.0f} {:.0f} {:.0f}: {} {:.0f} ticks before, part {} speed {:.1f} {:.1f} {:.1f}, "
                "chest speed {:.1f} {:.1f} {:.1f}", r.chr, r.player ? " (player)" : "", Clock() - r.died, at.x, at.y, at.z,
                blown ? "blast" : was_hit ? "hit" : "no hit", r.died - hit.time, hit.part, hit.speed.x, hit.speed.y, hit.speed.z, v.x, v.y, v.z);
  }
}

// ---- Collision ------------------------------------------------------------------------------------------
// The game's own collision queries (N64 lib/collision.c), with points and room lists in guest memory
// below the game's stack (scratch). They cost real time (the sniper found the line test too slow for
// every dot every frame), so each frame has a budget shared by all bodies.
constexpr int kQueryBudget = 90;     // queries per frame for all bodies together
constexpr int kBallsPerTick = 6;     // how many of a body's balls ask, per tick (at most 3 queries each)
constexpr float kRoomsEvery = 15.0f; // ticks between room list refreshes

struct GameWorld : World {
  PPCContext& ctx;
  uint8_t* base;
  uint32_t scratch;            // points at +0, +16, +32, +48, rooms at +64
  int queries = 0;             // this frame's
  const int16_t* rooms = nullptr;  // the rooms of the body that asks
  bool doors = true;               // closed doors stop it

  GameWorld(PPCContext& ctx, uint8_t* base) : ctx(ctx), base(base), scratch(ctx.r1.u32 - 0x400) {}

  PPCContext Call() {
    PPCContext call = ctx;
    call.r1.u64 = scratch - 0x200;  // the game's functions get stack below our scratch
    ++queries;
    return call;
  }
  void Store(uint32_t offset, const V3& v) { pl::StoreVec(base, scratch + offset, {v.x, v.y, v.z}); }
  V3 Load(uint32_t offset) const {
    const pl::Vec v = pl::LoadVec(base, scratch + offset);
    return {v.x, v.y, v.z};
  }
  void StoreRooms(const int16_t* list) {
    for (int i = 0; i < 8; ++i) pl::StoreS16(base, scratch + 64 + uint32_t(i) * 2, list[i]);
  }

  int Spare() const override { return kQueryBudget - queries; }

  // cd_find_ground_at_cyl_ct (sub_820E7CE8): the highest floor in a small cylinder.
  bool Floor(const V3& at, float* height) override {
    Store(0, {at.x, at.y + 10.0f, at.z});
    StoreRooms(rooms);
    PPCContext call = Call();
    call.r3.u64 = scratch;
    call.f1.f64 = 2.0;  // the cylinder's radius
    call.r5.u64 = scratch + 64;
    call.r6.u64 = 0;
    call.r7.u64 = 0;
    sub_820E7CE8(call, base);
    *height = float(call.f1.f64);
    return *height > -99999.0f;  // -100000: none
  }

  // cd_test_los_oobok_findclosest_autoflags (sub_820E4E88), then cd_get_obstacle_pos (sub_820DDDC0)
  // and cd_get_obstacle_normal (sub_820E7070), as the Demolition Bow's scorch marks use them.
  bool Ray(const V3& from, const V3& to, V3* hit, V3* normal) override {
    constexpr uint32_t kSurfaces = 0x20 | 0x01 | 0x10;  // CDTYPE_BG (walls, floors), OBJS (crates), PATHBLOCKER (glass)
    constexpr uint32_t kClosedDoors = 0x1000;
    Store(0, from);
    Store(16, to);
    StoreRooms(rooms);
    PPCContext call = Call();
    call.r3.u64 = scratch;
    call.r4.u64 = scratch + 64;
    call.r5.u64 = scratch + 16;
    call.r6.u64 = kSurfaces | (doors ? kClosedDoors : 0);
    sub_820E4E88(call, base);
    if (call.r3.s32 != 0) return false;  // 0 = it hit something
    call.r3.u64 = scratch + 32;
    call.r4.u64 = 0;
    call.r5.u64 = 0;
    sub_820DDDC0(call, base);
    call.r3.u64 = scratch + 48;
    sub_820E7070(call, base);
    *hit = Load(32);
    *normal = Load(48);
    const float length = Length(*normal);
    if (!(length > 0.5f && length < 2.0f)) return false;
    *normal = *normal * (1.0f / length);
    return true;
  }

  // The rooms at `at` and the ones next to it. (Only walking out from the rooms it was in, as the
  // simulants do, isn't enough: that never forgets a room, so after a long flight the list is full of
  // old ones.) The list is kept if there are none: the body is in a wall's edge.
  void FindRooms(const V3& at, int16_t* list) {
    constexpr int kMost = 20;
    const uint32_t inside = scratch + 96, above = scratch + 144, best = scratch + 192;
    Store(0, at);
    PPCContext call = Call();
    call.r3.u64 = scratch;
    call.r4.u64 = inside;  // the rooms it is in
    call.r5.u64 = above;   // ... and those it is above
    call.r6.u64 = kMost;
    call.r7.u64 = best;
    sub_820D56C8(call, base);  // bg_find_rooms_by_pos
    int16_t found[8];
    int count = 0;
    for (uint32_t from : {inside, above}) {
      if (count > 0) break;
      for (int i = 0; i < kMost && count < 7; ++i) {
        const int16_t room = pl::LoadS16(base, from + uint32_t(i) * 2);
        if (room < 0) break;
        found[count++] = room;
      }
    }
    if (count == 0) return;
    for (int i = count; i < 8; ++i) found[i] = -1;
    StoreRooms(found);
    call = Call();
    call.r3.u64 = 0;
    call.r4.u64 = scratch;
    call.r5.u64 = scratch + 64;
    sub_82108488(call, base);  // chr_find_entered_rooms_at_pos: adds the ones next to it (7 at most in all)
    for (int i = 0; i < 8; ++i) list[i] = i == 7 ? int16_t(-1) : pl::LoadS16(base, scratch + 64 + uint32_t(i) * 2);
  }
};

// ---- From the pose to the physics and back --------------------------------------------------------------
// The poses of the living, so that a dying one keeps its movement: the last two times each character
// was drawn.
struct PoseHistory {
  Pose last, before;
};
inline std::unordered_map<uint32_t, PoseHistory>& Histories() {  // by chr
  static std::unordered_map<uint32_t, PoseHistory> histories;
  return histories;
}
inline PoseHistory& HistoryOf(uint32_t chr) { return Histories()[chr]; }

// The first time a dying body is on screen: the physics takes over from here.
inline void StartBody(const uint8_t* base, Ragdoll& r, const Skeleton& sk, const Mtx* world) {
  // The matrices, relative to their joints.
  for (int m = 0; m < sk.nummatrices; ++m) {
    Mtx inverse;
    if (!Inverse(world[sk.id[sk.part_of[m]]], &inverse)) return;  // tried again next frame
    r.local[m] = Mul(world[m], inverse);
  }
  const PoseHistory& history = HistoryOf(r.chr);
  const Pose& now = history.last;
  const Pose& before = history.before;
  Start start;
  start.ticks = now.time - before.time;
  const bool known = start.ticks > 0.5f && start.ticks < 8.0f &&
                     Length(now.joint[kPelvis] - before.joint[kPelvis]) < 15.0f * start.ticks;  // else it was moved
  if (!known) start.ticks = 1;
  for (int part = 0; part < kNumParts; ++part) {
    r.start_joint[part] = r.joint[part] = world[sk.id[part]];
    r.start[part] = start.turn[part] = now.turn[part];
    start.joint[part] = now.joint[part];
    start.joint_before[part] = known ? before.joint[part] : now.joint[part];
    start.turn_before[part] = known ? before.turn[part] : now.turn[part];
  }
  // The same variety on every PC: from where it died, roughly.
  const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, r.chr) + pl::kPropPos);
  start.seed = uint32_t(int(at.x / 50.0f) * 73 + int(at.z / 50.0f) * 179);
  SetUp(r.body, start);
  // An animation may jump from one frame to the next, and the network puts characters right. So the body
  // starts no faster than a sprint, and not upwards (it may be falling), and each part's own movement
  // on top of that is a person's.
  const auto at_most = [](const V3& v, float most) {
    const float length = Length(v);
    return length > most ? v * (most / length) : v;
  };
  const V3 pelvis = r.body.part[kPelvis].v;
  const V3 run = at_most({pelvis.x, 0, pelvis.z}, 7.0f) + V3{0, std::clamp(pelvis.y, -20.0f, 1.0f), 0};
  for (Rigid& part : r.body.part) {
    part.v = run + at_most(part.v - pelvis, 4.0f);
    part.w = at_most(part.w, 0.25f);
  }
  PushBody(base, r);
  r.body.age = std::min(Clock() - r.died, 60.0f);  // first seen late: limp already
  const uint32_t prop = pd::chr::PropOfChr(base, r.chr);
  bool ended = false;
  for (int i = 0; i < 8; ++i) {
    r.rooms[i] = ended || i == 7 ? int16_t(-1) : pl::LoadS16(base, prop + pl::kPropRooms + uint32_t(i) * 2);
    if (r.rooms[i] < 0) ended = true;
  }
  r.moving = true;
}

// Every part's joint matrix from the physics: its matrix at the start, turned as the part has turned
// since then, at the joint's place.
inline void RebuildJoints(Ragdoll& r) {
  for (int part = 0; part < kNumParts; ++part) {
    const Quat turned = Mul(r.body.part[part].q, Conj(r.start[part]));
    const V3 at = JointOf(r.body.part[part]);
    Mtx& m = r.joint[part];
    m = r.start_joint[part];
    for (int row = 0; row < 3; ++row) {
      const V3 axis = Rotate(turned, {m.m[row][0], m.m[row][1], m.m[row][2]});
      m.m[row][0] = axis.x;
      m.m[row][1] = axis.y;
      m.m[row][2] = axis.z;
    }
    m.m[3][0] = at.x;
    m.m[3][1] = at.y;
    m.m[3][2] = at.z;
  }
}

// ---- TEMP_RAGDOLL: logs ------------------------------------------------------------------------------------
inline void LogRest(const Ragdoll& r) {
  if (!REXCVAR_GET(pd_ragdoll_log)) return;
  const Body& b = r.body;
  float deepest = 0, highest = -1e9f, gap = 0;
  int walls = 0;
  std::string held;  // what holds it up: ball, kind, height above the pelvis's floor
  for (const Ball& ball : b.balls) {
    const V3 at = PointAt(b.part[ball.part], ball.at);
    if (ball.floor.on) deepest = std::max(deepest, ball.floor.at + ball.radius - Dot(ball.floor.normal, at));
    if (ball.floor.on) highest = std::max(highest, Dot(ball.floor.normal, at) - ball.floor.at);
    walls += ball.wall.on + ball.wall2.on;
    const auto holds = [&](const char* kind, const Plane& p) {
      if (p.on && p.normal.y > 0.2f && Dot(p.normal, at) - p.at < ball.radius + 1.0f)
        held += fmt::format(" {}{}:{:.0f}({:.1f})", kind, &ball - b.balls.data(), at.y, p.normal.y);
    };
    holds("f", ball.floor), holds("w", ball.wall), holds("v", ball.wall2);
    if (ball.edge.on) held += fmt::format(" e{}:{:.0f}", &ball - b.balls.data(), ball.edge.at.y);
  }
  for (int i = 1; i < kNumParts; ++i) gap = std::max(gap, Length(PointAt(b.part[kParent[i]], b.joint_at[i]) - JointOf(b.part[i])));
  const V3 at = b.part[kPelvis].x;
  REXLOG_INFO("[ragdoll] rest chr {:08X} after {:.0f} ticks at {:.0f} {:.0f} {:.0f}: deepest {:.1f} highest {:.0f} walls {} joint gap {:.1f}, "
              "pelvis up {:.2f} front {:.2f}, bed {:.0f}, others {}, held by{}", r.chr, b.age, at.x, at.y, at.z, deepest, highest, walls, gap,
              Rotate(b.part[kPelvis].q, {0, 1, 0}).y, Rotate(b.part[kPelvis].q, {0, 0, 1}).y, r.bed, b.others.size(), held);
}
inline void LogCost(double us, int awake, int queries) {
  static double total = 0, most = 0;
  static int frames = 0, asked = 0, bodies = 0;
  if (!REXCVAR_GET(pd_ragdoll_log) || awake == 0) return;
  total += us;
  most = std::max(most, us);
  asked += queries;
  bodies = std::max(bodies, awake);
  if (++frames < 200) return;
  REXLOG_INFO("[ragdoll] cost: {:.0f} us a frame, {:.0f} at most, {:.1f} queries, up to {} bodies awake", total / frames, most,
              double(asked) / frames, bodies);
  total = most = 0;
  frames = asked = bodies = 0;
}

// Two bodies whose hips are further apart than this can't touch.
constexpr float kBodyReach = 230.0f;

// Ragdoll::bed when the game finds no floor under a sleeping body: it lies on an object (only the rays
// meet those) or over an edge. It stays asleep.
constexpr float kNoBed = 1e9f;

// ---- Entry points -------------------------------------------------------------------------------

// chr_tick right after model_set_matrices_with_anim (0x82112DE4), for each character on screen: r1 =
// its stack (the renderdata at 96), r22 = the model, r29 = the chr.
inline void OnPose(uint8_t* base, uint32_t r1, uint32_t model, uint32_t chr) {
  if (!REXCVAR_GET(pd_ragdoll)) return;
  if (!pd::chr::Plausible(model) || pl::LoadU32(base, model + kModelChr) != chr) return;  // not a chr's body
  const uint32_t modeldef = pl::LoadU32(base, model + kModelDef);
  if (!pd::chr::Plausible(modeldef)) return;
  const Skeleton& sk = SkeletonOf(base, modeldef);
  if (!sk.ok || pl::LoadS16(base, modeldef + kDefNumMatrices) != sk.nummatrices) return;
  // renderdata.matrices has moved past this model's block by now (model_set_matrices);
  // model->matrices (+0x0C) points at its start.
  const uint32_t matrices = pl::LoadU32(base, model + 0x0C);
  const uint32_t rendermtx = pl::LoadU32(base, r1 + kRenderMtx);
  if (!AnyGuestPtr(matrices) || !AnyGuestPtr(rendermtx)) return;
  const Mtx render = LoadMtx(base, rendermtx);

  auto found = Ragdolls().find(chr);
  Ragdoll* r = found == Ragdolls().end() ? nullptr : &found->second;
  if (r && r->moving && r->modeldef != modeldef) r->moving = false;  // another body model (should not happen)
  if (!r || !r->moving) {
    // The animation still draws it: note its pose.
    Mtx render_inv, world[kMaxMatrices];
    if (!Inverse(render, &render_inv)) return;
    PoseHistory& history = HistoryOf(chr);
    if (Clock() > history.last.time) {
      history.before = history.last;
      history.last.time = Clock();
    }
    for (int part = 0; part < kNumParts; ++part) {
      const Mtx w = Mul(LoadMtx(base, matrices + uint32_t(sk.id[part]) * 64), render_inv);
      history.last.joint[part] = {w.m[3][0], w.m[3][1], w.m[3][2]};
      history.last.turn[part] = TurnOf(w, sk.along[part]);
    }
    if (!r) return;
    for (int m = 0; m < sk.nummatrices; ++m) world[m] = Mul(LoadMtx(base, matrices + uint32_t(m) * 64), render_inv);
    r->modeldef = modeldef;
    StartBody(base, *r, sk, world);
    return;  // this frame still shows the animation's pose, which is where the body starts
  }
  r->drawn = Clock();  // TEMP_RAGDOLL
  for (int m = 0; m < sk.nummatrices; ++m) {
    const Mtx world = Mul(r->local[m], r->joint[sk.part_of[m]]);
    StoreMtx(base, matrices + uint32_t(m) * 64, Mul(world, render));
  }
}

// ---- The body's place, for the game ---------------------------------------------------------------
// The character's prop keeps following the death animation that nobody sees (moving the prop itself
// could disturb the network and the respawns). So what the game shows at the prop's place is moved to
// the body: its shadow, the blood that spreads under it, and the test whether it is on screen at all.
inline const Ragdoll* BodyOf(uint32_t chr) {
  auto it = Ragdolls().find(chr);
  return it != Ragdolls().end() && it->second.moving ? &it->second : nullptr;
}

// Between the pelvis and the chest; `ground`: the floor under it.
inline V3 MiddleOf(const Ragdoll& r, float* ground = nullptr) {
  const V3 middle = (r.body.part[kPelvis].x + r.body.part[kChest].x) * 0.5f;
  if (ground) {
    const Plane& floor = r.body.balls[0].floor;  // the pelvis's
    *ground = floor.on ? (floor.at - floor.normal.x * middle.x - floor.normal.z * middle.z) / floor.normal.y : middle.y - 12.0f;
  }
  return middle;
}

// chr_render sub_821130D8 as it calls gfx_render_radial_shadow (0x82113AFC): the shadow's x, ground, z.
inline void OnShadow(uint32_t chr, double* x, double* ground, double* z) {
  const Ragdoll* r = BodyOf(chr);
  if (!r) return;
  float floor;
  const V3 at = MiddleOf(*r, &floor);
  *x = at.x;
  *ground = floor;
  *z = at.z;
}

// splats_create sub_821640D0 once it has worked out where the blood falls from (0x82164230): shot+0 and
// shot+28 (gunpos2d, gunpos3d), 50 above the prop.
inline void OnBlood(uint8_t* base, uint32_t prop, uint32_t shot, uint32_t type) {
  if (type != 1 || !pd::chr::Plausible(prop)) return;  // SPLATTYPE_PUDDLE: the blood under a dead body
  const Ragdoll* r = BodyOf(pl::LoadU32(base, prop + 4));
  if (!r) return;
  const V3 at = MiddleOf(*r);
  for (uint32_t offset : {0u, 28u}) pl::StoreVec(base, shot + offset, {at.x, at.y + 50.0f, at.z});
}

// pos_is_onscreen sub_8220F668 as it begins: the place it tests, as a pointer. For a body's own prop it
// becomes `scratch`, 12 bytes with the body's place.
//
// The game draws a prop only when it sees one of the rooms the prop is registered in, so a body that was
// thrown into another room would vanish there: it is registered in the rooms it lies in, with the game's
// own functions, as the Drone is. (Not this PC's own player, whose rooms the camera uses.)
inline uint32_t OnScreenTest(PPCContext& ctx, uint8_t* base, uint32_t stack, uint32_t prop, uint32_t pos, uint32_t scratch) {
  if (Ragdolls().empty() || pos != prop + pl::kPropPos || !scratch) return pos;
  const Ragdoll* r = BodyOf(pl::LoadU32(base, prop + 4));
  if (!r) return pos;
  const uint32_t own = pl::Player(base, 0);
  if (r->rooms[0] >= 0 && !(own && pl::PropOf(base, own) == prop)) {
    bool same = true;
    for (int i = 0; i < 8 && same; ++i) {
      same = pl::LoadS16(base, prop + pl::kPropRooms + uint32_t(i) * 2) == r->rooms[i];
      if (r->rooms[i] < 0) break;
    }
    if (!same) {
      const auto call_with_prop = [&](auto function) {
        PPCContext call = ctx;
        call.r1.u64 = stack - 0x400;
        call.r3.u64 = prop;
        function(call, base);
      };
      call_with_prop(sub_821FA2F8);  // prop_deregister_rooms
      for (int i = 0; i < 8; ++i) pl::StoreS16(base, prop + pl::kPropRooms + uint32_t(i) * 2, r->rooms[i]);
      call_with_prop(sub_821FA350);  // prop_register_rooms
    }
  }
  const V3 at = MiddleOf(*r);
  pl::StoreVec(base, scratch, {at.x, at.y, at.z});
  return scratch;
}

// Once per game frame (TickOnce): starts a body for each character that begins to
// die (ACT_DIE), ends it when the character is up again, has respawned or is gone.
inline void Tick(PPCContext& ctx, uint8_t* base) {
  auto& ragdolls = Ragdolls();
  const bool on = REXCVAR_GET(pd_ragdoll);
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);

  // End the bodies whose character is no longer dying or dead, has jumped (a respawn) or is gone.
  for (auto it = ragdolls.begin(); it != ragdolls.end();) {
    const uint32_t chr = it->first;
    Ragdoll& r = it->second;
    bool end = false;
    if (!on || frame < r.started || !pd::chr::IsLiveChr(base, chr)) {
      end = true;  // switched off, a new level, gone
    } else if (r.player) {
      end = !base[r.player + kPlayerIsDead + 3];
    } else {
      // A respawn puts the character elsewhere in one frame. (A body's prop may also slide a long way
      // while the death animation plays, which is not a respawn: so the test is the move since last
      // frame. A dead player's prop can jump while still dead, so it is for simulants only.)
      const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
      const float dx = at.x - r.last_pos.x, dz = at.z - r.last_pos.z;
      end = !pd::chr::IsDown(base, chr) || dx * dx + dz * dz > 200.0f * 200.0f;
      r.last_pos = at;
    }
    if (!end) {
      ++it;
      continue;
    }
    // Whoever lay on it falls down.
    const V3 at = r.body.part[kPelvis].x;
    const bool was_there = r.moving;
    it = ragdolls.erase(it);
    for (auto& [other_chr, other] : ragdolls)
      if (was_there && other.moving && other.body.asleep && Length(other.body.part[kPelvis].x - at) < kBodyReach) Wake(other.body);
  }

  // Our clock, and how many whole ticks have passed (lvupdate60freal, g_Vars+76).
  const float freal = std::clamp(pl::LoadF32(base, pl::kGVars + 76), 0.0f, 4.0f);
  static float owed = 0;
  Clock() += freal;
  owed += freal;
  const int ticks = int(owed);
  owed -= float(ticks);
  if (!on) return;

  // pd_ragdoll_max: beyond it, the oldest moving bodies stop where they are (asleep).
  std::vector<Ragdoll*> awake;
  for (auto& [chr, r] : ragdolls)
    if (r.moving && !r.body.asleep) awake.push_back(&r);
  std::sort(awake.begin(), awake.end(), [](const Ragdoll* x, const Ragdoll* y) { return x->started > y->started; });
  const size_t most = size_t(std::max(1, int(REXCVAR_GET(pd_ragdoll_max))));
  for (size_t i = most; i < awake.size(); ++i) awake[i]->body.asleep = true;
  if (awake.size() > most) awake.resize(most);

  GameWorld world(ctx, base);
  const auto t0 = std::chrono::steady_clock::now();  // TEMP_RAGDOLL
  const float gravity = float(REXCVAR_GET(pd_ragdoll_gravity)) / 100.0f;
  for (Ragdoll* r : awake) {
    if (Clock() - r->rooms_time >= kRoomsEvery && world.Spare() > 0) {
      world.FindRooms(r->body.part[kPelvis].x, r->rooms);
      r->rooms_time = Clock();
    }
    world.rooms = r->rooms;
    const float age = r->body.age;
    world.doors = age < 60.0f;  // while it falls; a door that closes on a lying body goes through it instead of bending it
    // The other bodies next to it, as they lie at the start of this frame.
    static thread_local std::vector<Obstacle> obstacles;
    obstacles.clear();
    for (const auto& [chr, other] : ragdolls)
      if (&other != r && other.moving && Length(other.body.part[kPelvis].x - r->body.part[kPelvis].x) < kBodyReach)
        AddObstacles(other.body, obstacles);
    for (int i = 0; i < ticks; ++i) Tick(world, r->body, gravity, kBallsPerTick, obstacles);
    // Numbers that make no sense must not reach the game: the body starts again from the animation.
    bool sane = true;
    for (const Rigid& part : r->body.part) sane = sane && Length(part.x) < 1e6f && Length(part.v) < 1e4f && std::fabs(part.q.w) < 2.0f;
    if (!sane) {
      REXLOG_WARN("[ragdoll] chr {:08X}: the physics failed, started again", r->chr);
      r->moving = false;
      continue;
    }
    if (REXCVAR_GET(pd_ragdoll_log) && age < 100 && r->body.age >= 100) {  // TEMP_RAGDOLL: tools/ragdoll-lab/film.py films it now
      const V3 at = MiddleOf(*r);
      const pl::Vec prop = pl::LoadVec(base, pd::chr::PropOfChr(base, r->chr) + pl::kPropPos);
      REXLOG_INFO("[ragdoll] lies chr {:08X} at {:.0f} {:.0f} {:.0f}, drawn {:.0f} ticks ago, {:.0f} from its prop, rooms {} {} {}", r->chr, at.x,
                  at.y, at.z, Clock() - r->drawn, Length(at - V3{prop.x, prop.y, prop.z}), r->rooms[0], r->rooms[1], r->rooms[2]);
    }
    if (r->body.asleep) {
      world.FindRooms(r->body.part[kPelvis].x, r->rooms);
      if (!world.Floor(r->body.part[kPelvis].x, &r->bed)) r->bed = kNoBed;
      LogRest(*r);  // TEMP_RAGDOLL
    }
    if (ticks > 0) RebuildJoints(*r);
  }
  LogCost(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count(), int(awake.size()), world.queries);  // TEMP_RAGDOLL

  // A sleeping body wakes up when the floor under it moves (a lift).
  for (auto& [chr, r] : ragdolls) {
    if (!r.moving || !r.body.asleep || frame - r.looked < 10 || world.Spare() <= 0) continue;
    r.looked = frame;
    world.rooms = r.rooms;
    float height;
    if (r.bed == kNoBed || !world.Floor(r.body.part[kPelvis].x, &height) || std::fabs(height - r.bed) < 1.0f) continue;
    Wake(r.body);
  }

  // Start a body for each character that has just begun to die: a simulant goes to
  // ACT_DIE; a player keeps ACT_BONDMULTI (25) and its player->isdead is set instead.
  for (int i = 0; i < pd::chr::ChrCount(base); ++i) {
    const uint32_t chr = pl::LoadU32(base, pd::chr::kMpAllChrPtrs + uint32_t(i) * 4);
    if (!pd::chr::IsLiveChr(base, chr) || ragdolls.count(chr)) continue;
    const uint32_t player = PlayerOfChr(base, chr);
    if (player ? !base[player + kPlayerIsDead + 3] : int8_t(base[chr + pd::chr::kChrActionType]) != 4) continue;
    Ragdoll& r = ragdolls[chr];
    r.chr = chr;
    r.player = player;
    r.started = frame;
    r.died = Clock();
    r.last_pos = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
  }
}

// From chr_tick's start, which runs once per character per frame: Tick once per level frame.
inline void TickOnce(PPCContext& ctx, uint8_t* base) {
  static uint32_t last = 0xFFFFFFFF;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame == last) return;
  if (frame < last) {  // a new level: other models and characters, maybe at the same addresses
    Ragdolls().clear();
    Skeletons().clear();
    Hits().clear();
    Histories().clear();
  }
  last = frame;
  Tick(ctx, base);
}

}  // namespace pd::ragdoll
