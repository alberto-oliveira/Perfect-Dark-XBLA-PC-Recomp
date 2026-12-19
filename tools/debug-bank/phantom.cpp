// Debug code of the Phantom (branch claude-weapon, src/pd_phantom.h, src/main.cpp). Not built;
// kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Phantom: move the TEMP_PHANTOM debug code to the debug bank"). The scenarios that used it
// are in phantom-scenarios/. The Cuckoo (the weapon the Phantom replaced) and its own debug
// code and cuckoo-* scenarios are in the history at b82488c.
//
// What for (all lines start "[phantom] TEMP" in the log):
// - test cvars: pd_phantom_test_cure (this PC's ghost is cured now: a cure inside a wall, from
//   the wall-phasing days) and pd_phantom_test_haunt_bot (the host makes simulant 8+n the ghost,
//   its applier the host's player); read at the top of PdPhantomFrame. Used by phantom-probe,
//   phantom-bots and phantom-doors;
// - P1 probe: the ghost's damage (chr+0x100), shield, hidden flags and cloak fade twice a second;
// - the ray: each orb in flight (position, projectile speed at proj+4, flags, parent, hidden)
//   4 times a second, in PdPhantomFrame's orb loop;
// - the orb hit (PdPhantomOrbMoved, hook 0x822284B4 after the projectile tick sub_82223548):
//   the speed before and after the tick that hit, or "its projectile is gone" (a wall stick);
// - blast immunity (PdPhantomBlastImmune, chr_damage_by_explosion 0x8212DF58): one line a second;
// - explosions drawn while there is a ghost (type, owner) in PdPhantomOwnsExplosion, the
//   tinted ones in PdPhantomBlastColour (0x8214A48C), and the ones drawn in cyan fire in
//   PdPhantomFireTable (0x8214A504 / 0x8214A520);
// - every death this PC hears of and who the ghost was then (PdPhantomFrame's deaths loop).
// No hooks or toml entries were only for this code.

// TEMP_PHANTOM: cures this PC's ghost at once (phantom-phase: a cure inside a wall).
REXCVAR_DEFINE_BOOL(pd_phantom_test_cure, false, "PerfectDark", "TEMP_PHANTOM: cure this PC's ghost now");
// TEMP_PHANTOM: the host makes simulant 8+n the ghost (its applier the host's player); -1 = off.
REXCVAR_DEFINE_INT32(pd_phantom_test_haunt_bot, -1, "PerfectDark", "TEMP_PHANTOM: make simulant n the ghost now (host)");

// ----

  if (REXCVAR_GET(pd_phantom_test_cure)) {  // TEMP_PHANTOM
    rex::cvar::SetFlagByName("pd_phantom_test_cure", "false");
    if (ph::g_ghost.on) ph::g_cure_due = true;
    REXLOG_INFO("[phantom] TEMP test cure{}", ph::g_ghost.on ? "" : ": not a ghost");
  }
  if (REXCVAR_GET(pd_phantom_test_haunt_bot) >= 0) {  // TEMP_PHANTOM
    const int n = 8 + REXCVAR_GET(pd_phantom_test_haunt_bot);
    rex::cvar::SetFlagByName("pd_phantom_test_haunt_bot", "-1");
    if (pd::chr::RunsSimulants(base) && n < 16 && ph::g_watch.ghost < 0) {
      ph::g_pending_applier[n] = 0;
      PdPhantomHaunted(n, 0, false, "TEMP test");
    }
    REXLOG_INFO("[phantom] TEMP test haunt of {}", PdSwapName(base, n));
  }

// ----

  // TEMP_PHANTOM (P1): the ghost's damage and shield as this PC sees them, twice a second.
  if (ph::g_watch.ghost >= 0 && pl::LoadU32(base, pl::kLevelFrames) % 30 == 0) {
    const uint32_t gprop = PdSwapPropOf(base, ph::g_watch.ghost);
    const uint32_t gchr = gprop ? GuestU32(base, gprop + 4) : 0;
    if (gchr) {
      REXLOG_INFO("[phantom] TEMP ghost {}: damage {:.2f}, shield {:.2f}, hidden {:08X}, fade {:02X}",
                  PdSwapName(base, ph::g_watch.ghost), pl::LoadF32(base, gchr + pd::chr::kChrDamage),
                  pl::LoadF32(base, gchr + ph::kChrShield), pl::LoadU32(base, gchr + pd::cham::kChrHidden),
                  int(base[gchr + pd::cham::kChrCloakFade]));
    }
  }

// ----

    // TEMP_PHANTOM (ray): where each orb in flight is, 4 times a second.
    if (pl::LoadU32(base, pl::kLevelFrames) % 15 == 0 && o.still_frames == 0) {
      const uint32_t tproj = pl::LoadU32(base, o.obj + ph::kObjProjectile);
      const pl::Vec tv = tproj ? pl::LoadVec(base, tproj + ph::kProjSpeed) : pl::Vec{};
      REXLOG_INFO("[phantom] TEMP orb {:08X} at {:.0f} {:.0f} {:.0f} speed {:.1f} {:.1f} {:.1f} flags {:08X} parent {:08X} "
                  "hidden {:08X}",
                  o.obj, at.x, at.y, at.z, tv.x, tv.y, tv.z, tproj ? pl::LoadU32(base, tproj) : 0,
                  pl::LoadU32(base, o.prop + ph::kPropParent), pl::LoadU32(base, o.obj + ph::kObjHidden));
    }

// ----

      REXLOG_INFO("[phantom] TEMP orb {:08X} hit: its projectile is gone", obj);  // TEMP_PHANTOM (orb hit)

// ----

    // TEMP_PHANTOM (orb hit): what the projectile tick did to it.
    REXLOG_INFO("[phantom] TEMP orb {:08X} hit: speed {:.1f} {:.1f} {:.1f} -> {:.1f} {:.1f} {:.1f}", obj, w.x, w.y, w.z,
                v.x, v.y, v.z);

// ----

  static uint32_t logged = 0;  // TEMP_PHANTOM: one line a second at most
  const uint32_t frame = pd::player::LoadU32(base, pd::player::kLevelFrames);
  if (frame > logged + 60 || frame < logged) {
    logged = frame;
    REXLOG_INFO("[phantom] TEMP blast on the ghost {}: no harm", PdSwapName(base, ph::g_watch.ghost));
  }

// ----

  static uint32_t last_exp = 0, last_type = 0;  // TEMP_PHANTOM: each explosion drawn while there is a ghost, once
  if (exp != last_exp || base[exp + ph::kExplosionType] != last_type) {
    last_exp = exp;
    last_type = base[exp + ph::kExplosionType];
    REXLOG_INFO("[phantom] TEMP explosion {:08X} drawn: type {}, owner {}", exp, int(base[exp + ph::kExplosionType]),
                owner >= 0 ? PdSwapName(base, owner) : "?");
  }

// ----

  static uint32_t tinted = 0;  // TEMP_PHANTOM: one line a blast
  if (exp != tinted) REXLOG_INFO("[phantom] TEMP explosion {:08X} tinted", exp);
  tinted = exp;

// ----

  if (fresh) {
    PdPhantomWantFire(ctx, base);
    REXLOG_INFO("[phantom] TEMP explosion {:08X} (type {}) drawn in cyan fire", exp,  // TEMP_PHANTOM (cyan fire)
                int(base[exp + ph::kExplosionType]));
  }

// ----

    // TEMP_PHANTOM: every death this PC hears of, and who the ghost was then.
    REXLOG_INFO("[phantom] TEMP death: {} killed by {} (ghost {})", v >= 0 ? PdSwapName(base, v) : "?",
                a >= 0 ? PdSwapName(base, a) : "nobody", ghost >= 0 ? PdSwapName(base, ghost) : "nobody");
