// Debug code of the simulant behaviours mod (branch simulant-behaviours: src/main.cpp,
// src/pd_sims.h, src/pd_player.h, src/perfect_dark_app.h) and of the room waypoint count
// fix (src/pd_waypoints.h, src/perfect_dark_hooks.cpp). Not built; kept only so the code
// can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Simulants: move the TEMP_SIMS debug code to the debug bank").
//
// What for:
// - `simprobe <botN> <mode> [value]` (test pipe verb, Action::kSimProbe, PdSimsProbe): steer
//   one simulant for the scripted tests (tools/debug-bank/simulant-behaviours-scenarios):
//   hold (idle: a PeaceSim, the brain kept in RUNAWAY), free, strafe <1|-1|0> (forced
//   sidestep), heading <deg> (the forced sidestep's facing), gotome (GOTOPOS to the local
//   player), hurt <h> (health left, 0-1), place <d> (d units in front of the local player,
//   with PdSwapMoveBot), pin <1|0> (thinks but doesn't move: a target for the client),
//   target <p> (bot_set_target), vanish (the local player teleports to 2125 -534 900 once
//   the simulant has fought it for 1 s: the lose-track test), weapons <1|0> (log the
//   weapon score changes), arm <w> (give weapon w with full ammo and hold it).
// - g_sims_trace: the side checks of a forced sidestep (move test sub_82122948, room search
//   sub_82108488, ground sub_820E7CE8); "[sims] TEMP move" per frame while forced.
// - The stuck detector (pd_sims_log on): a simulant in ACT_GOPOS that moved under 25 units
//   in a second is logged each second from 2 s on, with its next and final waypoint pads
//   (chr+76 + 4 * curindex chr+100, chr+72), the gopos end (chr+44); once per episode its
//   route, rooms, the pad the game's waypoint_find_closest_to_pos sub_821EF0F8(pos, rooms)
//   picks, and the 10 nearest waypoints (waypoints at *(0x82643828), 16 B each; pad_unpack
//   sub_821ED720(pad, 0x42, out): pos +0, room +72) with the lookup's two tests: line of
//   sight sub_820E4D00(pos, rooms, padpos, padrooms, 32, 3) and the cylinder move
//   sub_820E4880(..., 48, 1, f1 = f2 = 0). It found the u8 room waypoint count (Spires'
//   atria) and the map generator's two waypoint faults. Scenario: spires-stuck.
// - TEMP_WAYPOINTS: at the end of setup_load_waypoints, the rooms whose true waypoint count
//   differs from the game's u8 (g_Vars r28 +1244 = room count, g_Rooms pointer at
//   r31 - 27104, rooms 140 B, count +9). The hook PdHookWaypointsFinish (0x821F08DC) then
//   took registers = ["r28", "r31"] in perfect_dark_config.toml.
// No toml hooks of their own otherwise.

// ---- main.cpp: trace flags (before SimsSideClear)
bool g_sims_trace = false;  // TEMP_SIMS: log the side checks of a forced sidestep
bool g_sims_trace_weapons = false;  // TEMP_SIMS: log the weapon score changes (simprobe weapons)

// ---- main.cpp SimsSideClear: after the move test sub_82122948
    if (g_sims_trace) REXLOG_INFO("[sims] TEMP side {} move test {}", dir, call.r3.u32);

// ---- main.cpp SimsSideClear: after the room search sub_82108488
  if (g_sims_trace)
    REXLOG_INFO("[sims] TEMP side {} at {:.0f} {:.0f} {:.0f} rooms {} {} {}", dir, test.x, test.y, test.z,
                pl::LoadS16(base, scratch + 16), pl::LoadS16(base, scratch + 18), pl::LoadS16(base, scratch + 20));

// ---- main.cpp SimsSideClear: after the ground search sub_820E7CE8
  if (g_sims_trace)
    REXLOG_INFO("[sims] TEMP side {} room {} ground {:.1f} own {:.1f}", dir, pl::LoadS16(base, scratch + 16), ground,
                pl::LoadF32(base, chr + sims::kChrGround));

// ---- main.cpp PdSimsBotsTick: the stuck detector and the hold / vanish probes (after `uint8_t& action = ...`)
    // TEMP_SIMS stuck detector (pd_sims_log): a simulant on its way somewhere (ACT_GOPOS)
    // that moved under 25 units in a second is logged with where it is going: the gopos
    // end point (chr+44), the final waypoint (chr+72) and the next one (chr+76 +
    // 4 * curindex chr+100); a waypoint starts with its pad number.
    s.stuck_check60 -= dt60;
    if (s.stuck_check60 <= 0.0f) {
      s.stuck_check60 = 60.0f;
      const pl::Vec now = pl::LoadVec(base, ch::PropOfChr(base, chr) + pl::kPropPos);
      const float mx = now.x - s.stuck_from.x, mz = now.z - s.stuck_from.z;
      const bool going = int8_t(base[chr + sims::kChrActionType]) == sims::kActGoPos;
      s.stuck_for60 = (going && mx * mx + mz * mz < 25.0f * 25.0f) ? s.stuck_for60 + 60.0f : 0.0f;
      s.stuck_from = now;
      if (s.stuck_for60 >= 120.0f && rules.log) {
        auto pad_of = [&](uint32_t waypoint) { return ch::Plausible(waypoint) ? int(pl::LoadU32(base, waypoint)) : -1; };
        const uint8_t cur = base[chr + 100];
        const uint32_t next = cur < 6 ? pl::LoadU32(base, chr + 76 + uint32_t(cur) * 4) : 0;
        const pl::Vec end = pl::LoadVec(base, chr + 44);
        REXLOG_INFO("[sims] TEMP stuck sim {} at {:.0f} {:.0f} {:.0f} for {:.0f}s action {} next pad {} (#{}) final pad {} "
                    "end {:.0f} {:.0f} {:.0f}",
                    n, now.x, now.y, now.z, s.stuck_for60 / 60.0f, int(action), pad_of(next), int(cur),
                    pad_of(pl::LoadU32(base, chr + 72)), end.x, end.y, end.z);
        // Once per episode (at 2 s): the route, the simulant's rooms, and the waypoint
        // the game's waypoint_find_closest_to_pos sub_821EF0F8(pos, rooms) picks for it now.
        if (s.stuck_for60 < 180.0f) {
          const uint32_t prop = ch::PropOfChr(base, chr);
          std::string route, rooms;
          for (uint32_t i = 0; i < 6; ++i) route += std::to_string(pad_of(pl::LoadU32(base, chr + 76 + i * 4))) + " ";
          for (uint32_t i = 0; i < 8; ++i) {
            const int16_t r = pl::LoadS16(base, prop + pl::kPropRooms + i * 2);
            if (r < 0) break;
            rooms += std::to_string(r) + " ";
          }
          PPCContext call = SimsCall(ctx, scratch);
          call.r3.u64 = prop + pl::kPropPos;
          call.r4.u64 = prop + pl::kPropRooms;
          sub_821EF0F8(call, base);
          REXLOG_INFO("[sims] TEMP stuck sim {} route {}flags {:02X} rooms {}closest pad {}", n, route,
                      int(base[chr + 101]), rooms, pad_of(call.r3.u32));
          // The 10 nearest waypoints (3D, any room) and the two tests the lookup makes on
          // each: line of sight sub_820E4D00(pos, rooms, padpos, padrooms, 32 = BG,
          // 3 = floors; 0 = blocked) and a cylinder move sub_820E4880(..., 48 = BG |
          // path blockers, 1 = check vertical, f1 = f2 = 0; -1 = error, 0 = blocked).
          // Pads: pad_unpack sub_821ED720(pad, 0x42 = pos | room, out): pos +0, room +72.
          const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
          const uint32_t wps = pl::LoadU32(base, 0x82643828);
          std::vector<std::pair<float, int>> nearest;
          const uint32_t pad = scratch + 0x40;
          for (uint32_t w = wps; ch::Plausible(w) && int32_t(pl::LoadU32(base, w)) >= 0; w += 16) {
            PPCContext up = SimsCall(ctx, scratch);
            up.r3.u64 = pl::LoadU32(base, w);
            up.r4.u64 = 0x42;
            up.r5.u64 = pad;
            sub_821ED720(up, base);
            const pl::Vec q = pl::LoadVec(base, pad);
            const float d = std::sqrt((q.x - at.x) * (q.x - at.x) + (q.y - at.y) * (q.y - at.y) + (q.z - at.z) * (q.z - at.z));
            nearest.push_back({d, int(pl::LoadU32(base, w))});
          }
          std::sort(nearest.begin(), nearest.end());
          for (size_t i = 0; i < nearest.size() && i < 10; ++i) {
            PPCContext up = SimsCall(ctx, scratch);
            up.r3.u64 = uint32_t(nearest[i].second);
            up.r4.u64 = 0x42;
            up.r5.u64 = pad;
            sub_821ED720(up, base);
            const int room = int(int32_t(pl::LoadU32(base, pad + 72)));
            pl::StoreS16(base, scratch + 0x100, int16_t(room));
            pl::StoreS16(base, scratch + 0x102, int16_t(-1));
            PPCContext los = SimsCall(ctx, scratch);
            los.r3.u64 = prop + pl::kPropPos;
            los.r4.u64 = prop + pl::kPropRooms;
            los.r5.u64 = pad;
            los.r6.u64 = scratch + 0x100;
            los.r7.u64 = 32;
            los.r8.u64 = 3;
            sub_820E4D00(los, base);
            PPCContext cyl = SimsCall(ctx, scratch);
            cyl.r3.u64 = prop + pl::kPropPos;
            cyl.r4.u64 = prop + pl::kPropRooms;
            cyl.r5.u64 = pad;
            cyl.r6.u64 = scratch + 0x100;
            cyl.r7.u64 = 48;
            cyl.r8.u64 = 1;
            cyl.f1.f64 = 0.0;
            cyl.f2.f64 = 0.0;
            sub_820E4880(cyl, base);
            const pl::Vec q = pl::LoadVec(base, pad);
            REXLOG_INFO("[sims] TEMP stuck sim {} cand pad {} at {:.0f} {:.0f} {:.0f} dist {:.0f} room {} los {} cyl {}", n,
                        nearest[i].second, q.x, q.y, q.z, nearest[i].first, room, int(los.r3.s32), int(cyl.r3.s32));
          }
        }
      }
    }

    // TEMP_SIMS probe: a held simulant stands idle.
    if (s.held) {
      action = sims::kMaRunAway;
      if (int8_t(base[chr + sims::kChrActionType]) != sims::kActStand) SimsStand(ctx, base, scratch, chr);
      continue;
    }
    // TEMP_SIMS probe: the local player vanishes once this simulant has fought it for 1 s.
    if (s.vanish) {
      const uint32_t me = pl::Player(base, 0);
      const bool fighting_me = action == sims::kMaAttack && pl::LoadU32(base, aibot + sims::kAibotTargetInSight) != 0 &&
                               SimsTargetChr(ctx, base, scratch, chr) == ChrOfProp(base, pl::PropOf(base, me));
      s.vanish_seen60 = fighting_me ? s.vanish_seen60 + dt60 : 0.0f;
      if (s.vanish_seen60 > 60.0f) {
        s.vanish = false;
        const pl::Vec was = pl::LoadVec(base, pl::PropOf(base, me) + pl::kPropPos);
        TestTeleport(ctx, base, me, s.vanish_to, 0.0f, -1);
        REXLOG_INFO("[sims] TEMP vanish: the host left {:.0f} {:.0f} {:.0f} for {:.0f} {:.0f} {:.0f}", was.x, was.y, was.z,
                    s.vanish_to.x, s.vanish_to.y, s.vanish_to.z);
      }
    }

// ---- main.cpp PdSimsMove: pin, forced sidestep (after dt60)
  if (s.pinned) {  // TEMP_SIMS probe: stays where it is (a target the client can hit)
    pl::StoreF32(base, aibot + sims::kAibotSpeedForwards, 0.0f);
    pl::StoreF32(base, aibot + sims::kAibotSpeedSideways, 0.0f);
    return;
  }
  const bool forced = s.forced_dir != 0;  // TEMP_SIMS probe
  g_sims_trace = forced;

// ---- main.cpp PdSimsMove: `want` with `forced ||`
      (forced || (rules.sidestep && sims::Difficulty(base, aibot) >= rules.sidestep_min_difficulty &&
                  (action == sims::kMaAttack || action == sims::kMaFollow || action == sims::kMaDefend) &&
                  int8_t(base[aibot + sims::kAibotDistMode]) == sims::kDistOk &&
                  int8_t(base[chr + sims::kChrActionType]) == sims::kActStand &&
                  pl::LoadS16(base, chr + sims::kChrTarget) >= 0 &&
                  pl::LoadU32(base, aibot + sims::kAibotTargetInSight) != 0));

// ---- main.cpp PdSimsMove: forced log
  if (forced)
    REXLOG_INFO("[sims] TEMP move: frame {} dt {:.2f} rest {:.0f} stepping {} dir {}", pl::LoadU32(base, pl::kLevelFrames),
                dt60, s.rest60, s.stepping ? 1 : 0, int(s.dir));

// ---- main.cpp PdSimsMove: forced side
  if (forced) s.dir = int8_t(s.forced_dir);

// ---- main.cpp PdSimsMove: forced heading
  const float theta =
      (forced && s.has_heading) ? s.heading : pl::LoadF32(base, aibot + sims::kAibotLookAngle);  // TEMP_SIMS heading

// ---- main.cpp PdSimsScoreWeapon: the score change (end)
  if (factor != 1.0f && sims::g_rules.log && g_sims_trace_weapons)
    REXLOG_INFO("[sims] TEMP weapon {} at {:.0f}: score {} -> {}", weapon, distance, was, int32_t(*score));

// ---- main.cpp: PdSimsProbe, the `simprobe` test command (before PdSlowGunClock)
// TEMP_SIMS: the `simprobe` test command (pd_player.h kSimProbe), on the game thread.
//   simprobe <bot> hold      the simulant stands idle (its brain kept busy with nothing)
//   simprobe <bot> free      back to normal
//   simprobe <bot> strafe <d> forced sidestep: d = 1 right, -1 left, 0 off
//   simprobe <bot> gotome    run to the local player's position (the GOTOPOS task)
//   simprobe <bot> hurt <h>  set its health left to h (0-1, of its maxdamage)
//   simprobe <bot> place <d>  move it d units in front of the local player, facing them
//   simprobe <bot> pin <1|0>  it thinks as usual but does not move
//   simprobe <bot> target <p> its target becomes player p (bot_set_target)
//   simprobe <bot> vanish     the local player teleports far away once it fought it 1 s
//   simprobe <bot> weapons <1|0> log the weapon score changes (all simulants)
//   simprobe <bot> arm <w>    give it weapon w with full ammo and make it hold it
//   simprobe <bot> heading <deg> the forced sidestep's facing (side +1 = (cos, 0, -sin)); < 0 off
namespace {  // (where the swap mine's helpers live, further down)
bool PdSwapMoveBot(PPCContext& ctx, uint8_t* base, uint32_t chr, const pd::player::Vec& pos, int16_t room, float theta);
}

void PdSimsProbe(PPCContext& ctx, uint8_t* base, int bot, const std::string& mode, float a) {
  namespace sims = pd::sims;
  namespace ch = pd::chr;
  namespace pl = pd::player;
  const uint32_t chr = ch::Bot(base, bot);
  if (!ch::AibotOf(base, chr)) {
    REXLOG_INFO("[test] simprobe: no simulant {}", bot);
    return;
  }
  sims::Sim& s = sims::StateOf(bot, chr);
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  const uint32_t config = pl::LoadU32(base, ch::AibotOf(base, chr) + sims::kAibotConfig);
  if (mode == "hold") {
    s.held = true;
    if (s.orig_type < 0) s.orig_type = base[config + sims::kConfigType];
    base[config + sims::kConfigType] = sims::kTypePeace;  // no target: it does not shoot
    SimsDropTarget(ctx, base, scratch, chr);
  } else if (mode == "free") {
    s.held = false;
    s.forced_dir = 0;
    if (s.orig_type >= 0) base[config + sims::kConfigType] = uint8_t(s.orig_type);
    s.orig_type = -1;
    base[chr + sims::kChrMyAction] = sims::kMaMainLoop;
  } else if (mode == "target") {  // a = a player number (on the host, 1 = the first client)
    const uint32_t prop = pl::PropOf(base, pl::Player(base, int(a)));
    if (prop) {
      PPCContext call = SimsCall(ctx, scratch);
      call.r3.u64 = chr;
      call.r4.u64 = uint64_t(int64_t(sims::PropNumber(base, prop)));
      sub_820C3FD0(call, base);  // bot_set_target
    }
  } else if (mode == "heading") {  // a = degrees, < 0 = off
    s.has_heading = a >= 0.0f;
    s.heading = a * 3.14159265f / 180.0f;
  } else if (mode == "arm") {  // a = the weapon (once: its own inventory code takes over)
    // As the custom weapons' old `botgive` (tools/debug-bank/custom-weapons-behaviour.cpp):
    // botinv_give_single_weapon sub_820CB078(chr, weapon), both functions' ammo full
    // (botact_get_ammo_type_by_function sub_820CC910 -> aibot ammoheld[type]), then
    // botinv_switch_to_weapon sub_820CBC58(chr, weapon, 0).
    const uint32_t aibot = ch::AibotOf(base, chr);
    PPCContext call = SimsCall(ctx, scratch);
    call.r3.u64 = chr;
    call.r4.u64 = uint32_t(a);
    sub_820CB078(call, base);
    const uint32_t ammoheld = pl::LoadU32(base, aibot + ch::kAibotAmmoHeld);
    for (int function = 0; function < 2 && ammoheld; ++function) {
      call = SimsCall(ctx, scratch);
      call.r3.u64 = uint32_t(a);
      call.r4.u64 = uint32_t(function);
      sub_820CC910(call, base);
      const int32_t type = call.r3.s32;
      if (type > 0 && type < 33) pl::StoreU32(base, ammoheld + uint32_t(type) * 4, 999);
    }
    call = SimsCall(ctx, scratch);
    call.r3.u64 = chr;
    call.r4.u64 = uint32_t(a);
    call.r5.u64 = 0;
    sub_820CBC58(call, base);
  } else if (mode == "vanish") {  // to a fixed far spot (Felicity's east side, room 30)
    s.vanish = true;
    s.vanish_seen60 = 0.0f;
    s.vanish_to = {2125.0f, -534.0f, 900.0f};
  } else if (mode == "weapons") {  // a = 1: log the weapon score changes
    g_sims_trace_weapons = a > 0.5f;
  } else if (mode == "pin") {
    s.pinned = a > 0.5f;
  } else if (mode == "strafe") {
    s.forced_dir = a > 0.5f ? 1 : (a < -0.5f ? -1 : 0);
  } else if (mode == "gotome") {
    s.held = false;  // (still a PeaceSim if it was held: it only runs)
    const uint32_t me = pl::PropOf(base, pl::Player(base, 0));
    if (!me) return;
    const pl::Vec to = pl::LoadVec(base, me + pl::kPropPos);
    int16_t rooms[8];
    for (int i = 0; i < 8; ++i) rooms[i] = i < 7 ? pl::LoadS16(base, me + pl::kPropRooms + uint32_t(i) * 2) : int16_t(-1);
    for (int i = 0; i < 8; ++i) {
      if (rooms[i] < 0) {
        for (int j = i; j < 8; ++j) rooms[j] = -1;
        break;
      }
    }
    const uint32_t aibot = ch::AibotOf(base, chr);
    pl::StoreVec(base, aibot + sims::kAibotGotoPos, to);
    for (int i = 0; i < 8; ++i) pl::StoreS16(base, aibot + sims::kAibotGotoRooms + uint32_t(i) * 2, rooms[i]);
    SimsRunTo(ctx, base, scratch, chr, to, rooms);
    base[chr + sims::kChrMyAction] = sims::kMaGotoPos;
  } else if (mode == "hurt") {
    const float max = pl::LoadF32(base, chr + sims::kChrMaxDamage);
    pl::StoreF32(base, chr + sims::kChrDamage, max * (1.0f - std::clamp(a, 0.0f, 1.0f)));
  } else if (mode == "place") {
    // In front of the local player (the scenario puts them somewhere open), facing them:
    // a known spot for the strafe probe, away from doorways.
    const uint32_t player = pl::Player(base, 0);
    const uint32_t me = pl::PropOf(base, player);
    if (!me) return;
    const float facing = pl::LoadF32(base, player + pl::kTheta);  // degrees
    const double rad = double(facing) * 3.14159265358979323846 / 180.0;
    const pl::Vec at = pl::LoadVec(base, me + pl::kPropPos);
    const pl::Vec to = {at.x + float(-std::sin(rad)) * a, at.y, at.z + float(std::cos(rad)) * a};
    const bool moved = PdSwapMoveBot(ctx, base, chr, to, pl::LoadS16(base, me + pl::kPropRooms), std::fmod(facing + 180.0f, 360.0f));
    REXLOG_INFO("[test] simprobe place: {}", moved ? "moved" : "NOT MOVED");
  }
  REXLOG_INFO("[test] simprobe {} {} {:.1f}: {}", bot, mode, a, sims::Describe(base, bot));
}


// ---- main.cpp: the test request dispatch
    case pl::Action::kSimProbe:  // TEMP_SIMS
      PdSimsProbe(ctx, base, r.number - pl::kBotTarget, r.tag, r.a);
      break;

// ---- pd_sims.h struct Sim: the probe fields (at the end)

  // TEMP_SIMS probes.
  int forced_dir = 0;        // simprobe strafe: forced sidestep (0 = off)
  bool pinned = false;       // simprobe pin: its brain runs, but it does not move
  bool vanish = false;       // simprobe vanish: the local player teleports away once this
  pl::Vec vanish_to;         //   simulant has fought it (ATTACK, in sight) for a second
  float vanish_seen60 = 0.0f;
  pl::Vec stuck_from;        // TEMP_SIMS stuck detector: where it was at the last check
  float stuck_check60 = 0.0f;
  float stuck_for60 = 0.0f;  // how long it has been on its way without moving
  bool has_heading = false;  // simprobe heading: the forced sidestep's facing (radians)
  float heading = 0.0f;
  bool held = false;         // simprobe hold: the brain is kept idle
  int orig_type = -1;        // simprobe hold: its personality before (held = PeaceSim, no target)

// ---- pd_player.h: Action::kSimProbe
// kSims: log every simulant's behaviour state (pd_sims.h); kSimProbe (TEMP_SIMS): steer one.
enum class Action { kNone, kGive, kEquip, kLook, kFace, kTeleport, kTeleportNear, kPos, kBots, kSims, kSimProbe };

// ---- perfect_dark_app.h: the test pipe's `simprobe` verb (after `sims`)
    } else if (c.verb == "simprobe") {  // TEMP_SIMS: simprobe <botN> <hold|free|strafe|gotome|hurt> [value]
      request.action = pd::player::Action::kSimProbe;
      set_player(arg(0));
      request.tag = arg(1);
      request.a = num(2);

// ---- perfect_dark_hooks.cpp PdHookWaypointsFinish: the rooms whose count was wrong (after Finish())
  // TEMP_WAYPOINTS: the rooms whose count the game's u8 got wrong.
  const uint8_t* base = HookBase();
  auto load32 = [&](uint32_t a) {
    uint32_t v;
    std::memcpy(&v, base + a, 4);
    return __builtin_bswap32(v);
  };
  const int rooms = int(load32(r28.u32 + 1244));
  const uint32_t g_rooms = load32(r31.u32 - 27104);
  for (int room = 0; room < rooms && room < pd::waypoints::kMaxRooms; ++room) {
    const uint32_t game = base[g_rooms + uint32_t(room) * 140 + 9];
    const uint32_t ours = pd::waypoints::RoomCount(room, game);
    if (pd::waypoints::State().per_room[room] != game)
      REXLOG_INFO("[waypoints] TEMP room {}: {} waypoints, the game's u8 says {} (lookup uses {})", room,
                  pd::waypoints::State().per_room[room], game, ours);
  }

// ---- main.cpp PdSimsMove: the other side's check (a forced sidestep never turned)
      if (!forced && SimsSideClear(ctx, base, scratch, chr, theta, -s.dir, 30.0f)) {
