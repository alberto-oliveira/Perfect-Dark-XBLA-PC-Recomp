// Debug code of the Charge Dart Rifle (branch charge-dart, src/main.cpp). Not built; kept only so
// the code can be recovered.
//
// Removed in: the cleanup commit that added this file ("Charge Dart Rifle: cleanup"); last in
// place in daf158a. The scenarios that used it are in charge-dart-scenarios/ (dart-handson stays in
// tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_dart_log: logs the charge, shots, hits, stuns, poison, the coil's ticks and its sound;
// - pd_temp_dart_level: every shot is of this level, with nothing to hold;
// - pd_temp_dart_self: this PC's player takes a hit of this level, once;
// - pd_temp_dart_shield: a full shield and the cloak for this PC's player, once;
// - pd_temp_dart_joints: logs where the held gun's moving parts are during a reload;
// - pd_temp_dart_hold: shots stay on screen, for pictures.
// No toml hooks were only for this code. Variables only the log lines read went with them: `was`
// (PdDartTrigger), `before` (PdDartHit, PdDartAilments: PdGeminiReadLife(base, who).value) and
// let_go's reason `why` (PdDartCoilTick). The "[dart] ... rules" lines are still in the game.

// ---- test cvars, after pd_dart_glow ----
// TEMP_DART: debug settings (moved to tools/debug-bank/charge-dart.cpp at cleanup).
REXCVAR_DEFINE_BOOL(pd_temp_dart_log, false, "PerfectDark", "TEMP_DART: log the charge, hits, stuns and ticks");
REXCVAR_DEFINE_INT32(pd_temp_dart_level, 0, "PerfectDark", "TEMP_DART: every shot is of this level (0 = as charged)");
REXCVAR_DEFINE_INT32(pd_temp_dart_self, 0, "PerfectDark", "TEMP_DART: a hit of this level on this PC's player, once");
REXCVAR_DEFINE_BOOL(pd_temp_dart_shield, false, "PerfectDark", "TEMP_DART: a full shield and the cloak for this PC's player, once");
REXCVAR_DEFINE_BOOL(pd_temp_dart_joints, false, "PerfectDark", "TEMP_DART: log where the held gun's moving parts are during a reload");
REXCVAR_DEFINE_BOOL(pd_temp_dart_hold, false, "PerfectDark", "TEMP_DART: shots stay on screen, for pictures");

// ---- top of the rifle's code ----
bool DartLog() { return REXCVAR_GET(pd_temp_dart_log); }  // TEMP_DART

// ---- in PdDartTrigger, after:  const bool press = da::ChargeTrigger(trigger != 0, idle, loaded, pd::phantom::g_dt60); ----
  if (DartLog() && da::g_charge.level != was) {
    REXLOG_INFO("[dart] charge level {} -> {}{} (held {:.2f} s, {} cells)", was, da::g_charge.level,
                press ? ", fires" : "", da::g_charge.held60 / 60.0f, loaded);
  }

// ---- in PdDartTrigger, after:  } ----
  if (press && REXCVAR_GET(pd_temp_dart_level) > 0) da::g_fired_level = std::min(REXCVAR_GET(pd_temp_dart_level), 5);

// ---- in PdDartShot, after:  m.b = pl::LoadVec(base, hand + rico::kHandHitPos); ----
  if (DartLog()) REXLOG_INFO("[dart] I fire level {}: {} -> {} cells", level, loaded, left);

// ---- in PdDartHit, after:  PdDartHurt(ctx, base, who, damage - taken, by); ----
  if (DartLog()) REXLOG_INFO("[dart] {:.2f} damage to {}: shield {:.2f} -> {:.2f}, life {:.3f} -> {:.3f}", damage, who, shield, shield - taken, before, PdGeminiReadLife(base, who).value);

// ---- in PdDartShortCircuit, after:  if (me) da::g_static60 = da::g_rules.short_static * 60.0f; ----
  if (DartLog()) REXLOG_INFO("[dart] short circuit on {}: shield {:.2f} -> {:.2f}, cloaked {}", who, shield, left, cloaked);

// ---- before PdDartHandle ----
// TEMP_DART: this PC's player's clip, to see whether a stunned one's shots were held back.
std::string DartMyClip(const uint8_t* base) {
  const uint32_t player = pd::player::Player(base, 0);
  return player ? fmt::format(" (my clip {})", GuestU32(base, player + pd::custom::kPlayerHands + pd::dart::kHandLoadedAmmo)) : "";
}

// ---- in PdDartHandle, after:  if (m.kind == da::kCharging) { ----
    if (DartLog()) REXLOG_INFO("[dart] {} charges: level {}", m.owner, m.level);

// ---- in PdDartHandle, after:  } else if (m.kind == da::kShot && m.level > 0) { ----
    if (DartLog()) REXLOG_INFO("[dart] {} fires level {}", m.owner, m.level);

// ---- in PdDartHandle, after:  if (!m.who.empty()) PdGeminiSoundAt(ctx, base, pd::gemini::kSoundShock, m.who);  // it bites ----
    if (DartLog()) REXLOG_INFO("[dart] {}'s coil: {}", m.owner, m.who.empty() ? "off" : "on " + m.who);

// ---- in PdDartHandle, after:  if (stunned) PdGeminiSoundAt(ctx, base, pd::gemini::kSoundShock, m.who); ----
    if (DartLog()) {
      REXLOG_INFO("[dart] {} hits {} with level {}{}: {}{}{}", m.owner, m.who, m.level,
                  m.flags & da::kFlagArc ? " (arc)" : m.flags & da::kFlagBurst ? " (burst)" : "",
                  stunned ? "stunned" : "not stunned", runs ? ", run here" + DartMyClip(base) : "", alive ? "" : ", dead already");
    }

// ---- in PdDartAilments, after:  else s.immune60 -= dt60; ----
    if (DartLog() && (was && (s.left60 <= 0.0f || !alive))) REXLOG_INFO("[dart] {} is free{}{}", it->first, alive ? "" : " (died)", DartMyClip(base));

// ---- in PdDartAilments, after:  PdDartHurt(ctx, base, who, p.damage, p.by); ----
      if (DartLog()) REXLOG_INFO("[dart] poison on {}: {:.3f} -> {:.3f}, {} left", who, before, PdGeminiReadLife(base, who).value, p.ticks);

// ---- in PdDartCoilTick, after:  if (c.target.empty()) return; ----
    if (DartLog()) REXLOG_INFO("[dart] {}'s coil off {}: {} ({:.2f} s, {} ticks)", me, c.target, why, c.on60 / 60.0f, c.ticks);

// ---- in PdDartCoilTick, after:  if (has > had) PdDartSetShield(ctx, base, my_chr, has); ----
  if (DartLog()) REXLOG_INFO("[dart] {}'s coil tick {} on {}: {:.3f}, own shield {:.3f} -> {:.3f}, {} cells", me, c.ticks, c.target, damage, had, has, int(pl::LoadU32(base, clip)));

// ---- in PdDartCoilSounds, after:  ctx = saved; ----
    if (DartLog()) REXLOG_INFO("[dart] {}'s coil sound {}: handle {:08X} -> {:08X}", who, on ? "on" : "off", sound, pl::LoadU32(base, handle));

// ---- in PdDartBotsTick, after:  b.level = std::rand() % 4 ? da::LevelOf(float(std::rand() % (int(da::g_rules.charge[4] * 60.0f) + 60)), int(pd ----
      if (DartLog()) REXLOG_INFO("[dart] {} goes for {}", PdGeminiName(base, 8 + n), b.level ? fmt::format("level {}", b.level) : "the coil");

// ---- in PdDartTick, after:  } ----
  if (const int level = REXCVAR_GET(pd_temp_dart_self); level > 0) {  // TEMP_DART
    REXCVAR_SET(pd_temp_dart_self, 0);
    da::Message m;
    m.kind = da::kHit;
    m.level = std::min(level, 5);
    m.owner = m.who = PdGeminiName(base, 0);
    PdDartSend(ctx, base, m);
  }

// ---- in PdDartTick, after:  } ----
  if (REXCVAR_GET(pd_temp_dart_shield)) {  // TEMP_DART
    REXCVAR_SET(pd_temp_dart_shield, false);
    const uint32_t player = pl::Player(base, 0);
    PdDartSetShield(ctx, base, PdGeminiChr(base, PdGeminiName(base, 0)), 8.0f);
    pl::StoreU32(base, player + pd::cham::kPlayerDevices, pl::LoadU32(base, player + pd::cham::kPlayerDevices) | 0x40u);
    REXLOG_INFO("[dart] test: a full shield and the cloak on");
  }

// ---- in PdDartTick, in place of the same line without the condition ----
  if (!REXCVAR_GET(pd_temp_dart_hold)) for (da::Shot& s : da::g_shots) s.age60 += dt60;

// ---- before DartBeams ----
// TEMP_DART: the held gun's moving parts during a reload, in the gun's own (mesh) coordinates. Its
// matrices (hand+912, one per joint) are 4x4 floats with the position in the last row; joint 33 is
// the gun's body, whose place in the mesh is (0, 9.69, 3.26). The mesh's units are 10 of theirs.
void DartLogJoints(const uint8_t* base, uint32_t hand) {
  const uint32_t matrices = GuestU32(base, hand + 912);
  if (!matrices || GuestU32(base, hand + 1540) != 1) return;  // hand state 1 = reloading
  const auto row = [&](uint32_t joint, uint32_t r) { return RicoLoadVec(base, matrices + joint * 64 + r * 16); };
  const auto dot = [](rico::Vec a, rico::Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
  std::string text;
  for (const uint32_t joint : {47u, 43u, 44u}) {
    const rico::Vec d = row(joint, 3) - row(33, 3);
    float in_gun[3];
    for (uint32_t r = 0; r < 3; ++r) in_gun[r] = dot(d, row(33, r)) / std::max(dot(row(33, r), row(33, r)), 1e-9f) / 10.0f;
    const auto turn = [&](uint32_t r) {
      return dot(row(joint, r), row(33, r)) / std::max(rico::Length(row(joint, r)) * rico::Length(row(33, r)), 1e-9f);
    };
    text += fmt::format("  {}: {:.1f} {:.1f} {:.1f} turned {:.2f} {:.2f} {:.2f}", joint, in_gun[0], in_gun[1] + 9.69f,
                        in_gun[2] + 3.26f, turn(0), turn(1), turn(2));
  }
  REXLOG_INFO("[dart] joints frame {}{}", GuestU32(base, pd::player::kLevelFrames), text);
}

// ---- in PdDartRender, after:  if (held && player == pl::Player(base, 0)) DartNoteGun(base, player); ----
  if (held && REXCVAR_GET(pd_temp_dart_joints)) DartLogJoints(base, player + pd::custom::kPlayerHands);  // TEMP_DART
