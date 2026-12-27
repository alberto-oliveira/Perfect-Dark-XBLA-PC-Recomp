// Debug code of the Hydra, the chaining laser (branch hydra, src/main.cpp). Not built; kept only so the code can
// be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 37c2224. The development scenarios that
// used it are in hydra-scenarios/ (hydra-handson stays in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_hydra_log: the charge, each hop and why it was chosen, marks, strikes and damage, on every PC. The
//   scenarios are read from these lines. Also the Callisto's joints and the orb during a reload, and how full
//   the frame's drawing buffers are (0x8262BF94, 0x8262BFA0).
// - pd_temp_hydra_level: every shot of this PC's player has this step of the charge.
// - pd_temp_hydra_hold: beams and marks stay, for pictures and to measure the cost.
// No hooks or toml entries were only for this code. The "[hydra] ... rules" lines are still in the game.

// ---- the Hydra's settings, src/main.cpp ----
// TEMP_HYDRA: debug code, to tools/debug-bank/hydra.cpp at the cleanup.
REXCVAR_DEFINE_BOOL(pd_temp_hydra_log, false, "PerfectDark", "TEMP_HYDRA: log every charge, hit, hop, mark and strike");
REXCVAR_DEFINE_INT32(pd_temp_hydra_level, -1, "PerfectDark", "TEMP_HYDRA: every shot of this PC's player has this step (-1 = off)");
REXCVAR_DEFINE_BOOL(pd_temp_hydra_hold, false, "PerfectDark", "TEMP_HYDRA: beams and marks stay, for pictures");

// ---- top of the namespace after them ----
bool HydraLog() { return REXCVAR_GET(pd_temp_hydra_log); }  // TEMP_HYDRA

// ---- PdHydraTrigger, before its return ----
  if (fires && REXCVAR_GET(pd_temp_hydra_level) >= 0) hy::g_fired_step = REXCVAR_GET(pd_temp_hydra_level);  // TEMP_HYDRA

// ---- PdHydraShot, at its end ----
  if (HydraLog()) REXLOG_INFO("[hydra] fired function {} at step {}: cells {} -> {}", m.function, m.value, loaded, left);

// ---- PdHydraChains, no next target ----
      if (HydraLog()) REXLOG_INFO("[hydra] {}'s chain on {} finds nobody: {} hops lost", c.owner, c.on, c.left);

// ---- PdHydraChains, before a hop is sent ----
    if (HydraLog()) {
      REXLOG_INFO("[hydra] {}'s chain, hop {}: {} -> {} ({}), {:.0f} units, {} left", c.owner, c.done, c.on, next.who,
                  c.hit.count(next.who) ? "again" : "new", next.away, c.left - 1);
    }

// ---- PdHydraMarks ----
    if (!REXCVAR_GET(pd_temp_hydra_hold)) k.age60 += dt60;  // TEMP_HYDRA: a held mark doesn't age

// ---- PdHydraMarks, a mark ends ----
      if (HydraLog()) REXLOG_INFO("[hydra] the mark on {} ends: {}", who, !alive ? "dead" : k.left <= 0 ? "used up" : "time or its shooter left");

// ---- PdHydraHurt (its last parameter was `const char* what`: hit, hop or strike) ----
  if (PdRiposteStops(base, PdGeminiNumber(base, by), n, at, damage)) {
    if (HydraLog()) REXLOG_INFO("[hydra] {} of {} on {}: {:.2f} stopped by a barrier", what, by, who, damage);
    return false;
  }
  const float before = PdGeminiReadLife(base, who).value;

// ---- PdHydraHurt, before its last return ----
  if (HydraLog()) {
    const pd::gemini::Life after = PdGeminiReadLife(base, who);
    REXLOG_INFO("[hydra] {} of {} on {}: {:.2f}, life {:.2f} -> {:.2f}{}", what, by, who, damage, before, after.value, after.alive ? "" : " DEAD");
  }

// ---- PdHydraHandle, kHit ----
      if (!hy::CanMark(m.who, m.owner)) {
        if (HydraLog()) REXLOG_INFO("[hydra] {} bears {}'s mark: {}'s doesn't take", m.who, hy::g_marks[m.who].owner, m.owner);
        return;
      }

// ---- PdHydraHandle, kMarked ----
      if (HydraLog()) REXLOG_INFO("[hydra] {} bears {}'s mark: {} chains", m.who, m.owner, m.value);

// ---- PdHydraHandle, kStrike ----
        mark->second.left = REXCVAR_GET(pd_temp_hydra_hold) ? mark->second.left : m.value;  // TEMP_HYDRA: a held mark isn't used up

// ---- PdHydraHandle, kStrike ----
      if (HydraLog()) REXLOG_INFO("[hydra] {}'s mark on {} strikes {}: {} chains left", m.owner, m.other, m.who, m.value);

// ---- PdHydraHandle, kStrike, the bearer ----
        if (HydraLog()) REXLOG_INFO("[hydra] strike of {} on its bearer {}: {:.2f}, life {:.2f}", m.owner, m.other, bearer, PdGeminiReadLife(base, m.other).value);

// ---- PdHydraTick, the charge changed ----
    if (HydraLog()) REXLOG_INFO("[hydra] charge {} -> {}", told, charge);

// ---- PdHydraTick ----
  if (!REXCVAR_GET(pd_temp_hydra_hold)) {  // TEMP_HYDRA: held beams don't age
    for (hy::Beam& b : hy::g_beams) b.age60 += dt60;
  }

// ---- HydraNoteGun, at its end ----
  // TEMP_HYDRA: how the joints of the shell and the belly move in a reload, against the body's: where each is (in the
  // gun's mesh coordinates) and its axes.
  if (HydraLog() && int32_t(pl::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload) {
    const rico::Vec origin = RicoLoadVec(base, matrices + hy::kBodyJoint * 64 + 48);
    std::string text;
    for (uint32_t joint = 35; joint <= 42; ++joint) {
      text += fmt::format(" | {}:", joint);
      for (uint32_t r = 0; r < 4; ++r) {
        rico::Vec v = RicoLoadVec(base, matrices + joint * 64 + r * 16);
        if (r == 3) v = v - origin;
        for (uint32_t k = 0; k < 3; ++k) {
          const rico::Vec axis = RicoLoadVec(base, matrices + hy::kBodyJoint * 64 + k * 16);
          text += fmt::format(" {:.2f}", rico::Dot(v, axis) / rico::Dot(axis, axis) / (r == 3 ? 10.0f : 1.0f));
        }
      }
    }
    REXLOG_INFO("[hydra] joints{}", text);
  }
  // TEMP_HYDRA: the orb's way in a reload, in the gun's mesh coordinates.
  static bool logged = false;
  const bool shown = HydraLog() && PsgPartShown(ctx, base, player, 0x28);
  if (shown) {
    const rico::Vec away = RicoLoadVec(base, matrices + hy::kOrbJoint * 64 + 48) - RicoLoadVec(base, matrices + hy::kBodyJoint * 64 + 48);
    const auto along = [&](uint32_t r) {
      const rico::Vec row = RicoLoadVec(base, matrices + hy::kBodyJoint * 64 + r * 16);
      return rico::Dot(away, row) / (10.0f * rico::Dot(row, row));
    };
    REXLOG_INFO("[hydra] orb at {:.1f} {:.1f} {:.1f}", along(0) + hy::kBodyOrigin.x, along(1) + hy::kBodyOrigin.y, along(2) + hy::kBodyOrigin.z);
  } else if (logged) {
    REXLOG_INFO("[hydra] the orb is gone");
  }
  logged = shown;

// ---- PdHydraRender, after HydraNoteGun ----
  if (static uint32_t frames = 0; HydraLog() && ++frames % 240 == 0) {  // TEMP_HYDRA: how full this frame's buffers are so far
    const auto full = [&](uint32_t table, uint32_t at) {
      const uint32_t row = table + (base[0x8262BF88] & 1) * 4, start = pl::LoadU32(base, row), end = pl::LoadU32(base, row + 4);
      return fmt::format("{} of {} KB", (int64_t(at) - start) / 1024, (end - start) / 1024);
    };
    REXLOG_INFO("[hydra] {} beams; corners {}, commands {}", hy::g_beams.size(), full(0x8262BF94, pl::LoadU32(base, 0x8262BF8C)), full(0x8262BFA0, gdl));
  }
