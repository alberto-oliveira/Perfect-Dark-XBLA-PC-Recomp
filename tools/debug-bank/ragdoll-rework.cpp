// Debug code of the ragdoll rework (branch ragdoll-rework, docs/plans/ragdoll-rework.md). Kept so that it
// can be recovered; not built.

// ---- The pose probe -------------------------------------------------------------------------------
// Lived in src/pd_ragdoll.h of the FIRST ragdoll (before the rework; it uses that version's Skeleton:
// kNumJoints, sk.root, sk.parent_of), called from OnPose for every character on screen, dead or alive.
// Its files feed tools/ragdoll-lab/export.py (`starts`, `angles`). Never committed in place.

// ---- TEMP_RAGDOLL_PROBE2: writes every body model's joints and the living characters' poses to
// logs/ragposes-<pid>.txt (joint limits are fitted from them offline).
inline void ProbePose(const uint8_t* base, uint32_t chr, uint32_t modeldef, uint32_t matrices, const Mtx& render_inv, int nummatrices) {
  static std::FILE* file = nullptr;
  static bool tried = false;
  if (!tried) {
    tried = true;
    char name[64];
    std::snprintf(name, sizeof(name), "logs/ragposes-%d.txt", int(_getpid()));
    file = std::fopen(name, "wb");
  }
  if (!file) return;
  const Skeleton& sk = SkeletonOf(base, modeldef);
  if (!sk.ok || sk.nummatrices != nummatrices) return;
  static std::unordered_map<uint32_t, bool> seen;
  if (!seen[modeldef]) {
    seen[modeldef] = true;
    std::fprintf(file, "M %08X %d", modeldef, sk.root);
    for (int s = 0; s < kNumJoints; ++s) std::fprintf(file, " %d", sk.id[s]);
    std::fprintf(file, "\n");
    for (const Node& n : WalkNodes(base, modeldef)) {
      if (n.mtx[0] < 0) continue;
      const uint32_t rodata = pl::LoadU32(base, n.address + kNodeRodata);
      const pl::Vec at = n.type == kNodeChrInfo ? pl::Vec{} : pl::LoadVec(base, rodata);
      std::fprintf(file, "J %d parent %d type %04X mtx %d %d %d pos %.3f %.3f %.3f\n", n.mtx[0], sk.parent_of[n.mtx[0]],
                   pl::LoadU32(base, n.address) >> 16, n.mtx[0], n.mtx[1], n.mtx[2], at.x, at.y, at.z);
    }
  }
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  static std::unordered_map<uint32_t, uint32_t> last;
  if (frame - last[chr] < 6) return;
  last[chr] = frame;
  std::fprintf(file, "P %08X %u %08X %d", modeldef, frame, chr, int(int8_t(base[chr + pd::chr::kChrActionType])));
  for (int m = 0; m < nummatrices; ++m) {
    const Mtx w = Mul(LoadMtx(base, matrices + uint32_t(m) * 64), render_inv);
    for (int r = 0; r < 4; ++r) std::fprintf(file, " %.4g %.4g %.4g", w.m[r][0], w.m[r][1], w.m[r][2]);
  }
  std::fprintf(file, "\n");
  std::fflush(file);
}
