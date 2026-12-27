// Debug code of the Pulsar DD-4E, the orb launcher (branch pulsar, src/main.cpp, src/pd_shredder.h). Not built;
// kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 9679a94. The development scenarios
// that used it are in pulsar-scenarios/ (pulsar-handson stays in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_pulsar_log: each orb's path, every message, its burst and the kills, on every PC. The scenarios
//   compare these lines between the PCs.
// - pd_temp_pulsar_hold: orbs never go off by themselves, for pictures.
// - pd_temp_pulsar_slow: the shards' speed on this PC, %, for pictures.
// - pd_temp_pulsar_at: "x,y,z": this PC's orbs start there without speed, for exact distances.
// - pd_temp_shred_log and what is marked TEMP_SHRED: the Shredder's debug code (shredder.cpp), brought back
//   because an orb's shards are the Shredder's bolts. New in it: the weapon in the hit line, and the health
//   and frame time lines also with pd_temp_pulsar_log.
// No hooks or toml entries were only for this code. The "[pulsar] ... rules" lines are still in the game.

// ---- the Shredder section of src/main.cpp, after PdPlaySoundAt ----
// TEMP_SHRED: debug settings and logs (from tools/debug-bank/shredder.cpp).
REXCVAR_DEFINE_BOOL(pd_temp_shred_log, false, "PerfectDark", "TEMP_SHRED: log every shot, bounce, split and hit");
static float shred_move_ms = 0.0f, shred_draw_ms = 0.0f;  // the longest a frame's work on the bolts took
struct ShredTimer {
  float& most;
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  explicit ShredTimer(float& m) : most(m) {}
  ~ShredTimer() {
    most = std::max(most, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count());
  }
};

// ---- top of the namespace after it ----
bool ShredLog() { return REXCVAR_GET(pd_temp_shred_log); }  // TEMP_SHRED

// ---- in ShredLaunch, before the bolt is added ----
  b.shot = sh::g_next_shot++;  // TEMP_SHRED
  if (ShredLog()) {
    REXLOG_INFO("[shred] {} fired {} (function {}): from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f}, {}, room {}", l.from, l.number, l.function,
                l.muzzle.x, l.muzzle.y, l.muzzle.z, l.at.x, l.at.y, l.at.z, l.wall ? "a surface" : "no surface", l.room);
  }

// ---- in ShredContact, after the sound ----
  if (ShredLog()) {
    REXLOG_INFO("[shred] shot {}{} surface {}: at {:.0f} {:.0f} {:.0f}, normal {:.2f} {:.2f} {:.2f}, energy {:.3f}", b.shot,
                b.shard ? " (shard)" : "", b.bounce, b.pos.x, b.pos.y, b.pos.z, b.normal.x, b.normal.y, b.normal.z, b.energy);
  }

// ---- in ShredContact, a new shard ----
      s.shot = b.shot;  // TEMP_SHRED

// ---- in ShredMove, a bolt hits someone ----
        if (ShredLog()) {
          REXLOG_INFO("[shred] shot {}{} (weapon {:#x}) hits chr {:08X} after {} bounces: damage {:.2f}{}", b.shot, b.shard ? " (shard)" : "",
                      b.weapon, victim, b.bounce, sh::DamageOf(b), b.deals_damage ? "" : " (dealt by the shooter's PC)");
        }

// ---- before PdShredTick ----
float PdPulsarSlow();  // TEMP_PULSAR
REXCVAR_DECLARE(bool, pd_temp_pulsar_log);

// ---- in PdShredTick: the shards' speed (it ends  std::min(pd::phantom::g_dt60, 10.0f);  without it) ----
std::min(pd::phantom::g_dt60, 10.0f) * PdPulsarSlow();

// ---- in PdShredTick, before the bolts move ----
  if (ShredLog() || REXCVAR_GET(pd_temp_pulsar_log)) {  // TEMP_SHRED: this PC's player's health and shield, in damage, when they change
    static float last = -1.0f;
    const uint32_t player = pl::Player(base, 0), prop = pl::PropOf(base, player), chr = ChrOfProp(base, prop);
    const float now = pl::LoadF32(base, player + pd::gemini::kPlayerHealth) * pd::gemini::kFullHealth +
                      (chr ? pl::LoadF32(base, chr + pd::gemini::kChrShield) : 0.0f);
    if (std::abs(now - last) > 0.005f) REXLOG_INFO("[shred] my health {:.2f} -> {:.2f}", last, now);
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

// ---- in PdShredRender, before the skins ----
  const ShredTimer timer(shred_draw_ms);  // TEMP_SHRED

// ---- after the pd_pulsar_ cvars ----
// TEMP_PULSAR: debug settings.
REXCVAR_DEFINE_BOOL(pd_temp_pulsar_log, false, "PerfectDark", "TEMP_PULSAR: log every orb's path, what happens to it, and its shards");
REXCVAR_DEFINE_BOOL(pd_temp_pulsar_hold, false, "PerfectDark", "TEMP_PULSAR: orbs never go off by themselves");
REXCVAR_DEFINE_INT32(pd_temp_pulsar_slow, 100, "PerfectDark", "TEMP_PULSAR: the shards' speed on this PC, %");
REXCVAR_DEFINE_STRING(pd_temp_pulsar_at, "", "PerfectDark", "TEMP_PULSAR: x,y,z: this PC's orbs start there, without speed");

float PdPulsarSlow() { return float(REXCVAR_GET(pd_temp_pulsar_slow)) / 100.0f; }  // TEMP_PULSAR

// ---- top of the namespace after them ----
bool PulsarLog() { return REXCVAR_GET(pd_temp_pulsar_log); }  // TEMP_PULSAR

// ---- in PdPulsarLaunch, before the message is sent ----
  float x, y, z;  // TEMP_PULSAR
  if (std::sscanf(REXCVAR_GET(pd_temp_pulsar_at).c_str(), "%f,%f,%f", &x, &y, &z) == 3) m.at = {x, y, z}, m.speed = {};

// ---- in PdPulsarBurst (with  blast = PdPulsarExplode(...)  and  bool blast = false;  before it) ----
  if (PulsarLog()) REXLOG_INFO("[pulsar] orb {} {} goes off at {:.1f} {:.1f} {:.1f}, age {}, explosion {}, {} bolts now", o.owner, o.id, o.at.x, o.at.y, o.at.z, o.age60, blast, sh::g_bolts.size());

// ---- in PdPulsarBurst, a new shard ----
    b.shot = 100000u + o.id;  // TEMP_SHRED

// ---- in PdPulsarHandle, after the check for a message that came twice ----
  if (PulsarLog() && m.kind != pu::kFired) {
    REXLOG_INFO("[pulsar] message {} from {}: orb {} {} age {} at {:.1f} {:.1f} {:.1f} speed {:.1f} {:.1f} {:.1f} rise to {:.1f} who {}", int(m.kind), m.from,
                m.owner, m.id, m.age60, m.at.x, m.at.y, m.at.z, m.speed.x, m.speed.y, m.speed.z, m.rise_to, m.who);
  }

// ---- in PdPulsarHandle, after the new orb is added ----
    if (PulsarLog()) REXLOG_INFO("[pulsar] orb {} {} function {} fired at {:.1f} {:.1f} {:.1f} speed {:.1f} {:.1f} {:.1f}", o.owner, o.id, o.function, o.at.x, o.at.y, o.at.z, o.speed.x, o.speed.y, o.speed.z);

// ---- in PdPulsarDecide, before the clock and the sensor ----
  if (REXCVAR_GET(pd_temp_pulsar_hold)) return;  // TEMP_PULSAR

// ---- in PdPulsarTick, before the clocks ----
  if (PulsarLog()) {  // TEMP_PULSAR: every kill this PC counts, by the slots of killer and victim
    static int16_t counts[16][16] = {};
    for (int k = 0; k < 16; ++k) {
      for (int v = 0; v < 12; ++v) {
        const int16_t now = pl::LoadS16(base, PdPhantomConfigOfSlot(k) + 36 + uint32_t(v) * 2);
        if (now > counts[k][v]) REXLOG_INFO("[pulsar] kill: slot {} killed slot {} ({} times now)", k, v, now);
        counts[k][v] = now;
      }
    }
  }

// ---- in PdPulsarTick, after each step of an orb ----
      if (PulsarLog() && (o.age60 % 30 == 0 && (o.age60 <= 180 || o.age60 % 600 == 0))) {
        REXLOG_INFO("[pulsar] orb {} {} age {}: {:.1f} {:.1f} {:.1f}{}", o.owner, o.id, o.age60, o.at.x, o.at.y, o.at.z, o.rests ? " rests" : "");
      }

// ---- src/pd_shredder.h, in struct Bolt ----
  uint32_t shot = 0;         // TEMP_SHRED: its number in the log

// ---- src/pd_shredder.h, after g_bolts ----
inline uint32_t g_next_shot = 1;  // TEMP_SHRED
