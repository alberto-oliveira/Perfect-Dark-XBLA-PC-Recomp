// Debug bank: the Gunfire Light (lighting mod, step 2). NOT BUILT: kept so the code can be
// recovered. Removed on the user's call after the first hands-on (2026-12-22): it was not
// visible. The flash was the BG fog turned round (start 1000, end 1000 - range / flash) in a
// warm colour, strength flash x (1000 - depth) / range; the fog depth is about 970 at 5 m,
// so at range 700 it was ~4% at 5 m, and shorter ranges (200, 80) read as a flat beige wash,
// not light. The game's own br_flash already brightens the room at each shot. Next time:
// a light in our renderer (a pass that brightens pixels near the muzzle from the depth).
//
// What it used: br_flash = s16 at room + 82 (g_Rooms 0x82629620, 140 B a room); the live fog
// env 0x825C1180 (f32 lo, hi, u8 r g b); our fog entry over Deep Sea's override (0x825C1390),
// turned on with stage 0x2B / allowoverride 1 at env_choose_and_apply; objects' FogCol at
// r9+6080..6092 (PdHookShadeAlpha). Cvars pd_light_gunfire [host], ATMO blob v3 byte 5, an F9
// row "Gunfire light"; TEMP_LIGHT pd_temp_light_gunfire_range/_rgb/_objects. Scenario
// tools/debug-bank/lighting-scenarios/light-gunfire. Last in place at 99c099f.

// ==== pd_atmosphere.h: the Gunfire Light's helpers ====

// ---- Gunfire Light (pd_light_gunfire) ------------------------------------------------
// Outside Blackout, a shot or an explosion in the player's room lights it for a moment.
// The only light we can add to walls and floors is the BG's fog (see LookOf), so the
// flash is made from it:
//   - On a stage whose fog doesn't show (most arenas, and Normal time), the fog is turned
//     round: with its start PAST its end, the blend (depth - start) / (end - start) is
//     strongest right in front and fades to nothing a few metres away, as a light near
//     the player would. Its colour is a warm, bright one.
//   - Where a fog shows (Dusk, Night, Fog, a foggy stage), the flash thins it instead,
//     as Blackout's does: what's near comes out of the fog for a moment.
// Objects (characters, guns) are blended a little toward warm white with the same flash,
// unless the game already shades them (a room with its lights off, a cloak).

// The live fog's values (the live env at 0x825C1180).
struct LiveFog {
  float lo = 1000.0f, hi = 2000.0f;
  uint8_t r = 0, g = 0, b = 0;
};

// How lit the player's room is, 0-1, from its br_flash (about 57 at a shot).
inline float GunfireFlash(int flash) { return flash <= 0 ? 0.0f : std::min(1.0f, float(flash) / 57.0f); }

// The flash's tuning (TEMP_LIGHT cvars set them while it is tuned).
struct GunfireTuning {
  float range = 700.0f;               // depth units: full light at 1000 - range, none at 1000
  uint8_t r = 255, g = 196, b = 140;  // the light's colour
  float objects = 0.15f;              // how far objects go toward warm white at full flash
  float thin = 0.2f;                  // a visible fog: how far its start moves toward its end
};
inline GunfireTuning g_gunfire_tuning;

// Is a fog visible up close on this stage? (It starts before about 5 m, depth 970: a far-only
// haze, such as a Stage Look or a light Fog On, counts as none, and the flash is the
// turned-round light; the haze comes back as the flash fades.)
inline bool FogShows(const LiveFog& f) { return f.lo < 950.0f && f.hi > f.lo; }

// This frame's fog for a flash of `flash` (0-1) over the stage's fog `base`.
inline LiveFog GunfireFog(const LiveFog& base, float flash) {
  if (flash <= 0.0f) return base;
  LiveFog out = base;
  if (FogShows(base)) {  // thin it: the start moves part of the way to the end
    out.lo = base.lo + (base.hi - base.lo) * g_gunfire_tuning.thin * flash;
    return out;
  }
  // Turned round: strength flash x (1000 - depth) / range, so 0 from 1000 on.
  const GunfireTuning& t = g_gunfire_tuning;
  out.lo = 1000.0f;
  out.hi = 1000.0f - t.range / flash;
  out.r = t.r, out.g = t.g, out.b = t.b;
  return out;
}

// ==== main.cpp: its cvars ====

REXCVAR_DEFINE_INT32(pd_light_gunfire, 0, "PerfectDark",
                     "Gunfire Light: gunfire and explosions light up the room around the player for a moment "
                     "(Blackout has its own): 0 Off, 1 On [host]")
    .range(0, 1);
// TEMP_LIGHT: the Gunfire Light's tuning, live (pd::atmo::GunfireTuning).
REXCVAR_DEFINE_DOUBLE(pd_temp_light_gunfire_range, 700.0, "PerfectDark",
                      "TEMP_LIGHT: the Gunfire Light's reach at full flash, in fog depth units (1000 = far)");
REXCVAR_DEFINE_INT32(pd_temp_light_gunfire_rgb, 0xFFC48C, "PerfectDark",
                     "TEMP_LIGHT: the Gunfire Light's colour, 0xRRGGBB");
REXCVAR_DEFINE_DOUBLE(pd_temp_light_gunfire_objects, 0.15, "PerfectDark",
                      "TEMP_LIGHT: how far objects go toward warm white at full flash (0-1)");

// ==== main.cpp: PdAtmoObjects (objects toward warm white during a flash) ====

// The objects' shade colour (FogCol at r9+6080..6092): true if written here. An
// atmosphere blends them toward its shade colour (less while gunfire lights the room);
// a darker shade the game asked for (a room with its lights off) still wins. With no
// atmosphere shade, the Gunfire Light blends them a little toward warm white, but only
// when the game asks for no shade of its own (lights off, a cloak's, the Phantom's).
// A Stage Look replaces the game's own object fog with its light shade (see below).
bool PdAtmoObjects(uint8_t* base, uint32_t r9, float game_alpha) {
  namespace pl = pd::player;
  const pd::atmo::Look& look = pd::atmo::g_look;
  if (game_alpha > g_temp_game_alpha) {  // TEMP_LIGHT: the game's own shade, the strongest seen
    g_temp_game_alpha = game_alpha;
    g_temp_game_rgb[0] = pl::LoadF32(base, r9 + 6080);
    g_temp_game_rgb[1] = pl::LoadF32(base, r9 + 6084);
    g_temp_game_rgb[2] = pl::LoadF32(base, r9 + 6088);
  }
  ++g_temp_objects;
  if (game_alpha > 0.5f) ++g_temp_objects_high;
  if (look.stage_look) {
    // With the fog on, the game shades each object toward the fog colour by its own fog
    // amount, far stronger than the walls' haze (a crate 8 m away goes solid). A Stage
    // Look puts its light shade in place of that; the game's darkness (a black shade: a
    // room with its lights off, a cloak) still comes through as it is.
    const bool game_dark = pl::LoadF32(base, r9 + 6080) <= 0.004f && pl::LoadF32(base, r9 + 6084) <= 0.004f &&
                           pl::LoadF32(base, r9 + 6088) <= 0.004f;
    const float a = look.sa * (1.0f - 0.5f * g_gunfire);
    if (game_dark && game_alpha > a) return false;
    pl::StoreF32(base, r9 + 6080, look.sr);
    pl::StoreF32(base, r9 + 6084, look.sg);
    pl::StoreF32(base, r9 + 6088, look.sb);
    pl::StoreF32(base, r9 + 6092, a);
    return true;
  }
  if (!look.shade) {
    if (g_gunfire <= 0.0f || game_alpha > 0.02f) return false;
    const pd::atmo::GunfireTuning& t = pd::atmo::g_gunfire_tuning;
    pl::StoreF32(base, r9 + 6080, t.r / 255.0f);
    pl::StoreF32(base, r9 + 6084, t.g / 255.0f);
    pl::StoreF32(base, r9 + 6088, t.b / 255.0f);
    pl::StoreF32(base, r9 + 6092, t.objects * g_gunfire);
    return true;
  }
  const float flash = look.blackout ? pd::atmo::g_flash : g_gunfire;
  const float a = look.sa * (1.0f - 0.5f * flash);
  pl::StoreF32(base, r9 + 6080, look.sr);
  pl::StoreF32(base, r9 + 6084, look.sg);
  pl::StoreF32(base, r9 + 6088, look.sb);
  pl::StoreF32(base, r9 + 6092, std::max(a, game_alpha));
  return true;
}

// ==== main.cpp: PdAtmoEnv (the fog turned on for the flash with no atmosphere) ====

// env_choose_and_apply's arguments (stage, allowoverride): with an atmosphere's fog, our
// own entry, written over Deep Sea's override entry, which multiplayer never uses. Its
// values: near, far, fog min/max (table units), r, g, b.
// With no atmosphere, the Gunfire Light also needs the fog turned on (its flash is made
// from it): our entry then gets a copy of the stage's own entry, or, for a stage with
// none, a fog that starts at the far end of the view (none to see), so the stage looks
// as it did between flashes.
void PdAtmoEnv(uint8_t* base, uint32_t& stage, uint32_t& allowoverride) {
  namespace pl = pd::player;
  const pd::atmo::Look& look = pd::atmo::g_look;
  g_gunfire_fog = false;
  if (!look.fog) {
    if (!pd::atmo::g_choice.gunfire) return;
    const uint32_t own = PdFogEntry(base, stage);
    if (own) {
      std::memcpy(base + kFogOurs + 2, base + own + 2, kFogEntrySize - 2);  // all but the stage number
    } else {
      pl::StoreS16(base, kFogOurs + 2, 15);
      pl::StoreS16(base, kFogOurs + 4, 20000);
      pl::StoreS16(base, kFogOurs + 12, 1000);
      pl::StoreS16(base, kFogOurs + 14, 3000);
      base[kFogOurs + 16] = base[kFogOurs + 17] = base[kFogOurs + 18] = 0;
    }
    REXLOG_INFO("[light] gunfire light: fog turned on for stage 0x{:02X} ({})", stage,
                own ? "a copy of its own entry" : "it has no fog entry: none to see");
    stage = 0x2B;
    allowoverride = 1;
    g_gunfire_fog = true;
    return;
  }
  pl::StoreS16(base, kFogOurs + 2, 15);
  pl::StoreS16(base, kFogOurs + 4, 20000);
  pl::StoreS16(base, kFogOurs + 12, pd::atmo::TableFog(look.fog_lo));
  pl::StoreS16(base, kFogOurs + 14, pd::atmo::TableFog(look.fog_hi));
  base[kFogOurs + 16] = look.r;
  base[kFogOurs + 17] = look.g;
  base[kFogOurs + 18] = look.b;
  stage = 0x2B;
  allowoverride = 1;
}

// ==== main.cpp: PdAtmoTick (the flash made from the live fog) ====

// Once a frame in a match: the fog in the live env. Our fog entry, chosen at level load,
// turns the stage's fog on, but stages turn its values into live ones differently (Villa
// halves the distance to 1000, Complex keeps them), so the live values are written here,
// in their own units. Gunfire in the player's room lights it: Blackout thins its fog; the
// Gunfire Light makes a flash of light from the fog (pd::atmo::GunfireFog).
void PdAtmoTick(uint8_t* base) {
  namespace pl = pd::player;
  namespace atmo = pd::atmo;
  atmo::g_flash = 0.0f;
  g_gunfire = 0.0f;
  const atmo::Look& look = atmo::g_look;
  if ((!look.fog && !g_gunfire_fog) || pl::LoadU32(base, pl::kGVars + 1336) == 0) return;
  ++g_light_frame;
  // TEMP_LIGHT: the tuning from its cvars.
  if (look.stage_look && g_look_line) {  // TEMP_LIGHT: a Stage Look's tuning, over its line
    atmo::Look& k = atmo::g_look;
    k = atmo::LookOfStage(*g_look_line);
    const int rgb = REXCVAR_GET(pd_temp_light_look_rgb);
    if (rgb >= 0) {
      k.r = uint8_t(rgb >> 16), k.g = uint8_t(rgb >> 8), k.b = uint8_t(rgb);
      k.sr = k.r / 255.0f, k.sg = k.g / 255.0f, k.sb = k.b / 255.0f;
    }
    if (REXCVAR_GET(pd_temp_light_look_lo) >= 0.0) k.fog_lo = float(REXCVAR_GET(pd_temp_light_look_lo));
    if (REXCVAR_GET(pd_temp_light_look_hi) >= 0.0) k.fog_hi = float(REXCVAR_GET(pd_temp_light_look_hi));
    if (REXCVAR_GET(pd_temp_light_look_shade) >= 0.0) {
      k.sa = float(REXCVAR_GET(pd_temp_light_look_shade));
      k.shade = k.sa > 0.0f;
    }
  }
  atmo::GunfireTuning& t = atmo::g_gunfire_tuning;
  t.range = float(std::clamp(REXCVAR_GET(pd_temp_light_gunfire_range), 50.0, 2000.0));
  const uint32_t rgb = uint32_t(REXCVAR_GET(pd_temp_light_gunfire_rgb));
  t.r = uint8_t(rgb >> 16), t.g = uint8_t(rgb >> 8), t.b = uint8_t(rgb);
  t.objects = float(std::clamp(REXCVAR_GET(pd_temp_light_gunfire_objects), 0.0, 1.0));

  // The fog with no flash: the atmosphere's, or the stage's own (read once, as the game set it).
  atmo::LiveFog fog;
  if (look.fog) {
    fog.lo = look.fog_lo, fog.hi = look.fog_hi, fog.r = look.r, fog.g = look.g, fog.b = look.b;
  } else {
    if (!g_stage_fog_known) {
      g_stage_fog.lo = pl::LoadF32(base, kLiveEnv);
      g_stage_fog.hi = pl::LoadF32(base, kLiveEnv + 4);
      g_stage_fog.r = base[kLiveEnv + 8], g_stage_fog.g = base[kLiveEnv + 9], g_stage_fog.b = base[kLiveEnv + 10];
      g_stage_fog_known = true;
      REXLOG_INFO("[light] the stage's own fog: {:.1f}..{:.1f} rgb {} {} {} ({})", g_stage_fog.lo, g_stage_fog.hi,
                  g_stage_fog.r, g_stage_fog.g, g_stage_fog.b, atmo::FogShows(g_stage_fog) ? "it shows" : "none to see");
    }
    fog = g_stage_fog;
  }
  int16_t room = -1;
  const int flash = PdPlayerRoomFlash(base, &room);
  if (look.blackout) {
    // While the player's room is lit by gunfire, the fog starts further away.
    atmo::g_flash = atmo::FlashLight(flash);
    fog.lo = look.fog_lo + (look.fog_hi - look.fog_lo) * atmo::g_flash * 0.5f;
  } else if (atmo::g_choice.gunfire) {
    g_gunfire = atmo::GunfireFlash(flash);
    fog = atmo::GunfireFog(fog, g_gunfire);
  }
  pl::StoreF32(base, kLiveEnv, fog.lo);
  pl::StoreF32(base, kLiveEnv + 4, fog.hi);
  base[kLiveEnv + 8] = fog.r;
  base[kLiveEnv + 9] = fog.g;
  base[kLiveEnv + 10] = fog.b;
  // TEMP_LIGHT: a line when a flash starts (a new shot), at most every 15 frames.
  if (flash > g_light_prev_flash && g_light_frame - g_light_logged >= 15) {
    g_light_logged = g_light_frame;
    REXLOG_INFO("[light] flash: room {} br_flash {} -> {:.2f}, fog {:.1f}..{:.1f} rgb {} {} {}", room, flash,
                look.blackout ? atmo::g_flash : g_gunfire, fog.lo, fog.hi, fog.r, fog.g, fog.b);
  }
  g_light_prev_flash = flash;
  // TEMP_LIGHT: every 2 s, the fog written and the highest shade the game asked for objects.
  if (g_light_frame % 120 == 0) {
    REXLOG_INFO("[light] tick: fog {:.1f}..{:.1f} rgb {} {} {}, shade {} {:.2f}, game shade max {:.2f} rgb {:.2f} {:.2f} "
                "{:.2f}, objects {} ({} over 0.5)",
                fog.lo, fog.hi, fog.r, fog.g, fog.b, look.shade ? "on" : "off", look.sa, g_temp_game_alpha,
                g_temp_game_rgb[0], g_temp_game_rgb[1], g_temp_game_rgb[2], g_temp_objects, g_temp_objects_high);
    g_temp_game_alpha = 0.0f;
    g_temp_objects = g_temp_objects_high = 0;
  }
}
