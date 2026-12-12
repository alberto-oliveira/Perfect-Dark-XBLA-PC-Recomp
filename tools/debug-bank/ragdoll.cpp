// Debug code of the ragdoll mod (branch ragdoll, worktree pd-wt; src/pd_ragdoll.h, src/main.cpp,
// src/perfect_dark_app.h, src/pd_swap.h, src/pd_player.h). Not built; kept only so the code
// can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Ragdoll: move the TEMP_RAGDOLL debug code to the debug bank").
//
// What for:
// - TEMP_RAGDOLL_PROBE (pd_ragdoll_probe = degrees, pd_ragdoll_probe_mtx = matrix): bent every
//   character's matrix N and its subtree in OnPose. Step 1's go/no-go: the remastered body
//   bends at the waist and the head follows (6799065).
// - TEMP_RAGDOLL_FREEZE (pd_ragdoll_freeze): bodies captured but no physics: statues, to
//   check the capture and write-back while the camera moves (step 2, 4fa2282).
// - pd_ragdoll_log, the "[ragdoll]" lines:
//   - LogModelOnce: each body model's node tree, with matrix owners and world positions;
//   - LogActions: every change of a chr's action or of player->isdead, with lastshooter,
//     hitpart and act_die extraspeed (found: in MP lastshooter and hitpart stay unset);
//   - the skeleton slot map; capture, physics set-up, start, end and asleep lines;
//   - "stopped: more than N bodies moving";
//   - the cost, every 120 frames while a body is awake (us a frame, queries a frame).
// - Test verbs:
//   - `hurt botN [here]` (Action::kHurt): simulant N's damage (chr+256) set to maxdamage
//     (chr+260) - 0.1; with `here` it is moved to the player's spot and facing
//     (PdSwapMoveBot);
//   - `giveup on|off`: pd::swap::g_giveup_test, ORed into the give-up key poll
//     (perfect_dark_app.h TickGiveUpKey).
// No debug-only hooks or toml entries: the mod's two hooks (PdHookRagdollPose 0x82112DE4,
// PdHookRagdollFrame 0x82111FF4) stay.
// The scenarios that used these (ragdoll-probe, -statue, -fall, -deaths, -walls, -stress)
// are in tools/debug-bank/ragdoll-scenarios/.

// ==== src/pd_ragdoll.h: cvar declarations ====
REXCVAR_DECLARE(int32_t, pd_ragdoll_probe);      // TEMP_RAGDOLL_PROBE: bend angle in degrees, 0 = off
REXCVAR_DECLARE(int32_t, pd_ragdoll_probe_mtx);  // TEMP_RAGDOLL_PROBE: which matrix to bend
REXCVAR_DECLARE(bool, pd_ragdoll_log);           // TEMP_RAGDOLL: research logs
REXCVAR_DECLARE(bool, pd_ragdoll_freeze);        // TEMP_RAGDOLL_FREEZE: dying bodies keep their first pose

// ==== src/pd_ragdoll.h: research constants (chrdata fields read by LogActions) ====

// chrdata fields used for the death research
constexpr uint32_t kChrLastShooter = 0xEC;   // s16
constexpr uint32_t kChrHitPart = 0x2FD;      // u8
constexpr uint32_t kChrDieExtraSpeed = 0x40; // act_die.extraspeed (coord), while ACT_DIE

// ==== src/pd_ragdoll.h: unused constant ====
constexpr uint32_t kRenderMatrices = 96 + 0x10;  // renderdata.matrices (already advanced past this model)

// ==== src/pd_ragdoll.h: constant read by LogModelOnce ====
constexpr uint32_t kNodeHeadSpot = 0x17;

// ==== src/pd_ragdoll.h: RotX (used by ProbeBend) ====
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


// ==== src/pd_ragdoll.h: TEMP_RAGDOLL_PROBE ====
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


// ==== src/pd_ragdoll.h: TEMP_RAGDOLL research logs (LogModelOnce, LogActions; LogActions was called first thing in Tick) ====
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


// ==== src/pd_ragdoll.h: SkeletonOf: the slot map log (at its end) ====
  if (REXCVAR_GET(pd_ragdoll_log)) {  // TEMP_RAGDOLL
    std::string map;
    for (int slot = 0; slot < kNumJoints; ++slot) map += " " + std::to_string(sk.id[slot]);
    REXLOG_INFO("[ragdoll] skeleton {:08X}: {} slots{}", modeldef, sk.ok ? "ok" : "NOT ok", map);
  }

// ==== src/pd_ragdoll.h: Capture: log (at its end) ====
  if (REXCVAR_GET(pd_ragdoll_log)) {
    REXLOG_INFO("[ragdoll] capture chr {:08X} at frame {} ({} matrices, root at {:.1f} {:.1f} {:.1f})", b.chr,
                pl::LoadU32(base, pl::kLevelFrames), sk.nummatrices, world[sk.root].m[3][0], world[sk.root].m[3][1],
                world[sk.root].m[3][2]);
  }

// ==== src/pd_ragdoll.h: SetUpPhysics: log (at its end) ====
  if (REXCVAR_GET(pd_ragdoll_log)) {
    const pl::Vec v = b.vel[b.id[kWaist]];
    REXLOG_INFO("[ragdoll] physics chr {:08X}: ground {:.1f} (chr+0xB8 {:.1f}), feet {:.1f}, root {:.1f}, waist speed "
                "{:.2f} {:.2f} {:.2f} (lead-in {} frames)",
                b.chr, b.ground, pl::LoadF32(base, b.chr + pd::chr::kChrGround), feet, b.p[kRoot].y, v.x, v.y, v.z,
                b.lead);
  }

// ==== src/pd_ragdoll.h: OnPose: start (the probe and model log ran for every chr) ====
  const int probe = REXCVAR_GET(pd_ragdoll_probe);
  const bool log = REXCVAR_GET(pd_ragdoll_log);
  auto& bodies = Bodies();
  auto body = bodies.find(chr);
  if (!probe && !log && body == bodies.end()) return;  // the usual case: nothing to do

// ==== src/pd_ragdoll.h: OnPose: after the matrices checks ====

  if (log || probe) {
    const std::vector<Node> nodes = WalkNodes(base, modeldef);
    if (log) LogModelOnce(base, chr, model, modeldef, rendermtx, matrices, nummatrices, nodes);
    if (probe) ProbeBend(base, matrices, nummatrices, nodes, REXCVAR_GET(pd_ragdoll_probe_mtx), float(probe));
  }
  if (body == bodies.end()) return;

// ==== src/pd_ragdoll.h: Tick: start ====
  const bool log = REXCVAR_GET(pd_ragdoll_log);
  if (log) LogActions(base);
  auto& bodies = Bodies();
  const bool on = REXCVAR_GET(pd_ragdoll);
  const bool freeze = REXCVAR_GET(pd_ragdoll_freeze);  // TEMP_RAGDOLL_FREEZE: statues, no physics

// ==== src/pd_ragdoll.h: Tick: end log ====
    if (why) {
      if (log) REXLOG_INFO("[ragdoll] end chr {:08X} at frame {}: {}", chr, frame, why);
      it = bodies.erase(it);
// ==== src/pd_ragdoll.h: Tick: max-bodies log ====
        moving[i]->asleep = true;
        if (log) REXLOG_INFO("[ragdoll] chr {:08X} stopped: more than {} bodies moving", moving[i]->chr, max);

// ==== src/pd_ragdoll.h: Tick: cost timer start (before the physics loop) ====
  const auto t0 = std::chrono::steady_clock::now();
  int awake = 0;

// ==== src/pd_ragdoll.h: Tick: freeze (physics loop) ====
    if (!b.captured || freeze) continue;
// ==== src/pd_ragdoll.h: Tick: awake count (physics loop) ====
    ++awake;

// ==== src/pd_ragdoll.h: Tick: asleep log (end of the physics loop) ====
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

// ==== src/pd_ragdoll.h: Tick: the cost log ====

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

// ==== src/pd_ragdoll.h: Tick: start log ====
    bodies[chr] = b;
    if (log) REXLOG_INFO("[ragdoll] start chr {:08X} ({}{}) at frame {}", chr, i, player ? ", a player" : "", frame);

// ==== src/pd_ragdoll.h: include ====
#include <chrono>

// ==== src/pd_ragdoll.h: include ====
#include <cstdio>

// ==== src/pd_ragdoll.h: include ====
#include <string>

// ==== src/main.cpp: cvars ====
// TEMP_RAGDOLL: research and probe settings for the ragdoll mod (pd_ragdoll.h).
REXCVAR_DEFINE_INT32(pd_ragdoll_probe, 0, "PerfectDark",
                     "TEMP_RAGDOLL_PROBE: bend every character at one joint by this many degrees (0 = off)");
REXCVAR_DEFINE_INT32(pd_ragdoll_probe_mtx, 1, "PerfectDark",
                     "TEMP_RAGDOLL_PROBE: the joint matrix to bend (1 = waist, 0 = neck)");
REXCVAR_DEFINE_BOOL(pd_ragdoll_log, false, "PerfectDark", "TEMP_RAGDOLL: log the body models and deaths");
REXCVAR_DEFINE_BOOL(pd_ragdoll_freeze, false, "PerfectDark",
                    "TEMP_RAGDOLL_FREEZE: a dying body keeps the pose it had when it began to die");

// ==== src/main.cpp: test action kHurt (PdTestPlayerTick switch) ====
    case pl::Action::kHurt: {  // TEMP_RAGDOLL: damage (chr+256) up to just under maxdamage (chr+260)
      const uint32_t chr = pd::chr::Bot(base, r.number);
      if (chr) pl::StoreF32(base, chr + pd::chr::kChrDamage, pl::LoadF32(base, chr + 260) - 0.1f);
      bool moved = false;
      if (chr && r.tag == "here") {  // and stand it where this player stands (open floor)
        const uint32_t me = pl::PropOf(base, player);
        // Facing the way this player looks: "in front of it" (tp near) is then where the
        // player was looking, open floor.
        moved = PdSwapMoveBot(ctx, base, chr, pl::LoadVec(base, me + pl::kPropPos), pl::LoadS16(base, me + pl::kPropRooms),
                              pl::LoadF32(base, player + pl::kTheta));
      }
      REXLOG_INFO("[test] hurt bot{}: chr {:08X}{}", r.number, chr, moved ? ", moved here" : "");
      break;
    }

// ==== src/perfect_dark_app.h: verb hurt (player request verbs) ====
    } else if (c.verb == "hurt") {  // hurt botN [here] (TEMP_RAGDOLL, host): botN dies at the next hit
      request.action = pd::player::Action::kHurt;
      request.number = std::atoi(arg(0).c_str() + (arg(0).rfind("bot", 0) == 0 ? 3 : 0));
      request.tag = arg(1);  // "here": also move it to this player's spot

// ==== src/perfect_dark_app.h: verb giveup (pipe verbs) ====
      } else if (c.verb == "giveup") {  // giveup on|off (TEMP_RAGDOLL): hold the give-up key
        pd::swap::g_giveup_test = arg(0) != "off";
        REXLOG_INFO("[test] giveup {}", pd::swap::g_giveup_test.load() ? "on" : "off");

// ==== src/perfect_dark_app.h: give-up key poll ====
 || pd::swap::g_giveup_test;
// ==== src/pd_swap.h: test flag ====
inline std::atomic<bool> g_giveup_test{false};  // TEMP_RAGDOLL: the test pipe holds the key (verb giveup)

// ==== src/pd_player.h: Action kHurt ====
// kHurt (TEMP_RAGDOLL): leaves simulant `number` one hit from death, so a scripted shot kills it.

// ==== src/pd_player.h: Action kHurt (enum) ====
, kMouse, kHurt };