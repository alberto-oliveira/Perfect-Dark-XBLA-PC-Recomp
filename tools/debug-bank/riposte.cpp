// Debug code of the Warden, "Riposte" in the code (branch riposte, src/main.cpp). Not built; kept
// only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file ("The Warden: cleanup"); last in place in
// f5fa995. The scenarios that used it are in riposte-scenarios/ (riposte-handson stays in
// tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_riposte_log: logs the barrier, what it stops and lets through, lances, the clip and this
//   PC's player's life;
// - pd_temp_riposte_hold: lances and ripples stay on screen, for pictures;
// - pd_temp_riposte_stored: a raised barrier has at least this much stored.
// No toml hooks were only for this code. The "[riposte] ... rules" lines are still in the game.

// ---- test cvars, after pd_riposte_own_barrier ----
// TEMP_RIPOSTE: debug settings.
REXCVAR_DEFINE_BOOL(pd_temp_riposte_log, false, "PerfectDark", "TEMP_RIPOSTE: log the barrier, catches and lances");
REXCVAR_DEFINE_BOOL(pd_temp_riposte_hold, false, "PerfectDark", "TEMP_RIPOSTE: lances and ripples stay on screen, for pictures");
REXCVAR_DEFINE_DOUBLE(pd_temp_riposte_stored, 0.0, "PerfectDark", "TEMP_RIPOSTE: a raised barrier has this much stored, at least");

// ---- top of the Riposte's code ----
bool RiposteLog() { return REXCVAR_GET(pd_temp_riposte_log); }  // TEMP_RIPOSTE

// ---- in PdRiposteTrigger, after:  const bool press = ri::BarrierTrigger(...); ----
  if (RiposteLog()) {  // TEMP_RIPOSTE: what the hand does as the lance leaves
    static uint32_t last = 0;
    const uint32_t now = pl::LoadU32(base, hand + ri::kHandState) << 16 | (pl::LoadU32(base, hand + ri::kHandLoadedAmmo) & 0xFF) << 1 | uint32_t(press);
    if (now != last) REXLOG_INFO("[riposte] hand state {}, clip {}, pressed {}", now >> 16, now >> 1 & 0xFF, now & 1);
    last = now;
  }

// ---- in PdRiposteTrigger, at the end of:  if (press && !waiting) { ----
    if (RiposteLog()) REXLOG_INFO("[riposte] I let go: a lance of {:.2f} (clip {})", ri::g_lance, loaded);

// ---- in PdRiposteStops, before:  return true;  (`had` = w->rounds before ri::Catch) ----
  if (RiposteLog()) {
    REXLOG_INFO("[riposte] {} stops {:.3f} of {}{}{}: rounds {:.2f} -> {:.2f}, stored {:.2f}", PdGeminiName(base, victim), damage,
                PdGeminiName(base, attacker), c.perfect ? ", perfect" : "", c.broke ? ", BROKEN" : "", had, w->rounds, w->stored);
  }

// ---- in PdRiposteHitEntry, before the first  return false;  of the hits let through ----
    if (RiposteLog() && w->up) REXLOG_INFO("[riposte] {} lets {:.3f} of {} through", PdGeminiName(base, victim), health * 8.0, attacker);

// ---- in PdRiposteHitEntry, before:  return stopped;  (`was_up` = w->up before PdRiposteStops) ----
  if (RiposteLog()) {  // TEMP_RIPOSTE: how far each looks from the other, in degrees
    const auto off = [&](int n, int other) {
      pd::player::Vec at, to;
      int16_t room = 0;
      float theta = 0.0f, unused = 0.0f;
      if (!PdRipostePlaceOf(base, n, &at, &room, &theta) || !PdRipostePlaceOf(base, other, &to, &room, &unused)) return -1.0f;
      const float a = theta * 3.14159265f / 180.0f, x = to.x - at.x, z = to.z - at.z;
      return std::acos(std::clamp((-std::sin(a) * x + std::cos(a) * z) / std::max(std::hypot(x, z), 1.0f), -1.0f, 1.0f)) * 57.29578f;
    };
    REXLOG_INFO("[riposte] {} {}: {:.3f} of {}; angles: victim {:.0f}, shooter {:.0f}", PdGeminiName(base, victim),
                stopped ? "stopped" : was_up ? "is hit round the barrier" : "is hit, no barrier", health * 8.0,
                PdGeminiName(base, attacker), off(victim, attacker), off(attacker, victim));
  }

// ---- at the end of PdRiposteHurt  (`before` = the life before the damage) ----
  if (RiposteLog()) REXLOG_INFO("[riposte] {:.2f} by {} hits {}: life {:.3f} -> {:.3f}", damage, by, who, before, PdGeminiReadLife(base, who).value);

// ---- in PdRiposteHandle, at the start of:  if (m.kind == ri::kBlast) { ----
    if (RiposteLog()) REXLOG_INFO("[riposte] a blast of {:.2f} by {} on {}", m.amount, m.owner, m.who);

// ---- in PdRiposteHandle, before:  if (m.kind == ri::kUp || ... ----
  if (RiposteLog() && m.kind != ri::kHit) {
    static const char* const kNames[] = {"", "raises the barrier", "lowers it", "loses it: BROKEN", "caught", "sends back"};
    REXLOG_INFO("[riposte] {} {} ({:.2f}{}; energy {:.2f}, stored {:.2f})", m.owner, kNames[m.kind], m.amount,
                m.flags & ri::kFlagPerfect ? ", perfect" : "", m.energy, m.stored);
  }

// ---- in PdRiposteBotLance, before:  if (!alive || !front || wall) return; ----
  if (RiposteLog()) REXLOG_INFO("[riposte] {} may lance {} for {:.2f}: alive {}, in front {}, wall {}", me, b.attacker, damage, alive, front, wall);

// ---- in PdRiposteTick, before:  PdRiposteTell(ctx, base, 0, ...); ----
  if (RiposteLog() && in_hand) {  // TEMP_RIPOSTE: shots, reloads and what the barrier uses
    static uint32_t last = 0;
    const uint32_t now = pl::LoadU32(base, clip), state = pl::LoadU32(base, me + pd::custom::kPlayerHands + ri::kHandState);
    static uint32_t last_state = 0;
    if (now != last || state != last_state) REXLOG_INFO("[riposte] TEMP clip {} -> {}, hand state {}", last, now, state);
    last = now;
    last_state = state;
  }
  if (const float least = float(REXCVAR_GET(pd_temp_riposte_stored)); ri::g_wall.up && ri::g_wall.stored < least) {  // TEMP_RIPOSTE
    ri::g_wall.stored = least;
    ri::g_catches.any = PdGeminiChest(base, PdGeminiName(base, 0), &ri::g_catches.from);
  }
  if (RiposteLog()) {  // TEMP_RIPOSTE: what this PC's player loses, and whether the barrier was up
    static float last = 0.0f;
    const float life = PdGeminiReadLife(base, PdGeminiName(base, 0)).value;
    if (life < last) REXLOG_INFO("[riposte] TEMP my life {:.3f} -> {:.3f}, barrier {}", last, life, ri::g_wall.up ? "up" : "down");
    last = life;
  }

// ---- in PdRiposteTick, in place of dt60 for the age of ripples and lances ----
  const float age = REXCVAR_GET(pd_temp_riposte_hold) ? 0.0f : dt60;  // TEMP_RIPOSTE

// ---- where the functions are installed: the end of the "[riposte] functions" line ----
; the K7's flags {:08X}", pd::riposte::g_func_pulse, pd::riposte::g_func_riposte,
              pd::riposte::g_k7_flags);

// ---- src/perfect_dark_app.h, before the Riposte's texts are replaced ----
    for (uint32_t tid = 0x4CE7; tid <= 0x4CF6; ++tid) {  // TEMP_RIPOSTE: which texts are free?
      std::string was;
      for (uint32_t a = GuestTextAddress(mem, tid); a && was.size() < 60 && ReadGuestU8(mem, a) >= ' '; ++a) was += char(ReadGuestU8(mem, a));
      REXLOG_INFO("[riposte] text 0x{:04X}: \"{}\"", tid, was);
    }

// ---- src/pd_riposte.h, the K7's own flags, for the log ----
inline uint32_t g_k7_flags = 0;  // TEMP_RIPOSTE: for the log

// ---- src/pd_riposte.h, in InstallFunctions ----
  g_k7_flags = pl::LoadU32(base, shot + kFuncFlags);
