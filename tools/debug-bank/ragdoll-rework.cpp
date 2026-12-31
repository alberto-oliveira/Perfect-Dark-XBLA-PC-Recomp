// Debug code of the ragdoll rework (branch ragdoll-rework, docs/plans/ragdoll-rework.md). Kept so that it
// can be recovered; not built.
//
// Two parts:
//   1. The pose probe.
//   2. The logs (`pd_ragdoll_log true`), and the test verb `hurt botN [here]`: last in place in dfd2eb2,
//      removed in the commit after it. No hooks or toml entries of its own: the lines sat in the ragdoll's own
//      functions, and the verb in the test script's. As a diff that puts them back.
// ragdoll-rework-scenarios/ has the scenarios and the scripts that need part 2: `ragdoll-looks` (staged deaths
// filmed from the side; looks.py puts the pictures on a sheet) and `ragdoll-auto` (autopilots and simulants
// fight; film.py follows the logs and takes pictures of the bodies). To use them, put the scenarios back in
// tools/test-scripts/ and the scripts in tools/ragdoll-lab/.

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

// ---- The logs and the test verb `hurt` ------------------------------------------------------------
// diff --git b/src/main.cpp a/src/main.cpp
// index a151b62..64edbac 100644
// --- b/src/main.cpp
// +++ a/src/main.cpp
// @@ -919,6 +919,7 @@ REXCVAR_DEFINE_INT32(pd_ragdoll_gravity, 100, "PerfectDark", "Ragdolls: gravity
//  REXCVAR_DEFINE_INT32(pd_ragdoll_max, 8, "PerfectDark", "Ragdolls: how many bodies can move at once");
//  REXCVAR_DEFINE_INT32(pd_ragdoll_hit, 100, "PerfectDark",
//                       "Ragdolls: how hard the hit that kills pushes the body, in %");
// +REXCVAR_DEFINE_BOOL(pd_ragdoll_log, false, "PerfectDark", "TEMP_RAGDOLL: log every death and the cost");
//
//  REXCVAR_DEFINE_INT32(pd_aim_sensitivity, 100, "PerfectDark",
//                       "Mouse turn speed while aiming (Aim button held), in percent of Mouse Sensitivity "
// @@ -5330,6 +5331,25 @@ bool PdSwapMoveBot(PPCContext& ctx, uint8_t* base, uint32_t chr, const pd::playe
//    return call.r3.u32 != 0;
//  }
//
// +// TEMP_RAGDOLL: the simulant that the test verb `hurt botN here` holds on its spot until it dies.
// +struct HeldBot {
// +  uint32_t chr = 0;
// +  pd::player::Vec at;
// +  int16_t room = 0;
// +  float theta = 0;
// +  int frames = 0;  // at most
// +};
// +HeldBot g_held_bot;
// +void PdRagdollHoldTick(PPCContext& ctx, uint8_t* base) {
// +  HeldBot& h = g_held_bot;
// +  if (!h.chr || --h.frames < 0 || !pd::chr::IsLiveChr(base, h.chr) || pd::chr::IsDown(base, h.chr)) {
// +    h.chr = 0;
// +    return;
// +  }
// +  const pd::player::Vec now = pd::player::LoadVec(base, pd::chr::PropOfChr(base, h.chr) + pd::player::kPropPos);
// +  if (std::hypot(now.x - h.at.x, now.z - h.at.z) > 12.0f) PdSwapMoveBot(ctx, base, h.chr, h.at, h.room, h.theta);
// +}
// +
//  // The host, each frame: a simulant that dropped out of the level as it was moved goes back
//  // (pd_swap.h, "A simulant moved out of the level").
//  void PdSwapFallenTick(PPCContext& ctx, uint8_t* base) {
// @@ -5655,6 +5675,7 @@ void PdSwapPlayerTick(PPCContext& ctx, uint8_t* base) {
//    PdSwapTrimMines(ctx, base, 0);
//    if (host) {
//      for (int n = 8; n < 16; ++n) PdSwapTrimMines(ctx, base, n);
// +    PdRagdollHoldTick(ctx, base);  // TEMP_RAGDOLL
//      PdSwapFallenTick(ctx, base);
//      PdSwapBotsTick(ctx, base);
//    }
// @@ -20992,6 +21013,19 @@ void PdTestPlayerTick(PPCContext& ctx, uint8_t* base) {
//        TestSetLook(base, player, r.a, r.b);
//        REXLOG_INFO("[test] look {:.1f} {:.1f}", r.a, r.b);
//        break;
// +    case pl::Action::kHurt: {  // TEMP_RAGDOLL: damage (chr+256) up to just under maxdamage (chr+260)
// +      const uint32_t chr = pd::chr::Bot(base, r.number);
// +      if (chr) pl::StoreF32(base, chr + pd::chr::kChrDamage, pl::LoadF32(base, chr + 260) - 0.1f);
// +      bool moved = false;
// +      if (chr && r.tag == "here") {  // and stand it where this player stands, facing the way this player looks
// +        const uint32_t me = pl::PropOf(base, player);
// +        g_held_bot = {chr, pl::LoadVec(base, me + pl::kPropPos), pl::LoadS16(base, me + pl::kPropRooms),
// +                      pl::LoadF32(base, player + pl::kTheta), 1200};
// +        moved = PdSwapMoveBot(ctx, base, chr, g_held_bot.at, g_held_bot.room, g_held_bot.theta);
// +      }
// +      REXLOG_INFO("[test] hurt bot{}: chr {:08X}{}", r.number, chr, moved ? ", moved here" : "");
// +      break;
// +    }
//      case pl::Action::kMouse: {
//        // The same call the mouse driver makes once per input poll (on this thread too), so
//        // the movement takes the real path: sensitivity, aim factor, and in a network
// diff --git b/src/pd_player.h a/src/pd_player.h
// index f0b80c9..c3057b9 100644
// --- b/src/pd_player.h
// +++ a/src/pd_player.h
// @@ -179,10 +179,11 @@ inline int PlayerByName(const uint8_t* base, const std::string& name) {
//  // kBots: log every simulant (pd_chr.h). face/tp near also take a simulant, written
//  // bot0..bot7: its number is then kBotTarget + n.
//  // kSims: log every simulant's behaviour state (pd_sims.h).
// +// kHurt (TEMP_RAGDOLL): leaves simulant `number` one hit from death, so a scripted shot kills it.
//  // kMouse: move the mouse by (a, b) counts, as the mouse driver reports it (aim sensitivity tests).
//  // kCrates: log the ammo crates. kAmmo: `a` spare rounds of ammo type `number`.
//  // kTeam: fighter `number` is in team `a` (0-7) and it is a team game; `a` below 0: no team game any more.
// -enum class Action { kNone, kGive, kEquip, kLook, kFace, kTeleport, kTeleportNear, kPos, kBots, kSims, kMouse,
// +enum class Action { kNone, kGive, kEquip, kLook, kFace, kTeleport, kTeleportNear, kPos, kBots, kSims, kMouse, kHurt,
//                      kCrates, kAmmo, kTeam };
//  constexpr int kBotTarget = 100;
//
// diff --git b/src/pd_ragdoll.h a/src/pd_ragdoll.h
// index a309116..6cdb56e 100644
// --- b/src/pd_ragdoll.h
// +++ a/src/pd_ragdoll.h
// @@ -29,8 +29,10 @@
//  #pragma once
//
//  #include <algorithm>
// +#include <chrono>  // TEMP_RAGDOLL
//  #include <cmath>
//  #include <cstdint>
// +#include <string>
//  #include <unordered_map>
//  #include <vector>
//
// @@ -47,6 +49,7 @@ REXCVAR_DECLARE(bool, pd_ragdoll);               // ragdolls on dying characters
//  REXCVAR_DECLARE(int32_t, pd_ragdoll_gravity);    // % of the game's gravity
//  REXCVAR_DECLARE(int32_t, pd_ragdoll_max);        // bodies moving at once
//  REXCVAR_DECLARE(int32_t, pd_ragdoll_hit);        // % of the push of the hit that killed
// +REXCVAR_DECLARE(bool, pd_ragdoll_log);           // TEMP_RAGDOLL: a log line for each death
//
//  namespace pd::ragdoll {
//
// @@ -343,6 +346,7 @@ struct Ragdoll {
//    int16_t rooms[8];                  // the rooms the body is in, -1 ended (for the collision queries)
//    float rooms_time = -1000;
//    float bed = 0;                     // the height of the floor it fell asleep on
// +  float drawn = 0;                   // TEMP_RAGDOLL: when it was last drawn
//    uint32_t looked = 0;               // when that floor was last looked at (level frame)
//  };
//
// @@ -473,6 +477,12 @@ inline void PushBody(const uint8_t* base, Ragdoll& r) {
//      }
//      Hit(b, part, hit.speed * strength);
//    }
// +  if (REXCVAR_GET(pd_ragdoll_log)) {  // TEMP_RAGDOLL
// +    const V3 v = b.part[kChest].v, at = b.part[kPelvis].x;
// +    REXLOG_INFO("[ragdoll] start chr {:08X}{} {:.0f} ticks after the death at {:.0f} {:.0f} {:.0f}: {} {:.0f} ticks before, part {} speed {:.1f} {:.1f} {:.1f}, "
// +                "chest speed {:.1f} {:.1f} {:.1f}", r.chr, r.player ? " (player)" : "", Clock() - r.died, at.x, at.y, at.z,
// +                blown ? "blast" : was_hit ? "hit" : "no hit", r.died - hit.time, hit.part, hit.speed.x, hit.speed.y, hit.speed.z, v.x, v.y, v.z);
// +  }
//  }
//
//  // ---- Collision ------------------------------------------------------------------------------------------
// @@ -673,6 +683,46 @@ inline void RebuildJoints(Ragdoll& r) {
//    }
//  }
//
// +// ---- TEMP_RAGDOLL: logs ------------------------------------------------------------------------------------
// +inline void LogRest(const Ragdoll& r) {
// +  if (!REXCVAR_GET(pd_ragdoll_log)) return;
// +  const Body& b = r.body;
// +  float deepest = 0, highest = -1e9f, gap = 0;
// +  int walls = 0;
// +  std::string held;  // what holds it up: ball, kind, height above the pelvis's floor
// +  for (const Ball& ball : b.balls) {
// +    const V3 at = PointAt(b.part[ball.part], ball.at);
// +    if (ball.floor.on) deepest = std::max(deepest, ball.floor.at + ball.radius - Dot(ball.floor.normal, at));
// +    if (ball.floor.on) highest = std::max(highest, Dot(ball.floor.normal, at) - ball.floor.at);
// +    walls += ball.wall.on + ball.wall2.on;
// +    const auto holds = [&](const char* kind, const Plane& p) {
// +      if (p.on && p.normal.y > 0.2f && Dot(p.normal, at) - p.at < ball.radius + 1.0f)
// +        held += fmt::format(" {}{}:{:.0f}({:.1f})", kind, &ball - b.balls.data(), at.y, p.normal.y);
// +    };
// +    holds("f", ball.floor), holds("w", ball.wall), holds("v", ball.wall2);
// +    if (ball.edge.on) held += fmt::format(" e{}:{:.0f}", &ball - b.balls.data(), ball.edge.at.y);
// +  }
// +  for (int i = 1; i < kNumParts; ++i) gap = std::max(gap, Length(PointAt(b.part[kParent[i]], b.joint_at[i]) - JointOf(b.part[i])));
// +  const V3 at = b.part[kPelvis].x;
// +  REXLOG_INFO("[ragdoll] rest chr {:08X} after {:.0f} ticks at {:.0f} {:.0f} {:.0f}: deepest {:.1f} highest {:.0f} walls {} joint gap {:.1f}, "
// +              "pelvis up {:.2f} front {:.2f}, bed {:.0f}, others {}, held by{}", r.chr, b.age, at.x, at.y, at.z, deepest, highest, walls, gap,
// +              Rotate(b.part[kPelvis].q, {0, 1, 0}).y, Rotate(b.part[kPelvis].q, {0, 0, 1}).y, r.bed, b.others.size(), held);
// +}
// +inline void LogCost(double us, int awake, int queries) {
// +  static double total = 0, most = 0;
// +  static int frames = 0, asked = 0, bodies = 0;
// +  if (!REXCVAR_GET(pd_ragdoll_log) || awake == 0) return;
// +  total += us;
// +  most = std::max(most, us);
// +  asked += queries;
// +  bodies = std::max(bodies, awake);
// +  if (++frames < 200) return;
// +  REXLOG_INFO("[ragdoll] cost: {:.0f} us a frame, {:.0f} at most, {:.1f} queries, up to {} bodies awake", total / frames, most,
// +              double(asked) / frames, bodies);
// +  total = most = 0;
// +  frames = asked = bodies = 0;
// +}
// +
//  // Two bodies whose hips are further apart than this can't touch.
//  constexpr float kBodyReach = 230.0f;
//
// @@ -721,6 +771,7 @@ inline void OnPose(uint8_t* base, uint32_t r1, uint32_t model, uint32_t chr) {
//      StartBody(base, *r, sk, world);
//      return;  // this frame still shows the animation's pose, which is where the body starts
//    }
// +  r->drawn = Clock();  // TEMP_RAGDOLL
//    for (int m = 0; m < sk.nummatrices; ++m) {
//      const Mtx world = Mul(r->local[m], r->joint[sk.part_of[m]]);
//      StoreMtx(base, matrices + uint32_t(m) * 64, Mul(world, render));
// @@ -857,6 +908,7 @@ inline void Tick(PPCContext& ctx, uint8_t* base) {
//    if (awake.size() > most) awake.resize(most);
//
//    GameWorld world(ctx, base);
// +  const auto t0 = std::chrono::steady_clock::now();  // TEMP_RAGDOLL
//    const float gravity = float(REXCVAR_GET(pd_ragdoll_gravity)) / 100.0f;
//    for (Ragdoll* r : awake) {
//      if (Clock() - r->rooms_time >= kRoomsEvery && world.Spare() > 0) {
// @@ -864,7 +916,8 @@ inline void Tick(PPCContext& ctx, uint8_t* base) {
//        r->rooms_time = Clock();
//      }
//      world.rooms = r->rooms;
// -    world.doors = r->body.age < 60.0f;  // while it falls; a door that closes on a lying body goes through it instead of bending it
// +    const float age = r->body.age;
// +    world.doors = age < 60.0f;  // while it falls; a door that closes on a lying body goes through it instead of bending it
//      // The other bodies next to it, as they lie at the start of this frame.
//      static thread_local std::vector<Obstacle> obstacles;
//      obstacles.clear();
// @@ -880,12 +933,20 @@ inline void Tick(PPCContext& ctx, uint8_t* base) {
//        r->moving = false;
//        continue;
//      }
// +    if (REXCVAR_GET(pd_ragdoll_log) && age < 100 && r->body.age >= 100) {  // TEMP_RAGDOLL: tools/ragdoll-lab/film.py films it now
// +      const V3 at = MiddleOf(*r);
// +      const pl::Vec prop = pl::LoadVec(base, pd::chr::PropOfChr(base, r->chr) + pl::kPropPos);
// +      REXLOG_INFO("[ragdoll] lies chr {:08X} at {:.0f} {:.0f} {:.0f}, drawn {:.0f} ticks ago, {:.0f} from its prop, rooms {} {} {}", r->chr, at.x,
// +                  at.y, at.z, Clock() - r->drawn, Length(at - V3{prop.x, prop.y, prop.z}), r->rooms[0], r->rooms[1], r->rooms[2]);
// +    }
//      if (r->body.asleep) {
//        world.FindRooms(r->body.part[kPelvis].x, r->rooms);
//        if (!world.Floor(r->body.part[kPelvis].x, &r->bed)) r->bed = kNoBed;
// +      LogRest(*r);  // TEMP_RAGDOLL
//      }
//      if (ticks > 0) RebuildJoints(*r);
//    }
// +  LogCost(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count(), int(awake.size()), world.queries);  // TEMP_RAGDOLL
//
//    // A sleeping body wakes up when the floor under it moves (a lift).
//    for (auto& [chr, r] : ragdolls) {
// diff --git b/src/perfect_dark_app.h a/src/perfect_dark_app.h
// index bad7b2c..6e92b05 100644
// --- b/src/perfect_dark_app.h
// +++ a/src/perfect_dark_app.h
// @@ -6688,6 +6688,10 @@ class PerfectDarkApp : public rex::ReXApp {
//        request.action = pd::player::Action::kLook;
//        request.a = num(0);
//        request.b = num(1);
// +    } else if (c.verb == "hurt") {  // hurt botN [here] (TEMP_RAGDOLL, host): botN dies at the next hit
// +      request.action = pd::player::Action::kHurt;
// +      request.number = std::atoi(arg(0).c_str() + (arg(0).rfind("bot", 0) == 0 ? 3 : 0));
// +      request.tag = arg(1);  // "here": also move it to this player's spot
//      } else if (c.verb == "mouse") {  // mouse <dx> <dy>: mouse movement in counts (right, down)
//        request.action = pd::player::Action::kMouse;
//        request.a = num(0);
