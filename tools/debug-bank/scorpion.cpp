// Debug code of the Scorpion (branch scorpion, src/main.cpp). Not built; kept only so the code can be
// recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 5d2c2b6. The development
// scenarios that used it are in scorpion-scenarios/ (scorp-handson, scorp-handson-villa and sims-leave
// stay in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_scorp_log: logs every salvo and whom its missiles seek, how far each PC's copy of a missile
//   had drifted when the shooter's position came, what each missile hit, whether an engine sound was
//   stopped or had ended by itself, this PC's player's life, and whom the brackets mark.
// No toml hooks were only for this code. The "[scorp] ... rules" lines are still in the game.

// ---- test cvar, after:  REXCVAR_DEFINE_STRING(pd_scorp_colour, "#7CFF4A", "PerfectDark", "Scorpion: the colour of its lights and brackets (a name or #RRGGBB)"); ----
REXCVAR_DEFINE_BOOL(pd_temp_scorp_log, false, "PerfectDark", "TEMP_SCORP: log every salvo, where its missiles are and what they hit");

// ---- in PdScorpHits, after:  if (!what) continue; ----
    if (REXCVAR_GET(pd_temp_scorp_log)) {
      REXLOG_INFO("[scorp] {}'s salvo {} missile {} after {:.2f} s: {}, seeking '{}', at {:.0f} {:.0f} {:.0f}", salvo.owner, salvo.id, i, salvo.age60 / 60.0f,
                  what, m.target, at.x, at.y, at.z);
    }

// ---- in PdScorpHandle, after:  if (rocket) PdPlaySoundAt(ctx, base, uint16_t(pd::player::LoadS16(base, rocket + pd::shredder::kFuncSound)), sc::Add(eye, dir, 40.0f)); ----
    if (REXCVAR_GET(pd_temp_scorp_log)) {
      REXLOG_INFO("[scorp] {} fires salvo {} ({}) from {:.0f} {:.0f} {:.0f}, seeking '{}' '{}' '{}'", m.owner, m.id, s.guided ? "guided" : "seeker", eye.x, eye.y,
                  eye.z, m.names[0], m.names[1], m.names[2]);
    }

// ---- in PdScorpHandle, after:  const pd::player::Vec at = m.points[1 + i * 2]; ----
      if (REXCVAR_GET(pd_temp_scorp_log)) {
        REXLOG_INFO("[scorp] salvo {} missile {}: {:.0f} units off", m.id, i, sc::Length(sc::Sub(at, one.at)));
      }

// ---- in PdScorpSounds, after:  if (sound && call(sub_8224E3B8, sound)) call(sub_8224E310, sound);  // still playing: stop it ----
      if (REXCVAR_GET(pd_temp_scorp_log)) REXLOG_INFO("[scorp] engine sound of {}: {}", heard[i], sound ? "stopped" : "had ended by itself");

// ---- in PdScorpTick, after:  PdScorpSounds(ctx, base); ----
  if (REXCVAR_GET(pd_temp_scorp_log)) {
    static float had = -1.0f;
    const pd::gemini::Life life = PdGeminiReadLife(base, name);
    const float now = life.alive ? life.value : 0.0f;
    if (now != had) REXLOG_INFO("[scorp] life of {}: {:.3f} -> {:.3f}", name, had, now);
    had = now;
  }

// ---- in PdScorpTick, in `if (frame % 3 == 0)`, after the block that fills sc::g_marked ----
    if (REXCVAR_GET(pd_temp_scorp_log)) {
      static std::vector<std::string> logged;
      if (sc::g_marked != logged) {
        std::string who;
        for (const std::string& m : sc::g_marked) who += " '" + m + "'";
        REXLOG_INFO("[scorp] marked:{}", who.empty() ? " nobody" : who);
      }
      logged = sc::g_marked;
    }

// ==== The missiles against glass (2026-12-28, PR #69); scenarios scorp-glass, scorp-glass-break, scorp-glass-floor ====

// ---- before the namespace of ShredNextSurface ----
REXCVAR_DEFINE_BOOL(pd_temp_scorp_glass, true, "PerfectDark/Debug", "TEMP_SCORP: missiles stop at glass");

// ---- in PdScorpHits: the last argument of ShredNextSurface was REXCVAR_GET(pd_temp_scorp_glass) (false = as before the fix) ----

// ---- in PdScorpHits, after:  if (!what) continue; ----
    REXLOG_INFO("[scorp] TEMP_SCORP missile {} ends at {:.0f} {:.0f} {:.0f}: {}", i, at.x, at.y, at.z, what);

// ---- the same for glass that lies flat: beside pd_temp_scorp_glass; the last argument of ShredNextSurface's
// ---- second RicoFindWall was `glass && REXCVAR_GET(pd_temp_scorp_floor)` ----
REXCVAR_DEFINE_BOOL(pd_temp_scorp_floor, true, "PerfectDark/Debug", "TEMP_SCORP: missiles stop at floor glass");
