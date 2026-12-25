// Debug code of the weapon visuals (branch weapon-visuals, src/main.cpp and
// src/perfect_dark_hooks.cpp). Not built; kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file ("Weapon visuals: cleanup"); last in
// place in 37c9fe5. The scenarios of the development are in weapon-visuals-scenarios/
// (visuals-handson stays in tools/test-scripts).
//
// What for (set with `cvar` by the test scripts):
// - pd_temp_visuals_log: logs where the Phantom's capsule and the chamber's sides are, and Chronos's charge light;
// - pd_temp_visuals_plain: a Stalker holder without the cloak and the X-ray view, to see its model.
// No toml entries were only for this code. The hooks it sat in are still in the game: 0x8217CE50
// (PdHookChamXray) and the Stalker's cloak hook.

// ---- src/main.cpp: test cvars, after pd_phantom_spirit_size ----
// TEMP_VISUALS: logs the capsule in the hand and in the chamber.
REXCVAR_DEFINE_BOOL(pd_temp_visuals_log, false, "PerfectDark", "TEMP: logs the Phantom's capsule");
// TEMP_VISUALS: a Chameleon holder without the cloak and the X-ray view, to see its model.
REXCVAR_DEFINE_BOOL(pd_temp_visuals_plain, false, "PerfectDark", "TEMP: no cloak or X-ray for the Stalker");

// ---- src/main.cpp: in PhantomSeatCapsule, before:  if (loaded) { ----
  if (REXCVAR_GET(pd_temp_visuals_log) && (reloading || pl::LoadU32(base, pl::kLevelFrames) % 60 == 0)) {  // TEMP_VISUALS
    // The capsule's middle and its nose's direction, in the gun's own mesh units and axes.
    rico::Vec c[4];
    for (uint32_t r = 0; r < 4; ++r) c[r] = RicoLoadVec(base, capsule + r * 16);
    const auto along_z = ph::kCapsuleMiddle.z - ph::kCapsuleOrigin.z;
    const rico::Vec from_body = c[3] + c[2] * (along_z * 10.0f) - row[3];
    const float size = rico::Dot(row[0], row[0]);
    const auto in_gun = [&](rico::Vec v, float unit) {
      return rico::Vec{rico::Dot(v, row[0]), rico::Dot(v, row[1]), rico::Dot(v, row[2])} * (1.0f / (size * unit));
    };
    const rico::Vec at = in_gun(from_body, 10.0f), nose = in_gun(c[2], 1.0f);
    REXLOG_INFO("[visuals] capsule: frame {} loaded {} reloading {} shown {} at {:.2f} {:.2f} {:.2f} nose {:.2f} {:.2f} {:.2f}",
                pl::LoadU32(base, pl::kLevelFrames), loaded, reloading, shown ? pl::LoadU32(base, shown) : 9u,
                at.x + ph::kBodyOrigin.x, at.y + ph::kBodyOrigin.y, at.z + ph::kBodyOrigin.z, nose.x, nose.y, nose.z);
    for (uint32_t joint : {34u, 36u}) {  // the chamber's sides: where they are, and where their x axis points
      const rico::Vec p = in_gun(RicoLoadVec(base, matrices + joint * 64 + 48) - row[3], 10.0f);
      const rico::Vec x = in_gun(RicoLoadVec(base, matrices + joint * 64), 1.0f);
      REXLOG_INFO("[visuals] joint {}: at {:.2f} {:.2f} {:.2f} x {:.2f} {:.2f} {:.2f}", joint, p.x + ph::kBodyOrigin.x,
                  p.y + ph::kBodyOrigin.y, p.z + ph::kBodyOrigin.z, x.x, x.y, x.z);
    }
  }

// ---- src/main.cpp: in PdSlowGunRender, before:  if (full <= 0.01f || !dart_gun.known) return gdl; ----
  if (REXCVAR_GET(pd_temp_visuals_log) && pl::LoadU32(base, pl::kLevelFrames) % 20 == 0) {  // TEMP_VISUALS
    REXLOG_INFO("[visuals] Chronos: charge {:.2f}, shown {:.2f}, gun known {}, unit {:.3f}, dt {:.2f}, soul {:08X}", charge, slow::g_shown_charge, dart_gun.known, dart_gun.unit, dt, PhantomTexturesFor(base).soul);
  }

// ---- src/perfect_dark_hooks.cpp: before PdHookChamXray ----
REXCVAR_DECLARE(bool, pd_temp_visuals_plain);  // TEMP_VISUALS (main.cpp)

// ---- ... its first line ----
  if (REXCVAR_GET(pd_temp_visuals_plain)) return false;  // TEMP_VISUALS

// ---- src/perfect_dark_hooks.cpp: in the Stalker's cloak hook, before its last line (it sets the cloak) ----
  if (cham::Holds(base, r31.u32) && REXCVAR_GET(pd_temp_visuals_plain)) {  // TEMP_VISUALS: no cloak
    pd::player::StoreU32(base, at, pd::player::LoadU32(base, at) & ~uint32_t(cham::kDeviceCloakRcp120));
    return;
  }
