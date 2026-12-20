// Debug code of the arena refresh (branch arena-refresh, worktree pd-wt; src/main.cpp,
// src/perfect_dark_hooks.cpp, perfect_dark_config.toml). Not built; kept only so the code
// can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Arena refresh: move the TEMP_ATMO debug code to the debug bank").
//
// What for (step 4, the atmosphere probes; findings in docs/research/stage-files.md
// "Atmosphere"):
// - pd_temp_atmo_bright: scale of the rooms' settled brightness (PdHookRoomBrightness).
//   Darkens only the rooms' lighting, not the vertex-coloured BG much; kept for Blackout
//   (scale 0.1, now in PdAtmoBrightness).
// - pd_temp_atmo_tint + PdHookTempAtmoTint (0x82151AA0, r31): per-channel scale of the
//   room's N64 Lights1 in lights_set_for_room. No visible effect on the remastered BG.
// - pd_temp_atmo_obj: the objects' shade colour (FogCol r,g,b,a at r9+6080..6092).
// - pd_temp_atmo_roomcol (PdTempAtmoRoomColourTick): every room's colour floats
//   (room+116/120/124). No visible effect.
// - pd_temp_atmo_sky: a donor stage's skybox (PdMapSky); late on it won over the preset's
//   sky, to compare night skies (scenario night-sky).
// - pd_temp_atmo_env / pd_temp_atmo_fog: env_choose_and_apply with a donor stage, or our
//   own fog entry written over Deep Sea's override entry (the lever that works; kept as
//   PdAtmoEnv / PdHookAtmoEnv).
// - pd_temp_atmo_live (PdTempAtmoLiveTick): the live env (0x825C1180) written every frame,
//   with the first Blackout gunfire thinning.
// The hook PdHookTempAtmoEnv (0x820DCE2C) stays, renamed PdHookAtmoEnv.
// The scenarios that used these (atmo-probe, atmo-live, atmo-flash, night-sky,
// villa-roof-probe, arena-mods-look) are in tools/debug-bank/arena-refresh-scenarios/.

// ==== src/main.cpp (the block as it was, real atmosphere code included) ====

// ---- TEMP_ATMO: atmosphere probes (arena refresh step 4) ------------------------------
// Go/no-go checks for the map atmospheres; replaced by pd_atmosphere.h in step 5.
REXCVAR_DEFINE_DOUBLE(pd_temp_atmo_bright, 1.0, "PerfectDark",
                      "TEMP_ATMO: scale of the rooms' settled brightness (gunfire flash kept)");
REXCVAR_DEFINE_STRING(pd_temp_atmo_tint, "", "PerfectDark", "TEMP_ATMO: r,g,b scales of the room lights");
REXCVAR_DEFINE_STRING(pd_temp_atmo_obj, "", "PerfectDark",
                      "TEMP_ATMO: r,g,b,a written as the objects' shade colour (FogCol)");
REXCVAR_DEFINE_INT32(pd_temp_atmo_sky, 0, "PerfectDark", "TEMP_ATMO: donor stage for the skybox (0 = own)");
REXCVAR_DEFINE_INT32(pd_temp_atmo_env, 0, "PerfectDark", "TEMP_ATMO: donor stage for the env/fog (0 = own)");

constexpr uint32_t kRoomsPtr = 0x82629620;  // g_Rooms (sub_82151418: lis -32157, lwz -27104)
constexpr uint32_t kRoomSize = 140;
constexpr uint32_t kRoomSettled = 75;  // u8 br_settled_regional
constexpr uint32_t kRoomFlash = 82;    // s16 br_flash (gunfire, explosions)

// lights_set_for_room's brightness (r3) for room `room`: the settled part scaled, the
// flash kept, then the dark-room floor (scaled the same way).
uint32_t PdTempAtmoBrightness(uint8_t* base, uint32_t brightness, int32_t room) {
  // Blackout (pd_atmosphere.h): the settled light of every room down to a tenth.
  const double scale = pd::atmo::g_look.blackout ? 0.1 : REXCVAR_GET(pd_temp_atmo_bright);
  if (scale == 1.0 || room < 0) return PdRoomBrightnessFloor(brightness);
  const uint32_t rooms = pd::player::LoadU32(base, kRoomsPtr);
  if (!rooms) return PdRoomBrightnessFloor(brightness);
  const int settled = base[rooms + uint32_t(room) * kRoomSize + kRoomSettled];
  int br = int(brightness & 0xFF) - int(settled * (1.0 - scale) + 0.5);
  const int floor = int(REXCVAR_GET(pd_dark_room_visibility) * 255.0 * scale + 0.5);
  if (br < floor) br = floor;
  if (br > 255) br = 255;
  static uint32_t logged = 0;
  if (logged < 4 && room > 0) {
    ++logged;
    REXLOG_INFO("[atmo] TEMP room {}: brightness {} (settled {}, flash {}) -> {}", room, brightness & 0xFF, settled,
                pd::player::LoadS16(base, rooms + uint32_t(room) * kRoomSize + kRoomFlash), br);
  }
  return uint32_t(br);
}

// The room's Lights1 (r31 of lights_set_for_room, before it is handed on): ambient
// bytes 0-2/4-6, diffuse 8-10/12-14, each channel scaled.
void PdTempAtmoTint(uint8_t* base, uint32_t lights) {
  const std::string t = REXCVAR_GET(pd_temp_atmo_tint);
  float k[3];
  if (t.empty() || std::sscanf(t.c_str(), "%f,%f,%f", &k[0], &k[1], &k[2]) != 3) return;
  for (uint32_t off : {0u, 4u, 8u, 12u}) {
    for (uint32_t c = 0; c < 3; ++c) {
      const float v = base[lights + off + c] * k[c];
      base[lights + off + c] = uint8_t(v > 255.0f ? 255.0f : v);
    }
  }
}

// The objects' shade colour (FogCol at r9+6080..6092): true if written here. An
// atmosphere blends them toward its shade colour (Blackout: less while gunfire lights the
// room); a darker shade the game asked for (a room with its lights off) still wins.
bool PdTempAtmoObjects(uint8_t* base, uint32_t r9, float game_alpha) {
  const pd::atmo::Look& look = pd::atmo::g_look;
  if (look.shade) {
    const float a = look.blackout ? look.sa * (1.0f - 0.5f * pd::atmo::g_flash) : look.sa;
    pd::player::StoreF32(base, r9 + 6080, look.sr);
    pd::player::StoreF32(base, r9 + 6084, look.sg);
    pd::player::StoreF32(base, r9 + 6088, look.sb);
    pd::player::StoreF32(base, r9 + 6092, std::max(a, game_alpha));
    return true;
  }
  const std::string t = REXCVAR_GET(pd_temp_atmo_obj);
  float c[4];
  if (t.empty() || std::sscanf(t.c_str(), "%f,%f,%f,%f", &c[0], &c[1], &c[2], &c[3]) != 4) return false;
  for (int i = 0; i < 4; ++i) pd::player::StoreF32(base, r9 + 6080 + 4 * i, c[i]);
  return true;
}

REXCVAR_DEFINE_STRING(pd_temp_atmo_roomcol, "", "PerfectDark",
                      "TEMP_ATMO: r,g,b scales of every room's colour floats (room+116/120/124)");

// Once a frame: every room's colour floats (lights_tick, sub_821529D8, stores the
// room brightness there) scaled from the values first seen; the originals logged once.
void PdTempAtmoRoomColourTick(uint8_t* base) {
  namespace pl = pd::player;
  static std::vector<std::array<float, 3>> seen;
  static uint32_t seen_rooms_ptr = 0;
  const uint32_t rooms = pl::LoadU32(base, kRoomsPtr);
  const int32_t count = int32_t(pl::LoadU32(base, pl::kGVars + 1244));
  if (!rooms || count <= 0 || count > 1000 || pl::LoadU32(base, pl::kGVars + 1336) == 0) {
    seen.clear();
    return;
  }
  if (rooms != seen_rooms_ptr || int32_t(seen.size()) != count) {
    seen_rooms_ptr = rooms;
    seen.assign(size_t(count), {-1.0f, -1.0f, -1.0f});
  }
  const std::string t = REXCVAR_GET(pd_temp_atmo_roomcol);
  float k[3] = {1, 1, 1};
  const bool on = !t.empty() && std::sscanf(t.c_str(), "%f,%f,%f", &k[0], &k[1], &k[2]) == 3;
  static bool logged = false;
  for (int32_t r = 1; r < count; ++r) {
    const uint32_t a = rooms + uint32_t(r) * kRoomSize + 116;
    if (seen[r][0] < 0.0f || !on) {  // off: follow the game's own values
      for (int c = 0; c < 3; ++c) seen[r][c] = pl::LoadF32(base, a + 4 * c);
    }
    if (on) {
      for (int c = 0; c < 3; ++c) pl::StoreF32(base, a + 4 * c, seen[r][c] * k[c]);
    }
  }
  if (!logged && count > 5) {
    logged = true;
    REXLOG_INFO("[atmo] TEMP {} rooms; colour floats of rooms 1-5: {:.3f} {:.3f} {:.3f} {:.3f} {:.3f}", count,
                seen[1][0], seen[2][0], seen[3][0], seen[4][0], seen[5][0]);
  }
}

REXCVAR_DEFINE_STRING(pd_temp_atmo_fog, "", "PerfectDark",
                      "TEMP_ATMO: near,far,fogmin,fogmax,r,g,b: our own fog entry at level load");
REXCVAR_DEFINE_STRING(pd_temp_atmo_live, "", "PerfectDark",
                      "TEMP_ATMO: fogmin,fogmax (floats),r,g,b written every frame into the live env");

constexpr uint32_t kFogTable = 0x825C1288;              // envtype1[44 B], s16 stage first
constexpr uint32_t kFogOurs = kFogTable + 44 * 6;       // Deep Sea's override entry (stage 0x3AF)
constexpr uint32_t kLiveEnv = 0x825C1180;

bool PdTempParseFog(std::string t, int v[7]) {
  std::replace(t.begin(), t.end(), ':', ',');  // -Vars values can't hold commas
  return !t.empty() && std::sscanf(t.c_str(), "%d,%d,%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
                                   &v[6]) == 7;
}
void PdTempWriteFog(uint8_t* base, uint32_t e, const int v[7]) {
  pd::player::StoreS16(base, e + 2, int16_t(v[0]));
  pd::player::StoreS16(base, e + 4, int16_t(v[1]));
  pd::player::StoreS16(base, e + 12, int16_t(v[2]));
  pd::player::StoreS16(base, e + 14, int16_t(v[3]));
  base[e + 16] = uint8_t(v[4]);
  base[e + 17] = uint8_t(v[5]);
  base[e + 18] = uint8_t(v[6]);
}

// env_choose_and_apply's arguments: our own fog entry (pd_temp_atmo_fog), else a donor stage.
void PdTempAtmoEnv(uint8_t* base, uint32_t& stage, uint32_t& allowoverride) {
  const pd::atmo::Look& look = pd::atmo::g_look;
  if (look.fog) {
    // The atmosphere's fog, in place of the stage's (env_choose_and_apply picks our entry).
    const int v[7] = {15, 20000, pd::atmo::TableFog(look.fog_lo), pd::atmo::TableFog(look.fog_hi), look.r, look.g,
                      look.b};
    PdTempWriteFog(base, kFogOurs, v);
    stage = 0x2B;
    allowoverride = 1;
    return;
  }
  int v[7];
  if (PdTempParseFog(REXCVAR_GET(pd_temp_atmo_fog), v)) {
    PdTempWriteFog(base, kFogOurs, v);
    REXLOG_INFO("[atmo] TEMP own fog for stage 0x{:02X}: near {} far {} fog {}..{} colour {:02X}{:02X}{:02X}", stage,
                v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
    stage = 0x2B;
    allowoverride = 1;
    return;
  }
  const int32_t donor = REXCVAR_GET(pd_temp_atmo_env);
  if (donor <= 0) return;
  REXLOG_INFO("[atmo] TEMP env of stage 0x{:02X} instead of 0x{:02X}", donor, stage);
  stage = uint32_t(donor);
}

// Once a frame: the live env overwritten (does the renderer read it every frame?).
// The live env's layout (peeked): +0/+4 f32 fog min/max ((table value + 1000) / 2),
// +8 u8 r, g, b.
// Once a frame in a match: the atmosphere's fog in the live env. Our fog entry, chosen at
// level load, turns the stage's fog on, but stages turn its values into live ones
// differently (Villa halves the distance to 1000, Complex keeps them), so the live values
// are written here, in their own units. Blackout: gunfire in the player's room thins it.
void PdAtmoTick(uint8_t* base) {
  namespace pl = pd::player;
  pd::atmo::g_flash = 0.0f;
  const pd::atmo::Look& look = pd::atmo::g_look;
  if (!look.fog || pl::LoadU32(base, pl::kGVars + 1336) == 0) return;
  pl::StoreF32(base, kLiveEnv + 4, look.fog_hi);
  base[kLiveEnv + 8] = look.r;
  base[kLiveEnv + 9] = look.g;
  base[kLiveEnv + 10] = look.b;
  if (!look.blackout) {
    pl::StoreF32(base, kLiveEnv, look.fog_lo);
    return;
  }
  const uint32_t prop = pl::PropOf(base, pl::Player(base, 0));
  const uint32_t rooms = pl::LoadU32(base, kRoomsPtr);
  int flash = 0;
  if (prop && rooms) {
    const int16_t room = pl::LoadS16(base, prop + pl::kPropRooms);
    if (room > 0) flash = pl::LoadS16(base, rooms + uint32_t(room) * kRoomSize + kRoomFlash);
  }
  // While the player's room is lit by gunfire, the fog starts further away.
  pd::atmo::g_flash = pd::atmo::FlashLight(flash);
  pl::StoreF32(base, kLiveEnv, look.fog_lo + (look.fog_hi - look.fog_lo) * pd::atmo::g_flash * 0.5f);
}

void PdTempAtmoLiveTick(uint8_t* base) {
  std::string t = REXCVAR_GET(pd_temp_atmo_live);
  std::replace(t.begin(), t.end(), ':', ',');
  float lo, hi;
  int r, g, b;
  if (t.empty() || std::sscanf(t.c_str(), "%f,%f,%d,%d,%d", &lo, &hi, &r, &g, &b) != 5) return;
  // Blackout's gunfire light: the flash of the player's room (br_flash) thins the fog.
  namespace pl = pd::player;
  const uint32_t prop = pl::PropOf(base, pl::Player(base, 0));
  const uint32_t rooms = pl::LoadU32(base, kRoomsPtr);
  if (prop && rooms) {
    const int16_t room = pl::LoadS16(base, prop + pl::kPropRooms);
    if (room > 0) {
      const int flash = pl::LoadS16(base, rooms + uint32_t(room) * kRoomSize + kRoomFlash);
      if (flash > 0) {
        const float k = std::fmin(1.0f, float(flash) / 64.0f);
        lo += (hi - lo) * k * 0.9f;
        static uint32_t logged = 0;
        if (logged++ < 20) REXLOG_INFO("[atmo] TEMP room {} flash {}: fog min {:.0f}", room, flash, lo);
      }
    }
  }
  pd::player::StoreF32(base, kLiveEnv, lo);
  pd::player::StoreF32(base, kLiveEnv + 4, hi);
  base[kLiveEnv + 8] = uint8_t(r);
  base[kLiveEnv + 9] = uint8_t(g);
  base[kLiveEnv + 10] = uint8_t(b);
}


// ==== src/perfect_dark_hooks.cpp ====

// r29 = the room (lights_set_for_room's second argument).
void PdHookRoomBrightness(PPCRegister& r3, PPCRegister& r29) {
  r3.u64 = PdTempAtmoBrightness(HookBase(), r3.u32, int16_t(r29.u32));
}

// TEMP_ATMO: before lights_set_for_room hands its Lights1 (r31) on.
void PdHookTempAtmoTint(PPCRegister& r31) { PdTempAtmoTint(HookBase(), r31.u32); }

// TEMP_ATMO: env_choose_and_apply (sub_820DCE20), before `mr r31,r3`: r3 = the stage,
// r4 = allowoverride (the table's stage + 900 entries first).
void PdHookTempAtmoEnv(PPCRegister& r3, PPCRegister& r4) {
  uint32_t stage = r3.u32, over = r4.u32;
  PdTempAtmoEnv(HookBase(), stage, over);
  r3.u64 = stage;
  r4.u64 = over;
}


// ==== perfect_dark_config.toml ====
/*
# TEMP_ATMO (arena refresh step 4): the room lights' colour, before lights_set_for_room
# hands its Lights1 (r31) on; the env/fog donor at env_choose_and_apply's `mr r31,r3`.
[[midasm_hook]]
address = 0x82151AA0
name = "PdHookTempAtmoTint"
registers = ["r31"]

[[midasm_hook]]
address = 0x820DCE2C
name = "PdHookTempAtmoEnv"
registers = ["r3", "r4"]

*/
