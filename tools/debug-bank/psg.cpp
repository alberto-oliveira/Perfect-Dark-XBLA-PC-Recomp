// Debug code of the PSG (branch psg, src/main.cpp). Not built; kept only so the
// code can be recovered.
//
// Removed in: the cleanup commit that added this file; last in place in 52afc51. The
// development scenarios that used it are in psg-scenarios/ (psg-handson stays in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_psg_log: logs the orb's states, whom it touches, the pull, the burst, and this PC's
//   player's weapon, clip and spare cells. (In PdPsgHurt, `before` was the life before PdRiposteHurt.)
// No toml hooks were only for this code. The "[psg] ... rules" lines are still in the game.

// ---- test cvar, after:  REXCVAR_DEFINE_STRING(pd_psg_colour, "#8A5CFF", "PerfectDark", "PSG: the colour of the light round its orbs (a ----
REXCVAR_DEFINE_BOOL(pd_temp_psg_log, false, "PerfectDark", "TEMP_PSG: log the orb's states, touches, the pull and the burst");

// ---- top of the section, after:  namespace { ----
bool PsgLog() { return REXCVAR_GET(pd_temp_psg_log); }  // TEMP_PSG

// ---- in PdPsgGiveCell, after:  else if (in_spare < most) pl::StoreU32(base, spare, uint32_t(in_spare + 1)); ----
  if (PsgLog()) REXLOG_INFO("[psg] TEMP a cell back: clip {} -> {}, spare {} -> {}", in_clip, int32_t(pl::LoadU32(base, clip)), in_spare, int32_t(pl::LoadU32(base, spare)));

// ---- in PdPsgPull, after:  const bool wall = speed > 0.0f && PdDartWall(ctx, base, chest, o.at); ----
  if (PsgLog()) REXLOG_INFO("[psg] TEMP pull: away {:.0f} across {:.0f} speed {:.2f} wall {}", away, across, speed, wall);

// ---- in PdPsgHurt, after:  PdRiposteHurt(ctx, base, who, damage, by, pd::psg::kWeapon); ----
  if (PsgLog()) REXLOG_INFO("[psg] TEMP {} hurts {}: {:.2f}, life {:.2f} -> {:.2f}", by, who, damage, before, PdGeminiReadLife(base, who).value);

// ---- in PdPsgBurst, after:  const bool enemy = who == owner || SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, owner), PdGemi ----
    if (PsgLog()) REXLOG_INFO("[psg] TEMP burst: {} {:.0f} away: {:.2f}{}{}", who, away, damage, wall ? ", behind a wall" : "", enemy ? "" : ", a teammate");

// ---- in PdPsgHandle, after:  if (!ps::g_seen.insert({m.from, m.number}).second) return;  // it came twice ----
  if (PsgLog()) {
    REXLOG_INFO("[psg] TEMP {} {} {} state {} at {:.0f} {:.0f} {:.0f} (to {:.0f} {:.0f} {:.0f})", m.owner,
                m.kind == ps::kSent ? "sent" : m.kind == ps::kState ? "state" : m.kind == ps::kGone ? "gone" : "touched", m.who,
                m.state, m.a.x, m.a.y, m.a.z, m.b.x, m.b.y, m.b.z);
  }

// ---- in PdPsgDragsBot, after:  if (speed <= 0.0f || across < 5.0f || PdDartWall(ctx, base, at, o.at)) continue; ----
    if (PsgLog()) REXLOG_INFO("[psg] TEMP drags {}: {:.0f} across, speed {:.2f}", PdGeminiName(base, n), across, speed);

// ---- in PdPsgTick, after:  const float dt60 = pd::phantom::g_dt60; ----
  if (PsgLog()) {  // TEMP_PSG: the weapon in hand, its function, clip, spare cells and hand state, when one changes
    static std::string last;
    const uint32_t p = pl::Player(base, 0), hand = p + pd::custom::kPlayerHands;
    const int held = base[p + pd::custom::kPlayerWeapon];
    char now[96];
    std::snprintf(now, sizeof(now), "weapon 0x%02X function %d clip %d spare %d hand %d", held, base[hand + ps::kHandFunction] & 1,
                  int(pl::LoadU32(base, hand + ps::kHandLoadedAmmo)),
                  int(pl::LoadU32(base, p + ps::kPlayerAmmoHeld + ps::kAmmoType * 4)), int(pl::LoadU32(base, hand + ps::kHandState)));
    if (now != last) REXLOG_INFO("[psg] TEMP {}", now);
    last = now;
  }
