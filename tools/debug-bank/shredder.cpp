// Debug code of the Shredder (branch shredder, src/main.cpp). Not built; kept only so the code
// can be recovered.
//
// Removed in: the cleanup commit that added this file ("The Shredder: cleanup"); last in place in
// 2794235. The scenarios that used it are in shredder-scenarios/ with shred_compare.py, which
// compares the bolts' paths in the PCs' logs (shred-handson stays in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_shred_log: logs every shot, bounce, split, hit and sound, this player's health and
//   clip, and the time the bolts take in a frame;
// - pd_temp_shred_slow: slows or freezes this PC's bolts and waves, for screenshots.
// No toml hooks were only for this code. Bolt::shot (uint32_t) and g_next_shot (from 1), in
// src/pd_shredder.h, numbered the shots for the log. The "[shred] ... rules" lines are still in
// the game.

// ---- test cvars, after pd_shred_pitch ----
// TEMP_SHRED: debug settings (moved to tools/debug-bank/shredder.cpp at cleanup).
REXCVAR_DEFINE_BOOL(pd_temp_shred_log, false, "PerfectDark", "TEMP_SHRED: log every shot, bounce, split and hit");
REXCVAR_DEFINE_INT32(pd_temp_shred_slow, 100, "PerfectDark",
                     "TEMP_SHRED: the speed of this PC's bolts and waves, % (0 = frozen, for screenshots)");

// ---- top of the bolts' code ----
bool ShredLog() { return REXCVAR_GET(pd_temp_shred_log); }  // TEMP_SHRED

// ---- end of ShredShotSound ----
  if (ShredLog()) REXLOG_INFO("[shred] shot sound {:04X} (look {}): {}", sound, sh::g_sound, id);

// ---- end of ShredFire (peers = what pd::netmsg::Send returned) ----
  if (ShredLog()) {
    REXLOG_INFO("[shred] {} fired {} (function {}): from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f}, {}, room {}; sent to {}",
                l.from, l.number, l.function, l.muzzle.x, l.muzzle.y, l.muzzle.z, l.at.x, l.at.y, l.at.z,
                l.wall ? "a surface" : "no surface", l.room, peers);
  }

// ---- PdShredShot, after the extra shells are paid ----
    if (ShredLog()) REXLOG_INFO("[shred] shells in the clip: {} -> {}", loaded, std::max(0, loaded - (sh::g_rules.shells - 1)));

// ---- before PdShredOnPacket; called first in PdHookCustomPower (perfect_dark_hooks.cpp): PdShredLogHit(HookBase(), r6.u32, r8.u32, f1.f64); ----
// TEMP_SHRED: chr_damage's entry (PdHookCustomPower): a Shredder's hit and the body part it met.
void PdShredLogHit(const uint8_t* base, uint32_t gset, uint32_t part, double damage) {
  if (gset && base[gset] == pd::shredder::kWeapon && ShredLog()) {
    REXLOG_INFO("[shred] chr_damage: {:.3f}, function {}, hit part {}", damage, base[gset + 3], int32_t(part));
  }
}

// ---- PdShredOnPacket, before ShredLaunch ----
  if (ShredLog()) REXLOG_INFO("[shred] {} fired {} (function {}), heard here", l.from, l.number, l.function);

// ---- ShredBounce, after the sound ----
  if (ShredLog()) {
    REXLOG_INFO("[shred] shot {}{} surface {}: at {:.0f} {:.0f} {:.0f}, normal {:.2f} {:.2f} {:.2f}, energy {:.3f}", b.shot,
                b.shard ? " (shard)" : "", b.bounce, b.pos.x, b.pos.y, b.pos.z, b.normal.x, b.normal.y, b.normal.z, b.energy);
  }

// ---- ShredMove, where a bolt meets someone ----
        if (ShredLog()) {
          REXLOG_INFO("[shred] shot {}{} hits chr {:08X} after {} bounces: damage {:.2f}{}", b.shot, b.shard ? " (shard)" : "",
                      victim, b.bounce, sh::DamageOf(b), b.deals_damage ? "" : " (dealt by the shooter's PC)");
        }

// ---- before PdShredTick ----
// TEMP_SHRED: the longest a frame's work on the bolts took, in milliseconds.
static float shred_move_ms = 0.0f, shred_draw_ms = 0.0f;
struct ShredTimer {
  float& most;
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  explicit ShredTimer(float& m) : most(m) {}
  ~ShredTimer() {
    most = std::max(most, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count());
  }
};

// ---- PdShredTick: the end of the dt60 line ----
 * float(REXCVAR_GET(pd_temp_shred_slow)) / 100.0f

// ---- PdShredTick, before shred_shard_sounds = 0 ----
  if (ShredLog()) {  // TEMP_SHRED: this PC's player's health and shield, in damage, when they change
    static float last = -1.0f;
    const uint32_t player = pl::Player(base, 0), prop = pl::PropOf(base, player), chr = ChrOfProp(base, prop);
    const float now = pl::LoadF32(base, player + pd::gemini::kPlayerHealth) * pd::gemini::kFullHealth +
                      (chr ? pl::LoadF32(base, chr + pd::gemini::kChrShield) : 0.0f);
    if (std::abs(now - last) > 0.005f) REXLOG_INFO("[shred] my health {:.2f} -> {:.2f}, frame time {:.2f}", last, now, pd::phantom::g_dt60);
    last = now;
    static int32_t last_shells = -1;
    const int32_t shells = int32_t(pl::LoadU32(base, player + pd::custom::kPlayerHands + sh::kHandLoadedAmmo));
    if (shells != last_shells) REXLOG_INFO("[shred] clip {} -> {} (weapon {:#x})", last_shells, shells, base[player + rico::kPlayerWeapon]);
    last_shells = shells;
    // The slowest frame while bolts fly, and the most time their own code took in one frame.
    static float slowest = 0.0f, since = 0.0f;
    static size_t most = 0;
    if (!sh::g_bolts.empty()) {
      slowest = std::max(slowest, pd::phantom::g_dt60);
      most = std::max(most, sh::g_bolts.size());
    }
    since += pd::phantom::g_dt60;
    if (most && (sh::g_bolts.empty() || since > 120.0f)) {
      REXLOG_INFO("[shred] {}: at most {} at once, slowest frame {:.2f} (60ths), moving them {:.2f} ms, drawing them {:.2f} ms",
                  sh::g_bolts.empty() ? "all bolts gone" : "bolts flying", most, slowest, shred_move_ms, shred_draw_ms);
      slowest = since = shred_move_ms = shred_draw_ms = 0.0f;
      most = 0;
    }
  }
  const ShredTimer timer(shred_move_ms);  // TEMP_SHRED

// ---- PdShredRender, before the textures ----
  const ShredTimer timer(shred_draw_ms);  // TEMP_SHRED

// ---- end of PdBotShot ----
  if (ShredLog()) {  // TEMP_SHRED: what a simulant fires, and what it costs
    REXLOG_INFO("[shred] simulant {:08X} fired function {}, clip {} -> {}", chr, l.function, loaded,
                int32_t(pl::LoadU32(base, clip)) - 1);
  }

// ---- ShredLaunch: a shot's number, for the log ----
  b.shot = sh::g_next_shot++;

// ---- ShredBounce, a new shard ----
      s.shot = b.shot;
