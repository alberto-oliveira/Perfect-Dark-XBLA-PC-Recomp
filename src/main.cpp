// perfect_dark - ReXGlue Recompiled Project

#include "generated/default/perfect_dark_init.h"

#include "perfect_dark_app.h"
#include "pd_weapons.h"  // more multiplayer weapons, shuffled weapon spawns
#include "pd_stages.h"   // the solo mission stages as Combat Simulator arenas
#include "pd_game_fixes.h"
#include "pd_stage_layouts.h"  // their hand-picked spawn and weapon pads
#include "pd_crossbow.h"  // the detonator crossbow
#include "pd_custom_weapons.h"  // new weapons under borrowed weapon numbers
#include "pd_ricochet.h"        // geometry of a shot: reflections, walls, bodies
#include "pd_shredder.h"        // the Shredder
#include "pd_dart.h"            // the Charge Dart Rifle
#include "pd_riposte.h"         // the Riposte
#include "pd_psg.h"             // the PSG
#include "pd_fence.h"           // the Thunder Fence
#include "pd_glass.h"           // panes of glass between two points
#include "pd_scorpion.h"        // the Scorpion
#include "pd_pulsar.h"          // the orb launcher
#include "pd_gas.h"             // the gas weapon
#include "pd_hydra.h"           // the Hydra
#include "pd_slow.h"            // the Slow Gun
#include "pd_chameleon.h"       // the Chameleon
#include "pd_swap.h"            // the Swap Mine
#include "pd_sniper.h"          // the sniper
#include "pd_phantom.h"         // the Phantom and its Wraith Hands
#include "pd_weapon_tuning.h"   // the custom weapons' power, fire rate and clip
#include "pd_player.h"  // the local player, for test scripts
#include "pd_chr.h"     // simulants
#include "pd_file_override.h"  // custom gun models: loose files over packed ones
#include "pd_perfect_heads.h"  // character customization: photo faces
#include "pd_outfits.h"         // character customization: custom outfits
#include "pd_custom_maps.h"     // custom maps: new stages in free test slots
#include "pd_map_mechanics.h"   // custom maps: teleporters, jump pads, zones
#include "pd_sims.h"            // simulant behaviours
#include "pd_ragdoll.h"         // ragdolls
#include "pd_mod_menu.h"        // the mod menu: the settings changed in game
#include "pd_sim_profiles.h"    // character customization: per-simulant switches
#include "pd_net_msg.h"         // the custom network message
#include "pd_drone.h"           // the Drone
#include <psapi.h>
#include "pd_flight_recorder.h" // what a copy saw of an unattended test match
#include "pd_gemini.h"          // Gemini
#include "pd_atmosphere.h"      // map atmospheres: Dusk, Night, Blackout, Fog
#include "pd_lighting.h"        // lighting: ambient occlusion (renderer settings)

#include <bit>
#include <rex/chrono/clock.h>
#include <rex/diag_timing.h>
#include <rex/system/kernel_state.h>
#include <rex/system/thread_state.h>

#include <dbghelp.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <csignal>
#include <map>
#include <filesystem>
#include <random>
#include <set>
#include <thread>
#include <vector>

#pragma comment(lib, "dbghelp.lib")

// Developer F-key diagnostics (see PerfectDarkInputTracker::OnDraw). Players
// never need these; set pd_dev_hotkeys = true in perfect_dark.toml to enable.
REXCVAR_DEFINE_BOOL(pd_dev_hotkeys, false, "PerfectDark",
                    "Enable developer diagnostic hotkeys (F1, F2, F5, F6, F8, F10-F12, End)");
REXCVAR_DEFINE_BOOL(pd_frame_stats, false, "PerfectDark",
                    "Log presented frame rate and slow frames every five seconds (developer "
                    "aid for performance work)");

// Setup extras (Install-PerfectDark.ps1). Each is read by patched game code:
// cheatIsUnlocked in generated/default/perfect_dark_recomp.7.cpp, the
// multiplayer feature check, and PerfectDarkApp::TickStoryComplete.
REXCVAR_DEFINE_BOOL(pd_unlock_all_cheats, false, "PerfectDark",
                    "Every cheat is available in the Cheats menu (each still has to be switched "
                    "on)");
REXCVAR_DEFINE_BOOL(pd_story_complete, false, "PerfectDark",
                    "Mark every solo mission complete on every difficulty, unlocking the "
                    "special missions and Perfect Dark difficulty (missions keep any real best "
                    "time)");
REXCVAR_DEFINE_BOOL(pd_unlock_all_multiplayer, false, "PerfectDark",
                    "Unlock every Combat Simulator arena, weapon, character and option");
// The launcher's "Auto-Aim on" extra (HANDOVER 4az). The port starts new and default
// control settings with Auto-Aim off (PdHookAutoAimOff*); this keeps the Xbox's on.
// Settings a player already has are not changed: Player Setup > Control sets those.
REXCVAR_DEFINE_BOOL(pd_default_auto_aim, false, "PerfectDark",
                    "New and default control settings start with Auto-Aim on");

// Settings > Video > Render Scale (PerfectDarkApp::OnPreSetup, HANDOVER 4ai).
REXCVAR_DEFINE_STRING(pd_render_scale, "1", "PerfectDark",
                      "Internal rendering sharpness: 1, 2 or 3 times the Xbox's 1280 x 720; "
                      "applied when the game starts (an old \"auto\" is 1)")
    .allowed({"1", "2", "3", "auto"});

// Settings > Video > Aspect Ratio (PerfectDarkApp::ApplyAspectRatioIndex, HANDOVER 4ay).
// The game still has the N64's screen-ratio switch (optionsGetScreenRatio,
// sub_821DC2E0): every view's aspect is its width over its height times 0.75,
// and times 4/3 again when the ratio is 16:9, which the Xbox version always
// returns. For 4:3 the hook answers "normal", so the 3D view gets the N64's
// 4:3 field of view, and the SDK presenter shows the 16:9 frame squeezed to a
// 4:3 box with bars at the sides (present_aspect_ratio). Both apply at once.
REXCVAR_DEFINE_STRING(pd_aspect_ratio, "16:9", "PerfectDark",
                      "Picture shape: 16:9 (the Xbox version) or 4:3 (the N64's field of view, "
                      "with bars at the sides)")
    .allowed({"16:9", "4:3"});

bool PdAspect43() {
  return REXCVAR_GET(pd_aspect_ratio) == "4:3";
}

// Which one-time updates of an older release's perfect_dark.toml this file
// has had (PerfectDarkApp::MigrateSettings, HANDOVER 4ak).
REXCVAR_DEFINE_INT32(pd_settings_revision, 0, "PerfectDark",
                     "Which one-time updates of older settings this file has had (set by the "
                     "game; leave it alone)");

REXCVAR_DEFINE_DOUBLE(pd_dark_room_visibility, 0.37, "PerfectDark",
                      "How much of a room stays visible with its lights switched off: 0 is "
                      "fully black (original), 0.37 dark but visible")
    .range(0.0, 0.6);
REXCVAR_DEFINE_DOUBLE(pd_dark_room_object_visibility, 0.03, "PerfectDark",
                      "How much of their colour objects, characters and your gun keep in a room "
                      "with its lights switched off: 0.03 leaves them almost black, as the user "
                      "chose, 1 leaves them fully lit")
    .range(0.0, 0.6);

// Dark rooms, kept as two settings because they are two different things in
// the game. Objects, characters and weapons are darkened by the shade alpha
// (PdShadeAlpha, perfect_dark_recomp.13.cpp), capped at 1 - object visibility.
// Walls and floors are lit by lights_set_for_room (sub_821519C8) from the
// room's brightness, 0-255, with lit rooms far above this floor: raised to at
// least room visibility x 255.
float PdDarkRoomVisibility() {
  return float(REXCVAR_GET(pd_dark_room_visibility));
}

float PdDarkRoomObjectVisibility() {
  return float(REXCVAR_GET(pd_dark_room_object_visibility));
}

uint32_t PdRoomBrightnessFloor(uint32_t brightness) {
  const uint32_t value = brightness & 0xFF;
  const uint32_t floor = uint32_t(REXCVAR_GET(pd_dark_room_visibility) * 255.0 + 0.5);
  return value < floor ? floor : value;
}

// ---- Map atmospheres (pd_atmosphere.h) --------------------------------------------------
REXCVAR_DEFINE_INT32(pd_atmo_time, 0, "PerfectDark",
                     "Arena atmosphere, time of day: 0 Normal, 1 Dusk, 2 Night, 3 Random [host]")
    .range(0, 3);
REXCVAR_DEFINE_INT32(pd_atmo_lights, 0, "PerfectDark",
                     "Arena atmosphere, lights: 0 Normal, 1 Blackout (lit by gunfire), 2 Random [host]")
    .range(0, 2);
REXCVAR_DEFINE_INT32(pd_atmo_fog, 0, "PerfectDark", "Arena atmosphere, fog: 0 Off, 1 On, 2 Random [host]")
    .range(0, 2);
REXCVAR_DEFINE_INT32(pd_atmo_fog_amount, 60, "PerfectDark",
                     "Arena atmosphere, how thick the fog is when it is on, %: 100 the heaviest, 10 a light "
                     "haze, in steps of 10 [host]")
    .range(10, 100);
REXCVAR_DEFINE_INT32(pd_light_looks, 0, "PerfectDark",
                     "Stage Looks: 0 Classic, 1 Enhanced (each arena gets a far haze in its sky's colour; only "
                     "with no atmosphere on) [host]")
    .range(0, 1);
REXCVAR_DEFINE_INT32(pd_light_ao, 0, "PerfectDark",
                     "Ambient Occlusion: corners and the ground under things darkened a little: 0 Off, 1 Low, "
                     "2 High (this PC only)")
    .range(0, 2);

// ---- Map atmospheres: the game side (pd_atmosphere.h) -------------------------------

constexpr uint32_t kRoomsPtr = 0x82629620;  // g_Rooms (sub_82151418: lis -32157, lwz -27104)
constexpr uint32_t kRoomSize = 140;
constexpr uint32_t kRoomSettled = 75;  // u8 br_settled_regional
constexpr uint32_t kRoomFlash = 82;    // s16 br_flash (gunfire, explosions)

// lights_set_for_room's brightness (r3) for room `room`, then the dark-room floor. Under
// Blackout the settled part (the room's own lights) goes down to a tenth, and the floor
// with it; the flash (gunfire, explosions) is kept.
uint32_t PdAtmoBrightness(uint8_t* base, uint32_t brightness, int32_t room) {
  if (!pd::atmo::g_look.blackout || room < 0) return PdRoomBrightnessFloor(brightness);
  constexpr double kScale = 0.1;
  const uint32_t rooms = pd::player::LoadU32(base, kRoomsPtr);
  if (!rooms) return PdRoomBrightnessFloor(brightness);
  const int settled = base[rooms + uint32_t(room) * kRoomSize + kRoomSettled];
  int br = int(brightness & 0xFF) - int(settled * (1.0 - kScale) + 0.5);
  const int floor = int(REXCVAR_GET(pd_dark_room_visibility) * 255.0 * kScale + 0.5);
  if (br < floor) br = floor;
  if (br > 255) br = 255;
  return uint32_t(br);
}

// The objects' shade colour (FogCol at r9+6080..6092): true if written here. An
// atmosphere blends them toward its shade colour (Blackout: less while gunfire lights the
// room); a darker shade the game asked for (a room with its lights off) still wins.
// A Stage Look replaces the game's own object fog with its light shade (see below).
bool PdAtmoObjects(uint8_t* base, uint32_t r9, float game_alpha) {
  namespace pl = pd::player;
  const pd::atmo::Look& look = pd::atmo::g_look;
  if (look.stage_look) {
    // With the fog on, the game shades each object toward the fog colour by its own fog
    // amount, far stronger than the walls' haze (a crate 8 m away goes solid). A Stage
    // Look puts its light shade in place of that; the game's darkness (a black shade: a
    // room with its lights off, a cloak) still comes through as it is.
    const bool game_dark = pl::LoadF32(base, r9 + 6080) <= 0.004f && pl::LoadF32(base, r9 + 6084) <= 0.004f &&
                           pl::LoadF32(base, r9 + 6088) <= 0.004f;
    const float a = look.sa;
    if (game_dark && game_alpha > a) return false;
    pl::StoreF32(base, r9 + 6080, look.sr);
    pl::StoreF32(base, r9 + 6084, look.sg);
    pl::StoreF32(base, r9 + 6088, look.sb);
    pl::StoreF32(base, r9 + 6092, a);
    return true;
  }
  if (!look.shade) return false;
  const float a = look.blackout ? look.sa * (1.0f - 0.5f * pd::atmo::g_flash) : look.sa;
  pl::StoreF32(base, r9 + 6080, look.sr);
  pl::StoreF32(base, r9 + 6084, look.sg);
  pl::StoreF32(base, r9 + 6088, look.sb);
  pl::StoreF32(base, r9 + 6092, std::max(a, game_alpha));
  return true;
}

constexpr uint32_t kFogTable = 0x825C1288;         // envtype1[44 B], s16 stage first
constexpr uint32_t kFogEntrySize = 44;
constexpr uint32_t kFogOurs = kFogTable + 44 * 6;  // Deep Sea's override entry (stage 0x3AF)
constexpr uint32_t kLiveEnv = 0x825C1180;          // f32 fog min/max at +0/+4, u8 r, g, b at +8

// The fog table's entry for a stage, 0 if it has none. The table ends with the default
// entry (stage -1: no fog), which env_choose_and_apply falls back to.
uint32_t PdFogEntry(uint8_t* base, uint32_t stage) {
  for (uint32_t i = 0; i < 96; ++i) {
    const uint32_t entry = kFogTable + i * kFogEntrySize;
    const int16_t s = pd::player::LoadS16(base, entry);
    if (s == -1) return 0;
    if (uint32_t(s) == stage) return entry;
  }
  return 0;
}

// env_choose_and_apply's arguments (stage, allowoverride): with an atmosphere's fog, our
// own entry, written over Deep Sea's override entry, which multiplayer never uses. Its
// values: near, far, fog min/max (table units), r, g, b.
void PdAtmoEnv(uint8_t* base, uint32_t& stage, uint32_t& allowoverride) {
  namespace pl = pd::player;
  const pd::atmo::Look& look = pd::atmo::g_look;
  if (!look.fog) return;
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

// The br_flash of the player's room (0 if unknown).
int PdPlayerRoomFlash(uint8_t* base) {
  namespace pl = pd::player;
  const uint32_t prop = pl::PropOf(base, pl::Player(base, 0));
  const uint32_t rooms = pl::LoadU32(base, kRoomsPtr);
  if (!prop || !rooms) return 0;
  const int16_t room = pl::LoadS16(base, prop + pl::kPropRooms);
  return room > 0 ? pl::LoadS16(base, rooms + uint32_t(room) * kRoomSize + kRoomFlash) : 0;
}

// Once a frame in a match: the fog in the live env. Our fog entry, chosen at level load,
// turns the stage's fog on, but stages turn its values into live ones differently (Villa
// halves the distance to 1000, Complex keeps them), so the live values are written here,
// in their own units. Blackout: gunfire in the player's room thins its fog.
void PdAtmoTick(uint8_t* base) {
  namespace pl = pd::player;
  namespace atmo = pd::atmo;
  atmo::g_flash = 0.0f;
  const atmo::Look& look = atmo::g_look;
  if (!look.fog || pl::LoadU32(base, pl::kGVars + 1336) == 0) return;
  float lo = look.fog_lo;
  if (look.blackout) {
    // While the player's room is lit by gunfire, the fog starts further away.
    atmo::g_flash = atmo::FlashLight(PdPlayerRoomFlash(base));
    lo = look.fog_lo + (look.fog_hi - look.fog_lo) * atmo::g_flash * 0.5f;
  }
  pl::StoreF32(base, kLiveEnv, lo);
  pl::StoreF32(base, kLiveEnv + 4, look.fog_hi);
  base[kLiveEnv + 8] = look.r;
  base[kLiveEnv + 9] = look.g;
  base[kLiveEnv + 10] = look.b;
}

// Camera Bob (Settings > Display Interface, pd_view_bob). The head update sub_820F0150 (the
// N64's bheadUpdate) builds the eye's offset (r1+80), look (r1+112) and up (r1+96)
// vectors from Joanna's walk animation and idle breathing, then hands them on at
// 0x820F068C (smoothed into player+968/+980/+992). Head Roll only decides whether
// the camera turns by the look and up vectors (sub_820F26D0), so with it off the eye
// still bobs. Off, the eye stays at the resting height (player+1052, its value
// standing still) looking straight ahead with no roll; the offset's x and z stay, as
// they are what moves Joanna (the walk code sub_820EF018 reads player+968/+976).
REXCVAR_DEFINE_BOOL(pd_view_bob, true, "PerfectDark",
                    "Camera bob while walking (off = the camera stays level and steady)");

void PdViewBobHold(uint8_t* base, uint32_t sp) {
  if (REXCVAR_GET(pd_view_bob)) return;
  auto load = [base](uint32_t a) {
    uint32_t v;
    std::memcpy(&v, base + a, 4);
    return __builtin_bswap32(v);
  };
  auto store = [base](uint32_t a, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    v = __builtin_bswap32(v);
    std::memcpy(base + a, &v, 4);
  };
  const uint32_t player = load(0x82648BF8u + 1188);  // g_Vars.currentplayer
  if (!player) return;
  const uint32_t rest = load(player + 1052);
  float height;
  std::memcpy(&height, &rest, 4);
  store(sp + 84, height);
  store(sp + 112, 0.0f);
  store(sp + 116, 0.0f);
  store(sp + 120, 1.0f);
  store(sp + 96, 0.0f);
  store(sp + 100, 1.0f);
  store(sp + 104, 0.0f);
}

// Lighting capture for bug reports (perfect_dark_app.h, F9 or Insert): off by default.
REXCVAR_DEFINE_BOOL(pd_light_capture, false, "PerfectDark",
                    "F9 or Insert logs one frame's draws and lighting constants (for lighting bug reports)");
REXCVAR_DEFINE_STRING(pd_light_watch, "", "PerfectDark",
                      "With pd_light_capture: F9 watches writes to this hex byte pattern in the game's memory, "
                      "F9 again lists the code that made them (lighting investigation)");
REXCVAR_DEFINE_STRING(pd_handicaps, "", "PerfectDark",
                      "Online handicaps by gamertag: \"Name:percent, Name:percent\" (10-1000). "
                      "Every player must use the same list.");

REXCVAR_DEFINE_BOOL(pd_menu_mouse, true, "PerfectDark",
                    "Use the mouse in menus: point at a row to highlight it, left button "
                    "selects, right button goes back");

REXCVAR_DEFINE_INT32(pd_mp_update_rate, 30, "PerfectDark",
                     "Most player updates a second each PC sends in Combat Simulator. The game "
                     "shipped 15 (Co-Operative uses 30); higher is smoother")
    .range(15, 30);

// Combat Simulator's player update cap (sub_822848F8 sets the network rate
// range: lockstep modes 30..30, Combat Simulator 5..15). The network tick
// runs 30 times a second, so 30 is the most that can go out.
int64_t PdMpUpdateRate() {
  return REXCVAR_GET(pd_mp_update_rate);
}

// The game's adaptive send rate (sub_822C8E58, per connection) starts a match
// at about 16 updates a second and climbs 10% every five seconds, takes 20%
// off whenever it thinks the link is congested, and falls to its minimum of
// 5 when more than 8% of packets go missing - a minute and a half back to 30.
// Measured on two copies: the joiner skipped 220 send slots while moving in
// one short match. With the floor on, the minimum is the cap, as the game
// already does for its lockstep modes, so the other players always get the
// full rate. At a few kilobytes a second that costs nothing on any modern link.
REXCVAR_DEFINE_BOOL(pd_mp_rate_floor, true, "PerfectDark",
                    "Keep Combat Simulator sending pd_mp_update_rate updates a second, "
                    "instead of letting the game throttle to as few as 5 after packet loss "
                    "and climb back over a minute");

int64_t PdMpUpdateRateMin() {
  return REXCVAR_GET(pd_mp_rate_floor) ? REXCVAR_GET(pd_mp_update_rate) : 5;
}

// How far behind their newest update the other players' facing and aim are
// drawn. sub_822BA128 interpolates them from the last 15 updates at "now -
// half the round trip - this" (the game shipped 200; generated/default/
// perfect_dark_recomp.16.cpp). Updates come about every 33 ms, so anything
// above that still interpolates smoothly; below it the facing holds and then
// jumps with each update. Their body position is not affected: it is
// predicted ahead, not delayed. Read every frame, so it can change mid-match.
// 50 was the best of 200/100/50/0 in a real match over Radmin (2026-10-04):
// turning shows ~150 ms sooner and still interpolates smoothly. A link with
// more jitter than that (internet play) may look smoother at 100 (F9 panel).
REXCVAR_DEFINE_INT32(pd_mp_facing_delay_ms, 50, "PerfectDark",
                     "How many milliseconds behind their newest update other players' "
                     "facing and aim are drawn, on top of half the ping. The game "
                     "shipped 200; lower shows their turning sooner, and below about 35 "
                     "it turns in steps. 100 can look smoother on a jittery internet link")
    .range(0, 200);

int64_t PdMpFacingDelayMs() {
  return REXCVAR_GET(pd_mp_facing_delay_ms);
}

REXCVAR_DEFINE_DOUBLE(pd_shine, 1.15, "PerfectDark",
                      "Shine on reflective surfaces (suit, guns, signs, ships): 1.0 is the "
                      "original, 1.15 a little more")
    .range(1.0, 3.0);

bool PdExtraAllCheats() {
  return REXCVAR_GET(pd_unlock_all_cheats);
}

bool PdExtraAllMultiplayer() {
  return REXCVAR_GET(pd_unlock_all_multiplayer);
}

// Character customization (pd_characters.h): any head on any body, as on the N64.
REXCVAR_DEFINE_BOOL(pd_mix_heads, true, "PerfectDark",
                    "Characters: any head can be picked with any body (players and simulants), as on the N64");

bool PdMixHeads() {
  return REXCVAR_GET(pd_mix_heads);
}

REXCVAR_DEFINE_BOOL(pd_sims_random_look, false, "PerfectDark",
                    "Characters: a new simulant gets a random body and head (any head with pd_mix_heads) [host]");

bool PdSimsRandomLook() {
  return REXCVAR_GET(pd_sims_random_look);
}

REXCVAR_DEFINE_BOOL(pd_sims_random_behaviours, false, "PerfectDark",
                    "Simulants: a new simulant gets random behaviour switches and traits (Edit Simulant > Behaviours) [host]");

REXCVAR_DEFINE_STRING(pd_sims_roster, "simulants.toml", "PerfectDark",
                      "Simulants: the file of saved simulants and squads, beside the exe (pd_sim_roster.h) [host]");

bool PdSimsRandomBehaviours() {
  return REXCVAR_GET(pd_sims_random_behaviours);
}

bool PdDefaultAutoAim() {
  return REXCVAR_GET(pd_default_auto_aim);
}

// CPU use (HANDOVER 4ah). Three game threads waited by spinning: on the Xbox
// 360 they shared a core with other hardware threads, on a PC each burned a
// whole core (measured: the main thread, a 10 ms timer and a worker, ~100%
// each). Called from the game code in generated/default:
//  - the GPU-completion poll (perfect_dark_recomp.19.cpp sub_82329E08), which
//    all six of the game's GPU waits loop on: yield for the first 0.5 ms of a
//    wait, then sleep in 0.5 ms high-resolution steps;
//  - Sleep(0) in the timer thread's wait for its next 10 ms tick and at the
//    end of each pass of the worker it drives (perfect_dark_recomp.13.cpp
//    sub_8226D308 and sub_8226D520): a 0.5 ms sleep instead.
REXCVAR_DEFINE_BOOL(pd_sleep_in_waits, true, "PerfectDark",
                    "Let the game's busy-waiting threads (GPU waits, a 10 ms timer, a worker) "
                    "sleep in 0.5 ms steps instead of spinning a CPU core each");

namespace {
void SleepHalfMillisecond() {
  struct Timer {
    HANDLE handle = CreateWaitableTimerExW(nullptr, nullptr,
                                           0x00000002 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */,
                                           TIMER_ALL_ACCESS);
    ~Timer() {
      if (handle) CloseHandle(handle);
    }
  };
  thread_local Timer timer;
  LARGE_INTEGER due;
  due.QuadPart = -5000;  // 0.5 ms, relative, in 100 ns units
  if (timer.handle && SetWaitableTimer(timer.handle, &due, 0, nullptr, nullptr, FALSE)) {
    WaitForSingleObject(timer.handle, INFINITE);
  } else {
    SwitchToThread();
  }
}
}  // namespace

// Crash report. A crash in the PC side of the game used to leave the log
// stopping mid-line with no reason given. Now an unhandled exception writes a
// [crash] line - the exception, and the module and offset it happened at - and
// a small dump (stacks and modules, no game memory) beside the logs, for a
// player to send in with the log. abort() (the runtime's own fatal errors, an
// uncaught C++ exception) gets a line too. The newest five dumps are kept.
namespace {
std::wstring CrashLogsFolder() {
  wchar_t exe[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring dir(exe, n);
  return dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"logs";
}

void KeepNewestDumps(const std::wstring& dir, size_t keep) {
  std::vector<std::filesystem::path> dumps;
  std::error_code ec;
  for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
    const auto name = entry.path().filename().wstring();
    if (name.rfind(L"crash-", 0) == 0 && entry.path().extension() == L".dmp") {
      dumps.push_back(entry.path());
    }
  }
  std::sort(dumps.begin(), dumps.end());  // names carry the date and time
  for (size_t i = 0; i + keep < dumps.size(); ++i) std::filesystem::remove(dumps[i], ec);
}

LONG WINAPI PdCrashFilter(EXCEPTION_POINTERS* info) {
  static std::atomic<bool> once{false};
  if (once.exchange(true)) return EXCEPTION_CONTINUE_SEARCH;
  const EXCEPTION_RECORD* record = info ? info->ExceptionRecord : nullptr;
  const uintptr_t address = record ? uintptr_t(record->ExceptionAddress) : 0;
  HMODULE module = nullptr;
  wchar_t module_path[MAX_PATH] = L"?";
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(address), &module);
  if (module) GetModuleFileNameW(module, module_path, MAX_PATH);
  std::wstring module_name(module_path);
  module_name = module_name.substr(module_name.find_last_of(L"\\/") + 1);
  REXLOG_CRITICAL("[crash] exception 0x{:08X} at {}+0x{:X} (thread {}){}",
                  record ? uint32_t(record->ExceptionCode) : 0u,
                  std::string(module_name.begin(), module_name.end()),
                  module ? address - uintptr_t(module) : address, GetCurrentThreadId(),
                  record && record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
                          record->NumberParameters >= 2
                      ? fmt::format(", {} address 0x{:X}",
                                    record->ExceptionInformation[0] ? "writing" : "reading",
                                    record->ExceptionInformation[1])
                      : std::string());
  // A guest thread: its registers and the return addresses up its stack (each frame's
  // back chain at 0(r1), the caller's saved LR 8 bytes below the next frame), read only
  // from committed guest pages.
  if (rex::runtime::ThreadState* ts = rex::runtime::ThreadState::Get(); ts && ts->context()) {
    const PPCContext& c = *ts->context();
    uint8_t* mem = rex::system::kernel_state() && rex::system::kernel_state()->memory()
                       ? rex::system::kernel_state()->memory()->virtual_membase()
                       : nullptr;
    const auto load = [mem](uint32_t address, uint32_t& value) {
      MEMORY_BASIC_INFORMATION mbi{};
      if (!mem || !address || !VirtualQuery(mem + address, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return false;
      std::memcpy(&value, mem + address, 4);
      value = __builtin_bswap32(value);
      return true;
    };
    std::string callers;
    uint32_t frame = c.r1.u32, back = 0, lr = 0;
    for (int i = 0; i < 8 && load(frame, back) && back > frame; ++i, frame = back) {
      if (load(back - 8, lr)) callers += fmt::format(" {:08X}", lr);
    }
    REXLOG_CRITICAL("[crash] guest lr {:08X} ctr {:08X} r1 {:08X} r3 {:08X} r4 {:08X} r5 {:08X} r11 {:08X} r30 {:08X} "
                    "r31 {:08X}; callers{}",
                    uint32_t(c.lr), c.ctr.u32, c.r1.u32, c.r3.u32, c.r4.u32, c.r5.u32, c.r11.u32, c.r30.u32, c.r31.u32,
                    callers);
  }
  const std::wstring dir = CrashLogsFolder();
  SYSTEMTIME now;
  GetLocalTime(&now);
  wchar_t name[64];
  swprintf(name, 64, L"\\crash-%04u%02u%02u-%02u%02u%02u.dmp", now.wYear, now.wMonth, now.wDay,
           now.wHour, now.wMinute, now.wSecond);
  const std::wstring dump_path = dir + name;
  HANDLE file = CreateFileW(dump_path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file != INVALID_HANDLE_VALUE) {
    MINIDUMP_EXCEPTION_INFORMATION exception{GetCurrentThreadId(), info, FALSE};
    const BOOL ok = MiniDumpWriteDump(
        GetCurrentProcess(), GetCurrentProcessId(), file,
        MINIDUMP_TYPE(MiniDumpNormal | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules),
        info ? &exception : nullptr, nullptr, nullptr);
    CloseHandle(file);
    const std::wstring file_name(name + 1);
    REXLOG_CRITICAL("[crash] {}: logs\\{}", ok ? "crash dump written" : "crash dump failed",
                    std::string(file_name.begin(), file_name.end()));
    KeepNewestDumps(dir, 5);
  }
  rex::FlushLogging();
  return EXCEPTION_CONTINUE_SEARCH;
}

void PdAbortHandler(int) {
  REXLOG_CRITICAL("[crash] the game stopped itself (abort); the lines above say why");
  rex::FlushLogging();
}
}  // namespace

void PdInstallCrashReport() {
  SetUnhandledExceptionFilter(PdCrashFilter);
  std::signal(SIGABRT, PdAbortHandler);
}

// Hybrid CPUs (HANDOVER 4ba). Intel 12th gen and later mix fast performance cores
// with slow efficiency cores, and Windows 10 does not tell them apart: the game's
// threads, which sleep between frames, woke on efficiency cores and missed vblanks
// (an i9-12900K on Windows 10 ran ~46 fps with the GPU 45% busy). The process is
// kept on the cores of the highest efficiency class; on a CPU with one kind of
// core this does nothing.
REXCVAR_DEFINE_BOOL(prefer_performance_cores, true, "PerfectDark",
                    "On a CPU with performance and efficiency cores, keep the game on the "
                    "performance cores");

void PdPreferPerformanceCores() {
  ULONG size = 0;
  GetSystemCpuSetInformation(nullptr, 0, &size, GetCurrentProcess(), 0);
  std::vector<uint8_t> buffer(size);
  if (size == 0 ||
      !GetSystemCpuSetInformation(reinterpret_cast<PSYSTEM_CPU_SET_INFORMATION>(buffer.data()),
                                  size, &size, GetCurrentProcess(), 0)) {
    REXLOG_INFO("[system] CPU sets not available: cores left to Windows");
    return;
  }
  std::vector<std::pair<ULONG, BYTE>> sets;  // id, efficiency class
  BYTE top = 0, bottom = 255;
  for (ULONG offset = 0; offset < size;) {
    const auto* entry = reinterpret_cast<const SYSTEM_CPU_SET_INFORMATION*>(buffer.data() + offset);
    if (entry->Size == 0) break;
    if (entry->Type == CpuSetInformation) {
      const BYTE efficiency = entry->CpuSet.EfficiencyClass;
      sets.emplace_back(entry->CpuSet.Id, efficiency);
      top = std::max(top, efficiency);
      bottom = std::min(bottom, efficiency);
    }
    offset += entry->Size;
  }
  if (sets.empty() || top == bottom) {
    REXLOG_INFO("[system] CPU cores: one kind ({} logical processors), no core preference",
                sets.size());
    return;
  }
  std::vector<ULONG> fast;
  for (const auto& [id, efficiency] : sets) {
    if (efficiency == top) fast.push_back(id);
  }
  if (!REXCVAR_GET(prefer_performance_cores)) {
    REXLOG_INFO("[system] hybrid CPU: {} of {} logical processors are performance cores; "
                "prefer_performance_cores is off, so all are used",
                fast.size(), sets.size());
    return;
  }
  if (SetProcessDefaultCpuSets(GetCurrentProcess(), fast.data(), ULONG(fast.size()))) {
    REXLOG_INFO("[system] hybrid CPU: game kept on the {} performance-core logical processors "
                "of {}",
                fast.size(), sets.size());
  } else {
    REXLOG_WARN("[system] hybrid CPU: keeping the game on the performance cores failed ({})",
                GetLastError());
  }
}

namespace {
// The game thread's time in the GPU-completion poll, for its frame split in the
// stutter log (PdNoteGameFrame). Counted per thread: six waits share the poll.
thread_local int64_t t_gpu_poll_ticks = 0;
thread_local uint64_t t_gpu_poll_cycles = 0;
thread_local uint32_t t_gpu_poll_waits = 0;
}  // namespace

void PdGpuWaitBackoff() {
  if (!REXCVAR_GET(pd_sleep_in_waits)) return;
  thread_local int64_t wait_start = 0;
  thread_local int64_t last_poll = 0;
  thread_local uint64_t last_poll_cycles = 0;
  static const int64_t freq = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f.QuadPart;
  }();
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  const int64_t start = now.QuadPart;
  const bool timing = rex::diag::TimingLogOn();
  const uint64_t cycles = timing ? rex::diag::ThreadCycles() : 0;
  // Polls within one wait come microseconds apart; a gap over 2 ms means a new wait.
  if (now.QuadPart - last_poll > freq / 500) {
    wait_start = now.QuadPart;
    ++t_gpu_poll_waits;
  } else if (timing && last_poll && last_poll_cycles) {
    // The guest's own poll code between two calls is part of the wait too.
    t_gpu_poll_ticks += now.QuadPart - last_poll;
    t_gpu_poll_cycles += cycles - last_poll_cycles;
  }
  if (now.QuadPart - wait_start < freq / 2000) {
    SwitchToThread();
  } else {
    SleepHalfMillisecond();
  }
  QueryPerformanceCounter(&now);
  last_poll = now.QuadPart;
  last_poll_cycles = 0;
  if (timing) {
    last_poll_cycles = rex::diag::ThreadCycles();
    t_gpu_poll_ticks += now.QuadPart - start;
    t_gpu_poll_cycles += last_poll_cycles - cycles;
  }
}

// Game clock (HANDOVER 4aj). The port's osGetCount (perfect_dark_recomp.12.cpp
// sub_8224FB60, called once at the start of every frame) turns the time since
// the previous frame into N64 counter units, but never less than one frame
// (781250 units) - so the frame-wait loop that reads it can never spin forever.
// On the Xbox each frame starts on the vblank, so that floor never mattered. On a
// PC the main loop sometimes resumes a little early; each early start was still
// counted as a whole frame, the game clock ran ~2% fast (measured: 47.7 MHz where
// the N64 count is 46.875) and about once a second a frame advanced two steps
// (g_Vars diffframe60 = 2). Now an early call still advances one frame, but the
// difference is owed and taken off the next call. The debt is capped at one frame,
// so a game that really runs faster than the vblank (the network clock sync) is
// counted exactly as before. Network matches take their time from the network
// clock, not from here.
REXCVAR_DEFINE_BOOL(pd_smooth_game_clock, true, "PerfectDark",
                    "Keep the game's frame clock from running fast when a frame starts a "
                    "little early (removes a double step about once a second)");

bool PdSmoothGameClock() {
  return REXCVAR_GET(pd_smooth_game_clock);
}

uint32_t PdOsCountStep(uint32_t real_step) {
  constexpr int64_t kFrame = 781250;      // one 60 Hz frame of the N64 count
  constexpr int64_t kMaxStep = 3125000;   // the game's own cap: four frames
  static int64_t debt = 0;                // counted ahead of real time
  int64_t step = int64_t(real_step) - debt;
  if (step < kFrame) {
    debt = std::min<int64_t>(kFrame - step, kFrame);
    step = kFrame;
  } else {
    debt = 0;
  }
  return uint32_t(std::min(step, kMaxStep));
}

// The game's timer object (sub_822B7700 seconds, sub_822B7750 milliseconds,
// sub_822B7790 microseconds; perfect_dark_recomp.16.cpp, HANDOVER 4ap) turns
// timebase ticks into time with the Xbox 360's rate built in: ticks * 1250 /
// 62347, 49.8776 ticks a microsecond. The guest timebase here runs at 50 MHz,
// so that time ran 0.245% fast. It is the network clock a match runs on
// (sub_82287538 via sub_822F6930), so in every network match the game stepped
// 0.25% fast with a double step every 6-7 s on every PC (measured in a
// two-PC match, 2026-10-25). Converting with the real guest tick rate makes it
// exact; nothing else in the game has the constant. Every PC in a match needs
// the same setting.
REXCVAR_DEFINE_BOOL(pd_exact_timer, true, "PerfectDark",
                    "Convert the game's own timer (the network match clock) with the real "
                    "guest tick rate instead of the Xbox 360's built-in 49.875 MHz");

uint64_t PdTimerMicroseconds(uint64_t ticks) {
  const uint64_t frequency = rex::chrono::Clock::guest_tick_frequency();
  if (!REXCVAR_GET(pd_exact_timer) || frequency == 0) {
    return ticks * 1250 / 62347;  // the game's own conversion
  }
  return ticks / frequency * 1000000 + ticks % frequency * 1000000 / frequency;
}

// The Xbox LIVE Arcade logo (DataFiles\XBLA\ArcadeWide.ptc / ArcadeNormal.ptc) is
// a loading screen: sub_82251360 (perfect_dark_recomp.12.cpp) fades it in, keeps
// drawing it until the game has loaded (byte 0x82652141), and sub_822511D8 fades
// it out. Skipping its three draws leaves that loop as it is - frames are still
// presented and loading is not touched - with nothing on screen (user, 2026-10-25;
// HANDOVER 4aq).
REXCVAR_DEFINE_BOOL(pd_skip_arcade_logo, true, "PerfectDark",
                    "Show a black screen instead of the Xbox LIVE Arcade logo while the game "
                    "loads");

bool PdSkipArcadeLogo() {
  return REXCVAR_GET(pd_skip_arcade_logo);
}
// The blue "Xbox 360 Product Identification" screen is the N64 game's legal
// screen (titleTickLegal = sub_8224A3E8, perfect_dark_recomp.12.cpp): it moves
// on once the title timer passes 180 ticks of 60 Hz and the game has finished
// loading: about 3.2 s with the fade, which the user chose to keep (2026-10-25;
// HANDOVER 4aq). The setting is there to shorten it.
REXCVAR_DEFINE_INT32(pd_legal_screen_ticks, 180, "PerfectDark",
                     "How long the Product Identification screen at start-up stays up, in "
                     "60ths of a second (the game's own is 180)")
    .range(0, 600);

int32_t PdLegalScreenTicks() {
  return REXCVAR_GET(pd_legal_screen_ticks);
}

// Multiplayer music (HANDOVER 4ar). Every PC picks the Combat Simulator track
// itself: mpChooseTrack (sub_821CE2D0, perfect_dark_recomp.8.cpp) rolls random()
// over its own soundtrack settings and never the track it just played, at the
// start of a match and whenever a track runs out (the music tick, sub_82240598
// in .12.cpp). The game does not send it, so in a network match each player
// heard something different (user, 2026-10-27). Now the host's pick rules:
//  - the host publishes the track slot it chose (netplay::SetHostValue; joined
//    PCs ask for it twice a second);
//  - a joined PC plays the host's pick from the last 10 s instead of its own.
//    At a match's start (both PCs pick as the stage starts, the host's arriving
//    a few hundred ms later) it waits up to 1.5 s for it;
//  - with track changes during the match (the music tick's switch, kMpMusicOn,
//    set by match setup sub_821D28A0; off in the network matches tested, which
//    keep one track all match), a new host pick that arrives after a joined
//    PC's own runs its track out (elapsed = length) so the game picks again,
//    and near the end of a track a joined PC holds it for up to 3 s while it
//    waits for the host's next pick (HANDOVER 4ar, 4bj).
// Both PCs need this build; a host without it never answers, and nothing changes.
REXCVAR_DEFINE_BOOL(pd_mp_music_sync, true, "PerfectDark",
                    "In a network match, play the host's multiplayer music track on every PC "
                    "instead of each PC picking its own");

namespace {
constexpr uint32_t kGVarsMpRunning = 0x82648BF8 + 1336;  // g_Vars normmplayerisrunning
constexpr uint32_t kMpMusicOn = 0x82642078;     // the music tick's MP track switch
constexpr uint32_t kTrackElapsed = 0x82644C38;  // 60ths of a second into the track
constexpr uint32_t kTrackLength = 0x825EA178;   // its length, 60ths
constexpr uint32_t kTrackSlot = 0x82641904;     // slot of the track playing (the last pick)
constexpr uint32_t kTrackTable = 0x825DD138;    // 6 bytes a slot: u16 music id << 9 | seconds
constexpr uint32_t kTrackSlots = 48;            // the soundtrack bitmask holds 48
constexpr auto kHostPickFresh = std::chrono::seconds(10);
constexpr auto kMostHold = std::chrono::seconds(3);

constexpr uint32_t kGVarsLevelFrames = 0x82648BF8 + 0x0C;  // g_Vars lvframenum
// At a match's start the game picks while both PCs start the stage together; the
// host's pick reaches a joined PC within a few hundred ms (it asks twice a second).
constexpr auto kStartWait = std::chrono::milliseconds(1500);
constexpr uint32_t kStartFrames = 600;  // "the start": the first 10 s of the stage

uint32_t mp_music_used_seq = 0;  // the host pick this PC last played
std::chrono::steady_clock::time_point mp_music_hold_since;

uint32_t GuestU32(const uint8_t* base, uint32_t address) {
  return _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + address));
}
void SetGuestU32(uint8_t* base, uint32_t address, uint32_t value) {
  *reinterpret_cast<uint32_t*>(base + address) = _byteswap_ulong(value);
}

// The host's pick, set within the last few seconds (used before or not).
bool RecentHostPick(rex::kernel::xam::netplay::HostValue* host) {
  if (!rex::kernel::xam::netplay::LatestHostValue(host)) return false;
  return host->value < kTrackSlots && std::chrono::steady_clock::now() - host->set_at < kHostPickFresh;
}

// A recent pick of the host's that this PC has not played yet.
bool NewHostPick(rex::kernel::xam::netplay::HostValue* host) {
  return RecentHostPick(host) && host->seq != mp_music_used_seq;
}
}  // namespace

void PdMpChooseTrack(PPCContext& ctx, uint8_t* base) {
  namespace netplay = rex::kernel::xam::netplay;
  sub_821CE2D0(ctx, base);
  if (!REXCVAR_GET(pd_mp_music_sync)) return;
  const uint32_t own = GuestU32(base, kTrackSlot);
  if (netplay::IsHostingSession()) {
    netplay::SetHostValue(own);
    REXLOG_INFO("[mp_music] host: track slot {} (music {})", own, ctx.r3.u32);
    return;
  }
  if (!netplay::IsJoinedSession()) return;
  netplay::HostValue host;
  bool found = RecentHostPick(&host);
  if (!found && GuestU32(base, kGVarsLevelFrames) < kStartFrames) {
    // The match is starting: the host is picking now too; its pick is on the way.
    const auto until = std::chrono::steady_clock::now() + kStartWait;
    while (!found && std::chrono::steady_clock::now() < until) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      found = RecentHostPick(&host);
    }
  }
  if (!found) {
    REXLOG_INFO("[mp_music] own pick, slot {}, until the host's arrives", own);
    return;
  }
  mp_music_used_seq = host.seq;
  const uint32_t slot = host.value;
  const uint32_t entry = uint32_t(_byteswap_ushort(
      *reinterpret_cast<const uint16_t*>(base + kTrackTable + slot * 6)));
  ctx.r3.u64 = entry >> 9;
  SetGuestU32(base, kTrackLength, (entry & 0x1FF) * 60);
  SetGuestU32(base, kTrackSlot, slot);
  REXLOG_INFO("[mp_music] host's pick #{}: track slot {} (music {}; own pick was {})", host.seq,
              slot, entry >> 9, own);
}

// N64 poison (user, 2026-11-11): a thrown combat knife poisons its target, and
// in a match the poison is kept while dead (chr_tick_poisoned, sub_82109478). On
// the N64 respawning did not clear it, so it kept ticking after respawn (at 10%
// handicap every tick kills). 4J's bondstartnewlife (sub_820FDA68) clears the
// poison and the blur on respawn; this skips both stores in a match.
REXCVAR_DEFINE_BOOL(pd_n64_poison, false, "PerfectDark",
                    "Thrown-knife poison and its blur carry over a respawn, as on the N64 "
                    "(multiplayer only)");

REXCVAR_DEFINE_INT32(pd_n64_poison_kills, 2, "PerfectDark",
                     "With pd_n64_poison: how many more times the poison can kill after a "
                     "respawn (0-4)")
    .range(0, 4);

bool PdN64Poison(const uint8_t* base) {
  return REXCVAR_GET(pd_n64_poison) && GuestU32(base, kGVarsMpRunning) != 0;
}

// The poison counter a respawn keeps at most. A tick of poison damage happens
// each time the counter (counting down, 4 a frame) crosses a nonzero multiple of
// 720, and while dead it is held at up to 3600: so it ticks 5 more times after a
// respawn, the first one at once. Keeping kills * 720 + 719 leaves `kills` ticks,
// the first 3 s after the respawn.
int16_t PdN64PoisonRespawnCap() {
  return int16_t(std::clamp(REXCVAR_GET(pd_n64_poison_kills), 0, 4) * 720 + 719);
}

// Remembered gun functions (pd_keep_gun_function). Which function (1st or 2nd) a
// player last chose for each weapon is one bit per weapon in the player's config
// (gunfuncs, 6 bytes at config +199). The N64 only cleared those bits when a new
// profile was made; 4J also clears them on every death (the respawn and the gun
// reset), and the held weapon's bit when a weapon leaves the inventory. With this
// on, the game skips those clears in a match: the start of a match still clears
// them (lv_init), so every match begins on the 1st functions. Every PC runs the
// clears for every player, so keep the setting the same on every PC (it is on by
// default).
REXCVAR_DEFINE_BOOL(pd_keep_gun_function, true, "PerfectDark",
                    "Each weapon keeps the function (1st or 2nd) you last chose for it after "
                    "you die or lose the weapon, as on the N64 (multiplayer only)");

// Aim sensitivity (pd_aim_sens.h): how fast the mouse turns while aiming, and zoom matching.
REXCVAR_DEFINE_BOOL(pd_ragdoll, true, "PerfectDark", "Ragdolls: dying characters fall as limp bodies");
REXCVAR_DEFINE_INT32(pd_ragdoll_gravity, 100, "PerfectDark", "Ragdolls: gravity on the bodies, % of the game's own");
REXCVAR_DEFINE_INT32(pd_ragdoll_max, 8, "PerfectDark", "Ragdolls: how many bodies can move at once");
REXCVAR_DEFINE_INT32(pd_ragdoll_push, 150, "PerfectDark",
                     "Ragdolls: how much of the death animation's speed a body keeps when it goes limp, in %");

REXCVAR_DEFINE_INT32(pd_aim_sensitivity, 100, "PerfectDark",
                     "Mouse turn speed while aiming (Aim button held), in percent of Mouse Sensitivity "
                     "(10-300; the menu offers 10-150 in steps of 10)")
    .range(10, 300);
REXCVAR_DEFINE_BOOL(pd_aim_zoom_match, true, "PerfectDark",
                    "A zoomed view (scopes, the Farsight) turns slower by as much as it is zoomed, so the "
                    "mouse moves the picture by the same amount at every zoom");

bool PdKeepGunFunction(const uint8_t* base) {
  return REXCVAR_GET(pd_keep_gun_function) && GuestU32(base, kGVarsMpRunning) != 0;
}

// More multiplayer weapons and shuffled weapon spawns (pd_weapons.h). The host's
// settings decide; a joined PC uses what the host sends, whatever its own say.
REXCVAR_DEFINE_STRING(pd_mp_weapons, "", "PerfectDark",
                      "Multiplayer weapon slots 7-16 in matches you host: weapon table indices "
                      "separated by commas (list in src/pd_weapons.h; 0 = Nothing, 46 = Disabled). "
                      "Empty = only the game's 6 slots. Every player needs this build");
REXCVAR_DEFINE_BOOL(pd_mp_weapon_shuffle, false, "PerfectDark",
                    "In matches you host, a weapon pickup that respawns comes back as a different "
                    "one of the stage's weapons");
REXCVAR_DEFINE_INT32(pd_mp_weapon_shuffle_seed, 0, "PerfectDark",
                     "With pd_mp_weapon_shuffle: 0 = new choices every match, any other number = "
                     "the same choices every time (for testing)");

namespace {
// A joined PC starts the stage at about the same time as the host, whose choice
// arrives within a second (the joined PC asks twice a second).
constexpr auto kWeaponsWait = std::chrono::milliseconds(3000);
// A choice the host made longer ago than this belongs to an earlier match.
constexpr auto kWeaponsFresh = std::chrono::seconds(10);
uint32_t weapons_used_seq = 0;  // the host's choice this PC last used

// This PC's own settings (a host, or a match that is not a network match).
pd::weapons::MatchConfig OwnWeaponsConfig() {
  pd::weapons::MatchConfig config;
  config.extra = pd::weapons::ParseExtraSlots(REXCVAR_GET(pd_mp_weapons));
  config.shuffle = REXCVAR_GET(pd_mp_weapon_shuffle);
  config.seed = uint32_t(REXCVAR_GET(pd_mp_weapon_shuffle_seed));
  if (config.seed == 0) {
    rex::kernel::xam::netplay::RandomBytes(reinterpret_cast<uint8_t*>(&config.seed), sizeof(config.seed));
  }
  return config;
}

// On a joined PC: the host's choice for this stage. It waits for a new one; if
// none comes (a PC that joined a match already under way) it takes the host's
// latest. False if the host never sent one (a host without this build).
bool HostWeaponsConfig(pd::weapons::MatchConfig* out) {
  namespace netplay = rex::kernel::xam::netplay;
  netplay::HostBlob blob;
  const auto is_new = [&] {
    return netplay::LatestHostBlob(pd::weapons::kBlobKey, &blob) && blob.seq != weapons_used_seq &&
           std::chrono::steady_clock::now() - blob.set_at < kWeaponsFresh;
  };
  const auto start = std::chrono::steady_clock::now();
  bool found = is_new();
  while (!found && std::chrono::steady_clock::now() - start < kWeaponsWait) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    found = is_new();
  }
  const auto waited = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
  if (!found) {
    if (!netplay::LatestHostBlob(pd::weapons::kBlobKey, &blob)) {
      REXLOG_WARN("[weapons] no weapon choice from the host after {} ms: using the game's 6 slots", waited.count());
      return false;
    }
    REXLOG_WARN("[weapons] no new weapon choice from the host after {} ms: using its last one (#{})",
                waited.count(), blob.seq);
  }
  if (!pd::weapons::DecodeBlob(blob.data, out)) {
    REXLOG_WARN("[weapons] the host's weapon choice #{} is from another version: using the game's 6 slots", blob.seq);
    return false;
  }
  weapons_used_seq = blob.seq;
  REXLOG_INFO("[weapons] host's choice #{} after {} ms", blob.seq, waited.count());
  return true;
}

// On a joined PC that built a solo stage's setup (PdSoloStageSetup): compares it
// with the host's, by fingerprint. A different one means the two PCs run
// different builds, and the match would not play the same on both: it says so
// on screen. The host sent its fingerprint as it built its setup, before the
// weapon choice this PC has just waited for, so it is normally here already.
void CheckHostStageSetup() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace stages = pd::stages;
  const int built = stages::g_built_stage;
  stages::g_built_stage = -1;
  if (built < 0) return;  // not a solo stage

  netplay::HostBlob blob;
  int host_stage = -1;
  uint32_t host_fingerprint = 0;
  const auto has_it = [&] {
    return netplay::LatestHostBlob(stages::kBlobKey, &blob) &&
           stages::DecodeBlob(blob.data, &host_stage, &host_fingerprint) && host_stage == built;
  };
  const auto start = std::chrono::steady_clock::now();
  bool found = has_it();
  while (!found && std::chrono::steady_clock::now() - start < kWeaponsWait) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    found = has_it();
  }
  if (!found) {
    REXLOG_WARN("[stages] stage 0x{:02X}: no setup fingerprint from the host (an older build?)", built);
    netplay::ShowNotice("The host's game may be a different build: this stage may not match theirs");
  } else if (host_fingerprint != stages::g_built_fingerprint) {
    REXLOG_WARN("[stages] stage 0x{:02X}: this PC's setup (fingerprint {:08X}) differs from the host's ({:08X}): "
                "different builds", built, stages::g_built_fingerprint, host_fingerprint);
    netplay::ShowNotice("Your game is a different build from the host's: this stage doesn't match theirs");
  } else {
    REXLOG_INFO("[stages] stage 0x{:02X}: same setup as the host's (fingerprint {:08X})", built, host_fingerprint);
  }
}
}  // namespace

// setupCreateProps' start (sub_821FFCC8): the stage's props are about to be made.
// Decides this stage's weapon slots and shuffle (the host also sends them; a
// joined PC waits for them), then notes the stage's weapon pickups and the
// weapons they start with.
void PdCustomInstall(uint8_t* base);  // custom weapons (further down)
void PdTuningFrame(uint8_t* base);    // their power, fire rate and clip (further down)
uint32_t PdCustomLoadGunModel(PPCContext& ctx, uint8_t* base, uint32_t id);  // further down

void PdSetupCreateProps(PPCContext& ctx, uint8_t* base) {
  namespace netplay = rex::kernel::xam::netplay;
  namespace weapons = pd::weapons;
  PdCustomInstall(base);  // before the slots are read: they may name a custom weapon's index
  weapons::g_match = {};
  weapons::g_pickups.clear();
  weapons::g_selection.clear();
  weapons::g_crates.clear();
  pd::crossbow::g_pending.clear();  // the detonator crossbow's pending explosions
  pd::crossbow::g_pending_tries.clear();
  pd::crossbow::g_detonator_bolts.clear();
  pd::crossbow::g_bolt_places.clear();
  pd::crossbow::g_heard.clear();  // (level frames start again)
  pd::crossbow::g_told_in.clear();
  pd::crossbow::g_told_frame = 0;
  pd::crossbow::g_told_left = 0;
  pd::crossbow::g_pressed = false;
  pd::crossbow::g_firing_weapon = 0;
  pd::swap::Reset();  // the Swap Mine's mines, teleports and swaps
  if (weapons::LoadU32(base, weapons::kMatchRunning) == 0 && weapons::LoadU32(base, weapons::kMatchRunning2) == 0) {
    return;  // not a multiplayer match: the stage has no weapon spawn locations
  }
  // The custom weapons' left-hand models (stage 4a), for this stage.
  for (int i = 0; i < pd::custom::kCount; ++i) {
    const pd::custom::Weapon& w = pd::custom::kList[i];
    const uint16_t left_file = pd::custom::LeftModelFile(w);
    pd::custom::g_left_model[i] = left_file ? PdCustomLoadGunModel(ctx, base, left_file) : 0;
    if (w.left_model_file && !pd::custom::g_left_cmds[i]) {
      pd::custom::g_left_cmds[i] = rex::system::kernel_state()->memory()->SystemHeapAlloc(pd::custom::kLeftCmdsSize);
    }
  }

  const char* source = "own settings";
  if (netplay::IsJoinedSession()) {
    source = "host";
    if (!HostWeaponsConfig(&weapons::g_match)) weapons::g_match = {};
    CheckHostStageSetup();
  } else {
    weapons::g_match = OwnWeaponsConfig();
    if (netplay::IsHostingSession()) {
      source = "own settings, sent to the joined PCs";
      const std::vector<uint8_t> blob = weapons::EncodeBlob(weapons::g_match);
      netplay::SetHostBlob(weapons::kBlobKey, blob.data(), blob.size());
    }
  }

  // The size of a setup object, in words: the game's own function.
  const auto object_words = [&](uint32_t obj) {
    PPCContext call = ctx;
    call.r3.u64 = obj;
    sub_821FD198(call, base);
    return call.r3.u32;
  };
  // Each pickup's starting weapon is the one its spawn location gets; together
  // they are the stage's weapon selection (with 16 slots and 10 locations, the
  // weapons of slots 1-10), which respawns choose from.
  const std::vector<uint8_t> slots = weapons::AllSlots(base, weapons::g_match);
  for (const uint32_t obj : weapons::FindPickups(base, object_words, &weapons::g_crates)) {
    const int location = base[obj + weapons::kSetupLocation] - weapons::kFirstLocation;
    const uint8_t index = weapons::IndexForLocation(base, location, slots);
    if (!weapons::CanRespawnAs(index)) continue;  // Nothing, or a Shield: not a weapon pickup
    weapons::g_pickups.push_back({obj, index, 0});
    if (std::find(weapons::g_selection.begin(), weapons::g_selection.end(), index) == weapons::g_selection.end()) {
      weapons::g_selection.push_back(index);
    }
  }

  const weapons::MatchConfig& match = weapons::g_match;
  REXLOG_INFO("[weapons] stage {} ({}): slots {}, respawn shuffle {} (seed {}), {} weapon pickups, {} ammo "
              "crates, selection {}",
              weapons::LoadU32(base, weapons::kStageNumber), source, weapons::DescribeSlots(base, slots),
              match.shuffle ? "on" : "off", match.seed, weapons::g_pickups.size(), weapons::g_crates.size(),
              weapons::DescribeSlots(base, weapons::g_selection));
}

namespace {
float LoadF32(const uint8_t* base, uint32_t address) {
  const uint32_t bits = pd::weapons::LoadU32(base, address);
  float value;
  std::memcpy(&value, &bits, 4);
  return value;
}
void StoreU32(uint8_t* base, uint32_t address, uint32_t value) {
  base[address] = uint8_t(value >> 24);
  base[address + 1] = uint8_t(value >> 16);
  base[address + 2] = uint8_t(value >> 8);
  base[address + 3] = uint8_t(value);
}
void StoreF32(uint8_t* base, uint32_t address, float value) {
  uint32_t bits;
  std::memcpy(&bits, &value, 4);
  StoreU32(base, address, bits);
}

constexpr uint32_t kObjFlags = 8;    // setup/object flags
constexpr uint32_t kObjMatrix = 28;  // the object's 3x3 matrix (rotation times scale)
// Flags that make setupGenericObject place an object some other way than resting
// on its bounding box (0x2: sub_822128E8 instead of sub_82212550; 0x4, 0x8: other
// cases inside sub_82212550): those objects only get their matrix rescaled.
constexpr uint32_t kObjFlagsNotOnFloor = 0x2 | 0x4 | 0x8;

// How high above the floor the stage's floor placement (sub_82212550, called by
// setupGenericObject) puts an object's origin, for `model`: it takes the axis of
// the object's matrix closest to vertical and lifts the object by the model's
// bounding-box end on that axis times that axis' height component. `rot_y` = the
// vertical components of the object's 3 matrix rows (they include the scale).
// False if the model has no bounding box.
bool FloorLift(PPCContext& ctx, uint8_t* base, uint32_t model, const float rot_y[3], float* lift) {
  PPCContext call = ctx;
  call.r3.u64 = model;
  sub_82202DA8(call, base);  // the model's bounding-box node
  if (!call.r3.u32) return false;
  const uint32_t bbox = pd::weapons::LoadU32(base, call.r3.u32 + 4);  // {?, xmin, xmax, ymin, ymax, zmin, zmax}
  if (!bbox) return false;
  int axis = 0;  // as the game: the first of the largest
  if (std::fabs(rot_y[1]) > std::fabs(rot_y[axis])) axis = 1;
  if (std::fabs(rot_y[2]) > std::fabs(rot_y[axis])) axis = 2;
  const uint32_t low_end = bbox + 4 + uint32_t(axis) * 8;  // that axis' min, then max
  const float low = LoadF32(base, rot_y[axis] < 0 ? low_end + 4 : low_end);
  *lift = -rot_y[axis] * low;
  return true;
}

// Makes a weapon pickup's object hold weapon table entry `index`: a new model
// for it, made as setupPlaceWeapon (sub_821FE370), setupGenericObject
// (sub_821FDCF0) and objInit (sub_82203B50) make one, then the old model freed.
// Only for a pickup that is not on show (it is about to respawn). The weapon's
// models are loaded first if they are not yet: a weapon of the selection whose
// pickup the stage left out (player count or difficulty) was never loaded.
bool SetPickupWeapon(PPCContext& ctx, uint8_t* base, uint32_t prop, uint32_t obj, uint8_t index) {
  namespace weapons = pd::weapons;
  const uint32_t entry = weapons::EntryAddress(index);
  const uint8_t weapon_num = base[entry];
  const uint16_t model_num = weapons::LoadU16(base, entry + 6);
  const uint32_t state = weapons::kModelStates + uint32_t(model_num) * 8;

  PPCContext call = ctx;
  call.r3.u64 = model_num;
  sub_821FD640(call, base);  // setupLoadModeldef: the pickup's model
  call = ctx;
  call.r3.u64 = weapon_num;
  sub_82101298(call, base);  // the models its shots use (bolts, rockets...)
  const uint32_t file = weapons::LoadU32(base, state);
  if (!file) {
    REXLOG_WARN("[weapons] model {} of index {} did not load", model_num, index);
    return false;
  }

  call = ctx;
  call.r3.u64 = file;
  sub_8218E648(call, base);  // modelmgrInstantiateModelWithoutAnim
  const uint32_t model = call.r3.u32;
  if (!model) {
    REXLOG_WARN("[weapons] no free model instance for index {}", index);
    return false;
  }
  // As setupPlaceWeapon: each weapon has its own pickup scale (entry +8, 256 = 1.0).
  weapons::StoreU16(base, obj + weapons::kObjScale, weapons::LoadU16(base, entry + 8));

  // As objInit: the model knows its object, and its scale is the model table's.
  StoreU32(base, model + weapons::kModelObj, obj);
  base[model + 1] = 0;
  float scale = float(weapons::LoadU16(base, state + 6)) * weapons::kModelStateScaleUnit;
  // As setupGenericObject: times the object's own scale (256 = 1.0).
  scale *= float(weapons::LoadU16(base, obj + weapons::kObjScale)) / 256.0f;
  StoreF32(base, model + weapons::kModelScale, scale);

  const uint32_t old_model = weapons::LoadU32(base, obj + weapons::kObjModel);
  const float old_scale = old_model ? LoadF32(base, old_model + weapons::kModelScale) : 0.0f;
  if (old_scale > 0.0f) {
    // The stage placed the pickup for its first model: setupGenericObject scaled the
    // object's matrix (obj+28, 3x3, rows of 3 floats) by that model's scale
    // (sub_822438C8), and its floor placement lifted the object by that model's
    // bounding box. Without this a new weapon was drawn at a size made for the
    // old one, and rested at the old one's height (small ones floated).
    const float ratio = scale / old_scale;
    float rot_y[3];
    for (int row = 0; row < 3; ++row) rot_y[row] = LoadF32(base, obj + kObjMatrix + uint32_t(row * 3 + 1) * 4);
    float old_lift = 0.0f;
    float new_lift = 0.0f;
    const bool floor_placed = (weapons::LoadU32(base, obj + kObjFlags) & kObjFlagsNotOnFloor) == 0;
    if (floor_placed && FloorLift(ctx, base, old_model, rot_y, &old_lift)) {
      const float new_rot_y[3] = {rot_y[0] * ratio, rot_y[1] * ratio, rot_y[2] * ratio};
      if (FloorLift(ctx, base, model, new_rot_y, &new_lift)) {
        // The prop's position (prop+8: x, y, z); the respawn that follows this
        // hook (sub_821FD838) works out its rooms again from it.
        StoreF32(base, prop + 12, LoadF32(base, prop + 12) - old_lift + new_lift);
      }
    }
    for (uint32_t i = 0; i < 9; ++i) {
      StoreF32(base, obj + kObjMatrix + i * 4, LoadF32(base, obj + kObjMatrix + i * 4) * ratio);
    }
  }
  StoreU32(base, obj + weapons::kObjModel, model);
  weapons::StoreU16(base, obj + weapons::kObjModelNum, model_num);
  base[obj + weapons::kObjWeaponNum] = weapon_num;
  if (old_model) {
    call = ctx;
    call.r3.u64 = old_model;
    sub_8218E0D8(call, base);  // modelmgrFreeModel
  }

  // As the game's weapon init (sub_8221E410, after objInit): hide the muzzle flash.
  // A new gun model has its flash parts visible, which showed as a stretched fire
  // texture on the pickup. sub_8220D778 = weaponSetGunfireVisible(prop, visible,
  // room); room -1 = no flash light.
  call = ctx;
  call.r3.u64 = prop;
  call.r4.u64 = 0;
  call.r5.s64 = -1;
  sub_8220D778(call, base);
  return true;
}

// The ammo crates that hold pickup `obj`'s ammo get the ammo of weapon table
// entry `index` instead. setupCreateProps loads the ammo models of a crate's
// filled slots only, so those of newly filled slots are loaded here
// (setupLoadModeldef, sub_821FD640: nothing to do if already loaded).
void SetPickupCrates(PPCContext& ctx, uint8_t* base, uint32_t obj, uint8_t index) {
  namespace weapons = pd::weapons;
  for (weapons::Crate& crate : weapons::g_crates) {
    if (crate.weapon_obj != obj) continue;
    weapons::SetCrateAmmo(base, crate, index);
    for (int s = 0; s < weapons::kCrateSlotCount; ++s) {
      const uint32_t slot = crate.obj + weapons::kCrateSlots + uint32_t(s) * 4;
      const uint16_t model = weapons::LoadU16(base, slot);
      const uint16_t quantity = weapons::LoadU16(base, slot + 2);
      if (quantity == 0 || model == weapons::kNoModel) continue;
      PPCContext call = ctx;
      call.r3.u64 = model;
      sub_821FD640(call, base);
    }
  }
}
}  // namespace

// propEnable's start (sub_821F7518, r3 = the prop): a prop is put on show. Every
// PC calls it when a weapon pickup respawns: the host from the object tick, a
// joined PC from the host's respawn message. With the respawn shuffle on, a
// stage pickup that respawns first becomes a different weapon.
void PdPropEnable(PPCContext& ctx, uint8_t* base, uint32_t prop) {
  namespace weapons = pd::weapons;
  if (!weapons::g_match.shuffle || weapons::g_pickups.empty() || !prop) return;
  if (weapons::LoadU32(base, weapons::kLevelFrames) == 0) return;  // the stage is being made
  const uint32_t obj = weapons::LoadU32(base, prop + weapons::kPropObj);
  for (size_t i = 0; i < weapons::g_pickups.size(); ++i) {
    weapons::Pickup& pickup = weapons::g_pickups[i];
    if (pickup.obj != obj) continue;
    const uint32_t respawn = ++pickup.respawns;
    const uint8_t next = weapons::RespawnIndex(weapons::g_selection, pickup.index, weapons::g_match.seed,
                                               uint32_t(i), respawn);
    // SetPickupWeapon logs a warning when it fails; the pickup then keeps its weapon.
    if (next != pickup.index && SetPickupWeapon(ctx, base, prop, obj, next)) {
      pickup.index = next;
      SetPickupCrates(ctx, base, obj, next);
    }
    return;
  }
}

// A weapon pickup or ammo crate (`prop`) that another PC's player took, as the message about
// it is carried out: the game has just set its time to come back. On the host that time
// must run, because the host tells the others when it is back.
//
// The game doesn't tick a prop that has been out of this PC's sight for a while: it is
// "paused" (not active). For a pickup taken on this PC it wakes the prop (prop_unpause,
// in prop_execute_tick_operation), but its network code forgot to, so whatever a joined
// player took out of the host's sight never came back, for anyone.
void PdRemotePickupTaken(PPCContext& ctx, uint8_t* base, uint32_t prop) {
  constexpr uint32_t kPropState = 81;       // a prop's byte with the "active" bit
  constexpr uint8_t kPropActive = 0x10;     // set: it is ticked
  if (!rex::kernel::xam::netplay::IsHostingSession()) return;
  if (!prop || (base[prop + kPropState] & kPropActive)) return;
  PPCContext call = ctx;
  call.r3.u64 = prop;
  sub_821F89E0(call, base);  // prop_unpause
}

// setupCreateProps' ammo-crate case, where it skips the crate when its weapon has
// no ammo (`quantity` 0: Combat Boost, Cloaking Device...). True = make the crate.
// Two things differ from the game's own rule:
// - A custom weapon's own ammo goes in the crate's borrowed slot (pd_weapons.h).
// - With the respawn shuffle on, a pickup without ammo can later become a gun, so its
//   crate is made anyway, empty (as SetCrateAmmo leaves it for a weapon without ammo).
// Every PC has the same slots and shuffle flag, so all of them make the same
// crates in the same order (pickups are matched online by that order).
bool PdMakeCrate(uint8_t* base, uint32_t crate_obj, int quantity) {
  namespace weapons = pd::weapons;
  const bool game_makes_it = quantity > 0;
  const bool own_ammo = quantity == weapons::kCrateAsPickup;
  if (!own_ammo && (game_makes_it || !weapons::g_match.shuffle)) return game_makes_it;
  for (weapons::Crate& crate : weapons::g_crates) {
    if (crate.obj != crate_obj) continue;
    for (const weapons::Pickup& pickup : weapons::g_pickups) {
      if (pickup.obj != crate.weapon_obj) continue;
      weapons::SetCrateAmmo(base, crate, pickup.index);  // its own ammo, or empties it
      return true;
    }
    return false;  // its weapon is not a pickup that respawns (Nothing, Shield)
  }
  return false;
}

// mpGetMpWeaponByLocation (sub_821CC458) for a match with extra slots: the guest
// address of the weapon table entry spawn location `location` gets. False with no
// extra slots (the game's own function answers).
bool PdWeaponByLocation(const uint8_t* base, int32_t location, uint32_t* entry) {
  namespace weapons = pd::weapons;
  if (weapons::g_match.extra.empty()) return false;
  const uint8_t index = weapons::IndexForLocation(base, location, weapons::AllSlots(base, weapons::g_match));
  *entry = weapons::EntryAddress(index);
  return true;
}

// Each frame on a joined PC: asking for the host's weapon choice now starts the
// polling in the lobby, so it is there when the stage loads.
void PdWeaponsFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  if (!netplay::IsJoinedSession()) return;
  netplay::HostBlob blob;
  netplay::LatestHostBlob(pd::weapons::kBlobKey, &blob);
}

// ---- Solo stages as arenas (pd_stages.h) ---------------------------------------------

REXCVAR_DEFINE_BOOL(pd_solo_stages, true, "PerfectDark",
                    "Solo mission stages can be Combat Simulator arenas: their missing multiplayer "
                    "setup (spawn points, ...) is built when the stage loads. Every player needs this "
                    "build");
namespace {
// Calls a game function with up to two arguments; returns its r3.
template <typename Fn>
uint32_t CallGuest(Fn fn, PPCContext& ctx, uint8_t* base, uint32_t r3, uint32_t r4 = 0) {
  PPCContext call = ctx;
  call.r3.u64 = r3;
  call.r4.u64 = r4;
  fn(call, base);
  return call.r3.u32;
}
}  // namespace

// setup_load_files, right after the multiplayer setup file was loaded (r3 = the
// buffer). For a solo stage that file is an empty stub: this builds the stage's
// multiplayer setup and returns it instead (else the buffer it was given).
uint32_t PdSoloStageSetup(PPCContext& ctx, uint8_t* base, uint32_t loaded) {
  namespace stages = pd::stages;
  stages::g_built_stage = -1;  // until a solo stage's setup is built below
  if (!REXCVAR_GET(pd_solo_stages)) return loaded;
  if (stages::U32(base + stages::kMatchRunning) == 0) return loaded;  // the solo setup was loaded
  const uint32_t index = stages::U32(base + stages::kStageIndex);
  if (index >= stages::kStageCount) return loaded;
  const uint8_t* entry = base + stages::kStages + index * stages::kStageEntrySize;
  const int stagenum = stages::S16(entry + stages::kStageId);
  // A custom map (pd_custom_maps.h) has its own multiplayer setup, served as is.
  // It has no hills or case spots (yet), so those scenarios are played as Combat.
  if (pd::maps::FindByStage(uint32_t(stagenum))) {
    const uint8_t scenario = base[stages::kMpSetupScenario];
    if (!stages::ScenarioPlayableOnSoloStage(scenario)) {
      base[stages::kMpSetupScenario] = stages::kScenarioCombat;
      REXLOG_WARN("[maps] stage 0x{:02X}: scenario {} needs spots custom maps lack; playing Combat", stagenum,
                  scenario);
    }
    return loaded;
  }
  if (stages::SoloStageIndex(base, uint32_t(stagenum)) < 0) return loaded;  // a real arena

  // A scenario that needs hills or case spots, which the solo stages lack, is
  // played as Combat. Every PC has the host's scenario, so all of them switch.
  // The game creates the scenario's objects later, from the setup built below.
  const uint8_t scenario = base[stages::kMpSetupScenario];
  if (!stages::ScenarioPlayableOnSoloStage(scenario)) {
    base[stages::kMpSetupScenario] = stages::kScenarioCombat;
    REXLOG_WARN("[stages] stage 0x{:02X}: scenario {} needs spots solo stages lack; playing Combat", stagenum,
                scenario);
  }

  // Load the stage's pads file and solo setup with the game's own loader
  // (file_load_to_new: a new buffer in the stage's memory, freed with the stage).
  // The game loads the pads file again itself a moment later.
  const auto load = [&](uint16_t file, stages::PadsFile* out) {
    const uint32_t buffer = CallGuest(sub_82197200, ctx, base, file, stages::kLoadMethodDefault);
    out->data = base + buffer;
    out->size = stages::U32(base + stages::kFileInfo + uint32_t(file) * 8);
  };
  stages::PadsFile pads, solo;
  load(stages::U16(entry + stages::kStagePadsFile), &pads);
  load(stages::U16(entry + stages::kStageSetupFile), &solo);

  const int start_pad = stages::SoloStartPad(solo.data, solo.size);
  // Hand-picked spawn and weapon pads (pd_stage_layouts.h), if the stage has any.
  const stages::StageLayout* layout = stages::FindStageLayout(uint32_t(stagenum));
  const std::vector<int> no_pads;
  const std::vector<int>& chosen_spawns = layout ? layout->spawns : no_pads;
  const std::vector<int>& chosen_weapons = layout ? layout->weapons : no_pads;

  const std::vector<stages::Pad> spawns = stages::ChooseSpawns(pads, start_pad, chosen_spawns);
  if (spawns.empty()) {
    REXLOG_ERROR("[stages] stage 0x{:02X}: no pad to spawn on; keeping the game's empty setup", stagenum);
    return loaded;
  }

  // The solo setup's props, one command at a time (each command's length comes
  // from the game's own setup_get_cmd_length, sub_821FD198).
  std::vector<stages::SoloCommand> cmds;
  {
    const uint32_t solo_guest = uint32_t(solo.data - base);
    uint32_t offset = stages::U32(solo.data + 0x10);
    for (int n = 0; n < 10000 && offset + 4 <= solo.size; ++n) {
      if (solo.data[offset + 3] == stages::kTypeEnd) break;
      const uint32_t words = CallGuest(sub_821FD198, ctx, base, solo_guest + offset);
      if (words == 0 || offset + words * 4 > solo.size) break;
      cmds.push_back({offset, words});
      offset += words * 4;
    }
  }
  const std::vector<stages::LiftActivation> solo_lifts =
      stages::SoloLiftActivations(solo.data, solo.size, base + stages::kAiCommandLengths);
  const stages::CopiedProps props =
      stages::CopySoloProps(solo.data, solo.size, cmds, solo_lifts, layout && layout->no_doors);

  const std::vector<stages::WeaponSpawn> weapons = stages::ChooseWeaponSpawns(pads, spawns, chosen_weapons);

  stages::SetupWriter writer;
  for (const stages::Pad& pad : spawns) writer.spawn_pads.push_back(pad.num);
  // The weapon spawns first, as in the arenas' own setups; the solo objects after
  // them (their links are relative, so moving the block changes nothing).
  writer.props = stages::WeaponSpawnCommands(weapons);
  writer.props.insert(writer.props.end(), props.bytes.begin(), props.bytes.end());
  // Teleporter markers (pd_stage_layouts.h), after the solo objects: a basic object
  // has no links, so where it goes in the list doesn't matter.
  if (layout) {
    for (const stages::StageTeleporter& t : layout->teleporters) {
      if (t.marker_pad >= 0) stages::AppendMarker(writer.props, t.marker_pad);
    }
  }
  writer.lifts = props.lifts;
  const std::vector<uint8_t> setup = writer.Build();

  // The new setup goes in the stage's memory too (the allocator file_load_to_new
  // uses: size, pool 4 = the stage's).
  const uint32_t buffer = CallGuest(sub_8218DB98, ctx, base, uint32_t(setup.size()), 4);
  if (!buffer) {
    REXLOG_ERROR("[stages] stage 0x{:02X}: no memory for the setup ({} bytes)", stagenum, setup.size());
    return loaded;
  }
  std::memcpy(base + buffer, setup.data(), setup.size());

  // For the check that every PC built the same setup (CheckHostStageSetup): the
  // host sends its fingerprint; a joined PC compares it once the props are made.
  stages::g_built_stage = stagenum;
  stages::g_built_lift_stops = props.lift_stops;
  stages::g_built_fingerprint = stages::Fingerprint(setup);
  namespace netplay = rex::kernel::xam::netplay;
  if (netplay::IsHostingSession()) {
    const std::vector<uint8_t> blob = stages::EncodeBlob(stagenum, stages::g_built_fingerprint);
    netplay::SetHostBlob(stages::kBlobKey, blob.data(), blob.size());
  } else if (netplay::IsJoinedSession()) {
    netplay::HostBlob unused;
    netplay::LatestHostBlob(stages::kBlobKey, &unused);  // starts listening for the host's
  }

  int kept_total = 0;
  for (const auto& [type, count] : props.kept) kept_total += count;
  REXLOG_INFO("[stages] stage 0x{:02X}: built its multiplayer setup ({} bytes at 0x{:08X}): {} spawn points, "
              "{} weapon spawns, {} of the solo setup's {} commands kept, {} doors unlocked, {} lifts switched on",
              stagenum, setup.size(), buffer, spawns.size(), weapons.size(), kept_total, cmds.size(),
              props.unlocked, props.lifts.size());
  // Which object types were kept and left out ("type:count"), and the doors left out.
  {
    std::string kept, dropped;
    for (const auto& [type, count] : props.kept) kept += fmt::format(" {:02X}:{}", type, count);
    for (const auto& [type, count] : props.dropped) dropped += fmt::format(" {:02X}:{}", type, count);
    REXLOG_INFO("[stages] stage 0x{:02X}: kept types{}; left out{}; {} doors left closed (scripted)", stagenum, kept,
                dropped, props.still_closed);
  }
  for (const int padnum : props.dropped_doors) {
    stages::Pad pad;
    if (pads.Read(padnum, &pad)) {
      REXLOG_INFO("[stages] stage 0x{:02X}: door left out at pad {} ({:.0f} {:.0f} {:.0f}, room {})", stagenum,
                  padnum, pad.x, pad.y, pad.z, pad.room);
    } else {
      REXLOG_INFO("[stages] stage 0x{:02X}: door left out at pad {}", stagenum, padnum);
    }
  }

  return buffer;
}

// setup_load_files, right after the stage's pads file was loaded (at `loaded`): on a solo stage
// built above, the simulants' ways through lifts it doesn't have are cut (pd_stages.h).
void PdSoloStagePads(uint8_t* base, uint32_t loaded) {
  namespace stages = pd::stages;
  if (stages::g_built_stage < 0 || !loaded) return;
  const uint32_t index = stages::U32(base + stages::kStageIndex);
  const uint8_t* entry = base + stages::kStages + index * stages::kStageEntrySize;
  const uint32_t file = stages::U16(entry + stages::kStagePadsFile);
  const int cut = stages::CutMissingLifts(base + loaded, stages::U32(base + stages::kFileInfo + file * 8), stages::g_built_lift_stops);
  REXLOG_INFO("[stages] stage 0x{:02X}: {} working lifts, {} waypoint links through missing ones cut", stages::g_built_stage,
              stages::g_built_lift_stops.size(), cut);
}

// The game collects what a frame draws in two buffers, one for corners and matrices and one for drawing
// commands, and never looks whether they are full: what doesn't fit is written over the memory behind them, and
// the game crashes. It gives each 160 KB with three players, but a match with simulants can need more than twice
// that. This
// runs just before gfx_reset (sub_82146F90) allocates them for a stage, and puts bigger sizes in its two tables.
void PdDrawingBuffers(uint8_t* base) {
  constexpr uint32_t kCommandSizes = 0x825CBC0C, kCornerSizes = 0x825CBC2C;  // u32 for 1 to 8 players
  constexpr uint32_t kStagePool = 0x826300D0;  // the stage's memory: +4 next free place, +8 its end
  constexpr uint32_t kSize = 0x100000;         // 1 MB; four are taken, two of each kind
  const uint32_t room = GuestU32(base, kStagePool + 8) - GuestU32(base, kStagePool + 4);
  REXLOG_INFO("[draw] the frame's buffers: {} KB each, from {} KB of stage memory", kSize >> 10, room >> 10);
  for (uint32_t players = 0; players < 8; ++players) {
    SetGuestU32(base, kCornerSizes + players * 4, kSize);
    SetGuestU32(base, kCommandSizes + players * 4, kSize);
  }
}

// The arena name lists (sub_8227E590, sub_82281160) read a stage's name id from a
// 17-entry table, one entry past its end for a stage not in it (`offset` = the
// entry * 4). For such a stage: the solo stage's own name, or "Random".
uint32_t PdStageNameText(const uint8_t* base, uint32_t offset, uint32_t text) {
  namespace stages = pd::stages;
  if (offset < stages::kArenaNameCount * 4) return text;
  // A custom map: its borrowed name text (PerfectDarkApp::TickCustomMapNames).
  if (const pd::maps::Map* map = pd::maps::FindByStage(base[stages::kMpSetupStage])) return map->name_text;
  const uint16_t name = stages::SoloStageName(base, base[stages::kMpSetupStage]);
  return name ? name : stages::U32(base + stages::kArenaNameTexts + 16 * 4);
}

// The Arena row of Game Setup (its label, sub_821DA2C0) for a stage missing from
// g_MpArenas, where the game would show an empty label: the solo stage's name, as
// a string. 0 when the stage is not a solo stage either (the game's label stays).
uint32_t PdArenaRowLabel(PPCContext& ctx, uint8_t* base) {
  namespace stages = pd::stages;
  if (const pd::maps::Map* map = pd::maps::FindByStage(base[stages::kMpSetupStage])) {
    if (map->name_guest) return map->name_guest;
  }
  const uint16_t name = stages::SoloStageName(base, base[stages::kMpSetupStage]);
  return name ? CallGuest(sub_821886E8, ctx, base, name) : 0;  // text id -> string
}

// The pad marking keys, for hand-picking solo stage layouts (PerfectDarkApp::MarkPad).
REXCVAR_DEFINE_BOOL(pd_solo_mark_keys, false, "PerfectDark",
                    "For hand-picking solo stage layouts (pd_stage_layouts.h): in a match on a solo stage, "
                    "Home / End mark the pad you stand on as a spawn point / weapon spawn, Delete or Page Up "
                    "undoes, Shift+Home or Page Down logs the pads around you");

REXCVAR_DEFINE_BOOL(pd_solo_in_random, true, "PerfectDark",
                    "The Random arena can also pick the solo mission stages offered in the Arena "
                    "menu (only the host's setting counts online)");

// The Random arena's pick (sub_821D51A0, which returns a stage number): the game
// picks one of the 16 arenas. With pd_solo_in_random the solo stages of the Arena
// menu join the draw, all with the same chance. False: the game picks. Online only
// the host picks; the joined PCs get its stage.
bool PdRandomArena(uint32_t* stage) {
  namespace stages = pd::stages;
  if (!REXCVAR_GET(pd_solo_stages) || !REXCVAR_GET(pd_solo_in_random)) return false;
  const uint8_t* base = rex::system::kernel_state()->memory()->virtual_membase();
  static std::mt19937 rng(std::random_device{}());
  const int arenas = stages::kMpArenaRandomIndex;  // the 16 real arenas, not Random itself
  // The custom maps join the draw too.
  const int maps = pd::maps::Count();
  std::uniform_int_distribution<int> pick(0, arenas + stages::kSoloArenaCount + maps - 1);
  const int i = pick(rng);
  *stage = i < arenas ? uint32_t(stages::S16(base + stages::kMpArenas + uint32_t(i) * stages::kMpArenaSize))
           : i < arenas + stages::kSoloArenaCount ? stages::kSoloArenas[i - arenas]
                                                  : pd::maps::Get().maps[size_t(i - arenas - stages::kSoloArenaCount)].slot.stage;
  REXLOG_INFO("[stages] random arena: stage 0x{:02X}", *stage);
  return true;
}

// ---- The Detonator Crossbow, "Demolition Bow" in the game (pd_crossbow.h) --------------------------------------
// A custom weapon (pd_custom_weapons.h): the crossbow with Detonate as its
// secondary function, which explodes every Detonator bolt its player fired.
REXCVAR_DEFINE_INT32(pd_custom_tint_strength, 60, "PerfectDark",
                     "How strongly custom weapons (the Demolition Bow) show their colour: 0-100");
// (Not "pd_xbow_tint" any more: settings saved before the weapon had a model of its own have that one at
// "orange", which would paint over the model's own orange and graphite.)
REXCVAR_DEFINE_STRING(pd_xbow_gun_tint, "off", "PerfectDark",
                      "A colour over the whole Demolition Bow: red, orange, yellow, green, cyan, blue, purple, "
                      "pink, #RRGGBB, or off (its own colours)");
REXCVAR_DEFINE_STRING(pd_xbow_bolt_tint, "red", "PerfectDark",
                      "The light at the Demolition Bow's bolts' tails: red, orange, yellow, green, cyan, blue, "
                      "purple, pink, #RRGGBB, or off");
REXCVAR_DEFINE_BOOL(pd_xbow_bolt_blink, true, "PerfectDark",
                    "The Demolition Bow's bolts blink (true) or keep their colour steady (false)");
REXCVAR_DEFINE_STRING(pd_xbow_explosion, "medium", "PerfectDark",
                      "The Demolition Bow's bolt explosions: small (the Phoenix's), medium (a "
                      "SuperDragon grenade's), large (a rocket's), or an explosion type 1-25");
REXCVAR_DEFINE_INT32(pd_xbow_blast_radius, 120, "PerfectDark",
                     "Demolition Bow: its blast's reach as it goes off, units (0 = the explosion look's own). "
                     "Online, the host's");
REXCVAR_DEFINE_INT32(pd_xbow_damage_radius, 220, "PerfectDark",
                     "Demolition Bow: the reach its blast grows to, units (0 = the explosion look's own). "
                     "Online, the host's");
REXCVAR_DEFINE_DOUBLE(pd_xbow_damage, 0.3, "PerfectDark",
                      "Demolition Bow: its blast's damage (0 = the explosion look's own). Online, the host's");
REXCVAR_DEFINE_INT32(pd_xbow_power, 100, "PerfectDark",
                     "Demolition Bow: its bolts' own hit, % (the blast: pd_xbow_damage and its radii). Online, the host's");
REXCVAR_DEFINE_INT32(pd_xbow_fire_rate, 100, "PerfectDark",
                     "Demolition Bow: how soon it fires again, % (200 = twice as often). Online, the host's");
REXCVAR_DEFINE_INT32(pd_xbow_clip, 5, "PerfectDark", "Demolition Bow: its clip, bolts. Online, the host's");

// Each frame (game thread): which explosion this PC's Detonator bolts use. The
// host sends its own whenever it starts hosting or the setting changes; a joined
// PC asks twice a second for the host's latest (medium until it has one); with
// no session, its own setting.
namespace {
bool xbow_hosting = false;               // the host blob went out for this hosting session
pd::crossbow::Rules xbow_sent;           // the rules last sent
int xbow_poll_frames = 0;
}

void PdXbowNetFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace xbow = pd::crossbow;
  // The Detonator Crossbow's tint (cosmetic: each PC uses its own setting).
  pd::custom::g_tint[pd::custom::IndexOf(xbow::kWeaponDetonator)] =
      pd::custom::ParseTint(REXCVAR_GET(pd_xbow_gun_tint));
  pd::custom::g_tint_strength = uint32_t(std::clamp(REXCVAR_GET(pd_custom_tint_strength), 0, 100)) * 255 / 100;
  xbow::g_bolt_tint = pd::custom::ParseTint(REXCVAR_GET(pd_xbow_bolt_tint));
  xbow::g_bolt_blink = REXCVAR_GET(pd_xbow_bolt_blink);
  xbow::Rules own;
  own.explosion = xbow::ParseExplosion(REXCVAR_GET(pd_xbow_explosion));
  own.power = std::clamp(REXCVAR_GET(pd_xbow_power), 0, 1000);
  own.fire_rate = std::clamp(REXCVAR_GET(pd_xbow_fire_rate), 10, 1000);
  own.clip = std::clamp(REXCVAR_GET(pd_xbow_clip), 1, 255);
  own.blast_radius = std::clamp(REXCVAR_GET(pd_xbow_blast_radius), 0, 1000);
  own.damage_radius = std::clamp(REXCVAR_GET(pd_xbow_damage_radius), 0, 2000);
  own.damage = float(std::clamp(REXCVAR_GET(pd_xbow_damage), 0.0, 10.0));
  // The bolts explode as their own row (pd_crossbow.h "The bolts' own blast"), written from the
  // rules in force each frame (44 bytes; it also follows a change at once).
  const auto use = [](const xbow::Rules& r) {
    xbow::g_rules = r;
    xbow::InstallOwnRow(rex::system::kernel_state()->memory()->virtual_membase(), r);
    xbow::g_explosion = xbow::kOwnType;
  };
  if (netplay::IsHostingSession()) {
    if (!xbow_hosting || own != xbow_sent) {
      const std::vector<uint8_t> blob = xbow::EncodeBlob(own);
      netplay::SetHostBlob(xbow::kBlobKey, blob.data(), blob.size());
      REXLOG_INFO("[xbow] hosting: Detonator explosion type {}, power {}%, fire rate {}%, clip {}, blast radius {}, "
                  "damage radius {}, damage {:.2f} sent to the joined PCs", own.explosion, own.power, own.fire_rate,
                  own.clip, own.blast_radius, own.damage_radius, own.damage);
      xbow_hosting = true;
      xbow_sent = own;
    }
    use(own);
    return;
  }
  xbow_hosting = false;
  if (!netplay::IsJoinedSession()) {
    use(own);
    return;
  }
  if (++xbow_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  xbow::Rules host;  // the defaults until the host's are heard
  const bool heard = netplay::LatestHostBlob(xbow::kBlobKey, &blob) && xbow::DecodeBlob(blob.data, &host);
  if (!heard) host = xbow::Rules{};
  if (host != xbow::g_rules) {
    REXLOG_INFO("[xbow] joined: Detonator explosion type {}, power {}%, fire rate {}%, clip {}, blast radius {}, "
                "damage radius {}, damage {:.2f} ({})", host.explosion, host.power, host.fire_rate, host.clip,
                host.blast_radius, host.damage_radius, host.damage,
                heard ? "the host's" : "defaults, nothing heard from the host yet");
  }
  use(host);
}

// ---- The Shredder (pd_shredder.h) ----------------------------------------------------
// A custom weapon (0x52): a Shotgun whose shots ricochet and lose energy. The rules are the
// host's; how it looks is each PC's own.
REXCVAR_DEFINE_DOUBLE(pd_shred_damage, 4.5, "PerfectDark",
                      "The Shredder: Ricochet's damage on a direct hit (full health = 8). Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_loss, 25, "PerfectDark",
                     "The Shredder: how much of its damage Ricochet's bolt loses at each bounce, %. Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_bounces, 8, "PerfectDark",
                     "The Shredder: how many times Ricochet's bolt bounces, 0-20. Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_shells, 2, "PerfectDark",
                     "The Shredder: how many shells Ricochet costs. Host's setting");
REXCVAR_DEFINE_DOUBLE(pd_shred_split_damage, 3.0, "PerfectDark",
                      "The Shredder: Scatter's damage on a direct hit, before it splits. Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_shards, 8, "PerfectDark",
                     "The Shredder: how many shards Scatter splits into. Host's setting");
REXCVAR_DEFINE_DOUBLE(pd_shred_shard_damage, 1.0, "PerfectDark", "The Shredder: a shard's damage. Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_shard_loss, 35, "PerfectDark",
                     "The Shredder: how much of its damage a shard loses at each bounce, %. Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_shard_bounces, 5, "PerfectDark",
                     "The Shredder: how many times a shard bounces, 0-20. Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_speed, 100, "PerfectDark",
                     "The Shredder: how fast its bolts fly, units in a 60th of a second. Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_fire_rate, 100, "PerfectDark",
                     "The Shredder: how soon it fires again, % (200 = twice as often). Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_clip, 9, "PerfectDark", "The Shredder: its clip, shells. Host's setting");
REXCVAR_DEFINE_INT32(pd_shred_beam_look, 1, "PerfectDark",
                     "The Shredder: its bolts' look: 0 the Cyclone's blue comet, 1 the Mauler's comet in electric blue, "
                     "2 the same with a longer, whiter core");
REXCVAR_DEFINE_STRING(pd_shred_beam_tint, "white", "PerfectDark",
                      "The Shredder: a colour laid over its bolts and waves (white = their own blue): a colour name or #RRGGBB");
REXCVAR_DEFINE_INT32(pd_shred_beam_width, 100, "PerfectDark", "The Shredder: its bolts' width, %");
REXCVAR_DEFINE_INT32(pd_shred_beam_length, 100, "PerfectDark", "The Shredder: its bolts' length, %");
REXCVAR_DEFINE_INT32(pd_shred_wave_size, 100, "PerfectDark",
                     "The Shredder: the size of the energy waves its ricochets make, % (0 = none)");
REXCVAR_DEFINE_INT32(pd_shred_sound, 1, "PerfectDark",
                     "The Shredder: the energy gun heard with the Shotgun's blast in its shots: 0 none, 1 the Laser, "
                     "2 the Mauler, 3 the Phoenix, 4 the Callisto");
REXCVAR_DEFINE_INT32(pd_shred_pitch, 115, "PerfectDark",
                     "The Shredder: the pitch of the blast in its shots, % of the Shotgun's (Ricochet's is lower still)");
// Custom gun models: loose files over packed ones (pd_file_override.h).
REXCVAR_DEFINE_BOOL(pd_file_override, false, "PerfectDark",
                    "Custom gun models: use the override folder's file_XXXX.bin instead of packed file XXXX "
                    "(assets\\DataFiles\\override; in a release, resources\\modpack)");

REXCVAR_DEFINE_BOOL(pd_custom_maps, true, "PerfectDark",
                    "Custom maps: the maps in DataFiles\\custom_maps (a release: modpack\\custom_maps) are offered "
                    "in Game Setup > Arena, group Custom Maps. Every PC in a match needs the same maps");

// Where the override files are:
//   dev build:      <exe folder>\assets\DataFiles\override
//   release layout: resources\modpack (the exe is in resources\runtime). The friends
//                   release ships the custom gun models there (tools\Make-Release.ps1),
//                   apart from resources\assets, which the launcher replaces as a
//                   whole on every import.
void PdFileOverrideStartup() {
  wchar_t exe[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  const auto exe_folder = std::filesystem::path(std::wstring(exe, n)).parent_path();
  const bool release_layout = _wcsicmp(exe_folder.filename().c_str(), L"runtime") == 0;  // as OnConfigurePaths
  const auto folder = release_layout ? exe_folder.parent_path() / L"modpack"
                                     : exe_folder / L"assets" / L"DataFiles" / L"override";
  pd::fileoverride::Load(folder, REXCVAR_GET(pd_file_override));
  // The saved simulants and squads that came with a release go into the player's own roster
  // (pd_sim_roster.h). They wear the pack's faces and outfits, so only when those are on.
  if (release_layout && REXCVAR_GET(pd_file_override)) {
    pd::sim_roster::MergePack(REXCVAR_GET(pd_sims_roster), folder / L"simulants.toml");
  }
  // Photo faces (pd_perfect_heads.h): faces.toml beside their files.
  pd::perfect_heads::Load(folder, REXCVAR_GET(pd_file_override));
  // Custom outfits (pd_outfits.h): outfits.toml beside their files.
  pd::outfits::Load(folder, REXCVAR_GET(pd_file_override));
  // Custom maps (pd_custom_maps.h): DataFiles\custom_maps next to the override folder
  // (a release: modpack\custom_maps).
  const auto maps = release_layout ? folder / L"custom_maps" : folder.parent_path() / L"custom_maps";
  pd::maps::Load(maps, REXCVAR_GET(pd_custom_maps));
}

// Each frame (game thread): every PC in a match must have the same override files
// (custom gun models are drawn from them on every PC). The host sends its files'
// fingerprint (blob "GUNM": u32 count, u32 hash); a joined PC compares it twice a
// second and logs once whenever the answer changes. Nothing is blocked: a PC with
// other files just draws other models.
namespace {
bool gunm_hosting = false;
int gunm_poll_frames = 0;
int gunm_last_result = -1;  // -1 unknown, 0 same, 1 different, 2 host sent nothing
constexpr uint32_t kGunmBlobKey = 0x47554E4D;  // "GUNM"
}  // namespace

void PdFileOverrideNetFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  const auto& s = pd::fileoverride::Get();
  if (!s.enabled) return;
  const uint8_t mine[8] = {uint8_t(s.count >> 24), uint8_t(s.count >> 16), uint8_t(s.count >> 8), uint8_t(s.count),
                           uint8_t(s.fingerprint >> 24), uint8_t(s.fingerprint >> 16), uint8_t(s.fingerprint >> 8),
                           uint8_t(s.fingerprint)};
  if (netplay::IsHostingSession()) {
    if (!gunm_hosting) {
      netplay::SetHostBlob(kGunmBlobKey, mine, sizeof(mine));
      REXLOG_INFO("[gunmodel] hosting: override fingerprint {:08X} ({} files) sent", s.fingerprint, s.count);
      gunm_hosting = true;
    }
    return;
  }
  gunm_hosting = false;
  if (!netplay::IsJoinedSession() || ++gunm_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  int result = 2;
  if (netplay::LatestHostBlob(kGunmBlobKey, &blob) && blob.data.size() >= sizeof(mine)) {
    result = std::memcmp(blob.data.data(), mine, sizeof(mine)) == 0 ? 0 : 1;
  }
  // The host's fingerprint can arrive a moment after joining: "nothing sent" only counts
  // after 5 seconds of polls.
  if (result == 2 && gunm_poll_frames < 300) return;
  if (result != gunm_last_result) {
    if (result == 0) REXLOG_INFO("[gunmodel] joined: the host has the same override files ({:08X})", s.fingerprint);
    else if (result == 1) REXLOG_WARN("[gunmodel] joined: the host's override files DIFFER from this PC's: custom guns "
                                      "may look different here");
    else REXLOG_WARN("[gunmodel] joined: the host sent no override fingerprint (no override files there?)");
    gunm_last_result = result;
  }
}

// Each frame (game thread): the custom maps' files must be the same on every PC
// (each PC loads the map from its own files). Like "GUNM" above: the host sends a
// fingerprint of all its maps (blob "MAPS": u32 count, u32 hash); a joined PC
// compares it twice a second and warns on screen once when they differ.
namespace {
bool maps_hosting = false;
int maps_poll_frames = 0;
int maps_last_result = -1;
constexpr uint32_t kMapsBlobKey = 0x4D415053;  // "MAPS"
}  // namespace

void PdCustomMapsNetFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  const auto& s = pd::maps::Get();
  const uint32_t count = uint32_t(s.maps.size());
  const uint8_t mine[8] = {uint8_t(count >> 24), uint8_t(count >> 16), uint8_t(count >> 8), uint8_t(count),
                           uint8_t(s.fingerprint >> 24), uint8_t(s.fingerprint >> 16), uint8_t(s.fingerprint >> 8),
                           uint8_t(s.fingerprint)};
  if (netplay::IsHostingSession()) {
    if (!maps_hosting) {
      netplay::SetHostBlob(kMapsBlobKey, mine, sizeof(mine));
      REXLOG_INFO("[maps] hosting: {} custom map(s), fingerprint {:08X} sent", count, s.fingerprint);
      maps_hosting = true;
    }
    return;
  }
  maps_hosting = false;
  if (!netplay::IsJoinedSession()) {
    maps_poll_frames = 0;
    maps_last_result = -1;
    return;
  }
  if (++maps_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  int result = 2;
  if (netplay::LatestHostBlob(kMapsBlobKey, &blob) && blob.data.size() >= sizeof(mine)) {
    result = std::memcmp(blob.data.data(), mine, sizeof(mine)) == 0 ? 0 : 1;
  }
  if (result == 2 && maps_poll_frames < 300) return;
  if (result != maps_last_result) {
    if (result == 0) {
      REXLOG_INFO("[maps] joined: the host has the same custom maps ({:08X})", s.fingerprint);
    } else if (result == 1) {
      REXLOG_WARN("[maps] joined: the host's custom maps DIFFER from this PC's");
      netplay::ShowNotice("The host's custom maps differ from yours: a custom map may not load or play right.");
    } else {
      REXLOG_WARN("[maps] joined: the host sent no custom maps fingerprint (an older build?)");
    }
    maps_last_result = result;
  }
}

// Each frame (game thread): the rules this PC's Shredders use. The host sends its own whenever
// it starts hosting or they change; a joined PC asks twice a second for the host's latest (the
// defaults until it has them); with no session, its own settings. As PdXbowNetFrame does.
namespace {
bool shred_hosting = false;
pd::shredder::Rules shred_sent;
uint32_t shred_poll_frames = 0;

pd::shredder::Rules PdShredOwnRules() {
  pd::shredder::Rules r;
  r.damage = float(std::clamp(REXCVAR_GET(pd_shred_damage), 0.0, 100.0));
  r.loss = std::clamp(REXCVAR_GET(pd_shred_loss), 0, 100);
  r.bounces = std::clamp(REXCVAR_GET(pd_shred_bounces), 0, 20);
  r.shells = std::clamp(REXCVAR_GET(pd_shred_shells), 1, 9);
  r.split_damage = float(std::clamp(REXCVAR_GET(pd_shred_split_damage), 0.0, 100.0));
  r.shards = std::clamp(REXCVAR_GET(pd_shred_shards), 1, 16);
  r.shard_damage = float(std::clamp(REXCVAR_GET(pd_shred_shard_damage), 0.0, 100.0));
  r.shard_loss = std::clamp(REXCVAR_GET(pd_shred_shard_loss), 0, 100);
  r.shard_bounces = std::clamp(REXCVAR_GET(pd_shred_shard_bounces), 0, 20);
  r.speed = std::clamp(REXCVAR_GET(pd_shred_speed), 20, 1000);
  r.fire_rate = std::clamp(REXCVAR_GET(pd_shred_fire_rate), 10, 1000);
  r.clip = std::clamp(REXCVAR_GET(pd_shred_clip), 1, 100);
  // A clip that can't hold one Ricochet shot would never fire it.
  r.shells = std::min(r.shells, r.clip);
  return r;
}
void PdShredLogRules(const char* who, const pd::shredder::Rules& r) {
  REXLOG_INFO("[shred] {}: Ricochet {:.2f}, -{}% a bounce, {} bounces, {} shells; Scatter {:.2f}, {} shards of {:.2f}, "
              "-{}% a bounce, {} bounces; speed {}, fire rate {}%, clip {}",
              who, r.damage, r.loss, r.bounces, r.shells, r.split_damage, r.shards, r.shard_damage, r.shard_loss,
              r.shard_bounces, r.speed, r.fire_rate, r.clip);
}

void PdShredRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace sh = pd::shredder;
  const sh::Rules own = PdShredOwnRules();
  if (netplay::IsHostingSession()) {
    if (!shred_hosting || own != shred_sent) {
      const std::vector<uint8_t> blob = sh::EncodeBlob(own);
      netplay::SetHostBlob(sh::kBlobKey, blob.data(), blob.size());
      PdShredLogRules("hosting: rules sent to the joined PCs", own);
      shred_hosting = true;
      shred_sent = own;
    }
    sh::g_rules = own;
    return;
  }
  shred_hosting = false;
  if (!netplay::IsJoinedSession()) {
    sh::g_rules = own;
    return;
  }
  if (++shred_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  sh::Rules host;  // the defaults until the host's are heard
  const bool heard = netplay::LatestHostBlob(sh::kBlobKey, &blob) && sh::DecodeBlob(blob.data, &host);
  if (host != sh::g_rules) PdShredLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  sh::g_rules = host;
}
}  // namespace

// Each frame (game thread): the rules and this PC's own look.
void PdShredFrame(uint8_t* base) {
  namespace sh = pd::shredder;
  sh::g_look = std::clamp(REXCVAR_GET(pd_shred_beam_look), 0, sh::kLooks - 1);
  sh::g_width = 18.0f * float(std::clamp(REXCVAR_GET(pd_shred_beam_width), 10, 1000)) / 100.0f;
  sh::g_length = 700.0f * float(std::clamp(REXCVAR_GET(pd_shred_beam_length), 10, 400)) / 100.0f;
  sh::g_sound = std::clamp(REXCVAR_GET(pd_shred_sound), 0, sh::kSoundLooks - 1);
  sh::g_pitch = float(std::clamp(REXCVAR_GET(pd_shred_pitch), 25, 200)) / 100.0f;
  sh::g_wave_scale = float(std::clamp(REXCVAR_GET(pd_shred_wave_size), 0, 1000)) / 100.0f;
  const uint32_t tint = pd::custom::ParseTint(REXCVAR_GET(pd_shred_beam_tint));
  sh::g_tint = tint == pd::custom::kNoTint ? 0xFFFFFF : tint;
  PdShredRulesFrame();
  if (pd::custom::g_installed) sh::ApplyDamage(base);
}

namespace {
namespace rico = pd::ricochet;

rico::Vec RicoLoadVec(const uint8_t* base, uint32_t address) {
  const pd::player::Vec v = pd::player::LoadVec(base, address);
  return {v.x, v.y, v.z};
}
void RicoStoreVec(uint8_t* base, uint32_t address, rico::Vec v) { pd::player::StoreVec(base, address, {v.x, v.y, v.z}); }

// Guest scratch memory for the game calls below: under the game's stack, as the
// crossbow's scorch fix does. The callee's stack starts under it.
struct RicoScratch {
  uint32_t from, to, hit, normal, inrooms, aboverooms, best, rooms;
  // For the visible-geometry test (RicoFindWallVisible). +192..+240 is RicoSparks'.
  uint32_t final_rooms, crossed, hitthing, seg_from, seg_to, room_list;
  explicit RicoScratch(const PPCContext& ctx) {
    from = ctx.r1.u32 - 0x400;
    to = from + 16;
    hit = from + 32;
    normal = from + 48;
    inrooms = from + 64;      // 21 s16
    aboverooms = from + 112;  // 21 s16
    best = from + 160;        // s16
    rooms = from + 168;       // {room, -1}
    final_rooms = from + 256; // 16 s16
    crossed = from + 288;     // 31 s16
    hitthing = from + 352;    // struct hitthing (N64: 48 bytes; 128 kept)
    seg_from = from + 480;
    seg_to = from + 496;
    room_list = from + 512;   // {room, -1}
    safe_rooms = from + 520;  // RicoSafeRooms' copy: up to kMaxSafeRooms s16 + -1
  }
  uint32_t safe_rooms;
  // portal_find_rooms copies only the first 8 entries (16 bytes) of its start list and
  // then walks it to the -1: 7 rooms + the -1 always fit.
  static constexpr int kMaxSafeRooms = 7;
  uint32_t Stack() const { return from - 0x200; }
};

// The stage's room count (g_Vars+1244: the renderer loops over the rooms up to it).
int32_t RicoRoomCount(const uint8_t* base) { return int32_t(pd::player::LoadU32(base, 0x82648BF8 + 1244)); }
bool RicoValidRoom(const uint8_t* base, int32_t room) { return room >= 0 && room < RicoRoomCount(base); }

// A copy of the room list at `list` (s16s ending in -1) with only real room numbers,
// for the game's room and portal functions: they index per-room arrays by these
// numbers without checking, and a bad number wrote far past them (the client crash of
// 2026-11-30: the visible-room count and the prop list were overwritten while
// simulants fired the Carom LX Stream: a simulant's list on a joined PC could be longer
// than portal_find_rooms copies, so the copy had no -1 at its end).
uint32_t RicoSafeRooms(uint8_t* base, const RicoScratch& s, uint32_t list) {
  namespace pl = pd::player;
  int kept = 0;
  for (int i = 0; i < 16 && kept < RicoScratch::kMaxSafeRooms; ++i) {
    const int16_t r = pl::LoadS16(base, list + uint32_t(i) * 2);
    if (r == -1) break;
    if (RicoValidRoom(base, r)) pl::StoreS16(base, s.safe_rooms + uint32_t(kept++) * 2, r);
  }
  pl::StoreS16(base, s.safe_rooms + uint32_t(kept) * 2, -1);
  return s.safe_rooms;
}

// The rooms point `pos` is in, as an s16 list ending in -1 (what the line test
// starts from): bg_find_rooms_by_pos's rooms the point is in, else the rooms it
// is above, else the closest room. Returns the list's address.
uint32_t RicoRoomsAt(PPCContext& ctx, uint8_t* base, const RicoScratch& s, rico::Vec pos) {
  namespace pl = pd::player;
  RicoStoreVec(base, s.from, pos);
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = s.from;
  call.r4.u64 = s.inrooms;
  call.r5.u64 = s.aboverooms;
  call.r6.u64 = 20;
  call.r7.u64 = s.best;
  sub_820D56C8(call, base);  // bg_find_rooms_by_pos(pos, inrooms, aboverooms, 20, &bestroom)
  if (pl::LoadS16(base, s.inrooms) >= 0) return s.inrooms;
  if (pl::LoadS16(base, s.aboverooms) >= 0) return s.aboverooms;
  pl::StoreS16(base, s.rooms, pl::LoadS16(base, s.best));
  pl::StoreS16(base, s.rooms + 2, -1);
  return s.rooms;
}

// Follows the line from `from` to `to` (starting in `rooms`) to the first wall
// or door (`types`: rico::kCdType*) it meets. True with the wall's point and unit normal (facing back
// along the line) if it meets one.
bool RicoFindWall(PPCContext& ctx, uint8_t* base, const RicoScratch& s, rico::Vec from, rico::Vec to,
                  uint32_t rooms, rico::Vec* at, rico::Vec* normal, uint32_t types = rico::kCdTypeWalls) {
  RicoStoreVec(base, s.from, from);
  RicoStoreVec(base, s.to, to);
  rooms = RicoSafeRooms(base, s, rooms);
  if (pd::player::LoadS16(base, rooms) < 0) return false;
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = s.from;
  call.r4.u64 = rooms;
  call.r5.u64 = s.to;
  call.r6.u64 = types;
  sub_820E4E88(call, base);  // cd_test_los_oobok_findclosest_autoflags: 0 = it hit something
  if (call.r3.s32 != 0) return false;
  call.r3.u64 = s.hit;
  call.r4.u64 = 0;
  call.r5.u64 = 0;
  sub_820DDDC0(call, base);  // cd_get_obstacle_pos
  call.r3.u64 = s.normal;
  sub_820E7070(call, base);  // cd_get_obstacle_normal
  *at = RicoLoadVec(base, s.hit);
  rico::Vec n = RicoLoadVec(base, s.normal);
  const float len = rico::Length(n);
  if (len < 0.001f) return false;
  n = n * (1.0f / len);
  if (rico::Dot(to - from, n) > 0) n = n * -1.0f;  // the side the line comes from
  *normal = n;
  return true;
}

// The first character, a player or a simulant, the segment from -> to meets, other
// than `skip` (a chr, 0 = none), and how far along it (0 = from, 1 = to); 0 if none.
// Each is a vertical capsule kPlayerRadius thick: a player's from its feet (the prop is
// at eye height: feet = eye - eye height) to just above the eyes; a simulant's from its
// ground to its height (pd::chr::BotBody). Characters dying or dead (chr+7 actiontype
// 4/5, N64 ACT_DIE/ACT_DEAD) are not hit.
uint32_t FirstChr(const uint8_t* base, rico::Vec from, rico::Vec to, uint32_t skip, float* along = nullptr) {
  namespace pl = pd::player;
  namespace ch = pd::chr;
  uint32_t best = 0;
  float best_s = 2.0f;
  auto test = [&](uint32_t chr, rico::Vec feet, rico::Vec head) {
    float s = 0.0f;
    if (rico::SegmentDistance2(from, to, feet, head, &s) <= rico::kPlayerRadius * rico::kPlayerRadius && s < best_s) {
      best = chr;
      best_s = s;
    }
  };
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pl::Player(base, n);
    const uint32_t prop = pl::PropOf(base, player);
    if (!prop) continue;
    const uint32_t chr = pl::LoadU32(base, prop + 4);
    if (!chr || chr == skip || ch::IsDown(base, chr)) continue;
    const rico::Vec eye = RicoLoadVec(base, prop + pl::kPropPos);
    float eye_height = pl::LoadF32(base, player + pl::kEyeHeight);
    if (!(eye_height > 20.0f && eye_height < 400.0f)) eye_height = 160.0f;
    test(chr, {eye.x, eye.y - eye_height, eye.z}, {eye.x, eye.y + rico::kPlayerAboveEyes, eye.z});
  }
  for (int n = 0;; ++n) {
    const uint32_t chr = ch::Bot(base, n);
    if (!chr) break;
    if (chr == skip || ch::IsDown(base, chr) || !ch::PropOfChr(base, chr)) continue;
    pl::Vec feet, head;
    ch::BotBody(base, chr, &feet, &head);
    test(chr, {feet.x, feet.y, feet.z}, {head.x, head.y, head.z});
  }
  if (along) *along = best_s;
  return best;
}

// The chr of a prop (prop+4), 0 for none.
uint32_t ChrOfProp(const uint8_t* base, uint32_t prop) { return prop ? pd::player::LoadU32(base, prop + 4) : 0; }

// The first wall, floor or ceiling on the line from -> to, as the game's bullets
// find it (shot_calculate_hits, N64 prop.c ~685): the rooms the line crosses
// (portal_find_rooms sub_820DC1A8(from, to, fromrooms, finalrooms, crossed, 30))
// and in each the room's VISIBLE triangles (bg_test_hit_in_room sub_820D4DC8(from,
// to, room, &hitthing): hitthing +0 the point, +0x0C the surface normal). The
// collision geometry RicoFindWall uses stops below high walls and ceilings
// nobody can reach (the user's check: shots there made sparks but no bounce).
// True with the nearest hit's point, unit normal (facing back along the line)
// and room.
bool RicoFindWallVisible(PPCContext& ctx, uint8_t* base, const RicoScratch& s, rico::Vec from, rico::Vec to,
                         uint32_t fromrooms, rico::Vec* at, rico::Vec* normal, int16_t* room) {
  namespace pl = pd::player;
  RicoStoreVec(base, s.seg_from, from);
  RicoStoreVec(base, s.seg_to, to);
  pl::StoreS16(base, s.crossed, -1);
  fromrooms = RicoSafeRooms(base, s, fromrooms);
  if (pl::LoadS16(base, fromrooms) < 0) return false;
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = s.seg_from;
  call.r4.u64 = s.seg_to;
  call.r5.u64 = fromrooms;
  call.r6.u64 = s.final_rooms;
  call.r7.u64 = s.crossed;
  call.r8.u64 = 30;
  sub_820DC1A8(call, base);  // portal_find_rooms
  bool found = false;
  float best = 0.0f;
  for (int i = 0; i < 30; ++i) {
    const int16_t r = pl::LoadS16(base, s.crossed + uint32_t(i) * 2);
    if (r < 0) break;
    if (!RicoValidRoom(base, r)) continue;  // (never seen: the game's own list)
    call = ctx;
    call.r1.u64 = s.Stack();
    call.r3.u64 = s.seg_from;
    call.r4.u64 = s.seg_to;
    call.r5.u64 = uint32_t(int32_t(r));
    call.r6.u64 = s.hitthing;
    sub_820D4DC8(call, base);  // bg_test_hit_in_room
    if (call.r3.u32 == 0) continue;
    const rico::Vec p = RicoLoadVec(base, s.hitthing);
    const float d = rico::Dot(p - from, to - from);
    if (d <= 0.0f || (found && d >= best)) continue;  // behind the start, or farther than one already found
    rico::Vec n = RicoLoadVec(base, s.hitthing + 12);
    const float len = rico::Length(n);
    if (len < 0.001f) continue;
    n = n * (1.0f / len);
    if (rico::Dot(to - from, n) > 0) n = n * -1.0f;
    found = true;
    best = d;
    *at = p;
    *normal = n;
    *room = r;
  }
  return found;
}

// The wall a shot fired from `pos` along `dir` (unit) ended on: its point,
// normal and room (-1 when only the collision test found it). Tried in order:
//   1. the game's own test (RicoFindWallVisible) from the eye to just past the
//      game's hit point `hitpos` (where the shot's beam ends and the game made
//      its sparks), from the shooter's rooms;
//   2. the collision geometry around the game's hit point;
//   3. the collision geometry along the line from the eye.
// False if none finds a wall.
bool RicoFirstWall(PPCContext& ctx, uint8_t* base, const RicoScratch& s, uint32_t shooter_prop, rico::Vec pos,
                   rico::Vec dir, rico::Vec hitpos, float range, rico::Vec* at, rico::Vec* n, int16_t* room) {
  *room = -1;
  if (RicoFindWallVisible(ctx, base, s, pos, hitpos + dir * rico::kProbe, shooter_prop + pd::player::kPropRooms, at, n,
                          room)) {
    return true;
  }
  const rico::Vec a = hitpos - dir * rico::kProbe, b = hitpos + dir * rico::kProbe;
  return RicoFindWall(ctx, base, s, a, b, RicoRoomsAt(ctx, base, s, a), at, n) ||
         RicoFindWall(ctx, base, s, pos, pos + dir * range, shooter_prop + pd::player::kPropRooms, at, n);
}

// beam_create(beam, weapon, from, to) on a beam of ours.
void RicoBeamCreate(PPCContext& ctx, uint8_t* base, uint32_t beam, int8_t weapon, rico::Vec from, rico::Vec to) {
  const RicoScratch s(ctx);
  RicoStoreVec(base, s.from, from);
  RicoStoreVec(base, s.to, to);
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = beam;
  call.r4.u64 = uint32_t(int32_t(weapon));
  call.r5.u64 = s.from;
  call.r6.u64 = s.to;
  sub_82182130(call, base);
}

// Sparks where a bounce meets a wall, as the game makes them where a shot hits
// one: sparks_create(room, no prop, position, the shot's direction, the wall's
// normal, the default type).
void RicoSparks(PPCContext& ctx, uint8_t* base, rico::Vec at, rico::Vec dir, rico::Vec normal) {
  namespace pl = pd::player;
  const RicoScratch s(ctx);
  const uint32_t rooms = RicoRoomsAt(ctx, base, s, at + normal * rico::kOffWall);
  const int16_t room = pl::LoadS16(base, rooms);
  if (!RicoValidRoom(base, room)) return;
  const uint32_t pos = s.from + 192, d = pos + 16, nrm = pos + 32;  // past what RicoRoomsAt uses
  RicoStoreVec(base, pos, at);
  RicoStoreVec(base, d, dir);
  RicoStoreVec(base, nrm, normal);
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = uint32_t(int32_t(room));
  call.r4.u64 = 0;
  call.r5.u64 = pos;
  call.r6.u64 = d;
  call.r7.u64 = nrm;
  call.r8.u64 = rico::kSparkTypeDefault;
  sub_8215CD58(call, base);  // sparks_create
}

}  // namespace

// ---- The Shredder: its shots (pd_shredder.h) ---------------------------------------------

int PdPlaySoundAt(PPCContext& ctx, uint8_t* base, uint16_t sound, const pd::player::Vec& at, float pitch = -1.0f);

// Is there a pane of glass between two points? (`at`, `normal`: where, and the way it faces.) The panes are
// listed once a frame, by the first who asks.
bool GlassBetween(const uint8_t* base, rico::Vec a, rico::Vec b, rico::Vec* at = nullptr, rico::Vec* normal = nullptr) {
  static uint32_t frame = ~0u;
  const uint32_t now = pd::player::LoadU32(base, pd::player::kLevelFrames);
  if (now != frame) pd::glass::Collect(base);
  frame = now;
  return pd::glass::Between(a, b, at, normal);
}

namespace {
// Finds the next surface of `b`, which flies from `start` along b.dir: fills to_go, wall,
// normal and room. `room` = the room `start` is in (-1 = look it up). First as the game's
// bullets do (the visible walls, floors and ceilings), else the collision geometry; then a
// door or an object (a crate, a pane of glass) that stands before it.
void ShredNextSurface(PPCContext& ctx, uint8_t* base, pd::shredder::Bolt& b, rico::Vec start, int16_t room) {
  namespace pl = pd::player;
  const RicoScratch s(ctx);
  const rico::Vec reach_end = start + b.dir * rico::kReach;
  uint32_t rooms;
  if (RicoValidRoom(base, room)) {
    pl::StoreS16(base, s.room_list, room);
    pl::StoreS16(base, s.room_list + 2, -1);
    rooms = s.room_list;
  } else {
    rooms = RicoRoomsAt(ctx, base, s, start);
  }
  rico::Vec at = reach_end;
  b.room = -1;
  b.wall = RicoFindWallVisible(ctx, base, s, start, reach_end, rooms, &at, &b.normal, &b.room);
  if (!b.wall) {
    b.room = -1;
    b.wall = RicoFindWall(ctx, base, s, start, reach_end, RicoRoomsAt(ctx, base, s, start), &at, &b.normal);
  }
  rico::Vec door_at, door_normal;
  if (RicoFindWall(ctx, base, s, start, at, RicoRoomsAt(ctx, base, s, start), &door_at, &door_normal,
                   rico::kCdTypeProps)) {
    b.wall = true;
    b.room = -1;
    b.normal = door_normal;
    at = door_at;
  }
  if (GlassBetween(base, start, at, &door_at, &door_normal)) {
    b.wall = true;
    b.room = -1;
    b.normal = door_normal;
    at = door_at;
  }
  b.pos = start;
  b.to_go = rico::Length(at - start);
}

// The energy gun's shot over the Shotgun's blast, where the new bolt `b` starts.
void ShredShotSound(PPCContext& ctx, uint8_t* base, const pd::shredder::Bolt& b) {
  namespace pl = pd::player;
  namespace sh = pd::shredder;
  if (!sh::kSoundGuns[sh::g_sound]) return;
  const uint32_t def = pl::LoadU32(base, pd::custom::kWeapons + uint32_t(sh::kSoundGuns[sh::g_sound]) * 4);
  const uint32_t func = def ? pl::LoadU32(base, def + sh::kDefPrimary) : 0;
  if (!func) return;
  const uint16_t sound = uint16_t(pl::LoadS16(base, func + sh::kFuncSound));
  PdPlaySoundAt(ctx, base, sound, {b.pos.x, b.pos.y, b.pos.z});
}

// A shot starts: its bolt leaves the muzzle for where the shot ended. Every PC makes the same
// one, from the shooter's PC's message. `deals_damage`: this is the shooter's PC.
void ShredLaunch(const pd::shredder::Launch& l, bool deals_damage, uint32_t shooter_prop) {
  namespace sh = pd::shredder;
  if (sh::g_bolts.size() >= sh::kBoltsMost) return;
  sh::Bolt b;
  b.function = l.function;
  b.splits = l.function == sh::kScatter;
  b.most_bounces = sh::g_rules.bounces;
  b.damage = sh::g_rules.damage;
  b.loss = sh::g_rules.loss;
  b.deals_damage = deals_damage;
  b.shooter = shooter_prop;
  b.pos = l.muzzle;
  b.path.push_back(l.muzzle);
  // It is drawn from the muzzle, but bounces the way the shot was aimed from the eye.
  b.dir = sh::Unit(l.at - l.muzzle);
  b.aimed = l.dir;
  b.to_go = rico::Length(l.at - l.muzzle);
  b.wall = l.wall;
  b.normal = l.normal;
  b.room = l.room;
  sh::g_bolts.push_back(std::move(b));
}

// This PC's player (or, on the host, a simulant) fired: the bolt starts here, and a message
// starts it on the other PCs.
void ShredFire(PPCContext& ctx, uint8_t* base, pd::shredder::Launch l, uint32_t shooter_prop) {
  namespace sh = pd::shredder;
  l.from = pd::drone::NameOf(base, 0);
  l.number = sh::g_next_launch++;
  ShredLaunch(l, true, shooter_prop);
  const std::vector<uint8_t> data = sh::Encode(l);
  pd::netmsg::Send(ctx, base, sh::kChannel, data.data(), data.size());
}

// A bolt hit `chr` (a player or a simulant): its damage through chr_damage_by_laser (sub_8212DDE0:
// r3 chr, f1 damage, r5 direction, r6 gset, r7 the attacker's prop), which gives the shooter the
// frag and reaches the victim's PC.
void ShredDamage(PPCContext& ctx, uint8_t* base, const pd::shredder::Bolt& b, uint32_t chr) {
  namespace sh = pd::shredder;
  const RicoScratch s(ctx);
  RicoStoreVec(base, s.from, b.dir);
  const uint8_t function = b.weapon != sh::kWeapon ? b.function : b.shard ? sh::kScatter : sh::kRicochet;
  pd::player::StoreU32(base, s.to, (uint32_t(b.weapon) << 24) | function);  // gset {weapon, 0, 0, function}
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = chr;
  call.f1.f64 = sh::DamageOf(b);
  call.r5.u64 = s.from;
  call.r6.u64 = s.to;
  call.r7.u64 = b.shooter;
  sub_8212DDE0(call, base);
}
}  // namespace

// This PC's player's shot, from shot_create's hook (PdShotCreated; `hand` = the hand that
// fired). r3 = the prop the shot hit (0 = none: a wall, or a player the game's own test
// reports elsewhere); r1 = shot_create's frame: the eye at 144(r1), the direction at 112(r1).
void PdShredShot(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t hand) {
  namespace pl = pd::player;
  namespace sh = pd::shredder;
  if (player != pl::Player(base, 0)) return;  // someone else's shot, replayed: their message starts it
  sh::Launch l;
  l.function = base[hand + 3] & 1;  // the hand's gset: +3 = the function
  if (l.function == sh::kRicochet && sh::g_rules.shells > 1) {
    // The game takes one shell for a shot; Ricochet costs more.
    const int32_t loaded = int32_t(pl::LoadU32(base, hand + sh::kHandLoadedAmmo));
    pl::StoreU32(base, hand + sh::kHandLoadedAmmo, uint32_t(std::max(0, loaded - (sh::g_rules.shells - 1))));
  }
  const uint32_t shooter = pl::PropOf(base, player);
  const rico::Vec eye = RicoLoadVec(base, ctx.r1.u32 + 144);
  l.dir = sh::Unit(RicoLoadVec(base, ctx.r1.u32 + 112));
  l.at = RicoLoadVec(base, hand + rico::kHandHitPos);
  l.muzzle = RicoLoadVec(base, hand + rico::kHandMuzzlePos);
  if (rico::Length(l.muzzle - eye) > 200.0f) l.muzzle = eye + l.dir * 40.0f;  // not drawn yet: no muzzle
  // What it ended on. A player or a simulant: the bolt stops there. r3 can be 0 even then, so
  // the body test along the shot's line decides.
  const uint32_t hit = ctx.r3.u32;
  const uint8_t type = hit ? base[hit] : 0;  // prop types: 1 object, 2 door, 3 chr, 4 weapon, 6 player
  const bool someone = type == 3 || type == 6 || FirstChr(base, eye, l.at + l.dir * 20.0f, ChrOfProp(base, shooter));
  if (!someone) {
    const RicoScratch s(ctx);
    if (hit) {  // a door, a crate, glass: a surface too
      const rico::Vec before = l.at - l.dir * rico::kProbe;
      l.wall = true;
      rico::Vec at;
      if (!GlassBetween(base, before, l.at + l.dir * rico::kProbe, &at, &l.normal) &&
          !RicoFindWall(ctx, base, s, before, l.at + l.dir * rico::kProbe, RicoRoomsAt(ctx, base, s, before), &at,
                        &l.normal, rico::kCdTypeProps)) {
        l.normal = l.dir * -1.0f;
      }
    } else {
      l.wall = RicoFirstWall(ctx, base, s, shooter, eye, l.dir, l.at, rico::kReach, &l.at, &l.normal, &l.room);
    }
  }
  ShredFire(ctx, base, l, shooter);
}

// The message from another PC: a shot of its player's (or, from the host, a simulant's).
void PdShredOnPacket(const pd::netmsg::Packet& p) {
  namespace sh = pd::shredder;
  sh::Launch l;
  if (!sh::Decode(p.data, &l) || !sh::g_seen.insert({l.from, l.number}).second) return;
  ShredLaunch(l, false, 0);
}

namespace {
int shred_shard_sounds = 0;  // shards' sounds played this frame

// `b` has reached a surface: sparks, the wave, then it splits, bounces or ends there. New
// shards go to `born`.
void ShredContact(PPCContext& ctx, uint8_t* base, pd::shredder::Bolt& b, std::vector<pd::shredder::Bolt>& born) {
  namespace sh = pd::shredder;
  const rico::Vec came = b.bounce == 0 && !b.shard ? b.aimed : b.dir;
  RicoSparks(ctx, base, b.pos, came, b.normal);
  const float strength = b.splits ? 0.8f : b.energy;
  sh::AddWave(b.pos, b.normal, (b.shard ? sh::kWaveSizeShard : sh::kWaveSize) * (0.45f + 0.55f * strength),
              0.35f + 0.65f * strength, b.skin);
  if (!b.shard || shred_shard_sounds++ < sh::kShardSoundsMost) {
    PdPlaySoundAt(ctx, base, b.shard ? sh::kSoundShard : sh::kSoundRicochet, {b.pos.x, b.pos.y, b.pos.z});
  }
  const rico::Vec out = rico::Reflect(came, b.normal);
  const rico::Vec start = b.pos + b.normal * rico::kOffWall;
  const int16_t room = b.room;
  if (b.splits) {
    b.ended = true;
    for (int i = 0; i < sh::g_rules.shards && sh::g_bolts.size() + born.size() < sh::kBoltsMost; ++i) {
      sh::Bolt s;
      s.shard = true;
      s.deals_damage = b.deals_damage;
      s.shooter = b.shooter;
      s.most_bounces = sh::g_rules.shard_bounces;
      s.damage = sh::g_rules.shard_damage;
      s.loss = sh::g_rules.shard_loss;
      s.dir = sh::ShardDirection(out, b.normal, i, sh::g_rules.shards);
      ShredNextSurface(ctx, base, s, start, room);
      s.path.push_back(start);
      born.push_back(std::move(s));
    }
    return;
  }
  if (b.bounce >= b.most_bounces) {
    b.ended = true;  // its energy is gone
    return;
  }
  ++b.bounce;
  b.energy = sh::Energy(b.loss, b.bounce);
  b.dir = out;
  b.path.push_back(b.pos);
  ShredNextSurface(ctx, base, b, start, room);
}

// Moves one bolt on by `step` units.
void ShredMove(PPCContext& ctx, uint8_t* base, pd::shredder::Bolt& b, float step, std::vector<pd::shredder::Bolt>& born) {
  namespace sh = pd::shredder;
  // Fast bolts between close walls: at most this many surfaces in one frame.
  for (int turns = 0; step > 0.0f && !b.ended && turns < 8; ++turns) {
    const float go = std::min(step, b.to_go);
    const rico::Vec next = b.pos + b.dir * go;
    // The way from the muzzle was tested by the game's own shot (its direct hit).
    if (b.shard || b.bounce > 0) {
      float along = 0.0f;
      const uint32_t victim = FirstChr(base, b.pos, next, 0, &along);
      if (victim) {
        b.pos = b.pos + (next - b.pos) * along;
        b.ended = true;
        if (b.deals_damage) ShredDamage(ctx, base, b, victim);
        return;
      }
    }
    b.pos = next;
    b.to_go -= go;
    step -= go;
    if (b.to_go > 0.01f) continue;
    if (b.wall) {
      ShredContact(ctx, base, b, born);
    } else {
      b.ended = true;  // on someone, or out in the sky
    }
  }
}
}  // namespace

// Once a level frame, from the player input step (game logic, before the render): the bolts
// move, the waves grow.
void PdShredTick(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  namespace sh = pd::shredder;
  static uint32_t ticked_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame == ticked_frame) return;
  if (frame < ticked_frame) sh::Reset();  // another match
  ticked_frame = frame;
  // The frame's real time, in 60ths of a second (the tick's own clock can be slowed by Chronos).
  const float dt60 = std::min(pd::phantom::g_dt60, 10.0f);
  shred_shard_sounds = 0;
  std::vector<sh::Bolt> born;
  for (sh::Bolt& b : sh::g_bolts) {
    if (!b.shard && !b.heard) {  // here, not in ShredLaunch: a message has no game context to play it with
      b.heard = true;
      ShredShotSound(ctx, base, b);
    }
    const float step = float(sh::g_rules.speed) * dt60;
    if (b.ended) {
      b.caught_up += step;
    } else {
      ShredMove(ctx, base, b, step, born);
    }
  }
  std::erase_if(sh::g_bolts, [](const sh::Bolt& b) { return b.ended && b.caught_up >= sh::g_length; });
  for (sh::Bolt& b : born) sh::g_bolts.push_back(std::move(b));
  for (sh::Wave& w : sh::g_waves) w.age60 += dt60;
  std::erase_if(sh::g_waves, [](const sh::Wave& w) { return w.age60 >= sh::kWave60; });
}

// ---- The Shredder: drawing ---------------------------------------------------------------

namespace {
// Four corners in the world and where each is in the texture (0-1). Drawn as the triangles
// (0, 2, 3) and (0, 3, 1), as beam_render draws a beam: 0/1 the tail's sides, 2/3 the head's.
struct ShredQuad {
  rico::Vec corner[4];
  float s[4], t[4];
};

// Whether this frame still has room for `quads` more. The game keeps two buffers a frame, one for corners and
// matrices, one for the drawing commands, and never looks whether they are full: what doesn't fit is written
// over whatever lies behind them, and the game crashes. The last part of each stays free for the game itself.
bool DrawRoomFor(const uint8_t* base, uint32_t gdl, size_t quads) {
  namespace pl = pd::player;
  constexpr uint32_t kUsed = 0x8262BF8C;      // the next free place for corners and matrices
  constexpr uint32_t kActive = 0x8262BF88;    // u8: which of the two frames' buffers is in use
  constexpr uint32_t kCorners = 0x8262BF94;   // where the first and the second one start, and the second one's end
  constexpr uint32_t kCommands = 0x8262BFA0;  // the same for the commands
  const uint32_t active = base[kActive] & 1;
  const auto fits = [&](uint32_t table, uint32_t at, uint32_t bytes) {
    const uint32_t start = pl::LoadU32(base, table + active * 4), end = pl::LoadU32(base, table + active * 4 + 4);
    if (at < start || at >= end) return true;  // a list of the game's that lies elsewhere
    return at + bytes < end - (end - start) / 5;
  };
  const uint32_t n = uint32_t(quads);
  if (fits(kCorners, pl::LoadU32(base, kUsed), n * 48 + 256) && fits(kCommands, gdl, n * 8 + 512)) return true;
  static bool told = false;
  if (!std::exchange(told, true)) {
    REXLOG_WARN("[draw] no room left in this frame for {} quads: corners {:08X} of {:08X}-{:08X}, commands {:08X} of {:08X}-{:08X}", n,
                pl::LoadU32(base, kUsed), pl::LoadU32(base, kCorners + active * 4), pl::LoadU32(base, kCorners + active * 4 + 4), gdl,
                pl::LoadU32(base, kCommands + active * 4), pl::LoadU32(base, kCommands + active * 4 + 4));
  }
  return false;
}

// Draws `quads` (all with one texture and one colour) into the display list: what beam_render
// (sub_82182A30) does for a beam, with corners of our own. `config` = the texture's
// description (12 bytes: number, width at +4, height at +5). The corners become whole numbers,
// ten a unit, from the first quad's first corner: all must be within 3200 units of it. `steps`: more than
// ten a unit, for small things right before the camera (100: within 320 units). `walls` = false: seen
// through walls and everything else.
uint32_t ShredDrawQuads(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t config, uint32_t rgba,
                        const std::vector<ShredQuad>& quads, float steps = 10.0f, bool walls = true) {
  namespace pl = pd::player;
  if (quads.empty() || !DrawRoomFor(base, gdl, quads.size())) return gdl;
  const rico::Vec origin = quads[0].corner[0];
  constexpr float kFarthest = 30000.0f;  // of the world's middle (beam_render has the same check)
  if (std::abs(origin.x) > kFarthest || std::abs(origin.y) > kFarthest || std::abs(origin.z) > kFarthest) return gdl;

  const uint32_t frame = ctx.r1.u32 - 0x800;  // scratch under the game's stack
  const uint32_t pos = frame + 0x200, mtx = frame + 0x220, list = frame + 0x280;
  // Each call gets a fresh copy of the registers, with its stack under our scratch.
  const auto fresh = [&] {
    PPCContext call = ctx;
    call.r1.u64 = frame;
    return call;
  };
  const auto alloc = [&](auto&& function, uint32_t count) {
    PPCContext call = fresh();
    call.r3.u64 = count;
    function(call, base);
    return call.r3.u32;
  };
  // One command of a display list: two words.
  const auto emit = [&](uint32_t w0, uint32_t w1) {
    pl::StoreU32(base, gdl, w0);
    pl::StoreU32(base, gdl + 4, w1);
    gdl += 8;
  };
  // A game function that writes one command at r3.
  const auto command = [&](auto&& function, uint32_t r4, uint32_t r5 = 0) {
    PPCContext call = fresh();
    call.r3.u64 = gdl;
    call.r4.u64 = r4;
    call.r5.u64 = r5;
    function(call, base);
    gdl += 8;
  };

  // The colour, and the matrix: from our whole numbers to the world, then to the camera.
  const uint32_t colour = alloc(sub_82147310, 1);
  pl::StoreU32(base, colour, rgba);
  const uint32_t final_mtx = alloc(sub_821472E0, 0);
  RicoStoreVec(base, pos, origin);
  {
    PPCContext call = fresh();
    call.r3.u64 = pos;
    call.r4.u64 = mtx;
    sub_82244A90(call, base);  // a matrix that moves by `pos`
    call = fresh();
    call.f1.f64 = double(1.0f / steps);
    call.r4.u64 = mtx;
    sub_822438C8(call, base);  // and scales our whole numbers back
    call = fresh();
    sub_8214B718(call, base);  // world to camera
    const uint32_t camera = call.r3.u32;
    call = fresh();
    call.r3.u64 = camera;
    call.r4.u64 = mtx;
    sub_822449F8(call, base);  // mtx = camera * mtx
  }
  for (uint32_t i = 0; i < 16; ++i) {
    if (!(std::abs(pl::LoadF32(base, mtx + i * 4)) < kFarthest)) return gdl;
  }
  {
    PPCContext call = fresh();
    call.r3.u64 = mtx;
    call.r4.u64 = final_mtx;
    sub_82243B08(call, base);  // in the GPU's format
  }

  // The drawing state, in beam_render's order and with its values.
  command(sub_822500E0, 0x2000);        // both sides are seen
  command(sub_822501B0, final_mtx, 2);  // the matrix
  command(sub_8224FE48, 0);
  command(sub_8224FDD8, 192);
  command(sub_8224FEB8, 0x4049D8, 0x1049D8);  // see-through surfaces, tested against the depth
  command(sub_8224FDB8, 0);
  command(sub_8224FF18, 0);
  command(sub_8224FE28, 3072);
  {
    PPCContext call = fresh();  // how texture and colour are combined
    call.r3.u64 = gdl;
    call.r4.u64 = 6;
    call.r5.u64 = 5;
    call.r6.u64 = 2;
    call.r7.u64 = 5;
    call.r8.u64 = 2;
    call.r9.u64 = 0;
    call.r10.u64 = 5;
    constexpr uint32_t kRest[9] = {0, 6, 5, 2, 5, 2, 0, 5, 0};  // from 84(r1), eight bytes apart
    for (uint32_t i = 0; i < 9; ++i) pl::StoreU32(base, frame + 84 + i * 8, kRest[i]);
    sub_8224FF98(call, base);
    gdl += 8;
  }
  emit(0x08000004, colour);
  {
    PPCContext call = fresh();
    pl::StoreU32(base, list, gdl);
    call.r3.u64 = list;
    call.r4.u64 = config;
    call.r5.u64 = 4;
    call.r6.u64 = walls ? 1 : 0;  // hidden by what is in front
    call.r7.u64 = 2;
    call.r8.u64 = 1;
    call.r9.u64 = 0;
    sub_82196E58(call, base);  // tex_select
    gdl = pl::LoadU32(base, list);
  }

  // The quads, four at a time (16 corners is the most one command loads).
  const float width = float(base[config + 4]) * 32.0f, height = float(base[config + 5]) * 32.0f;
  for (size_t first = 0; first < quads.size(); first += 4) {
    const uint32_t count = uint32_t(std::min<size_t>(4, quads.size() - first));
    const uint32_t corners = alloc(sub_821472B0, count * 4);
    for (uint32_t i = 0; i < count * 4; ++i) {
      const ShredQuad& q = quads[first + i / 4];
      const rico::Vec v = (q.corner[i % 4] - origin) * steps;
      const uint32_t at = corners + i * 12;
      const auto whole = [](float f) { return int16_t(std::clamp(f, -32000.0f, 32000.0f)); };
      pl::StoreS16(base, at, whole(v.x));
      pl::StoreS16(base, at + 2, whole(v.y));
      pl::StoreS16(base, at + 4, whole(v.z));
      pl::StoreS16(base, at + 6, 0);  // +7: which colour (the only one)
      pl::StoreS16(base, at + 8, whole(q.s[i % 4] * width));
      pl::StoreS16(base, at + 10, whole(q.t[i % 4] * height));
    }
    emit(0xA4000000 | ((count * 4 - 1) << 20), corners);
    // Up to four triangles a command, two a quad. The first word holds each one's third
    // corner, the second word the first two, four bits each, the first triangle lowest.
    for (uint32_t pair = 0; pair < count; pair += 2) {
      uint32_t w0 = 0xB1000000, w1 = 0;
      for (uint32_t k = 0; k < 2 && pair + k < count; ++k) {
        const uint32_t c = (pair + k) * 4, a = k * 2, b = k * 2 + 1;  // its triangles: a and b
        w1 |= (c | (c + 2) << 4) << (a * 8);        // (0, 2, 3)
        w0 |= (c + 3) << (a * 4);
        w1 |= (c | (c + 3) << 4) << (b * 8);        // (0, 3, 1)
        w0 |= (c + 1) << (b * 4);
      }
      emit(w0, w1);
    }
  }
  return gdl;
}

// The descriptions of the textures we draw with: copies of the game's beam ones with our
// numbers. The tables are the game's own (pointers at 0x826499A8: the beams, 12 bytes each,
// 1 = the Cyclone's, 4 = the Mauler's; and at 0x82649990: the Laser's glow).
struct ShredTextures {
  uint32_t bolt = 0, ring = 0, glow = 0;
};
ShredTextures ShredTexturesFor(uint8_t* base) {
  namespace pl = pd::player;
  namespace sh = pd::shredder;
  static uint32_t configs = 0;
  if (!configs) configs = rex::system::kernel_state()->memory()->SystemHeapAlloc(4 * 12);
  const uint32_t beams = pl::LoadU32(base, 0x826499A8), glow = pl::LoadU32(base, 0x82649990);
  if (!configs || !beams || !glow) return {};
  const auto& slots = pd::fileoverride::Get().texture_slots;
  const auto make = [&](uint32_t i, uint32_t like, uint32_t number) {
    std::memcpy(base + configs + i * 12, base + like, 12);
    if (slots.count(number)) pl::StoreU32(base, configs + i * 12, number);  // else the game's own
    return configs + i * 12;
  };
  const uint32_t own = sh::g_look == 2 ? sh::kTexCore : sh::kTexBlue;
  // Without our files (pd_file_override off): the Cyclone's comet, and the glow for a wave.
  const bool cyclone = sh::g_look == 0 || !slots.count(own);
  return {cyclone ? beams + 12 : make(0, beams + 48, own), make(1, glow, sh::kTexRing), glow};
}
// The same for the orb launcher's shards, which are made like the Shredder's: `skin` 1 = yellow, 2 =
// green (Bolt::skin; pd_pulsar.h).
ShredTextures ShredSkinTextures(uint8_t* base, uint8_t skin) {
  namespace pl = pd::player;
  const ShredTextures plain = ShredTexturesFor(base);
  static uint32_t configs = 0;
  if (!configs) configs = rex::system::kernel_state()->memory()->SystemHeapAlloc(4 * 12);
  const uint32_t beams = pl::LoadU32(base, 0x826499A8);
  if (skin < 1 || skin > 2 || !configs || !plain.bolt) return plain;
  const auto& slots = pd::fileoverride::Get().texture_slots;
  const uint32_t bolt = pd::pulsar::kTexBolt[skin - 1], ring = pd::pulsar::kTexRing[skin - 1];
  if (!slots.count(bolt) || !slots.count(ring)) return plain;  // without our files: the Shredder's
  const uint32_t at = configs + (skin - 1) * 24;
  std::memcpy(base + at, base + beams + 48, 12);
  std::memcpy(base + at + 12, base + plain.glow, 12);
  pl::StoreU32(base, at, bolt);
  pl::StoreU32(base, at + 12, ring);
  return {at, at + 12, plain.glow};
}

// Asks the game for the textures of a Shredder's shot (they load as anything else's; asking for
// a loaded one does nothing).
void ShredWantTextures(PPCContext& ctx, uint8_t* base, const ShredTextures& t) {
  for (const uint32_t config : {t.bolt, t.ring, t.glow}) {
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x800;
    call.r3.u64 = pd::phantom::kTexManager;
    call.r4.u64 = pd::player::LoadU32(base, config);
    sub_82263688(call, base);  // tex_request
  }
}

uint32_t ShredColour(float alpha) {
  return pd::shredder::g_tint << 8 | uint32_t(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
}
}  // namespace

// In the player's render (PdRenderBeams): the bolts, the glow at their heads and the waves.
uint32_t PdShredRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace pl = pd::player;
  namespace sh = pd::shredder;
  // Holding the gun is enough to load its textures: they are there for the first shot.
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  const bool held = player && base[player + rico::kPlayerWeapon] == sh::kWeapon;
  const bool orbs = (player && base[player + rico::kPlayerWeapon] == pd::pulsar::kWeapon) || !pd::pulsar::g_orbs.empty();
  if (!held && !orbs && sh::g_bolts.empty() && sh::g_waves.empty()) return gdl;
  ShredTextures skins[3];
  for (uint8_t i = 0; i < 3; ++i) {
    skins[i] = ShredSkinTextures(base, i);
    if (!skins[i].bolt) return gdl;
    // The Shredder's always, as before; the orb launcher's when they can be needed.
    if (i == 0 || orbs || std::any_of(sh::g_waves.begin(), sh::g_waves.end(), [&](const sh::Wave& w) { return w.skin == i; }) ||
        std::any_of(sh::g_bolts.begin(), sh::g_bolts.end(), [&](const sh::Bolt& b) { return b.skin == i; })) {
      ShredWantTextures(ctx, base, skins[i]);
    }
  }
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);

  std::vector<ShredQuad> quads;
  for (const sh::Wave& w : sh::g_waves) {
    const float age = w.age60 / sh::kWave60;
    const float radius = w.size * sh::g_wave_scale * (0.12f + 0.88f * (1.0f - (1.0f - age) * (1.0f - age)));
    if (radius < 1.0f) continue;
    rico::Vec u, v;
    sh::Across(w.normal, &u, &v);
    const rico::Vec at = w.at + w.normal * 2.5f;  // just off the surface
    ShredQuad q;
    q.corner[0] = at - u * radius - v * radius;
    q.corner[1] = at + u * radius - v * radius;
    q.corner[2] = at - u * radius + v * radius;
    q.corner[3] = at + u * radius + v * radius;
    for (int i = 0; i < 4; ++i) {
      q.s[i] = float(i & 1);
      q.t[i] = float(i >> 1);
    }
    gdl = ShredDrawQuads(ctx, base, gdl, skins[w.skin].ring, ShredColour(w.strength * (1.0f - age * age)), {q});
  }

  for (const sh::Bolt& b : sh::g_bolts) {
    float length = sh::g_length * (b.shard ? sh::kShardLength : 1.0f);
    const float width = sh::g_width * (b.shard ? sh::kShardWidth : 1.0f) * (0.6f + 0.4f * b.energy);
    const float alpha = 0.35f + 0.65f * b.energy;
    // From the head back along its path, one quad a stretch. `gone`: how far from the head the
    // quad is, which is where it is in the picture (t: 1 = the head, 0 = the tail's end). The
    // tail of a bolt that ended flies on into where it ended.
    float gone = b.ended ? b.caught_up : 0.0f;
    const float head_gone = gone;
    rico::Vec to = b.pos;
    quads.clear();
    // A bolt just out of the muzzle hasn't room for all of it yet: the whole comet, shorter (cut
    // off instead, its tail would end in a hard edge).
    float flown = gone;
    rico::Vec last = b.pos;
    for (size_t i = b.path.size(); i-- > 0 && flown < length;) {
      flown += rico::Length(last - b.path[i]);
      last = b.path[i];
    }
    length = std::min(length, flown);
    for (size_t i = b.path.size(); i-- > 0 && gone < length;) {
      rico::Vec from = b.path[i];
      const float stretch = rico::Length(to - from);
      if (stretch < 0.01f) continue;
      const float shown = std::min(stretch, length - gone);
      from = to + (from - to) * (shown / stretch);
      // As wide as the bolt, at right angles to it and to the line from the camera.
      const auto side = [&](rico::Vec at) { return sh::Unit(sh::Cross(to - from, camera - at)) * width; };
      const rico::Vec tail_side = side(from), head_side = side(to);
      ShredQuad q;
      q.corner[0] = from + tail_side;
      q.corner[1] = from - tail_side;
      q.corner[2] = to + head_side;
      q.corner[3] = to - head_side;
      const float t_head = 1.0f - gone / length, t_tail = 1.0f - (gone + shown) / length;
      for (int k = 0; k < 4; ++k) {
        q.s[k] = k & 1 ? 0.0f : 1.0f;
        q.t[k] = k >> 1 ? t_head : t_tail;
      }
      quads.push_back(q);
      gone += shown;
      to = b.path[i];
    }
    gdl = ShredDrawQuads(ctx, base, gdl, skins[b.skin].bolt, ShredColour(alpha), quads);
    // A round glow at the head, facing the camera, for whoever looks along the bolt's way: from
    // behind or from the front the flat comet is only a line. From the side it isn't there. Not
    // right in front of the eye.
    const rico::Vec to_camera = camera - b.pos;
    const float along = std::abs(rico::Dot(sh::Unit(to_camera), b.dir));
    const float shown = std::clamp((along - 0.80f) / 0.18f, 0.0f, 1.0f);
    if (head_gone > 0.0f || shown <= 0.0f || rico::Length(to_camera) < 60.0f) continue;
    rico::Vec u, v;
    sh::Across(sh::Unit(to_camera), &u, &v);
    const float r = width * 1.1f;
    ShredQuad q;
    q.corner[0] = b.pos - u * r - v * r;
    q.corner[1] = b.pos + u * r - v * r;
    q.corner[2] = b.pos - u * r + v * r;
    q.corner[3] = b.pos + u * r + v * r;
    for (int i = 0; i < 4; ++i) {
      q.s[i] = float(i & 1);
      q.t[i] = float(i >> 1);
    }
    gdl = ShredDrawQuads(ctx, base, gdl, skins[b.skin].glow, b.skin ? pd::pulsar::kColour[b.skin - 1] << 8 | (ShredColour(alpha * shown) & 0xFF) : ShredColour(alpha * shown), {q});
  }
  return gdl;
}

// shot_create (sub_821FC8C0) right after its shot_calculate_hits (0x821FC9B8), on every PC for
// every player's shot: r3 = the prop the shot hit (0 = none), r31 = the hand number, r1 =
// shot_create's frame (the shot's start at 144(r1), its direction at 112(r1));
// g_Vars.currentplayer = the player who fired.
void PdSlowShotHit(PPCContext& ctx, uint8_t* base);
void PdChamShotHit(PPCContext& ctx, uint8_t* base);
void PdSwapShotHit(PPCContext& ctx, uint8_t* base);
void PdDroneShotHit(PPCContext& ctx, uint8_t* base);
void PdDartShot(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t hand);
void PdRiposteShot(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t hand);
void PdHydraShot(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t hand);
void PdGasShotCreated(PPCContext& ctx, uint8_t* base, uint32_t player);
void PdGasNoteShot(const uint8_t* base, int n, const pd::player::Vec& from, const pd::player::Vec& to, bool igniter);
void PdGasShapeFire(uint8_t* base, uint32_t exp);
void PdShotCreated(PPCContext& ctx, uint8_t* base) {
  PdSwapShotHit(ctx, base);  // the Swap Mine: a shot at someone else's mine destroys it
  PdDroneShotHit(ctx, base);  // the Drone: a shot at someone else's drone
  PdSlowShotHit(ctx, base);  // the Slow Gun: who its shot hit (the tint)
  PdChamShotHit(ctx, base);  // the Chameleon: a hit through walls the game's test missed
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  PdGasShotCreated(ctx, base, player);  // gas in the shot's way
  if (player && base[player + rico::kPlayerWeapon] == pd::dart::kWeapon) {
    PdDartShot(ctx, base, player, player + pd::custom::kPlayerHands + ctx.r31.u32 * pd::custom::kHandSize);
    return;
  }
  if (player && base[player + rico::kPlayerWeapon] == pd::riposte::kWeapon) {
    PdRiposteShot(ctx, base, player, player + pd::custom::kPlayerHands + ctx.r31.u32 * pd::custom::kHandSize);
    return;
  }
  if (player && base[player + rico::kPlayerWeapon] == pd::hydra::kWeapon) {
    PdHydraShot(ctx, base, player, player + pd::custom::kPlayerHands + ctx.r31.u32 * pd::custom::kHandSize);
    return;
  }
  if (!player || base[player + rico::kPlayerWeapon] != pd::shredder::kWeapon) return;
  PdShredShot(ctx, base, player, player + pd::custom::kPlayerHands + ctx.r31.u32 * pd::custom::kHandSize);
}

// The Phantom's orbs' rays ("The Phantom" below), the drones' fire ("The drone") and
// Gemini's cords, shots and shocks ("Gemini").
void PhantomSpiritsTick(const uint8_t* base, float dt60);
uint32_t PdPhantomRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdDroneRenderBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdGeminiRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdDartRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
void PdSlowNoteGun(const uint8_t* base);
uint32_t PdRiposteRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdPsgRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdFenceRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdScorpRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdPulsarRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdHydraRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
uint32_t PdGasRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
void DronePoseLauncher(uint8_t* base);
void XbowPoseBolt(PPCContext& ctx, uint8_t* base);
uint32_t PdXbowRender(PPCContext& ctx, uint8_t* base, uint32_t gdl);
bool PsgPartShown(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t part);

// The player's render (sub_820FC6E0) just after the crossbow bolt trails, before the gun
// (0x820FC7A4; r3 = the display list): what the custom weapons draw in the world is drawn into
// it. Returns the display list.
uint32_t PdRenderBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  PdSlowNoteGun(base);
  DronePoseLauncher(base);
  XbowPoseBolt(ctx, base);
  gdl = PdXbowRender(ctx, base, gdl);
  gdl = PdShredRender(ctx, base, gdl);
  gdl = PdPhantomRender(ctx, base, gdl);
  gdl = PdDroneRenderBeams(ctx, base, gdl);
  gdl = PdDartRender(ctx, base, gdl);
  gdl = PdRiposteRender(ctx, base, gdl);
  gdl = PdPsgRender(ctx, base, gdl);
  gdl = PdFenceRender(ctx, base, gdl);
  gdl = PdScorpRender(ctx, base, gdl);
  gdl = PdPulsarRender(ctx, base, gdl);
  gdl = PdHydraRender(ctx, base, gdl);
  gdl = PdGeminiRender(ctx, base, gdl);
  gdl = PdGasRender(ctx, base, gdl);  // last: it hides what is behind it
  if (pd::recorder::g_recorder.on) {  // how full the frame's drawing buffers are (PdDrawingBuffers)
    const uint32_t at = (base[0x8262BF88] & 1) * 4;
    const auto note = [](uint32_t* most, uint32_t used) { if (used < 0x1000000) *most = std::max(*most, used); };
    note(&pd::recorder::g_most_corners, GuestU32(base, 0x8262BF8C) - GuestU32(base, 0x8262BF94 + at));
    note(&pd::recorder::g_most_commands, gdl - GuestU32(base, 0x8262BFA0 + at));
  }
  return gdl;
}

// A fire path just made a bolt (`obj`, 0 if it could not): it is a Detonator bolt
// when the Detonator Crossbow fired it (its crossbow check saw that weapon).
void PdXbowBoltCreated(uint8_t* base, uint32_t obj) {
  namespace xbow = pd::crossbow;
  const bool detonator = xbow::g_firing_weapon == xbow::kWeaponDetonator;
  xbow::g_firing_weapon = 0;
  if (!obj) return;
  xbow::g_bolt_places.erase(obj);  // what was known of an older one at this address
  if (detonator) {
    xbow::g_detonator_bolts.insert(obj);
  } else {
    xbow::g_detonator_bolts.erase(obj);  // a vanilla bolt at an address a Detonator bolt had
  }
}

namespace {
// Marks a bolt for deletion: its timer at 1 (= at rest, so nothing in its branch
// runs again before the object is freed), then the DELETING flag, as the game's
// mine branch sets it after an explosion.
void XbowDeleteBolt(uint8_t* base, uint32_t obj) {
  namespace xbow = pd::crossbow;
  base[obj + xbow::kObjTimer240] = 0;
  base[obj + xbow::kObjTimer240 + 1] = 1;
  StoreU32(base, obj + xbow::kObjHidden, xbow::LoadU32(base, obj + xbow::kObjHidden) | xbow::kHiddenDeleting);
}

// Before a bolt stuck in a wall or floor explodes: points its scorch mark the
// way the surface faces. prop_explode puts the scorch of an object stuck to a
// surface (a mine) at the object's position plus its up axis (realrot row 1)
// times the bottom of its model, facing along that up axis. A mine lies flat on
// the surface, so its up axis is the surface's normal; a bolt keeps the line it
// flew along, so its up axis runs along the wall and the scorch stood out of it.
// This casts a ray along the bolt's flight line (realrot row 2, the way its tip
// points) to find the surface and its normal, then turns the bolt's up axis to
// that normal and moves the bolt so the scorch lands on the surface. The bolt is
// deleted right after its explosion, so nothing else sees these changes.
void XbowAlignScorch(PPCContext& ctx, uint8_t* base, uint32_t prop, uint32_t obj) {
  namespace xbow = pd::crossbow;
  if (xbow::LoadU32(base, prop + xbow::kPropParent)) return;  // stuck in a player: no scorch
  const uint32_t model = xbow::LoadU32(base, obj + xbow::kObjModel);
  if (!model) return;
  PPCContext call = ctx;
  call.r3.u64 = model;
  sub_82202DA8(call, base);  // the model's bounding-box node
  if (!call.r3.u32) return;
  const uint32_t bbox = xbow::LoadU32(base, call.r3.u32 + 4);  // {?, xmin, xmax, ymin, ymax, zmin, zmax}
  if (!bbox) return;
  const float ymin = LoadF32(base, bbox + 12);
  const float zmax = LoadF32(base, bbox + 24);

  float pos[3], forward[3];
  for (int i = 0; i < 3; ++i) {
    pos[i] = LoadF32(base, prop + xbow::kPropPos + uint32_t(i) * 4);
    forward[i] = LoadF32(base, obj + xbow::kObjRealRot + uint32_t(6 + i) * 4);  // row 2, times the scale
  }
  // The ray: from 2 bolt lengths behind the bolt's position to 6 lengths ahead.
  // Points in guest memory, because the game's collision test reads them there:
  // the stack below the game's own stack pointer is free scratch space.
  const uint32_t from = ctx.r1.u32 - 0x400;
  const uint32_t to = from + 16;
  const uint32_t hit = from + 32;
  const uint32_t normal = from + 48;
  for (int i = 0; i < 3; ++i) {
    StoreF32(base, from + uint32_t(i) * 4, pos[i] - forward[i] * zmax * 2.0f);
    StoreF32(base, to + uint32_t(i) * 4, pos[i] + forward[i] * zmax * 6.0f);
  }
  call = ctx;
  call.r1.u64 = from - 0x200;  // the game's functions get stack below the scratch points
  call.r3.u64 = from;
  call.r4.u64 = prop + xbow::kPropRooms;
  call.r5.u64 = to;
  call.r6.u64 = xbow::kCdTypeSurfaces;
  sub_820E4E88(call, base);  // cd_test_los_oobok_findclosest_autoflags: 0 = it hit something
  if (call.r3.s32 != 0) {
    // No surface found. The bolt points into whatever it is stuck in, so the
    // reverse of its flight line is a fair guess at that surface's normal: exact
    // for a straight-on shot, tilted for a slanted one, but never standing out
    // of the wall as the scorch did with the bolt's own up axis.
    const float length = std::sqrt(forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2]);
    if (length < 0.001f) return;
    for (int i = 0; i < 3; ++i) {
      const float n = -forward[i] / length;
      StoreF32(base, obj + xbow::kObjRealRot + uint32_t(3 + i) * 4, n);
      StoreF32(base, prop + xbow::kPropPos + uint32_t(i) * 4, pos[i] - n * ymin);
    }
    return;
  }
  call.r3.u64 = hit;
  call.r4.u64 = 0;
  call.r5.u64 = 0;
  sub_820DDDC0(call, base);  // cd_get_obstacle_pos
  call.r3.u64 = normal;
  sub_820E7070(call, base);  // cd_get_obstacle_normal

  float n[3], at[3];
  for (int i = 0; i < 3; ++i) {
    n[i] = LoadF32(base, normal + uint32_t(i) * 4);
    at[i] = LoadF32(base, hit + uint32_t(i) * 4);
  }
  const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
  if (length < 0.001f) return;
  float facing = 0.0f;  // the normal must face back towards where the bolt came from
  for (int i = 0; i < 3; ++i) {
    n[i] /= length;
    facing += n[i] * forward[i];
  }
  if (facing > 0.0f) {
    for (float& c : n) c = -c;
  }
  // Up axis = the normal; position = the surface point minus normal * ymin, so
  // prop_explode's "position + up * ymin" is the surface point itself.
  for (int i = 0; i < 3; ++i) {
    StoreF32(base, obj + xbow::kObjRealRot + uint32_t(3 + i) * 4, n[i]);
    StoreF32(base, prop + xbow::kPropPos + uint32_t(i) * 4, at[i] - n[i] * ymin);
  }
}
}  // namespace

// weapon_tick's bolt branch (sub_82214A40 at 0x82215080; r27 = prop, r31 = obj),
// on every PC for every bolt each tick. When the bolt's owner presses Detonate
// (their bit in g_PlayersDetonatingMines; every PC sees every player's press):
//   - on the owner's own PC the bolt explodes exactly as the game's remote-mine
//     branch explodes a mine (prop_explode, then the object is deleted); the
//     explosion is sent to the other PCs. If no explosion slot is free it stays
//     pending and is tried again at the next tick.
//   - on every other PC this copy of the bolt is just deleted: the explosion
//     arrives from the owner's PC.
// True = done: the hook jumps past the rest of the bolt branch.
bool PdXbowBoltTick(PPCContext& ctx, uint8_t* base, uint32_t prop, uint32_t obj) {
  namespace xbow = pd::crossbow;
  if (!xbow::g_detonator_bolts.count(obj)) return false;  // only the Detonator Crossbow's bolts
  const uint32_t frame = xbow::LoadU32(base, xbow::kLevelFrames);
  const auto [place, is_new] = xbow::g_bolt_places.try_emplace(obj);
  if (is_new) place->second.since = frame;
  place->second.prop = prop;
  place->second.frame = frame;

  const int owner = xbow::OwnerPlayer(base, obj);
  const bool detonating = (xbow::LoadU32(base, xbow::kDetonatingMines) >> owner) & 1;
  const auto pending = xbow::g_pending.find(prop);
  const bool was_pending = pending != xbow::g_pending.end() && pending->second == obj;
  if (!detonating && !was_pending) return false;

  if (!xbow::IsLocalPlayer(base, owner)) {
    XbowDeleteBolt(base, obj);
    xbow::g_detonator_bolts.erase(obj);
    return true;
  }

  // A bolt outside every room (it flew out of the level) can never explode: the
  // game makes no explosion without a room. Test 2.1 found such bolts retried
  // every frame for minutes; they are removed instead, as is any bolt still
  // without an explosion slot after 10 seconds.
  int& tries = xbow::g_pending_tries[prop];
  if (!was_pending) tries = 0;
  // (Only a free bolt: one stuck in a player explodes where the player is.)
  const bool outside = !xbow::LoadU32(base, prop + xbow::kPropParent) && xbow::LoadS16(base, prop + xbow::kPropRooms) < 0;
  if (outside || ++tries > xbow::kMaxPendingTries) {
    if (was_pending) xbow::g_pending.erase(pending);
    xbow::g_pending_tries.erase(prop);
    XbowDeleteBolt(base, obj);
    xbow::g_detonator_bolts.erase(obj);
    return true;
  }

  if (!was_pending) XbowAlignScorch(ctx, base, prop, obj);
  PPCContext call = ctx;
  call.r3.u64 = prop;
  call.r4.u64 = xbow::g_explosion;  // this PC's, or the host's online (PdXbowNetFrame)
  sub_82205A18(call, base);  // prop_explode: false if no explosion slot is free
  if (!call.r3.u32) {
    xbow::g_pending[prop] = obj;  // try again next tick, as the game does for a mine
    return false;
  }
  if (was_pending) xbow::g_pending.erase(pending);
  xbow::g_pending_tries.erase(prop);
  XbowDeleteBolt(base, obj);
  xbow::g_detonator_bolts.erase(obj);
  return true;
}

std::string PdGeminiName(const uint8_t* base, int n);              // a player's name in messages,
int PdGeminiNumber(const uint8_t* base, const std::string& name);  // and back ("Gemini")

// Once a frame: what this PC's player has to tell about their bolts, and what the others told
// (pd_crossbow.h, "What the owner tells the other PCs").
void PdXbowTellTick(PPCContext& ctx, uint8_t* base) {
  namespace xbow = pd::crossbow;
  const uint32_t frame = xbow::LoadU32(base, xbow::kLevelFrames);
  const int left = int(xbow::LiveBolts(base, 0).size());
  const bool set_off = std::exchange(xbow::g_pressed, false) && (left > 0 || xbow::g_told_left > 0);
  if (set_off || left != xbow::g_told_left || (left > 0 && frame - xbow::g_told_frame >= xbow::kTellEvery)) {
    const std::vector<uint8_t> data = xbow::Encode({PdGeminiName(base, 0), xbow::g_next_told++, uint8_t(left), set_off});
    pd::netmsg::Send(ctx, base, xbow::kChannel, data.data(), data.size());
    xbow::g_told_left = left;
    xbow::g_told_frame = frame;
  }

  for (const xbow::Told& t : xbow::g_told_in) {
    const int owner = PdGeminiNumber(base, t.owner);
    if (owner <= 0 || owner > 7) continue;  // our own, or somebody who has left
    const auto [heard, first] = xbow::g_heard.try_emplace(t.owner);
    xbow::Heard& h = heard->second;
    if (!first && int16_t(t.number - h.last.number) <= 0 && frame - h.frame < xbow::kForgetAfter) continue;  // twice, or too late
    h.last = t;
    h.frame = frame;
    if (!t.set_off) continue;
    for (const uint32_t obj : xbow::LiveBolts(base, owner)) XbowDeleteBolt(base, obj);
  }
  xbow::g_told_in.clear();

  for (auto& [name, h] : xbow::g_heard) {
    const int owner = PdGeminiNumber(base, name);
    if (owner <= 0 || owner > 7) continue;
    const std::vector<uint32_t> here = xbow::LiveBolts(base, owner);  // the oldest first
    // (A last count of 0 is not repeated, so it holds for as long as there is no other.)
    const bool stale = h.last.left > 0 && frame - h.frame > xbow::kForgetAfter;
    if (stale || here.size() <= h.last.left) {
      h.extra_since = 0;
      continue;
    }
    if (!h.extra_since) h.extra_since = frame;
    if (frame - h.extra_since < xbow::kExtraFor || frame - xbow::g_bolt_places[here[0]].since < xbow::kExtraOlderThan) continue;
    REXLOG_INFO("[xbow] {} has {} bolt(s) left, {} here: the oldest is deleted", name, h.last.left, here.size());
    XbowDeleteBolt(base, here[0]);
  }
}

// Each frame on a joined PC (from PdNoteGameFrame).
void PdMpMusicFrame(uint8_t* base) {
  namespace netplay = rex::kernel::xam::netplay;
  if (!REXCVAR_GET(pd_mp_music_sync) || !netplay::IsJoinedSession()) return;
  netplay::HostValue host;
  const bool new_pick = NewHostPick(&host);  // also keeps the polling going in the lobby
  if (!GuestU32(base, kGVarsMpRunning) || !GuestU32(base, kMpMusicOn)) return;
  const uint32_t length = GuestU32(base, kTrackLength);
  const uint32_t elapsed = GuestU32(base, kTrackElapsed);
  const auto now = std::chrono::steady_clock::now();
  if (new_pick) {
    if (GuestU32(base, kTrackSlot) == host.value) {
      mp_music_used_seq = host.seq;  // already playing it
    } else if (int32_t(elapsed) <= int32_t(length)) {
      SetGuestU32(base, kTrackElapsed, length);  // the next music tick changes track
    }
    mp_music_hold_since = {};
    return;
  }
  // Close to the end with no new pick from the host yet: wait for it.
  if (length > 8 && int32_t(elapsed) >= int32_t(length) - 8 && int32_t(elapsed) <= int32_t(length)) {
    if (mp_music_hold_since == std::chrono::steady_clock::time_point{}) mp_music_hold_since = now;
    if (now - mp_music_hold_since < kMostHold) {
      SetGuestU32(base, kTrackElapsed, length - 8);
    }
  } else if (int32_t(elapsed) < int32_t(length) - 8) {
    mp_music_hold_since = {};
  }
}

// Game steps in the stutter log (vblank_timing_log, HANDOVER 4al). Called at the
// start of every frame, where g_Vars diffframe60 still holds the step count of
// the frame that just ended. A frame that took under 20 ms but stepped the game
// twice or more is a double step: the game jumps ahead on screen, which is what
// the 4aj clock fault looked like. Every 10 s one line also gives game time
// against real time (100% = the game runs at its own speed).
// ---- The Slow Gun (pd_slow.h) -----------------------------------------------------

constexpr uint32_t kGVarsCurrentPlayer = 0x82648BF8 + 1188;  // g_Vars.currentplayer
constexpr uint32_t kPlayerIsDead = 224;                      // player->isdead (XBLA +8)
constexpr uint32_t kChrBlur = 728;                           // s16 chr->blurdrugamount
constexpr uint32_t kChrHidden = 0x14;                        // u32 chr->hidden
constexpr uint32_t kChrWarpOnScreen = 0x00100000;            // CHRHFLAG_WARPONSCREEN (bot_spawn sets it)
constexpr uint32_t kAibotRotY = 164;                         // f32 aibot->roty (its facing, radians)
constexpr uint32_t kPlayerHealth = 228;                      // f32 player->bondhealth (0-1; XBLA +8)
constexpr uint32_t kPlayerBreathing = 416;                   // f32 player->bondbreathing (0-1; N64 +0x198, XBLA +8)
constexpr uint8_t kPropTypePlayer = 6;                       // prop->type (N64 PROPTYPE_PLAYER)

// chr_damage just before it sends a player hit (sub_822ABD68 at 0x8212A598): `gset` is
// the shot's gset (r22), `disarm` (r9) and `blur_code` (r10) what it sends, r3/r4 the
// attacker's and the victim's multiplayer numbers (players 0-7, this PC's own is 0;
// simulants 8 and up: pd_chr.h). A Slow Gun hit is sent as disarm + its tier
// (pd_slow.h); any other hit goes as the game made it. chr_damage runs on the shooter's
// PC: this PC's player's, or, for a simulant's shot, the host.
bool PdSwapHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4);
std::string PdRecorderName(const uint8_t* base, int n);
void PdGeminiHitSend(const uint8_t* base, uint32_t gset, uint32_t attacker, uint32_t victim);
void PdDartHitSend(const uint8_t* base, uint32_t gset, uint32_t attacker, uint32_t victim);
void PdRiposteHitSend(const uint8_t* base, uint32_t gset, uint32_t attacker, uint32_t victim);
bool PdSwapHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4);
bool PdSnipeHitSend(const uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code);
bool PdPhantomHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4);
bool PdPhantomHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4);
bool PdSnipeHitEntry(const uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4);
void PdSlowHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4) {
  namespace slow = pd::slow;
  PdGeminiHitSend(base, gset, r3, r4);  // Gemini: a bond (pd_gemini.h); the hit itself goes on as it is
  PdDartHitSend(base, gset, r3, r4);  // the Charge Dart Rifle: a stun, by its level (pd_dart.h)
  PdRiposteHitSend(base, gset, r3, r4);  // the Riposte: its lance (pd_riposte.h)
  if (PdPhantomHitSend(base, gset, disarm, blur_code, r3, r4)) return;  // Exorcise on the ghost (pd_phantom.h)
  if (PdSnipeHitSend(base, gset, disarm, blur_code)) return;  // the sniper's marked hit (pd_sniper.h)
  if (PdSwapHitSend(base, gset, disarm, blur_code, r3, r4)) return;  // the Swap Mine's marked hit (pd_swap.h)
  namespace ch = pd::chr;
  const uint8_t weapon = base[gset + slow::kGsetWeapon];
  if (weapon == pd::cham::kWeapon) pd::cham::g_shot_hit_player = true;  // the game's own test hit someone
  if (weapon != slow::kWeaponSlow) return;
  if (slow::g_poisoning) return;  // the poison's own damage: not a new hit
  const uint32_t function = base[gset + slow::kGsetFunction];
  const uint32_t charge = base[gset + slow::kGsetCharge];
  *disarm = 1;
  *blur_code = slow::Tier(function, charge);
  const uint32_t tier = *blur_code;
  const uint32_t attacker = ch::ChrOfMpNumber(base, int(r3));
  const int attacker_bot = r3 >= 8 ? ch::BotNumber(base, attacker) : -1;
  if (attacker_bot >= 0 && attacker_bot < 8) {
    // A simulant hit someone: its stolen time and shield, and the cure (pd_slow.h, "Simulants").
    slow::BotState& b = slow::g_bots[attacker_bot];
    b.haste60 += float(slow::StolenTime60(slow::g_rules, tier));
    if (tier >= slow::kTierFull && slow::g_rules.shield > 0.0f) b.shield_due = true;
    b.st = {};
  } else if (r3 == 0) {
    // Stolen time: this PC's player (the shooter) gets a haste for the hit (pd_slow.h), and
    // a shield for a fully charged one.
    slow::g_haste60 += float(slow::StolenTime60(slow::g_rules, tier));
    if (tier >= slow::kTierFull && slow::g_rules.shield > 0.0f) slow::g_shield_due = true;
    // The cure: a slowed shooter is freed of everything.
    slow::Cure();
  }
  // A simulant hit: slowed here (the host keeps the simulants' slows).
  const uint32_t victim = ch::ChrOfMpNumber(base, int(r4));
  const int victim_bot = r4 >= 8 ? ch::BotNumber(base, victim) : -1;
  if (victim_bot >= 0 && victim_bot < 8) {
    slow::BotState& b = slow::g_bots[victim_bot];
    if (b.chr != victim) b = {};
    b.chr = victim;
    const bool started = slow::StartOn(b.st, tier, int32_t(r3));
    b.st.attacker_prop = ch::PropOfChr(base, attacker);
    if (started) slow::MarkBotSlowed(victim_bot, tier);
  }
}

// The start of the player-hit function sub_821274A0 (0x821274A0): r10 = the disarm flag,
// the blur code is the byte at 87(r1) (its stack argument), r3/r4 = the attacker's and the
// victim's player numbers. On the victim's PC this is the replay of a hit sent by another
// PC; a Slow Gun's mark is noted and cleared before the game reads either.
void PdSimsNoteHitByNumber(const uint8_t* base, uint32_t attacker, uint32_t victim);  // simulant behaviours

void PdGeminiBlame(const uint8_t* base, int attacker, int victim);

void PdSlowHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4) {
  namespace slow = pd::slow;
  // The flight recorder: a hit on this PC's player, and on the host those on the simulants too.
  if (pd::recorder::g_recorder.on && (r4 == 0 || (r4 >= 8 && rex::kernel::xam::netplay::IsHostingSession()))) {
    pd::recorder::g_recorder.Write("hit", "\"from\":\"" + PdRecorderName(base, int(r3)) + "\",\"on\":\"" +
                                              PdRecorderName(base, int(r4)) + "\"");
  }
  PdSimsNoteHitByNumber(base, r3, r4);  // a hit on a simulant: who did it (pd_sims.h, retaliate)
  PdGeminiBlame(base, int(r3), int(r4));  // a hit on a bound fighter: who did it (pd_gemini.h)
  if (PdPhantomHitEntry(base, sp, disarm, r3, r4)) return;  // Exorcise on the ghost (pd_phantom.h)
  if (PdSnipeHitEntry(base, sp, disarm, r3, r4)) return;  // the sniper's marked hit (pd_sniper.h)
  if (PdSwapHitEntry(base, sp, disarm, r3, r4)) return;  // the Swap Mine's marked hit (pd_swap.h)
  const uint32_t blur_code = base[sp + 87];
  if (*disarm == 0 && blur_code == 0) return;
  if (!slow::IsMarker(*disarm, blur_code)) return;
  *disarm = 0;
  base[sp + 87] = 0;
  if (r4 != 0) return;  // the victim is not this PC's player (players[0])
  const bool started = slow::Start(blur_code, int32_t(r3));  // false (ignored) at the most stacks
  // A simulant attacker (8 and up): its prop, for the poison's credit (players are found by number).
  if (started && r3 >= 8) slow::g_state.attacker_prop = pd::chr::PropOfChr(base, pd::chr::ChrOfMpNumber(base, int(r3)));
}

// bgun_tick_mauler_charge where a charge step takes a round (0x821760A4): `hand` is the
// hand, `loaded` its rounds, `level` the new whole charge (1-5). Returns the rounds the
// game then takes one from: a Slow Gun step takes its share of the clip (ChargeDrain),
// which can be none (the game's own -1 is then made up for).
uint32_t PdSlowChargeDrain(uint8_t* base, uint32_t hand, uint32_t loaded, uint32_t level) {
  namespace slow = pd::slow;
  if (base[hand] != slow::kWeaponSlow) return loaded;  // hand+0 = its weapon
  // Only the local player's own hands: this PC also ticks its copies of the other
  // players' guns, whose rounds come from their own PCs.
  const uint32_t local = GuestU32(base, pd::player::kPlayers);
  if (!local || hand < local + pd::custom::kPlayerHands || hand >= local + pd::custom::kHandLeft + pd::custom::kHandSize)
    return loaded;
  const int32_t drain = slow::ChargeDrain(int32_t(loaded), int32_t(level));
  return uint32_t(int32_t(loaded) - drain + 1);  // the game takes 1 from this
}

// The Slow Gun's colours, from its settings (every frame).
REXCVAR_DEFINE_STRING(pd_slow_charge_tint, "purple", "PerfectDark",
                      "Slow Gun: the colour its gun glows as it charges (a name or #RRGGBB)");
REXCVAR_DEFINE_STRING(pd_slow_beam_tint, "purple", "PerfectDark",
                      "Slow Gun: the colour of its shots' tracers (a name or #RRGGBB)");
// The slow's settings (the host's in a match: step 6).
REXCVAR_DEFINE_DOUBLE(pd_slow_seconds, 10.0, "PerfectDark",
                      "Slow Gun: how long a primary hit slows (seconds; charged hits last longer)");
REXCVAR_DEFINE_DOUBLE(pd_slow_full_charge, 3.0, "PerfectDark",
                      "Slow Gun: how many times longer a fully charged hit slows");
REXCVAR_DEFINE_INT32(pd_slow_move, 75, "PerfectDark", "Slow Gun: a slowed player's movement speed, %");
REXCVAR_DEFINE_INT32(pd_slow_aim, 75, "PerfectDark", "Slow Gun: a slowed player's mouse aim speed, %");
REXCVAR_DEFINE_INT32(pd_slow_fire, 75, "PerfectDark", "Slow Gun: a slowed player's gun speed (fire rate), %");
REXCVAR_DEFINE_INT32(pd_slow_blur, 2000, "PerfectDark",
                     "Slow Gun: the blur while slowed (0-5000; a fully charged hit: pd_slow_blur_full)");
REXCVAR_DEFINE_INT32(pd_slow_blur_full, 4000, "PerfectDark", "Slow Gun: the blur after a fully charged hit");
REXCVAR_DEFINE_DOUBLE(pd_slow_sway, 1.0, "PerfectDark",
                      "Slow Gun: how far a slowed player's view sways, degrees each way (0 = none)");
REXCVAR_DEFINE_DOUBLE(pd_slow_sway_full, 4.0, "PerfectDark", "Slow Gun: the view's sway after a fully charged hit");
REXCVAR_DEFINE_DOUBLE(pd_chronos_max_seconds, 30.0, "PerfectDark",
                      "Chronos time debt: the most slow stacked hits can pile up, seconds");
REXCVAR_DEFINE_INT32(pd_chronos_stack_step, 10, "PerfectDark",
                     "Chronos time debt: each further stacked hit takes this many % more speed");
REXCVAR_DEFINE_INT32(pd_chronos_max_stacks, 3, "PerfectDark",
                     "Chronos time debt: the most stacks; a hit beyond them changes nothing");
REXCVAR_DEFINE_INT32(pd_chronos_full_stacks, 3, "PerfectDark",
                     "Chronos time debt: how many stacks a fully charged hit counts as");
REXCVAR_DEFINE_DOUBLE(pd_chronos_steal, 3.0, "PerfectDark",
                      "Chronos stolen time: the shooter's haste per hit, seconds (0 = none)");
REXCVAR_DEFINE_DOUBLE(pd_chronos_steal_full, 8.0, "PerfectDark",
                      "Chronos stolen time: the shooter's haste per fully charged hit, seconds");
REXCVAR_DEFINE_INT32(pd_chronos_haste, 150, "PerfectDark",
                     "Chronos stolen time: the shooter's movement and gun speed while hasted, % (100-300)");
REXCVAR_DEFINE_DOUBLE(pd_chronos_shield, 4.0, "PerfectDark",
                      "Chronos: the shield a fully charged hit gives the shooter (a full shield is 8; 0 = none)");
REXCVAR_DEFINE_INT32(pd_chronos_power, 100, "PerfectDark", "Chronos: its shots' damage, % (not the poison's)");
REXCVAR_DEFINE_INT32(pd_chronos_fire_rate, 150, "PerfectDark",
                     "Chronos: how soon it fires again, % (100 = a shot every ~2 s; 200 = twice as often)");
REXCVAR_DEFINE_INT32(pd_chronos_clip, 3, "PerfectDark", "Chronos: its clip, rounds");
REXCVAR_DEFINE_BOOL(pd_chronos_age_clip, true, "PerfectDark", "Chronos aged clip: a hit empties the victim's loaded rounds");
REXCVAR_DEFINE_DOUBLE(pd_chronos_rewind, 15.0, "PerfectDark",
                      "Chronos rewind: a full charge throws the victim back this many seconds (0 = off)");
REXCVAR_DEFINE_INT32(pd_chronos_max_ammo, 30, "PerfectDark",
                     "Chronos: the most rounds a player can carry for it, its clip of 3 included");
REXCVAR_DEFINE_INT32(pd_slow_beam_width, 200, "PerfectDark",
                     "Slow Gun: its shots' beams, % of the Laser's width (wider when charged)");
REXCVAR_DEFINE_DOUBLE(pd_slow_poison_seconds, 4.0, "PerfectDark",
                      "Slow Gun: how long its poison lasts (seconds, one tick a second; death ends it)");
REXCVAR_DEFINE_DOUBLE(pd_slow_poison_damage, 0.3, "PerfectDark",
                      "Slow Gun: the damage of each poison tick (full health is about 8; 0.3 x 4 ticks = 15%)");

REXCVAR_DEFINE_STRING(pd_slow_player_tint, "green", "PerfectDark",
                      "Slow Gun: the colour a slowed player is drawn with (a name, #RRGGBB or off; this PC's view)");

// The rules in use: this PC's settings, or online the host's (pd_slow.h, "SLOW" blob).
namespace {
bool slow_hosting = false;
pd::slow::Rules slow_sent;
uint32_t slow_poll_frames = 0;

pd::slow::Rules PdSlowOwnRules() {
  pd::slow::Rules r;
  r.seconds = float(std::clamp(REXCVAR_GET(pd_slow_seconds), 0.0, 600.0));
  r.full_charge = float(std::clamp(REXCVAR_GET(pd_slow_full_charge), 1.0, 10.0));
  r.move = std::clamp(REXCVAR_GET(pd_slow_move), 5, 100);
  r.aim = std::clamp(REXCVAR_GET(pd_slow_aim), 5, 100);
  r.fire = std::clamp(REXCVAR_GET(pd_slow_fire), 5, 100);
  r.blur = std::clamp(REXCVAR_GET(pd_slow_blur), 0, 5000);
  r.blur_full = std::clamp(REXCVAR_GET(pd_slow_blur_full), 0, 5000);
  r.poison_seconds = float(std::clamp(REXCVAR_GET(pd_slow_poison_seconds), 0.0, 120.0));
  r.poison_damage = float(std::clamp(REXCVAR_GET(pd_slow_poison_damage), 0.0, 100.0));
  r.sway = float(std::clamp(REXCVAR_GET(pd_slow_sway), 0.0, 45.0));
  r.sway_full = float(std::clamp(REXCVAR_GET(pd_slow_sway_full), 0.0, 45.0));
  r.max_seconds = float(std::clamp(REXCVAR_GET(pd_chronos_max_seconds), 1.0, 600.0));
  r.stack_step = std::clamp(REXCVAR_GET(pd_chronos_stack_step), 0, 50);
  r.steal = float(std::clamp(REXCVAR_GET(pd_chronos_steal), 0.0, 60.0));
  r.steal_full = float(std::clamp(REXCVAR_GET(pd_chronos_steal_full), 0.0, 60.0));
  r.age_clip = REXCVAR_GET(pd_chronos_age_clip);
  r.rewind = float(std::clamp(REXCVAR_GET(pd_chronos_rewind), 0.0, 15.0));
  r.max_stacks = std::clamp(REXCVAR_GET(pd_chronos_max_stacks), 1, 20);
  r.full_stacks = std::clamp(REXCVAR_GET(pd_chronos_full_stacks), 1, 20);
  r.clip = std::clamp(REXCVAR_GET(pd_chronos_clip), 1, 255);
  r.max_ammo = std::clamp(REXCVAR_GET(pd_chronos_max_ammo), r.clip, 999);
  r.haste = std::clamp(REXCVAR_GET(pd_chronos_haste), 100, 300);
  r.shield = float(std::clamp(REXCVAR_GET(pd_chronos_shield), 0.0, double(pd::slow::kFullShield)));
  r.power = std::clamp(REXCVAR_GET(pd_chronos_power), 0, 1000);
  r.fire_rate = std::clamp(REXCVAR_GET(pd_chronos_fire_rate), 10, 1000);
  return r;
}

void PdSlowLogRules(const char* who, const pd::slow::Rules& r) {
  REXLOG_INFO("[slow] {}: {:.1f} s (x{:.1f} full charge), move {}%, aim {}%, fire {}%, blur {}/{}, sway {:.1f}/{:.1f}, "
              "poison {:.1f} s x {:.2f}; Chronos: max {:.0f} s, stack -{}% (max {}, full charge {}), steal {:.1f}/{:.1f} s, "
              "aged clip {}, rewind {:.1f} s, ammo {}, haste {}%, shield {:.1f}, power {}%, fire rate {}%, clip {}", who, r.seconds, r.full_charge, r.move, r.aim, r.fire, r.blur, r.blur_full,
              r.sway, r.sway_full, r.poison_seconds, r.poison_damage, r.max_seconds, r.stack_step, r.max_stacks, r.full_stacks,
              r.steal, r.steal_full, r.age_clip ? "on" : "off", r.rewind, r.max_ammo, r.haste, r.shield,
              r.power, r.fire_rate, r.clip);
}

void PdSlowRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace slow = pd::slow;
  const slow::Rules own = PdSlowOwnRules();
  if (netplay::IsHostingSession()) {
    if (!slow_hosting || own != slow_sent) {
      const std::vector<uint8_t> blob = slow::EncodeBlob(own);
      netplay::SetHostBlob(slow::kBlobKey, blob.data(), blob.size());
      PdSlowLogRules("hosting: rules sent to the joined PCs", own);
      slow_hosting = true;
      slow_sent = own;
    }
    slow::g_rules = own;
    return;
  }
  slow_hosting = false;
  if (!netplay::IsJoinedSession()) {
    slow::g_rules = own;
    return;
  }
  if (++slow_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  slow::Rules host;  // the defaults until the host's are heard
  const bool heard = netplay::LatestHostBlob(slow::kBlobKey, &blob) && slow::DecodeBlob(blob.data, &host);
  if (host != slow::g_rules) PdSlowLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  slow::g_rules = host;
}
}  // namespace

void PdSlowTick(uint8_t* base);

void PdSlowFrame(uint8_t* base) {
  namespace slow = pd::slow;
  PdSlowRulesFrame();
  // Chronos's ammo type (pd_slow.h, "Its ammo"): its reserve's capacity follows the rules.
  SetGuestU32(base, slow::kAmmoTypes + slow::kAmmoType * slow::kAmmoTypeSize,
              uint32_t(slow::ReserveCapacity(slow::g_rules.max_ammo, slow::g_rules.clip)));
  slow::g_player_tint = pd::custom::ParseTint(REXCVAR_GET(pd_slow_player_tint));
  PdSlowTick(base);
  const uint32_t charge = pd::custom::ParseTint(REXCVAR_GET(pd_slow_charge_tint));
  if (charge != pd::custom::kNoTint) slow::g_charge_colour = (charge << 8) | 0x7F;  // the Mauler's own alpha
  const uint32_t beam = pd::custom::ParseTint(REXCVAR_GET(pd_slow_beam_tint));
  if (beam != pd::custom::kNoTint) slow::g_beam_colour = beam;
  slow::g_beam_width = std::clamp(REXCVAR_GET(pd_slow_beam_width), 10, 1000);
}

// The local player's slow, once a frame (game thread, at the frame's start, where the
// frame clock is the real one): its timer runs while the player is alive, the blur is
// kept up, and the mouse aim factor follows.
void PdSlowTick(uint8_t* base) {
  namespace slow = pd::slow;
  slow::State& st = slow::g_state;
  const uint32_t player = GuestU32(base, pd::player::kPlayers);  // players[0]: this PC's player
  if (GuestU32(base, kGVarsMpRunning) == 0 || !player) {
    st = {};  // no match: nobody is slowed
    std::fill(std::begin(slow::g_marked60), std::end(slow::g_marked60), 0.0f);
    std::fill(std::begin(slow::g_bot_marked60), std::end(slow::g_bot_marked60), 0.0f);
    for (auto& b : slow::g_bots) b = {};
    slow::g_haste60 = 0.0f;  // and no stolen time or shield is carried into the next match
    slow::g_shield_due = false;
    slow::g_hud_haste = 0.0f;
    slow::g_aim_factor = 1.0f;
    slow::g_hud_seconds = 0.0f;
    return;
  }
  // Who this PC sees slowed (the tint): each mark counts down while its player is alive.
  const float frame60 = slow::LoadF32(base, slow::kClockFreal);
  for (int i = 0; i < 8; ++i) {
    if (slow::g_marked60[i] <= 0.0f) continue;
    const uint32_t other = pd::player::Player(base, i);
    if (!other) {
      slow::g_marked60[i] = 0.0f;
    } else if (GuestU32(base, other + kPlayerIsDead) == 0) {
      slow::g_marked60[i] -= frame60;
    }
  }
  for (int i = 0; i < 8; ++i) {  // the same for the simulants
    if (slow::g_bot_marked60[i] <= 0.0f) continue;
    const uint32_t bot = pd::chr::Bot(base, i);
    if (!bot) {
      slow::g_bot_marked60[i] = 0.0f;
    } else if (!pd::chr::IsDown(base, bot)) {
      slow::g_bot_marked60[i] -= frame60;
    }
  }
  // Rewind's history: where this PC's player is, each frame it is alive (a new life
  // starts a new history, so a rewind never goes back across a death).
  {
    const uint32_t prop = GuestU32(base, player + pd::player::kProp);
    if (GuestU32(base, player + kPlayerIsDead) != 0 || !prop) {
      slow::g_history_count = 0;
    } else {
      const pd::player::Vec pos = pd::player::LoadVec(base, prop + pd::player::kPropPos);
      slow::Remember({pos.x, pos.y, pos.z, slow::LoadF32(base, player + pd::player::kTheta),
                      int16_t((base[prop + pd::player::kPropRooms] << 8) | base[prop + pd::player::kPropRooms + 1])});
    }
  }
  // Stolen time's haste (this PC's player as a shooter): it runs down while alive; death
  // ends it, and any shield still due.
  if (GuestU32(base, player + kPlayerIsDead) != 0) {
    slow::g_haste60 = 0.0f;
    slow::g_shield_due = false;
  } else if (slow::g_haste60 > 0.0f) {
    slow::g_haste60 = std::max(0.0f, slow::g_haste60 - frame60);
  }
  slow::g_hud_haste = slow::g_haste60 / 60.0f;
  // The cure (pd_slow.h Cure): the blur and the breathing the slow held up go at once.
  if (slow::g_cure_due) {
    slow::g_cure_due = false;
    const uint32_t prop = GuestU32(base, player + pd::player::kProp);
    const uint32_t chr = prop ? GuestU32(base, prop + 4) : 0;  // prop+4 = its chr
    if (chr) base[chr + kChrBlur] = base[chr + kChrBlur + 1] = 0;
    slow::StoreF32(base, player + kPlayerBreathing, 0.0f);
  }
  if (!slow::Active()) {
    slow::g_aim_factor = 1.0f;
    slow::g_hud_seconds = 0.0f;
    return;
  }
  const bool dead = GuestU32(base, player + kPlayerIsDead) != 0;
  slow::g_hud_seconds = st.left60 / 60.0f;  // the countdown on this player's screen
  slow::g_hud_stacks = st.stacks;
  slow::g_hud_paused = dead;
  if (dead) {
    st.poison_left60 = 0.0f;  // death ends the poison (the slow waits for the next life)
    st.poison_due = 0;
    st.rewind_due = false;
  } else {
    const float dt60 = slow::LoadF32(base, slow::kClockFreal);  // 60ths of a second this frame
    st.left60 -= dt60;
    slow::PoisonClock(dt60);
    // The dizziness fades out over the last 2 seconds.
    const float fade = std::min(1.0f, std::max(st.left60, 0.0f) / 120.0f);
    // The blur: topped up to its level.
    const uint32_t prop = GuestU32(base, player + pd::player::kProp);
    const uint32_t chr = prop ? GuestU32(base, prop + 4) : 0;  // prop+4 = its chr
    if (chr) {
      const int32_t want = int32_t(float(slow::TierBlur(slow::g_rules, st.tier)) * fade);
      const int32_t now = int16_t((base[chr + kChrBlur] << 8) | base[chr + kChrBlur + 1]);
      if (now < want) {
        base[chr + kChrBlur] = uint8_t(want >> 8);
        base[chr + kChrBlur + 1] = uint8_t(want);
      }
    }
    // Breathing: held up to the hit's level (the game lets it fall again afterwards).
    const float breath = slow::TierBreathing(st.tier) * fade;
    if (slow::LoadF32(base, player + kPlayerBreathing) < breath) slow::StoreF32(base, player + kPlayerBreathing, breath);
    // Sway: the view turns by how much the wave's offset changed this frame.
    // It also fades in over its first second, so the view does not jump when it starts.
    slow::Sway& sw = slow::g_sway;
    sw.t60 += dt60;
    const float fade_in = std::min(1.0f, sw.t60 / 60.0f);
    float theta = 0.0f, verta = 0.0f;
    slow::SwayOffset(sw.t60, slow::TierSway(slow::g_rules, st.tier) * fade * fade_in, &theta, &verta);
    PerfectDarkApp::AddLookTurn(theta - sw.theta, verta - sw.verta);
    sw.theta = theta;
    sw.verta = verta;
  }
  if (st.left60 <= 0.0f && st.poison_left60 <= 0.0f && st.poison_due == 0) {
    st = {};
    slow::g_sway = {};
  }
  // Dead, the aim is not slowed (the death screen and the respawn run at normal speed).
  slow::g_aim_factor = dead ? 1.0f : slow::Factor(slow::g_rules.aim);
}

// The poison's ticks that fell due, applied from the local player's own tick (the test
// tools' input-step hook, PdTestPlayerTick: g_Vars.currentplayer is that player, and the
// game's functions can be called). Each tick is chr_damage_by_dizziness (sub_8212DD90:
// r3 chr, f1 damage, r5 vector, r6 gset, r7 the attacker's prop; it skips the shield,
// as the combat knife's poison does) with the Slow Gun's gset and the attacker's prop,
// so a poison kill gives the attacker the frag. The vector is zero: no knockback.
namespace {
bool TestTeleport(PPCContext& ctx, uint8_t* base, uint32_t player, pd::player::Vec want, float theta,
                  int16_t first_room, const float* air_feet = nullptr);  // the test tools' teleport (below)
struct TestGround {
  int16_t room = -1;         // the room with a floor under the point (-1: none)
  float ground = 0.0f;       // that floor's height
  int16_t first_valid = -1;  // with no floor: the first room tried (for a mid-air point)
  float no_ground = 0.0f;    // and what the ground search answered there
};
TestGround TestFindGround(PPCContext& ctx, uint8_t* base, pd::player::Vec want, int16_t first_room,
                          uint32_t player);  // the floor under a point (below)
}

// Chronos's effects that need the game's functions, from this PC's player's own tick
// (the test tools' input-step hook: g_Vars.currentplayer is that player):
//   - stolen time's shield (the shooter's side, after a fully charged hit): chr_set_shield
//     sub_821169C0 (r3 chr, f1 amount), which also shows the health bar; up to a full 8;
//   - aged clip: both hands' loaded rounds (hand+544) become 0;
//   - rewind: the player goes back to where it was (TestTeleport, as the test pipe's
//     `tp`), with a frame of static (player+16 visionmode 3);
//   - then the poison's ticks.
void PdSlowPoison(PPCContext& ctx, uint8_t* base);
void PdSlowPlayerTick(PPCContext& ctx, uint8_t* base) {
  namespace slow = pd::slow;
  namespace pl = pd::player;
  slow::State& st = slow::g_state;
  const uint32_t player = GuestU32(base, pd::player::kPlayers);
  if (!player || GuestU32(base, kGVarsCurrentPlayer) != player) return;
  const bool alive = GuestU32(base, player + kPlayerIsDead) == 0;
  if (slow::g_shield_due && alive) {
    slow::g_shield_due = false;
    const uint32_t prop = GuestU32(base, player + pl::kProp);
    const uint32_t chr = prop ? GuestU32(base, prop + 4) : 0;  // prop+4 = its chr
    if (chr) {
      const float now = slow::LoadF32(base, chr + slow::kChrShield);
      PPCContext call = ctx;
      call.r1.u64 = ctx.r1.u32 - 0x600;
      call.r3.u64 = chr;
      call.f1.f64 = std::min(now + slow::g_rules.shield, slow::kFullShield);
      sub_821169C0(call, base);  // chr_set_shield
    }
  }
  if (!slow::Active() || !alive) return;
  if (st.age_due) {
    st.age_due = false;
    for (uint32_t h = 0; h < 2; ++h) {
      SetGuestU32(base, player + pd::custom::kPlayerHands + h * pd::custom::kHandSize + slow::kHandLoadedAmmo, 0);
    }
  }
  if (st.rewind_due) {
    st.rewind_due = false;
    slow::Place p;
    if (slow::PlaceAgo(int(slow::g_rules.rewind * 60.0f), &p)) {
      TestTeleport(ctx, base, player, {p.x, p.y, p.z}, p.theta, p.room);
      base[player + 16] = 0;
      base[player + 17] = 3;  // u16 visionmode 3: a frame of static
      slow::g_history_count = 0;  // the history starts again from there
    }
  }
  PdSlowPoison(ctx, base);
}

void PdSlowPoison(PPCContext& ctx, uint8_t* base) {
  namespace slow = pd::slow;
  namespace pl = pd::player;
  slow::State& st = slow::g_state;
  if (st.poison_due <= 0) return;
  const uint32_t player = GuestU32(base, pd::player::kPlayers);
  if (!player || GuestU32(base, kGVarsCurrentPlayer) != player) return;
  const uint32_t prop = GuestU32(base, player + pl::kProp);
  const uint32_t chr = prop ? GuestU32(base, prop + 4) : 0;
  if (!chr || GuestU32(base, player + kPlayerIsDead) != 0) {
    st.poison_due = 0;
    return;
  }
  const uint32_t attacker_player = st.attacker >= 0 ? pl::Player(base, st.attacker) : 0;
  const uint32_t attacker_prop =
      st.attacker_prop ? st.attacker_prop : (attacker_player ? GuestU32(base, attacker_player + pl::kProp) : 0);
  const uint32_t scratch = ctx.r1.u32 - 0x400;  // under the game's stack (as the Ricochet Laser's calls)
  pl::StoreVec(base, scratch, {0.0f, 0.0f, 0.0f});
  SetGuestU32(base, scratch + 16, uint32_t(slow::kWeaponSlow) << 24);  // gset {weapon, 0, 0, primary}
  for (; st.poison_due > 0; --st.poison_due) {
    PPCContext call = ctx;
    call.r1.u64 = scratch - 0x200;
    call.r3.u64 = chr;
    call.f1.f64 = slow::g_rules.poison_damage;
    call.r5.u64 = scratch;
    call.r6.u64 = scratch + 16;
    call.r7.u64 = attacker_prop;
    slow::g_poisoning = true;
    sub_8212DD90(call, base);  // chr_damage_by_dizziness
    slow::g_poisoning = false;
  }
}

// This PC's player number whose chr is `chr`, or -1 (a simulant).
int PlayerNumberOfChr(const uint8_t* base, uint32_t chr) {
  namespace pl = pd::player;
  for (int n = 0; n < 8; ++n) {
    const uint32_t prop = pl::PropOf(base, pl::Player(base, n));
    if (prop && ChrOfProp(base, prop) == chr) return n;
  }
  return -1;
}

// shot_create right after its shot_calculate_hits (0x821FC9B8; r31 = the hand number;
// the shot's start at 144(r1), its direction at 112(r1)), on every PC for every
// player's shot (g_Vars.currentplayer = the shooter): a player a Slow Gun shot hit is
// marked as slowed on this PC, for the tint. What the shot hit is found as the Ricochet
// Laser finds it: the first player on the line from the shot's start to the game's hit
// point (the hand's hit position, hand+1372), other than the shooter. (r3 here is NOT
// the prop hit: it was 0 for a hit, test R4.)
void PdSlowShotHit(PPCContext& ctx, uint8_t* base) {
  namespace slow = pd::slow;
  const uint32_t shooter = GuestU32(base, kGVarsCurrentPlayer);
  if (!shooter || base[shooter + pd::custom::kPlayerWeapon] != slow::kWeaponSlow) return;
  const uint32_t hand = shooter + pd::custom::kPlayerHands + (ctx.r31.u32 & 1) * pd::custom::kHandSize;
  rico::Vec dir = RicoLoadVec(base, ctx.r1.u32 + 112);
  const float len = rico::Length(dir);
  if (len < 0.001f) return;
  dir = dir * (1.0f / len);
  const rico::Vec from = RicoLoadVec(base, ctx.r1.u32 + 144);
  const rico::Vec to = RicoLoadVec(base, hand + rico::kHandHitPos) + dir * 20.0f;
  const uint32_t victim = FirstChr(base, from, to, ChrOfProp(base, GuestU32(base, shooter + pd::player::kProp)));
  if (!victim) return;
  const uint32_t tier = slow::TierOfCharge(slow::LoadF32(base, hand + slow::kHandCharge));
  if (pd::chr::IsBot(base, victim)) {
    slow::MarkBotSlowed(pd::chr::BotNumber(base, victim), tier);
  } else {
    slow::MarkSlowed(PlayerNumberOfChr(base, victim), tier);
  }
  // The cure: the shooter hit someone, so it is no longer slowed (no more tint).
  const int shooter_number = pd::crossbow::PlayerOfProp(base, GuestU32(base, shooter + pd::player::kProp));
  if (shooter_number >= 0 && shooter_number < 8) slow::g_marked60[shooter_number] = 0.0f;
}

// shot_create right after its shot_calculate_hits (0x821FC9B8; the shot's start at 144(r1),
// its direction at 112(r1); g_Vars.currentplayer = the shooter): a Chameleon shot fired on
// this PC that the game's own test let through without hitting a player (it tests only the
// players it counts as on screen) is tested again here, along its whole line up to the
// X-ray distance, walls or not: the first player or simulant on it (FirstChr, the body capsule)
// takes the shot's damage through chr_damage_by_laser (sub_8212DDE0: r3 chr, f1 damage, r5
// direction, r6 gset, r7 the attacker's prop), as a Shredder's bolt does. Other PCs replay
// the shot too, but only the shooter's PC deals its damage, as the game does.
void PdChamShotHit(PPCContext& ctx, uint8_t* base) {
  namespace cham = pd::cham;
  namespace pl = pd::player;
  const uint32_t shooter = GuestU32(base, kGVarsCurrentPlayer);
  if (!cham::IsLocalPlayer(base, shooter) || !cham::Holds(base, shooter)) return;
  if (cham::g_shot_hit_player) return;  // the game's own test hit someone
  const uint32_t hand = shooter + pd::custom::kPlayerHands + (ctx.r31.u32 & 1) * pd::custom::kHandSize;
  if (base[hand + 3] != 0) return;  // the hand's gset +3 = the function: only the shot (0)
  rico::Vec dir = RicoLoadVec(base, ctx.r1.u32 + 112);
  const float len = rico::Length(dir);
  if (len < 0.001f) return;
  dir = dir * (1.0f / len);
  const rico::Vec from = RicoLoadVec(base, ctx.r1.u32 + 144);
  const rico::Vec to = from + dir * float(cham::g_rules.xray_range);
  const uint32_t chr = FirstChr(base, from, to, ChrOfProp(base, pl::PropOf(base, shooter)));  // a player or a simulant
  if (!chr) return;
  const RicoScratch s(ctx);
  RicoStoreVec(base, s.from, dir);
  pl::StoreU32(base, s.to, uint32_t(cham::kWeapon) << 24);  // gset {weapon, 0, 0, primary}
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = chr;
  call.f1.f64 = cham::g_rules.damage;
  call.r5.u64 = s.from;
  call.r6.u64 = s.to;
  call.r7.u64 = pl::PropOf(base, shooter);
  sub_8212DDE0(call, base);  // chr_damage_by_laser
  cham::g_shot_hit_player = true;
}

// The local player's move tick before its input step (0x820F4DB0): movement and stick aim
// run slower (the game puts the clock back at the tick's end).
// Also the shooter's haste (faster). Not while dead: the death screen and the respawn run
// on this clock too, and a slowed respawn took far too long.
float PdRiposteWalk();
void PdSlowMoveClock(uint8_t* base) {
  namespace slow = pd::slow;
  // A custom map's speed zone (pd_map_mechanics.h) scales the same clock.
  // So do a ghost's speed (pd_phantom.h) and a raised barrier (pd_riposte.h).
  const float zone = pd::mech::g_speed_factor * pd::phantom::g_speed_factor * PdRiposteWalk();
  if (!slow::Active() && slow::g_haste60 <= 0.0f && zone == 1.0f) return;
  const uint32_t player = GuestU32(base, pd::player::kPlayers);
  if (!player || GuestU32(base, kGVarsCurrentPlayer) != player) return;  // only this PC's player
  if (GuestU32(base, player + kPlayerIsDead) != 0) return;
  slow::ScaleClock(base, slow::ClockFactor(slow::g_rules.move) * zone, &slow::g_move_clock);
}

// ---- Simulants' shots ------------------------------------------------------------------

// chr_shoot (sub_8212EEF0) as it makes a shot's fireslot and beam (the call to
// chr_create_fireslot sub_82118C70 at 0x82130288; r1 = chr_shoot's frame: the gset at
// 144(r1) {weapon, ..., function at 147}, the gun's position at 152(r1), where the shot
// ended at 200(r1); r28 = the chr). Every PC runs it for every simulant's shot (the host
// for real, the others to show it). For a simulant:
//   - a Shredder's shot starts its bolt, as a player's does (ShredFire): on the host, which
//     tells the other PCs;
//   - a Charge Dart Rifle's shot draws its beams (PdDartBotShot), or starts the Shock Coil;
//   - a cloaked Chameleon holder is shown for a moment (chr_uncloak_temporarily
//     sub_82108B90; its length is the Chameleon's reveal, PdHookChamReveal).
void PdDartBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to);
void PdPsgBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to);
void PdFenceBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to);
void PdFenceNoteBotShot(uint8_t* base, uint32_t chr, const pd::player::Vec& from, const pd::player::Vec& to);
void PdScorpBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to);
void PdPulsarBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to);
void PdPulsarNoteBotShot(const uint8_t* base, uint32_t chr, const pd::player::Vec& from, const pd::player::Vec& to);
void PdGasBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to);
void PdGasNoteBotShot(const uint8_t* base, uint32_t chr, const pd::player::Vec& from, const pd::player::Vec& to);
void PdHydraBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to);
void PdBotShot(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t chr) {
  namespace pl = pd::player;
  namespace netplay = rex::kernel::xam::netplay;
  if (!pd::chr::IsBot(base, chr)) return;
  const uint8_t weapon = base[sp + 144];
  if (weapon == pd::pulsar::kWeapon) {  // its orbs: the host launches them
    if (!netplay::IsJoinedSession()) PdPulsarBotShot(ctx, base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
    return;
  }
  if (weapon == pd::gas::kWeapon) {  // its mines and its Igniter: the same
    if (!netplay::IsJoinedSession()) PdGasBotShot(ctx, base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
    return;
  }
  if (weapon != pd::fence::kWeapon) PdGasNoteBotShot(base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
  if (weapon != pd::fence::kWeapon) PdPulsarNoteBotShot(base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
  if (weapon != pd::fence::kWeapon) PdFenceNoteBotShot(base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
  if (weapon == pd::fence::kWeapon && !netplay::IsJoinedSession()) {
    PdFenceBotShot(ctx, base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
    return;
  }
  if (weapon == pd::cham::kWeapon && (pl::LoadU32(base, chr + kChrHidden) & pd::cham::kChrHiddenCloaked)) {
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x400;
    call.r3.u64 = chr;
    sub_82108B90(call, base);  // chr_uncloak_temporarily
    return;
  }
  if (weapon == pd::hydra::kWeapon && !netplay::IsJoinedSession()) {
    PdHydraBotShot(ctx, base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
    return;
  }
  if (weapon == pd::dart::kWeapon && !netplay::IsJoinedSession()) {
    PdDartBotShot(ctx, base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
    return;
  }
  if (weapon == pd::scorpion::kWeapon && !netplay::IsJoinedSession()) {
    PdScorpBotShot(ctx, base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
    return;
  }
  if (weapon == pd::psg::kWeapon && !netplay::IsJoinedSession()) {
    PdPsgBotShot(ctx, base, chr, pl::LoadVec(base, sp + 152), pl::LoadVec(base, sp + 200));
    return;
  }
  if (weapon != pd::shredder::kWeapon || netplay::IsJoinedSession()) return;  // the host's to start
  pd::shredder::Launch l;
  // Either shell, at random (left to the game, a simulant hardly ever takes the second function).
  // Ricochet needs its shells loaded; the game takes one of them itself.
  const uint32_t clip = pl::LoadU32(base, chr + pd::chr::kChrAibot) + pd::chr::kAibotLoadedAmmo;
  const int32_t loaded = int32_t(pl::LoadU32(base, clip)), cost = pd::shredder::g_rules.shells;
  l.function = loaded >= cost && std::rand() % 2 ? pd::shredder::kRicochet : pd::shredder::kScatter;
  if (l.function == pd::shredder::kRicochet) pl::StoreU32(base, clip, uint32_t(loaded - (cost - 1)));
  l.muzzle = RicoLoadVec(base, sp + 152);
  l.at = RicoLoadVec(base, sp + 200);
  if (rico::Length(l.at - l.muzzle) < 1.0f) return;
  l.dir = pd::shredder::Unit(l.at - l.muzzle);
  const uint32_t shooter_prop = pd::chr::PropOfChr(base, chr);
  if (!FirstChr(base, l.muzzle, l.at + l.dir * 20.0f, chr)) {  // it ended on no one: a surface
    const RicoScratch s(ctx);
    l.wall = RicoFirstWall(ctx, base, s, shooter_prop, l.muzzle, l.dir, l.at, rico::kReach, &l.at, &l.normal, &l.room);
  }
  ShredFire(ctx, base, l, shooter_prop);
}

// ---- Chronos and the simulants (pd_slow.h, "Simulants") --------------------------------

// Once a level frame on the host, from the local player's tick (game functions can be
// called there): each simulant's slow runs down while it is alive, its blur is kept up,
// and the effects of a hit are carried out: the aged clip (aibot loadedammo, both hands,
// to 0), the rewind (chr_move_to_pos sub_8211E9D8: r3 chr, r4 pos, r5 rooms, f1 angle,
// r7 force, as bot_spawn moves a respawning simulant), the poison's ticks
// (chr_damage_by_dizziness, credited to the attacker's prop) and, for a simulant that
// hit with Chronos, its haste's countdown and the shield (chr_set_shield).
void PdSlowBotsTick(PPCContext& ctx, uint8_t* base) {
  namespace slow = pd::slow;
  namespace ch = pd::chr;
  namespace pl = pd::player;
  namespace netplay = rex::kernel::xam::netplay;
  if (!ch::RunsSimulants(base)) return;  // simulants live on the host
  static uint32_t ticked_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame == ticked_frame) return;
  ticked_frame = frame;
  const float dt60 = slow::LoadF32(base, slow::kClockFreal);
  const uint32_t scratch = ctx.r1.u32 - 0x400;  // under the game's stack
  for (int n = 0; n < 8; ++n) {
    slow::BotState& b = slow::g_bots[n];
    const uint32_t chr = ch::Bot(base, n);
    if (chr != b.chr) {  // another simulant (or none) in this slot: start afresh
      b = {};
      b.chr = chr;
    }
    const uint32_t prop = ch::PropOfChr(base, chr);
    if (!chr || !prop) continue;
    const uint32_t aibot = ch::AibotOf(base, chr);
    const bool alive = !ch::IsDown(base, chr);
    // The rewind's history (a death starts a new one).
    if (!alive) {
      b.history.count = 0;
    } else {
      const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
      b.history.Remember({at.x, at.y, at.z, slow::LoadF32(base, aibot + kAibotRotY), pl::LoadS16(base, prop + pl::kPropRooms)});
    }
    // Stolen time (as a shooter): the haste runs down while alive; death ends it.
    if (!alive) {
      b.haste60 = 0.0f;
      b.shield_due = false;
    } else if (b.haste60 > 0.0f) {
      b.haste60 = std::max(0.0f, b.haste60 - dt60);
    }
    if (b.shield_due && alive) {
      b.shield_due = false;
      PPCContext call = ctx;
      call.r1.u64 = scratch - 0x200;
      call.r3.u64 = chr;
      call.f1.f64 = std::min(slow::LoadF32(base, chr + slow::kChrShield) + slow::g_rules.shield, slow::kFullShield);
      sub_821169C0(call, base);  // chr_set_shield
    }
    slow::State& st = b.st;
    if (st.left60 <= 0.0f) continue;
    if (!alive) {  // death ends the poison; the slow waits for the next life
      st.poison_left60 = 0.0f;
      st.poison_due = 0;
      st.rewind_due = false;
      continue;
    }
    st.left60 -= dt60;
    slow::PoisonClockOn(st, dt60);
    // The blur, topped up to its level (fading out over the last 2 seconds).
    const float fade = std::min(1.0f, std::max(st.left60, 0.0f) / 120.0f);
    const int32_t want = int32_t(float(slow::TierBlur(slow::g_rules, st.tier)) * fade);
    if (pl::LoadS16(base, chr + kChrBlur) < want) pl::StoreS16(base, chr + kChrBlur, int16_t(want));
    if (st.age_due) {  // aged clip
      st.age_due = false;
      pl::StoreU32(base, aibot + ch::kAibotLoadedAmmo, 0);
      pl::StoreU32(base, aibot + ch::kAibotLoadedAmmo + 4, 0);
    }
    if (st.rewind_due) {  // rewind: back where it was
      st.rewind_due = false;
      slow::Place p;
      // (Into a room with a floor under it, or it would fall for ever: see PdSwapMoveBot.)
      const bool known = b.history.Ago(int(slow::g_rules.rewind * 60.0f), &p);
      const TestGround ground = known ? TestFindGround(ctx, base, {p.x, p.y, p.z}, p.room, 0) : TestGround{};
      if (ground.room > 0) {
        pl::StoreVec(base, scratch, {p.x, p.y, p.z});
        pl::StoreS16(base, scratch + 16, ground.room);
        pl::StoreS16(base, scratch + 18, -1);
        pl::StoreU32(base, chr + kChrHidden, pl::LoadU32(base, chr + kChrHidden) | kChrWarpOnScreen);
        PPCContext call = ctx;
        call.r1.u64 = scratch - 0x200;
        call.r3.u64 = chr;
        call.r4.u64 = scratch;
        call.r5.u64 = scratch + 16;
        call.f1.f64 = p.theta;
        call.r7.u64 = 1;
        sub_8211E9D8(call, base);  // chr_move_to_pos
        b.history.count = 0;
      }
    }
    // The poison's ticks.
    if (st.poison_due > 0) {
      pl::StoreVec(base, scratch + 32, {0.0f, 0.0f, 0.0f});
      pl::StoreU32(base, scratch + 48, uint32_t(slow::kWeaponSlow) << 24);  // gset {weapon, 0, 0, primary}
      for (; st.poison_due > 0; --st.poison_due) {
        PPCContext call = ctx;
        call.r1.u64 = scratch - 0x200;
        call.r3.u64 = chr;
        call.f1.f64 = slow::g_rules.poison_damage;
        call.r5.u64 = scratch + 32;
        call.r6.u64 = scratch + 48;
        call.r7.u64 = st.attacker_prop;
        slow::g_poisoning = true;
        sub_8212DD90(call, base);  // chr_damage_by_dizziness
        slow::g_poisoning = false;
      }
    }
  }
}

// Around bot_tick (sub_820C9150, called from the props tick sub_821FAC50 at 0x821FB0C4
// and 0x821FB27C, r31 = the simulant's prop; after it 0x821FB0C8 / 0x821FB280): a
// slowed or hasted simulant's whole tick (its AI, timers, movement and shots) runs on
// a scaled clock, as the local player's move and gun ticks do (pd_slow.h ScaleClock).
float PdDartBotClock(const uint8_t* base, uint32_t chr);
void PdSlowBotClock(uint8_t* base, uint32_t prop) {
  namespace slow = pd::slow;
  slow::g_bot_clock_scaled = -1;
  const uint32_t chr = ChrOfProp(base, prop);
  const int n = pd::chr::BotNumber(base, chr);
  if (n < 0 || n >= 8 || pd::chr::IsDown(base, chr)) return;  // not while dead (the respawn)
  slow::BotState& b = slow::g_bots[n];
  const float stun = PdDartBotClock(base, chr);  // stopped while stunned by a Charge Dart Rifle
  if (b.chr != chr || (b.st.left60 <= 0.0f && b.haste60 <= 0.0f && stun == 1.0f)) return;
  slow::ScaleClock(base, slow::ClockFactorOn(b.st, b.haste60, slow::g_rules.move) * stun, &b.clock);
  slow::g_bot_clock_scaled = n;
}
void PdSlowBotClockDone(uint8_t* base) {
  namespace slow = pd::slow;
  if (slow::g_bot_clock_scaled < 0) return;
  slow::RestoreClock(base, slow::g_bots[slow::g_bot_clock_scaled].clock);
  slow::g_bot_clock_scaled = -1;
}

// ---- Simulant behaviours (pd_sims.h) ----------------------------------------------------
//
// All host-only: the host runs the simulants' brains, the joined PCs show what it decides.
// PdSimsBotsTick (once a level frame, from the local player's tick) takes the slow
// decisions: retreat, retaliate, lose track. PdSimsMove (every simulant tick, just before
// bot_apply_movement) does the sidestep. PdSimsNoteHit records who hit a simulant.

REXCVAR_DEFINE_BOOL(pd_sims_retaliate, true, "PerfectDark",
                    "Simulants: a simulant shot by someone it is not fighting turns on them [host]");
REXCVAR_DEFINE_BOOL(pd_sims_sidestep, true, "PerfectDark",
                    "Simulants: sidestep while shooting at a good distance, instead of standing still [host]");
REXCVAR_DEFINE_INT32(pd_sims_sidestep_min_difficulty, 1, "PerfectDark",
                     "Simulants: the lowest difficulty that sidesteps (0 Meat, 1 Easy, 2 Normal, 3 Hard, 4 Perfect, "
                     "5 Dark) [host]");
REXCVAR_DEFINE_INT32(pd_sims_sidestep_speed, 70, "PerfectDark",
                     "Simulants: sidestep speed, % of the simulant's run speed [host]");
REXCVAR_DEFINE_BOOL(pd_sims_retreat, true, "PerfectDark",
                    "Simulants: a badly hurt simulant backs off for a few seconds, once per life [host]");
REXCVAR_DEFINE_INT32(pd_sims_retreat_health, 30, "PerfectDark",
                     "Simulants: the health left (%, shield not counted) that makes a simulant back off [host]");
REXCVAR_DEFINE_DOUBLE(pd_sims_retreat_seconds, 4.0, "PerfectDark", "Simulants: how long a retreat lasts (seconds) [host]");
REXCVAR_DEFINE_BOOL(pd_sims_lose_track, true, "PerfectDark",
                    "Simulants: a target out of sight is looked for where it was last seen, not found through "
                    "walls [host]");
REXCVAR_DEFINE_DOUBLE(pd_sims_search_seconds, 4.0, "PerfectDark",
                      "Simulants: how long a simulant searches the spot where it last saw its target (seconds) [host]");
REXCVAR_DEFINE_BOOL(pd_sims_weapons, true, "PerfectDark",
                    "Simulants: weapons are scored by the distance to the target (shotgun close, sniper far, no "
                    "rockets point-blank) [host]");
REXCVAR_DEFINE_BOOL(pd_sims_log, false, "PerfectDark", "Simulants: log each behaviour decision ([sims] lines)");

namespace {

void SimsReadRules() {
  pd::sims::Rules& r = pd::sims::g_rules;
  r.retaliate = REXCVAR_GET(pd_sims_retaliate);
  r.sidestep = REXCVAR_GET(pd_sims_sidestep);
  r.sidestep_min_difficulty = std::clamp(REXCVAR_GET(pd_sims_sidestep_min_difficulty), 0, 6);
  r.sidestep_speed = float(std::clamp(REXCVAR_GET(pd_sims_sidestep_speed), 10, 100)) / 100.0f;
  r.retreat = REXCVAR_GET(pd_sims_retreat);
  r.retreat_health = float(std::clamp(REXCVAR_GET(pd_sims_retreat_health), 1, 99)) / 100.0f;
  r.retreat_seconds = float(std::clamp(REXCVAR_GET(pd_sims_retreat_seconds), 0.5, 30.0));
  r.lose_track = REXCVAR_GET(pd_sims_lose_track);
  r.search_seconds = float(std::clamp(REXCVAR_GET(pd_sims_search_seconds), 0.0, 30.0));
  r.weapons = REXCVAR_GET(pd_sims_weapons);
  r.log = REXCVAR_GET(pd_sims_log);
}

// A behaviour for one simulant: its global pd_sims_* setting AND the simulant's own
// switch (Edit Simulant > Behaviours, pd_sim_profiles.h). `aibot` +4 is its config,
// which gives the slot the switches are kept by.
bool SimAllows(const uint8_t* base, uint32_t aibot, pd::sim_profiles::Behaviour b, bool global) {
  namespace sp = pd::sim_profiles;
  const int slot = sp::SlotOfConfig(pd::player::LoadU32(base, aibot + pd::sims::kAibotConfig));
  const bool own = sp::Allows(slot, b);
  return global && own;
}

// ---- Game functions the behaviours call --------------------------------------------
// Each call gets a copy of the hook's context, with its stack moved below `scratch`
// (the argument space under the game's stack), as Chronos's rewind does.

PPCContext SimsCall(PPCContext& ctx, uint32_t scratch) {
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  return call;
}

// chr_get_target_prop sub_8210C258: the prop the chr targets (0 when chr->target is -1).
uint32_t SimsTargetChr(PPCContext& ctx, uint8_t* base, uint32_t scratch, uint32_t chr) {
  if (pd::player::LoadS16(base, chr + pd::sims::kChrTarget) < 0) return 0;
  PPCContext call = SimsCall(ctx, scratch);
  call.r3.u64 = chr;
  sub_8210C258(call, base);
  const uint32_t target = ChrOfProp(base, call.r3.u32);
  return pd::chr::IsLiveChr(base, target) ? target : 0;
}

// chr_compare_teams sub_8211DB50(chr1, chr2, 2 = COMPARE_ENEMIES).
bool SimsEnemies(PPCContext& ctx, uint8_t* base, uint32_t scratch, uint32_t chr, uint32_t other) {
  PPCContext call = SimsCall(ctx, scratch);
  call.r3.u64 = chr;
  call.r4.u64 = other;
  call.r5.u64 = 2;
  sub_8211DB50(call, base);
  return call.r3.u32 != 0;
}

// chr_go_to_room_pos sub_82122AA8(chr, pos, rooms, 2 = GOPOSFLAG_RUN): run there along the
// waypoints (the game's GOTOPOS task does the same).
void SimsRunTo(PPCContext& ctx, uint8_t* base, uint32_t scratch, uint32_t chr, const pd::player::Vec& pos,
               const int16_t* rooms) {
  namespace pl = pd::player;
  pl::StoreVec(base, scratch, pos);
  for (int i = 0; i < 8; ++i) pl::StoreS16(base, scratch + 16 + uint32_t(i) * 2, i < 7 ? rooms[i] : int16_t(-1));
  PPCContext call = SimsCall(ctx, scratch);
  call.r3.u64 = chr;
  call.r4.u64 = scratch;
  call.r5.u64 = scratch + 16;
  call.r6.u64 = 2;
  sub_82122AA8(call, base);
}

// chr_run_from_pos sub_82126DB8(chr, 2 = GOPOSFLAG_RUN, f1 distance, r6 pos): as the
// game's "too close" distance mode (botcmd_tick_dist_mode) backs away.
void SimsRunFrom(PPCContext& ctx, uint8_t* base, uint32_t scratch, uint32_t chr, const pd::player::Vec& from) {
  pd::player::StoreVec(base, scratch, from);
  PPCContext call = SimsCall(ctx, scratch);
  call.r3.u64 = chr;
  call.r4.u64 = 2;
  call.f1.f64 = 10000.0;
  call.r6.u64 = scratch;
  sub_82126DB8(call, base);
}

// chr_stand sub_82120608.
void SimsStand(PPCContext& ctx, uint8_t* base, uint32_t scratch, uint32_t chr) {
  PPCContext call = SimsCall(ctx, scratch);
  call.r3.u64 = chr;
  sub_82120608(call, base);
}

// bot_set_target sub_820C3FD0(chr, -1): the simulant drops its target (it picks a new
// one in its next tick).
void SimsDropTarget(PPCContext& ctx, uint8_t* base, uint32_t scratch, uint32_t chr) {
  PPCContext call = SimsCall(ctx, scratch);
  call.r3.u64 = chr;
  call.r4.u64 = uint64_t(int64_t(-1));
  sub_820C3FD0(call, base);
}

// Can simulant `chr` (facing theta) take a step of `dist` units to side `dir`? Two
// checks:
//  - walls, objects and other chrs: chr_can_jump_in_direction sub_82122948(chr, side,
//    f1 distance), the test solo guards make before a sideways jump;
//  - a floor: the ground just past the simulant's edge that way (its radius + `dist`)
//    must not be more than a step below its own: no stepping off a ledge. The ground is
//    found with chr_find_entered_rooms_at_pos sub_82108488(0, pos, rooms) and
//    cd_find_ground_at_cyl_ct sub_820E7CE8(pos, f1 radius, r5 rooms). That gives the
//    highest floor anywhere in the cylinder, so the cylinder is kept thin (5 units):
//    one as wide as the simulant would still touch the upper floor past the edge.

bool SimsSideClear(PPCContext& ctx, uint8_t* base, uint32_t scratch, uint32_t chr, float theta, int dir, float dist) {
  namespace pl = pd::player;
  namespace sims = pd::sims;
  {
    PPCContext call = SimsCall(ctx, scratch);
    call.r3.u64 = chr;
    call.r4.u64 = dir > 0 ? 1 : 0;
    call.f1.f64 = dist;
    sub_82122948(call, base);
    if (call.r3.u32 == 0) return false;
  }
  const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
  const pl::Vec side = sims::SideVector(theta, dir);
  const float reach = pl::LoadF32(base, chr + sims::kChrRadius) + dist;
  const pl::Vec test = {at.x + side.x * reach, at.y, at.z + side.z * reach};
  pl::StoreVec(base, scratch, test);
  // The room search (sub_82108488 -> sub_820D6A20) walks out from the rooms already in
  // the list (in/out, -1 ends it), so it starts from the simulant's own rooms.
  const uint32_t prop = pd::chr::PropOfChr(base, chr);
  bool ended = false;
  for (int i = 0; i < 8; ++i) {
    const int16_t room = (ended || i == 7) ? int16_t(-1) : pl::LoadS16(base, prop + pl::kPropRooms + uint32_t(i) * 2);
    if (room < 0) ended = true;
    pl::StoreS16(base, scratch + 16 + uint32_t(i) * 2, room);
  }
  {
    PPCContext call = SimsCall(ctx, scratch);
    call.r3.u64 = 0;
    call.r4.u64 = scratch;
    call.r5.u64 = scratch + 16;
    sub_82108488(call, base);
  }
  if (pl::LoadS16(base, scratch + 16) < 0) return false;  // no room there: outside the map
  PPCContext call = SimsCall(ctx, scratch);
  call.r3.u64 = scratch;
  call.f1.f64 = 5.0;
  call.r5.u64 = scratch + 16;
  call.r6.u64 = 0;
  call.r7.u64 = 0;
  sub_820E7CE8(call, base);
  const float ground = float(call.f1.f64);
  return ground > -99999.0f && ground >= pl::LoadF32(base, chr + sims::kChrGround) - 40.0f;
}

}  // namespace

// A simulant was hit (host): `victim` by `attacker` (chrs). `via` says which hook saw it.
// chr_damage runs on the host for hits made there (the host's player, simulants); a
// joined player's hit arrives as a player-hit message (PdSimsNoteHitByNumber).
void PdSimsNoteHit(const uint8_t* base, uint32_t victim, uint32_t attacker, const char* via) {
  namespace sims = pd::sims;
  namespace ch = pd::chr;
  if (!ch::RunsSimulants(base) || victim == attacker) return;
  const int n = ch::BotNumber(base, victim);
  if (n < 0 || n >= 8) return;
  const int index = sims::ChrIndexOf(base, attacker);
  if (index < 0) return;
  sims::Sim& s = sims::StateOf(n, victim);
  if (s.attacker == index && s.since_hit60 < 120.0f) {
    ++s.hits_in_row;
  } else {
    s.hits_in_row = 1;
  }
  s.attacker = index;
  s.since_hit60 = 0.0f;
  if (sims::g_rules.log) REXLOG_INFO("[sims] sim {} hit by chr {} (x{}, via {})", n, index, s.hits_in_row, via);
}

// chr_damage's entry (r3 victim chr, r7 the attacker's prop).
void PdSimsNoteDamage(const uint8_t* base, uint32_t victim, uint32_t attacker_prop) {
  if (!pd::chr::Plausible(attacker_prop)) return;
  const uint32_t attacker = ChrOfProp(base, attacker_prop);
  if (pd::chr::IsLiveChr(base, attacker)) PdSimsNoteHit(base, victim, attacker, "damage");
}

// The player-hit function's entry (r3/r4 = the attacker's and the victim's multiplayer
// numbers; simulants are 8 and up).
void PdSimsNoteHitByNumber(const uint8_t* base, uint32_t attacker, uint32_t victim) {
  if (victim < 8 || victim >= 16 || attacker >= 16) return;
  const uint32_t v = pd::chr::ChrOfMpNumber(base, int(victim));
  const uint32_t a = pd::chr::ChrOfMpNumber(base, int(attacker));
  if (pd::chr::IsLiveChr(base, v) && pd::chr::IsLiveChr(base, a)) PdSimsNoteHit(base, v, a, "hit message");
}

// Once a level frame on the host: retreat, retaliate, lose track (in that order of
// priority: one decision per simulant per frame).
void PdSimsBotsTick(PPCContext& ctx, uint8_t* base) {
  namespace sims = pd::sims;
  namespace ch = pd::chr;
  namespace pl = pd::player;
  if (!ch::RunsSimulants(base)) return;
  static uint32_t ticked_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame == ticked_frame) return;
  ticked_frame = frame;
  SimsReadRules();
  const sims::Rules& rules = sims::g_rules;
  const float dt60 = pl::LoadF32(base, sims::kClockFreal);
  const uint32_t scratch = ctx.r1.u32 - 0x400;  // under the game's stack
  for (int n = 0; n < 8; ++n) {
    const uint32_t chr = ch::Bot(base, n);
    const uint32_t aibot = ch::AibotOf(base, chr);
    if (!aibot) continue;
    sims::Sim& s = sims::StateOf(n, chr);
    if (ch::IsDown(base, chr)) {  // a new life starts afresh
      s.retreat_used = false;
      s.retreat_left60 = 0.0f;
      s.track_phase = 0;
      s.seen = false;
      s.stepping = false;
      s.attacker = -1;
      s.since_hit60 = 1e9f;
      continue;
    }
    s.since_hit60 += dt60;
    if (s.retaliate_cooldown60 > 0.0f) s.retaliate_cooldown60 -= dt60;
    uint8_t& action = base[chr + sims::kChrMyAction];

    // Our "run away" task must not outlive the behaviour that set it.
    if (action == sims::kMaRunAway && s.retreat_left60 <= 0.0f && s.track_phase != 2) action = sims::kMaMainLoop;

    const uint32_t aprop = ch::PropOfChr(base, chr);
    const uint8_t type = sims::Personality(base, aibot);
    // This simulant's behaviours: the settings, and its own switches.
    namespace sp = pd::sim_profiles;
    const bool retreat_on = SimAllows(base, aibot, sp::kRetreat, rules.retreat);
    const bool retaliate_on = SimAllows(base, aibot, sp::kRetaliate, rules.retaliate);
    const bool lose_track_on = SimAllows(base, aibot, sp::kLoseTrack, rules.lose_track);

    // Retreat: running away, or starting to.
    if (s.retreat_left60 > 0.0f) {
      s.retreat_left60 -= dt60;
      if (s.retreat_left60 <= 0.0f) {
        if (action == sims::kMaRunAway) action = sims::kMaMainLoop;
        if (rules.log) REXLOG_INFO("[sims] sim {} retreat over", n);
        continue;
      }
      // chr_run_from_pos picks one far point and a route of pads to it, which can lead
      // back past the threat: the escape is picked again from where the threat is now.
      s.reflee_in60 -= dt60;
      const uint32_t threat = SimsTargetChr(ctx, base, scratch, chr);
      if (s.reflee_in60 <= 0.0f && threat && action == sims::kMaRunAway) {
        s.reflee_in60 = 45.0f;
        SimsRunFrom(ctx, base, scratch, chr, pl::LoadVec(base, ch::PropOfChr(base, threat) + pl::kPropPos));
      }
      continue;
    }
    const uint32_t target = SimsTargetChr(ctx, base, scratch, chr);
    // "In combat" = it has a target and sees it (an unarmed simulant fights from its
    // GETITEM task as well, so the task is not checked).
    if (retreat_on && !s.retreat_used && type != sims::kTypeKaze && target &&
        pl::LoadU32(base, aibot + sims::kAibotTargetInSight) != 0 && sims::HealthLeft(base, chr) < rules.retreat_health) {
      SimsRunFrom(ctx, base, scratch, chr, pl::LoadVec(base, ch::PropOfChr(base, target) + pl::kPropPos));
      action = sims::kMaRunAway;  // the game leaves this task alone: we end it
      s.retreat_used = true;
      s.retreat_left60 = rules.retreat_seconds * 60.0f;
      s.reflee_in60 = 45.0f;
      s.track_phase = 0;
      if (rules.log) REXLOG_INFO("[sims] sim {} retreats (health {:.2f})", n, sims::HealthLeft(base, chr));
      continue;
    }

    // Retaliate: hit (in the last second) by an enemy it is not fighting.
    if (retaliate_on && s.since_hit60 < 60.0f && s.retaliate_cooldown60 <= 0.0f && type != sims::kTypePeace) {
      const uint32_t attacker = sims::ChrAtIndex(base, s.attacker);
      const int32_t feud = int32_t(pl::LoadU32(base, aibot + sims::kAibotFeud));
      const bool attacking_it = action == sims::kMaAttack &&
                                pl::LoadS16(base, aibot + sims::kAibotAttacking) == int16_t(s.attacker);
      const bool feud_elsewhere = type == sims::kTypeFeud && feud >= 0 && feud != s.attacker;
      if (ch::IsLiveChr(base, attacker) && !ch::IsDown(base, attacker) && attacker != target && !attacking_it &&
          !feud_elsewhere && SimsEnemies(ctx, base, scratch, chr, attacker)) {
        const bool sees_target = target && pl::LoadU32(base, aibot + sims::kAibotTargetInSight) != 0;
        if (!sees_target || s.hits_in_row >= 2) {
          pl::StoreS16(base, aibot + sims::kAibotAttacking, int16_t(s.attacker));
          // Its target (what it aims and shoots at) becomes the attacker too: an unarmed
          // simulant soon goes back to fetching a weapon, but still faces its attacker.
          PPCContext call = SimsCall(ctx, scratch);
          call.r3.u64 = chr;
          call.r4.u64 = uint64_t(int64_t(sims::PropNumber(base, ch::PropOfChr(base, attacker))));
          sub_820C3FD0(call, base);  // bot_set_target
          action = sims::kMaAttack;
          base[aibot + sims::kAibotDistMode] = 0xFF;         // -1: the distance mode starts afresh
          pl::StoreU32(base, aibot + sims::kAibotAbortAttack, 300);  // give up after 5 s out of sight
          s.retaliate_cooldown60 = 180.0f;
          s.track_phase = 0;
          if (rules.log) REXLOG_INFO("[sims] sim {} retaliates against chr {}", n, s.attacker);
          continue;
        }
      }
    }

    // Lose track.
    if (!lose_track_on) {
      if (s.track_phase != 0 && (action == sims::kMaRunAway || action == sims::kMaGotoPos)) action = sims::kMaMainLoop;
      s.track_phase = 0;
      continue;
    }
    const bool in_sight = target && pl::LoadU32(base, aibot + sims::kAibotTargetInSight) != 0;
    // "In sight" is the game's, updated in the simulant's own tick (after this one), so
    // for a frame or so it can describe a target that has just teleported (a teleporter,
    // a test `tp`): a jump of over 200 units in a frame (running is under 10) is not "seen".
    // After such a jump "in sight" is ignored for 10 frames, until the game's own check
    // has caught up.
    const pl::Vec target_at = target ? pl::LoadVec(base, ch::PropOfChr(base, target) + pl::kPropPos) : pl::Vec{};
    const float jx = target_at.x - s.target_was.x, jy = target_at.y - s.target_was.y, jz = target_at.z - s.target_was.z;
    if (target && target == s.target_was_chr && jx * jx + jy * jy + jz * jz > 200.0f * 200.0f) s.blind60 = 10.0f;
    s.target_was = target_at;
    s.target_was_chr = target;
    if (s.blind60 > 0.0f) s.blind60 -= dt60;
    if (in_sight && s.blind60 <= 0.0f) {  // watching: remember where
      const uint32_t tprop = ch::PropOfChr(base, target);
      s.tracked = target;
      s.seen = true;
      s.seen_at = target_at;
      for (int i = 0; i < 8; ++i) {
        const int16_t room = i < 7 ? pl::LoadS16(base, tprop + pl::kPropRooms + uint32_t(i) * 2) : int16_t(-1);
        s.seen_rooms[i] = room;
        if (room < 0) {
          for (int j = i; j < 8; ++j) s.seen_rooms[j] = -1;
          break;
        }
      }
      s.unseen60 = 0.0f;
      if (s.track_phase != 0) {
        s.track_phase = 0;
        if (action == sims::kMaRunAway || action == sims::kMaGotoPos) action = sims::kMaMainLoop;  // fight again
        if (rules.log) REXLOG_INFO("[sims] sim {} found its target again", n);
      }
      continue;
    }
    const pl::Vec at = pl::LoadVec(base, aprop + pl::kPropPos);
    const float dx = at.x - s.seen_at.x, dz = at.z - s.seen_at.z;
    const float to_spot = std::sqrt(dx * dx + dz * dz);
    if (s.track_phase == 0) {
      if (!target || target != s.tracked || !s.seen) continue;
      s.unseen60 += dt60;
      const int8_t dist = int8_t(base[aibot + sims::kAibotDistMode]);
      if (s.unseen60 > 60.0f && action == sims::kMaAttack && (dist == sims::kDistAdvance || dist == sims::kDistGoto)) {
        pl::StoreVec(base, aibot + sims::kAibotGotoPos, s.seen_at);
        for (int i = 0; i < 8; ++i) pl::StoreS16(base, aibot + sims::kAibotGotoRooms + uint32_t(i) * 2, s.seen_rooms[i]);
        SimsRunTo(ctx, base, scratch, chr, s.seen_at, s.seen_rooms);
        action = sims::kMaGotoPos;
        s.track_phase = 1;
        s.going_left60 = 8.0f * 60.0f;
        s.retried = false;
        s.moved_check60 = 60.0f;
        s.moved_from = at;
        if (rules.log) REXLOG_INFO("[sims] sim {} lost its target: to the last seen spot {:.0f} {:.0f} {:.0f}", n, s.seen_at.x, s.seen_at.y, s.seen_at.z);
      }
    } else if (s.track_phase == 1) {
      // On its way. The game's go-to can stall short of the spot (no route found): if
      // it stops moving, or takes too long, it searches where it is instead.
      bool stalled = false;
      if (action == sims::kMaGotoPos) {
        s.going_left60 -= dt60;
        s.moved_check60 -= dt60;
        if (s.moved_check60 <= 0.0f) {
          const float mx = at.x - s.moved_from.x, mz = at.z - s.moved_from.z;
          stalled = mx * mx + mz * mz < 30.0f * 30.0f;
          s.moved_check60 = 60.0f;
          s.moved_from = at;
          if (stalled && !s.retried) {  // once: a fresh route from where it is now
            s.retried = true;
            stalled = false;
            SimsRunTo(ctx, base, scratch, chr, s.seen_at, s.seen_rooms);
            if (rules.log) REXLOG_INFO("[sims] sim {} stalled on its way: a new route", n);
          }
        }
        if (!stalled && s.going_left60 > 0.0f) continue;
      }
      if (stalled || s.going_left60 <= 0.0f || (action == sims::kMaMainLoop && to_spot < 200.0f)) {
        // There (the game ended the task near the spot), or as near as it gets.
        action = sims::kMaRunAway;
        SimsStand(ctx, base, scratch, chr);
        s.track_phase = 2;
        s.search_left60 = rules.search_seconds * 60.0f;
        if (rules.log) REXLOG_INFO("[sims] sim {} searches {} ({:.0f} from the spot)", n, stalled ? "where it stalled" : "the spot", to_spot);
      } else {
        s.track_phase = 0;  // something else took over
        s.seen = false;
      }
    } else if (s.track_phase == 2) {
      s.search_left60 -= dt60;
      // Look around: turn slowly (it faces where it moves when it has no target in sight).
      const float roty = pl::LoadF32(base, aibot + sims::kAibotRotY) + 0.03f * dt60;
      pl::StoreF32(base, aibot + sims::kAibotRotY, roty >= 6.2831853f ? roty - 6.2831853f : roty);
      if (s.search_left60 <= 0.0f) {
        s.track_phase = 0;
        s.seen = false;
        SimsDropTarget(ctx, base, scratch, chr);
        action = sims::kMaMainLoop;
        if (rules.log) REXLOG_INFO("[sims] sim {} gave up the search", n);
      }
    }
  }
}

// bot_tick just before bot_apply_movement (0x820C9A2C; `owner` = r30 != 0 on the owner
// path, r31 = the chr, r28 = the aibot). The owner path has just set the simulant's
// speeds (forwards 1 while it runs a path, sideways always 0); a simulant at a good
// distance from a target it sees, standing to shoot, is moved sideways instead:
// speedmultsideways = ±speed, with roty (the way it moves) set to theta (the way it
// faces) so the step is square to its aim. bot_update_lateral and the chr collision
// then move it as they move a running simulant; the joined PCs see it move.
bool PdPsgDragsBot(PPCContext& ctx, uint8_t* base, uint32_t chr, uint32_t aibot);
bool PdFenceStopsBot(PPCContext& ctx, uint8_t* base, uint32_t chr, uint32_t aibot);
void PdSimsMove(PPCContext& ctx, uint8_t* base, bool owner, uint32_t chr, uint32_t aibot) {
  namespace sims = pd::sims;
  namespace ch = pd::chr;
  namespace pl = pd::player;
  if (!owner || !ch::RunsSimulants(base) || ch::AibotOf(base, chr) != aibot) return;
  const int n = ch::BotNumber(base, chr);
  if (n < 0 || n >= 8) return;
  if (PdPsgDragsBot(ctx, base, chr, aibot)) return;    // a PSG's black hole has it
  if (PdFenceStopsBot(ctx, base, chr, aibot)) return;  // a fence has just shocked it back
  sims::Sim& s = sims::StateOf(n, chr);
  const sims::Rules& rules = sims::g_rules;
  // bot_tick runs twice a frame for a simulant (both calls from props_tick, seen in the
  // probe: same level frame, lvupdate60freal 1 each). Each call sets the speeds afresh,
  // so ours are written every time; the timers and the stuck check advance once a frame.
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  const bool new_frame = frame != s.move_frame;
  s.move_frame = frame;
  const float dt60 = new_frame ? pl::LoadF32(base, sims::kClockFreal) : 0.0f;
  const uint8_t action = base[chr + sims::kChrMyAction];
  const bool want =
      !ch::IsDown(base, chr) &&
      SimAllows(base, aibot, pd::sim_profiles::kSidestep, rules.sidestep) &&
      sims::Difficulty(base, aibot) >= rules.sidestep_min_difficulty &&
      (action == sims::kMaAttack || action == sims::kMaFollow || action == sims::kMaDefend) &&
      int8_t(base[aibot + sims::kAibotDistMode]) == sims::kDistOk &&
      int8_t(base[chr + sims::kChrActionType]) == sims::kActStand &&
      pl::LoadS16(base, chr + sims::kChrTarget) >= 0 &&
      pl::LoadU32(base, aibot + sims::kAibotTargetInSight) != 0;
  const pl::Vec at = pl::LoadVec(base, ch::PropOfChr(base, chr) + pl::kPropPos);
  if (!want) {
    s.stepping = false;
    s.stuck_frames = 0;
    return;
  }
  if (s.rest60 > 0.0f) {  // both sides were blocked a moment ago
    s.rest60 -= dt60;
    s.stepping = false;
    return;
  }
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  const int difficulty = sims::Difficulty(base, aibot);
  if (!s.stepping) {  // starting: a random side, checked at once
    s.dir = (sims::Random() & 1) ? 1 : -1;
    s.flip_in60 = sims::SidestepSpell(difficulty);
    s.check_in60 = 0.0f;
    s.stuck_frames = 0;
  } else if (new_frame) {
    const float dx = at.x - s.last_pos.x, dz = at.z - s.last_pos.z;
    s.stuck_frames = (dx * dx + dz * dz < 0.25f) ? s.stuck_frames + 1 : 0;  // under half a unit a frame
  }
  s.flip_in60 -= dt60;
  if (s.flip_in60 <= 0.0f) {
    s.dir = int8_t(-s.dir);
    s.flip_in60 = sims::SidestepSpell(difficulty);
    s.check_in60 = 0.0f;
  }
  if (s.stuck_frames >= 8) {  // against something: the other way
    s.dir = int8_t(-s.dir);
    s.stuck_frames = 0;
    s.check_in60 = 0.0f;
  }
  const float theta = pl::LoadF32(base, aibot + sims::kAibotLookAngle);
  s.check_in60 -= dt60;
  if (s.check_in60 <= 0.0f) {  // a wall or a drop that way? (every 1/15 s)
    s.check_in60 = 4.0f;
    if (!SimsSideClear(ctx, base, scratch, chr, theta, s.dir, 30.0f)) {
      if (SimsSideClear(ctx, base, scratch, chr, theta, -s.dir, 30.0f)) {
        s.dir = int8_t(-s.dir);
        s.flip_in60 = sims::SidestepSpell(difficulty);
      } else {
        s.stepping = false;
        s.rest60 = 30.0f;
        pl::StoreF32(base, aibot + sims::kAibotSpeedSideways, 0.0f);
        return;
      }
    }
  }
  pl::StoreF32(base, aibot + sims::kAibotRotY, theta);
  pl::StoreF32(base, aibot + sims::kAibotSpeedForwards, 0.0f);
  pl::StoreF32(base, aibot + sims::kAibotSpeedSideways, float(s.dir) * rules.sidestep_speed);
  s.stepping = true;
  if (new_frame) s.last_pos = at;
}

// ---- A simulant's full inventory ---------------------------------------------------------
//
// A simulant's inventory has 10 slots (botinv_init). The game's botinv_give_single_weapon
// says "given" even when no slot is free, and botinv_give_prop then writes the pickup pad
// into the item it can't find (NULL): the host crashes. The original game's 6 weapon
// slots never fill 10; our 16 can. With the guard the store is skipped: the simulant just
// doesn't keep that weapon. Called from botinv_give_prop (PdHookBotPickupNoSlot);
// returns true to skip the store.
bool PdBotPickupNoSlot(const uint8_t* base, uint32_t chr, uint32_t weapon, uint32_t item) {
  if (item != 0) return false;  // the weapon got a slot: as the game
  REXLOG_INFO("[sims] inventory full: simulant {} could not keep weapon 0x{:02X}",
              pd::chr::BotNumber(base, chr), weapon);
  return true;
}

// botinv_score_weapon sub_820CB318 as it stores its "use" score (`score` = *r24; r25 =
// the weapon, r26 = the chr; both of its exits, 0x820CBBA4 and 0x820CBBB8): the score is
// changed by the distance to the simulant's target (pd_sims.h RangeFactor). botinv_tick
// holds the weapon with the best "use" score, so the simulant switches when the fight's
// distance changes. Host only (the scores are only used there).
void PdSimsScoreWeapon(const uint8_t* base, uint32_t chr, uint32_t weapon, uint32_t* score) {
  namespace sims = pd::sims;
  namespace ch = pd::chr;
  namespace pl = pd::player;
  namespace sp = pd::sim_profiles;
  if (!ch::RunsSimulants(base)) return;
  const uint32_t aibot = ch::AibotOf(base, chr);
  if (!aibot) return;
  float factor = 1.0f;
  // Its favourite weapon (Edit Simulant > Behaviours): scored higher, at any distance.
  const int slot = sp::SlotOfConfig(pl::LoadU32(base, aibot + sims::kAibotConfig));
  const int favourite = sp::FavouriteOf(slot);
  if (favourite != 0 && uint32_t(favourite) == weapon) factor *= sp::kFavouriteFactor;
  // Weapons by range.
  const sims::Range range = sims::RangeOf(weapon);
  const int16_t target = pl::LoadS16(base, chr + sims::kChrTarget);
  if (range != sims::Range::kAny && target >= 0 &&
      SimAllows(base, aibot, sp::kWeaponsByRange, sims::g_rules.weapons)) {
    const uint32_t tprop = pl::LoadU32(base, sims::kGVarsProps) + uint32_t(target) * sims::kPropSize;
    const pl::Vec a = pl::LoadVec(base, ch::PropOfChr(base, chr) + pl::kPropPos);
    const pl::Vec b = pl::LoadVec(base, tprop + pl::kPropPos);
    const float distance =
        std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    factor *= sims::RangeFactor(range, distance);
  }
  if (factor == 1.0f) return;
  const int was = int32_t(*score);
  *score = uint32_t(std::max(0, int(float(was) * factor + 0.5f)));
}

// ---- Character customization: a simulant's tuning (pd_sim_profiles.h) -------------
// Aim and reaction come from the simulant's difficulty row in g_BotDifficulties
// (0x825C07B8, 32 bytes a row, the N64 struct botdifficulty): shootdelay60 (u8 +0),
// minzerospeed / maxzerospeed (f32 +4 / +8), zerotime60 (u16 +12). The game reads them
// in bot_update_zero_angle (sub_820C4290, the aim) and bot_tick_unpaused (sub_820C6268,
// the shot delay), both for one simulant at a time. So just before each call the row of
// that simulant's difficulty is scaled by its percentages, and just after it the row is
// put back (PdSimTune / PdSimUntune): every other simulant still reads the game's values.
// The aim call happens inside bot_tick_unpaused, so the two are kept apart: each saves
// and puts back only its own fields.
// Run speed: the result of bot_calculate_max_speed (sub_820C3A08) is scaled where it
// returns (PdSimRunSpeed). Host only: the host runs the simulants' brains.
namespace {
constexpr uint32_t kBotDifficulties = 0x825C07B8;
constexpr uint32_t kBotDifficultySize = 32;
struct SimTuneSave {
  bool active = false;
  uint32_t row = 0;
  uint8_t shoot_delay = 0;
  uint32_t min_zero = 0, max_zero = 0;  // the f32s' bits
  uint16_t zero_time = 0;
};
SimTuneSave g_sim_tune[2];  // [0] the shot delay, [1] the aim fields

// The simulant slot and difficulty row of a chr, or false for a player.
bool SimTuneRow(const uint8_t* base, uint32_t chr, int* slot, uint32_t* row) {
  namespace ch = pd::chr;
  namespace pl = pd::player;
  const uint32_t aibot = ch::AibotOf(base, chr);
  if (!aibot) return false;
  const uint32_t config = pl::LoadU32(base, aibot + pd::sims::kAibotConfig);
  *slot = pd::sim_profiles::SlotOfConfig(config);
  if (*slot < 0) return false;
  const uint8_t difficulty = base[config + pd::sims::kConfigDifficulty];
  if (difficulty > 5) return false;
  *row = kBotDifficulties + uint32_t(difficulty) * kBotDifficultySize;
  return true;
}
}  // namespace

// `aim`: before bot_update_zero_angle (the aim fields); else before bot_tick_unpaused
// (the shot delay).
void PdSimTune(uint8_t* base, uint32_t chr, bool aim) {
  namespace sp = pd::sim_profiles;
  namespace pl = pd::player;
  SimTuneSave& save = g_sim_tune[aim ? 1 : 0];
  save.active = false;
  int slot = -1;
  uint32_t row = 0;
  if (!pd::chr::RunsSimulants(base) || !SimTuneRow(base, chr, &slot, &row)) return;
  const int pct = sp::TuningOf(slot, aim ? sp::kAim : sp::kReaction);
  if (pct == 100) return;
  const float f = float(pct) / 100.0f;
  save.row = row;
  save.shoot_delay = base[row];
  save.min_zero = pl::LoadU32(base, row + 4);
  save.max_zero = pl::LoadU32(base, row + 8);
  save.zero_time = uint16_t(base[row + 12] << 8 | base[row + 13]);
  if (aim) {
    pl::StoreF32(base, row + 4, pl::LoadF32(base, row + 4) * f);
    pl::StoreF32(base, row + 8, pl::LoadF32(base, row + 8) * f);
    const uint32_t zt = std::min<uint32_t>(uint32_t(float(save.zero_time) * f + 0.5f), 0xFFFF);
    base[row + 12] = uint8_t(zt >> 8);
    base[row + 13] = uint8_t(zt);
  } else {
    base[row] = uint8_t(std::min<uint32_t>(uint32_t(float(save.shoot_delay) * f + 0.5f), 255));
  }
  save.active = true;
}

void PdSimUntune(uint8_t* base, bool aim) {
  namespace pl = pd::player;
  SimTuneSave& save = g_sim_tune[aim ? 1 : 0];
  if (!save.active) return;
  save.active = false;
  if (aim) {
    pl::StoreU32(base, save.row + 4, save.min_zero);
    pl::StoreU32(base, save.row + 8, save.max_zero);
    base[save.row + 12] = uint8_t(save.zero_time >> 8);
    base[save.row + 13] = uint8_t(save.zero_time);
  } else {
    base[save.row] = save.shoot_delay;
  }
}

// bot_calculate_max_speed's result (f1) for `chr`, scaled by its Run Speed.
double PdSimRunSpeed(const uint8_t* base, uint32_t chr, double speed) {
  namespace sp = pd::sim_profiles;
  int slot = -1;
  uint32_t row = 0;
  if (!pd::chr::RunsSimulants(base) || !SimTuneRow(base, chr, &slot, &row)) return speed;
  const int pct = sp::TuningOf(slot, sp::kSpeed);
  if (pct == 100) return speed;
  return speed * double(pct) / 100.0;
}

// Traits (pd_sim_profiles.h): the personality (+111 of the config at `config`) one of
// the simulant code's "type == N" checks sees. `group` is the trait group the check
// belongs to (the toml lists each site with its group); -1 is the one check that
// tests Turtle and Shield together (bot_tick_unpaused's shield). A config that is not
// a simulant's passes its personality through.
uint8_t PdTraitSite(const uint8_t* base, uint32_t config, int group) {
  namespace sp = pd::sim_profiles;
  const uint8_t type = base[config + 111];
  const int slot = sp::SlotOfConfig(config);
  if (slot < 0) return type;
  uint8_t seen;
  if (group >= 0) {
    seen = sp::TraitType(slot, group, type);
  } else if (sp::TraitType(slot, sp::kSpeedTrait, type) == sp::kTypeTurtle) {
    seen = sp::kTypeTurtle;
  } else {
    seen = sp::TraitType(slot, sp::kWeaponsTrait, type) == sp::kTypeShield ? sp::kTypeShield : sp::kTypeGeneral;
  }
  return seen;
}

// Around the gun tick (bgun_tick_gameplay2, called at 0x820FC798; 0x820FC79C after it):
// the local player's gun runs slower (fire rate, charge, reload).
void PdSlowGunClock(uint8_t* base) {
  namespace slow = pd::slow;
  slow::g_gun_clock_scaled = false;
  if (!slow::Active() && slow::g_haste60 <= 0.0f) return;
  const uint32_t player = GuestU32(base, pd::player::kPlayers);
  if (!player || GuestU32(base, kGVarsCurrentPlayer) != player) return;
  if (GuestU32(base, player + kPlayerIsDead) != 0) return;  // not while dead (as the move clock)
  slow::ScaleClock(base, slow::ClockFactor(slow::g_rules.fire), &slow::g_gun_clock);
  slow::g_gun_clock_scaled = true;
}
void PdSlowGunClockDone(uint8_t* base) {
  namespace slow = pd::slow;
  if (!slow::g_gun_clock_scaled) return;
  slow::RestoreClock(base, slow::g_gun_clock);
  slow::g_gun_clock_scaled = false;
}

// ---- The Chameleon (pd_chameleon.h) ---------------------------------------------------
// Its look, this PC's own:
REXCVAR_DEFINE_STRING(pd_cham_beam_colour, "teal", "PerfectDark",
                      "Stalker: the colour of its shots' tracers (a name or #RRGGBB)");
REXCVAR_DEFINE_INT32(pd_cham_beam_width, 150, "PerfectDark", "Stalker: its tracers' width, % of the Laser's");
REXCVAR_DEFINE_STRING(pd_cham_xray_colours, "scanner", "PerfectDark",
                      "Stalker: its X-ray view's colours (scanner or farsight)");
REXCVAR_DEFINE_INT32(pd_cham_mutual_alpha, 150, "PerfectDark",
                     "Stalker: how visible another holder is while you hold one (0-255)");
// How it plays (the host's in a match):
REXCVAR_DEFINE_DOUBLE(pd_cham_damage, 1.1, "PerfectDark", "Stalker: a shot's damage (full health is about 8)");
REXCVAR_DEFINE_INT32(pd_cham_reveal_ms, 2000, "PerfectDark", "Stalker: how long firing shows you, ms");
REXCVAR_DEFINE_INT32(pd_cham_xray_distance, 3000, "PerfectDark", "Stalker: X-ray range, units");
REXCVAR_DEFINE_DOUBLE(pd_cham_sonar_seconds, 4.0, "PerfectDark", "Stalker: how long a Sonar Pulse lasts, s");
REXCVAR_DEFINE_INT32(pd_cham_sonar_rounds, 0, "PerfectDark", "Stalker: the rounds a Sonar Pulse takes (0 = the whole clip)");
REXCVAR_DEFINE_DOUBLE(pd_cham_sonar_cooldown, 8.0, "PerfectDark", "Stalker: seconds between Sonar Pulses");
REXCVAR_DEFINE_BOOL(pd_cham_stillness, true, "PerfectDark", "Stalker: a holder standing still is invisible");
REXCVAR_DEFINE_BOOL(pd_cham_mutual, true, "PerfectDark", "Stalker: holders see each other despite the cloak");
REXCVAR_DEFINE_INT32(pd_cham_power, 100, "PerfectDark", "Stalker: its shots' damage, % of pd_cham_damage");
REXCVAR_DEFINE_INT32(pd_cham_fire_rate, 100, "PerfectDark",
                     "Stalker: how soon it fires again, % (100 = 2 shots a second; 200 = twice as often)");
REXCVAR_DEFINE_INT32(pd_cham_clip, 8, "PerfectDark", "Stalker: its clip, rounds");

namespace {
bool cham_hosting = false;
pd::cham::Rules cham_sent;
uint32_t cham_poll_frames = 0;

pd::cham::Rules PdChamOwnRules() {
  pd::cham::Rules r;
  r.damage = float(std::clamp(REXCVAR_GET(pd_cham_damage), 0.0, 100.0));
  r.reveal_ms = std::clamp(REXCVAR_GET(pd_cham_reveal_ms), 0, 20000);
  r.xray_range = std::clamp(REXCVAR_GET(pd_cham_xray_distance), 200, 20000);
  r.sonar_seconds = float(std::clamp(REXCVAR_GET(pd_cham_sonar_seconds), 0.0, 60.0));
  r.sonar_cost = std::clamp(REXCVAR_GET(pd_cham_sonar_rounds), 0, 8);
  r.sonar_cooldown = float(std::clamp(REXCVAR_GET(pd_cham_sonar_cooldown), 0.0, 600.0));
  r.stillness = REXCVAR_GET(pd_cham_stillness);
  r.mutual = REXCVAR_GET(pd_cham_mutual);
  r.power = std::clamp(REXCVAR_GET(pd_cham_power), 0, 1000);
  r.fire_rate = std::clamp(REXCVAR_GET(pd_cham_fire_rate), 10, 1000);
  r.clip = std::clamp(REXCVAR_GET(pd_cham_clip), 1, 255);
  return r;
}

void PdChamLogRules(const char* who, const pd::cham::Rules& r) {
  REXLOG_INFO("[cham] {}: damage {:.2f}, reveal {} ms, X-ray range {}, sonar {:.1f} s for {} every {:.1f} s, "
              "stillness {}, mutual sight {}, power {}%, fire rate {}%, clip {}", who, r.damage, r.reveal_ms, r.xray_range, r.sonar_seconds,
              r.sonar_cost > 0 ? std::to_string(r.sonar_cost) + " rounds" : std::string("the whole clip"),
              r.sonar_cooldown, r.stillness ? "on" : "off", r.mutual ? "on" : "off", r.power,
              r.fire_rate, r.clip);
}

// The rules in use: this PC's settings, or online the host's ("CHAM" blob), as Chronos's.
void PdChamRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace cham = pd::cham;
  const cham::Rules own = PdChamOwnRules();
  if (netplay::IsHostingSession()) {
    if (!cham_hosting || own != cham_sent) {
      const std::vector<uint8_t> blob = cham::EncodeBlob(own);
      netplay::SetHostBlob(cham::kBlobKey, blob.data(), blob.size());
      PdChamLogRules("hosting: rules sent to the joined PCs", own);
      cham_hosting = true;
      cham_sent = own;
    }
    cham::g_rules = own;
    return;
  }
  cham_hosting = false;
  if (!netplay::IsJoinedSession()) {
    cham::g_rules = own;
    return;
  }
  if (++cham_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  cham::Rules host;  // the defaults until the host's are heard
  const bool heard = netplay::LatestHostBlob(cham::kBlobKey, &blob) && cham::DecodeBlob(blob.data, &host);
  if (host != cham::g_rules) PdChamLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  cham::g_rules = host;
}

}  // namespace

// Once a frame (game thread): the rules, this PC's look settings, the shot's damage, how
// each player moves (Stillness), the Sonar Pulse's clocks and markers, the HUD's numbers.
void PdChamFrame(uint8_t* base) {
  namespace cham = pd::cham;
  namespace pl = pd::player;
  PdChamRulesFrame();
  const uint32_t beam = pd::custom::ParseTint(REXCVAR_GET(pd_cham_beam_colour));
  if (beam != pd::custom::kNoTint) cham::g_beam_colour = beam;
  cham::g_beam_width = std::clamp(REXCVAR_GET(pd_cham_beam_width), 10, 1000);
  cham::g_farsight_colours = REXCVAR_GET(pd_cham_xray_colours) == "farsight";
  cham::g_mutual_alpha = std::clamp(REXCVAR_GET(pd_cham_mutual_alpha), 0, 255);
  if (cham::g_primary) pl::StoreF32(base, cham::g_primary + cham::kFuncDamage, cham::g_rules.damage);
  const uint32_t me = pl::Player(base, 0);
  if (pl::LoadU32(base, cham::kGVarsMpRunning) == 0 || !me) {
    cham::g_sonar_left60 = cham::g_sonar_cooldown60 = 0.0f;
    for (cham::Motion& m : cham::g_motion) m = {};
    cham::BuildMarkers(base);
    cham::g_hud_sonar = 0.0f;
    cham::g_hud_cooldown = 0.0f;
    cham::g_hud_holding = false;
    std::fill(std::begin(cham::g_bot_cloak), std::end(cham::g_bot_cloak), false);
    return;
  }
  cham::TickBotCloaks(base);  // simulants holding a Chameleon are cloaked
  const float dt60 = pl::LoadF32(base, cham::kClockFreal);
  cham::TickMotion(base, dt60);
  // The pulse ends with the holder's death, or when the gun is put away.
  if (pl::LoadU32(base, me + cham::kPlayerIsDead) != 0 || !cham::Holds(base, me)) cham::g_sonar_left60 = 0.0f;
  cham::g_sonar_left60 = std::max(0.0f, cham::g_sonar_left60 - dt60);
  cham::g_sonar_cooldown60 = std::max(0.0f, cham::g_sonar_cooldown60 - dt60);
  cham::BuildMarkers(base);
  cham::g_hud_sonar = cham::g_sonar_left60 / 60.0f;
  cham::g_hud_cooldown = cham::g_sonar_cooldown60 / 60.0f;
  cham::g_hud_holding = cham::Holds(base, me) && pl::LoadU32(base, me + cham::kPlayerIsDead) == 0;
}

// ---- The Swap Mine (pd_swap.h) ------------------------------------------------------

REXCVAR_DEFINE_INT32(pd_swap_max_mines, 3, "PerfectDark",
                     "Swap Mine: mines one player can have placed; one more blows up the oldest (1-8) [host]");
REXCVAR_DEFINE_INT32(pd_swap_mine_uses, 1, "PerfectDark", "Swap Mine: teleports a mine takes before it is gone (1-9) [host]");
REXCVAR_DEFINE_DOUBLE(pd_swap_charge, 0.5, "PerfectDark",
                      "Swap Mine: seconds from pressing Teleport to the teleport (killed meanwhile: nothing) [host]");
REXCVAR_DEFINE_INT32(pd_swap_radius, 200, "PerfectDark",
                     "Swap Mine: a player this close to the landing spot (units, 100 = 1 m) swaps places [host]");
REXCVAR_DEFINE_INT32(pd_swap_shield, 50, "PerfectDark", "Swap Mine: the shield you get for a swap, % of a full one [host]");
REXCVAR_DEFINE_STRING(pd_swap_blast, "small", "PerfectDark",
                      "Swap Mine: the explosion where you were: small, medium, large or a type 1-25 [host]");
REXCVAR_DEFINE_DOUBLE(pd_swap_blast_delay, 0.5, "PerfectDark",
                      "Swap Mine: seconds from the teleport to the explosion where you were [host]");
REXCVAR_DEFINE_INT32(pd_swap_blur, 1200, "PerfectDark", "Swap Mine: the swapped player's blur (0-5000) [host]");
REXCVAR_DEFINE_BOOL(pd_swap_disarm, true, "PerfectDark", "Swap Mine: the swapped player drops their gun [host]");
REXCVAR_DEFINE_BOOL(pd_swap_turnaround, true, "PerfectDark",
                    "Swap Mine: the swapped player is turned around (with a frame of static) [host]");
REXCVAR_DEFINE_DOUBLE(pd_swap_credit_window, 5.0, "PerfectDark",
                      "Swap Mine: you get the swapped player's death within this many seconds (0 = off) [host]");
REXCVAR_DEFINE_INT32(pd_swap_pickup_mines, 3, "PerfectDark", "Swap Mine: mines from picking the weapon up [host]");
REXCVAR_DEFINE_BOOL(pd_swap_bot_teleport, true, "PerfectDark",
                    "Swap Mine: simulants holding it teleport to their mines when an enemy is near one [host]");
REXCVAR_DEFINE_BOOL(pd_swap_airborne, true, "PerfectDark",
                    "Swap Mine: a teleport keeps the mine's height, so you can land in mid-air and fall "
                    "(false = onto the floor under it) [host]");
REXCVAR_DEFINE_BOOL(pd_swap_shootable, true, "PerfectDark", "Swap Mine: other players' shots destroy a mine [host]");

namespace {

pd::swap::Rules PdSwapOwnRules() {
  pd::swap::Rules r;
  r.max_mines = std::clamp(REXCVAR_GET(pd_swap_max_mines), 1, 8);
  r.mine_uses = std::clamp(REXCVAR_GET(pd_swap_mine_uses), 1, 9);
  r.charge = float(std::clamp(REXCVAR_GET(pd_swap_charge), 0.0, 10.0));
  r.radius = std::clamp(REXCVAR_GET(pd_swap_radius), 0, 2000);
  r.shield = std::clamp(REXCVAR_GET(pd_swap_shield), 0, 100);
  r.blast = pd::crossbow::ParseExplosion(REXCVAR_GET(pd_swap_blast));
  r.blast_delay = float(std::clamp(REXCVAR_GET(pd_swap_blast_delay), 0.0, 10.0));
  r.blur = std::clamp(REXCVAR_GET(pd_swap_blur), 0, 5000);
  r.disarm = REXCVAR_GET(pd_swap_disarm);
  r.turnaround = REXCVAR_GET(pd_swap_turnaround);
  r.credit_window = float(std::clamp(REXCVAR_GET(pd_swap_credit_window), 0.0, 60.0));
  r.pickup_mines = std::clamp(REXCVAR_GET(pd_swap_pickup_mines), 1, 10);
  r.bot_teleport = REXCVAR_GET(pd_swap_bot_teleport);
  r.airborne = REXCVAR_GET(pd_swap_airborne);
  r.shootable = REXCVAR_GET(pd_swap_shootable);
  return r;
}

void PdSwapLogRules(const char* who, const pd::swap::Rules& r) {
  REXLOG_INFO("[swap] {}: max mines {}, uses {}, charge {:.1f} s, radius {}, shield {}%, blast {} after {:.1f} s, "
              "blur {}, disarm {}, turnaround {}, credit {:.1f} s, pickup {} mines, simulants teleport {}, airborne {}, "
              "shootable {}",
              who, r.max_mines, r.mine_uses, r.charge, r.radius, r.shield, r.blast, r.blast_delay, r.blur, r.disarm,
              r.turnaround, r.credit_window, r.pickup_mines, r.bot_teleport, r.airborne, r.shootable);
}

// The rules in use: this PC's own offline or when hosting (sent to the joined PCs as the
// "SWAP" host blob); on a joined PC the host's (the defaults until they are heard). As
// the other custom weapons' (PdChamRulesFrame).
bool swap_hosting = false;
pd::swap::Rules swap_sent;
uint32_t swap_poll_frames = 0;
void PdSwapRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace swap = pd::swap;
  const swap::Rules own = PdSwapOwnRules();
  if (netplay::IsHostingSession()) {
    if (!swap_hosting || own != swap_sent) {
      const std::vector<uint8_t> blob = swap::EncodeBlob(own);
      netplay::SetHostBlob(swap::kBlobKey, blob.data(), blob.size());
      PdSwapLogRules("hosting: rules sent to the joined PCs", own);
      swap_hosting = true;
      swap_sent = own;
    }
    swap::g_rules = own;
    return;
  }
  swap_hosting = false;
  if (!netplay::IsJoinedSession()) {
    swap::g_rules = own;
    return;
  }
  if (++swap_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  swap::Rules host;  // the defaults until the host's are heard
  const bool heard = netplay::LatestHostBlob(swap::kBlobKey, &blob) && swap::DecodeBlob(blob.data, &host);
  if (host != swap::g_rules) PdSwapLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  swap::g_rules = host;
}

// A player's name for the HUD and the logs ("player N" if it has none).
std::string PdSwapName(const uint8_t* base, int n) {
  if (n >= 8) return "simulant " + std::to_string(n - 8);
  const std::string name = pd::crossbow::PlayerName(base, n);
  return name.empty() ? "player " + std::to_string(n) : name;
}

// The prop of player or simulant `n` (0 = none).
uint32_t PdSwapPropOf(const uint8_t* base, int n) {
  if (n < 0) return 0;
  if (n < 8) {
    const uint32_t player = pd::player::Player(base, n);
    return player ? pd::player::PropOf(base, player) : 0;
  }
  return pd::chr::PropOfChr(base, pd::chr::ChrOfMpNumber(base, n));
}

}  // namespace

std::string PdGeminiName(const uint8_t* base, int n);           // a fighter's name in messages,
int PdGeminiNumber(const uint8_t* base, const std::string& name);  // and back ("Gemini")

// Mine `m` is gone here: if this PC runs its thrower, the others are told (pd_swap.h, "Mines that are gone").
void PdSwapMineGone(const uint8_t* base, const pd::swap::Mine& m) {
  REXLOG_INFO("[swap] mine {:08X} of {} is gone (id {:08X})", m.obj, PdSwapName(base, m.owner), uint32_t(m.sync_id));
  const bool ours = m.owner == 0 || (m.owner >= 8 && pd::chr::RunsSimulants(base));
  if (ours && m.sync_id != -1) pd::swap::g_gone_out.push_back({PdGeminiName(base, m.owner), m.sync_id});
}

// Once a frame: the messages about mines that are gone, out and in.
void PdSwapGoneTick(PPCContext& ctx, uint8_t* base) {
  namespace swap = pd::swap;
  for (const swap::Gone& g : swap::g_gone_out) {
    const std::vector<uint8_t> data = swap::EncodeGone(g);
    pd::netmsg::Send(ctx, base, swap::kChannel, data.data(), data.size());
  }
  swap::g_gone_out.clear();
  const float dt60 = pd::player::LoadF32(base, swap::kClockFreal);
  for (swap::Gone& g : swap::g_gone_in) {
    g.age60 += dt60;
    if (g.age60 < swap::kGoneWait60) continue;
    const int owner = PdGeminiNumber(base, g.owner);
    for (const swap::Mine& m : swap::g_mines) {
      if (m.owner != owner || m.sync_id != g.sync_id || !swap::MineLive(base, m)) continue;
      REXLOG_INFO("[swap] mine {:08X} of {}: gone on its thrower's PC, deleted here too", m.obj, PdSwapName(base, m.owner));
      swap::DeleteMineCopy(base, m);
    }
  }
  std::erase_if(swap::g_gone_in, [](const swap::Gone& g) { return g.age60 > swap::kGoneRemember60; });
}

// Once a frame (game thread): the rules, who holds it, the mines still there, the HUD.
void PdSwapFrame(uint8_t* base) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  PdSwapRulesFrame();
  const uint32_t me = pl::Player(base, 0);
  if (GuestU32(base, kGVarsMpRunning) == 0 || !me) {
    if (!swap::g_mines.empty() || !swap::g_teleports.empty() || !swap::g_swapped.empty()) swap::Reset();
    swap::g_hud_charge = 0.0f;
    return;
  }
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  const float dt60 = pl::LoadF32(base, swap::kClockFreal);
  // The left hand is the detonator, but the game loads a mine into it too (the remote mine's
  // doesn't; the check that keeps it out wasn't found). That mine is never thrown: with 1 mine
  // left the right hand stayed empty and only the detonator showed. Emptying the left hand
  // every frame made it reload over and over (the detonator's animation looping), so it keeps
  // its mine, and only once the right hand and the reserve are both empty does that mine go
  // into the right hand's clip, the last one to throw.
  if (base[me + swap::kPlayerWeapon] == swap::kWeapon) {
    const uint32_t right_clip = me + pd::custom::kPlayerHands + swap::kHandLoadedAmmo;
    const uint32_t left_clip = me + pd::custom::kHandLeft + swap::kHandLoadedAmmo;
    const uint32_t reserve = me + swap::kPlayerAmmoHeld + swap::kAmmoType * 4;
    const int32_t in_left = int32_t(pl::LoadU32(base, left_clip));
    if (in_left > 0 && pl::LoadU32(base, right_clip) == 0 && pl::LoadU32(base, reserve) == 0) {
      pl::StoreU32(base, right_clip, uint32_t(in_left));
      pl::StoreU32(base, left_clip, 0);
    }
  }
  for (int n = 0; n < 8; ++n) {
    if (swap::Holds(base, n)) swap::g_held_frame[n] = frame + 1;
    if (swap::BotHolds(base, 8 + n)) swap::g_bot_held_frame[n] = frame + 1;
  }
  // Mines that are gone (exploded, deleted by an explosion message, or lost with the player
  // they were stuck to) leave the list.
  for (size_t i = 0; i < swap::g_mines.size();) {
    swap::Mine& m = swap::g_mines[i];
    if (swap::MineLive(base, m)) {
      m.sync_id = swap::MineSyncId(base, m);
      ++i;
      continue;
    }
    PdSwapMineGone(base, m);
    swap::g_mines.erase(swap::g_mines.begin() + long(i));
  }
  // The swap credit's window runs down.
  if (swap::g_credit_left60 > 0.0f) {
    swap::g_credit_left60 = std::max(0.0f, swap::g_credit_left60 - dt60);
    if (swap::g_credit_left60 <= 0.0f) swap::g_credit_to = -1;
  }
  swap::g_hud_swapped_left60 = std::max(0.0f, swap::g_hud_swapped_left60 - dt60);
  swap::g_hud_swapped = swap::g_hud_swapped_left60 / 60.0f;
  swap::g_hud_blocked_left60 = std::max(0.0f, swap::g_hud_blocked_left60 - dt60);
  swap::g_hud_blocked = swap::g_hud_blocked_left60 / 60.0f;
  // The HUD: this PC's player's charge, and its mines while it holds the Swap Mine.
  float charge = 0.0f;
  for (const swap::Teleport& t : swap::g_teleports) {
    if (t.who == 0 && !t.fired) charge = std::max(t.left60 / 60.0f, 0.01f);
  }
  swap::g_hud_charge = charge;
  std::vector<swap::MineMark> marks;
  if (swap::Holds(base, 0) && swap::PlayerAlive(base, 0)) {
    bool first = true;
    for (const swap::Mine& m : swap::g_mines) {
      if (m.owner != 0 || !swap::MineLive(base, m)) continue;
      pd::cham::Marker mark;
      if (!pd::cham::MarkerAt(base, pl::LoadVec(base, m.prop + pl::kPropPos), &mark)) continue;
      swap::MineMark mm;
      mm.x = mark.x;
      mm.y = mark.y;
      mm.metres = mark.metres;
      mm.behind = mark.behind;
      mm.next = first;
      mm.uses = m.uses_left;
      first = false;
      marks.push_back(mm);
    }
  }
  std::lock_guard<std::mutex> lock(swap::g_hud_mutex);
  swap::g_hud_marks.swap(marks);
}

// The thrown-projectile maker (sub_821709E8, every PC: a local throw, the replay of another
// PC's throw, a simulant's throw) made object `obj` (0 = none): a Swap Mine joins the list.
// The owner is the object's owner bits: this PC's numbering.
void PdSwapMineMade(uint8_t* base, uint32_t obj) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  if (!obj || base[obj + swap::kObjType] != swap::kObjTypeWeapon || base[obj + swap::kObjWeaponNum] != swap::kWeapon) {
    return;
  }
  const uint32_t prop = pl::LoadU32(base, obj + swap::kObjProp);
  if (!prop) return;
  swap::Mine m;
  m.obj = obj;
  m.prop = prop;
  // The owner bits are the thrower's chr index (mp_chr_to_chrindex): simulants come after
  // the players there, so they are turned into our numbering (simulants 8 and up).
  m.owner = pd::chr::MpNumberOfChrIndex(base, int(pl::LoadU32(base, obj + swap::kObjHidden) >> 28));
  if (m.owner < 0) return;
  m.frame = pl::LoadU32(base, pl::kLevelFrames);
  // This PC's own player's mine comes only from its own throw, which calls the maker at once
  // (g_local_throw_frame = that frame + 1).
  const uint32_t local_throw = swap::g_local_throw_frame;
  swap::g_local_throw_frame = 0;
  if (m.owner == 0 && (local_throw == 0 || m.frame >= local_throw)) return;
  m.uses_left = swap::g_rules.mine_uses;
  m.thrown_y = pl::LoadVec(base, prop + pl::kPropPos).y;
  // A thrown weapon object can be picked up by walking over it (obj_test_for_pickup): test
  // swap-mines saw mines vanish next to players. A placed Swap Mine stays where it is.
  pl::StoreU32(base, obj + swap::kObjFlags, pl::LoadU32(base, obj + swap::kObjFlags) | swap::kObjFlagUncollectable);
  // A new mine at an old mine's object (the old one was freed): replace it.
  for (size_t i = 0; i < swap::g_mines.size(); ++i) {
    if (swap::g_mines[i].obj == obj) {
      PdSwapMineGone(base, swap::g_mines[i]);
      swap::g_mines.erase(swap::g_mines.begin() + long(i));
      break;
    }
  }
  swap::g_mines.push_back(m);
  REXLOG_INFO("[swap] mine {:08X} (prop {:08X}) thrown by {}; {} placed", obj, prop, PdSwapName(base, m.owner),
              swap::CountMines(base, m.owner));
}

// chr_damage is sending a player hit (PdSlowHitSend, on the shooter's PC): the Swap Mine's
// marked hit (PdSwapSendMarker) goes as "disarm + blur code 0". True if it was one.
namespace {
bool swap_marking = false;  // PdSwapSendMarker is in its chr_damage call
}
bool PdSwapHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4) {
  namespace swap = pd::swap;
  if (!swap_marking || base[gset] != swap::kWeapon) return false;
  *disarm = 1;
  *blur_code = 0;
  REXLOG_INFO("[swap] marked hit sent: {} swaps {}", PdSwapName(base, int(r3)), PdSwapName(base, int(r4)));
  return true;
}

// Queues the swap of `who` (this PC's player, or a simulant on the host) by `by`: it goes
// to where `by` is now (before `by`'s own teleport, which waits kPartnerLeadFrames).
// `why` is for the log. A second swap of the same one at the same time is ignored.
void PdSwapQueueSwapped(uint8_t* base, int who, int by, const char* why) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  for (const swap::Swapped& q : swap::g_swapped) {
    if (q.who == who) return;
  }
  const uint32_t by_prop = PdSwapPropOf(base, by);
  if (!by_prop) return;
  swap::Swapped s;
  s.who = who;
  s.by = by;
  s.frames = swap::kSwappedMoveFrames;
  s.to = pl::LoadVec(base, by_prop + pl::kPropPos);
  s.to_room = pl::LoadS16(base, by_prop + swap::kPropRooms);
  swap::g_swapped.push_back(s);
  REXLOG_INFO("[swap] {}: {} is swapped by {}, to ({:.0f}, {:.0f}, {:.0f}) room {}", why, PdSwapName(base, s.who),
              PdSwapName(base, s.by), s.to.x, s.to.y, s.to.z, s.to_room);
}

// The start of the player-hit function (PdSlowHitEntry; every PC replays a hit there, the
// shooter's own PC included): the marked hit ("disarm + blur code 0" from a Swap Mine
// holder; an Unarmed disarm punch sends the same, but a Swap Mine holder cannot punch) means
// the victim is swapped. Its disarm flag is cleared so the game disarms nobody (the swap
// disarms in its own time). On the victim's PC its player is moved; on the host a simulant
// victim. True if it was the marked hit.
bool PdSwapHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (*disarm == 0 || base[sp + 87] != 0 || !swap::HeldRecently(base, int(r3), frame)) return false;
  *disarm = 0;
  const bool mine = r4 == 0;
  const bool bot = r4 >= 8 && r4 < 16 && pd::chr::RunsSimulants(base);
  if (!mine && !bot) return true;
  PdSwapQueueSwapped(base, int(r4), int(r3), "marked hit");
  return true;
}

// sub_8220D220 (the Detonate press, on every PC for every player) is about to set player
// `player`'s mine bit. For a Swap Mine holder: no mine bit (returns true: clear it), and
// this PC's own player's press starts a teleport to its oldest mine.
bool PdSwapPress(uint8_t* base, uint32_t player) {
  namespace swap = pd::swap;
  if (!swap::Holds(base, int(player))) return false;
  if (player != 0) return true;  // another PC's player: its own PC does it
  for (const swap::Teleport& t : swap::g_teleports) {
    if (t.who == 0) return true;  // one at a time
  }
  const swap::Mine* m = swap::OldestMine(base, 0);
  if (!m) {
    REXLOG_INFO("[swap] press: no mine placed");
    return true;
  }
  swap::Teleport t;
  t.who = 0;
  t.mine = m->obj;
  t.left60 = swap::g_rules.charge * 60.0f;
  swap::g_teleports.push_back(t);
  REXLOG_INFO("[swap] press: charging, to mine {:08X} ({} use(s) left)", m->obj, m->uses_left);
  return true;
}

// player_die_by_shooter (0x820FD200, r3 = the shooter; the dying player is
// g_Vars.currentplayer): within the swap credit's window after a swap, this PC's player's
// death goes to whoever swapped it.
uint32_t PdSwapCredit(uint8_t* base, uint32_t shooter) {
  namespace swap = pd::swap;
  const uint32_t me = pd::player::Player(base, 0);
  if (!me || GuestU32(base, kGVarsCurrentPlayer) != me) return shooter;
  // The game's shooter is a chr index (simulants come after the players): turned into our
  // numbering and back.
  const int was = pd::chr::MpNumberOfChrIndex(base, int(shooter));
  // (The game may ask every frame while the player falls: noted once a death.)
  if (!std::exchange(pd::recorder::g_death_noted, true)) pd::recorder::g_recorder.Write("killed", "\"by\":\"" + PdRecorderName(base, was) + "\"");
  if (swap::g_credit_to < 0 || swap::g_credit_left60 <= 0.0f || was == swap::g_credit_to) return shooter;
  const int index = pd::chr::ChrIndexOfMpNumber(base, swap::g_credit_to);
  REXLOG_INFO("[swap] swap credit: the death goes to {} (was {})", PdSwapName(base, swap::g_credit_to),
              was >= 0 ? PdSwapName(base, was) : "nobody");
  swap::g_credit_to = -1;
  swap::g_credit_left60 = 0.0f;
  return index >= 0 ? uint32_t(index) : shooter;
}

namespace {

// Where player or simulant `n` is (its prop: a player's is at eye height), its first room
// and its facing (degrees, as a player's theta).
bool PdSwapPlaceOf(const uint8_t* base, int n, pd::player::Vec* pos, int16_t* room, float* theta) {
  namespace pl = pd::player;
  uint32_t prop = 0;
  if (n < 8) {
    const uint32_t player = pl::Player(base, n);
    prop = player ? pl::PropOf(base, player) : 0;
    if (prop) *theta = pl::LoadF32(base, player + pl::kTheta);
  } else {
    const uint32_t chr = pd::chr::ChrOfMpNumber(base, n);
    const uint32_t aibot = pd::chr::AibotOf(base, chr);
    prop = pd::chr::PropOfChr(base, chr);
    if (prop && aibot) *theta = pl::LoadF32(base, aibot + kAibotRotY) * 180.0f / 3.14159265f;
  }
  if (!prop) return false;
  *pos = pl::LoadVec(base, prop + pl::kPropPos);
  *room = pl::LoadS16(base, prop + pl::kPropRooms);
  return true;
}

// The host moves a simulant to `pos` (in `room`), facing `theta` degrees, with the game's
// chr_move_to_pos (as Chronos's rewind of a simulant: PdSlowBotsTick).
// It looks for the floor only in the rooms it is given, and with none there the simulant falls out
// of the level for ever (a mine on a wall can be in another room than the floor beside it). So the
// room passed is one that has a floor under `pos`; with none at all, the simulant stays put (false).
bool PdSwapMoveBot(PPCContext& ctx, uint8_t* base, uint32_t chr, const pd::player::Vec& pos, int16_t room, float theta) {
  namespace pl = pd::player;
  const TestGround ground = TestFindGround(ctx, base, pos, room, 0);
  if (ground.room <= 0) return false;
  if (ground.room != room) REXLOG_INFO("[swap] no floor in room {}: room {} has it, at {:.0f}", room, ground.room, ground.ground);
  room = ground.room;
  pd::swap::MovedBot was;  // PdSwapFallenTick watches it
  was.chr = chr;
  const uint32_t prop = pd::chr::PropOfChr(base, chr);
  if (prop) was.from = pl::LoadVec(base, prop + pl::kPropPos), was.from_room = pl::LoadS16(base, prop + pl::kPropRooms);
  was.theta = theta;
  const uint32_t scratch = ctx.r1.u32 - 0x400;  // below the game's stack
  pl::StoreVec(base, scratch, pos);
  pl::StoreS16(base, scratch + 16, room);
  pl::StoreS16(base, scratch + 18, -1);
  pl::StoreU32(base, chr + kChrHidden, pl::LoadU32(base, chr + kChrHidden) | kChrWarpOnScreen);
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  call.r3.u64 = chr;
  call.r4.u64 = scratch;
  call.r5.u64 = scratch + 16;
  call.f1.f64 = double(theta) * 3.14159265 / 180.0;
  call.r7.u64 = 1;  // force
  sub_8211E9D8(call, base);  // chr_move_to_pos
  if (call.r3.u32 != 0 && prop && was.from.y > pd::swap::kFarUnder) pd::swap::g_moved_bots.push_back(was);
  return call.r3.u32 != 0;
}

// The host, each frame: a simulant that dropped out of the level as it was moved goes back
// (pd_swap.h, "A simulant moved out of the level").
void PdSwapFallenTick(PPCContext& ctx, uint8_t* base) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  std::vector<swap::MovedBot> watched;
  watched.swap(swap::g_moved_bots);
  for (swap::MovedBot& m : watched) {
    const uint32_t prop = pd::chr::PropOfChr(base, m.chr);
    // (A dead one is parked down there until it respawns: that is as it should be.)
    if (!prop || pd::chr::IsDown(base, m.chr) || --m.frames_left <= 0) continue;
    const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
    if (at.y > swap::kFarUnder) {
      swap::g_moved_bots.push_back(m);
      continue;
    }
    const bool back = PdSwapMoveBot(ctx, base, m.chr, m.from, m.from_room, m.theta);
    REXLOG_INFO("[swap] a moved simulant fell out of the level at ({:.0f}, {:.0f}): back to ({:.0f}, {:.0f}, {:.0f}): {}",
                at.x, at.z, m.from.x, m.from.y, m.from.z, back ? "done" : "FAILED");
  }
}

// The chr of player or simulant `n` (0 = none).
uint32_t PdSwapChrOf(const uint8_t* base, int n) {
  const uint32_t prop = PdSwapPropOf(base, n);
  return prop ? GuestU32(base, prop + 4) : 0;  // prop+4 = its chr
}

// Tells the swap partner's PC (and the host, for a simulant): a tiny hit on the partner
// through chr_damage_by_laser (sub_8212DDE0: r3 chr, f1 damage, r5 direction, r6 gset, r7 the
// attacker's prop), which reaches the victim's PC (research T3), marked by PdSwapHitSend.
void PdSwapSendMarker(PPCContext& ctx, uint8_t* base, int who, int partner) {
  namespace pl = pd::player;
  const uint32_t chr = PdSwapChrOf(base, partner);
  if (!chr) return;
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  pl::StoreVec(base, scratch, {0.0f, 0.0f, 0.0f});                           // no knockback
  pl::StoreU32(base, scratch + 16, (uint32_t(pd::swap::kWeapon) << 24) | 1);  // gset {weapon, 0, 0, secondary}
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  call.r3.u64 = chr;
  call.f1.f64 = 0.001;
  call.r5.u64 = scratch;
  call.r6.u64 = scratch + 16;
  call.r7.u64 = PdSwapPropOf(base, who);
  swap_marking = true;
  sub_8212DDE0(call, base);  // chr_damage_by_laser
  swap_marking = false;
}

// The player (or simulant) `who` gets `percent` % of a full shield (8), up to a full one:
// chr_set_shield (sub_821169C0: r3 chr, f1 amount), as Chronos's stolen time.
void PdSwapAddShield(PPCContext& ctx, uint8_t* base, int who, int32_t percent) {
  const uint32_t chr = PdSwapChrOf(base, who);
  if (!chr || percent <= 0) return;
  const float now = pd::slow::LoadF32(base, chr + pd::slow::kChrShield);
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x600;
  call.r3.u64 = chr;
  call.f1.f64 = std::min(now + pd::slow::kFullShield * float(percent) / 100.0f, pd::slow::kFullShield);
  sub_821169C0(call, base);  // chr_set_shield
  REXLOG_INFO("[swap] shield of {}: {:.2f} -> {:.2f}", PdSwapName(base, who), now,
              pd::slow::LoadF32(base, chr + pd::slow::kChrShield));
}

// An explosion at `b.at` (explosion_create_complex sub_8214A048: r3 source prop 0, r4 pos,
// r5 rooms, r6 type, r7 the owner for the credit, r8 0, r9 the source's sync id for the other
// PCs (-1 = none), r10 0 = made here, so it is sent on). False if no explosion slot was free.
bool PdSwapExplode(PPCContext& ctx, uint8_t* base, const pd::swap::Blast& b) {
  namespace pl = pd::player;
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  pl::StoreVec(base, scratch, b.at);
  for (int i = 0; i < 8; ++i) pl::StoreS16(base, scratch + 16 + uint32_t(i) * 2, b.rooms[i]);
  pl::StoreS16(base, scratch + 32, -1);
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  call.r3.u64 = 0;
  call.r4.u64 = scratch;
  call.r5.u64 = scratch + 16;
  call.r6.u64 = pd::swap::g_rules.blast;
  call.r7.u64 = uint64_t(int64_t(pd::chr::ChrIndexOfMpNumber(base, b.owner)));  // the game counts simulants after the players
  call.r8.u64 = 0;
  call.r9.u64 = uint64_t(int64_t(b.source_id));
  call.r10.u64 = 0;
  sub_8214A048(call, base);  // explosion_create_complex
  return call.r3.u32 != 0;
}

// ---- The Swap Mine's safeguard: room for a player (pd_swap.h Landing, Guard) -----------
// A teleport must not leave its player inside a wall, a door or an object. Before the move,
// PdSwapFindSpot checks the landing spot and, if it is blocked, looks around it for the
// nearest spot with room for a standing player; with none, the teleport is refused. After
// the move, PdSwapGuardTick watches the player for 2 s. The checks are line tests, the
// game's own (cd_test_los_oobok_findclosest_autoflags sub_820E4E88, as the Shredder finds
// walls), with the room lookups of its helpers (RicoScratch, RicoRoomsAt).
constexpr uint32_t kSwapCdWalls = 0x20 | 0x02;         // CDTYPE_BG | CDTYPE_DOORS
constexpr uint32_t kSwapCdSolid = 0x20 | 0x02 | 0x01;  // and CDTYPE_OBJS (crates, glass, machines)
constexpr float kSwapSpotReach = 32.0f;   // a landing spot: nothing this close (a player's radius is 30)
constexpr float kSwapInsideReach = 24.0f; // the guard: something this close is inside the player

// True if nothing of `flags` is on the straight line from `from` to `to`.
bool PdSwapLineClear(PPCContext& ctx, uint8_t* base, pd::player::Vec from, pd::player::Vec to, uint32_t flags) {
  const RicoScratch s(ctx);
  const uint32_t rooms = RicoSafeRooms(base, s, RicoRoomsAt(ctx, base, s, {from.x, from.y, from.z}));
  if (pd::player::LoadS16(base, rooms) < 0) return false;  // in no room at all
  RicoStoreVec(base, s.from, {from.x, from.y, from.z});
  RicoStoreVec(base, s.to, {to.x, to.y, to.z});
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = s.from;
  call.r4.u64 = rooms;
  call.r5.u64 = s.to;
  call.r6.u64 = flags;
  sub_820E4E88(call, base);  // cd_test_los_oobok_findclosest_autoflags: 0 = it hit something
  return call.r3.s32 != 0;
}

// Room for a standing player with its feet at `feet`: nothing within `reach` of its middle,
// in 8 directions at the chest and at the head, and nothing on its middle line from the
// knees to just over the head.
bool PdSwapSpaceClear(PPCContext& ctx, uint8_t* base, pd::player::Vec feet, float reach) {
  namespace swap = pd::swap;
  for (const float h : {swap::kChestHeight, swap::kHeadRoom - 25.0f}) {
    const pd::player::Vec c{feet.x, feet.y + h, feet.z};
    for (int k = 0; k < 8; ++k) {
      const float a = float(k) * 0.78539816f;  // 45 degrees
      const pd::player::Vec to{c.x + std::cos(a) * reach, c.y, c.z + std::sin(a) * reach};
      if (!PdSwapLineClear(ctx, base, c, to, kSwapCdSolid)) return false;
    }
  }
  const pd::player::Vec chest{feet.x, feet.y + swap::kChestHeight, feet.z};
  return PdSwapLineClear(ctx, base, chest, {feet.x, feet.y + 25.0f, feet.z}, kSwapCdSolid) &&
         PdSwapLineClear(ctx, base, chest, {feet.x, feet.y + swap::kHeadRoom, feet.z}, kSwapCdSolid);
}

// The nearest spot to `want` (feet) with room for a player (PdSwapSpaceClear at `reach`) that
// can be reached from `anchor` in a straight line (no wall or door between): `want` itself,
// else rings of 8 at 30, 60, 90 and 120 units, each level and 40 units up and down. No floor
// is needed (a mid-air spot is fine). False if there is none.
bool PdSwapFindSpot(PPCContext& ctx, uint8_t* base, pd::player::Vec want, pd::player::Vec anchor, float reach,
                    pd::player::Vec* out) {
  namespace swap = pd::swap;
  const auto fits = [&](pd::player::Vec f) {
    return PdSwapSpaceClear(ctx, base, f, reach) &&
           PdSwapLineClear(ctx, base, anchor, {f.x, f.y + swap::kChestHeight, f.z}, kSwapCdWalls);
  };
  if (fits(want)) {
    *out = want;
    return true;
  }
  for (const float r : {30.0f, 60.0f, 90.0f, 120.0f}) {
    for (const float dy : {0.0f, 40.0f, -40.0f}) {
      for (int k = 0; k < 8; ++k) {
        const float a = float(k) * 0.78539816f;
        const pd::player::Vec f{want.x + std::cos(a) * r, want.y + dy, want.z + std::sin(a) * r};
        if (fits(f)) {
          *out = f;
          return true;
        }
      }
    }
  }
  return false;
}

// Where a teleport to mine `m` lands (pd_swap.h LandingSpot), with the feet lifted onto the
// floor when LandingSpot's guess is under it, then the safeguard's search (PdSwapFindSpot):
//   - a mine stuck in a player or simulant: that one's prop is at its eyes (a player) or
//     somewhere in its middle (a simulant), so the feet go to the floor under it;
//   - a wall or ceiling mine low over a floor: LandingSpot puts the eyes at the mine's
//     height (a wall) or the head just under it (a ceiling); when the floor under that spot
//     is higher than those feet (a mine near the floor, a low ceiling), the player stands on
//     the floor instead (before, the feet went under the floor and every spot around was
//     "blocked": the hands-on's BLOCKED wall mines);
//   - with no floor near it, the mid-air spot stays (pd_swap_airborne: the player falls).
// False if there is no room for a player near it.
bool PdSwapLandingFor(PPCContext& ctx, uint8_t* base, const pd::swap::Mine& m, pd::swap::Landing* landing,
                      pd::player::Vec* to) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  *landing = swap::LandingSpot(base, m);
  swap::Landing& l = *landing;
  if (l.on_player) {
    const TestGround g = TestFindGround(ctx, base, l.feet, l.room, 0);
    l.feet.y = g.room > 0 ? g.ground : l.feet.y - swap::kEyeLevel;
    l.anchor = {l.feet.x, l.feet.y + swap::kChestHeight, l.feet.z};
  } else {
    // The floor under the spot, searched from the mine's own height (a floor over the mine's
    // height is a floor above the player, not under it).
    const TestGround g = TestFindGround(ctx, base, {l.feet.x, l.anchor.y, l.feet.z}, l.room, 0);
    if (g.room > 0 && g.ground > l.feet.y) l.feet.y = g.ground;
  }
  return PdSwapFindSpot(ctx, base, l.feet, l.anchor, kSwapSpotReach, to);
}

// The guard after this PC's player landed (pd_swap.h Guard): inside something for a few
// frames, or pushing the stick for 1 s without moving (not while falling), and it is moved to
// the nearest spot with room; with none, back to where the teleport started, the explosion
// due there moved to where it was stuck (so it doesn't land on the player, and a used-up
// mine still goes away with it on every PC).
void PdSwapGuardTick(PPCContext& ctx, uint8_t* base, uint32_t me) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  swap::Guard& g = swap::g_guard;
  if (!g.active) return;
  const uint32_t prop = PdSwapPropOf(base, 0);
  if (!prop || !swap::Alive(base, 0) || --g.frames_left <= 0) {
    g.active = false;
    return;
  }
  // The feet: vv_manground (it goes down with the player while it falls; the prop's height is
  // not the eyes: about 76 over the feet when standing).
  const pl::Vec eye = pl::LoadVec(base, prop + pl::kPropPos);
  const pl::Vec feet{eye.x, pl::LoadF32(base, me + pl::kManGround), eye.z};
  g.inside_frames = PdSwapSpaceClear(ctx, base, feet, kSwapInsideReach) ? 0 : g.inside_frames + 1;
  const float forwards = pl::LoadF32(base, me + 376), sideways = pl::LoadF32(base, me + 368);  // speedforwards/sideways
  const float fall = pl::LoadF32(base, me + 128);                                              // bdeltapos.y
  const bool pushing = (std::fabs(forwards) > 0.1f || std::fabs(sideways) > 0.1f) && std::fabs(fall) < 0.5f;
  const float dx = feet.x - g.still_at.x, dy = feet.y - g.still_at.y, dz = feet.z - g.still_at.z;
  if (!pushing || dx * dx + dy * dy + dz * dz > swap::kGuardStuckMove * swap::kGuardStuckMove) {
    g.pushing_frames = 0;
    g.still_at = feet;
  } else {
    ++g.pushing_frames;
  }
  if (g.inside_frames < 3 && g.pushing_frames < swap::kGuardStuckFrames) return;
  g.active = false;
  const float theta = pl::LoadF32(base, me + pl::kTheta);
  const int16_t room = pl::LoadS16(base, prop + swap::kPropRooms);
  pl::Vec spot;
  if (PdSwapFindSpot(ctx, base, feet, g.anchor, kSwapSpotReach, &spot) &&
      (std::fabs(spot.x - feet.x) + std::fabs(spot.y - feet.y) + std::fabs(spot.z - feet.z)) > 1.0f) {
    const bool moved = TestTeleport(ctx, base, me, {spot.x, spot.y + swap::kChestHeight, spot.z}, theta, room, &spot.y);
    REXLOG_INFO("[swap] guard: {} at ({:.0f}, {:.0f}, {:.0f}), moved to ({:.0f}, {:.0f}, {:.0f}): {}",
                g.inside_frames >= 3 ? "inside something" : "stuck", feet.x, feet.y, feet.z, spot.x, spot.y, spot.z,
                moved ? "done" : "FAILED");
    if (moved) return;
  }
  for (swap::Blast& b : swap::g_blasts) {  // the explosion due where it started goes where it was stuck
    if (b.owner == 0 && std::fabs(b.at.x - g.origin.x) < 2.0f && std::fabs(b.at.z - g.origin.z) < 2.0f) {
      b.at = eye;
      for (int r = 0; r < 7; ++r) {
        b.rooms[r] = pl::LoadS16(base, prop + swap::kPropRooms + uint32_t(r) * 2);
        if (b.rooms[r] < 0) break;
      }
    }
  }
  const bool back = TestTeleport(ctx, base, me, {g.origin.x, g.origin.y + swap::kChestHeight, g.origin.z}, theta,
                                 g.origin_room, &g.origin.y);
  REXLOG_INFO("[swap] guard: {} at ({:.0f}, {:.0f}, {:.0f}), no room near: back to ({:.0f}, {:.0f}, {:.0f}): {}",
              g.inside_frames >= 3 ? "inside something" : "stuck", feet.x, feet.y, feet.z, g.origin.x, g.origin.y,
              g.origin.z, back ? "done" : "FAILED");
}

// Throwing one mine too many: the oldest of `owner`'s blows up where it is (prop_explode, as
// the Detonator's bolts: its sync id goes with the explosion, so every copy is deleted).
void PdSwapTrimMines(PPCContext& ctx, uint8_t* base, int owner) {
  namespace swap = pd::swap;
  if (swap::CountMines(base, owner) <= swap::g_rules.max_mines) return;
  swap::Mine* m = swap::OldestMine(base, owner);
  if (!m) return;
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x600;
  call.r3.u64 = m->prop;
  call.r4.u64 = swap::g_rules.blast;
  sub_82205A18(call, base);  // prop_explode: false if no explosion slot is free (tried next frame)
  if (!call.r3.u32) return;
  REXLOG_INFO("[swap] one mine too many: {}'s oldest ({:08X}) blew up", PdSwapName(base, owner), m->obj);
  swap::DeleteMineCopy(base, *m);
}

}  // namespace

// The Swap Mine's game-side work, from this PC's player's own tick (PdTestPlayerTick:
// g_Vars.currentplayer is this PC's player, so the game's functions act on it):
//   - one mine too many: the oldest blows up (this PC's player's; on the host, simulants');
//   - teleports: the charge, the landing spot, the partner, the marked hit, the move;
//   - the explosions where the teleported players were;
//   - this PC's player (or on the host a simulant) swapped by someone: disarm, blur, move.
REXCVAR_DEFINE_STRING(pd_giveup_key, "K", "PerfectDark",
                      "Held for 1.5 s in a match, this key kills your own player (a way out of a spot you are "
                      "stuck in): one letter or digit; empty turns it off");
void PdSwapBotsTick(PPCContext& ctx, uint8_t* base);
void PdSwapShotMinesTick(PPCContext& ctx, uint8_t* base);

// The give-up key (pd_swap.h): held for kGiveUpSeconds, this PC's player dies as from a fall
// (player_die_by_shooter sub_820FD1F0 with the player itself as the shooter, forced), once
// per hold. `alive` is false while it is dead (holding on doesn't kill the respawn).
void PdSwapGiveUpTick(PPCContext& ctx, uint8_t* base, float dt60, bool alive) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  if (!swap::g_giveup_down.load() || !alive) {
    if (!swap::g_giveup_down.load()) swap::g_giveup_fired = false;
    swap::g_giveup_held60 = 0.0f;
    swap::g_hud_giveup = 0.0f;
    return;
  }
  if (swap::g_giveup_fired) return;
  swap::g_giveup_held60 += dt60;
  const float left = swap::kGiveUpSeconds - swap::g_giveup_held60 / 60.0f;
  swap::g_hud_giveup = std::max(left, 0.01f);
  if (left > 0.0f) return;
  swap::g_giveup_fired = true;
  swap::g_hud_giveup = 0.0f;
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x600;
  call.r3.u64 = GuestU32(base, pl::kGVars + 1196);  // g_Vars.currentplayernum: itself
  call.r4.u64 = 1;                                  // force
  REXLOG_INFO("[swap] give-up key: player {} gives up", call.r3.u32);
  sub_820FD1F0(call, base);  // player_die_by_shooter
}

void PdSwapPlayerTick(PPCContext& ctx, uint8_t* base) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  const uint32_t me = pl::Player(base, 0);
  if (!me || GuestU32(base, kGVarsMpRunning) == 0) return;
  const float dt60 = pl::LoadF32(base, swap::kClockFreal);
  const bool host = pd::chr::RunsSimulants(base);
  PdSwapGiveUpTick(ctx, base, dt60, swap::Alive(base, 0));

  // One mine too many (this PC's player's, and on the host the simulants').
  PdSwapTrimMines(ctx, base, 0);
  if (host) {
    for (int n = 8; n < 16; ++n) PdSwapTrimMines(ctx, base, n);
    PdSwapFallenTick(ctx, base);
    PdSwapBotsTick(ctx, base);
  }

  // Teleports.
  for (size_t i = 0; i < swap::g_teleports.size();) {
    swap::Teleport& t = swap::g_teleports[i];
    if (!swap::Alive(base, t.who)) {
      REXLOG_INFO("[swap] teleport of {} fizzled: dead", PdSwapName(base, t.who));
      swap::g_teleports.erase(swap::g_teleports.begin() + long(i));
      continue;
    }
    if (!t.fired) {
      t.left60 -= dt60;
      if (t.left60 > 0.0f) {
        ++i;
        continue;
      }
      // The charge is over: where it lands, and who is there.
      swap::Mine* m = swap::FindMine(t.mine);
      if (!m || !swap::MineLive(base, *m)) {
        REXLOG_INFO("[swap] teleport of {}: the mine is gone", PdSwapName(base, t.who));
        swap::g_teleports.erase(swap::g_teleports.begin() + long(i));
        continue;
      }
      // Where it lands: the mine's spot, or the nearest one near it with room for a player
      // (the safeguard); with none, the teleport is refused and the mine keeps its use.
      swap::Landing landing;
      const bool room_there = PdSwapLandingFor(ctx, base, *m, &landing, &t.to);
      t.to_room = landing.room;
      t.to_air = swap::g_rules.airborne && !landing.on_player;
      t.anchor = landing.anchor;
      if (!room_there) {
        // No room near it: the mine blows up (as one mine too many), so the next teleport
        // goes to the next mine.
        REXLOG_INFO("[swap] teleport of {}: BLOCKED, no room near the mine: it blows up", PdSwapName(base, t.who));
        if (t.who == 0) swap::g_hud_blocked_left60 = 90.0f;
        swap::g_blocked_mines.push_back(m->obj);
        swap::g_teleports.erase(swap::g_teleports.begin() + long(i));
        continue;
      }
      // The partner: whoever the mine is stuck to, else the closest one near the landing spot
      // (from its chest: a player's prop is at its eyes).
      const uint32_t parent = pl::LoadU32(base, m->prop + swap::kPropParent);
      float best = 1e30f;
      for (int n = 0; n < 16; ++n) {
        if (n == t.who || !swap::Alive(base, n)) continue;
        const uint32_t prop = PdSwapPropOf(base, n);
        if (!prop) continue;
        if (prop == parent) {
          t.partner = n;
          break;
        }
        const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
        const float dx = p.x - t.to.x, dz = p.z - t.to.z, dy = p.y - (t.to.y + swap::kChestHeight);
        const float d2 = dx * dx + dz * dz;
        const float r = float(swap::g_rules.radius);
        if (d2 <= r * r && std::fabs(dy) <= std::max(r, 150.0f) && d2 < best) {
          best = d2;
          t.partner = n;
        }
      }
      if (t.partner >= 0) {
        // A partner this PC moves itself (its own player, or a simulant on the host) is
        // queued here: a hit this PC deals to it never comes back through the hit entry.
        // Any other partner's PC is told by the marked hit.
        const bool local = t.partner == 0 || (t.partner >= 8 && pd::chr::RunsSimulants(base));
        if (local) {
          PdSwapQueueSwapped(base, t.partner, t.who, "local swap");
        } else {
          PdSwapSendMarker(ctx, base, t.who, t.partner);
        }
      }
      t.fired = true;
      t.wait_frames = t.partner >= 0 ? swap::kPartnerLeadFrames : 0;
      REXLOG_INFO("[swap] teleport of {} to ({:.0f}, {:.0f}, {:.0f}) room {}{}, partner {}", PdSwapName(base, t.who),
                  t.to.x, t.to.y, t.to.z, t.to_room, t.to_air ? " (mid-air kept)" : "",
                  t.partner >= 0 ? PdSwapName(base, t.partner) : "none");
    }
    if (t.wait_frames-- > 0) {
      ++i;
      continue;
    }
    // The move.
    const uint32_t prop = PdSwapPropOf(base, t.who);
    swap::Blast b;
    b.at = pl::LoadVec(base, prop + pl::kPropPos);
    const float feet_before = t.who == 0 ? pl::LoadF32(base, me + pl::kManGround) : b.at.y;
    for (int r = 0; r < 7; ++r) {
      b.rooms[r] = pl::LoadS16(base, prop + swap::kPropRooms + uint32_t(r) * 2);
      if (b.rooms[r] < 0) break;
    }
    bool moved = false;
    if (t.who == 0) {
      // The ground is searched for from the chest down; mid-air, the feet keep t.to's height.
      moved = TestTeleport(ctx, base, me, {t.to.x, t.to.y + swap::kChestHeight, t.to.z}, pl::LoadF32(base, me + pl::kTheta),
                           t.to_room, t.to_air ? &t.to.y : nullptr);
    } else {
      pl::Vec unused;
      int16_t unused_room;
      float theta = 0.0f;
      PdSwapPlaceOf(base, t.who, &unused, &unused_room, &theta);
      // (A simulant is stood on the floor under the spot: chr_move_to_pos finds the ground.)
      moved = PdSwapMoveBot(ctx, base, PdSwapChrOf(base, t.who), {t.to.x, t.to.y + swap::kChestHeight, t.to.z},
                            t.to_room, theta);
    }
    swap::Mine* m = swap::FindMine(t.mine);
    // A simulant with no floor there: its mine blows up, as one with no room near it.
    if (!moved && t.who != 0 && m) swap::g_blocked_mines.push_back(m->obj);
    REXLOG_INFO("[swap] teleport of {}: {} from ({:.0f}, {:.0f}, {:.0f}) to ({:.0f}, {:.0f}, {:.0f})",
                PdSwapName(base, t.who), moved ? "done" : "FAILED", b.at.x, b.at.y, b.at.z, t.to.x, t.to.y, t.to.z);
    if (moved && t.who == 0) {  // the guard watches this PC's player for 2 s (PdSwapGuardTick)
      swap::Guard& g = swap::g_guard;
      g = {};
      g.active = true;
      g.frames_left = swap::kGuardFrames;
      g.origin = {b.at.x, feet_before, b.at.z};
      g.origin_room = b.rooms[0];
      g.anchor = {t.to.x, t.to.y + swap::kChestHeight, t.to.z};
      g.still_at = t.to;
    }
    if (moved) {
      if (t.partner >= 0) PdSwapAddShield(ctx, base, t.who, swap::g_rules.shield);
      // The explosion where it was; a used-up mine goes with it (its copies everywhere).
      b.left60 = swap::g_rules.blast_delay * 60.0f;
      b.owner = t.who == 0 ? 0 : (m ? m->owner : t.who);
      if (m && --m->uses_left <= 0) {
        b.source_id = swap::MineSyncId(base, *m);
        swap::DeleteMineCopy(base, *m);
      }
      swap::g_blasts.push_back(b);
    }
    swap::g_teleports.erase(swap::g_teleports.begin() + long(i));
  }

  // The safeguard after this PC's player's teleport.
  PdSwapGuardTick(ctx, base, me);
  // Mines this PC's player shot.
  PdSwapShotMinesTick(ctx, base);

  // The explosions where teleported players were.
  for (size_t i = 0; i < swap::g_blasts.size();) {
    swap::Blast& b = swap::g_blasts[i];
    b.left60 -= dt60;
    if (b.left60 > 0.0f) {
      ++i;
      continue;
    }
    const bool done = PdSwapExplode(ctx, base, b);
    if (done || ++b.tries > swap::kBlastMostTries) {
      REXLOG_INFO("[swap] blast at ({:.0f}, {:.0f}, {:.0f}): {} (mine id {:08X})", b.at.x, b.at.y, b.at.z,
                  done ? "done" : "dropped", uint32_t(b.source_id));
      swap::g_blasts.erase(swap::g_blasts.begin() + long(i));
      continue;
    }
    ++i;
  }

  // Swapped: disarmed at once, blurred, moved a few frames later.
  for (size_t i = 0; i < swap::g_swapped.size();) {
    swap::Swapped& s = swap::g_swapped[i];
    if (!swap::Alive(base, s.who)) {
      swap::g_swapped.erase(swap::g_swapped.begin() + long(i));
      continue;
    }
    const uint32_t by_prop = PdSwapPropOf(base, s.by);
    if (!s.disarmed) {
      s.disarmed = true;
      if (swap::g_rules.disarm && s.who == 0) {
        const int8_t held = int8_t(base[me + swap::kPlayerWeapon]);
        PPCContext call = ctx;
        call.r1.u64 = ctx.r1.u32 - 0x600;
        call.r3.u64 = by_prop;
        call.r4.u64 = 0;
        sub_8217FED0(call, base);  // bgun_disarm(attacker prop, 0 = drop it)
        REXLOG_INFO("[swap] disarm: bgun_disarm with weapon {} in hand", held);
      } else if (swap::g_rules.disarm) {
        PPCContext call = ctx;
        call.r1.u64 = ctx.r1.u32 - 0x600;
        call.r3.u64 = PdSwapChrOf(base, s.who);
        call.r4.u64 = by_prop;
        sub_820C3DF0(call, base);  // bot_disarm
        REXLOG_INFO("[swap] disarm: bot_disarm on {}", PdSwapName(base, s.who));
      }
    }
    if (--s.frames > 0) {
      ++i;
      continue;
    }
    bool moved = false;
    if (s.who == 0) {
      const float my_theta = pl::LoadF32(base, me + pl::kTheta);
      const float theta = swap::g_rules.turnaround ? std::fmod(my_theta + 180.0f, 360.0f) : my_theta;
      moved = TestTeleport(ctx, base, me, s.to, theta, s.to_room);
      const uint32_t chr = PdSwapChrOf(base, 0);
      if (moved && chr && pl::LoadS16(base, chr + kChrBlur) < swap::g_rules.blur) {
        pl::StoreS16(base, chr + kChrBlur, int16_t(swap::g_rules.blur));
      }
      if (moved && swap::g_rules.turnaround) {
        base[me + swap::kPlayerVisionMode] = 0;
        base[me + swap::kPlayerVisionMode + 1] = 3;  // u16 visionmode 3: a frame of static
      }
      if (moved && swap::g_rules.credit_window > 0.0f) {
        swap::g_credit_to = s.by;
        swap::g_credit_left60 = swap::g_rules.credit_window * 60.0f;
      }
      if (moved) {
        swap::g_hud_swapped_left60 = 120.0f;
        std::lock_guard<std::mutex> lock(swap::g_hud_mutex);
        swap::g_hud_swapped_name = PdSwapName(base, s.by);
      }
    } else {
      pl::Vec unused;
      int16_t unused_room;
      float theta = 0.0f;
      PdSwapPlaceOf(base, s.who, &unused, &unused_room, &theta);
      if (swap::g_rules.turnaround) theta = std::fmod(theta + 180.0f, 360.0f);
      moved = PdSwapMoveBot(ctx, base, PdSwapChrOf(base, s.who), s.to, s.to_room, theta);
    }
    REXLOG_INFO("[swap] swapped: {} {} to ({:.0f}, {:.0f}, {:.0f}) room {} (by {})", PdSwapName(base, s.who),
                moved ? "moved" : "NOT moved", s.to.x, s.to.y, s.to.z, s.to_room, PdSwapName(base, s.by));
    swap::g_swapped.erase(swap::g_swapped.begin() + long(i));
  }
}

// Simulants holding the Swap Mine (the host, each frame from PdSwapPlayerTick): a simulant
// teleports to its oldest mine once that mine has been placed for 2 s and an enemy (any
// other player or simulant) is near it, at most once every 4 s.
void PdSwapBotsTick(PPCContext& ctx, uint8_t* base) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  (void)ctx;
  if (!swap::g_rules.bot_teleport) return;
  const float dt60 = pl::LoadF32(base, swap::kClockFreal);
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  for (int b = 0; b < 8; ++b) {
    const int n = 8 + b;
    if (!swap::Alive(base, n)) {
      swap::g_bot_cooldown60[b] = 0.0f;
      continue;
    }
    swap::g_bot_cooldown60[b] = std::max(0.0f, swap::g_bot_cooldown60[b] - dt60);
    if (swap::g_bot_cooldown60[b] > 0.0f) continue;
    bool busy = false;
    for (const swap::Teleport& t : swap::g_teleports) busy = busy || t.who == n;
    if (busy) continue;
    const swap::Mine* m = swap::OldestMine(base, n);
    if (!m || frame < m->frame + swap::kBotMineReadyFrames) continue;
    // An enemy (anyone else) near where it would land.
    const pl::Vec feet = swap::LandingSpot(base, *m).feet;
    const pl::Vec to{feet.x, feet.y + swap::kChestHeight, feet.z};
    const float r = float(swap::g_rules.radius);
    bool enemy = false;
    for (int o = 0; o < 16 && !enemy; ++o) {
      if (o == n || !swap::Alive(base, o)) continue;
      const uint32_t prop = PdSwapPropOf(base, o);
      if (!prop) continue;
      const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
      const float dx = p.x - to.x, dz = p.z - to.z;
      enemy = dx * dx + dz * dz <= r * r && std::fabs(p.y - to.y) <= std::max(r, 150.0f);
    }
    if (!enemy) continue;
    swap::Teleport t;
    t.who = n;
    t.mine = m->obj;
    t.left60 = swap::g_rules.charge * 60.0f;
    swap::g_teleports.push_back(t);
    swap::g_bot_cooldown60[b] = swap::kBotCooldown60;
    REXLOG_INFO("[swap] {} teleports to its mine {:08X}: an enemy is near it", PdSwapName(base, n), m->obj);
  }
}

// Shooting mines (pd_swap_shootable). shot_create's hook (PdShotCreated, every PC, every
// player's shot; r1 frame: the start at 144(r1), r31 = the hand): on the shooter's own PC, a
// shot whose line passes within kShotRadius of another player's (or simulant's) placed mine
// destroys it. Mines stuck in players are left out (that shot is at the player). The mine is
// blown up in the player tick (PdSwapShotMinesTick), not inside the shot.
constexpr float kSwapShotRadius = 20.0f;  // units around a mine's centre (it is about 25 across)
void PdSwapShotHit(PPCContext& ctx, uint8_t* base) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  if (!swap::g_rules.shootable || swap::g_mines.empty()) return;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);  // g_Vars.currentplayer: the shooter
  if (!player || player != pl::Player(base, 0)) return;          // decided on the shooter's PC
  const uint32_t hand = player + pd::custom::kPlayerHands + ctx.r31.u32 * pd::custom::kHandSize;
  const pl::Vec from = pl::LoadVec(base, ctx.r1.u32 + 144);
  const pl::Vec end = pl::LoadVec(base, hand + pd::ricochet::kHandHitPos);  // where the shot ended
  const float sx = end.x - from.x, sy = end.y - from.y, sz = end.z - from.z;
  const float len2 = sx * sx + sy * sy + sz * sz;
  if (len2 < 1.0f) return;
  const float len = std::sqrt(len2);
  // A little past where it ended: a mine on the wall it hit is half in front of it.
  const float reach = (len + kSwapShotRadius) / len;
  for (const swap::Mine& m : swap::g_mines) {
    if (m.owner == 0 || !swap::MineLive(base, m)) continue;
    const uint32_t parent = pl::LoadU32(base, m.prop + swap::kPropParent);
    if (parent && (base[parent] == swap::kPropTypeChr || base[parent] == swap::kPropTypePlayer)) continue;
    const pl::Vec at = pl::LoadVec(base, m.prop + pl::kPropPos);
    // The closest point of the shot's line to the mine (clamped to the line).
    const float t = std::clamp(((at.x - from.x) * sx + (at.y - from.y) * sy + (at.z - from.z) * sz) / len2, 0.0f, reach);
    const float dx = from.x + sx * t - at.x, dy = from.y + sy * t - at.y, dz = from.z + sz * t - at.z;
    if (dx * dx + dy * dy + dz * dz > kSwapShotRadius * kSwapShotRadius) continue;
    if (std::find(swap::g_shot_mines.begin(), swap::g_shot_mines.end(), m.obj) == swap::g_shot_mines.end()) {
      swap::g_shot_mines.push_back(m.obj);
    }
  }
}

// The check when a mine sticks (on its owner's PC: this PC's player's mines, and on the host
// the simulants'): once it has stopped moving for kStuckStillFrames, the landing spot is
// worked out as a teleport would (PdSwapLandingFor). With no room for a player near it, it
// blows up at once (g_blocked_mines), so a mine that could never be used doesn't wait for a
// teleport to find out. A teleport checks again (a door may have closed since). Mines stuck
// in a player move with it: they are not checked.
void PdSwapStuckTick(PPCContext& ctx, uint8_t* base) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  const bool host = pd::chr::RunsSimulants(base);
  for (swap::Mine& m : swap::g_mines) {
    if (m.checked || !(m.owner == 0 || (host && m.owner >= 8)) || !swap::MineLive(base, m)) continue;
    const uint32_t parent = pl::LoadU32(base, m.prop + swap::kPropParent);
    const uint8_t parent_type = parent ? base[parent] : 0;
    if (parent_type == swap::kPropTypeChr || parent_type == swap::kPropTypePlayer) {
      m.checked = true;
      continue;
    }
    const pl::Vec at = pl::LoadVec(base, m.prop + pl::kPropPos);
    const float dx = at.x - m.last_at.x, dy = at.y - m.last_at.y, dz = at.z - m.last_at.z;
    m.still_frames = dx * dx + dy * dy + dz * dz < 0.25f ? m.still_frames + 1 : 0;
    m.last_at = at;
    if (m.still_frames < swap::kStuckStillFrames) continue;
    m.checked = true;
    swap::Landing landing;
    pl::Vec to;
    if (PdSwapLandingFor(ctx, base, m, &landing, &to)) continue;
    REXLOG_INFO("[swap] mine {:08X} of {} stuck where no player fits: it blows up", m.obj, PdSwapName(base, m.owner));
    if (m.owner == 0) swap::g_hud_blocked_left60 = 90.0f;
    swap::g_blocked_mines.push_back(m.obj);
  }
}

// Mines to blow up (prop_explode, as one mine too many: the explosion takes the mine's sync
// id, so its copy goes on every PC): the ones this PC's player shot, whose owner bits become
// the shooter first (a kill from that explosion is the shooter's), and the ones a teleport
// found no room near (their owner's).
void PdSwapShotMinesTick(PPCContext& ctx, uint8_t* base) {
  namespace swap = pd::swap;
  namespace pl = pd::player;
  const auto blow_up = [&](std::vector<uint32_t>& list, bool shot) {
    for (size_t i = 0; i < list.size();) {
      swap::Mine* m = swap::FindMine(list[i]);
      if (!m || !swap::MineLive(base, *m)) {
        list.erase(list.begin() + long(i));
        continue;
      }
      if (shot) {
        const uint32_t hidden = pl::LoadU32(base, m->obj + swap::kObjHidden);
        const uint32_t shooter = uint32_t(pd::chr::ChrIndexOfMpNumber(base, 0)) & 0xF;
        pl::StoreU32(base, m->obj + swap::kObjHidden, (hidden & 0x0FFFFFFF) | (shooter << 28));
      }
      PPCContext call = ctx;
      call.r1.u64 = ctx.r1.u32 - 0x600;
      call.r3.u64 = m->prop;
      call.r4.u64 = swap::g_rules.blast;
      sub_82205A18(call, base);  // prop_explode: false if no explosion slot is free (tried next frame)
      if (!call.r3.u32) {
        ++i;
        continue;
      }
      if (shot) {
        REXLOG_INFO("[swap] mine {:08X} of {} shot by {}: blew up", m->obj, PdSwapName(base, m->owner), PdSwapName(base, 0));
      } else {
        REXLOG_INFO("[swap] mine {:08X} of {} blocked: blew up", m->obj, PdSwapName(base, m->owner));
      }
      swap::DeleteMineCopy(base, *m);
      list.erase(list.begin() + long(i));
    }
  };
  PdSwapStuckTick(ctx, base);
  blow_up(swap::g_shot_mines, true);
  blow_up(swap::g_blocked_mines, false);
}

// ---- The Phantom (pd_phantom.h) -------------------------------------------------------------
// Each PC looks after its own player (on the host, the simulants too): the orbs stuck in it,
// its ghost (the Wraith Hands, the clock, the cure, the end), and its punches' blasts. Every
// PC watches who the ghost is and counts its souls (pd_phantom.h, "How it works online").

REXCVAR_DEFINE_DOUBLE(pd_phantom_time, 60.0, "PerfectDark", "Phantom: seconds a ghost has to gather its souls");
REXCVAR_DEFINE_INT32(pd_phantom_souls, 2, "PerfectDark", "Phantom: souls (kills) that cure a ghost");
REXCVAR_DEFINE_DOUBLE(pd_phantom_soul_time, 10.0, "PerfectDark", "Phantom: seconds each soul adds to the ghost's clock");
REXCVAR_DEFINE_INT32(pd_phantom_speed, 130, "PerfectDark", "Phantom: the ghost's movement speed, % (100-200)");
REXCVAR_DEFINE_DOUBLE(pd_phantom_punch_damage, 3.0, "PerfectDark",
                      "Phantom: a ghost's punch's damage (full health is 8; a Combat Knife slash is 2)");
REXCVAR_DEFINE_INT32(pd_phantom_punch_range, 90, "PerfectDark",
                     "Phantom: how far a ghost's punch reaches (the Combat Knife's slash: 70)");
REXCVAR_DEFINE_STRING(pd_phantom_punch_blast, "22", "PerfectDark",
                      "Phantom: the blast a ghost's landed punch sets off (small, medium, large, an explosion type, or 0 = none)");
REXCVAR_DEFINE_INT32(pd_phantom_cloak, 60, "PerfectDark", "Phantom: how see-through the ghost is, % (0-90)");
REXCVAR_DEFINE_DOUBLE(pd_phantom_shield, 8.0, "PerfectDark", "Phantom: the shield a new ghost gets (8 = full)");
REXCVAR_DEFINE_INT32(pd_phantom_pickup_orbs, 1, "PerfectDark", "Phantom: orbs a Phantom pickup gives");
REXCVAR_DEFINE_BOOL(pd_phantom_applier_kills, true, "PerfectDark",
                    "Phantom: each soul also gives a kill to whoever made the ghost");
REXCVAR_DEFINE_BOOL(pd_phantom_pass_doors, true, "PerfectDark",
                    "Phantom: the ghost walks through doors, windows and objects");
REXCVAR_DEFINE_INT32(pd_phantom_step, 200, "PerfectDark",
                     "Phantom: how far the ghost's phase step goes (its function button), units; 0 = none");
REXCVAR_DEFINE_DOUBLE(pd_phantom_step_cooldown, 4.0, "PerfectDark", "Phantom: seconds between phase steps");
REXCVAR_DEFINE_BOOL(pd_phantom_wall_sight, true, "PerfectDark", "Phantom: the ghost sees the others through walls");
REXCVAR_DEFINE_INT32(pd_phantom_shot_speed, 1800, "PerfectDark",
                     "Phantom: how fast a Haunt orb flies, units a second (straight; the remote mine's throw: 1300)");
REXCVAR_DEFINE_STRING(pd_phantom_ghost_view, "xray", "PerfectDark",
                      "Phantom: how the ghost sees: xray (in cyan), slayer (the Slayer rocket's picture, in cyan) or "
                      "off. Online, the host's");
REXCVAR_DEFINE_INT32(pd_phantom_xray_range, 1000, "PerfectDark",
                     "Phantom: how far the ghost's X-ray sees through walls, units (this PC; the Stalker's: 2000)");
REXCVAR_DEFINE_INT32(pd_phantom_exorcise_width, 200, "PerfectDark",
                     "Phantom: the width of Exorcise's cyan tracer, % of the Laser's beam (this PC)");
REXCVAR_DEFINE_INT32(pd_phantom_spirit_length, 600, "PerfectDark",
                     "Phantom: how long the ribbons behind its shot are, units (this PC)");
REXCVAR_DEFINE_INT32(pd_phantom_spirit_size, 100, "PerfectDark", "Phantom: how big its shot looks, % (this PC)");

namespace {

pd::phantom::Rules PdPhantomOwnRules() {
  pd::phantom::Rules r;
  r.time = float(std::clamp(REXCVAR_GET(pd_phantom_time), 5.0, 600.0));
  r.souls = std::clamp(REXCVAR_GET(pd_phantom_souls), 1, 10);
  r.soul_time = float(std::clamp(REXCVAR_GET(pd_phantom_soul_time), 0.0, 120.0));
  r.speed = std::clamp(REXCVAR_GET(pd_phantom_speed), 100, 200);
  r.punch_damage = float(std::clamp(REXCVAR_GET(pd_phantom_punch_damage), 0.1, 50.0));
  r.punch_range = std::clamp(REXCVAR_GET(pd_phantom_punch_range), 30, 400);
  const std::string blast = REXCVAR_GET(pd_phantom_punch_blast);
  r.punch_blast = blast == "0" || blast == "none" ? 0 : pd::crossbow::ParseExplosion(blast);
  r.cloak = std::clamp(REXCVAR_GET(pd_phantom_cloak), 0, 90);
  r.shield = float(std::clamp(REXCVAR_GET(pd_phantom_shield), 0.0, 8.0));
  r.pickup_orbs = std::clamp(REXCVAR_GET(pd_phantom_pickup_orbs), 1, 10);
  r.applier_kills = REXCVAR_GET(pd_phantom_applier_kills);
  r.pass_doors = REXCVAR_GET(pd_phantom_pass_doors);
  r.step = std::clamp(REXCVAR_GET(pd_phantom_step), 0, 600);
  r.step_cooldown = float(std::clamp(REXCVAR_GET(pd_phantom_step_cooldown), 0.5, 60.0));
  r.wall_sight = REXCVAR_GET(pd_phantom_wall_sight);
  r.shot_speed = std::clamp(REXCVAR_GET(pd_phantom_shot_speed), 200, 3000);
  const std::string view = REXCVAR_GET(pd_phantom_ghost_view);
  r.view = view == "off" ? 0 : view == "slayer" ? 1 : 2;  // anything else: xray
  return r;
}

void PdPhantomLogRules(const char* who, const pd::phantom::Rules& r) {
  REXLOG_INFO("[phantom] {}: {:.0f} s, {} soul(s) (+{:.0f} s each), speed {}%, punch {:.1f} reach {} blast {}, cloak {}%, "
              "shield {:.1f}, {} orb(s) a pickup, applier kills {}, through doors {}, phase step {} (every {:.1f} s), "
              "wall sight {}, orbs at {}/s, view {}",
              who, r.time, r.souls, r.soul_time, r.speed, r.punch_damage, r.punch_range, r.punch_blast, r.cloak, r.shield,
              r.pickup_orbs, r.applier_kills ? "on" : "off", r.pass_doors ? "on" : "off", r.step, r.step_cooldown,
              r.wall_sight ? "on" : "off", r.shot_speed, r.view == 0 ? "off" : r.view == 1 ? "slayer" : "xray");
}

// The host sends its rules; a joined PC uses the host's (as the other custom weapons).
bool phantom_hosting = false;
pd::phantom::Rules phantom_sent;
uint32_t phantom_poll_frames = 0;

void PdPhantomRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace ph = pd::phantom;
  const ph::Rules own = PdPhantomOwnRules();
  // This PC's own look of the spirits.
  ph::g_spirit_length = float(std::clamp(REXCVAR_GET(pd_phantom_spirit_length), 50, 2000));
  ph::g_spirit_size = float(std::clamp(REXCVAR_GET(pd_phantom_spirit_size), 25, 300)) / 100.0f;
  // The ghost's view is a rule: the one in force (the host's online; set at the end of the last frame's call).
  ph::g_ghost_view = ph::GhostView(ph::g_rules.view);
  ph::g_xray_range = std::clamp(REXCVAR_GET(pd_phantom_xray_range), 200, 20000);
  ph::g_tracer_width = std::clamp(REXCVAR_GET(pd_phantom_exorcise_width), 25, 2000);
  if (netplay::IsHostingSession()) {
    if (!phantom_hosting || own != phantom_sent) {
      const std::vector<uint8_t> blob = ph::EncodeBlob(own);
      netplay::SetHostBlob(ph::kBlobKey, blob.data(), blob.size());
      PdPhantomLogRules("hosting: rules sent to the joined PCs", own);
      phantom_hosting = true;
      phantom_sent = own;
    }
    ph::g_rules = own;
    return;
  }
  phantom_hosting = false;
  if (!netplay::IsJoinedSession()) {
    ph::g_rules = own;
    return;
  }
  if (++phantom_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  ph::Rules host;
  const bool heard = netplay::LatestHostBlob(ph::kBlobKey, &blob) && ph::DecodeBlob(blob.data, &host);
  if (host != ph::g_rules) PdPhantomLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  ph::g_rules = host;
}

// The player or simulant whose prop is `prop`, in this PC's numbering (-1 = neither).
int PdPhantomNumberOfProp(const uint8_t* base, uint32_t prop) {
  if (!prop) return -1;
  for (int n = 0; n < 16; ++n) {
    if (PdSwapPropOf(base, n) == prop) return n;
  }
  return -1;
}
int PdPhantomNumberOfChr(const uint8_t* base, uint32_t chr) {
  return chr ? PdPhantomNumberOfProp(base, pd::chr::PropOfChr(base, chr)) : -1;
}

// Whether player or simulant `n` is alive here.
bool PdPhantomAlive(const uint8_t* base, int n) {
  if (n < 0) return false;
  if (n < 8) {
    const uint32_t player = pd::player::Player(base, n);
    return player && GuestU32(base, player + pd::phantom::kPlayerIsDead) == 0 && pd::player::PropOf(base, player);
  }
  const uint32_t chr = pd::chr::ChrOfMpNumber(base, n);
  return chr && pd::chr::IsLiveChr(base, chr) && !pd::chr::IsDown(base, chr);
}

constexpr float kPhantomBrokeReach = 70.0f;  // a simulant's orb that broke this close to someone hit them

// Someone this PC decides for: its player (0), and on the host the simulants (8 and up).
struct PdPhantomBody {
  int n = -1;
  uint32_t prop = 0;
  pd::player::Vec eye{};
  bool can_take = false;  // alive and not the ghost (nor about to be)
};

std::vector<PdPhantomBody> PdPhantomBodies(const uint8_t* base, uint32_t me) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  std::vector<PdPhantomBody> bodies;
  PdPhantomBody mine;
  mine.n = 0;
  mine.prop = pl::PropOf(base, me);
  if (mine.prop) mine.eye = pl::LoadVec(base, mine.prop + pl::kPropPos);
  mine.can_take = PdPhantomAlive(base, 0) && !ph::g_ghost.on && !ph::g_start.due;
  bodies.push_back(mine);
  if (!pd::chr::RunsSimulants(base)) return bodies;
  for (int n = 8; n < 16; ++n) {
    const uint32_t chr = pd::chr::ChrOfMpNumber(base, n);
    if (!chr || !pd::chr::IsLiveChr(base, chr)) continue;
    PdPhantomBody b;
    b.n = n;
    b.prop = pd::chr::PropOfChr(base, chr);
    pl::Vec feet;
    pd::chr::BotBody(base, chr, &feet, &b.eye);
    const ph::BotGhost& g = ph::g_bots[n - 8];
    b.can_take = PdPhantomAlive(base, n) && !g.ghost.on && !g.start.due;
    bodies.push_back(b);
  }
  return bodies;
}

// `n` (one this PC decides for) becomes the ghost on its next tick.
void PdPhantomHaunted(int n, int applier, bool on_respawn, const char* why) {
  namespace ph = pd::phantom;
  const ph::Start s{true, applier, on_respawn, why};
  if (n == 0) {
    ph::g_start = s;
  } else if (n >= 8 && n < 16) {
    ph::g_bots[n - 8].start = s;
  }
}

// Whoever holds the Wraith Hands now, alive (this PC's view; -1 = nobody), and how many do.
int PdPhantomHolder(const uint8_t* base, int* count) {
  namespace ph = pd::phantom;
  int first = -1;
  *count = 0;
  for (int n = 0; n < 16; ++n) {
    if (!ph::Holds(base, n, ph::kHands) || !PdPhantomAlive(base, n)) continue;
    ++*count;
    // Two at once (two orbs landed together on two PCs): every PC keeps the one whose name
    // sorts first, so every PC agrees (the names are the same everywhere).
    if (first < 0 || PdSwapName(base, n) < PdSwapName(base, first)) first = n;
  }
  return first;
}

}  // namespace

bool phantom_in_match = false;  // PdPhantomFrame saw a match run (its end resets the state)

// Once a frame (game thread): the rules, who the ghost is, the orbs still there, the HUD.
void PdPhantomFrame(uint8_t* base) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  PdPhantomRulesFrame();
  const uint32_t me = pl::Player(base, 0);
  if (GuestU32(base, kGVarsMpRunning) == 0 || !me) {
    // Everything goes once, as the match ends: also the count of the simulants' orbs, which has to
    // be the same on every PC when the next match starts.
    if (phantom_in_match) ph::Reset();
    phantom_in_match = false;
    ph::g_speed_factor = 1.0f;
    ph::g_hud_left = 0.0f;
    ph::g_hud_other_left = 0.0f;
    return;
  }
  phantom_in_match = true;
  ph::ApplyRules(base);
  const float dt60 = pl::LoadF32(base, ph::kClockFreal);
  ph::g_dt60 = dt60;

  // Who the ghost is.
  int holders = 0;
  int ghost = PdPhantomHolder(base, &holders);
  if (ghost == ph::g_watch.ghost) {
    ph::g_watch.gone_frames = 0;
  } else if (ghost < 0 && PdPhantomAlive(base, ph::g_watch.ghost) && ++ph::g_watch.gone_frames < ph::kGoneFrames) {
    ghost = ph::g_watch.ghost;  // alive and briefly without the Hands: still the ghost
  }
  if (ghost != ph::g_watch.ghost) {
    if (ghost >= 0) {
      ph::g_watch = {};
      ph::g_watch.ghost = ghost;
      ph::g_watch.applier = ph::g_pending_applier[ghost];
      ph::g_pending_applier[ghost] = -1;
      REXLOG_INFO("[phantom] ghost: {} (applier {})", PdSwapName(base, ghost),
                  ph::g_watch.applier >= 0 ? PdSwapName(base, ph::g_watch.applier) : "nobody known");
    } else {
      REXLOG_INFO("[phantom] ghost: nobody ({} was it, {} soul(s))", PdSwapName(base, ph::g_watch.ghost),
                  ph::g_watch.souls);
      ph::g_watch = {};
    }
  }
  if (ph::g_watch.ghost >= 0) ph::g_watch.seen60 += dt60;
  if (ph::g_watch.ghost >= 0) ph::g_last_ghost = ph::g_watch.ghost;
  if (ph::g_heir >= 0 && ((ph::g_watch.ghost >= 0 && ph::g_watch.ghost != ph::g_heir_of) ||
                           (ph::g_heir_left60 -= dt60) <= 0.0f)) {
    REXLOG_INFO("[phantom] heir {}: {}", PdSwapName(base, ph::g_heir),
                ph::g_watch.ghost == ph::g_heir ? "is the ghost" : ph::g_watch.ghost >= 0 ? "another ghost came" : "waited too long");
    ph::g_heir = -1;
  }
  // A second ghost by accident: this PC's own one stops being it (quietly, no penalty), after a
  // moment (a hand-off overlaps the old ghost's cure by a frame or two).
  if (holders > 1 && ghost != 0 && ph::g_ghost.on && ph::g_ghost.frames > 60 && !ph::g_cure_due) {
    ph::g_cure_due = true;
    REXLOG_INFO("[phantom] two ghosts: {} keeps it, ours stops", PdSwapName(base, ghost));
  }

  // The orbs.
  for (size_t i = 0; i < ph::g_orbs.size();) {
    ph::Orb& o = ph::g_orbs[i];
    if (!ph::OrbLive(base, o)) {
      // A simulant's orbs break on what they hit (in the projectile tick) instead of sticking
      // (the Cuckoo's cuckoo-bots, b82488c): one that broke next to someone hit them, as seen from this PC's copy.
      if (!o.popped && o.still_frames < ph::kStillFrames && o.owner >= 8) {
        // Every PC notes who would be the applier of anyone it broke next to (as for an orb
        // stuck in someone); only the PC that decides for them makes them the ghost.
        for (int n = 0; n < 16; ++n) {
          const uint32_t prop = n == o.owner || !PdPhantomAlive(base, n) ? 0 : PdSwapPropOf(base, n);
          if (prop && ph::DistanceToBody(o.last_at, pl::LoadVec(base, prop + pl::kPropPos)) <= kPhantomBrokeReach) {
            ph::g_pending_applier[n] = o.owner;
          }
        }
        for (const PdPhantomBody& b : PdPhantomBodies(base, me)) {
          if (!b.can_take || b.n == o.owner || ph::DistanceToBody(o.last_at, b.eye) > kPhantomBrokeReach) continue;
          if (ph::NoGhostNorHeir()) PdPhantomHaunted(b.n, o.owner, false, "an orb that broke on it");
          REXLOG_INFO("[phantom] orb of {} broke on {}", PdSwapName(base, o.owner), PdSwapName(base, b.n));
          break;
        }
      }
      REXLOG_INFO("[phantom] orb {:08X} of {} is gone", o.obj, PdSwapName(base, o.owner));
      ph::g_orbs.erase(ph::g_orbs.begin() + long(i));
      continue;
    }
    o.age60 += dt60;
    const pl::Vec at = pl::LoadVec(base, o.prop + pl::kPropPos);
    const float moved = std::fabs(at.x - o.last_at.x) + std::fabs(at.y - o.last_at.y) + std::fabs(at.z - o.last_at.z);
    o.last_at = at;
    o.still_frames = moved < 0.5f ? o.still_frames + 1 : 0;
    // Its end never came (pd_phantom.h kOrbMostFlight): this PC's copy goes.
    const bool too_far = o.age60 / 60.0f * float(ph::g_rules.shot_speed) > ph::kOrbMostFlight;
    if (!o.popped && (too_far || o.still_frames > ph::kOrbMostStill)) {
      REXLOG_INFO("[phantom] orb {:08X} of {} removed: {}", o.obj, PdSwapName(base, o.owner),
                  too_far ? "it left the arena" : "nobody ended it");
      ph::DeleteOrbCopy(base, o);
      o.popped = true;
    }
    // Stopped (stuck in someone, or on a wall or the floor): hidden at once, the game turning
    // a stuck object to its surface would show; its burst comes as it is popped.
    if (o.hit || o.still_frames >= 2 || ph::StuckIn(base, o)) {
      pl::StoreU32(base, o.obj + ph::kObjFlags2, pl::LoadU32(base, o.obj + ph::kObjFlags2) | ph::kObjFlag2Invisible);
    }
    // Stuck in someone: every PC notes who would be their applier.
    const uint32_t stuck = ph::StuckIn(base, o);
    const int victim = stuck ? PdPhantomNumberOfProp(base, stuck) : -1;
    if (victim >= 0 && victim != o.owner) ph::g_pending_applier[victim] = o.owner;
    ++i;
  }

  PhantomSpiritsTick(base, dt60);

  // The HUD: this PC's player's clock and souls, or the other ghost's (this PC's guess), and
  // the marks: the ghost for everyone else; everyone else for the ghost (soul sight).
  ph::g_hud_note_left60 = std::max(0.0f, ph::g_hud_note_left60 - dt60);
  ph::g_hud_note = ph::g_hud_note_left60 / 60.0f;
  ph::g_hud_needed = ph::g_rules.souls;
  ph::g_hud_souls = ph::g_watch.souls;
  ph::g_hud_left = ph::g_ghost.on ? std::max(ph::g_ghost.left60 / 60.0f, 0.01f) : 0.0f;
  const bool other = ph::g_watch.ghost > 0;
  ph::g_hud_other_left =
      other ? std::max(ph::g_rules.time + ph::g_watch.bonus60 / 60.0f - ph::g_watch.seen60 / 60.0f, 0.01f) : 0.0f;
  std::vector<ph::Mark> marks;
  for (int n = 1; n < 16; ++n) {
    if (!PdPhantomAlive(base, n)) continue;
    const bool is_ghost = n == ph::g_watch.ghost;
    if (!is_ghost && !(ph::g_ghost.on && ph::g_rules.wall_sight)) continue;
    const uint32_t prop = PdSwapPropOf(base, n);
    if (!prop) continue;
    pd::cham::Marker mark;
    if (!pd::cham::MarkerAt(base, pl::LoadVec(base, prop + pl::kPropPos), &mark)) continue;
    marks.push_back({mark.x, mark.y, mark.metres, mark.behind, is_ghost});
  }
  std::lock_guard<std::mutex> lock(ph::g_hud_mutex);
  ph::g_hud_other_name = other ? PdSwapName(base, ph::g_watch.ghost) : std::string();
  ph::g_hud_marks.swap(marks);
}

// The thrown-projectile maker made object `obj` (PdSwapMineMade's hook: every PC, every
// throw): a Phantom orb joins the list.
void PdPhantomOrbMade(uint8_t* base, uint32_t obj) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  if (!obj || base[obj + ph::kObjType] != ph::kObjTypeWeapon || base[obj + ph::kObjWeaponNum] != ph::kWeapon) return;
  const uint32_t prop = pl::LoadU32(base, obj + ph::kObjProp);
  if (!prop) return;
  ph::Orb o;
  o.obj = obj;
  o.prop = prop;
  o.owner = pd::chr::MpNumberOfChrIndex(base, int(pl::LoadU32(base, obj + ph::kObjHidden) >> 28));
  o.frame = pl::LoadU32(base, pl::kLevelFrames);
  o.last_at = pl::LoadVec(base, prop + pl::kPropPos);
  // As the Swap Mine's (PdSwapMineMade): this PC's own player's orb comes only from its own throw.
  const uint32_t local_throw = pd::swap::g_local_throw_frame;
  pd::swap::g_local_throw_frame = 0;
  if (o.owner < 0 || (o.owner == 0 && (local_throw == 0 || o.frame >= local_throw))) {
    REXLOG_INFO("[phantom] orb {:08X} not counted (owner {}, local throw {})", obj, o.owner, local_throw);
    return;
  }
  o.start_at = o.last_at;
  // Nobody walks over an orb and takes it (obj_test_for_pickup), as a Swap Mine.
  pl::StoreU32(base, obj + ph::kObjFlags, pl::LoadU32(base, obj + ph::kObjFlags) | ph::kObjFlagUncollectable);
  // It flies straight (pd_phantom.h, "The flight"): no gravity (POWERED, for ever, with no push of
  // its own), and the ball hidden: the spirit is drawn in its place.
  const uint32_t proj = pl::LoadU32(base, obj + ph::kObjProjectile);
  if (proj) {
    pl::StoreU32(base, proj + ph::kProjFlags, pl::LoadU32(base, proj + ph::kProjFlags) | ph::kProjFlagPowered);
    pl::StoreS16(base, proj + ph::kProjPowerLimit, -1);
    pl::StoreVec(base, proj + ph::kProjAccel, pl::Vec{0.0f, 0.0f, 0.0f});
    pl::StoreF32(base, proj + ph::kProjMissileYAccel, 0.0f);
  }
  pl::StoreU32(base, obj + ph::kObjFlags2, pl::LoadU32(base, obj + ph::kObjFlags2) | ph::kObjFlag2Invisible);
  // A simulant's throw (chraction's) is a lob aimed with gravity in mind: it keeps its gravity
  // and speed (the ray follows its arc). Players' fly straight.
  if (proj && o.owner >= 8) {
    pl::StoreU32(base, proj + ph::kProjFlags, pl::LoadU32(base, proj + ph::kProjFlags) & ~ph::kProjFlagPowered);
  }
  // A simulant's: only one throw in kBotOrbEvery is kept; the others go at once, on every PC.
  if (o.owner >= 8 && o.owner < 16 && ++ph::g_bot_orbs[o.owner - 8] % ph::kBotOrbEvery != 1) {
    pl::StoreU32(base, obj + ph::kObjHidden, pl::LoadU32(base, obj + ph::kObjHidden) | ph::kHiddenDeleting);
    return;
  }
  for (size_t i = 0; i < ph::g_orbs.size(); ++i) {
    if (ph::g_orbs[i].obj == obj) {
      ph::g_orbs.erase(ph::g_orbs.begin() + long(i));
      break;
    }
  }
  ph::g_orbs.push_back(o);
  ph::Spirit spirit;
  spirit.obj = obj;
  spirit.path.push_back(o.start_at);
  spirit.shape = o.frame;
  if (proj) spirit.along = pl::LoadVec(base, proj + ph::kProjSpeed);
  ph::g_spirits.push_back(std::move(spirit));
  REXLOG_INFO("[phantom] orb {:08X} thrown by {} at {:.1f} {:.1f} {:.1f}", obj, PdSwapName(base, o.owner), o.last_at.x,
              o.last_at.y, o.last_at.z);
}

// bgun_create_thrown_projectile (sub_8217EEA8) just before it makes the projectile (0x8217F328;
// r1 its stack, r27 the gset), on the thrower's PC (the others make their copy from its
// message): a Phantom orb flies straight along the crosshair's line, from the thrower's eye
// (its prop: the line the aim goes along; from the gun's muzzle the orb would pass beside
// whoever the crosshair is on), at the rules' speed (pd_phantom.h, "The flight").
bool PdPhantomThrowVelocity(PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t gset, pd::player::Vec* velocity) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  if (base[gset] != ph::kWeapon) return false;  // gset +0: the weapon
  pl::Vec dir = pl::LoadVec(base, sp + ph::kThrowGunDir);
  const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
  if (len < 0.001f) return false;
  dir = pl::Vec{dir.x / len, dir.y / len, dir.z / len};
  const uint32_t prop = pl::PropOf(base, pl::LoadU32(base, ph::kGVarsCurrentPlayer));
  if (!prop) return false;
  // The crosshair's target: the first wall, door, object or body on the aim line from the eye
  // (starting just past the thrower's own body), else a point far along it.
  const pl::Vec eye = pl::LoadVec(base, prop + pl::kPropPos);
  const pl::Vec from{eye.x + dir.x * ph::kAimSkip, eye.y + dir.y * ph::kAimSkip, eye.z + dir.z * ph::kAimSkip};
  pl::Vec target{eye.x + dir.x * ph::kAimFar, eye.y + dir.y * ph::kAimFar, eye.z + dir.z * ph::kAimFar};
  {
    const uint32_t at = ctx.r1.u32 - 0x400;  // scratch below the game's stack: from, to, hit
    pl::StoreVec(base, at, from);
    pl::StoreVec(base, at + 16, target);
    PPCContext call = ctx;
    call.r1.u64 = at - 0x200;
    call.r3.u64 = at;
    call.r4.u64 = prop + pl::kPropRooms;
    call.r5.u64 = at + 16;
    call.r6.u64 = ph::kAimCdTypes;
    sub_820E4E88(call, base);  // cd_test_los_oobok_findclosest_autoflags: 0 = it hit something
    if (call.r3.s32 == 0) {
      call.r3.u64 = at + 32;
      call.r4.u64 = 0;
      call.r5.u64 = 0;
      sub_820DDDC0(call, base);  // cd_get_obstacle_pos
      target = pl::LoadVec(base, at + 32);
    }
  }
  // From where the orb is made (the muzzle, or the eye when the muzzle is behind a wall) to the
  // target. The first step the game launches it to (the muzzle copy) is put there too, so the
  // orb flies one straight line from its very start, the same on every PC.
  const pl::Vec spawn = pl::LoadVec(base, sp + ph::kThrowSpawnPos);
  pl::Vec aim{target.x - spawn.x, target.y - spawn.y, target.z - spawn.z};
  const float dist = std::sqrt(aim.x * aim.x + aim.y * aim.y + aim.z * aim.z);
  // A target this close (a wall in one's face): straight along the aim instead.
  aim = dist > ph::kAimMinDist ? pl::Vec{aim.x / dist, aim.y / dist, aim.z / dist} : dir;
  const float per60 = float(ph::g_rules.shot_speed) / 60.0f;  // units a 60th of a second
  *velocity = pl::Vec{aim.x * per60, aim.y * per60, aim.z * per60};
  pl::StoreVec(base, sp + ph::kThrowVelocity, *velocity);
  pl::StoreVec(base, sp + ph::kThrowMuzzle, spawn);
  return true;
}

// The object tick (sub_82227B30), right after an object's projectile tick (sub_82223548,
// 0x822284B4: r26 = the object). That tick moves the orb and, when it meets a wall or the
// floor, turns it to the surface (a rocket nose down) and bounces it (with no gravity, a
// bounced orb flies off for good). Our frame code runs only at the start of the next frame,
// after the frame was drawn, so it is done here, in the same tick, before anything is drawn:
// an orb whose speed changed has hit something. It is hidden, put back nose first along its
// flight and stopped where it is; PdPhantomOrbsTick pops it as it does any orb that stopped.
// One that sticks to a wall loses its projectile in that tick: a hit too.
// Only players' orbs: a simulant's is lobbed (gravity changes its speed every tick) and
// breaks on what it hits. An orb stuck in someone is left to the game (its projectile may be
// gone).
void PdPhantomOrbMoved(uint8_t* base, uint32_t obj) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  if (ph::g_orbs.empty()) return;
  for (ph::Orb& o : ph::g_orbs) {
    if (o.obj != obj) continue;
    if (o.hit || o.popped || o.owner >= 8 || !ph::OrbLive(base, o) || ph::StuckIn(base, o)) return;
    const uint32_t proj = pl::LoadU32(base, obj + ph::kObjProjectile);
    if (!proj) {
      // Stuck on a wall: the game took its projectile away (and turned it to the wall).
      if (!o.speed_known) return;
      o.hit = true;
      pl::StoreU32(base, obj + ph::kObjFlags2, pl::LoadU32(base, obj + ph::kObjFlags2) | ph::kObjFlag2Invisible);
      return;
    }
    const pl::Vec v = pl::LoadVec(base, proj + ph::kProjSpeed);
    const pl::Vec w = o.speed;
    o.speed = v;
    if (!o.speed_known) {
      o.speed_known = true;
      return;
    }
    // Same speed and direction (within 10%, and less than ~8 degrees apart): still flying.
    const float lv = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    const float lw = std::sqrt(w.x * w.x + w.y * w.y + w.z * w.z);
    if (lw < 0.5f) return;
    const float dot = v.x * w.x + v.y * w.y + v.z * w.z;
    if (lv > 0.9f * lw && dot > 0.99f * lv * lw) return;
    o.hit = true;
    o.speed = w;
    pl::StoreVec(base, proj + ph::kProjSpeed, pl::Vec{0.0f, 0.0f, 0.0f});
    pl::StoreU32(base, obj + ph::kObjFlags2, pl::LoadU32(base, obj + ph::kObjFlags2) | ph::kObjFlag2Invisible);
    return;
  }
}

// Every frame, once the orbs are up to date: each spirit follows its orb, and ends with it.
void PhantomSpiritsTick(const uint8_t* base, float dt60) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  ph::g_clock60 += dt60;
  for (ph::Spirit& s : ph::g_spirits) {
    if (s.ended60 >= 0.0f) {
      s.ended60 += dt60;
      continue;
    }
    const ph::Orb* orb = nullptr;
    for (const ph::Orb& o : ph::g_orbs) {
      if (o.obj == s.obj) orb = &o;
    }
    if (!orb || orb->popped || orb->hit || orb->still_frames >= 2 || ph::StuckIn(base, *orb)) {
      if (orb && !ph::StuckIn(base, *orb)) s.path.push_back(orb->last_at);
      s.ended60 = 0.0f;
      continue;
    }
    const pl::Vec last = s.path.back(), at = orb->last_at;
    const pl::Vec step{at.x - last.x, at.y - last.y, at.z - last.z};
    if (step.x * step.x + step.y * step.y + step.z * step.z < 1.0f) continue;
    s.path.push_back(at);
    s.along = step;
    if (s.path.size() > 200) s.path.erase(s.path.begin());
  }
  std::erase_if(ph::g_spirits, [](const ph::Spirit& s) { return s.ended60 >= ph::kBurst60; });
}

// chr_damage's entry (PdHookCustomPower: r3 the chr hit, f1 the damage, r6 the gset, r7 the
// attacker's prop), on the PC that works out the hit. Returns the damage to use:
//   - Exorcise (the Phantom's secondary, gset function 1): no damage. A hit on the ghost is
//     sent marked (PdPhantomHitSend), and the ghost's PC kills it (PdPhantomHitEntry).
//   - A ghost's punch that lands (the Wraith Hands' gset) on someone: a blast at them, made by
//     the puncher's PC (its owner) in the player tick (pd_phantom.h g_blasts). A melee hit
//     runs here on the puncher's PC and again on the victim's (cuckoo-probe, b82488c): only the
//     puncher's PC (its player, or on the host its simulant) makes the blast.
double PdPhantomDamage(uint8_t* base, uint32_t chr, uint32_t gset, uint32_t attacker_prop, double damage) {
  namespace ph = pd::phantom;
  if (!gset || ph::g_dying) return damage;
  const uint8_t weapon = base[gset];
  if (weapon == ph::kWeapon && base[gset + 3] == 1) {
    const int victim = PdPhantomNumberOfChr(base, chr);
    const bool ghost = victim >= 0 && ph::Holds(base, victim, ph::kHands);
    REXLOG_INFO("[phantom] Exorcise hit {}: {}", victim >= 0 ? PdSwapName(base, victim) : "something",
                ghost ? "the ghost (its PC banishes it: PdPhantomHitEntry)" : "not the ghost, no harm");
    // The hit itself does what the game made of it (the ghost's shield takes it; with no
    // damage it might not be sent at all): the ghost's own PC kills it, told by the marked hit.
    return ghost ? damage : 0.0;
  }
  if (weapon == ph::kHands) {
    const int victim = PdPhantomNumberOfChr(base, chr);
    const int attacker = PdPhantomNumberOfProp(base, attacker_prop);
    const bool ours = attacker == 0 || (attacker >= 8 && pd::chr::RunsSimulants(base));
    if (victim >= 0 && attacker >= 0 && victim != attacker && ours && ph::g_rules.punch_blast != 0) {
      ph::g_blasts.push_back({attacker, victim});
    }
  }
  return damage;
}

// chr_damage is sending a player hit (PdSlowHitSend, on the shooter's PC; r3/r4 = the
// attacker's and victim's numbers): an Exorcise hit on the ghost goes marked, as "disarm +
// blur code 0" (as the Swap Mine's and the sniper's marked hits; they are told apart by the
// weapon the attacker holds, which every PC sees). True if it was one.
bool PdPhantomHitSend(uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code, uint32_t r3, uint32_t r4) {
  namespace ph = pd::phantom;
  if (!gset || base[gset] != ph::kWeapon || base[gset + 3] != 1) return false;
  if (ph::g_watch.ghost < 0 || int(r4) != ph::g_watch.ghost) return false;
  *disarm = 1;
  *blur_code = 0;
  REXLOG_INFO("[phantom] Exorcise: marked hit sent, {} banishes {}", PdSwapName(base, int(r3)),
              PdSwapName(base, int(r4)));
  return true;
}

// The player-hit function's entry (PdSlowHitEntry; every PC replays every hit there): the
// marked Exorcise hit ("disarm + blur code 0" from a Phantom holder; a Phantom holder cannot
// punch) has its disarm cleared on every PC, and the ghost's PC (its player, or on the host
// its simulant) queues the ghost's death, the kill the shooter's. True if it was one.
bool PdPhantomHitEntry(uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4) {
  namespace ph = pd::phantom;
  if (*disarm != 1 || base[sp + 87] != 0 || !ph::Holds(base, int(r3), ph::kWeapon)) return false;
  *disarm = 0;
  const bool mine = r4 == 0 && ph::g_ghost.on;
  const bool bot = r4 >= 8 && r4 < 16 && pd::chr::RunsSimulants(base) && ph::g_bots[r4 - 8].ghost.on;
  if (mine || bot) {
    ph::g_exorcised.push_back({int(r3), int(r4)});
    REXLOG_INFO("[phantom] Exorcise: {} banished by {}", PdSwapName(base, int(r4)), PdSwapName(base, int(r3)));
  }
  return true;
}

// chr_damage_by_explosion's entry (r3 = the chr): the ghost takes no harm from explosions.
// It runs on the PC that owns the explosion; every PC knows who the ghost is.
bool PdPhantomBlastImmune(const uint8_t* base, uint32_t chr) {
  namespace ph = pd::phantom;
  if (ph::g_watch.ghost < 0) return false;
  if (PdPhantomNumberOfChr(base, chr) != ph::g_watch.ghost) return false;
  return true;
}

// chr_get_cloak_alpha's result for `chr` (main.cpp's cloak hook chain): the ghost is always
// partly see-through (pd_phantom_cloak), whatever it does.
// The ghost is cloaked for real (the Chameleon's cloak device: PdHookChamCloak), as only a
// cloaked body is drawn see-through; its alpha is then this steady value instead of the
// cloak's shimmer (1-20, nearly invisible).
int32_t PdPhantomAlpha(const uint8_t* base, uint32_t chr, int32_t alpha) {
  namespace ph = pd::phantom;
  if (ph::g_watch.ghost < 0 || ph::g_rules.cloak <= 0) return alpha;
  if (PdPhantomNumberOfChr(base, chr) != ph::g_watch.ghost) return alpha;
  return std::max(1, 255 * (100 - ph::g_rules.cloak) / 100);
}

// Whether explosion `exp` is the Phantom's: the orb's burst (pd_phantom.h, "The orb's end"),
// whoever made it, or a ghost's punch blast (the rules' type, owned by the ghost or the last
// one). Every PC draws every explosion, with its owner as the explosion's message gave it.
bool PdPhantomOwnsExplosion(const uint8_t* base, uint32_t exp) {
  namespace ph = pd::phantom;
  if (!exp) return false;
  if (base[exp + ph::kExplosionType] == ph::kImpactType) return true;
  if (ph::g_last_ghost < 0 || ph::g_rules.punch_blast == 0) return false;
  const int owner = pd::chr::MpNumberOfChrIndex(base, int8_t(base[exp + ph::kExplosionOwner]));
  if (base[exp + ph::kExplosionType] != ph::g_rules.punch_blast) return false;
  if (owner < 0) {
    // Made on another PC: its message doesn't give the owner here. A blast of this type next
    // to the ghost is the ghost's.
    namespace pl = pd::player;
    const uint32_t eprop = pl::LoadU32(base, exp);  // explosion->prop
    const uint32_t gprop = PdSwapPropOf(base, ph::g_watch.ghost >= 0 ? ph::g_watch.ghost : ph::g_last_ghost);
    if (!eprop || !gprop) return false;
    const pl::Vec e = pl::LoadVec(base, eprop + pl::kPropPos), g = pl::LoadVec(base, gprop + pl::kPropPos);
    const float dx = e.x - g.x, dy = e.y - g.y, dz = e.z - g.z;
    return dx * dx + dy * dy + dz * dz <= 250.0f * 250.0f;
  }
  return owner == ph::g_last_ghost || owner == ph::g_watch.ghost;
}

// explosion_render's colour word (`colour`, RGBA) for explosion `exp`. The Phantom's are drawn
// from the cyan fire (PdPhantomFireTable) in their own colours; without its files, they are
// tinted pale cyan instead (the orange fire turns green-cyan).
uint32_t PdPhantomBlastColour(const uint8_t* base, uint32_t exp, uint32_t colour) {
  namespace ph = pd::phantom;
  if (ph::g_fire_table || colour != 0xFFFFFFFF) return colour;  // night vision and the like keep theirs
  if (!PdPhantomOwnsExplosion(base, exp)) return colour;
  return ph::kBlastColour;
}

// Asks for the cyan fire's 50 textures (pd_phantom.h, "Cyan fire"): tex_request loads one that
// isn't loaded (served from the override folder), and keeps a loaded one.
void PdPhantomWantFire(PPCContext& ctx, uint8_t* base) {
  namespace ph = pd::phantom;
  if (!ph::g_fire_table) return;
  const uint32_t records = pd::player::LoadU32(base, pd::fileoverride::kTextureRecords);
  for (uint32_t i = 0; i < ph::kFireFrames; ++i) {
    // The renderer scales an N64 texture's coordinates by its record's N64 size (+12 width,
    // +16 height): a slot keeps its own (a small one: the fire tiled many times over) unless
    // it takes its donor frame's. (The slot file gives the size and look, not this.)
    if (records) {
      const uint32_t slot = records + ph::FireSlot(i) * 52, donor = records + (ph::kFireFirstTexture + i) * 52;
      pd::player::StoreU32(base, slot + 12, pd::player::LoadU32(base, donor + 12));
      pd::player::StoreU32(base, slot + 16, pd::player::LoadU32(base, donor + 16));
    }
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x400;
    call.r3.u64 = ph::kTexManager;
    call.r4.u64 = ph::FireSlot(i);
    sub_82263688(call, base);  // tex_request
  }
}

// explosion_render's fire table (`table`, just loaded from pd_phantom.h kFireTablePointer) for
// explosion `exp`: the Phantom's take our cyan frames (asked for again for each new one).
uint32_t PdPhantomFireTable(PPCContext& ctx, uint8_t* base, uint32_t exp, uint32_t table) {
  namespace ph = pd::phantom;
  // The gas's burst is green (pd_gas.h).
  if (exp && base[exp + ph::kExplosionType] == pd::gas::kBlastRow) {
    PdGasShapeFire(base, exp);
    if (pd::gas::g_fire_table) return pd::gas::g_fire_table;
  }
  if (!ph::g_fire_table || !PdPhantomOwnsExplosion(base, exp)) return table;
  // A new explosion: its slot (the game has 6, reused) wasn't drawn a moment ago.
  static std::map<uint32_t, uint32_t> last_drawn;  // explosion slot -> level frame
  const uint32_t frame = pd::player::LoadU32(base, pd::player::kLevelFrames);
  const auto it = last_drawn.find(exp);
  const bool fresh = it == last_drawn.end() || frame < it->second || frame > it->second + 3;
  last_drawn[exp] = frame;
  if (fresh) PdPhantomWantFire(ctx, base);
  return ph::g_fire_table;
}

// The radar (PdHookChamRadar: `chr` the player it is about to skip for being cloaked): the
// ghost always shows.
bool PdPhantomOnRadar(const uint8_t* base, uint32_t chr) {
  namespace ph = pd::phantom;
  return ph::g_watch.ghost >= 0 && PdPhantomNumberOfChr(base, chr) == ph::g_watch.ghost;
}

// mpstats_record_death's entry (every PC, every death; chr indexes): queued for the tick.
void PdPhantomDeathRecord(uint8_t* base, int32_t attacker, int32_t victim) {
  (void)base;
  pd::phantom::g_deaths.push_back({attacker, victim});
}

namespace {

// An explosion of `type` at `at` (rooms from `rooms_prop`), owned by `owner` (this PC's
// numbering) for the credit; `source_id` = a prop's sync id whose copies go with it on the
// other PCs (-1 = none). As PdSwapExplode. False if no explosion slot was free.
bool PdPhantomExplode(PPCContext& ctx, uint8_t* base, const pd::player::Vec& at, uint32_t rooms_prop, uint32_t type,
                      int owner, int32_t source_id) {
  namespace pl = pd::player;
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  pl::StoreVec(base, scratch, at);
  for (int i = 0; i < 8; ++i) {
    pl::StoreS16(base, scratch + 16 + uint32_t(i) * 2, pl::LoadS16(base, rooms_prop + pd::phantom::kPropRooms + uint32_t(i) * 2));
  }
  pl::StoreS16(base, scratch + 32, -1);
  if (pl::LoadS16(base, scratch + 16) < 0) return false;  // in no room: the game would refuse
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  call.r3.u64 = 0;
  call.r4.u64 = scratch;
  call.r5.u64 = scratch + 16;
  call.r6.u64 = type;
  call.r7.u64 = uint64_t(int64_t(pd::chr::ChrIndexOfMpNumber(base, owner)));
  call.r8.u64 = 0;
  call.r9.u64 = uint64_t(int64_t(source_id));
  call.r10.u64 = 0;
  sub_8214A048(call, base);  // explosion_create_complex
  return call.r3.u32 != 0;
}

constexpr uint32_t kPhantomPopType = pd::phantom::kImpactType;  // the harmless cyan burst
// The source sync id of an explosion that comes from no prop: the receiving PCs delete every
// prop with the id the message names (sub_821FA840 doesn't skip -1), so a value no prop has.
constexpr int32_t kPhantomNoSource = -2;

// Orb `o` is used: its copy here goes, and (with its sync id) everyone's with a harmless pop.
void PdPhantomPopOrb(PPCContext& ctx, uint8_t* base, pd::phantom::Orb& o, const char* why) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  if (o.popped || !ph::OrbLive(base, o)) return;
  const int32_t id = int32_t(pl::LoadU32(base, o.prop + ph::kPropSyncId));
  bool sent = false;
  if (id != -1) sent = PdPhantomExplode(ctx, base, pl::LoadVec(base, o.prop + pl::kPropPos), o.prop, kPhantomPopType, 0, id);
  ph::DeleteOrbCopy(base, o);
  o.popped = true;
  REXLOG_INFO("[phantom] orb {:08X} of {} used ({}){}", o.obj, PdSwapName(base, o.owner), why,
              sent ? "" : ": only this PC's copy deleted");
}

// The game's inventory calls on this PC's player (its turn of the player tick).
void PdPhantomGive(PPCContext& ctx, uint8_t* base, uint8_t weapon) {
  PPCContext call = ctx;
  call.r3.u64 = weapon;
  sub_82107108(call, base);  // inv_give_single_weapon
}
void PdPhantomEquip(PPCContext& ctx, uint8_t* base, uint8_t weapon) {
  PPCContext call = ctx;
  call.r3.u64 = weapon;
  sub_82172258(call, base);  // bgun_equip_weapon
}
void PdPhantomRemove(PPCContext& ctx, uint8_t* base, uint8_t weapon) {
  PPCContext call = ctx;
  call.r3.u64 = weapon;
  sub_82107298(call, base);  // inv_remove_item_by_num
}

// The game's simulant inventory calls (the host's).
void PdPhantomBotGive(PPCContext& ctx, uint8_t* base, uint32_t chr) {
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x400;
  call.r3.u64 = chr;
  call.r4.u64 = pd::phantom::kHands;
  sub_820CB078(call, base);  // botinv_give_single_weapon(chr, weapon)
}
void PdPhantomBotSwitch(PPCContext& ctx, uint8_t* base, uint32_t chr, uint8_t weapon) {
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x400;
  call.r3.u64 = chr;
  call.r4.u64 = weapon;
  call.r5.u64 = 0;
  sub_820CBC58(call, base);  // botinv_switch_to_weapon(chr, weapon, function)
}
void PdPhantomBotRemove(PPCContext& ctx, uint8_t* base, uint32_t chr) {
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x400;
  call.r3.u64 = chr;
  call.r4.u64 = pd::phantom::kHands;
  sub_820CAF98(call, base);  // botinv_remove_item(chr, weapon)
}

// Gives `chr` a shield of `amount` (chr_set_shield sub_821169C0: r3 chr, f1 amount).
void PdPhantomShield(PPCContext& ctx, uint8_t* base, uint32_t chr, float amount) {
  if (!chr || amount <= 0.0f) return;
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x600;
  call.r3.u64 = chr;
  call.f1.f64 = amount;
  sub_821169C0(call, base);  // chr_set_shield
}

// The ghost's clock ran out: `chr` dies, the kill going to `applier` (chr_damage_by_dizziness,
// which skips the shield, with the applier's prop as the attacker, the Hands as the weapon).
void PdPhantomTimeUp(PPCContext& ctx, uint8_t* base, uint32_t chr, int applier) {
  namespace pl = pd::player;
  if (!chr) return;
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  pl::StoreVec(base, scratch, {0.0f, 0.0f, 0.0f});
  SetGuestU32(base, scratch + 16, uint32_t(pd::phantom::kHands) << 24);  // gset {the Hands, 0, 0, primary}
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  call.r3.u64 = chr;
  call.f1.f64 = 100.0;
  call.r5.u64 = scratch;
  call.r6.u64 = scratch + 16;
  call.r7.u64 = applier >= 0 ? PdSwapPropOf(base, applier) : 0;
  pd::phantom::g_dying = true;
  sub_8212DD90(call, base);  // chr_damage_by_dizziness
  pd::phantom::g_dying = false;
}

// The mp config of chr slot `slot` (as mpstats_record_death finds it: players 216 bytes each at
// 0x82641950, simulants 116 bytes each at 0x826414F8). Its kill counts are u16s at +36, one for
// each victim slot.
uint32_t PdPhantomConfigOfSlot(int slot) {
  if (slot < 0) return 0;
  return slot < 8 ? 0x82641950 + uint32_t(slot) * 216 : 0x826414F8 + uint32_t(slot - 8) * 116;
}
int PdPhantomSlotOfChrIndex(PPCContext& ctx, uint8_t* base, int32_t index) {
  if (index < 0) return -1;
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x400;
  call.r3.u64 = uint64_t(int64_t(index));
  sub_821CF188(call, base);  // the chr index's mp slot
  return int32_t(call.r3.u32);
}

// The deaths this PC heard of: the ghost's souls (every PC counts them the same way).
void PdPhantomDeathsTick(PPCContext& ctx, uint8_t* base) {
  namespace ph = pd::phantom;
  std::vector<ph::Death> deaths;
  deaths.swap(ph::g_deaths);
  for (const ph::Death& d : deaths) {
    const int a = d.attacker >= 0 ? pd::chr::MpNumberOfChrIndex(base, d.attacker) : -1;
    const int v = d.victim >= 0 ? pd::chr::MpNumberOfChrIndex(base, d.victim) : -1;
    const int ghost = ph::g_watch.ghost;
    if (ghost < 0 || a != ghost || v < 0 || v == a) continue;
    ++ph::g_watch.souls;
    ph::g_watch.bonus60 += ph::g_rules.soul_time * 60.0f;
    const bool last = ph::g_watch.souls >= ph::g_rules.souls;
    REXLOG_INFO("[phantom] soul {}/{} for {}: {}{}", ph::g_watch.souls, ph::g_rules.souls, PdSwapName(base, ghost),
                PdSwapName(base, v), last ? " (the last: the next ghost)" : "");
    // The ghost's own PC: more time, a note.
    if (ghost == 0 && ph::g_ghost.on) {
      ph::g_ghost.left60 += ph::g_rules.soul_time * 60.0f;
      ph::Note("SOUL " + std::to_string(ph::g_watch.souls) + "/" + std::to_string(ph::g_rules.souls) + ": " +
               PdSwapName(base, v));
    } else if (ghost >= 8 && ph::g_bots[ghost - 8].ghost.on) {
      ph::g_bots[ghost - 8].ghost.left60 += ph::g_rules.soul_time * 60.0f;
    }
    // The applier gets a kill too (pd_phantom_applier_kills): each PC adds it to its own copy
    // of the kill counts, as mpstats_record_death does for the kill itself.
    const int applier = ph::g_watch.applier;
    if (ph::g_rules.applier_kills && applier >= 0 && applier != v && applier != ghost) {
      const int aslot = PdPhantomSlotOfChrIndex(ctx, base, pd::chr::ChrIndexOfMpNumber(base, applier));
      const int vslot = PdPhantomSlotOfChrIndex(ctx, base, d.victim);
      const uint32_t config = PdPhantomConfigOfSlot(aslot);
      if (config && vslot >= 0 && vslot < 16) {
        const uint32_t at = config + 36 + uint32_t(vslot) * 2;
        pd::player::StoreS16(base, at, int16_t(pd::player::LoadS16(base, at) + 1));
        REXLOG_INFO("[phantom] {} gets a kill of {} too (the applier; now {} of them)", PdSwapName(base, applier),
                    PdSwapName(base, v), pd::player::LoadS16(base, at));
      }
    }
    // The last soul is the next ghost, as soon as it is alive again (its PC: its player, or
    // on the host its simulant).
    if (last) {
      ph::g_heir = v;
      ph::g_heir_of = ghost;
      ph::g_heir_left60 = ph::kHeirWait60;
      ph::g_pending_applier[v] = ghost;
      if (v == 0 || (v >= 8 && pd::chr::RunsSimulants(base))) PdPhantomHaunted(v, ghost, true, "the last soul");
    }
  }
}

// The orbs and the bodies this PC decides for: an orb stuck in one makes it the ghost (when
// there is none); an orb of ours that came to rest anywhere else fizzles.
void PdPhantomOrbsTick(PPCContext& ctx, uint8_t* base, uint32_t me) {
  namespace ph = pd::phantom;
  std::vector<PdPhantomBody> bodies = PdPhantomBodies(base, me);
  const bool host = pd::chr::RunsSimulants(base);
  const auto ours = [&](int owner) { return owner == 0 || (host && owner >= 8); };
  for (ph::Orb& o : ph::g_orbs) {
    if (o.popped || !ph::OrbLive(base, o)) continue;
    const uint32_t stuck = ph::StuckIn(base, o);
    if (stuck) {
      for (PdPhantomBody& b : bodies) {
        if (stuck != b.prop || o.owner == b.n) continue;
        const bool take = b.can_take && ph::NoGhostNorHeir();
        if (take) PdPhantomHaunted(b.n, o.owner, false, "an orb");
        b.can_take = false;
        PdPhantomPopOrb(ctx, base, o, take ? "stuck in its victim" : "there is a ghost (or its heir) already");
      }
      continue;
    }
    if (!o.hit && o.still_frames < ph::kStillFrames) continue;  // in flight
    if (ours(o.owner)) PdPhantomPopOrb(ctx, base, o, "it hit no one");
  }
}

// This PC's player becomes the ghost.
void PdPhantomBecome(PPCContext& ctx, uint8_t* base, uint32_t me, const pd::phantom::Start& s) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  int8_t prev = int8_t(base[me + ph::kPlayerWeapon]);
  if (prev == int8_t(ph::kHands) || prev <= 0) prev = 1;  // unarmed
  PdPhantomGive(ctx, base, ph::kHands);
  PdPhantomEquip(ctx, base, ph::kHands);
  ph::g_ghost = {};
  ph::g_ghost.on = true;
  ph::g_ghost.applier = s.applier;
  ph::g_ghost.left60 = ph::g_rules.time * 60.0f;
  ph::g_ghost.prev_weapon = prev;
  ph::g_remove_hands = false;
  ph::g_cure_due = false;
  const uint32_t prop = pl::PropOf(base, me);
  PdPhantomShield(ctx, base, prop ? GuestU32(base, prop + 4) : 0, ph::g_rules.shield);
  ph::Note(s.applier == 0 ? std::string("You haunted yourself!")
                          : "Haunted by " + (s.applier >= 0 ? PdSwapName(base, s.applier) : std::string("the dead")) + "!");
  REXLOG_INFO("[phantom] we are the ghost ({}; applier {}): {:.0f} s, weapon {} kept for later", s.why,
              s.applier >= 0 ? PdSwapName(base, s.applier) : "nobody", ph::g_rules.time, int(prev));
}

// The simulants' ghosts (the host's), once a frame.
void PdPhantomBotsTick(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace ph = pd::phantom;
  for (int n = 8; n < 16; ++n) {
    ph::BotGhost& b = ph::g_bots[n - 8];
    const uint32_t chr = pd::chr::ChrOfMpNumber(base, n);
    if (!chr || !pd::chr::IsLiveChr(base, chr)) {
      if (b.ghost.on || b.start.due) b = {};
      continue;
    }
    const bool alive = PdPhantomAlive(base, n);
    if (b.start.due && (alive || !b.start.on_respawn)) {
      const ph::Start s = b.start;
      b.start = {};
      if (alive && !b.ghost.on) {
        PdPhantomBotGive(ctx, base, chr);
        PdPhantomBotSwitch(ctx, base, chr, ph::kHands);
        b.ghost = {};
        b.ghost.on = true;
        b.ghost.applier = s.applier;
        b.ghost.left60 = ph::g_rules.time * 60.0f;
        PdPhantomShield(ctx, base, chr, ph::g_rules.shield);
        REXLOG_INFO("[phantom] {} is the ghost ({}; applier {})", PdSwapName(base, n), s.why,
                    s.applier >= 0 ? PdSwapName(base, s.applier) : "nobody");
      }
    }
    if (!b.ghost.on) continue;
    ++b.ghost.frames;
    if (!alive) {
      b.ghost = {};
      REXLOG_INFO("[phantom] {}'s ghost ends: it died", PdSwapName(base, n));
      continue;
    }
    const bool cured = ph::g_watch.ghost == n && ph::g_watch.souls >= ph::g_rules.souls;
    b.ghost.left60 -= dt60;
    if (cured) {
      b.ghost = {};
      PdPhantomBotRemove(ctx, base, chr);
      PdPhantomBotSwitch(ctx, base, chr, 1);  // its weapon choice picks its best again
      REXLOG_INFO("[phantom] {} is cured", PdSwapName(base, n));
    } else if (b.ghost.left60 <= 0.0f) {
      const int applier = b.ghost.applier;
      b.ghost = {};
      PdPhantomBotRemove(ctx, base, chr);  // so the Hands aren't dropped
      PdPhantomBotSwitch(ctx, base, chr, 1);
      PdPhantomTimeUp(ctx, base, chr, applier);
      REXLOG_INFO("[phantom] {}'s time is up: it dies, the kill {}'s", PdSwapName(base, n),
                  applier >= 0 ? PdSwapName(base, applier) : "nobody");
    } else if (!ph::BotHolds(base, n, ph::kHands)) {
      PdPhantomBotGive(ctx, base, chr);  // (does nothing if it still has them)
      PdPhantomBotSwitch(ctx, base, chr, ph::kHands);
    }
  }
}

// Loose Wraith Hands (dropped by a simulant that died with them some other way) are deleted on
// every PC: the props list at g_Vars+1376 (next at +32), a weapon prop with no parent whose
// object is the Hands.
void PdPhantomSweepHands(uint8_t* base) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  constexpr uint32_t kPropList = 0x82648BF8 + 1376, kPropNext = 32;
  uint32_t prop = pl::LoadU32(base, kPropList);
  for (int i = 0; prop && i < 4000; ++i, prop = pl::LoadU32(base, prop + kPropNext)) {
    if (base[prop] != 4 || pl::LoadU32(base, prop + ph::kPropParent) != 0) continue;
    const uint32_t obj = pl::LoadU32(base, prop + ph::kPropObj);
    if (!obj || base[obj + ph::kObjWeaponNum] != ph::kHands) continue;
    const uint32_t hidden = pl::LoadU32(base, obj + ph::kObjHidden);
    if (hidden & ph::kHiddenDeleting) continue;
    pl::StoreU32(base, obj + ph::kObjHidden, hidden | ph::kHiddenDeleting);
    REXLOG_INFO("[phantom] loose Wraith Hands ({:08X}) deleted", obj);
  }
}

}  // namespace

void PdPhantomOutOfObjects(PPCContext& ctx, uint8_t* base, uint32_t me);  // (below)
bool PdPhantomStep(PPCContext& ctx, uint8_t* base, uint32_t me);          // (below)

// This PC's player's turn of the player tick (PdTestPlayerTick): deaths, orbs, the ghost.
void PdPhantomPlayerTick(PPCContext& ctx, uint8_t* base) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  const uint32_t me = pl::Player(base, 0);
  if (!me || GuestU32(base, kGVarsMpRunning) == 0) return;
  const float dt60 = ph::g_dt60;  // not this tick's clock: it is scaled for the ghost's speed
  const bool alive = PdPhantomAlive(base, 0);
  PdPhantomDeathsTick(ctx, base);
  PdPhantomOrbsTick(ctx, base, me);
  if (pd::chr::RunsSimulants(base)) PdPhantomBotsTick(ctx, base, dt60);
  if (pl::LoadU32(base, pl::kLevelFrames) % 30 == 0) PdPhantomSweepHands(base);

  // Exorcised (a marked hit reached this PC: PdPhantomHitEntry): this PC's ghost dies at
  // once, past its shield, the kill the shooter's.
  {
    std::vector<ph::Blast> exorcised;
    exorcised.swap(ph::g_exorcised);
    for (const ph::Blast& e : exorcised) {
      if (e.victim == 0 && ph::g_ghost.on && alive) {
        ph::g_ghost = {};
        ph::g_remove_hands = true;
        const uint32_t prop = pl::PropOf(base, me);
        PdPhantomTimeUp(ctx, base, prop ? GuestU32(base, prop + 4) : 0, e.attacker);
        REXLOG_INFO("[phantom] we are banished by {}", PdSwapName(base, e.attacker));
      } else if (e.victim >= 8 && e.victim < 16 && ph::g_bots[e.victim - 8].ghost.on) {
        const uint32_t chr = pd::chr::ChrOfMpNumber(base, e.victim);
        ph::g_bots[e.victim - 8].ghost = {};
        PdPhantomBotRemove(ctx, base, chr);  // so the Hands aren't dropped
        PdPhantomBotSwitch(ctx, base, chr, 1);
        PdPhantomTimeUp(ctx, base, chr, e.attacker);
        REXLOG_INFO("[phantom] {} is banished by {}", PdSwapName(base, e.victim), PdSwapName(base, e.attacker));
      }
    }
  }

  // Becoming the ghost (an orb: at once; the last soul: once alive again).
  if (ph::g_start.due && (alive || !ph::g_start.on_respawn)) {
    const ph::Start s = ph::g_start;
    ph::g_start = {};
    if (alive && !ph::g_ghost.on) PdPhantomBecome(ctx, base, me, s);
  }

  if (ph::g_ghost.on) {
    ++ph::g_ghost.frames;
    const bool cured = ph::g_watch.ghost == 0 && ph::g_watch.souls >= ph::g_rules.souls;
    if (!alive) {
      // Shot dead (or Exorcised): the ghost ends; the Hands go with the inventory.
      REXLOG_INFO("[phantom] our ghost ends: we died");
      ph::g_ghost = {};
      ph::g_remove_hands = true;
    } else if (cured || ph::g_cure_due) {
      const int8_t back = ph::g_ghost.prev_weapon;
      REXLOG_INFO("[phantom] we are {}: weapon {} back", cured ? "cured" : "no longer the ghost", int(back));
      if (cured) ph::Note("CURED!");
      ph::g_ghost = {};
      ph::g_cure_due = false;
      ph::g_remove_hands = true;
      PdPhantomEquip(ctx, base, uint8_t(back));
      // Cured inside a door or an object (the ghost walks through them), where a living
      // player would be stuck: out to the nearest spot with room (the Swap Mine's search).
      PdPhantomOutOfObjects(ctx, base, me);
    } else {
      ph::g_ghost.left60 -= dt60;
      ph::g_ghost.step_wait60 = std::max(0.0f, ph::g_ghost.step_wait60 - dt60);
      if (ph::g_step_pressed && ph::g_rules.step > 0 && ph::g_ghost.step_wait60 <= 0.0f &&
          PdPhantomStep(ctx, base, me)) {
        ph::g_ghost.step_wait60 = ph::g_rules.step_cooldown * 60.0f;
      }
      if (ph::g_ghost.left60 <= 0.0f) {
        const int applier = ph::g_ghost.applier;
        REXLOG_INFO("[phantom] our time is up: we die, the kill {}'s", applier >= 0 ? PdSwapName(base, applier) : "nobody");
        ph::g_ghost = {};
        ph::g_remove_hands = true;
        const uint32_t prop = pl::PropOf(base, me);
        PdPhantomTimeUp(ctx, base, prop ? GuestU32(base, prop + 4) : 0, applier);
      } else if (base[me + ph::kPlayerWeapon] != ph::kHands && base[me + ph::kPlayerSwitchTo] != ph::kHands) {
        // The Hands can't be put away (nor lost: given again if they were).
        PdPhantomGive(ctx, base, ph::kHands);
        PdPhantomEquip(ctx, base, ph::kHands);
      }
    }
  }
  ph::g_step_pressed = false;  // a press while it can't step is dropped
  ph::g_speed_factor = ph::g_ghost.on && alive ? float(ph::g_rules.speed) / 100.0f : 1.0f;
  ph::g_hud_step = ph::g_ghost.on && ph::g_rules.step > 0 ? ph::g_ghost.step_wait60 / 60.0f : -1.0f;


  // The Hands leave the inventory once out of the hands (or the player is dead).
  if (ph::g_remove_hands && !ph::g_ghost.on && (!alive || base[me + ph::kPlayerWeapon] != ph::kHands)) {
    ph::g_remove_hands = false;
    PdPhantomRemove(ctx, base, ph::kHands);
    REXLOG_INFO("[phantom] the Hands left the inventory");
  }

  // The blasts of the ghost's punches that landed (this PC's player's, or its simulants').
  std::vector<ph::Blast> blasts;
  blasts.swap(ph::g_blasts);
  for (const ph::Blast& b : blasts) {
    const uint32_t prop = PdSwapPropOf(base, b.victim);
    if (!prop || !PdPhantomAlive(base, b.victim)) continue;
    pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
    if (b.victim < 8) at.y -= 60.0f;  // a player's prop is at eye height: the chest
    const bool made = PdPhantomExplode(ctx, base, at, prop, ph::g_rules.punch_blast, b.attacker, kPhantomNoSource);
    REXLOG_INFO("[phantom] {}'s punch on {}: blast {}{}", PdSwapName(base, b.attacker), PdSwapName(base, b.victim),
                ph::g_rules.punch_blast, made ? "" : " REFUSED");
  }
}

// bwalk_try_delta_nopush's entry (sub_82102520; r7 = checktypes, the collision types a move of
// the current player is tested against): this PC's ghost (pd_phantom_pass_doors) isn't stopped
// by doors, windows or objects (pd_phantom.h kWalkPassTypes), only by the level's walls and
// the bodies. A closed door is walked through, not opened. Doors and windows sit on the
// portals between rooms, so the rooms the walk finds stay right.
uint32_t PdPhantomWalkTypes(uint8_t* base, uint32_t types) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  if (!ph::g_ghost.on || !ph::g_rules.pass_doors) return types;
  const uint32_t me = pl::Player(base, 0);
  if (!me || GuestU32(base, kGVarsCurrentPlayer) != me) return types;
  return types & ~ph::kWalkPassTypes;
}

// This PC's player (just cured) inside a door or an object: moved to the nearest spot with room
// for a standing player (PdSwapFindSpot), if there is one.
void PdPhantomOutOfObjects(PPCContext& ctx, uint8_t* base, uint32_t me) {
  namespace pl = pd::player;
  const uint32_t prop = pl::PropOf(base, me);
  if (!prop) return;
  const pl::Vec eye = pl::LoadVec(base, prop + pl::kPropPos);
  const pl::Vec feet{eye.x, pl::LoadF32(base, me + pl::kManGround), eye.z};
  if (PdSwapSpaceClear(ctx, base, feet, kSwapInsideReach)) return;
  const pl::Vec chest{feet.x, feet.y + pd::swap::kChestHeight, feet.z};
  pl::Vec spot;
  const bool found = PdSwapFindSpot(ctx, base, feet, chest, kSwapSpotReach, &spot);
  const bool moved = found && TestTeleport(ctx, base, me, {spot.x, spot.y + pd::swap::kChestHeight, spot.z},
                                           pl::LoadF32(base, me + pl::kTheta), pl::LoadS16(base, prop + pd::phantom::kPropRooms),
                                           &spot.y);
  REXLOG_INFO("[phantom] cured inside something at {:.0f} {:.0f} {:.0f}: {}", feet.x, feet.y, feet.z,
              moved ? fmt::format("out to {:.0f} {:.0f} {:.0f}", spot.x, spot.y, spot.z) : std::string("no room near, stays"));
}

// The ghost's phase step (pd_phantom.h, "The phase step"), from this PC's player's tick: the
// player moves pd_phantom_step units straight ahead (where it faces, level), through whatever
// is there, onto a floor near its feet's height with room for a standing player; if there is
// none that far, a little shorter, down to half. The move is the Swap Mine's (TestTeleport:
// the player's position, rooms and floor; the other PCs see it move as any movement). True if
// it moved.
bool PdPhantomStep(PPCContext& ctx, uint8_t* base, uint32_t me) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  const uint32_t prop = pl::PropOf(base, me);
  if (!prop) return false;
  const pl::Vec eye = pl::LoadVec(base, prop + pl::kPropPos);
  const pl::Vec feet{eye.x, pl::LoadF32(base, me + pl::kManGround), eye.z};
  const float theta = pl::LoadF32(base, me + pl::kTheta);  // degrees: 0 = +z, 90 = -x
  const float rad = theta * 0.017453293f;
  const float dx = -std::sin(rad), dz = std::cos(rad);
  for (int i = 0; i < ph::kStepTries; ++i) {
    const float frac = 1.0f - (1.0f - ph::kStepShortest) * float(i) / float(ph::kStepTries - 1);
    const float dist = float(ph::g_rules.step) * frac;
    // The floor under the spot, looked for from a step above the feet (so a floor over the
    // head, an upper storey, isn't taken).
    const pl::Vec at{feet.x + dx * dist, feet.y + ph::kStepUp, feet.z + dz * dist};
    const TestGround g = TestFindGround(ctx, base, at, 0, 0);
    if (g.room <= 0 || g.ground > feet.y + ph::kStepUp || g.ground < feet.y - ph::kStepDown) continue;
    const pl::Vec spot{at.x, g.ground, at.z};
    if (!PdSwapSpaceClear(ctx, base, spot, kSwapSpotReach)) continue;
    float landed = spot.y;
    const bool moved = TestTeleport(ctx, base, me, {spot.x, spot.y + pd::swap::kChestHeight, spot.z}, theta, g.room,
                                    &landed);
    REXLOG_INFO("[phantom] phase step {:.0f} units: from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f} (room {}){}", dist,
                feet.x, feet.y, feet.z, spot.x, spot.y, spot.z, g.room, moved ? "" : " FAILED");
    if (moved) ph::Note("PHASE", 1.0f);
    return moved;
  }
  REXLOG_INFO("[phantom] phase step: no floor with room ahead of {:.0f} {:.0f} {:.0f} (theta {:.0f})", feet.x, feet.y,
              feet.z, theta);
  return false;
}

// botinv_tick's entry (sub_820CC318, r3 = the chr; the host): a simulant ghost skips its weapon
// choice, so it keeps the Hands in its hands. True = skip.
bool PdPhantomBotInvLocked(const uint8_t* base, uint32_t chr) {
  namespace ph = pd::phantom;
  if (std::none_of(std::begin(ph::g_bots), std::end(ph::g_bots), [](const ph::BotGhost& b) { return b.ghost.on; })) {
    return false;
  }
  const int n = PdPhantomNumberOfChr(base, chr);
  return n >= 8 && n < 16 && ph::g_bots[n - 8].ghost.on;
}

// The death drop (sub_82221C10's loop over the weapons, at 0x82221C94; r31 = the weapon): the
// Wraith Hands are never dropped (they would lie there as a pickup).
bool PdPhantomNoDrop(uint32_t weapon) { return weapon == pd::phantom::kHands; }

// ---- Custom weapons (pd_custom_weapons.h) ----------------------------------------

// Makes the custom weapons once, the first time the game thread gets here.
void PdCustomInstall(uint8_t* base) {
  if (pd::custom::g_installed) return;
  auto* memory = rex::system::kernel_state()->memory();
  pd::custom::Install(base, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  // The Slow Gun's own (slower) copies of the Mauler's two functions, and its own ammo type.
  pd::slow::InstallFunctions(base, pd::custom::kWeapons, pd::slow::kWeaponSlow,
                             [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  const int slow_index = pd::custom::IndexOf(pd::slow::kWeaponSlow);
  const uint32_t slow_entry =
      slow_index >= 0 && pd::custom::g_entries
          ? pd::custom::g_entries + uint32_t(slow_index) * pd::weapons::kWeaponEntrySize
          : 0;
  pd::slow::InstallAmmo(base, pd::custom::kWeapons, pd::slow::kWeaponSlow, slow_entry,
                        [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  // The Chameleon's shot (the Phoenix's damage) and its Sonar Pulse.
  pd::cham::InstallFunctions(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  // The Swap Mine's sticky Throw and its Teleport (Detonate renamed).
  pd::swap::InstallFunctions(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  // The sniper's slow, loud shot and its Thermal Imager (the same shot, another name).
  pd::sniper::InstallFunctions(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  // The Phantom's Haunt throw and Exorcise shot, and the Wraith Hands' punch.
  pd::phantom::InstallFunctions(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  if (!pd::phantom::InstallAmmo(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); })) {
    REXLOG_INFO("[phantom] no reload script of its own: the capsule vanishes as it goes in");
  }
  pd::phantom::InstallImpact(base);  // the orb's harmless cyan burst (explosion type 2)
  // The Drone's Patrol and Guard: copies of the Laptop's deploy throw (pd_drone.h).
  pd::drone::InstallFunctions(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  // Gemini's Bind and Sever: copies of the Phoenix's shot (pd_gemini.h).
  pd::gemini::InstallFunctions(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  // The Shredder's two shells: copies of the Shotgun's single shot (pd_shredder.h).
  pd::shredder::InstallFunctions(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  // The Charge Dart Rifle's functions (copies of the FarSight's shot) and its cells (pd_dart.h).
  {
    const auto dart_alloc = [memory](uint32_t size) { return memory->SystemHeapAlloc(size); };
    const int dart_index = pd::custom::IndexOf(pd::dart::kWeapon);
    pd::dart::InstallFunctions(base, pd::custom::kWeapons, dart_alloc);
    pd::dart::InstallAmmo(base, pd::custom::kWeapons,
                          dart_index >= 0 && pd::custom::g_entries
                              ? pd::custom::g_entries + uint32_t(dart_index) * pd::weapons::kWeaponEntrySize
                              : 0,
                          dart_alloc);
    REXLOG_INFO("[dart] functions: Charge Shot {:08X}, Shock Coil {:08X}", pd::dart::g_func_charge,
                pd::dart::g_func_coil);
  }
  // The Riposte's two functions: copies of the K7's shot, made single (pd_riposte.h).
  pd::riposte::InstallFunctions(base, pd::custom::kWeapons, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
  REXLOG_INFO("[riposte] functions: Pulse Shot {:08X}, Barrier {:08X}", pd::riposte::g_func_pulse, pd::riposte::g_func_riposte);
  // The PSG's two functions, and its cells with the Reaper's reload (pd_psg.h).
  {
    const auto psg_alloc = [memory](uint32_t size) { return memory->SystemHeapAlloc(size); };
    const int psg_index = pd::custom::IndexOf(pd::psg::kWeapon);
    pd::psg::InstallFunctions(base, pd::custom::kWeapons, pd::psg::kWeapon, pd::psg::kReaper, pd::psg::kTextOrb, pd::psg::kTextCollapse,
                              &pd::psg::g_func_orb, &pd::psg::g_func_collapse, psg_alloc);
    pd::psg::InstallAmmo(base, pd::custom::kWeapons, pd::psg::kWeapon, pd::psg::kReaper, pd::psg::kAmmoType,
                         psg_index >= 0 && pd::custom::g_entries
                             ? pd::custom::g_entries + uint32_t(psg_index) * pd::weapons::kWeaponEntrySize
                             : 0,
                         psg_alloc);
    REXLOG_INFO("[psg] functions: Orb {:08X}, Collapse {:08X}", pd::psg::g_func_orb, pd::psg::g_func_collapse);
    // The Thunder Fence, made in the same way on the Devastator (pd_fence.h).
    namespace fe = pd::fence;
    const int fence_index = pd::custom::IndexOf(fe::kWeapon);
    pd::psg::InstallFunctions(base, pd::custom::kWeapons, fe::kWeapon, fe::kDevastator, fe::kTextNode, fe::kTextOverload,
                              &fe::g_func_node, &fe::g_func_overload, psg_alloc);
    pd::psg::InstallAmmo(base, pd::custom::kWeapons, fe::kWeapon, fe::kDevastator, fe::kAmmoType,
                         fence_index >= 0 && pd::custom::g_entries
                             ? pd::custom::g_entries + uint32_t(fence_index) * pd::weapons::kWeaponEntrySize
                             : 0,
                         psg_alloc);
    REXLOG_INFO("[fence] functions: Node {:08X}, Overload {:08X}", fe::g_func_node, fe::g_func_overload);
    // The Scorpion, the same on the Rocket Launcher (pd_scorpion.h).
    namespace sc = pd::scorpion;
    const int scorp_index = pd::custom::IndexOf(sc::kWeapon);
    pd::psg::InstallFunctions(base, pd::custom::kWeapons, sc::kWeapon, sc::kRocketLauncher, sc::kTextSeeker, sc::kTextGuided,
                              &sc::g_func_seeker, &sc::g_func_guided, psg_alloc);
    pd::psg::InstallAmmo(base, pd::custom::kWeapons, sc::kWeapon, sc::kRocketLauncher, sc::kAmmoType,
                         scorp_index >= 0 && pd::custom::g_entries
                             ? pd::custom::g_entries + uint32_t(scorp_index) * pd::weapons::kWeaponEntrySize
                             : 0,
                         psg_alloc);
    // The pack stays in sight once it is in: the Phantom's copy of the launcher's reload script (pd_phantom.h).
    const auto ammo_of = [base](uint8_t weapon) {
      return pd::player::LoadU32(base, pd::player::LoadU32(base, pd::custom::kWeapons + weapon * 4) + pd::phantom::kDefAmmo);
    };
    const uint32_t phantoms = ammo_of(pd::phantom::kWeapon), ours = ammo_of(sc::kWeapon);
    if (phantoms && ours && ours != ammo_of(sc::kRocketLauncher)) {
      pd::player::StoreU32(base, ours + pd::phantom::kAmmoReloadScript, pd::player::LoadU32(base, phantoms + pd::phantom::kAmmoReloadScript));
    }
    REXLOG_INFO("[scorp] functions: Seeker {:08X}, Guided {:08X}", sc::g_func_seeker, sc::g_func_guided);
    // The orb launcher, made in the same way on the RC-P120 (pd_pulsar.h).
    namespace pu = pd::pulsar;
    const int pulsar_index = pd::custom::IndexOf(pu::kWeapon);
    pd::psg::InstallFunctions(base, pd::custom::kWeapons, pu::kWeapon, pu::kRcp120, pu::kTextTimed, pu::kTextProximity,
                              &pu::g_func_timed, &pu::g_func_proximity, psg_alloc);
    pd::psg::InstallAmmo(base, pd::custom::kWeapons, pu::kWeapon, pu::kRcp120, pu::kAmmoType,
                         pulsar_index >= 0 && pd::custom::g_entries
                             ? pd::custom::g_entries + uint32_t(pulsar_index) * pd::weapons::kWeaponEntrySize
                             : 0,
                         psg_alloc);
    REXLOG_INFO("[pulsar] functions: Timed {:08X}, Proximity {:08X}", pu::g_func_timed, pu::g_func_proximity);
    // The Hydra: the Callisto's shot made single, and its cells with the Callisto's reload (pd_hydra.h).
    namespace hy = pd::hydra;
    const int hydra_index = pd::custom::IndexOf(hy::kWeapon);
    hy::InstallFunctions(base, pd::custom::kWeapons, psg_alloc);
    pd::psg::InstallAmmo(base, pd::custom::kWeapons, hy::kWeapon, hy::kCallisto, hy::kAmmoType,
                         hydra_index >= 0 && pd::custom::g_entries
                             ? pd::custom::g_entries + uint32_t(hydra_index) * pd::weapons::kWeaponEntrySize
                             : 0,
                         psg_alloc);
    REXLOG_INFO("[hydra] functions: Chain Shot {:08X}, Hydra Mark {:08X}", hy::g_func_chain, hy::g_func_mark);
    // The gas weapon: the SuperDragon's body, with both its ammos (pd_gas.h).
    const int gas_index = pd::custom::IndexOf(pd::gas::kWeapon);
    pd::gas::Install(base, pd::custom::kWeapons,
                     gas_index >= 0 && pd::custom::g_entries
                         ? pd::custom::g_entries + uint32_t(gas_index) * pd::weapons::kWeaponEntrySize
                         : 0,
                     psg_alloc);
    REXLOG_INFO("[gas] functions: Gas Mine {:08X}, Igniter {:08X}, rounds {:08X}", pd::gas::g_func_mine, pd::gas::g_func_igniter, pd::gas::g_ammo_rounds);
  }
  REXLOG_INFO("[shred] functions: Ricochet {:08X}, Scatter {:08X}", pd::shredder::g_func_ricochet,
              pd::shredder::g_func_scatter);
  REXLOG_INFO("[gemini] functions: Bind {:08X}, Sever {:08X}", pd::gemini::g_func_bind, pd::gemini::g_func_sever);
  REXLOG_INFO("[drone] functions: Deploy {:08X}, Change Mode {:08X}", pd::drone::g_func_deploy, pd::drone::g_func_mode);
  {
    const auto& files = pd::fileoverride::Get().files;
    // The drone's own look, when make_drone.py's files are in the override folder.
    const bool drone_look = pd::drone::InstallModel(
        base, files.count(pd::drone::kOwnFile) && files.count(pd::drone::kOwnMesh));
    REXLOG_INFO("[drone] drawn with {}", drone_look ? "its own model (model 0x1A0 = file 0x299)" : "the CamSpy's own model");
    // The cyan fire of its explosions (pd_phantom.h, "Cyan fire"): all 50 slots, or none.
    const auto& slots = pd::fileoverride::Get().texture_slots;
    bool fire_slots = true;
    for (uint32_t i = 0; i < pd::phantom::kFireFrames; ++i) {
      fire_slots = fire_slots && slots.count(pd::phantom::FireSlot(i)) &&
                   pd::fileoverride::Get().textures.count(pd::phantom::FireSlot(i));
    }
    const bool fire = pd::phantom::InstallFire(base, fire_slots, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
    // The gas weapon's green fire (pd_gas.h): all of its slots, or none.
    bool gas_slots = true;
    for (uint32_t i = 0; i < pd::gas::kFireFrames; ++i) gas_slots = gas_slots && slots.count(pd::gas::FireSlot(i)) && pd::fileoverride::Get().textures.count(pd::gas::FireSlot(i));
    pd::gas::InstallFire(base, gas_slots, [memory](uint32_t size) { return memory->SystemHeapAlloc(size); });
    REXLOG_INFO("[gas] fire: {}", gas_slots ? "green" : "without its files");
    REXLOG_INFO("[phantom] explosions drawn {}", fire ? "in cyan fire (texture slots 0xD50-0xD83)" : "tinted (no cyan fire files)");
  }
  REXLOG_INFO("[phantom] functions: Haunt {:08X}, Exorcise {:08X}, Wraith Strike {:08X}", pd::phantom::g_func_haunt,
              pd::phantom::g_func_exorcise, pd::phantom::g_func_punch);
  // Power, fire rate and clip (pd_weapon_tuning.h): every custom weapon's own primary
  // (Chronos's charge shot too) and its own ammo definition, copied from its base
  // weapon's where it still shares them, so changing them leaves the base weapon alone.
  const auto alloc = [memory](uint32_t size) { return memory->SystemHeapAlloc(size); };
  for (const pd::custom::Weapon& w : pd::custom::kList) {
    // The Phantom's throw and the Hands' punch are their own copies already, with nothing to
    // tune (Apply writes shot timings: in a throw or a melee function those bytes are others).
    // The Drone's are throws too.
    if (w.number != pd::phantom::kWeapon && w.number != pd::phantom::kHands && w.number != pd::drone::kWeapon) {
      pd::tuning::OwnFunction(base, w.number, 0, alloc);
    }
    pd::tuning::OwnAmmo(base, w.number, alloc);
  }
  pd::tuning::OwnFunction(base, pd::slow::kWeaponSlow, 1, alloc);
  // The Demolition Bow's own bolt, when make_crossbow.py's files are in the override folder.
  {
    const auto& files = pd::fileoverride::Get().files;
    const uint32_t bow = GuestU32(base, pd::custom::kWeapons + pd::crossbow::kWeaponDetonator * 4);
    const bool own_bolt = files.count(pd::crossbow::kBoltFile) && files.count(pd::crossbow::kBoltMesh) && bow &&
                          pd::crossbow::InstallBolt(base, GuestU32(base, bow + pd::tuning::kDefFunctions));
    if (bow) pd::crossbow::NamePrimary(base, GuestU32(base, bow + pd::tuning::kDefFunctions));
    REXLOG_INFO("[xbow] bolts drawn with {}", own_bolt ? "their own model (model 0x1AC = file 0x316)" : "the crossbow's bolt model");
  }
  pd::tuning::OwnFunction(base, pd::gemini::kWeapon, 1, alloc);  // Sever
  pd::tuning::OwnFunction(base, pd::shredder::kWeapon, 1, alloc);  // Ricochet
  pd::tuning::OwnFunction(base, pd::dart::kWeapon, 1, alloc);  // Shock Coil
  pd::tuning::OwnFunction(base, pd::hydra::kWeapon, 1, alloc);  // Hydra Mark
  pd::tuning::OwnFunction(base, pd::sniper::kWeapon, 1, alloc);  // the sniper's Thermal Imager shot
  // The Swap Mine's ammo (now its own copy): a type of its own (pd_swap.h InstallAmmo).
  const int swap_index = pd::custom::IndexOf(pd::swap::kWeapon);
  pd::swap::InstallAmmo(base, pd::custom::kWeapons,
                        swap_index >= 0 && pd::custom::g_entries
                            ? pd::custom::g_entries + uint32_t(swap_index) * pd::weapons::kWeaponEntrySize
                            : 0);
  // Its name in the ammo pickup message.
  {
    const pd::custom::Weapon* w = pd::custom::Find(pd::swap::kWeapon);
    if (w) pd::swap::g_ammo_names = pd::swap::BuildAmmoNames(base, alloc, w->text_id);
  }
  // Its own model for the thrown mines as well as the pickups (when the files are there).
  pd::swap::InstallModel(base, pd::custom::kWeapons, pd::custom::OwnModelNumber(pd::swap::kWeapon));
  // The Drone's ammo (its own copy): a type of its own, and its row in the ammo pickup
  // message's names (added to the Swap Mine's copy of the table).
  const int drone_index = pd::custom::IndexOf(pd::drone::kWeapon);
  pd::drone::InstallAmmo(base, pd::custom::kWeapons,
                         drone_index >= 0 && pd::custom::g_entries
                             ? pd::custom::g_entries + uint32_t(drone_index) * pd::weapons::kWeaponEntrySize
                             : 0);
  if (pd::swap::g_ammo_names) {
    pd::swap::g_ammo_names = pd::drone::AddAmmoName(base, alloc, pd::swap::g_ammo_names);
  }
  // Gemini's twin cells: the same.
  const int gemini_index = pd::custom::IndexOf(pd::gemini::kWeapon);
  pd::gemini::InstallAmmo(base, pd::custom::kWeapons,
                          gemini_index >= 0 && pd::custom::g_entries
                              ? pd::custom::g_entries + uint32_t(gemini_index) * pd::weapons::kWeaponEntrySize
                              : 0);
  if (pd::swap::g_ammo_names) {
    pd::swap::g_ammo_names = pd::gemini::AddAmmoName(base, alloc, pd::swap::g_ammo_names);
    pd::swap::g_ammo_names = pd::dart::AddAmmoName(base, alloc, pd::swap::g_ammo_names);
    pd::swap::g_ammo_names = pd::psg::AddAmmoName(base, alloc, pd::swap::g_ammo_names, pd::psg::kAmmoType, pd::psg::kTextCells);
    pd::swap::g_ammo_names = pd::psg::AddAmmoName(base, alloc, pd::swap::g_ammo_names, pd::fence::kAmmoType, pd::fence::kTextNodes);
    pd::swap::g_ammo_names = pd::psg::AddAmmoName(base, alloc, pd::swap::g_ammo_names, pd::scorpion::kAmmoType, pd::scorpion::kTextPacks);
    pd::swap::g_ammo_names = pd::psg::AddAmmoName(base, alloc, pd::swap::g_ammo_names, pd::pulsar::kAmmoType, pd::pulsar::kTextOrbs);
    pd::swap::g_ammo_names = pd::psg::AddAmmoName(base, alloc, pd::swap::g_ammo_names, pd::hydra::kAmmoType, pd::hydra::kTextCells);
    pd::swap::g_ammo_names = pd::psg::AddAmmoName(base, alloc, pd::swap::g_ammo_names, pd::gas::kAmmoType, pd::gas::kTextMines);
  }
  for (int i = 0; i < pd::custom::kCount; ++i) {
    const pd::tuning::Weapon& t = pd::tuning::g_weapons[i];
    const pd::tuning::Shot& s = t.shots[0];
    REXLOG_INFO("[tuning] {}: shot {:08X} (recoil {}+{}, recovery {}, unk27 {}), ammo {:08X} (clip {})",
                pd::custom::kList[i].name, s.func, s.unk24, s.unk25, s.recovery, s.unk27, t.ammo, t.clip);
  }
}

// Each frame (after the weapons' rules): every custom weapon's power, fire rate and clip
// (the host's online) into pd_weapon_tuning.h, which writes them into their definitions.
void PdTuningFrame(uint8_t* base) {
  namespace tuning = pd::tuning;
  const auto set = [](uint8_t number, int32_t power, int32_t fire_rate, int32_t clip) {
    const int i = pd::custom::IndexOf(number);
    if (i >= 0) tuning::g_settings[i] = {power, fire_rate, clip};
  };
  set(pd::crossbow::kWeaponDetonator, pd::crossbow::g_rules.power, pd::crossbow::g_rules.fire_rate,
      pd::crossbow::g_rules.clip);
  set(pd::shredder::kWeapon, 100, pd::shredder::g_rules.fire_rate, pd::shredder::g_rules.clip);  // its damage: ApplyDamage
  set(pd::slow::kWeaponSlow, pd::slow::g_rules.power, pd::slow::g_rules.fire_rate, pd::slow::g_rules.clip);
  set(pd::cham::kWeapon, pd::cham::g_rules.power, pd::cham::g_rules.fire_rate, pd::cham::g_rules.clip);
  set(pd::swap::kWeapon, 100, 100, 0);  // the Swap Mine: as made (a throw has nothing to tune)
  set(pd::sniper::kWeapon, pd::sniper::g_rules.power, pd::sniper::g_rules.fire_rate, pd::sniper::g_rules.clip);
  set(pd::phantom::kWeapon, 100, 100, 1);  // the Phantom: one orb in the clip (hard to land on purpose)
  set(pd::phantom::kHands, 100, 100, 0);   // the Hands: as made
  set(pd::gemini::kWeapon, 100, pd::gemini::g_rules.fire_rate, pd::gemini::kClip);  // its damage: ApplyDamage
  set(pd::dart::kWeapon, 100, pd::dart::g_rules.fire_rate, pd::dart::g_rules.clip);  // its damage: ApplyDamage
  set(pd::riposte::kWeapon, 100, pd::riposte::g_rules.fire_rate, pd::riposte::g_rules.clip);  // the same
  set(pd::psg::kWeapon, 100, 100, pd::psg::g_rules.clip);  // it never fires a shot: only its clip
  set(pd::fence::kWeapon, 100, 100, pd::fence::g_rules.clip);  // the same
  set(pd::scorpion::kWeapon, 100, 100, pd::scorpion::g_rules.clip);  // the same
  set(pd::pulsar::kWeapon, 100, 100, pd::pulsar::g_rules.clip);  // the same
  set(pd::hydra::kWeapon, 100, pd::hydra::FireRate(), pd::hydra::g_rules.clip);  // its damage: ApplyDamage
  set(pd::gas::kWeapon, 100, 100, pd::gas::g_rules.clip);  // its shot's damage and magazine: ApplyEachFrame
  if (pd::custom::g_installed) tuning::Apply(base);
}

// chr_damage's entry (0x82128200: r3 chr, f1 damage, r6 gset): a custom weapon's hit does
// its power's share of the damage (pd_weapon_tuning.h). chr_damage runs on the shooter's
// PC (the victim's PC only replays the hit), so a hit is scaled once. Chronos's poison is
// not its shot: it keeps its own damage (pd_slow_poison_damage). An explosion has no gset.
// A crossbow bolt's hit carries the BOLT's gset (weapon 86, the same for every bolt), which
// is the bolt object's own (obj+92, kObjWeaponNum): a Detonator bolt is one of
// g_detonator_bolts, so its hit takes the Detonator's power.
double PdCustomPower(const uint8_t* base, uint32_t gset, double damage) {
  namespace xbow = pd::crossbow;
  if (!gset || pd::slow::g_poisoning) return damage;
  uint32_t weapon = base[gset];  // gset+0 = the weapon
  if (weapon == xbow::kWeaponBolt && xbow::g_detonator_bolts.count(gset - xbow::kObjWeaponNum)) {
    weapon = xbow::kWeaponDetonator;
    damage *= xbow::kBoltHit;
  }
  return damage * pd::tuning::PowerFactor(weapon);
}

// Whether a hit with this gset may make dizzy: not a Demolition Bow's bolt (pd_crossbow.h).
bool PdXbowDizzy(const uint8_t* base, uint32_t gset) {
  namespace xbow = pd::crossbow;
  return !gset || base[gset] != xbow::kWeaponBolt || !xbow::g_detonator_bolts.count(gset - xbow::kObjWeaponNum);
}

// ---- Custom weapons: a first-person gun model of our own (stage 4a) -------------------
// Loads a first-person gun model file (e.g. the remote mine's 0x393, which holds the
// mine and the detonator) into memory of our own, with the same calls, in the same
// order, as the game's gun loader (sub_82170488; N64 bgun_tick_gun_load), so a
// custom weapon's left hand can be drawn with it (pd_custom_weapons.h). Done at each
// stage start, as the game reloads its own gun models then. Test 4a.2: every step
// works; the textures do not go into the pool (XBLA keeps them elsewhere).
namespace {
constexpr uint32_t kGunModelBlockSize = 0x60000;    // the model, then its textures (a gun gets ~0x25800)
constexpr uint32_t kGunModelTexPoolSize = 64;       // struct texpool (N64: 4 pointers; room to spare)
constexpr uint32_t kGunModelLoadType = 0x8262BF84;  // g_LoadType byte; 7 = LOADTYPE_GUN
constexpr uint32_t kGunModelFileInfo = 0x826302F0;  // g_FileInfo: per file id {u32 loaded size, u32 alloc size}
constexpr uint32_t kGunModelSegment = 0x05000000;   // a gun file's pointers are offsets from this
constexpr int32_t kGunModelNumTextures = 5747;      // texture numbers below this are loadable (N64 NUM_TEXTURES)
struct GunModelMemory {
  uint32_t block = 0;  // our memory for one model file (allocated once, reused every stage)
  uint32_t pool = 0;   // its texture pool
};
std::map<uint32_t, GunModelMemory> gun_model_memory;  // by file id
}

// Returns the loaded modeldef, or 0.
uint32_t PdCustomLoadGunModel(PPCContext& ctx, uint8_t* base, uint32_t id) {
  auto* memory = rex::system::kernel_state()->memory();
  GunModelMemory& mem = gun_model_memory[id];
  if (!mem.block) mem.block = memory->SystemHeapAlloc(kGunModelBlockSize);
  if (!mem.pool) mem.pool = memory->SystemHeapAlloc(kGunModelTexPoolSize);
  const uint32_t block = mem.block;
  const uint32_t pool = mem.pool;
  if (!block || !pool) {
    REXLOG_WARN("[custom] no memory for gun model file 0x{:03X}", id);
    return 0;
  }
  const uint32_t ptr = (block + 15) & ~15u;
  uint32_t remaining = kGunModelBlockSize - (ptr - block);
  std::memset(base + pool, 0, kGunModelTexPoolSize);

  PPCContext call = ctx;
  call.r3.u64 = id;
  sub_821971F0(call, base);  // file_get_inflated_size
  const uint32_t inflated = call.r3.u32;
  uint32_t load_size = ((inflated + 63) & ~63u) + 0x8000;
  if (load_size > remaining) load_size = remaining;
  base[kGunModelLoadType] = 7;
  call = ctx;
  call.r3.u64 = id;
  call.r4.u64 = 17;  // FILELOADMETHOD_EXTRAMEM, as the gun loader
  call.r5.u64 = ptr;
  call.r6.u64 = load_size;
  sub_82197290(call, base);  // file_load_to_addr
  const uint32_t modeldef = call.r3.u32;
  call = ctx;
  call.r3.u64 = id;
  sub_82197398(call, base);  // file_get_loaded_size
  const uint32_t loaded = call.r3.u32;
  if (!modeldef || !loaded) return 0;

  // As the gun loader: room for textures after the file, then the texture pool.
  const uint32_t alloc_size = loaded + 0xE00;
  StoreU32(base, kGunModelFileInfo + id * 8 + 4, alloc_size);
  const uint32_t end = (ptr + alloc_size + 15) & ~15u;
  remaining -= end - ptr;
  call = ctx;
  call.r3.u64 = pool;
  call.r4.u64 = end;
  call.r5.u64 = remaining;
  sub_8224B5D8(call, base);  // tex_init_pool
  call = ctx;
  call.r3.u64 = modeldef;
  sub_82196928(call, base);  // model_promote_type_to_pointer
  call = ctx;
  call.r3.u64 = modeldef;
  sub_82194F20(call, base);  // an XBLA step of the gun loader (unknown; done as the game does)
  call = ctx;
  call.r3.u64 = modeldef;
  call.r4.u64 = kGunModelSegment;
  call.r5.u64 = modeldef;
  sub_82195498(call, base);  // model_promote_offsets_to_pointers
  call = ctx;
  sub_82194F10(call, base);  // an XBLA step of the gun loader (unknown)
  const uint32_t saved_loaded = pd::weapons::LoadU32(base, kGunModelFileInfo + id * 8);
  const uint32_t saved_alloc = pd::weapons::LoadU32(base, kGunModelFileInfo + id * 8 + 4);

  // The textures (the loader's state 2): tex_load for each config with a real number.
  const int numtex = int16_t(pd::weapons::LoadU16(base, modeldef + 0x16));
  const uint32_t texconfigs = pd::weapons::LoadU32(base, modeldef + 0x18);
  int textures = 0;
  for (int i = 0; i < numtex && texconfigs; ++i) {
    const uint32_t config = texconfigs + uint32_t(i) * 12;
    if (int32_t(pd::weapons::LoadU32(base, config)) >= kGunModelNumTextures) continue;
    call = ctx;
    call.r3.u64 = config;
    call.r4.u64 = pool;
    call.r5.u64 = 1;
    sub_8224B5F0(call, base);  // tex_load
    base[config + 11] = 1;
    ++textures;
  }
  StoreU32(base, kGunModelFileInfo + id * 8, saved_loaded);  // the loader puts the file info back
  StoreU32(base, kGunModelFileInfo + id * 8 + 4, saved_alloc);

  // The display lists (the loader's state 3), then the model's working data.
  call = ctx;
  call.r3.u64 = modeldef;
  call.r4.u64 = id;
  call.r5.u64 = kGunModelSegment;
  call.r6.u64 = modeldef;
  call.r7.u64 = pool;
  call.r8.u64 = 0;
  sub_821967A0(call, base);  // modeldef0f1a7560: links the display lists to the textures
  StoreU32(base, kGunModelFileInfo + id * 8, saved_loaded);
  StoreU32(base, kGunModelFileInfo + id * 8 + 4, saved_alloc);
  call = ctx;
  call.r3.u64 = modeldef;
  sub_821957D0(call, base);  // model_allocate_rw_data
  call = ctx;
  call.r3.u64 = pool;
  sub_823544C8(call, base);  // tex_get_pool_left_pos (the loader calls it; the result is not needed)
  REXLOG_INFO("[custom] gun model file 0x{:03X} loaded ({} bytes, {} textures)", id, loaded, textures);
  return modeldef;
}
// ---- end of the custom weapons' gun model loader ---------------------------------------

// ---- Test tools: the local player (pd_player.h) ------------------------------------------
//
// Requests from the test pipe (give, equip, look, face, tp, pos) are carried out
// here, on the game thread, at the start of the local player's input step, when
// g_Vars.currentplayer is that player (PdHookTestPlayerTick).

namespace {

// Writes the view angles and the fields the game keeps beside them, as the mouse
// look does (PerfectDarkApp::ApplyLookAngles): cos/sin, verta, verta360, the turn
// speeds (zeroed, or the game keeps turning), the previous frame's theta, and the
// bond2 theta vector the walking code uses.
void TestSetLook(uint8_t* base, uint32_t player, float theta, float verta) {
  namespace pl = pd::player;
  const double rad = double(theta) * 3.14159265358979323846 / 180.0;
  pl::StoreF32(base, player + pl::kTheta, theta);
  pl::StoreF32(base, player + pl::kTheta + 4, 0.0f);  // speedtheta
  pl::StoreF32(base, player + pl::kTheta + 8, float(std::cos(rad)));
  pl::StoreF32(base, player + pl::kTheta + 12, float(std::sin(rad)));
  pl::StoreF32(base, player + pl::kTheta + 16, verta);
  pl::StoreF32(base, player + pl::kTheta + 20, verta < 0.0f ? verta + 360.0f : verta);
  pl::StoreF32(base, player + pl::kTheta + 24, 0.0f);  // speedverta
  pl::StoreF32(base, player + pl::kPrevTheta, theta);
  pl::StoreVec(base, player + pl::kBondTheta, {float(-std::sin(rad)), 0.0f, float(std::cos(rad))});
}

// The floor under `want` (TestTeleport's search, also used by the Swap Mine's landing
// spot). Room bounding boxes overlap, so a point can be "in" several rooms and only some
// have the floor under it (test T0: the first room found had no ground there and the player
// fell out of the level). The rooms tried, in order: `first_room` (if > 0), the rooms the
// point is in, the rooms it is above, the closest room. The ground search fills the floor
// fields (colour, type, flags, room) of `player`, or with player 0 a scratch copy.
TestGround TestFindGround(PPCContext& ctx, uint8_t* base, pd::player::Vec want, int16_t first_room, uint32_t player) {
  namespace pl = pd::player;
  // Scratch in guest memory below the game's stack (as XbowAlignScorch does).
  const uint32_t pos = ctx.r1.u32 - 0x400;  // 3 floats
  const uint32_t inrooms = pos + 16;        // 21 s16
  const uint32_t aboverooms = pos + 64;     // 21 s16
  const uint32_t best = pos + 112;          // s16
  const uint32_t rooms = pos + 120;         // {room, -1}
  const uint32_t fields = pos + 140;        // floor fields when there is no player: 4 x 4 bytes
  pl::StoreVec(base, pos, want);

  PPCContext call = ctx;
  call.r1.u64 = pos - 0x200;
  call.r3.u64 = pos;
  call.r4.u64 = inrooms;
  call.r5.u64 = aboverooms;
  call.r6.u64 = 20;
  call.r7.u64 = best;
  sub_820D56C8(call, base);  // bg_find_rooms_by_pos(pos, inrooms, aboverooms, 20, &bestroom)

  std::vector<int16_t> candidates;
  if (first_room > 0) candidates.push_back(first_room);
  for (const uint32_t list : {inrooms, aboverooms}) {
    for (int i = 0; i < 20; ++i) {
      const int16_t r = pl::LoadS16(base, list + uint32_t(i) * 2);
      if (r < 0) break;
      candidates.push_back(r);
    }
  }
  candidates.push_back(pl::LoadS16(base, best));

  // cd_find_ground_at_cyl_ctfril(pos, radius 30, rooms, &floorcol, &floortype,
  // &floorflags, &floorroom, NULL, NULL): the radius is a float in f1 and takes
  // r4's place; the last argument is on the stack at 84(r1), as the respawn passes it.
  // With no floor below the point it returns about -4.29e9 (N64: -4294967296).
  TestGround out;
  for (const int16_t r : candidates) {
    if (r <= 0) continue;
    pl::StoreS16(base, rooms, r);
    pl::StoreS16(base, rooms + 2, -1);
    call = ctx;
    call.r1.u64 = pos - 0x200;
    pl::StoreU32(base, call.r1.u32 + 84, 0);
    call.r3.u64 = pos;
    call.f1.f64 = 30.0;
    call.r5.u64 = rooms;
    call.r6.u64 = player ? player + pl::kFloorCol : fields;
    call.r7.u64 = player ? player + pl::kFloorType : fields + 4;
    call.r8.u64 = player ? player + pl::kFloorFlags : fields + 8;
    call.r9.u64 = player ? player + pl::kFloorRoom : fields + 12;
    call.r10.u64 = 0;
    sub_820E7AF8(call, base);
    const float g = float(call.f1.f64);
    if (g > -100000.0f && g <= want.y + 1.0f) {  // a real floor, below the point
      out.room = r;
      out.ground = g;
      return out;
    }
    if (out.first_valid < 0) {
      out.first_valid = r;
      out.no_ground = g;
    }
  }
  return out;
}

// Moves the local player to `want` (its y only needs to be above the floor there),
// the way the respawn places a player (bondstartnewlife sub_820FDA68,
// 0x820FDBCC-0x820FDDD8): find the room and the ground (TestFindGround), stand on it at
// eye height, reset bond2 and the camera's copy, and put the prop in its new room.
// False if no room there has a floor below `want`.
//
// With `air_feet` (the Swap Mine's mid-air teleports) the feet go to that height instead,
// when it is above the floor, and a point with no floor under it at all is accepted too
// (in the first room found): the player falls out of the level, as walking off its edge
// would. The game's own fall takes over because vv_manground (the feet, which the movement
// code brings down to the floor a little each frame) is set to the feet, not to the floor:
// with it at the floor the next frame stood the player on the floor at once (the "snap").
bool TestTeleport(PPCContext& ctx, uint8_t* base, uint32_t player, pd::player::Vec want, float theta,
                  int16_t first_room, const float* air_feet) {
  namespace pl = pd::player;
  const uint32_t prop = pl::PropOf(base, player);
  if (!prop) return false;

  const TestGround found = TestFindGround(ctx, base, want, first_room, player);
  int16_t room = found.room;
  float ground = found.ground;
  if (room <= 0 && air_feet && found.first_valid > 0) {
    room = found.first_valid;
    ground = found.no_ground;
  }
  if (room <= 0) return false;

  const uint32_t pos = ctx.r1.u32 - 0x400;  // scratch below the game's stack, as TestFindGround's
  const uint32_t rooms = pos + 120;         // {room, -1}
  PPCContext call = ctx;
  pl::StoreS16(base, rooms, room);
  pl::StoreS16(base, rooms + 2, -1);

  pl::Vec at = want;
  const float feet = air_feet ? std::max(*air_feet, ground) : ground;
  at.y = feet + pl::LoadF32(base, player + pl::kEyeHeight);
  pl::StoreF32(base, player + pl::kManGround, feet);  // the feet: above the floor, the player falls
  pl::StoreF32(base, player + pl::kGround, ground);
  TestSetLook(base, player, theta, 0.0f);

  // bond2 as player_reset_bond leaves it: radius 30, look (1,0,0), up (0,1,0).
  pl::StoreF32(base, player + pl::kBondRadius, 30.0f);
  pl::StoreVec(base, player + pl::kBondPos, at);
  pl::StoreVec(base, player + pl::kBondLook, {1.0f, 0.0f, 0.0f});
  pl::StoreVec(base, player + pl::kBondUp, {0.0f, 1.0f, 0.0f});

  pl::StoreVec(base, prop + pl::kPropPos, at);
  pl::StoreVec(base, player + pl::kPrevPos, at);
  pl::StoreVec(base, player + pl::kShotSpeed, {});  // no knockback carried over
  if (air_feet) pl::StoreF32(base, player + 128, 0.0f);  // bdeltapos.y: a mid-air landing falls from rest

  call = ctx;
  call.r1.u64 = pos - 0x200;
  call.r3.u64 = prop;
  sub_821FA2F8(call, base);  // prop_deregister_rooms
  pl::StoreS16(base, prop + pl::kPropRooms, room);
  pl::StoreS16(base, prop + pl::kPropRooms + 2, -1);

  // The camera's copy (player_set_cam_properties_in_bounds, inlined in the respawn).
  pl::StoreVec(base, player + pl::kMemCamPos, at);
  pl::StoreU32(base, player + pl::kMemCamRoom, uint32_t(int32_t(room)));
  pl::StoreVec(base, player + pl::kCamPos, at);
  pl::StoreVec(base, player + pl::kCamLook, pl::LoadVec(base, player + pl::kBondLook));
  pl::StoreVec(base, player + pl::kCamUp, pl::LoadVec(base, player + pl::kBondUp));
  pl::StoreU32(base, player + pl::kCamRoom, uint32_t(int32_t(room)));
  return true;
}

// face/tp near: the prop of a player number, or of simulant n for kBotTarget + n.
uint32_t TestTargetProp(const uint8_t* base, int number) {
  namespace pl = pd::player;
  if (number >= pl::kBotTarget) return pd::chr::PropOfChr(base, pd::chr::Bot(base, number - pl::kBotTarget));
  return pl::PropOf(base, pl::Player(base, number));
}

}  // namespace

// ---- Custom map mechanics (pd_map_mechanics.h) --------------------------------------
namespace {
constexpr uint32_t kMechFallSpeed = 128;                  // player bdeltapos.y (units per 60th, + = up)
constexpr uint32_t kMechIsDead = 224;                     // player isdead
constexpr uint32_t kMechFrame60 = 0x82648BF8 + 76;        // g_Vars lvupdate60freal: 60ths this frame
constexpr uint32_t kMechMatchRunning = 0x82648BF8 + 1336;

// The host moves a simulant to a teleporter's destination with the game's own
// chr_move_to_pos (sub_8211E9D8: r3 chr, r4 pos, r5 rooms, f1 angle in radians taking
// r6's place, r7 force), which finds the ground there and puts the chr in its rooms.
// The rooms come from bg_find_rooms_by_pos, as in TestTeleport.
bool MechBotTeleport(PPCContext& ctx, uint8_t* base, uint32_t chr, const pd::mech::Teleporter& t) {
  namespace pl = pd::player;
  const uint32_t pos = ctx.r1.u32 - 0x400;  // scratch below the game's stack
  const uint32_t inrooms = pos + 16, aboverooms = pos + 64, best = pos + 112;
  pl::StoreVec(base, pos, {t.tx, t.ty + 50.0f, t.tz});
  PPCContext call = ctx;
  call.r1.u64 = pos - 0x200;
  call.r3.u64 = pos;
  call.r4.u64 = inrooms;
  call.r5.u64 = aboverooms;
  call.r6.u64 = 20;
  call.r7.u64 = best;
  sub_820D56C8(call, base);  // bg_find_rooms_by_pos
  if (pl::LoadS16(base, inrooms) < 0) {  // not inside a room's box: the closest room
    pl::StoreS16(base, inrooms, pl::LoadS16(base, best));
    pl::StoreS16(base, inrooms + 2, -1);
  }
  if (pl::LoadS16(base, inrooms) <= 0) return false;
  call = ctx;
  call.r1.u64 = pos - 0x200;
  call.r3.u64 = chr;
  call.r4.u64 = pos;
  call.r5.u64 = inrooms;
  call.f1.f64 = double(t.facing) * 3.14159265 / 180.0;  // map facing = the chr's angle
  call.r7.u64 = 1;                                      // force
  sub_8211E9D8(call, base);  // chr_move_to_pos
  return call.r3.u32 != 0;
}
}  // namespace

// Once a frame in a match, on this PC's player's turn: how strong the renderer's ambient
// occlusion may be this frame (pd_lighting.h). None in a zoomed view (its radius is made
// for the normal field of view, and a scope is a picture of its own) or a vision mode
// (night vision, IR, the X-ray); half under Night or Blackout, which stay dark.
void PdLightFrame(uint8_t* base) {
  namespace pl = pd::player;
  namespace light = pd::light;
  float strength = light::AoStrength(REXCVAR_GET(pd_light_ao));
  const uint32_t me = pl::Player(base, 0);
  const bool in_match = pl::LoadU32(base, pl::kGVars + 1336) != 0 && me;
  if (!in_match || pd::sniper::ViewFovY(base, me) < 59.0f || pl::LoadS16(base, me + pd::swap::kPlayerVisionMode) != 0)
    strength = 0.0f;  // no match, a zoomed view (a scope) or a vision mode
  const pd::atmo::Choice& c = pd::atmo::g_choice;
  const bool dark = c.time == pd::atmo::kTimeNight || c.lights == pd::atmo::kLightsBlackout;
  if (dark) strength *= 0.5f;
  light::g_lift_scale = dark ? 0.25f : 1.0f;  // Shadow Lift: a quarter (output pass)
  light::SetAo(strength);
}

// Once a frame, on this PC's player's turn (PdTestPlayerTick).
void PdMapMechanicsTick(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  namespace mech = pd::mech;
  mech::g_gravity_factor = 1.0f;
  mech::g_speed_factor = 1.0f;
  PdAtmoTick(base);  // the map atmosphere (its fog; Blackout's gunfire light)
  PdLightFrame(base);  // the renderer's ambient occlusion: how strong this frame
  const mech::Mechanics& m = mech::For(base[pd::stages::kMpSetupStage]);
  mech::Flight& f = mech::g_flight;
  if (!m.any || pl::LoadU32(base, kMechMatchRunning) == 0) {
    f = {};
    return;
  }
  const float frame60 = pl::LoadF32(base, kMechFrame60);
  if (f.cooldown60 > 0.0f) f.cooldown60 -= frame60;

  const uint32_t player = pl::Player(base, 0);
  const uint32_t prop = pl::PropOf(base, player);
  if (prop && pl::LoadU32(base, player + kMechIsDead) == 0) {
    const pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
    const float feet = pl::LoadF32(base, player + pl::kManGround);
    const float ground = pl::LoadF32(base, player + pl::kGround);

    for (const mech::Zone& z : m.zones) {
      if (z.Contains(p.x, feet + 1.0f, p.z)) (z.gravity ? mech::g_gravity_factor : mech::g_speed_factor) = z.factor;
    }

    if (f.active) {
      // In flight: hold the sideways speed; the game handles the rise and the fall.
      f.elapsed60 += frame60;
      // The push stops over the target (the fall finishes straight down).
      const float left_x = f.tx - p.x, left_z = f.tz - p.z;
      const bool over = left_x * left_x + left_z * left_z < 25.0f * 25.0f;
      pl::StoreVec(base, player + pl::kShotSpeed,
                   over ? pl::Vec{} : pl::Vec{f.vx * mech::kPushScale, 0.0f, f.vz * mech::kPushScale});
      const bool landed = f.elapsed60 > 6.0f && feet <= ground + 0.5f;
      if (landed || f.elapsed60 > f.frames60 + 30.0f) {
        pl::StoreVec(base, player + pl::kShotSpeed, {});
        f.active = false;
        f.cooldown60 = 30.0f;
        REXLOG_INFO("[maps] jump: landed at {:.0f} {:.0f} {:.0f} after {:.0f}/60 s", p.x, ground, p.z, f.elapsed60);
      }
    } else if (f.cooldown60 <= 0.0f) {
      // A fall catch: in the box, below its height, and nothing under the feet (the
      // game's floor height far below them: no floor in the player's room there).
      for (const mech::FallCatch& c : m.catches) {
        if (p.x < c.x0 || p.x > c.x1 || p.z < c.z0 || p.z > c.z1 || feet > c.below_y || ground > feet - 1000.0f ||
            c.landings.empty()) {
          continue;
        }
        const pd::stages::StageLanding* best = &c.landings[0];
        float best_d = 1e30f;
        for (const pd::stages::StageLanding& l : c.landings) {
          const float d = (l.x - p.x) * (l.x - p.x) + (l.z - p.z) * (l.z - p.z);
          if (d < best_d) best_d = d, best = &l;
        }
        const bool ok = TestTeleport(ctx, base, player, {best->x, best->y + 50.0f, best->z}, 360.0f - best->facing, -1);
        f.cooldown60 = 90.0f;
        REXLOG_INFO("[maps] fall caught at {:.0f} {:.0f} {:.0f} (floor {:.0f}): put down at {:.0f} {:.0f} {:.0f}{}", p.x,
                    feet, p.z, ground, best->x, best->y, best->z, ok ? "" : " FAILED");
        break;
      }
      for (const mech::Teleporter& t : m.teleporters) {
        if (f.cooldown60 > 0.0f) break;
        if (!mech::OnPad(p.x, p.z, feet, t.x, t.y, t.z, t.radius)) continue;
        const bool ok = TestTeleport(ctx, base, player, {t.tx, t.ty + 50.0f, t.tz}, 360.0f - t.facing, -1);
        f.cooldown60 = 90.0f;
        REXLOG_INFO("[maps] teleport: player to {:.0f} {:.0f} {:.0f}{}", t.tx, t.ty, t.tz, ok ? "" : " FAILED");
        break;
      }
      for (const mech::JumpPad& j : m.jumps) {
        if (f.cooldown60 > 0.0f || !mech::OnPad(p.x, p.z, feet, j.x, j.y, j.z, j.radius)) continue;
        const mech::Launch l =
            mech::PlanJump(p.x, ground, p.z, j.tx, j.ty, j.tz, j.apex, mech::kGravity * mech::g_gravity_factor);
        pl::StoreF32(base, player + pl::kManGround, ground + 1.0f);  // off the ground: the game's fall code runs
        pl::StoreF32(base, player + kMechFallSpeed, l.vy);
        pl::StoreVec(base, player + pl::kShotSpeed, {l.vx * mech::kPushScale, 0.0f, l.vz * mech::kPushScale});
        f = {true, l.vx, l.vz, j.tx, j.tz, l.frames60, 0.0f, 0.0f};
        REXLOG_INFO("[maps] jump: from {:.0f} {:.0f} {:.0f} to {:.0f} {:.0f} {:.0f}: up {:.2f}, across {:.2f} {:.2f}, "
                    "{:.0f}/60 s",
                    p.x, ground, p.z, j.tx, j.ty, j.tz, l.vy, l.vx, l.vz, l.frames60);
        break;
      }
    }
  } else {
    f.active = false;
  }

  // The simulants run on the host only (a joined PC just shows them).
  if (m.teleporters.empty() || !pd::chr::RunsSimulants(base)) return;
  static float bot_cooldown60[pd::chr::kMaxMpChrs] = {};
  for (int n = 0;; ++n) {
    const uint32_t chr = pd::chr::Bot(base, n);
    if (!chr || n >= pd::chr::kMaxMpChrs) break;
    if (bot_cooldown60[n] > 0.0f) {
      bot_cooldown60[n] -= frame60;
      continue;
    }
    const uint32_t bprop = pd::chr::PropOfChr(base, chr);
    if (!bprop || pd::chr::IsDown(base, chr)) continue;
    const pl::Vec b = pl::LoadVec(base, bprop + pl::kPropPos);  // a chr's prop is ~100 above its feet
    for (const mech::Teleporter& t : m.teleporters) {
      if (!t.bots || !mech::OnPad(b.x, b.z, b.y - 100.0f, t.x, t.y, t.z, t.radius)) continue;
      const bool ok = MechBotTeleport(ctx, base, chr, t);
      bot_cooldown60[n] = 90.0f;
      REXLOG_INFO("[maps] teleport: simulant {} to {:.0f} {:.0f} {:.0f}{}", n, t.tx, t.ty, t.tz, ok ? "" : " FAILED");
      break;
    }
  }
}

// ---- Custom map skies ----------------------------------------------------------------
// XBLA draws a sky as one of 9 remastered skybox models, chosen per stage at level load
// by sub_822397C8 (a switch on the stage number). Stages outside its list, our custom
// slots among them, get none, and an open roof shows black. (The env tables, which
// the N64 sky used, don't matter here: the XBLA path never reads them.) A custom map
// borrows a stage's skybox with "sky = <stage number>" in its map.txt, e.g. 0x45 =
// Villa's blue sky with clouds.
constexpr uint32_t kSkyStage = 0x826446A4;  // sub_8223AF80 stores the level's stage here first

namespace {
uint32_t atmo_used_seq = 0;  // the host's choice this PC last used
}

// At a level's load (lv_init's sky choice, the first thing of a level we hook): this
// match's atmosphere. The host (or a PC playing on its own) resolves its settings and
// sends the result; a joined PC waits for the host's, as for the weapon choice.
void PdAtmoLevelStart(uint8_t* base) {
  namespace netplay = rex::kernel::xam::netplay;
  namespace atmo = pd::atmo;
  namespace pl = pd::player;
  atmo::g_choice = {};
  atmo::g_look = {};
  atmo::g_flash = 0.0f;
  atmo::g_panel_match = 0;
  if (pl::LoadU32(base, pl::kGVars + 1336) == 0 && pl::LoadU32(base, pl::kGVars + 1344) == 0) return;  // no match
  const char* source = "own settings";
  if (netplay::IsJoinedSession()) {
    source = "host's choice";
    netplay::HostBlob blob;
    const auto is_new = [&] {
      return netplay::LatestHostBlob(atmo::kBlobKey, &blob) && blob.seq != atmo_used_seq &&
             std::chrono::steady_clock::now() - blob.set_at < kWeaponsFresh;
    };
    const auto start = std::chrono::steady_clock::now();
    bool found = is_new();
    while (!found && std::chrono::steady_clock::now() - start < kWeaponsWait) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      found = is_new();
    }
    if (!found && !netplay::LatestHostBlob(atmo::kBlobKey, &blob)) {
      REXLOG_WARN("[atmo] no atmosphere from the host (an older build?): normal");
      return;
    }
    if (!atmo::DecodeBlob(blob.data, &atmo::g_choice)) {
      REXLOG_WARN("[atmo] the host's atmosphere #{} is from another version: normal", blob.seq);
      return;
    }
    if (!found) REXLOG_WARN("[atmo] no new atmosphere from the host: using its last one (#{})", blob.seq);
    atmo_used_seq = blob.seq;
  } else {
    atmo::g_choice = atmo::Resolve(REXCVAR_GET(pd_atmo_time), REXCVAR_GET(pd_atmo_lights), REXCVAR_GET(pd_atmo_fog),
                                   REXCVAR_GET(pd_atmo_fog_amount), REXCVAR_GET(pd_light_looks), [] { return pd::sims::Random(); });
    if (netplay::IsHostingSession()) {
      source = "own settings, sent to the joined PCs";
      const std::vector<uint8_t> blob = atmo::EncodeBlob(atmo::g_choice);
      netplay::SetHostBlob(atmo::kBlobKey, blob.data(), blob.size());
    }
  }
  // A Stage Look (Enhanced) is for the game's own arenas, and only where the stage has no
  // fog of its own: a custom map's light is baked, and a stage's own fog is kept as it is.
  const uint32_t stage = pl::LoadU32(base, kSkyStage);
  uint32_t look_stage = stage;
  if (atmo::g_choice.looks && !atmo::g_choice.Any() && atmo::FindStageLook(stage)) {
    if (pd::maps::FindByStage(stage)) {
      look_stage = 0;
      REXLOG_INFO("[light] stage look: none for a custom map");
    } else if (const uint32_t own = PdFogEntry(base, stage)) {
      look_stage = 0;
      REXLOG_INFO("[light] stage look: stage 0x{:02X} has its own fog (entry near {} far {} fog {}..{}): kept", stage,
                  pl::LoadS16(base, own + 2), pl::LoadS16(base, own + 4), pl::LoadS16(base, own + 12),
                  pl::LoadS16(base, own + 14));
    }
  }
  atmo::g_look = atmo::LookOf(atmo::g_choice, look_stage);
  atmo::g_panel_match = atmo::g_choice.time | atmo::g_choice.lights << 4 | atmo::g_choice.fog << 8 | 0x1000 |
                        atmo::g_choice.looks << 14 | atmo::g_choice.fog_amount << 16;
  REXLOG_INFO("[atmo] stage 0x{:02X} ({}): {} (time {}, lights {}, fog {}, amount {}, looks {})", stage, source,
              atmo::Describe(atmo::g_choice), atmo::g_choice.time, atmo::g_choice.lights, atmo::g_choice.fog,
              atmo::g_choice.fog_amount, atmo::g_choice.looks);
  if (atmo::g_look.stage_look) {
    const atmo::Look& k = atmo::g_look;
    REXLOG_INFO("[light] stage look: haze rgb {} {} {}, fog {:.0f}..{:.0f}, shade {:.2f}", k.r, k.g, k.b, k.fog_lo,
                k.fog_hi, k.sa);
  }
  if (atmo::g_look.active) netplay::ShowNotice("Atmosphere: " + atmo::Describe(atmo::g_choice));
}

uint32_t PdMapSky(PPCContext& ctx, uint8_t* base, uint32_t skybox) {
  const uint32_t stage = pd::player::LoadU32(base, kSkyStage);
  PdAtmoLevelStart(base);
  const uint32_t atmo_sky = pd::atmo::g_look.sky;  // the atmosphere's sky, if any
  if (atmo_sky) {
    PPCContext call = ctx;
    call.r3.u64 = atmo_sky;
    sub_822397C8(call, base);
    REXLOG_INFO("[atmo] the sky of stage 0x{:02X} (skybox {:08X})", atmo_sky, call.r3.u32);
    return call.r3.u32;
  }
  const pd::maps::Map* map = pd::maps::FindByStage(stage);
  if (!map) return skybox;
  const auto it = map->settings.find("sky");
  if (it == map->settings.end()) return skybox;
  const uint32_t donor = uint32_t(std::strtoul(it->second.c_str(), nullptr, 0));
  PPCContext call = ctx;
  call.r3.u64 = donor;
  sub_822397C8(call, base);  // the game's own choice for the donor stage
  REXLOG_INFO("[maps] {}: the sky of stage 0x{:02X} (skybox {:08X})", map->folder, donor, call.r3.u32);
  return call.r3.u32;
}

// The sniper's heat trails (pd_sniper.h "Heat trails"), once a level frame for this PC's
// player: new footprints; with Thermal on, the line tests from the camera to the footprints
// on the screen (every kTrailLosFrames frames, at most kMaxTests a pass), then the dots for
// the UI thread.
void PdSnipeTrailTick(PPCContext& ctx, uint8_t* base) {
  namespace sniper = pd::sniper;
  namespace pl = pd::player;
  const uint32_t me = pl::Player(base, 0);
  if (!me || pl::LoadU32(base, pd::cham::kGVarsMpRunning) == 0) {
    sniper::BuildTrailDots(base, sniper::g_rules, 0, 0, false);  // no dots left over in the menus
    return;
  }
  const sniper::Rules& r = sniper::g_rules;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  sniper::RecordTrails(base, r, frame, pl::PropOf(base, me));
  const bool thermal = sniper::g_thermal;
  int tested = 0;
  static uint32_t last_los = 0;
  if (thermal && r.trail_los && (frame < last_los || frame - last_los >= sniper::kTrailLosFrames)) {
    last_los = frame;
    constexpr int kMaxTests = 240;  // 16 chrs x 15 footprints on the screen
    const RicoScratch s(ctx);
    const pl::Vec cam = pl::LoadVec(base, me + pl::kCamPos);
    // The camera's rooms, once for the pass (the line test starts from them); kept here
    // and written back before each test, as the test may write over its room list.
    const uint32_t list = RicoSafeRooms(base, s, RicoRoomsAt(ctx, base, s, {cam.x, cam.y, cam.z}));
    int16_t rooms[RicoScratch::kMaxSafeRooms + 1];
    for (int i = 0; i <= RicoScratch::kMaxSafeRooms; ++i) rooms[i] = pl::LoadS16(base, list + uint32_t(i) * 2);
    const bool in_room = rooms[0] >= 0;
    const float fov = sniper::ViewFovY(base, me);
    // Tests the line from the camera to `to`; false (and the answer left alone) when the
    // point is off the screen or this pass has no tests left.
    const auto test = [&](const pl::Vec& to, bool* visible) {
      sniper::TrailDot d;
      if (!sniper::FootprintOnScreen(base, to, fov, &d)) return;  // off the screen: not drawn anyway
      if (!in_room || tested >= kMaxTests) return;                 // keeps its last answer
      ++tested;
      for (int i = 0; i <= RicoScratch::kMaxSafeRooms; ++i) pl::StoreS16(base, list + uint32_t(i) * 2, rooms[i]);
      RicoStoreVec(base, s.from, {cam.x, cam.y, cam.z});
      RicoStoreVec(base, s.to, {to.x, to.y + 10.0f, to.z});  // a little over the floor
      PPCContext call = ctx;
      call.r1.u64 = s.Stack();
      call.r3.u64 = s.from;
      call.r4.u64 = list;
      call.r5.u64 = s.to;
      call.r6.u64 = kSwapCdWalls;  // walls and doors (not glass, crates or players)
      sub_820E4E88(call, base);    // cd_test_los_oobok_findclosest_autoflags: 0 = it hit something
      *visible = call.r3.s32 != 0;
    };
    sniper::ForEachFootprint([&](sniper::Footprint& p) { test(p.pos, &p.visible); });
  }
  sniper::BuildTrailDots(base, r, frame, me, thermal);
}

// ---- The Drone (pd_drone.h) -------------------------------------------------------------
// The settings (host's, sent to the joined PCs; pd_weapon_settings.h lists them for the toml
// and the mod menu).
REXCVAR_DEFINE_DOUBLE(pd_drone_health, 6.0, "PerfectDark", "Drone: its hit points (8 = a player's full health)");
REXCVAR_DEFINE_INT32(pd_drone_patrol_radius, 500, "PerfectDark", "Drone: how far from its deploy point it patrols");
REXCVAR_DEFINE_INT32(pd_drone_lock_range, 700, "PerfectDark", "Drone: enemies this close (and in sight) are locked on");
REXCVAR_DEFINE_INT32(pd_drone_lose_range, 1100, "PerfectDark", "Drone: a locked enemy this far away is lost");
REXCVAR_DEFINE_DOUBLE(pd_drone_chase_speed, 4.0, "PerfectDark", "Drone: chase speed, units a 60th (a running player: ~6)");
REXCVAR_DEFINE_DOUBLE(pd_drone_patrol_speed, 8.0, "PerfectDark", "Drone: patrol speed, units a 60th");
REXCVAR_DEFINE_INT32(pd_drone_guard_radius, 700, "PerfectDark", "Drone: Guard attacks enemies this close to its owner");
REXCVAR_DEFINE_DOUBLE(pd_drone_patrol_damage, 1.0, "PerfectDark", "Drone: Patrol's blast, damage a pulse");
REXCVAR_DEFINE_DOUBLE(pd_drone_patrol_interval, 1.5, "PerfectDark", "Drone: Patrol's blast, seconds between pulses");
REXCVAR_DEFINE_INT32(pd_drone_patrol_accuracy, 60, "PerfectDark", "Drone: % of Patrol's blasts that hit");
REXCVAR_DEFINE_DOUBLE(pd_drone_blast_damage, 1.0, "PerfectDark", "Drone: Guard's blast, damage a pulse");
REXCVAR_DEFINE_DOUBLE(pd_drone_blast_interval, 1.5, "PerfectDark", "Drone: Guard's blast, seconds between pulses");
REXCVAR_DEFINE_BOOL(pd_drone_sees_cloaked, true, "PerfectDark",
                    "Drone: it sees cloaked players (a Stalker holder); false = they are hidden from it");
REXCVAR_DEFINE_INT32(pd_drone_blast_accuracy, 60, "PerfectDark", "Drone: % of Guard's blasts that hit");

namespace {

pd::drone::Rules PdDroneOwnRules() {
  pd::drone::Rules r;
  r.health = float(std::clamp(REXCVAR_GET(pd_drone_health), 0.5, 100.0));
  r.patrol_radius = std::clamp(REXCVAR_GET(pd_drone_patrol_radius), 100, 3000);
  r.lock_range = std::clamp(REXCVAR_GET(pd_drone_lock_range), 100, 5000);
  r.lose_range = std::clamp(REXCVAR_GET(pd_drone_lose_range), 100, 8000);
  r.chase_speed = float(std::clamp(REXCVAR_GET(pd_drone_chase_speed), 0.5, 20.0));
  r.patrol_speed = float(std::clamp(REXCVAR_GET(pd_drone_patrol_speed), 0.5, 30.0));
  r.guard_radius = std::clamp(REXCVAR_GET(pd_drone_guard_radius), 100, 5000);
  r.patrol_damage = float(std::clamp(REXCVAR_GET(pd_drone_patrol_damage), 0.0, 50.0));
  r.patrol_interval = float(std::clamp(REXCVAR_GET(pd_drone_patrol_interval), 0.1, 10.0));
  r.patrol_accuracy = std::clamp(REXCVAR_GET(pd_drone_patrol_accuracy), 0, 100);
  r.sees_cloaked = REXCVAR_GET(pd_drone_sees_cloaked) ? 1 : 0;
  r.blast_damage = float(std::clamp(REXCVAR_GET(pd_drone_blast_damage), 0.0, 50.0));
  r.blast_interval = float(std::clamp(REXCVAR_GET(pd_drone_blast_interval), 0.1, 10.0));
  r.blast_accuracy = std::clamp(REXCVAR_GET(pd_drone_blast_accuracy), 0, 100);
  return r;
}

void PdDroneLogRules(const char* who, const pd::drone::Rules& r) {
  REXLOG_INFO("[drone] {}: health {:.1f}, patrol radius {} at {:.1f}, lock {} lose {}, chase {:.1f}, "
              "guard radius {}, Patrol {:.1f} every {:.1f} s ({}% hit), Guard {:.1f} every {:.1f} s ({}% hit), "
              "sees cloaked {}",
              who, r.health, r.patrol_radius, r.patrol_speed, r.lock_range, r.lose_range, r.chase_speed,
              r.guard_radius, r.patrol_damage, r.patrol_interval, r.patrol_accuracy, r.blast_damage,
              r.blast_interval, r.blast_accuracy, r.sees_cloaked != 0);
}

// The host sends its rules; a joined PC uses the host's (as the other custom weapons).
bool drone_hosting = false;
pd::drone::Rules drone_sent;
uint32_t drone_poll_frames = 0;

}  // namespace

// Once a frame (game thread, PdNoteGameFrame).
void PdDroneRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace dr = pd::drone;
  const dr::Rules own = PdDroneOwnRules();
  if (netplay::IsHostingSession()) {
    if (!drone_hosting || own != drone_sent) {
      const std::vector<uint8_t> blob = dr::EncodeBlob(own);
      netplay::SetHostBlob(dr::kBlobKey, blob.data(), blob.size());
      PdDroneLogRules("hosting: rules sent to the joined PCs", own);
      drone_hosting = true;
      drone_sent = own;
    }
    dr::g_rules = own;
    return;
  }
  drone_hosting = false;
  if (!netplay::IsJoinedSession()) {
    dr::g_rules = own;
    return;
  }
  if (++drone_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  dr::Rules host;
  const bool heard = netplay::LatestHostBlob(dr::kBlobKey, &blob) && dr::DecodeBlob(blob.data, &host);
  if (host != dr::g_rules) PdDroneLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  dr::g_rules = host;
}

// Moves a drone to `at`: its position, then obj_onmoved(obj, 1, 1) (sub_822123D0: the
// geometry used for hits, then the rooms from the position). On the REAL context (moving
// an object can reach proxies, so mines and our own hooks), with the stack pointer moved
// under scratch memory for the call.
void PdDronePlace(PPCContext& ctx, uint8_t* base, uint32_t prop, uint32_t obj, const pd::player::Vec& at) {
  namespace pl = pd::player;
  pl::StoreVec(base, prop + pl::kPropPos, at);
  const RicoScratch s(ctx);
  const PPCContext saved = ctx;
  ctx.r1.u64 = s.Stack() - 0x200;
  ctx.r3.u64 = obj;
  ctx.r4.u64 = 1;
  ctx.r5.u64 = 1;
  sub_822123D0(ctx, base);  // obj_onmoved(obj, update_geometry, update_rooms)
  ctx = saved;
  // obj_onmoved's rooms lag behind a flying object (the rooms probe: registered [15] over
  // rooms 13 and 15), and the game draws a prop only when one of its rooms is on screen:
  // seen from another room, the drone vanished (the user's hands-on). So when the rooms at
  // its spot differ from the registered ones, it is registered in exactly those, as the game
  // does on a move (prop_deregister_rooms, the new list at prop +58, prop_register_rooms).
  // Rooms it left must go too: obj_onmoved only adds them ([1 3 23 24] over room 24), and an
  // explosion made with that list (shot down: its first room, 1) went off rooms away (the
  // sixth hands-on).
  const uint32_t here = RicoSafeRooms(base, s, RicoRoomsAt(ctx, base, s, {at.x, at.y, at.z}));
  if (pl::LoadS16(base, here) < 0) return;  // in no room (a wall's edge): keep the last list
  bool same = true;
  for (int i = 0; i < 8 && same; ++i) {
    const int16_t r = pl::LoadS16(base, here + uint32_t(i) * 2);
    const int16_t q = pl::LoadS16(base, prop + pl::kPropRooms + uint32_t(i) * 2);
    same = r == q;
    if (r < 0) break;
  }
  if (same) return;
  PPCContext call = ctx;
  call.r1.u64 = s.Stack() - 0x200;
  call.r3.u64 = prop;
  sub_821FA2F8(call, base);  // prop_deregister_rooms
  for (int i = 0; i < 8; ++i) {
    const int16_t r = pl::LoadS16(base, here + uint32_t(i) * 2);
    pl::StoreS16(base, prop + pl::kPropRooms + uint32_t(i) * 2, r);
    if (r < 0) break;
  }
  call = ctx;
  call.r1.u64 = s.Stack() - 0x200;
  call.r3.u64 = prop;
  sub_821FA350(call, base);  // prop_register_rooms
}

float PdDroneDist(const pd::player::Vec& a, const pd::player::Vec& b);
pd::player::Vec PdDroneAimPoint(const uint8_t* base, uint32_t chr);

// Play a sound at a point on this PC: ps_create (sub_8222B0E8) with no prop, the point and
// the rooms it is in, as a bullet's ricochet is played (sub_821F8A50; mechanics probe 9).
// Arguments: r3 handle (0), r4 prop (0), r5 sound, r6/r7 -1, r8/r9 flags (0), r10 type
// (0); on the stack: pos at 84(r1), rooms at 100(r1), room at 108(r1); f1 volume and
// f2-f4 distances -1 (the sound's own). On the thread's REAL context (sounds may reach
// our hooks), its stack pointer moved under scratch memory. Returns the sound's id, or -1.
int PdPlaySoundAt(PPCContext& ctx, uint8_t* base, uint16_t sound, const pd::player::Vec& at, float pitch) {
  namespace pl = pd::player;
  if (!sound) return -1;
  const RicoScratch s(ctx);
  const uint32_t rooms = RicoRoomsAt(ctx, base, s, {at.x, at.y, at.z});  // s.from = the point
  if (!RicoValidRoom(base, pl::LoadS16(base, rooms))) return -1;
  const PPCContext saved = ctx;
  ctx.r1.u64 = s.Stack() - 0x200;
  const uint32_t sp = ctx.r1.u32;
  pl::StoreU32(base, sp + 84, s.from);
  pl::StoreU32(base, sp + 100, rooms);
  pl::StoreU32(base, sp + 108, uint32_t(-1));
  ctx.r3.u64 = 0;
  ctx.r4.u64 = 0;
  ctx.r5.u64 = sound;
  ctx.r6.s64 = -1;
  ctx.r7.s64 = -1;
  ctx.r8.u64 = 0;
  ctx.r9.u64 = 0;
  ctx.r10.u64 = 0;
  ctx.f1.f64 = double(pitch);
  ctx.f2.f64 = -1.0;
  ctx.f3.f64 = -1.0;
  ctx.f4.f64 = -1.0;
  sub_8222B0E8(ctx, base);  // ps_create
  const int id = int16_t(ctx.r3.u32 & 0xFFFF);
  ctx = saved;
  return id;
}

// The Laser's shot sound for a function (0 its blast: SFXMAP_8043; 1 its stream: none): funcdef +0x3A.
uint16_t PdDroneLaserSound(const uint8_t* base, int function) {
  namespace pl = pd::player;
  const uint32_t def = pl::LoadU32(base, pd::custom::kWeapons + uint32_t(rico::kWeaponLaser) * 4);
  const uint32_t func = def ? pl::LoadU32(base, def + 0x14 + uint32_t(function) * 4) : 0;
  return func ? uint16_t(pl::LoadS16(base, func + pd::drone::kFuncSound)) : 0;
}

// A chr's multiplayer number (pd_chr.h: the same on every PC), or -1.
int PdDroneMpNumber(const uint8_t* base, uint32_t chr) {
  for (int i = 0; i < pd::chr::ChrCount(base); ++i) {
    if (pd::player::LoadU32(base, pd::chr::kMpAllChrPtrs + uint32_t(i) * 4) == chr) {
      return pd::chr::MpNumberOfChrIndex(base, i);
    }
  }
  return -1;
}

// The drone's damage to `chr`, credited to its owner (this PC's player): chr_damage_by_laser
// (sub_8212DDE0: r3 chr, f1 damage, r5 direction, r6 gset, r7 the attacker's prop), as the
// Shredder deals its hits (ShredDamage); the game sends the hit on to the victim's PC. The gset
// names the Drone {0x46, 0, 0, function}, so a kill reads as the Drone's.
void PdDroneDamage(PPCContext& ctx, uint8_t* base, uint32_t chr, float damage, const pd::player::Vec& dir,
                   int function) {
  namespace pl = pd::player;
  const uint32_t owner = pl::Player(base, 0);
  if (!owner || !chr || damage <= 0.0f) return;
  const RicoScratch s(ctx);
  RicoStoreVec(base, s.from, {dir.x, dir.y, dir.z});
  pl::StoreU32(base, s.to, (uint32_t(pd::drone::kWeapon) << 24) | uint32_t(function & 1));
  PPCContext call = ctx;
  call.r1.u64 = s.Stack();
  call.r3.u64 = chr;
  call.f1.f64 = damage;
  call.r5.u64 = s.from;
  call.r6.u64 = s.to;
  call.r7.u64 = pl::PropOf(base, owner);
  sub_8212DDE0(call, base);  // chr_damage_by_laser
}

// An attack, here: what this PC shows of the owner's drone's fire (PdDroneShowTick).
void PdDroneAttackSet(const pd::drone::Attack& a) {
  namespace dr = pd::drone;
  dr::Shown& sh = dr::g_shown[a.owner];
  if (a.what == dr::kPulse) {
    sh.pulses_due.push_back({a.target, a.miss});
  }
}

// A target's name in the attack messages (pd_drone.h Attack): a player's gamertag, or "#"
// and a simulant's multiplayer number. Empty if `chr` is neither.
std::string PdDroneTargetName(const uint8_t* base, uint32_t chr) {
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pd::player::Player(base, n);
    if (player && ChrOfProp(base, pd::player::PropOf(base, player)) == chr) return pd::drone::NameOf(base, n);
  }
  const int mp = PdDroneMpNumber(base, chr);
  return mp >= 8 ? "#" + std::to_string(mp) : std::string();
}
// The other way, on this PC: the chr a target name names, 0 if none.
uint32_t PdDroneTargetChr(const uint8_t* base, const std::string& name) {
  if (name.empty()) return 0;
  if (name[0] == '#') return pd::chr::ChrOfMpNumber(base, std::atoi(name.c_str() + 1));
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pd::player::Player(base, n);
    if (player && pd::drone::NameOf(base, n) == name) return ChrOfProp(base, pd::player::PropOf(base, player));
  }
  return 0;
}

// An attack for every PC: kept here, and sent to the others.
void PdDroneAttackSend(PPCContext& ctx, uint8_t* base, const pd::drone::Attack& a) {
  PdDroneAttackSet(a);
  const std::vector<uint8_t> data = pd::drone::EncodeAttack(a);
  pd::netmsg::Send(ctx, base, pd::drone::kChannel, data.data(), data.size());
}

// Where a drone's fire starts: its copy's position here.
pd::player::Vec PdDroneMuzzle(const uint8_t* base, uint32_t prop) {
  return pd::player::LoadVec(base, prop + pd::player::kPropPos);
}

// Every PC, every frame: the fire it shows. A blast becomes a
// streak from the drone to the target's chest (fixed then, as a shot), which travels and
// ends; the Laser's sounds play at the drone.
void PdDroneShowTick(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  const float dt = dt60 / 60.0f;
  for (auto& [owner, sh] : dr::g_shown) {
    for (dr::Pulse& p : sh.pulses) p.head += dr::kPulseSpeed * dt60;
    sh.pulses.erase(std::remove_if(sh.pulses.begin(), sh.pulses.end(),
                                   [](const dr::Pulse& p) {
                                     const float len = PdDroneDist(p.from, p.to);
                                     return p.head - dr::kPulseLength >= len;
                                   }),
                    sh.pulses.end());
  }
  dr::ForEachDrone(base, [&](uint32_t prop, uint32_t obj, int slot) {
    auto it = dr::g_shown.find(dr::NameOf(base, slot));
    if (it == dr::g_shown.end()) return;
    dr::Shown& sh = it->second;
    const pl::Vec from = PdDroneMuzzle(base, prop);
    for (const dr::Shown::Due& due : sh.pulses_due) {
      const uint32_t chr = PdDroneTargetChr(base, due.target);
      if (!pd::chr::IsLiveChr(base, chr)) continue;
      pl::Vec to = PdDroneAimPoint(base, chr);
      if (due.miss) {
        // A miss: beside the chest (the side from the seed, the same on every PC), and on
        // past it, so the streak flies by.
        const float a = float(due.miss) * (6.2831853f / 256.0f);
        const float dx = to.x - from.x, dz = to.z - from.z, d = std::max(1.0f, std::sqrt(dx * dx + dz * dz));
        const float side = std::cos(a) * dr::kMissBy, up = std::sin(a) * dr::kMissBy;
        to = {to.x - dz / d * side + dx / d * 150.0f, to.y + up, to.z + dx / d * side + dz / d * 150.0f};
      }
      sh.pulses.push_back({from, to});
      PdPlaySoundAt(ctx, base, PdDroneLaserSound(base, 0), from);
    }
    sh.pulses_due.clear();
  });
  // Blasts of a drone not seen here (gone, or not arrived yet) are dropped.
  for (auto& [owner, sh] : dr::g_shown) sh.pulses_due.clear();
}

// The player's render, after the Phantom's rays (r3 = the display list): each drone's
// blasts, as beams of our own coloured by PdHookBeamColour (pd::drone::IsBeam).
uint32_t PdDroneRenderBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  if (dr::g_shown.empty()) return gdl;
  if (!dr::g_beam_pool) {
    dr::g_beam_pool = rex::system::kernel_state()->memory()->SystemHeapAlloc(dr::kBeams * dr::kBeamSize);
    if (!dr::g_beam_pool) return gdl;
  }
  int used = 0;
  auto draw = [&](const pl::Vec& a, const pl::Vec& b) {
    const float length = PdDroneDist(a, b);
    if (used >= dr::kBeams || length < 2.0f) return;
    const uint32_t beam = dr::BeamAt(used++);
    RicoBeamCreate(ctx, base, beam, int8_t(rico::kWeaponLaser), {a.x, a.y, a.z}, {b.x, b.y, b.z});
    // The whole beam at once (as the Phantom's rays).
    pl::StoreF32(base, beam + rico::kBeamMaxDist, length);
    pl::StoreF32(base, beam + rico::kBeamMinDist, length);
    pl::StoreF32(base, beam + rico::kBeamDist, 0.0f);
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x600;
    call.r3.u64 = gdl;
    call.r4.u64 = beam;
    call.r5.u64 = 1;  // depth-tested
    call.r6.u64 = 0;
    sub_82182A30(call, base);  // beam_render
    gdl = call.r3.u32;
  };
  for (const auto& [owner, sh] : dr::g_shown) {
    for (const dr::Pulse& p : sh.pulses) {
      const float len = PdDroneDist(p.from, p.to);
      const float head = std::min(p.head, len), tail = std::max(0.0f, p.head - dr::kPulseLength);
      if (head - tail < 1.0f) continue;
      const pl::Vec d{(p.to.x - p.from.x) / len, (p.to.y - p.from.y) / len, (p.to.z - p.from.z) / len};
      draw({p.from.x + d.x * tail, p.from.y + d.y * tail, p.from.z + d.z * tail},
           {p.from.x + d.x * head, p.from.y + d.y * head, p.from.z + d.z * head});
    }
  }
  return gdl;
}

// Shooting drones. shot_create's hook (PdShotCreated, every PC, every player's shot; r1 frame:
// the start at 144(r1), r31 = the hand): on the shooter's own PC, a shot whose line passes
// within kHitRadius of another player's drone hits it, for the shot function's own damage
// (funcdef +0x1C, N64 funcdef_shoot.damage: the Falcon's 1). As the Swap Mine's test
// (PdSwapShotHit). The hit is sent to the drone's owner at the next tick.
void PdDroneShotHit(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);  // g_Vars.currentplayer: the shooter
  if (!player || player != pl::Player(base, 0)) return;          // decided on the shooter's PC
  const uint32_t hand = player + pd::custom::kPlayerHands + ctx.r31.u32 * pd::custom::kHandSize;
  const pl::Vec from = pl::LoadVec(base, ctx.r1.u32 + 144);
  const pl::Vec end = pl::LoadVec(base, hand + pd::ricochet::kHandHitPos);  // where the shot ended
  const float sx = end.x - from.x, sy = end.y - from.y, sz = end.z - from.z;
  const float len2 = sx * sx + sy * sy + sz * sz;
  if (len2 < 1.0f) return;
  const float len = std::sqrt(len2);
  const float reach = (len + dr::kHitRadius) / len;  // a drone against the wall it hit
  float damage = 1.0f;
  {
    const uint8_t weapon = base[hand], function = base[hand + 3] & 1;
    const uint32_t def = pl::LoadU32(base, pd::custom::kWeapons + uint32_t(weapon) * 4);
    const uint32_t func = def ? pl::LoadU32(base, def + 0x14 + uint32_t(function) * 4) : 0;
    const float d = func ? pl::LoadF32(base, func + 0x1C) : 1.0f;
    if (d > 0.0f && d < 100.0f) damage = d;
  }
  dr::ForEachDrone(base, [&](uint32_t prop, uint32_t obj, int slot) {
    if (slot == 0) return;  // this PC's player's own drone
    const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
    const float t = std::clamp(((at.x - from.x) * sx + (at.y - from.y) * sy + (at.z - from.z) * sz) / len2, 0.0f, reach);
    const pl::Vec p{from.x + sx * t, from.y + sy * t, from.z + sz * t};
    const float dx = p.x - at.x, dy = p.y - at.y, dz = p.z - at.z;
    if (dx * dx + dy * dy + dz * dz > dr::kHitRadius * dr::kHitRadius) return;
    dr::g_hits_out.push_back({dr::NameOf(base, slot), dr::NameOf(base, 0), damage});
    dr::g_sparks.push_back({p, {sx / len, sy / len, sz / len}});
  });
}

// A move, here: where this PC's copy of the owner's drone heads (PdDroneMoveCopies).
void PdDroneSetGoal(const pd::drone::Move& m) {
  pd::drone::Goal& g = pd::drone::g_goal[m.owner];
  g.active = true;
  g.x = m.x, g.y = m.y, g.z = m.z;
  g.speed = m.speed;
  g.snap = m.snap != 0;
  g.yaw = m.yaw;
  g.silent = 0.0f;
  if (m.snap) g.turned = false;  // a snap turns at once too
}

// A move for every PC: kept here, and sent to the others.
void PdDroneSend(PPCContext& ctx, uint8_t* base, const pd::drone::Move& m) {
  PdDroneSetGoal(m);
  const std::vector<uint8_t> data = pd::drone::EncodeMove(m);
  pd::netmsg::Send(ctx, base, pd::drone::kChannel, data.data(), data.size());
}

// A drone packet from another PC.
void PdDroneOnPacket(const pd::netmsg::Packet& p) {
  namespace dr = pd::drone;
  if (p.data.empty()) return;
  if (p.data[0] == dr::kMove) {
    dr::Move m;
    if (!dr::DecodeMove(p.data, &m)) return;
    PdDroneSetGoal(m);
  } else if (p.data[0] == dr::kAttack) {
    dr::Attack a;
    if (dr::DecodeAttack(p.data, &a)) PdDroneAttackSet(a);
  } else if (p.data[0] == dr::kHit) {
    dr::Hit h;
    if (dr::DecodeHit(p.data, &h)) dr::g_hits_in.push_back(h);  // the owner's PC applies it (brain)
  } else if (p.data[0] == dr::kDestroyed) {
    size_t at = 1;
    std::string owner;
    if (pd::netmsg::GetName(p.data, &at, &owner)) dr::g_destroyed_in.push_back(owner);  // freed at the tick
  }
}

// Every PC, every frame: each drone copy moves toward its owner's goal.
void PdDroneMoveCopies(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  dr::ForEachDrone(base, [&](uint32_t prop, uint32_t obj, int slot) {
    auto it = dr::g_goal.find(dr::NameOf(base, slot));
    if (it == dr::g_goal.end() || !it->second.active) return;
    dr::Goal& g = it->second;
    // Thrown physics are not synced: on another PC this copy may still be flying (or
    // falling out of the level). End its flight as obj_free_projectile does: the record
    // marked free (PROJECTILEFLAG_FREE), obj->projectile cleared, OBJHFLAG_PROJECTILE off.
    if (const uint32_t flight = pl::LoadU32(base, obj + dr::kObjProjectile)) {
      pl::StoreU32(base, flight, pl::LoadU32(base, flight) | 0x80000000u);
      pl::StoreU32(base, obj + dr::kObjProjectile, 0);
      pl::StoreU32(base, obj + dr::kObjHidden, pl::LoadU32(base, obj + dr::kObjHidden) & ~0x80u);
      REXLOG_INFO("[drone] {}'s drone: flight ended (this copy was still thrown)", dr::NameOf(base, slot));
    }
    // Turn toward the heading, at most kTurn a 60th (at once after a snap).
    if (!g.turned) {
      g.shown_yaw = g.yaw;
      g.turned = true;
      dr::SetYaw(base, obj, g.shown_yaw);
    } else if (const float d = dr::AngleDiff(g.shown_yaw, g.yaw); std::fabs(d) > 0.001f) {
      g.shown_yaw += std::clamp(d, -dr::kTurn * dt60, dr::kTurn * dt60);
      dr::SetYaw(base, obj, g.shown_yaw);
    }
    pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
    const float dx = g.x - p.x, dy = g.y - p.y, dz = g.z - p.z;
    const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float step = g.speed * dt60;
    if (d < 0.01f) return;
    if (g.snap || d <= step) {
      p = {g.x, g.y, g.z};
      g.snap = false;
    } else {
      p = {p.x + dx / d * step, p.y + dy / d * step, p.z + dz / d * step};
    }
    PdDronePlace(ctx, base, prop, obj, p);
  });
}

// obj_init_matrices' autogun check (PdHookDroneMatrices): true = a drone, which takes the
// generic object path (its CamSpy model has none of the sentry's parts).
bool PdDroneMatrices(const uint8_t* base, uint32_t obj) { return pd::drone::IsDrone(base, obj); }

// autogun_tick, before the owner sends its firing (PdHookDroneFiring): a drone never fires
// the sentry's own bullets. Set on the owner's PC, the 0 goes out with the aim, so the
// other copies stay quiet too.
void PdDroneFiring(uint8_t* base, uint32_t obj) {
  if (pd::drone::IsDrone(base, obj)) base[obj + pd::drone::kGunFiring] = 0;
}

// This PC's own drone, on its player's turn (the owner's side): notice a new drone and a lost
// one, act on a Change Mode press, count the drones left (the empty Drone leaves the
// inventory once no drone is out), and fill in the HUD.
void PdDroneOwnerTick(uint8_t* base, float dt60) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  namespace cw = pd::custom;
  const uint32_t me = pl::Player(base, 0);
  if (!me) return;
  const float dt = dt60 / 60.0f;
  dr::Mine& m = dr::g_mine;
  uint32_t prop = 0, obj = 0;
  dr::ForEachDrone(base, [&](uint32_t p, uint32_t o, int slot) {
    if (slot == 0 && !obj) prop = p, obj = o;
  });
  // A new throw while a drone is out: the game frees the old sentry and the new one often
  // gets the same object, so it is told apart by its flight (the brain ends the flight at
  // take-off: a flight again is a new throw).
  const bool thrown_again = obj && obj == m.obj && m.flown && pl::LoadU32(base, obj + dr::kObjProjectile) != 0;
  if (obj && (obj != m.obj || thrown_again)) {
    m.flown = false;
    ++m.throws;
    dr::g_launcher.since_deploy60 = 0.0f;
    REXLOG_INFO("[drone] {}'s drone deployed (object {:08X}), mode {}", dr::NameOf(base, 0), obj,
                m.mode == dr::Mode::kGuard ? "Guard" : "Patrol");
  } else if (!obj && m.obj) {
    REXLOG_INFO("[drone] {}'s drone is gone", dr::NameOf(base, 0));
  }
  m.prop = prop;
  m.obj = obj;

  // Change Mode (PdDronePress): switches the drone out; with none out, the HUD says so.
  if (m.press) {
    m.press = false;
    if (obj) {
      m.mode = m.mode == dr::Mode::kGuard ? dr::Mode::kPatrol : dr::Mode::kGuard;
      REXLOG_INFO("[drone] mode: {}", m.mode == dr::Mode::kGuard ? "Guard" : "Patrol");
    } else {
      dr::g_hud_none = 2.0f;
      REXLOG_INFO("[drone] Change Mode: no drone out");
    }
  }

  // Drones left: the clip only counts while the Drone is in the hands (a weapon put away
  // returns its clip to the reserve). Empty, with no drone out, for a second (not the moment
  // between the throw and the sentry): it leaves the inventory (PdDroneTick).
  const uint32_t hand = me + cw::kPlayerHands;
  const bool holding = int8_t(base[me + cw::kPlayerWeapon]) == dr::kWeapon;
  const bool alive = GuestU32(base, me + pd::phantom::kPlayerIsDead) == 0;
  // The left hand is the detonator, but the game loads a drone into its clip too (as the Swap
  // Mine's: PdSwapFrame), one that could never be deployed. Once the right hand's clip and the
  // reserve are both empty, it goes into the right hand's clip: the last one to deploy.
  const uint32_t right_clip = hand + dr::kHandLoadedAmmo;
  const uint32_t left_clip = me + cw::kHandLeft + dr::kHandLoadedAmmo;
  const uint32_t reserve = me + dr::kPlayerAmmoHeld + dr::kAmmoType * 4;
  if (holding && pl::LoadU32(base, left_clip) > 0 && pl::LoadU32(base, right_clip) == 0 &&
      pl::LoadU32(base, reserve) == 0) {
    pl::StoreU32(base, right_clip, pl::LoadU32(base, left_clip));
    pl::StoreU32(base, left_clip, 0);
  }
  const int32_t left = int32_t(pl::LoadU32(base, reserve)) +
                       (holding ? int32_t(pl::LoadU32(base, right_clip) + pl::LoadU32(base, left_clip)) : 0);
  if (holding) m.owned = true;
  m.empty_for = m.owned && alive && left <= 0 && !obj ? m.empty_for + dt : 0.0f;
  if (m.empty_for > 1.0f && !m.remove) {
    m.remove = true;
    REXLOG_INFO("[drone] no drones left and none out: the Drone leaves the inventory");
  }
  if (m.remove && (left > 0 || obj)) {  // a drone came while it was being put away: it stays
    m.remove = false;
    REXLOG_INFO("[drone] a drone came: the Drone stays");
  }
  dr::g_hud_on = (holding || obj) && alive;
  dr::g_hud_mode = int(m.mode);
  dr::g_hud_out = obj != 0;
  dr::g_hud_left = left;
  pd::cham::Marker mark;
  const bool marked = holding && alive && obj && pd::cham::MarkerAt(base, pl::LoadVec(base, prop + pl::kPropPos), &mark);
  if (marked) {
    std::lock_guard<std::mutex> lock(dr::g_hud_mutex);
    dr::g_hud_marker = mark;
  }
  dr::g_hud_marked = marked;
  const float destroyed = dr::g_hud_destroyed.load();
  if (destroyed > 0.0f) dr::g_hud_destroyed = std::max(0.0f, destroyed - dt);
  const float none = dr::g_hud_none.load();
  if (none > 0.0f) dr::g_hud_none = std::max(0.0f, none - dt);
}

// sub_8220D220 (the Detonate press, on every PC for every player; main.cpp PdSwapPress's
// hook) is about to set player `player`'s mine bit. For a Drone holder it is Change Mode: no
// mine bit (returns true: clear it, so no remote mine goes off), and this PC's own player's
// press is acted on in PdDroneOwnerTick.
bool PdDronePress(uint8_t* base, uint32_t player) {
  namespace pl = pd::player;
  if (player > 7) return false;
  const uint32_t p = pl::Player(base, int(player));
  if (!p || int8_t(base[p + pd::custom::kPlayerWeapon]) != pd::drone::kWeapon) return false;
  if (player == 0) pd::drone::g_mine.press = true;
  return true;
}

// The empty Drone leaves this PC's player's inventory (PdDroneOwnerTick decided): out of the
// hands first (the game's unarmed, weapon 1), then removed.
void PdDroneRemoveEmpty(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  dr::Mine& m = dr::g_mine;
  const uint32_t me = pl::Player(base, 0);
  if (!m.remove || !me) return;
  if (int8_t(base[me + pd::custom::kPlayerWeapon]) == dr::kWeapon) {
    PdPhantomEquip(ctx, base, 1);
    return;
  }
  PdPhantomRemove(ctx, base, dr::kWeapon);
  m.remove = false;
  m.owned = false;
  m.empty_for = 0.0f;
}

// Frees this PC's copy of `owner`'s drone as laptop_deploy frees the old sentry:
// obj_free_permanently (sub_822129C8: r3 obj, r4 1, r5 0). The copy on each PC is freed by
// that PC (the kDestroyed message, or PdDroneOrphans); the explosion comes from the owner's
// PC (PdDroneBrainTick). False: this PC has no copy of it.
void PdDroneFreeObj(PPCContext& ctx, uint8_t* base, uint32_t obj) {
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x600;
  call.r3.u64 = obj;
  call.r4.u64 = 1;
  call.r5.u64 = 0;
  sub_822129C8(call, base);  // obj_free_permanently
}
bool PdDroneFreeCopy(PPCContext& ctx, uint8_t* base, const std::string& owner, const char* why) {
  namespace dr = pd::drone;
  uint32_t found = 0;
  dr::ForEachDrone(base, [&](uint32_t prop, uint32_t obj, int slot) {
    if (!found && dr::NameOf(base, slot) == owner) found = obj;
  });
  if (!found) return false;
  PdDroneFreeObj(ctx, base, found);
  dr::g_shown.erase(owner);
  REXLOG_INFO("[drone] {}'s drone freed here ({})", owner, why);
  return true;
}

// Every PC, every frame: a drone whose owner has gone silent for kOwnerGone (they left the
// match; pd_drone.h Goal) is freed here, or it would hover there for the rest of the match.
void PdDroneOrphans(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace dr = pd::drone;
  std::vector<std::string> gone;
  for (auto& [owner, g] : dr::g_goal) {
    if (g.active && (g.silent += dt60 / 60.0f) > dr::kOwnerGone) gone.push_back(owner);
  }
  for (const std::string& owner : gone) {
    dr::g_goal.erase(owner);  // (a drone that simply ended has no copy left to free)
    PdDroneFreeCopy(ctx, base, owner, "its owner sent nothing for 5 s: left the match");
  }
}

// ---- The drone's targets (the owner's PC) ----

float PdDroneDist(const pd::player::Vec& a, const pd::player::Vec& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// Where the drone looks at a body: its chest (pd_chr.h's BotBody works for players too).
pd::player::Vec PdDroneAimPoint(const uint8_t* base, uint32_t chr) {
  pd::player::Vec feet, head;
  pd::chr::BotBody(base, chr, &feet, &head);
  return {feet.x, feet.y + (head.y - feet.y) * pd::drone::kAimHeight, feet.z};
}

// A clear line from `from` to `to`: no wall, floor, ceiling or door on it. The game's own
// collision test (PdSwapLineClear: cd_test_los, rooms looked up from `from`). The Carom's
// visible-geometry test used before let the drone see and fly through walls and doors (the
// user's hands-on). Panes of glass count (it flew through Felicity's, 2026-12-29); other objects
// are left out: the drone is one itself, and a line starting inside it could stop on it (so it
// sees over crates).
// The test is run both ways: it only checks the walls of the rooms it walks through from
// its start, so from one side it can miss a wall that belongs to the rooms on the other
// (the third hands-on: a Guard drone in Felicity's room 1 shot through the wall; a sweep
// found 261 of 418 lines around it clear one way only).
bool PdDroneSees(PPCContext& ctx, uint8_t* base, const pd::player::Vec& from, const pd::player::Vec& to) {
  return PdSwapLineClear(ctx, base, from, to, kSwapCdWalls) && PdSwapLineClear(ctx, base, to, from, kSwapCdWalls) &&
         !GlassBetween(base, {from.x, from.y, from.z}, {to.x, to.y, to.z});
}

// How far from `from` along the unit direction `dir` the first wall or door is, up to
// `reach` (reach = none that close). Tested both ways, as PdDroneSees: from the drone's side
// the game's test can miss a wall of the rooms beyond. The hit point is the game's
// (cd_get_obstacle_pos); an end point in no room at all counts as a wall at `reach`.
float PdDroneWallDist(PPCContext& ctx, uint8_t* base, const pd::player::Vec& from, const pd::player::Vec& dir,
                      float reach) {
  namespace pl = pd::player;
  pl::Vec to{from.x + dir.x * reach, from.y + dir.y * reach, from.z + dir.z * reach};
  rico::Vec pane;
  if (GlassBetween(base, {from.x, from.y, from.z}, {to.x, to.y, to.z}, &pane)) {  // look no farther than that
    to = {pane.x, pane.y, pane.z};
    reach = PdDroneDist(from, to);
  }
  for (int way = 0; way < 2; ++way) {
    const pl::Vec& a = way == 0 ? from : to;
    const pl::Vec& b = way == 0 ? to : from;
    const RicoScratch s(ctx);
    const uint32_t rooms = RicoSafeRooms(base, s, RicoRoomsAt(ctx, base, s, {a.x, a.y, a.z}));
    if (pl::LoadS16(base, rooms) < 0) {
      if (way == 0) return 0.0f;  // the drone itself in no room: inside a wall
      return reach * 0.999f;      // the far end in no room: a wall just about there
    }
    RicoStoreVec(base, s.from, {a.x, a.y, a.z});
    RicoStoreVec(base, s.to, {b.x, b.y, b.z});
    PPCContext call = ctx;
    call.r1.u64 = s.Stack();
    call.r3.u64 = s.from;
    call.r4.u64 = rooms;
    call.r5.u64 = s.to;
    call.r6.u64 = kSwapCdWalls;
    sub_820E4E88(call, base);  // cd_test_los_oobok_findclosest_autoflags: 0 = it hit something
    if (call.r3.s32 != 0) continue;
    call.r3.u64 = s.hit;
    call.r4.u64 = 0;
    call.r5.u64 = 0;
    sub_820DDDC0(call, base);  // cd_get_obstacle_pos
    const pl::Vec hit = pl::LoadVec(base, s.hit);
    const float d = (hit.x - from.x) * dir.x + (hit.y - from.y) * dir.y + (hit.z - from.z) * dir.z;
    return std::clamp(d, 0.0f, reach);
  }
  return reach;
}

// Keeps the drone's body out of walls and doors: in 10 directions around its centre (the 4
// sides, the 4 diagonals, up, down) a wall closer than its radius pushes it back out, as
// far as it went in. The flight's own step test only looks ahead of the centre, so its
// sides (the CamSpy is ~50 across at kDrawScale) and its bob could sink into a wall.
pd::player::Vec PdDroneKeepClear(PPCContext& ctx, uint8_t* base, const pd::player::Vec& pos) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  static const float kD = 0.7071068f;
  static const pl::Vec dirs[10] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {kD, 0, kD},
                                   {kD, 0, -kD}, {-kD, 0, kD}, {-kD, 0, -kD}, {0, 1, 0}, {0, -1, 0}};
  pl::Vec push{};
  for (const pl::Vec& dir : dirs) {
    const float radius = dir.y != 0.0f ? dr::kClearUpDown : dr::kClearSide;
    const float d = PdDroneWallDist(ctx, base, pos, dir, radius);
    if (d >= radius) continue;
    push = {push.x - dir.x * (radius - d), push.y - dir.y * (radius - d), push.z - dir.z * (radius - d)};
  }
  // At most kClearSide a frame: a drone wedged between two walls is not thrown across a room.
  const float n = std::sqrt(push.x * push.x + push.y * push.y + push.z * push.z);
  if (n > dr::kClearSide) push = {push.x / n * dr::kClearSide, push.y / n * dr::kClearSide, push.z / n * dr::kClearSide};
  return {pos.x + push.x, pos.y + push.y, pos.z + push.z};
}

// Where the drone keeps itself in Guard: above the owner's head (kGuardHeight over their
// floor, lower under a low ceiling), a little behind them.
pd::player::Vec PdDroneGuardPoint(PPCContext& ctx, uint8_t* base, uint32_t owner_chr) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  pl::Vec feet, head;
  pd::chr::BotBody(base, owner_chr, &feet, &head);
  const uint32_t owner = pl::Player(base, 0);
  const float yaw = owner ? -pl::LoadF32(base, owner + pl::kTheta) * 3.14159265f / 180.0f : 0.0f;
  const float x = feet.x - std::sin(yaw) * dr::kGuardBehind, z = feet.z - std::cos(yaw) * dr::kGuardBehind;
  const pl::Vec chest{feet.x, feet.y + 120.0f, feet.z};
  for (const float h : {dr::kGuardHeight, dr::kGuardHeight - 30.0f, dr::kGuardHeight - 60.0f}) {
    // Room for the drone there (its top 30 above): the line from the chest stays clear.
    // Out of the walls too: behind an owner backed up to a wall, the point is in the wall.
    if (PdDroneSees(ctx, base, chest, {x, feet.y + h + 30.0f, z})) {
      pl::Vec p{x, feet.y + h, z};
      for (int i = 0; i < 3; ++i) p = PdDroneKeepClear(ctx, base, p);
      return p;
    }
  }
  return PdDroneKeepClear(ctx, base, {feet.x, feet.y + dr::kGuardHeight - 60.0f, feet.z});
}

// Is a chr dying or dead? A simulant's action says so (pd_chr.h IsDown); a player's chr
// does not, its player's isdead (+224) does.
bool PdDroneChrDown(const uint8_t* base, uint32_t chr) {
  if (pd::chr::IsDown(base, chr)) return true;
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pd::player::Player(base, n);
    if (player && ChrOfProp(base, pd::player::PropOf(base, player)) == chr) return GuestU32(base, player + 224) != 0;
  }
  return false;
}

// A chr's name for the logs: a player's gamertag, or "simulant N".
std::string PdDroneChrName(const uint8_t* base, uint32_t chr) {
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pd::player::Player(base, n);
    if (player && ChrOfProp(base, pd::player::PropOf(base, player)) == chr) return pd::drone::NameOf(base, n);
  }
  const int bot = pd::chr::BotNumber(base, chr);
  return bot >= 0 ? "simulant " + std::to_string(bot + 1) : "?";
}

// The nearest enemy of the owner (players and simulants; teammates in a team match are not:
// the game's chr_compare_teams decides) that the drone can see: within lock_range of the
// drone, or in Guard (guard_owner != 0) within guard_radius of the owner. 0 = none.
// A chr hidden from the drones: cloaked (a Chameleon holder, the cloaking device) while the
// host's pd_drone_sees_cloaked is off.
bool PdDroneCloakHides(const uint8_t* base, uint32_t chr) {
  return !pd::drone::g_rules.sees_cloaked &&
         (pd::player::LoadU32(base, chr + pd::cham::kChrHidden) & pd::cham::kChrHiddenCloaked) != 0;
}

uint32_t PdDroneFindTarget(PPCContext& ctx, uint8_t* base, uint32_t drone_prop, uint32_t owner_chr,
                           uint32_t guard_owner) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  if (!owner_chr) return 0;
  const pl::Vec centre = guard_owner ? pl::LoadVec(base, pl::PropOf(base, guard_owner) + pl::kPropPos) : dr::g_brain.pos;
  const float range = float(guard_owner ? dr::g_rules.guard_radius : dr::g_rules.lock_range);
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  uint32_t best = 0;
  float best_d = 1e30f;
  for (int i = 0; i < pd::chr::ChrCount(base); ++i) {
    const uint32_t chr = pl::LoadU32(base, pd::chr::kMpAllChrPtrs + uint32_t(i) * 4);
    if (chr == owner_chr || !pd::chr::IsLiveChr(base, chr) || PdDroneChrDown(base, chr)) continue;
    if (PdDroneCloakHides(base, chr)) continue;
    const pl::Vec aim = PdDroneAimPoint(base, chr);
    const float d = PdDroneDist(centre, aim);
    if (d > range || d >= best_d) continue;
    if (!SimsEnemies(ctx, base, scratch, owner_chr, chr)) continue;
    if (!PdDroneSees(ctx, base, dr::g_brain.pos, aim)) continue;
    best = chr;
    best_d = d;
  }
  return best;
}

// The patrol's centre moves to where the drone is (on the floor under it, + kHover).
void PdDroneAnchorHere(PPCContext& ctx, uint8_t* base, uint32_t drone_prop) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  dr::Brain& b = dr::g_brain;
  const TestGround g = TestFindGround(ctx, base, b.pos, pl::LoadS16(base, drone_prop + pl::kPropRooms), 0);
  if (g.room >= 0 && b.pos.y - g.ground < 400.0f) b.anchor_ground = g.ground;
  b.anchor = {b.pos.x, b.anchor_ground + dr::kHover, b.pos.z};
}

// A patrol point for the brain: a random point within the patrol radius of the anchor, at
// kHover over a floor near the anchor's height, reached in a straight line with no wall on
// the way or within kPastWall past it, and with no ceiling below it. False: none found
// (in a few tries; the next frame tries again).
bool PdDronePatrolPoint(PPCContext& ctx, uint8_t* base, uint32_t prop, pd::player::Vec* out) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  static std::mt19937 rng(std::random_device{}());
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  std::uniform_real_distribution<float> height(dr::kHoverLow, dr::kHoverHigh);
  const dr::Brain& b = dr::g_brain;
  const float radius = float(dr::g_rules.patrol_radius);
  for (int tries = 0; tries < 4; ++tries) {
    const float x = b.anchor.x + u(rng) * radius, z = b.anchor.z + u(rng) * radius;
    const TestGround g = TestFindGround(ctx, base, {x, b.pos.y, z}, pl::LoadS16(base, prop + pl::kPropRooms), 0);
    if (g.room < 0 || std::fabs(g.ground - b.anchor_ground) > dr::kStepHeight) continue;
    const pl::Vec to{x, g.ground + height(rng), z};  // a random height: it moves in x, y and z
    // The way there is clear, and kPastWall beyond (it is not against a wall).
    const float len = std::max(1.0f, PdDroneDist(b.pos, to));
    const float k = 1.0f + dr::kPastWall / len;
    if (!PdDroneSees(ctx, base, b.pos, {b.pos.x + (to.x - b.pos.x) * k, b.pos.y + (to.y - b.pos.y) * k,
                                        b.pos.z + (to.z - b.pos.z) * k})) {
      continue;
    }
    // Room above and below it: from just over its floor to 30 above it.
    if (!PdDroneSees(ctx, base, {x, g.ground + 20.0f, z}, {x, to.y + 30.0f, z})) continue;
    *out = to;
    return true;
  }
  return false;
}

// A drone just deployed: it starts at the front end of the launcher's rail and flies the way its owner looks.
// (The throw itself starts below the eyes: a drone that hovered there looked as if it came from under the gun.)
void PdDroneLeaveRail(PPCContext& ctx, uint8_t* base, uint32_t player, pd::drone::Brain& b) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  b.launch_to = b.pos;
  if (!player) return;
  const dr::Launcher& l = dr::g_launcher;
  const pl::Vec eye = pl::LoadVec(base, player + pl::kCamPos), look = pl::LoadVec(base, player + pl::kCamLook);
  const bool rail = l.known && pl::LoadU32(base, pl::kLevelFrames) - l.frame < 10;
  if (rail && PdDroneSees(ctx, base, eye, l.end)) b.pos = l.end;
  // As far ahead as it is clear, but never onto the floor or the ceiling: mostly level.
  const float y = std::clamp(look.y, -0.25f, 0.5f), n = std::sqrt(look.x * look.x + y * y + look.z * look.z);
  const pl::Vec dir{look.x / n, y / n, look.z / n};
  const float ahead = std::max(0.0f, PdDroneWallDist(ctx, base, b.pos, dir, dr::kLaunchFar + dr::kBody * 2.0f) - dr::kBody * 2.0f);
  b.launch_to = {b.pos.x + dir.x * ahead, b.pos.y + dir.y * ahead, b.pos.z + dir.z * ahead};
  const float v = std::min(dr::kLaunchSpeed, ahead * dr::kAccel);  // it stops before the wall
  b.vel = {dir.x * v, dir.y * v, dir.z * v};
  b.launch60 = dr::kLaunch60;
  REXLOG_INFO("[drone] leaves the {} at {:.0f} {:.0f} {:.0f}, {:.0f} units ahead", rail ? "rail" : "hand", b.pos.x, b.pos.y, b.pos.z, ahead);
}

// The owner's PC flies its drone (pd_drone.h "How it flies"), once a frame.
void PdDroneBrainTick(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  dr::Brain& b = dr::g_brain;
  dr::Mine& m = dr::g_mine;
  if (!m.obj) {
    b = {};
    return;
  }
  const std::string me = dr::NameOf(base, 0);
  if (b.obj != m.obj || b.throw_id != m.throws) {
    // Just deployed: it takes off where the throw left the hand. Its flight is ended here
    // (and on the other PCs by the snap move), and it rises to its hover height there.
    b = {};
    b.obj = m.obj;
    b.throw_id = m.throws;
    m.flown = true;
    if (const uint32_t flight = pl::LoadU32(base, m.obj + dr::kObjProjectile)) {
      pl::StoreU32(base, flight, pl::LoadU32(base, flight) | 0x80000000u);
      pl::StoreU32(base, m.obj + dr::kObjProjectile, 0);
      pl::StoreU32(base, m.obj + dr::kObjHidden, pl::LoadU32(base, m.obj + dr::kObjHidden) & ~0x80u);
    }
    b.pos = pl::LoadVec(base, m.prop + pl::kPropPos);
    const uint32_t player = pl::Player(base, 0);
    PdDroneLeaveRail(ctx, base, player, b);
    b.hp = dr::g_rules.health;
    const TestGround g = TestFindGround(ctx, base, b.pos, pl::LoadS16(base, m.prop + pl::kPropRooms), 0);
    b.anchor_ground = g.room >= 0 ? g.ground : b.pos.y - dr::kHover;
    b.anchor = {b.pos.x, b.anchor_ground + dr::kHover, b.pos.z};
    b.goal = b.launch_to;
    b.state = dr::State::kHold;
    b.hold = 1.0f;
    b.yaw = player ? -pl::LoadF32(base, player + pl::kTheta) * 3.14159265f / 180.0f : 0.0f;  // the way the owner looks
    PdDroneSend(ctx, base, {me, 1, b.pos.x, b.pos.y, b.pos.z, 1.0f, b.yaw});
    REXLOG_INFO("[drone] takes off at {:.0f} {:.0f} {:.0f}, floor {:.0f}{}", b.pos.x, b.pos.y, b.pos.z, b.anchor_ground,
                g.room >= 0 ? "" : " (no floor found: guessed)");
    return;
  }
  const float dt = dt60 / 60.0f;
  b.age += dt;

  // Toughness: the hits other PCs sent; at no health left it blows up (prop_explode, the
  // Laptop's explosion credited to the owner: every PC's copy goes with it), and the
  // cooldown starts (PdDroneOwnerTick sees it gone).
  for (const dr::Hit& h : dr::g_hits_in) {
    if (h.owner != me) continue;
    b.hp -= h.damage;
    REXLOG_INFO("[drone] hit by {} for {:.2f}: {:.2f} left", h.shooter, h.damage, b.hp);
  }
  dr::g_hits_in.clear();
  for (const dr::Boom& e : dr::g_booms) {
    const float d = PdDroneDist(pl::LoadVec(base, m.prop + pl::kPropPos), e.at);
    if (e.radius <= 0.0f || d >= e.radius || e.damage <= 0.0f) continue;
    // A throw while a drone is out: the game blows up the old one (a Laptop explosion) just
    // after the new one takes off there. That one is not the new drone's damage.
    if (e.type == dr::kExplosionLaptop && b.age < 1.0f) continue;
    const float hurt = e.damage * dr::kBoomScale * (1.0f - d / e.radius);
    b.hp -= hurt;
    REXLOG_INFO("[drone] explosion (type {}) {:.0f} away: {:.2f} damage, {:.2f} left", e.type, d, hurt, b.hp);
  }
  if (b.blown) return;
  if (b.hp <= 0.0f) {
    // The Laptop's explosion where it is, credited to the owner (the game sends it to every
    // PC; a source id no prop has), then every PC frees its copy (kDestroyed; this PC's at
    // once). PdDroneOwnerTick then sees it gone and starts the cooldown.
    const uint32_t owner_chr = ChrOfProp(base, pl::PropOf(base, pl::Player(base, 0)));
    PdPhantomExplode(ctx, base, pl::LoadVec(base, m.prop + pl::kPropPos), m.prop, dr::kExplosionLaptop,
                     PdDroneMpNumber(base, owner_chr), kPhantomNoSource);
    b.blown = true;
    REXLOG_INFO("[drone] shot down: blown up");
    const std::vector<uint8_t> data = dr::EncodeDestroyed(me);
    pd::netmsg::Send(ctx, base, dr::kChannel, data.data(), data.size());
    PdDroneFreeCopy(ctx, base, me, "shot down");
    dr::g_hud_destroyed = 3.0f;
    return;
  }

  const uint32_t owner = pl::Player(base, 0);
  const uint32_t owner_chr = owner ? ChrOfProp(base, pl::PropOf(base, owner)) : 0;
  const bool owner_alive = owner_chr && GuestU32(base, owner + pd::phantom::kPlayerIsDead) == 0 &&
                           pd::chr::IsLiveChr(base, owner_chr);
  const bool guard = m.mode == dr::Mode::kGuard;  // live: Change Mode switches it

  // Guard: the owner's trail (a point every kTrailSeconds, at the drone's guard height).
  if (guard && owner_alive) {
    b.trail_due -= dt;
    if (b.trail_due <= 0.0f) {
      b.trail_due = dr::kTrailSeconds;
      b.trail.push_back(PdDroneGuardPoint(ctx, base, owner_chr));
      if (b.trail.size() > dr::kTrailMax) b.trail.pop_front();
    }
  } else {
    b.trail.clear();
  }

  // The target: kept while it lives and is near, lost after kLoseSeconds out of sight.
  if (b.target) {
    const char* why = nullptr;
    if (!pd::chr::IsLiveChr(base, b.target) || PdDroneChrDown(base, b.target)) {
      why = "down";
    } else if (PdDroneCloakHides(base, b.target)) {
      why = "cloaked";
    } else {
      const pl::Vec aim = PdDroneAimPoint(base, b.target);
      const pl::Vec centre = guard && owner_alive ? pl::LoadVec(base, pl::PropOf(base, owner) + pl::kPropPos) : b.pos;
      const float range = guard && owner_alive ? float(dr::g_rules.guard_radius) : float(dr::g_rules.lose_range);
      if (PdDroneDist(centre, aim) > range) {
        why = guard ? "away from the owner" : "outrun";
      } else if (PdDroneSees(ctx, base, b.pos, aim)) {
        b.seen = aim;
        b.unseen = 0.0f;
      } else if ((b.unseen += dt) > dr::kLoseSeconds) {
        why = "out of sight";
      }
    }
    if (why) {
      REXLOG_INFO("[drone] lost {} ({})", PdDroneChrName(base, b.target), why);
      b.target = 0;
      b.state = dr::State::kHold;
      b.hold = 1.0f;
      if (!guard || !owner_alive) PdDroneAnchorHere(ctx, base, m.prop);  // patrol where it lost it
    }
  }
  // A new target: the nearest enemy in range that it can see (every kScanSeconds).
  if (!b.target && b.launch60 <= 0.0f && (b.scan -= dt) <= 0.0f) {
    b.scan = dr::kScanSeconds;
    const uint32_t found = PdDroneFindTarget(ctx, base, m.prop, owner_chr, guard && owner_alive ? owner : 0);
    if (found) {
      b.target = found;
      b.seen = PdDroneAimPoint(base, found);
      b.unseen = 0.0f;
      b.state = dr::State::kChase;
      REXLOG_INFO("[drone] locks on {} ({:.0f} away)", PdDroneChrName(base, found), PdDroneDist(b.pos, b.seen));
    }
  }

  // Where it goes, and how fast.
  float speed = dr::g_rules.patrol_speed;
  if (b.launch60 > 0.0f) {  // still leaving the launcher
    b.launch60 -= dt60;
    b.goal = b.launch_to;
  } else if (b.target) {
    // Chase: toward where it last saw the target, stopping kKeepAway short (that line was
    // clear, so the way there is too). Guard: never more than guard_radius from the owner.
    b.state = dr::State::kChase;
    speed = dr::g_rules.chase_speed;
    const float d = PdDroneDist(b.pos, b.seen);
    const float f = d > dr::kKeepAway ? (d - dr::kKeepAway) / d : 0.0f;
    b.goal = {b.pos.x + (b.seen.x - b.pos.x) * f, b.pos.y + (b.seen.y - b.pos.y) * f, b.pos.z + (b.seen.z - b.pos.z) * f};
    if (guard && owner_alive) {
      const pl::Vec home = PdDroneGuardPoint(ctx, base, owner_chr);
      const float out = PdDroneDist(home, b.goal), r = float(dr::g_rules.guard_radius) * 0.5f;
      if (out > r) {
        const float k = r / out;
        b.goal = {home.x + (b.goal.x - home.x) * k, home.y + (b.goal.y - home.y) * k, home.z + (b.goal.z - home.z) * k};
      }
    }
  } else if (guard && owner_alive) {
    // Follow: to the owner if it can see where they are now, else to the newest trail
    // point it can see, else (or when far behind) jump to them.
    b.state = dr::State::kFollow;
    const pl::Vec home = PdDroneGuardPoint(ctx, base, owner_chr);
    bool found = false;
    if (PdDroneSees(ctx, base, b.pos, home)) {
      b.goal = home;
      found = true;
    } else {
      for (size_t i = b.trail.size(), tests = 0; i-- > 0 && tests < 6; ++tests) {
        if (PdDroneSees(ctx, base, b.pos, b.trail[i])) {
          b.goal = b.trail[i];
          found = true;
          break;
        }
      }
    }
    b.lost_owner = found ? 0.0f : b.lost_owner + dt;
    if (b.lost_owner > dr::kLoseSeconds || PdDroneDist(b.pos, home) > dr::kRegroup) {
      REXLOG_INFO("[drone] guard: jumps back to its owner ({:.0f} away)", PdDroneDist(b.pos, home));
      b.pos = b.goal = home;
      b.vel = {};
      b.lost_owner = 0.0f;
      b.trail.clear();
      PdDroneSend(ctx, base, {me, 1, b.pos.x, b.pos.y, b.pos.z, 1.0f, b.yaw});
      b.send_due = dr::kSendFrames;
      return;
    }
    speed = dr::g_rules.patrol_speed;
  } else {
    // Patrol (also Guard while the owner is dead): hover a moment, then zip to a new point.
    if (b.state == dr::State::kFollow || b.state == dr::State::kChase) {
      PdDroneAnchorHere(ctx, base, m.prop);
      b.state = dr::State::kHold;
      b.hold = 1.0f;
      b.goal = b.pos;
    }
    if (b.state == dr::State::kHold) {
      b.hold -= dt;
      if (b.hold <= 0.0f) {
        pl::Vec to;
        if (PdDronePatrolPoint(ctx, base, m.prop, &to)) {
          b.goal = to;
          b.state = dr::State::kZip;
          REXLOG_INFO("[drone] patrol: to {:.0f} {:.0f} {:.0f}", to.x, to.y, to.z);
        }
      }
    } else if (PdDroneDist(b.goal, b.pos) < dr::kArrived) {
      static std::mt19937 rng(std::random_device{}());
      b.state = dr::State::kHold;
      b.hold = std::uniform_real_distribution<float>(1.0f, 2.5f)(rng);
    }
  }

  // Ease the velocity toward the goal (slower when close), then move.
  {
    const float dx = b.goal.x - b.pos.x, dy = b.goal.y - b.pos.y, dz = b.goal.z - b.pos.z;
    const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
    pl::Vec want{};
    if (d > 0.5f) {
      const float v = std::min(speed, d * dr::kArrive);
      want = {dx / d * v, dy / d * v, dz / d * v};
    }
    const float k = std::min(1.0f, dr::kAccel * dt60);
    b.vel = {b.vel.x + (want.x - b.vel.x) * k, b.vel.y + (want.y - b.vel.y) * k, b.vel.z + (want.z - b.vel.z) * k};
    // Never into a wall or door: the step (and kBody past it, the drone's size) is line-tested
    // first. Blocked, it stops there; Patrol then picks a new point, a chase or Guard tries
    // again next frame (a door may open, the target may move).
    const float step = std::sqrt(b.vel.x * b.vel.x + b.vel.y * b.vel.y + b.vel.z * b.vel.z) * dt60;
    if (step > 0.01f) {
      const float reach = (step + dr::kBody) / step;
      const pl::Vec probe{b.pos.x + b.vel.x * dt60 * reach, b.pos.y + b.vel.y * dt60 * reach,
                          b.pos.z + b.vel.z * dt60 * reach};
      if (!PdDroneSees(ctx, base, b.pos, probe)) {
        b.vel = {};
        b.goal = b.pos;
        if (b.state == dr::State::kZip) {
          b.state = dr::State::kHold;
          b.hold = 0.5f;
        }
      }
    }
    b.pos = {b.pos.x + b.vel.x * dt60, b.pos.y + b.vel.y * dt60, b.pos.z + b.vel.z * dt60};
    const pl::Vec kept = PdDroneKeepClear(ctx, base, b.pos);
    b.pos = kept;
  }
  // Face its target; else the way it flies, when it flies; else (Guard) where the owner looks.
  if (b.target) {
    b.yaw = std::atan2(b.seen.x - b.pos.x, b.seen.z - b.pos.z);
  } else if (b.vel.x * b.vel.x + b.vel.z * b.vel.z > 0.25f) {
    b.yaw = std::atan2(b.vel.x, b.vel.z);
  } else if (guard && owner_alive) {
    b.yaw = -pl::LoadF32(base, owner + pl::kTheta) * 3.14159265f / 180.0f;
  }

  // Fire: both modes blast a target in reach, each at its own rate (pd_drone.h, "How its fire
  // looks"). Damage is dealt here, on the owner's PC, at once (a blast's hit is decided as
  // it is fired, as a shot's is).
  {
    const bool in_sight = b.target && b.unseen == 0.0f;
    const pl::Vec aim = in_sight ? b.seen : pl::Vec{};
    const float d = in_sight ? PdDroneDist(b.pos, aim) : 0.0f;
    const pl::Vec dir = in_sight && d > 0.1f ? pl::Vec{(aim.x - b.pos.x) / d, (aim.y - b.pos.y) / d, (aim.z - b.pos.z) / d}
                                              : pl::Vec{};
    // The target by its name on every PC (a gamertag, or "#" and a simulant's number).
    const std::string name = in_sight ? PdDroneTargetName(base, b.target) : std::string();
    // Each mode has its own damage, rate and accuracy (the host's rules).
    const float damage = guard ? dr::g_rules.blast_damage : dr::g_rules.patrol_damage;
    const float interval = guard ? dr::g_rules.blast_interval : dr::g_rules.patrol_interval;
    const int accuracy = guard ? dr::g_rules.blast_accuracy : dr::g_rules.patrol_accuracy;
    b.blast_due -= dt;
    if (!name.empty() && d <= dr::kBlastRange && b.blast_due <= 0.0f) {
      // Not every blast hits (accuracy %): a miss flies past the target, to a side `miss`
      // picks (the same on every PC), and does no damage.
      static std::mt19937 rng(std::random_device{}());
      const bool hits = std::uniform_int_distribution<int>(0, 99)(rng) < accuracy;
      const uint8_t miss = hits ? 0 : uint8_t(std::uniform_int_distribution<int>(1, 255)(rng));
      b.blast_due = interval;
      PdDroneAttackSend(ctx, base, {me, dr::kPulse, name, miss});
      PdGasNoteShot(base, 0, b.pos, aim, false);  // gas in its way
      if (hits) PdDroneDamage(ctx, base, b.target, damage, dir, guard ? 1 : 0);
      REXLOG_INFO("[drone] blast at {} ({:.0f} away, {}): {}", name, d, guard ? "Guard" : "Patrol", hits ? "hit" : "miss");
    }
  }

  // Every kSendFrames: where it will be then (the bob added), at the speed that gets this
  // PC's copy there in time.
  b.send_due -= dt60;
  if (b.send_due > 0.0f) return;
  b.send_due += dr::kSendFrames;
  const float bob = dr::kBobHeight * std::sin(6.2831853f * b.age / dr::kBobSeconds);
  const pl::Vec ahead{b.pos.x + b.vel.x * dr::kSendFrames, b.pos.y + b.vel.y * dr::kSendFrames + bob,
                      b.pos.z + b.vel.z * dr::kSendFrames};
  const pl::Vec now = pl::LoadVec(base, m.prop + pl::kPropPos);
  const float gap = std::sqrt((ahead.x - now.x) * (ahead.x - now.x) + (ahead.y - now.y) * (ahead.y - now.y) +
                              (ahead.z - now.z) * (ahead.z - now.z));
  PdDroneSend(ctx, base, {me, 0, ahead.x, ahead.y, ahead.z, std::max(0.05f, gap / dr::kSendFrames), b.yaw});
}

// The thrown-projectile maker's Laptop check (PdHookDroneDeployCheck): the Drone throws a
// sentry too.
// laptop_deploy (sub_8221E5C8) blows up a player's old sentry when they throw a new one, at
// the old prop's position (prop+8, its rooms prop+58: r4 and r5 of the explosion call at
// 0x8221E678; r11 = that prop). On the thrower's PC the throw has already moved a drone's
// object to the launch point (the fifth hands-on: a blast at the new drone and its owner),
// so a drone's blast is put where this PC last drew it, in that spot's rooms.
void PdDroneReplaceBlast(PPCContext& ctx, uint8_t* base, PPCRegister& pos, PPCRegister& rooms, uint32_t prop) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  const uint32_t obj = prop ? pl::LoadU32(base, prop + 4) : 0;  // prop->obj
  if (!dr::IsDrone(base, obj)) return;
  const auto it = dr::g_last_pos.find(obj);
  if (it == dr::g_last_pos.end()) return;
  const pl::Vec at = it->second;
  const pl::Vec was = pl::LoadVec(base, pos.u32);
  // The position and rooms go in a block of our own, not below the game's stack as elsewhere:
  // here the game itself makes the call, with its stack right under r1, and explosion_create
  // (sub_821476E8) reads the room list again at its very end, for the message to the other PCs.
  // On the stack it was overwritten by then, and its room 0 crashed every PC that got it.
  static uint32_t scratch = 0;
  if (!scratch) scratch = rex::system::kernel_state()->memory()->SystemHeapAlloc(48);
  if (!scratch) return;
  const RicoScratch s(ctx);
  const uint32_t found = RicoSafeRooms(base, s, RicoRoomsAt(ctx, base, s, {at.x, at.y, at.z}));
  if (pl::LoadS16(base, found) < 0) return;  // no room there: keep the game's
  pl::StoreVec(base, scratch, at);
  for (int i = 0; i < 8; ++i) pl::StoreS16(base, scratch + 16 + uint32_t(i) * 2, pl::LoadS16(base, found + uint32_t(i) * 2));
  pl::StoreS16(base, scratch + 32, -1);
  pos.u64 = scratch;
  rooms.u64 = scratch + 16;
  REXLOG_INFO("[drone] the old drone blows up where it was: {:.0f} {:.0f} {:.0f} (the game had {:.0f} {:.0f} {:.0f})",
              at.x, at.y, at.z, was.x, was.y, was.z);
}

uint32_t PdDroneDeployCheck(uint32_t weapon) { return weapon == pd::drone::kWeapon ? pd::drone::kLaptop : weapon; }

// ---- Gemini (pd_gemini.h) ---------------------------------------------------------------
REXCVAR_DEFINE_INT32(pd_gemini_share, 50, "PerfectDark", "Gemini: how much of the damage taken the other one also gets, %");
REXCVAR_DEFINE_INT32(pd_gemini_seconds, 45, "PerfectDark", "Gemini: how long a bond between two enemies lasts, seconds");
REXCVAR_DEFINE_INT32(pd_gemini_snap, 4000, "PerfectDark", "Gemini: farther apart than this the bond snaps, units");
REXCVAR_DEFINE_DOUBLE(pd_gemini_shock, 3.0, "PerfectDark", "Gemini: the damage the other takes when one dies (8 = full health)");
REXCVAR_DEFINE_DOUBLE(pd_gemini_sever, 2.0, "PerfectDark", "Gemini: Sever, the damage to each enemy on the bond (8 = full health)");
REXCVAR_DEFINE_DOUBLE(pd_gemini_damage, 0.25, "PerfectDark", "Gemini: a direct hit's damage");
REXCVAR_DEFINE_INT32(pd_gemini_fire_rate, 100, "PerfectDark", "Gemini: how soon it fires again, %");
REXCVAR_DEFINE_INT32(pd_gemini_pickup_cells, 1, "PerfectDark", "Gemini: twin cells (two shots each) in a pickup");
REXCVAR_DEFINE_BOOL(pd_gemini_pair_immune, true, "PerfectDark", "Gemini: two bound enemies can't hurt each other");
REXCVAR_DEFINE_BOOL(pd_gemini_self_immune, true, "PerfectDark", "Gemini: an enemy tied to you can't hurt you");
REXCVAR_DEFINE_INT32(pd_gemini_self_leech, 50, "PerfectDark", "Gemini: the shield you get for hurting the enemy tied to you, % of the damage");
REXCVAR_DEFINE_INT32(pd_gemini_self_echo, 0, "PerfectDark", "Gemini: how much of the damage of the enemy tied to you reaches you, %");
REXCVAR_DEFINE_DOUBLE(pd_gemini_self_shock, 0.0, "PerfectDark", "Gemini: the damage you take when the enemy tied to you dies (8 = full health)");
REXCVAR_DEFINE_INT32(pd_gemini_self_seconds, 45, "PerfectDark", "Gemini: how long an enemy stays tied to you, seconds");
REXCVAR_DEFINE_INT32(pd_gemini_mark_size, 100, "PerfectDark", "Gemini: how large the marks over bound fighters are on this PC, %");

namespace {
bool gemini_hosting = false;
pd::gemini::Rules gemini_sent;
uint32_t gemini_poll_frames = 0;

pd::gemini::Rules PdGeminiOwnRules() {
  pd::gemini::Rules r;
  r.share_pct = std::clamp(REXCVAR_GET(pd_gemini_share), 0, 200);
  r.seconds = std::clamp(REXCVAR_GET(pd_gemini_seconds), 1, 300);
  r.snap = std::clamp(REXCVAR_GET(pd_gemini_snap), 200, 60000);
  r.shock = float(std::clamp(REXCVAR_GET(pd_gemini_shock), 0.0, 50.0));
  r.sever = float(std::clamp(REXCVAR_GET(pd_gemini_sever), 0.0, 50.0));
  r.damage = float(std::clamp(REXCVAR_GET(pd_gemini_damage), 0.0, 50.0));
  r.fire_rate = std::clamp(REXCVAR_GET(pd_gemini_fire_rate), 10, 400);
  r.pickup_cells = std::clamp(REXCVAR_GET(pd_gemini_pickup_cells), 1, 3);
  r.pair_immune = REXCVAR_GET(pd_gemini_pair_immune) ? 1 : 0;
  r.self_immune = REXCVAR_GET(pd_gemini_self_immune) ? 1 : 0;
  r.self_leech = std::clamp(REXCVAR_GET(pd_gemini_self_leech), 0, 200);
  r.self_echo = std::clamp(REXCVAR_GET(pd_gemini_self_echo), 0, 200);
  r.self_shock = float(std::clamp(REXCVAR_GET(pd_gemini_self_shock), 0.0, 50.0));
  r.self_seconds = std::clamp(REXCVAR_GET(pd_gemini_self_seconds), 1, 300);
  return r;
}
void PdGeminiLogRules(const char* who, const pd::gemini::Rules& r) {
  REXLOG_INFO("[gemini] {}: share {}%, bond {} s, snap {}, shock {:.2f}, sever {:.2f}, hit {:.2f}, fire rate {}%, {} cells a pickup",
              who, r.share_pct, r.seconds, r.snap, r.shock, r.sever, r.damage, r.fire_rate, r.pickup_cells);
  REXLOG_INFO("[gemini] {}: two enemies immune {}; one tied to the owner: {} s, immune {}, shield {}%, echo {}%, shock {:.2f}", who,
              r.pair_immune, r.self_seconds, r.self_immune, r.self_leech, r.self_echo, r.self_shock);
}
}  // namespace

// Once a frame (game thread, PdNoteGameFrame): the host sends its rules, a joined PC uses them.
void PdGeminiRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace gm = pd::gemini;
  gm::g_mark_size = float(std::clamp(REXCVAR_GET(pd_gemini_mark_size), 30, 300)) / 100.0f;  // each PC's own
  const gm::Rules own = PdGeminiOwnRules();
  if (netplay::IsHostingSession()) {
    if (!gemini_hosting || own != gemini_sent) {
      const std::vector<uint8_t> blob = gm::EncodeBlob(own);
      netplay::SetHostBlob(gm::kBlobKey, blob.data(), blob.size());
      PdGeminiLogRules("hosting: rules sent to the joined PCs", own);
      gemini_hosting = true;
      gemini_sent = own;
    }
    gm::g_rules = own;
    return;
  }
  gemini_hosting = false;
  if (!netplay::IsJoinedSession()) {
    gm::g_rules = own;
    return;
  }
  if (++gemini_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  gm::Rules host;
  const bool heard = netplay::LatestHostBlob(gm::kBlobKey, &blob) && gm::DecodeBlob(blob.data, &host);
  if (host != gm::g_rules) PdGeminiLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  gm::g_rules = host;
}

// chr_damage just before it sends a hit (PdSlowHitSend; r3/r4 = the attacker's and the
// victim's multiplayer numbers), on the shooter's PC: a Gemini hit waits for this frame's
// tick. The damage of echoes and shocks is dealt under g_dealing: not a hit.
void PdGeminiHitSend(const uint8_t* base, uint32_t gset, uint32_t attacker, uint32_t victim) {
  if (base[gset] != pd::gemini::kWeapon || pd::gemini::g_dealing) return;
  pd::gemini::g_hits.push_back({int(attacker), int(victim)});
}

// A fighter's name in the messages, from their multiplayer number on this PC, and back (-1).
std::string PdGeminiName(const uint8_t* base, int n) {
  if (n < 0) return "";
  return n < 8 ? pd::drone::NameOf(base, n) : "#" + std::to_string(n);
}
int PdGeminiNumber(const uint8_t* base, const std::string& name) {
  if (name.empty()) return -1;
  return name[0] == '#' ? std::atoi(name.c_str() + 1) : pd::player::PlayerByName(base, name);
}

// `attacker` is about to hurt `victim` (multiplayer numbers): noted if a bond holds the victim.
void PdGeminiBlame(const uint8_t* base, int attacker, int victim) {
  namespace gm = pd::gemini;
  if (gm::g_bonds.empty() || attacker < 0 || victim < 0) return;
  const std::string who = PdGeminiName(base, victim);
  if (gm::BondOf(who)) gm::g_blame[who] = {PdGeminiName(base, attacker), gm::g_clock60};
}

// Is `victim` immune to `attacker` (multiplayer numbers), by the bond they share?
bool PdGeminiStops(const uint8_t* base, int attacker, int victim) {
  namespace gm = pd::gemini;
  if (gm::g_bonds.empty() || attacker < 0 || victim < 0 || attacker == victim) return false;
  const std::string by = PdGeminiName(base, attacker), who = PdGeminiName(base, victim);
  const gm::Bond* bond = gm::BondOf(who);
  if (!bond || !bond->Has(by)) return false;
  return bond->Self() ? gm::g_rules.self_immune && who == bond->owner : gm::g_rules.pair_immune != 0;
}

// chr_damage's entry (PdHookCustomPower), on the PC that works out a hit (from any weapon or
// explosion): the damage to use. None between two fighters a bond makes immune to each other.
double PdGeminiImmune(const uint8_t* base, uint32_t chr, uint32_t attacker_prop, double damage) {
  namespace gm = pd::gemini;
  if (gm::g_bonds.empty() || gm::g_dealing) return damage;  // echoes and shocks always go through
  const int attacker = PdPhantomNumberOfProp(base, attacker_prop), victim = PdPhantomNumberOfChr(base, chr);
  if (PdGeminiStops(base, attacker, victim)) {
    if (damage > 0.0) {
      REXLOG_INFO("[gemini] {} can't hurt {}: {:.3f} stopped", PdGeminiName(base, attacker), PdGeminiName(base, victim), damage);
      gm::NoteStopped(PdGeminiName(base, victim));
    }
    return 0.0;
  }
  PdGeminiBlame(base, attacker, victim);
  return damage;
}

// A fighter's name as the players know it: a simulant's own name instead of "#8".
std::string PdGeminiShown(const uint8_t* base, const std::string& name) {
  const int n = PdGeminiNumber(base, name);
  if (n < 8) return name;
  const std::string shown = pd::characters::ConfigName(base, pd::chr::kBotConfigs + uint32_t(n - 8) * pd::chr::kBotConfigSize);
  return shown.empty() ? "simulant" : shown;
}

// The chr of a fighter, 0 if they are not in the match (any more).
uint32_t PdGeminiChr(const uint8_t* base, const std::string& name) {
  const int n = PdGeminiNumber(base, name);
  if (n < 0) return 0;
  if (n >= 8) {
    const uint32_t chr = pd::chr::ChrOfMpNumber(base, n);
    return chr && pd::chr::IsLiveChr(base, chr) ? chr : 0;
  }
  const uint32_t prop = pd::player::PropOf(base, pd::player::Player(base, n));
  return prop ? ChrOfProp(base, prop) : 0;
}

// Does this PC run this fighter's life? Its own player's (number 0), and on the host the
// simulants'.
bool PdGeminiRuns(const uint8_t* base, const std::string& name) {
  const int n = PdGeminiNumber(base, name);
  return n == 0 || (n >= 8 && pd::chr::RunsSimulants(base));
}

// A life this PC runs, as it is now: health + shield, in damage. A simulant has no health
// value, only the damage it took: 8 minus that.
pd::gemini::Life PdGeminiReadLife(const uint8_t* base, const std::string& name) {
  namespace gm = pd::gemini;
  namespace pl = pd::player;
  gm::Life life;
  const int n = PdGeminiNumber(base, name);
  life.chr = PdGeminiChr(base, name);
  if (!life.chr) return life;
  life.alive = PdPhantomAlive(base, n);
  const float health = n < 8 ? pl::LoadF32(base, pl::Player(base, n) + gm::kPlayerHealth) * gm::kFullHealth
                             : gm::kFullHealth - pl::LoadF32(base, life.chr + pd::chr::kChrDamage);
  life.value = std::max(0.0f, health) + std::max(0.0f, pl::LoadF32(base, life.chr + gm::kChrShield));
  return life;
}

// Deals `damage` to a fighter this PC runs, the kill going to `attacker`. The shield takes it
// first, by hand: chr_damage_by_dizziness (sub_8212DD90), the game's call for damage on the
// victim's own PC (Chronos's poison, a ghost's time-up), goes past a shield.
// All on the thread's REAL context: a death reaches our own hooks, which take that context.
void PdGeminiDamage(PPCContext& ctx, uint8_t* base, const std::string& name, float damage,
                    const std::string& attacker) {
  namespace gm = pd::gemini;
  namespace pl = pd::player;
  const uint32_t chr = PdGeminiChr(base, name);
  if (!chr || damage <= 0.0f) return;
  const uint32_t attacker_chr = PdGeminiChr(base, attacker);
  const uint32_t attacker_prop = pd::chr::PropOfChr(base, attacker_chr);
  const PPCContext saved = ctx;
  const uint32_t scratch = ctx.r1.u32 - 0x400;  // under the game's stack
  pl::StoreVec(base, scratch, {0.0f, 0.0f, 0.0f});
  // The weapon it counts as: Gemini. (Not just any number: the N-Bomb's, 31, made the hurt drop
  // their gun.) g_dealing: this is no new Gemini hit (PdGeminiHitSend).
  SetGuestU32(base, scratch + 16, uint32_t(gm::kWeapon) << 24);  // gset {weapon, 0, 0, primary}
  const float shield = std::max(0.0f, pl::LoadF32(base, chr + gm::kChrShield));
  const float soaked = std::min(shield, damage);
  if (soaked > 0.0f) {
    ctx.r1.u64 = scratch - 0x200;
    ctx.r3.u64 = chr;
    ctx.f1.f64 = shield - soaked;
    sub_821169C0(ctx, base);  // chr_set_shield
    ctx = saved;
  }
  if (damage > soaked) {
    ctx.r1.u64 = scratch - 0x200;
    ctx.r3.u64 = chr;
    ctx.f1.f64 = damage - soaked;
    ctx.r5.u64 = scratch;
    ctx.r6.u64 = scratch + 16;
    ctx.r7.u64 = attacker_prop;
    gm::g_dealing = true;
    sub_8212DD90(ctx, base);  // chr_damage_by_dizziness
    gm::g_dealing = false;
    ctx = saved;
  }
}

// A message, here and on every other PC.
void PdGeminiSend(PPCContext& ctx, uint8_t* base, const pd::gemini::Message& m) {
  const std::vector<uint8_t> data = pd::gemini::Encode(m);
  pd::netmsg::Send(ctx, base, pd::gemini::kChannel, data.data(), data.size());
  pd::gemini::g_inbox.push_back(m);
}
void PdGeminiOnPacket(const pd::netmsg::Packet& p) {
  pd::gemini::Message m;
  if (pd::gemini::Decode(p.data, &m)) pd::gemini::g_inbox.push_back(m);
}

// Where a fighter's end of the cord is: their chest.
bool PdGeminiChest(const uint8_t* base, const std::string& name, pd::player::Vec* at) {
  const uint32_t chr = PdGeminiChr(base, name);
  if (!chr || !pd::chr::IsLiveChr(base, chr)) return false;
  *at = PdDroneAimPoint(base, chr);
  return true;
}
void PdGeminiSoundAt(PPCContext& ctx, uint8_t* base, uint16_t sound, const std::string& name) {
  pd::player::Vec at;
  if (PdGeminiChest(base, name, &at)) PdPlaySoundAt(ctx, base, sound, at);
}

// Damage that comes from a bond, to a fighter this PC runs. What it takes is not a new drop.
void PdGeminiBondDamage(PPCContext& ctx, uint8_t* base, const pd::gemini::Bond& bond, const std::string& who,
                        float damage, const char* what, float flash) {
  namespace gm = pd::gemini;
  const gm::Life before = PdGeminiReadLife(base, who);
  if (!before.alive) return;
  PdGeminiDamage(ctx, base, who, damage, bond.Credit(who));
  const gm::Life after = PdGeminiReadLife(base, who);
  gm::g_lives[who].value -= before.value - after.value;
  REXLOG_INFO("[gemini] {}: {:.3f} to {} ({:.3f} -> {:.3f}{}), credit {}", what, damage, who, before.value, after.value,
              after.alive ? "" : ", dead", bond.Credit(who));
  if (PdGeminiNumber(base, who) == 0) gm::Flash(flash);
}

// The shield an owner gets for hurting the enemy tied to them, up to a full one.
void PdGeminiShield(PPCContext& ctx, uint8_t* base, const std::string& who, float shield) {
  namespace gm = pd::gemini;
  const gm::Life before = PdGeminiReadLife(base, who);
  if (!before.alive) return;
  const float had = std::max(0.0f, pd::player::LoadF32(base, before.chr + gm::kChrShield));
  const float has = std::max(had, std::min(gm::kMostShield, had + shield));
  const PPCContext saved = ctx;  // the thread's real context, as PdGeminiDamage
  ctx.r1.u64 = saved.r1.u32 - 0x600;
  ctx.r3.u64 = before.chr;
  ctx.f1.f64 = has;
  sub_821169C0(ctx, base);  // chr_set_shield
  ctx = saved;
  gm::g_lives[who].value += has - had;  // or it would hide damage taken in this same frame
  REXLOG_INFO("[gemini] shield: {} draws {:.3f} ({:.3f} -> {:.3f})", who, shield, had, has);
}

// One message, on every PC (the sender handles its own too).
void PdGeminiHandle(PPCContext& ctx, uint8_t* base, const pd::gemini::Message& m) {
  namespace gm = pd::gemini;
  const std::string me = PdGeminiName(base, 0);
  if (m.kind == gm::kBond) {
    if (!gm::Newer(m.owner, m.bond)) return;  // it came twice, or after a later one
    gm::g_last_bond[m.owner] = m.bond;
    gm::Bond& bond = gm::g_bonds[m.owner];  // the owner's bond before it, if any, is gone
    bond = {};
    bond.id = m.bond;
    bond.owner = m.owner;
    bond.a = m.a;
    bond.b = m.b;
    bond.left60 = m.value * 60.0f;
    for (const std::string& who : {m.a, m.b}) {  // their lives are watched from here on
      if (PdGeminiRuns(base, who)) gm::g_lives[who] = PdGeminiReadLife(base, who);
      PdGeminiSoundAt(ctx, base, gm::kSoundBind, who);
    }
    REXLOG_INFO("[gemini] {} binds {} and {} for {:.1f} s", m.owner, m.a, m.b, m.value);
    return;
  }
  if (m.kind != gm::kHere && gm::Newer(m.owner, m.bond)) {  // it overtook its bond's own message: again next frame
    gm::Message later = m;
    if ((later.waited60 += pd::phantom::g_dt60) < gm::kWaitMost60) gm::g_inbox.push_back(std::move(later));
    return;
  }
  const auto it = gm::g_bonds.find(m.owner);
  if (it == gm::g_bonds.end() || it->second.id != m.bond) return;  // that bond is over here
  gm::Bond& bond = it->second;
  if (m.kind == gm::kHere) {
    bond.silent60[m.a] = 0.0f;
  } else if (m.kind == gm::kEcho) {
    if (!bond.dealt.insert({m.a, m.number}).second) return;  // the message came twice
    bond.Struck(m.b);
    if (!PdGeminiRuns(base, m.b)) return;                    // another PC's to deal
    PdGeminiBondDamage(ctx, base, bond, m.b, m.value, "echo", 0.45f);
    PdGeminiSoundAt(ctx, base, gm::kSoundEcho, m.b);
  } else if (m.kind == gm::kLeech) {
    if (!bond.dealt.insert({m.a, m.number}).second) return;
    bond.Struck(m.b);
    if (PdGeminiRuns(base, m.b)) PdGeminiShield(ctx, base, m.b, m.value);
  } else if (m.kind == gm::kDeath || m.kind == gm::kSever) {  // it ends in a shock (PdGeminiTick)
    gm::Shock shock;
    shock.bond = bond;
    if (m.kind == gm::kDeath) {
      shock.dead = m.a;
      if (!PdGeminiChest(base, m.a, &shock.from)) PdGeminiChest(base, m.b, &shock.from);
      REXLOG_INFO("[gemini] {} died: the shock runs to {}", m.a, m.b);
    } else {
      pd::player::Vec a, b;
      if (PdGeminiChest(base, bond.a, &a) && PdGeminiChest(base, bond.b, &b)) {
        shock.from = {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f};
      }
      REXLOG_INFO("[gemini] {} severs {} and {}", m.owner, bond.a, bond.b);
      for (const std::string& who : {bond.a, bond.b}) PdGeminiSoundAt(ctx, base, gm::kSoundSnap, who);
    }
    gm::g_shocks.push_back(std::move(shock));
    gm::g_bonds.erase(it);
  } else if (m.kind == gm::kEnd) {
    static const char* const kWhy[] = {"time", "snapped", "one is gone"};
    REXLOG_INFO("[gemini] {}'s bond is over: {}", m.owner, kWhy[std::min<int>(m.number, 2)]);
    if (m.number == gm::kSnapped) {
      PdGeminiSoundAt(ctx, base, gm::kSoundSnap, bond.a);
      PdGeminiSoundAt(ctx, base, gm::kSoundSnap, bond.b);
      if (bond.Has(me) || m.owner == me) gm::Note("Bond snapped");
    }
    gm::g_bonds.erase(it);
  }
}

// This PC's Bind hits: whoever is hit is tied to the shooter, or, with someone tied to the shooter
// already, to that one (pd_gemini.h, the two functions).
void PdGeminiHits(PPCContext& ctx, uint8_t* base) {
  namespace gm = pd::gemini;
  std::vector<gm::Hit> hits;
  hits.swap(gm::g_hits);
  for (const gm::Hit& h : hits) {
    const std::string owner = PdGeminiName(base, h.attacker), who = PdGeminiName(base, h.victim);
    const uint32_t owner_chr = PdGeminiChr(base, owner), who_chr = PdGeminiChr(base, who);
    if (!owner_chr || !who_chr || owner == who || !PdGeminiRuns(base, owner)) continue;
    if (!PdPhantomAlive(base, h.victim)) continue;  // the hit killed them
    if (!SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, owner_chr, who_chr)) continue;  // a teammate
    if (gm::BondOf(who)) {  // one bond per fighter
      if (h.attacker == 0) gm::Note("Already bound");
      continue;
    }
    const auto mine = gm::g_bonds.find(owner);
    if (mine != gm::g_bonds.end() && mine->second.Self() && PdPhantomAlive(base, PdGeminiNumber(base, mine->second.b))) {
      PdGeminiSend(ctx, base, {gm::kBond, gm::g_next_bond++, owner, who, mine->second.b, 0, float(gm::g_rules.seconds)});
      continue;
    }
    if (const gm::Bond* holds = gm::BondOf(owner); holds && holds->owner != owner) {  // the shooter's own end is taken
      if (h.attacker == 0) gm::Note("You are bound yourself");
      continue;
    }
    PdGeminiSend(ctx, base, {gm::kBond, gm::g_next_bond++, owner, owner, who, 0, float(gm::g_rules.self_seconds)});
  }
}

// The function button (g_sever, set by the hook where the gun reads it) and the Detonate press.
void PdGeminiSever(PPCContext& ctx, uint8_t* base) {
  namespace gm = pd::gemini;
  if (!std::exchange(gm::g_sever, false) || !PdPhantomAlive(base, 0) || pd::dart::HoldsFire()) return;
  const std::string me = PdGeminiName(base, 0);
  const auto mine = gm::g_bonds.find(me);
  if (mine == gm::g_bonds.end()) {
    gm::Note("No bond to sever");
    return;
  }
  PdGeminiSend(ctx, base, {gm::kSever, mine->second.id, me, "", "", 0, 0.0f});
}

// The HUD line, from the bonds (every PC).
void PdGeminiShow(uint8_t* base, float dt60) {
  namespace gm = pd::gemini;
  namespace pl = pd::player;
  const std::string me = PdGeminiName(base, 0);
  gm::Hud hud;
  const uint32_t player = pl::Player(base, 0);
  const bool alive = player && PdPhantomAlive(base, 0);
  hud.holds = alive && base[player + pd::custom::kPlayerWeapon] == gm::kWeapon;
  const gm::Bond* shown = nullptr;  // the bond this PC's player is in, else the one they made
  for (const auto& [owner, bond] : gm::g_bonds) {
    if (bond.Has(me) || (owner == me && !shown)) shown = &bond;
  }
  constexpr uint32_t kPlain = 0xEBEBEB;
  if (shown && alive) {
    const std::string left = " " + std::to_string(int(std::ceil(std::max(0.0f, shown->left60) / 60.0f))) + "s";
    if (shown->owner == me && !shown->Self()) {
      hud.words = {{PdGeminiShown(base, shown->a), gm::kAmber}, {" = ", kPlain}, {PdGeminiShown(base, shown->b), gm::kCyan}, {left, kPlain}};
    } else {
      const std::string& other = shown->Other(me);
      const bool own = shown->owner == me;
      hud.words = {{own ? "Tied to " : "Bound to ", kPlain}, {PdGeminiShown(base, other), other == shown->a ? gm::kAmber : gm::kCyan},
                   {left + (own ? " - hit another" : ""), kPlain}};
    }
    pl::Vec a, b;
    hud.close = PdGeminiChest(base, shown->a, &a) && PdGeminiChest(base, shown->b, &b) &&
                PdDroneDist(a, b) > float(gm::g_rules.snap) * 0.8f;
  } else if (hud.holds) {
    hud.words = {{"Hit an enemy", kPlain}};
  }
  std::lock_guard lock(gm::g_hud_mutex);
  // Logged when it changes, the seconds left out: pictures of the game don't show it.
  const auto text = [](const gm::Hud& h) {
    std::string t;
    for (const auto& [word, colour] : h.words) {
      if (word[0] != ' ' || word == " = ") t += word;
    }
    return t;
  };
  if (text(hud) != text(gm::g_hud) || hud.close != gm::g_hud.close) REXLOG_INFO("[gemini] HUD: \"{}\"{}", text(hud), hud.close ? " (about to snap)" : "");
  gm::g_hud = hud;
  gm::g_hud_note60 = std::max(0.0f, gm::g_hud_note60 - dt60);
  gm::g_hud_flash = std::max(0.0f, gm::g_hud_flash - dt60 / 40.0f);
}

// Once a frame on every PC.
void PdGeminiTick(PPCContext& ctx, uint8_t* base) {
  namespace gm = pd::gemini;
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) gm::Reset();  // a new level
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) return;
  gm::ApplyDamage(base);
  const float dt60 = pd::phantom::g_dt60;  // the frame's real time (this tick's own clock is slowed by Chronos)
  gm::g_clock60 += dt60;
  const auto grow_old = [dt60](auto& list, auto most) {  // what is only drawn: its age, and its end
    for (auto& e : list) e.age60 += dt60;
    list.erase(std::remove_if(list.begin(), list.end(), [&](const auto& e) { return e.age60 >= most; }), list.end());
  };
  grow_old(gm::g_shots, gm::kShotFlight60 + gm::kShotFade60);
  grow_old(gm::g_stopped, gm::kStopped60);

  // What happened to the bound fighters this PC runs since the last frame: damage, a death.
  std::vector<gm::Message> out;
  for (auto& [owner, bond] : gm::g_bonds) {
    for (const std::string& who : {bond.a, bond.b}) {
      if (!PdGeminiRuns(base, who)) continue;
      const gm::Life now = PdGeminiReadLife(base, who);
      const gm::Life last = gm::g_lives[who];
      gm::g_lives[who] = now;
      if (last.chr != now.chr || !last.alive) {
        // Dead already when the bond closed (they died as the shot was on its way), or back from
        // the dead: no bond for them.
        out.push_back({gm::kEnd, bond.id, owner, "", "", uint16_t(gm::kGone), 0.0f});
        continue;
      }
      const float drop = last.value - now.value;
      if (drop > gm::kSmallest) {
        REXLOG_INFO("[gemini] {} took {:.3f} ({:.3f} -> {:.3f}{})", who, drop, last.value, now.value,
                    now.alive ? "" : ", dead");
        const bool to_owner = bond.Self() && who != owner;  // the enemy tied to the owner was hurt
        const int pct = to_owner ? gm::g_rules.self_echo : gm::g_rules.share_pct;
        if (pct > 0) {
          out.push_back({gm::kEcho, bond.id, owner, who, bond.Other(who), gm::g_next_echo++, drop * float(pct) / 100.0f});
        }
        const auto blame = gm::g_blame.find(who);
        if (to_owner && gm::g_rules.self_leech > 0 && blame != gm::g_blame.end() && blame->second.attacker == owner &&
            gm::g_clock60 - blame->second.at60 <= gm::kBlame60) {
          out.push_back({gm::kLeech, bond.id, owner, who, owner, gm::g_next_echo++,
                         drop * float(gm::g_rules.self_leech) / 100.0f});
        }
      }
      if (!now.alive) {
        // A shock that would do nothing isn't sent: the bond just ends.
        const bool harmless = bond.Self() && who != owner && gm::g_rules.self_shock <= 0.0f;
        out.push_back({harmless ? gm::kEnd : gm::kDeath, bond.id, owner, who, bond.Other(who), uint16_t(gm::kGone), 0.0f});
      }
    }
  }
  // The signs of life (pd_gemini.h kLeft60): this PC's player sends theirs, the others' silence is timed.
  const std::string me = PdGeminiName(base, 0);
  const bool here = (gm::g_here60 += dt60) >= gm::kHereEvery60;
  if (here) gm::g_here60 = 0.0f;
  for (auto& [owner, bond] : gm::g_bonds) {
    if (here && (owner == me || bond.Has(me))) out.push_back({gm::kHere, bond.id, owner, me, "", 0, 0.0f});
    for (const std::string& who : std::set<std::string>{owner, bond.a, bond.b}) {
      const int n = PdGeminiNumber(base, who);
      if (n > 0 && n < 8) bond.silent60[who] += dt60;  // (simulants are the host's: without it the match ends)
    }
  }
  // The bonds this PC's owners made: their time, and how far apart the two are.
  for (auto& [owner, bond] : gm::g_bonds) {
    bond.left60 -= dt60;
    bond.age60 += dt60;
    for (float& struck : bond.struck60) struck = std::max(0.0f, struck - dt60);
    if (!PdGeminiRuns(base, owner)) continue;
    pl::Vec a, b;
    int why = -1;
    if (!PdGeminiChest(base, bond.a, &a) || !PdGeminiChest(base, bond.b, &b)) why = gm::kGone;
    else if (std::max(bond.silent60[bond.a], bond.silent60[bond.b]) > gm::kLeft60) why = gm::kGone;
    else if (PdDroneDist(a, b) > float(gm::g_rules.snap)) why = gm::kSnapped;
    else if (bond.left60 <= 0.0f) why = gm::kTimeUp;
    if (why >= 0) out.push_back({gm::kEnd, bond.id, owner, "", "", uint16_t(why), 0.0f});
  }
  for (const gm::Message& m : out) PdGeminiSend(ctx, base, m);
  PdGeminiHits(ctx, base);
  PdGeminiSever(ctx, base);

  // The messages, this PC's own among them.
  std::vector<gm::Message> inbox;
  inbox.swap(gm::g_inbox);
  for (const gm::Message& m : inbox) PdGeminiHandle(ctx, base, m);

  // The shocks on their way: each PC deals them to the fighters it runs.
  for (auto it = gm::g_shocks.begin(); it != gm::g_shocks.end();) {
    if ((it->age60 += dt60) < it->Arrives60()) {
      ++it;
      continue;
    }
    const gm::Shock shock = std::move(*it);
    it = gm::g_shocks.erase(it);
    const bool severed = shock.dead.empty();
    for (const std::string& who : {shock.bond.a, shock.bond.b}) {
      if (!shock.Hits(who)) continue;
      PdGeminiSoundAt(ctx, base, gm::kSoundShock, who);
      const float damage = severed ? gm::g_rules.sever
                           : shock.bond.Self() && who == shock.bond.owner ? gm::g_rules.self_shock : gm::g_rules.shock;
      if (PdGeminiRuns(base, who)) PdGeminiBondDamage(ctx, base, shock.bond, who, damage, severed ? "sever" : "shock", 1.0f);
      if (PdGeminiNumber(base, who) == 0) gm::Note(severed ? "Bond severed" : PdGeminiShown(base, shock.dead) + " died: the shock hit you");
    }
  }
  // Bonds whose owner never ended them (they left the match).
  for (auto it = gm::g_bonds.begin(); it != gm::g_bonds.end();) {
    const bool over = it->second.left60 < -gm::kGrace60 || it->second.silent60[it->first] > gm::kOwnerLeft60;
    if (over) REXLOG_INFO("[gemini] {}'s bond is over: its owner is silent", it->first);
    it = over ? gm::g_bonds.erase(it) : std::next(it);
  }
  PdGeminiShow(base, dt60);
}

// Where the game keeps "2nd function" for a custom weapon of the player whose tick this is: a byte of
// their config's gunfuncs, and the weapon's bit in it. Null if there is none.
uint8_t* PdFunctionBits(uint8_t* base, uint32_t weapon, uint8_t* bit) {
  namespace pl = pd::player;
  const int i = pd::custom::IndexOf(weapon);
  const uint32_t stats = pl::LoadU32(base, pd::phantom::kGVarsCurrentPlayer + 4);  // currentplayerstats
  if (i < 0 || !stats) return nullptr;
  const int w = pd::custom::FuncBitWeapon(i) - 1;           // the bit's position
  const uint32_t mpindex = pl::LoadU32(base, stats + 112);  // the player's config
  *bit = uint8_t(1u << (w & 7));
  return base + pl::kConfigs + mpindex * pl::kConfigSize + 199 + uint32_t(w >> 3);
}

// The input tick, just before the gun reads the player's function settings (PdHookPhantomKeepFunction):
// Gemini's function button is Sever. `player` = whose tick this is.
void PdGeminiFunctionButton(uint8_t* base, uint32_t player) {
  namespace gm = pd::gemini;
  namespace pl = pd::player;
  const bool mine = player == pl::Player(base, 0);
  static bool was_held = false;  // this PC's player had the gun in hand at their last tick
  const bool held = base[player + pd::custom::kPlayerWeapon] == gm::kWeapon;
  if (held) {
    if (uint8_t bit = 0; uint8_t* bits = PdFunctionBits(base, gm::kWeapon, &bit)) gm::OwnFunctionButton(bits, bit, was_held, mine);
  }
  if (mine) was_held = held;
}

// The Detonate press (E+R / pad A+B), as PdPsgPress: it severs too.
bool PdGeminiPress(const uint8_t* base, uint32_t player) {
  if (player > 7) return false;
  const uint32_t p = pd::player::Player(base, int(player));
  if (!p || base[p + pd::custom::kPlayerWeapon] != pd::gemini::kWeapon) return false;
  if (player == 0) pd::gemini::g_sever = true;
  return true;
}


// ---- The Charge Dart Rifle (pd_dart.h) ------------------------------------------------------
// By level: five settings each, pd_dart_<name>1 to 5.
#define DART_DOUBLES(name, a, b, c, d, e, help)                                    \
  REXCVAR_DEFINE_DOUBLE(name##1, a, "PerfectDark", "Charge Dart Rifle: level 1, " help); \
  REXCVAR_DEFINE_DOUBLE(name##2, b, "PerfectDark", "Charge Dart Rifle: level 2, " help); \
  REXCVAR_DEFINE_DOUBLE(name##3, c, "PerfectDark", "Charge Dart Rifle: level 3, " help); \
  REXCVAR_DEFINE_DOUBLE(name##4, d, "PerfectDark", "Charge Dart Rifle: level 4, " help); \
  REXCVAR_DEFINE_DOUBLE(name##5, e, "PerfectDark", "Charge Dart Rifle: level 5, " help)
#define DART_INTS(name, a, b, c, d, e, help)                                      \
  REXCVAR_DEFINE_INT32(name##1, a, "PerfectDark", "Charge Dart Rifle: level 1, " help); \
  REXCVAR_DEFINE_INT32(name##2, b, "PerfectDark", "Charge Dart Rifle: level 2, " help); \
  REXCVAR_DEFINE_INT32(name##3, c, "PerfectDark", "Charge Dart Rifle: level 3, " help); \
  REXCVAR_DEFINE_INT32(name##4, d, "PerfectDark", "Charge Dart Rifle: level 4, " help); \
  REXCVAR_DEFINE_INT32(name##5, e, "PerfectDark", "Charge Dart Rifle: level 5, " help)
#define DART_COLOURS(name, a, b, c, d, e, help)                                    \
  REXCVAR_DEFINE_STRING(name##1, a, "PerfectDark", "Charge Dart Rifle: level 1, " help); \
  REXCVAR_DEFINE_STRING(name##2, b, "PerfectDark", "Charge Dart Rifle: level 2, " help); \
  REXCVAR_DEFINE_STRING(name##3, c, "PerfectDark", "Charge Dart Rifle: level 3, " help); \
  REXCVAR_DEFINE_STRING(name##4, d, "PerfectDark", "Charge Dart Rifle: level 4, " help); \
  REXCVAR_DEFINE_STRING(name##5, e, "PerfectDark", "Charge Dart Rifle: level 5, " help)
// One of those settings for each level, into an array.
#define DART_READ(out, name, low, high)                                  \
  do {                                                                   \
    out[0] = decltype(+out[0])(std::clamp(REXCVAR_GET(name##1), low, high)); \
    out[1] = decltype(+out[0])(std::clamp(REXCVAR_GET(name##2), low, high)); \
    out[2] = decltype(+out[0])(std::clamp(REXCVAR_GET(name##3), low, high)); \
    out[3] = decltype(+out[0])(std::clamp(REXCVAR_GET(name##4), low, high)); \
    out[4] = decltype(+out[0])(std::clamp(REXCVAR_GET(name##5), low, high)); \
  } while (0)

DART_DOUBLES(pd_dart_charge, 0.0, 1.0, 2.25, 3.5, 5.0, "how long the trigger is held for it, seconds");
DART_INTS(pd_dart_cells, 1, 2, 3, 4, 6, "the energy cells a shot costs");
DART_DOUBLES(pd_dart_stun, 1.5, 2.5, 3.5, 4.5, 0.0, "how long it stuns, seconds");
DART_INTS(pd_dart_poison_ticks, 0, 3, 5, 6, 0, "how many times its poison hurts, once a second");
DART_DOUBLES(pd_dart_poison_damage, 0.0, 0.25, 0.3, 0.3, 0.0, "the damage each time its poison hurts (8 = full health)");
DART_DOUBLES(pd_dart_damage, 0.0, 0.0, 0.0, 3.0, 100.0, "its hit's damage (8 = full health; 50 or more always kills)");
DART_INTS(pd_dart_blur, 0, 0, 2000, 4000, 0, "how much it blurs the victim's view (0-5000)");
REXCVAR_DEFINE_DOUBLE(pd_dart_blur_time, 8.0, "PerfectDark",
                      "Charge Dart Rifle: how long a blur of 5000 takes to fade, seconds (a smaller one fades sooner)");
REXCVAR_DEFINE_INT32(pd_dart_stun_mode, 1, "PerfectDark",
                     "Charge Dart Rifle: what a stunned player can do: 0 nothing, 1 look around slowly, 2 look and fire");
REXCVAR_DEFINE_INT32(pd_dart_stun_view, 40, "PerfectDark", "Charge Dart Rifle: how fast a stunned player turns, %");
REXCVAR_DEFINE_DOUBLE(pd_dart_immunity, 3.0, "PerfectDark", "Charge Dart Rifle: after a stun, no new one for this long, seconds");
REXCVAR_DEFINE_INT32(pd_dart_short_level, 2, "PerfectDark", "Charge Dart Rifle: Short circuit from this level up (0 = never)");
REXCVAR_DEFINE_DOUBLE(pd_dart_short_shield, 2.0, "PerfectDark", "Charge Dart Rifle: Short circuit, the shield it takes (8 = a full one)");
REXCVAR_DEFINE_BOOL(pd_dart_short_cloak, true, "PerfectDark", "Charge Dart Rifle: Short circuit switches a cloak off");
REXCVAR_DEFINE_DOUBLE(pd_dart_short_static, 0.5, "PerfectDark", "Charge Dart Rifle: Short circuit, static on the victim's screen, seconds");
REXCVAR_DEFINE_INT32(pd_dart_arc_level, 3, "PerfectDark", "Charge Dart Rifle: Arc (jumps to another enemy) from this level up (0 = never)");
REXCVAR_DEFINE_INT32(pd_dart_arc_range, 500, "PerfectDark", "Charge Dart Rifle: how far the arc jumps, units");
REXCVAR_DEFINE_INT32(pd_dart_burst_level, 5, "PerfectDark", "Charge Dart Rifle: Death burst (stuns everyone near the victim) from this level up (0 = never)");
REXCVAR_DEFINE_INT32(pd_dart_burst_range, 400, "PerfectDark", "Charge Dart Rifle: how far a death burst reaches, units");
REXCVAR_DEFINE_BOOL(pd_dart_burst_self, true, "PerfectDark", "Charge Dart Rifle: a death burst stuns the shooter too");
REXCVAR_DEFINE_INT32(pd_dart_coil_range, 900, "PerfectDark", "Shock Coil: locks on to an enemy this near, units");
REXCVAR_DEFINE_INT32(pd_dart_coil_angle, 12, "PerfectDark", "Shock Coil: locks on this close to the sight, degrees");
REXCVAR_DEFINE_INT32(pd_dart_coil_break_range, 1200, "PerfectDark", "Shock Coil: lets go when the target is farther than this, units");
REXCVAR_DEFINE_INT32(pd_dart_coil_break_angle, 25, "PerfectDark", "Shock Coil: lets go this far off the sight, degrees");
REXCVAR_DEFINE_DOUBLE(pd_dart_coil_break_wall, 0.3, "PerfectDark", "Shock Coil: lets go after this long behind a wall, seconds");
REXCVAR_DEFINE_INT32(pd_dart_coil_rate, 5, "PerfectDark", "Shock Coil: how many times a second it hurts");
REXCVAR_DEFINE_DOUBLE(pd_dart_coil_start, 0.2, "PerfectDark", "Shock Coil: the damage each time, at first");
REXCVAR_DEFINE_DOUBLE(pd_dart_coil_end, 0.5, "PerfectDark", "Shock Coil: the damage each time, after pd_dart_coil_ramp seconds");
REXCVAR_DEFINE_DOUBLE(pd_dart_coil_ramp, 3.0, "PerfectDark", "Shock Coil: how long its damage grows for, seconds");
REXCVAR_DEFINE_INT32(pd_dart_coil_leech, 50, "PerfectDark", "Shock Coil: the shield its owner gets, % of the damage");
REXCVAR_DEFINE_DOUBLE(pd_dart_coil_shield, 4.0, "PerfectDark", "Shock Coil: the most shield it gives (8 = a full one)");
REXCVAR_DEFINE_INT32(pd_dart_coil_ticks_cell, 2, "PerfectDark", "Shock Coil: how many times it hurts for one cell");
REXCVAR_DEFINE_BOOL(pd_dart_glass, true, "PerfectDark", "Charge Dart Rifle: glass stops its arcs, its death burst and the Shock Coil");
REXCVAR_DEFINE_INT32(pd_dart_coil_blur, 200, "PerfectDark", "Shock Coil: how much more each hit blurs the victim's view (0-5000)");
REXCVAR_DEFINE_INT32(pd_dart_fire_rate, 100, "PerfectDark", "Charge Dart Rifle: how soon it fires again, %");
REXCVAR_DEFINE_INT32(pd_dart_clip, 12, "PerfectDark", "Charge Dart Rifle: its clip, cells");
REXCVAR_DEFINE_INT32(pd_dart_max_ammo, 48, "PerfectDark", "Charge Dart Rifle: the most cells a player carries, the clip's included");
REXCVAR_DEFINE_INT32(pd_dart_pickup_cells, 24, "PerfectDark", "Charge Dart Rifle: cells in a pickup");
// Each player's own.
DART_INTS(pd_dart_beams, 2, 3, 4, 5, 6, "how many beams its shot has");
DART_COLOURS(pd_dart_colour, "#FF8A1E", "#FFE040", "#FF3A28", "#4080FF", "#B058FF", "its colour: a name or #RRGGBB");
REXCVAR_DEFINE_STRING(pd_dart_coil_colour, "#9FD8FF", "PerfectDark", "Shock Coil: its beam's colour: a name or #RRGGBB");
REXCVAR_DEFINE_INT32(pd_dart_beam_width, 100, "PerfectDark", "Charge Dart Rifle: how thick its beams are, %");
REXCVAR_DEFINE_INT32(pd_dart_beam_jagged, 100, "PerfectDark", "Charge Dart Rifle: how jagged its beams are, %");
REXCVAR_DEFINE_INT32(pd_dart_beam_time, 100, "PerfectDark", "Charge Dart Rifle: how long its beams are seen, % (100 = 0.35 seconds)");
REXCVAR_DEFINE_INT32(pd_dart_glow, 100, "PerfectDark", "Charge Dart Rifle: how much it glows as it charges, %");

namespace {
bool dart_hosting = false;
pd::dart::Rules dart_sent;
uint32_t dart_poll_frames = 0;

pd::dart::Rules PdDartOwnRules() {
  const auto number = [](double v, double low, double high) { return float(std::clamp(v, low, high)); };
  pd::dart::Rules r;
  DART_READ(r.charge, pd_dart_charge, 0.0, 60.0);
  DART_READ(r.cells, pd_dart_cells, 1, 100);
  DART_READ(r.stun, pd_dart_stun, 0.0, 60.0);
  DART_READ(r.poison_ticks, pd_dart_poison_ticks, 0, 60);
  DART_READ(r.poison_damage, pd_dart_poison_damage, 0.0, 50.0);
  DART_READ(r.damage, pd_dart_damage, 0.0, 100.0);
  DART_READ(r.blur, pd_dart_blur, 0, 5000);
  r.blur_time = number(REXCVAR_GET(pd_dart_blur_time), 0.5, 60.0);
  r.stun_mode = std::clamp(REXCVAR_GET(pd_dart_stun_mode), 0, 2);
  r.stun_view = std::clamp(REXCVAR_GET(pd_dart_stun_view), 0, 100);
  r.immunity = number(REXCVAR_GET(pd_dart_immunity), 0.0, 60.0);
  r.short_level = std::clamp(REXCVAR_GET(pd_dart_short_level), 0, 5);
  r.short_shield = number(REXCVAR_GET(pd_dart_short_shield), 0.0, 8.0);
  r.short_cloak = REXCVAR_GET(pd_dart_short_cloak) ? 1 : 0;
  r.short_static = number(REXCVAR_GET(pd_dart_short_static), 0.0, 5.0);
  r.arc_level = std::clamp(REXCVAR_GET(pd_dart_arc_level), 0, 5);
  r.arc_range = std::clamp(REXCVAR_GET(pd_dart_arc_range), 0, 5000);
  r.burst_level = std::clamp(REXCVAR_GET(pd_dart_burst_level), 0, 5);
  r.burst_range = std::clamp(REXCVAR_GET(pd_dart_burst_range), 0, 5000);
  r.burst_self = REXCVAR_GET(pd_dart_burst_self) ? 1 : 0;
  r.coil_range = std::clamp(REXCVAR_GET(pd_dart_coil_range), 50, 10000);
  r.coil_angle = std::clamp(REXCVAR_GET(pd_dart_coil_angle), 1, 90);
  r.coil_break_range = std::max(r.coil_range, std::clamp(REXCVAR_GET(pd_dart_coil_break_range), 50, 10000));
  r.coil_break_angle = std::max(r.coil_angle, std::clamp(REXCVAR_GET(pd_dart_coil_break_angle), 1, 180));
  r.coil_break_wall = number(REXCVAR_GET(pd_dart_coil_break_wall), 0.0, 10.0);
  r.coil_rate = std::clamp(REXCVAR_GET(pd_dart_coil_rate), 1, 20);
  r.coil_start = number(REXCVAR_GET(pd_dart_coil_start), 0.0, 20.0);
  r.coil_end = number(REXCVAR_GET(pd_dart_coil_end), 0.0, 20.0);
  r.coil_ramp = number(REXCVAR_GET(pd_dart_coil_ramp), 0.0, 60.0);
  r.coil_leech = std::clamp(REXCVAR_GET(pd_dart_coil_leech), 0, 200);
  r.coil_shield = number(REXCVAR_GET(pd_dart_coil_shield), 0.0, 8.0);
  r.coil_ticks_cell = std::clamp(REXCVAR_GET(pd_dart_coil_ticks_cell), 1, 100);
  r.glass = REXCVAR_GET(pd_dart_glass);
  r.coil_blur = std::clamp(REXCVAR_GET(pd_dart_coil_blur), 0, 5000);
  r.fire_rate = std::clamp(REXCVAR_GET(pd_dart_fire_rate), 10, 1000);
  r.clip = std::clamp(REXCVAR_GET(pd_dart_clip), 1, 100);
  r.carry_most = std::max(r.clip, std::clamp(REXCVAR_GET(pd_dart_max_ammo), 1, 1000));
  r.pickup_cells = std::clamp(REXCVAR_GET(pd_dart_pickup_cells), 1, 1000);
  r.cells[0] = std::min(r.cells[0], r.clip);  // or it could never fire
  return r;
}
void PdDartLogRules(const char* who, const pd::dart::Rules& r) {
  for (int i = 0; i < pd::dart::kLevels; ++i) {
    REXLOG_INFO("[dart] {}: level {}: {:.2f} s, {} cells, stun {:.2f} s, poison {} x {:.2f}, damage {:.2f}, blur {}", who, i + 1,
                r.charge[i], r.cells[i], r.stun[i], r.poison_ticks[i], r.poison_damage[i], r.damage[i], r.blur[i]);
  }
  REXLOG_INFO("[dart] {}: a blur of 5000 lasts {:.2f} s, a coil's tick blurs {}", who, r.blur_time, r.coil_blur);
  REXLOG_INFO("[dart] {}: stun mode {}, view {}%, immunity {:.2f} s; short circuit {}+: shield {:.2f}, cloak {}, static "
              "{:.2f} s; arc {}+, {} units; burst {}+, {} units, self {}", who, r.stun_mode, r.stun_view, r.immunity,
              r.short_level, r.short_shield, r.short_cloak, r.short_static, r.arc_level, r.arc_range, r.burst_level,
              r.burst_range, r.burst_self);
  REXLOG_INFO("[dart] {}: coil {} units {} deg, breaks {} units {} deg {:.2f} s; {} a second of {:.2f}-{:.2f} over {:.2f} s, "
              "shield {}% to {:.2f}, {} ticks a cell; fire rate {}%, clip {}, carries {}, pickup {}", who, r.coil_range,
              r.coil_angle, r.coil_break_range, r.coil_break_angle, r.coil_break_wall, r.coil_rate, r.coil_start,
              r.coil_end, r.coil_ramp, r.coil_leech, r.coil_shield, r.coil_ticks_cell, r.fire_rate, r.clip, r.carry_most,
              r.pickup_cells);
}

// The host sends its rules, a joined PC uses them (as PdGeminiRulesFrame).
void PdDartRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace da = pd::dart;
  const da::Rules own = PdDartOwnRules();
  if (netplay::IsHostingSession()) {
    if (!dart_hosting || own != dart_sent) {
      const std::vector<uint8_t> blob = da::EncodeBlob(own);
      netplay::SetHostBlob(da::kBlobKey, blob.data(), blob.size());
      PdDartLogRules("hosting: rules sent to the joined PCs", own);
      dart_hosting = true;
      dart_sent = own;
    }
    da::g_rules = own;
    return;
  }
  dart_hosting = false;
  if (!netplay::IsJoinedSession()) {
    da::g_rules = own;
    return;
  }
  if (++dart_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  da::Rules host;
  const bool heard = netplay::LatestHostBlob(da::kBlobKey, &blob) && da::DecodeBlob(blob.data, &host);
  if (host != da::g_rules) PdDartLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  da::g_rules = host;
}

void PdDartReadLook() {
  pd::dart::Look& l = pd::dart::g_look;
  DART_READ(l.beams, pd_dart_beams, 1, 12);
  const auto colour = [](const std::string& text, uint32_t* out) {
    const uint32_t c = pd::custom::ParseTint(text);
    *out = c == pd::custom::kNoTint ? 0xFFFFFF : c;
  };
  colour(REXCVAR_GET(pd_dart_colour1), &l.colour[0]);
  colour(REXCVAR_GET(pd_dart_colour2), &l.colour[1]);
  colour(REXCVAR_GET(pd_dart_colour3), &l.colour[2]);
  colour(REXCVAR_GET(pd_dart_colour4), &l.colour[3]);
  colour(REXCVAR_GET(pd_dart_colour5), &l.colour[4]);
  colour(REXCVAR_GET(pd_dart_coil_colour), &l.coil_colour);
  l.width = float(std::clamp(REXCVAR_GET(pd_dart_beam_width), 10, 1000)) / 100.0f;
  l.jagged = float(std::clamp(REXCVAR_GET(pd_dart_beam_jagged), 0, 500)) / 100.0f;
  l.time = float(std::clamp(REXCVAR_GET(pd_dart_beam_time), 10, 1000)) / 100.0f;
  l.glow = float(std::clamp(REXCVAR_GET(pd_dart_glow), 0, 300)) / 100.0f;
}
}  // namespace

// Each frame (game thread, PdNoteGameFrame): the rules and this PC's own look.
void PdDartFrame(uint8_t* base) {
  PdDartReadLook();
  PdDartRulesFrame();
  if (!pd::custom::g_installed) return;
  pd::dart::ApplyDamage(base);
  pd::dart::ApplyCapacity(base);
}

// ---- The Charge Dart Rifle: the trigger, a shot and its hit --------------------------------

// The level of the shot a fighter just fired (multiplayer number, on the PC that runs them).
// 0 = a simulant's shot that only starts its Shock Coil.
int PdDartLevelOf(int number) {
  if (number >= 8 && number < 16) return pd::dart::g_bots[number - 8].level;
  return number == 0 ? pd::dart::g_fired_level : 1;
}

// The player's input step just before it hands the trigger to the gun (0x820F4190): what the gun
// is told. Only this PC's player: the others' shots come as the game's own messages.
uint32_t PdDartTrigger(uint8_t* base, uint32_t trigger) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, kGVarsCurrentPlayer);
  if (!player || player != pl::Player(base, 0) || GuestU32(base, kGVarsMpRunning) == 0) return trigger;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  const bool holds = base[player + pd::custom::kPlayerWeapon] == da::kWeapon && GuestU32(base, player + kPlayerIsDead) == 0;
  if (!holds || da::HoldsFire()) {
    da::g_charge = {};
    da::g_coil.held = false;
    return holds || da::HoldsFire() ? 0 : trigger;
  }
  const bool idle = pl::LoadU32(base, hand + da::kHandState) == 0;
  const int loaded = int(pl::LoadU32(base, hand + da::kHandLoadedAmmo));
  if (base[hand + da::kHandFunction] & 1) {  // the Shock Coil: the gun itself never fires
    da::g_charge = {};
    da::g_coil.held = trigger != 0 && idle && loaded > 0;
    return loaded > 0 ? 0 : trigger;  // empty: the gun's own way to reload
  }
  da::g_coil.held = false;
  return da::ChargeTrigger(trigger != 0, idle, loaded, pd::phantom::g_dt60) ? 1 : 0;  // 1 = one press, to fire
}

// The walk step (0x820F4498, r3 = its input): a stunned player's is empty.
void PdDartWalk(uint8_t* base, uint32_t move) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  if (!da::g_me_stunned || pl::LoadU32(base, kGVarsCurrentPlayer) != pl::Player(base, 0)) return;
  for (const uint32_t at : da::kMoveInput) pl::StoreU32(base, move + at, 0);
  const auto slow = [&](uint32_t at, float factor) {
    pl::StoreU32(base, move + at, uint32_t(int32_t(float(int32_t(pl::LoadU32(base, move + at))) * factor)));
  };
  slow(da::kMoveAimTurn, da::g_view_factor);
  slow(da::kMoveStickTurn, da::g_view_factor);
  slow(da::kMoveStickPitch, std::sqrt(da::g_view_factor.load()));
  if (!da::HoldsFire()) return;
  pl::StoreU32(base, move + da::kMoveWeaponBack, 0);
  pl::StoreU32(base, move + da::kMoveWeaponForward, 0);
}

// chr_damage just before it sends a hit (PdSlowHitSend), on the shooter's PC.
void PdDartHitSend(const uint8_t* base, uint32_t gset, uint32_t attacker, uint32_t victim) {
  namespace da = pd::dart;
  if (base[gset] != da::kWeapon || da::g_dealing || (base[gset + 3] & 1)) return;
  const int level = PdDartLevelOf(int(attacker));
  if (level > 0) da::g_hits.push_back({int(attacker), int(victim), level});
}

namespace {
void PdDartSend(PPCContext& ctx, uint8_t* base, pd::dart::Message m) {
  namespace da = pd::dart;
  m.from = PdGeminiName(base, 0);
  m.number = da::g_next_message++;
  const std::vector<uint8_t> data = da::Encode(m);
  pd::netmsg::Send(ctx, base, da::kChannel, data.data(), data.size());
  da::g_inbox.push_back(m);
}
}  // namespace
void PdDartOnPacket(const pd::netmsg::Packet& p) {
  pd::dart::Message m;
  if (pd::dart::Decode(p.data, &m)) pd::dart::g_inbox.push_back(m);
}

// shot_create's hook (PdShotCreated), this PC's player's shot: the cells it costs beyond the one
// the game took, and its beams, here and on the other PCs.
void PdDartShot(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t hand) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  if (player != pl::Player(base, 0)) return;
  const int level = da::g_fired_level;
  const int loaded = int(pl::LoadU32(base, hand + da::kHandLoadedAmmo));
  const int left = std::max(0, loaded - (da::g_rules.cells[level - 1] - 1));
  pl::StoreU32(base, hand + da::kHandLoadedAmmo, uint32_t(left));
  da::Message m;
  m.kind = da::kShot;
  m.level = level;
  m.owner = PdGeminiName(base, 0);
  const pl::Vec eye = pl::LoadVec(base, ctx.r1.u32 + 144), dir = pl::LoadVec(base, ctx.r1.u32 + 112);
  m.a = pl::LoadVec(base, hand + rico::kHandMuzzlePos);
  if (PdDroneDist(m.a, eye) > 200.0f) m.a = {eye.x + dir.x * 40.0f, eye.y + dir.y * 40.0f, eye.z + dir.z * 40.0f};
  m.b = pl::LoadVec(base, hand + rico::kHandHitPos);
  PdDartSend(ctx, base, m);
}

// ---- The Charge Dart Rifle: what a hit does --------------------------------------------------

namespace {
// Damage to a fighter this PC runs, past the shield (chr_damage_by_dizziness, as Chronos's
// poison), the kill going to `by`. On the thread's real context: a death reaches our own hooks.
void PdDartHurt(PPCContext& ctx, uint8_t* base, const std::string& who, float damage, const std::string& by,
                uint8_t weapon = pd::dart::kWeapon) {
  namespace da = pd::dart;
  const uint32_t chr = PdGeminiChr(base, who);
  if (!chr || damage <= 0.0f) return;
  const PPCContext saved = ctx;
  const uint32_t scratch = ctx.r1.u32 - 0x400;  // under the game's stack
  pd::player::StoreVec(base, scratch, {0.0f, 0.0f, 0.0f});
  SetGuestU32(base, scratch + 16, uint32_t(weapon) << 24);  // gset {weapon, 0, 0, primary}
  ctx.r1.u64 = scratch - 0x200;
  ctx.r3.u64 = chr;
  ctx.f1.f64 = damage;
  ctx.r5.u64 = scratch;
  ctx.r6.u64 = scratch + 16;
  ctx.r7.u64 = pd::chr::PropOfChr(base, PdGeminiChr(base, by));
  da::g_dealing = true;
  sub_8212DD90(ctx, base);
  da::g_dealing = false;
  ctx = saved;
}

void PdDartSetShield(PPCContext& ctx, uint8_t* base, uint32_t chr, float shield);

// A level's damage to a fighter this PC runs: the shield takes it first, unless it kills.
void PdDartHit(PPCContext& ctx, uint8_t* base, const std::string& who, float damage, const std::string& by) {
  namespace da = pd::dart;
  if (damage >= da::kKills) return PdDartHurt(ctx, base, who, 1000.0f, by);
  const uint32_t chr = PdGeminiChr(base, who);
  if (!chr || damage <= 0.0f) return;
  const float shield = std::max(0.0f, LoadF32(base, chr + pd::gemini::kChrShield));
  const float taken = std::min(shield, damage);
  if (taken > 0.0f) PdDartSetShield(ctx, base, chr, shield - taken);
  PdDartHurt(ctx, base, who, damage - taken, by);
}

void PdDartSetShield(PPCContext& ctx, uint8_t* base, uint32_t chr, float shield) {
  const PPCContext saved = ctx;
  ctx.r1.u64 = saved.r1.u32 - 0x600;
  ctx.r3.u64 = chr;
  ctx.f1.f64 = shield;
  sub_821169C0(ctx, base);  // chr_set_shield
  ctx = saved;
}

// Short circuit, on a fighter this PC runs: shield, cloak, static.
void PdDartShortCircuit(PPCContext& ctx, uint8_t* base, const std::string& who) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  const uint32_t chr = PdGeminiChr(base, who);
  if (!chr) return;
  const float shield = pl::LoadF32(base, chr + pd::gemini::kChrShield);
  const float left = std::max(0.0f, shield - da::g_rules.short_shield);
  if (shield > 0.0f && left != shield) PdDartSetShield(ctx, base, chr, left);
  const bool cloaked = (pl::LoadU32(base, chr + kChrHidden) & pd::cham::kChrHiddenCloaked) != 0;
  const bool me = PdGeminiNumber(base, who) == 0;
  if (cloaked && da::g_rules.short_cloak) {
    if (me) {  // the cloaking device, off
      const uint32_t at = pl::Player(base, 0) + pd::cham::kPlayerDevices;
      pl::StoreU32(base, at, pl::LoadU32(base, at) & ~0x40u);
    }
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x400;
    call.r3.u64 = chr;
    sub_82108B90(call, base);  // chr_uncloak_temporarily
  }
  if (me) da::g_static60 = da::g_rules.short_static * 60.0f;
}

// Is there a wall or a door between two points? `glass`: a pane of glass counts as one (crates never do).
bool PdDartWall(PPCContext& ctx, uint8_t* base, const pd::player::Vec& a, const pd::player::Vec& b, bool glass = false) {
  const RicoScratch s(ctx);
  rico::Vec at, normal;
  const rico::Vec from{a.x, a.y, a.z}, to{b.x, b.y, b.z};
  return (glass && GlassBetween(base, from, to)) || RicoFindWall(ctx, base, s, from, to, RicoRoomsAt(ctx, base, s, from), &at, &normal);
}

// This PC's hits, once a frame: a message for each, and for the ones they jump to.
void PdDartHits(PPCContext& ctx, uint8_t* base) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  std::vector<da::Hit> hits;
  hits.swap(da::g_hits);
  for (const da::Hit& h : hits) {
    da::Message m;
    m.kind = da::kHit;
    m.level = h.level;
    m.owner = PdGeminiName(base, h.attacker);
    m.who = PdGeminiName(base, h.victim);
    const uint32_t owner_chr = PdGeminiChr(base, m.owner), who_chr = PdGeminiChr(base, m.who);
    const uint32_t scratch = ctx.r1.u32 - 0x400;
    if (!owner_chr || !who_chr || h.attacker == h.victim) continue;
    if (!SimsEnemies(ctx, base, scratch, owner_chr, who_chr)) continue;  // a teammate
    PdDartSend(ctx, base, m);
    pl::Vec from;
    if (!PdGeminiChest(base, m.who, &from)) continue;
    const bool arcs = da::g_rules.arc_level > 0 && h.level >= da::g_rules.arc_level && h.level < da::kLevels;
    const bool bursts = da::g_rules.burst_level > 0 && h.level >= da::g_rules.burst_level;
    std::string nearest;
    float nearest_at = float(da::g_rules.arc_range);
    for (int n = 0; n < 16; ++n) {  // everyone else: near enough, and no wall between
      if (n == h.victim || !PdPhantomAlive(base, n)) continue;
      const std::string name = PdGeminiName(base, n);
      pl::Vec at;
      if (!PdGeminiChest(base, name, &at)) continue;
      const float dist = PdDroneDist(from, at);
      if (dist > float(std::max(da::g_rules.arc_range, da::g_rules.burst_range)) || PdDartWall(ctx, base, from, at, da::g_rules.glass)) continue;
      if (bursts && dist <= float(da::g_rules.burst_range) && (n != h.attacker || da::g_rules.burst_self)) {
        da::Message b = m;
        b.who = name;
        b.level = 1;
        b.flags = da::kFlagBurst;
        PdDartSend(ctx, base, b);
      }
      if (arcs && dist <= nearest_at && n != h.attacker && SimsEnemies(ctx, base, scratch, owner_chr, PdGeminiChr(base, name))) {
        nearest = name;
        nearest_at = dist;
      }
    }
    if (bursts) {
      da::Message ring = m;
      ring.kind = da::kRing;
      ring.a = from;
      PdDartSend(ctx, base, ring);
    }
    if (!nearest.empty()) {
      da::Message arc = m;
      arc.who = nearest;
      arc.level = 1;
      arc.flags = da::kFlagArc;
      arc.a = from;
      PdDartSend(ctx, base, arc);
    }
  }
}

}  // namespace
bool PdRiposteStopsMessage(const uint8_t* base, const std::string& owner, const std::string& who, float damage);
namespace {
// One message, on every PC (the sender handles its own too).
void PdDartHandle(PPCContext& ctx, uint8_t* base, const pd::dart::Message& m) {
  namespace da = pd::dart;
  if (!da::g_seen.insert({m.from, m.number}).second) return;  // it came twice
  const auto beams = [&](const pd::player::Vec& from, const pd::player::Vec& to, const std::string& owner = {}) {
    da::g_shots.push_back({from, to, m.level, da::g_look.beams[m.level - 1], 0.0f, uint32_t(m.number) * 7919u + 1u, owner});
  };
  if (m.kind == da::kCharging) {
    if (m.level > 0) da::g_charging[m.owner] = m.level;
    else da::g_charging.erase(m.owner);
    if (m.level > 0) PdGeminiSoundAt(ctx, base, pd::gemini::kSoundEcho, m.owner);
  } else if (m.kind == da::kShot && m.level > 0) {
    da::g_charging.erase(m.owner);
    beams(m.a, m.b, m.owner);
  } else if (m.kind == da::kRing) {
    da::g_rings.push_back({m.a, 0.0f});
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundShock, m.a);
  } else if (m.kind == da::kCoilOn) {
    if (m.who.empty()) da::g_coils.erase(m.owner);
    else da::g_coils[m.owner] = m.who;
    if (!m.who.empty()) PdGeminiSoundAt(ctx, base, pd::gemini::kSoundShock, m.who);  // it bites
  } else if (m.kind == da::kHit && m.level > 0) {
    pd::player::Vec chest;
    if ((m.flags & da::kFlagArc) && PdGeminiChest(base, m.who, &chest)) beams(m.a, chest);
    const bool runs = PdGeminiRuns(base, m.who), alive = PdPhantomAlive(base, PdGeminiNumber(base, m.who));
    // A Riposte's barrier stops a shot from the front, stun and all. (A stun alone counts for a little.)
    if (alive && !m.flags && PdRiposteStopsMessage(base, m.owner, m.who, std::max(1.0f, da::g_rules.damage[m.level - 1]))) return;
    const bool stunned = alive && da::StartStun(m.who, m.level);
    if (stunned) PdGeminiSoundAt(ctx, base, pd::gemini::kSoundShock, m.who);
    if (!runs || !alive || m.flags) return;  // an arc or a burst only stuns
    const int i = m.level - 1;
    if (da::g_rules.short_level > 0 && m.level >= da::g_rules.short_level) PdDartShortCircuit(ctx, base, m.who);
    if (da::g_rules.poison_ticks[i] > 0) {
      da::g_poisons[m.who] = {da::g_rules.poison_ticks[i], 60.0f, da::g_rules.poison_damage[i], m.owner};
    }
    if (PdGeminiNumber(base, m.who) == 0) da::AddBlur(da::g_rules.blur[i]);
    PdDartHit(ctx, base, m.who, da::g_rules.damage[i], m.owner);
  }
}

// Time passes for the stuns and poisons.
void PdDartAilments(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace da = pd::dart;
  for (auto it = da::g_stuns.begin(); it != da::g_stuns.end();) {
    da::Stun& s = it->second;
    const bool alive = PdPhantomAlive(base, PdGeminiNumber(base, it->first));
    const bool was = s.left60 > 0.0f;
    if (was) s.left60 = std::max(0.0f, s.left60 - dt60);
    else s.immune60 -= dt60;
    it = !alive || (s.left60 <= 0.0f && s.immune60 <= 0.0f) ? da::g_stuns.erase(it) : std::next(it);
  }
  for (auto it = da::g_poisons.begin(); it != da::g_poisons.end();) {
    da::Poison& p = it->second;
    const std::string who = it->first;
    if (!PdPhantomAlive(base, PdGeminiNumber(base, who))) p.ticks = 0;
    if (p.ticks > 0 && (p.next60 -= dt60) <= 0.0f) {
      p.next60 += 60.0f;
      --p.ticks;
      PdDartHurt(ctx, base, who, p.damage, p.by);
    }
    it = p.ticks <= 0 ? da::g_poisons.erase(it) : std::next(it);
  }
  // This PC's player.
  da::BlurFrame(base, PdPhantomAlive(base, 0) ? PdGeminiChr(base, PdGeminiName(base, 0)) : 0, dt60);
  const auto mine = da::g_stuns.find(PdGeminiName(base, 0));
  const bool stunned = mine != da::g_stuns.end() && mine->second.left60 > 0.0f;
  da::g_me_stunned = stunned;
  da::g_view_factor = !stunned ? 1.0f : da::g_rules.stun_mode == da::kStunFrozen ? 0.0f : float(da::g_rules.stun_view) / 100.0f;
  da::g_hud_seconds = stunned ? mine->second.left60 / 60.0f : 0.0f;
  if (stunned) da::g_hud_colour = da::g_look.colour[mine->second.level - 1];
  if (da::g_static60 > 0.0f) {
    da::g_static60 -= dt60;
    const uint32_t player = pd::player::Player(base, 0);
    pd::player::StoreS16(base, player + 16, 3);  // visionmode 3: a frame of static
  }
}

// ---- The Shock Coil, for this PC's player and, on the host, the simulants ----------------------

// A tick on `who`: through chr_damage_by_laser (as ShredDamage), so the shooter gets the frag.
void PdDartCoilHurt(PPCContext& ctx, uint8_t* base, uint32_t chr, float damage, uint32_t owner_prop) {
  namespace da = pd::dart;
  const PPCContext saved = ctx;
  const RicoScratch s(ctx);
  RicoStoreVec(base, s.from, {0.0f, 0.0f, 0.0f});  // no push
  pd::player::StoreU32(base, s.to, uint32_t(da::kWeapon) << 24 | da::kCoil);
  ctx.r1.u64 = s.Stack();
  ctx.r3.u64 = chr;
  ctx.f1.f64 = damage;
  ctx.r5.u64 = s.from;
  ctx.r6.u64 = s.to;
  ctx.r7.u64 = owner_prop;
  da::g_dealing = true;
  sub_8212DDE0(ctx, base);
  da::g_dealing = false;
  ctx = saved;
}

}  // namespace
// A hit on this PC's player, just before the game adds its push (0x821276EC; the push is a vector
// at 88(sp)): a coil's ticks don't push, or five a second would carry the target out of the beam.
// They blur the view a little instead.
void PdDartNoPush(uint8_t* base, uint32_t sp, int attacker) {
  if (attacker < 0) return;
  const auto coil = pd::dart::g_coils.find(PdGeminiName(base, attacker));
  if (coil == pd::dart::g_coils.end() || coil->second != PdGeminiName(base, 0)) return;
  pd::player::StoreF32(base, sp + 88, 0.0f);
  pd::player::StoreF32(base, sp + 96, 0.0f);
  pd::dart::AddBlur(pd::dart::g_rules.coil_blur);
}
namespace {

// The coil of fighter `number` (0 = this PC's player). A simulant's holds on by itself: it isn't
// asked how far off the sight its target is, only for how far and for walls.
void PdDartCoilTick(PPCContext& ctx, uint8_t* base, float dt60, int number, pd::dart::Coil& c) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  const bool simulant = number >= 8;
  const std::string me = PdGeminiName(base, number);
  const uint32_t player = simulant ? 0 : pl::Player(base, 0), my_chr = PdGeminiChr(base, me);
  const uint32_t aibot = simulant && my_chr ? pd::chr::AibotOf(base, my_chr) : 0;
  const auto let_go = [&] {
    if (c.target.empty()) return;
    c = {c.held};
    da::Message m;
    m.kind = da::kCoilOn;
    m.owner = me;
    PdDartSend(ctx, base, m);
  };
  const uint32_t weapon = aibot ? pl::LoadU32(base, aibot + pd::chr::kAibotWeapon) : player ? base[player + pd::custom::kPlayerWeapon] : 0;
  if (!my_chr || !PdPhantomAlive(base, number) || weapon != da::kWeapon) c.held = false;
  if (!c.held) return let_go();
  const uint32_t my_prop = pd::chr::PropOfChr(base, my_chr);
  const pl::Vec eye = pl::LoadVec(base, my_prop + pl::kPropPos);
  const pl::Vec look = simulant ? pl::Vec{} : pl::LoadVec(base, player + pl::kCamLook);
  // How far a fighter is, and how far off the sight, in degrees. False if not there.
  const auto where = [&](const std::string& name, pl::Vec* at, float* dist, float* off) {
    if (!PdPhantomAlive(base, PdGeminiNumber(base, name)) || !PdGeminiChest(base, name, at)) return false;
    *dist = PdDroneDist(eye, *at);
    *off = 0.0f;
    if (simulant) return true;
    const float along = ((at->x - eye.x) * look.x + (at->y - eye.y) * look.y + (at->z - eye.z) * look.z) / std::max(*dist, 1.0f);
    *off = std::acos(std::clamp(along, -1.0f, 1.0f)) * 180.0f / 3.14159265f;
    return true;
  };
  pl::Vec at;
  float dist = 0.0f, off = 0.0f;
  if (c.target.empty()) {  // the enemy closest to the sight
    float best = simulant ? float(da::g_rules.coil_range) : float(da::g_rules.coil_angle);  // a simulant's: the closest
    std::string found;
    for (int n = 0; n < 16; ++n) {
      if (n == number) continue;
      const std::string name = PdGeminiName(base, n);
      if (!PdPhantomAlive(base, n) || !where(name, &at, &dist, &off)) continue;
      const float how = simulant ? dist : off;
      if (dist > float(da::g_rules.coil_range) || how > best || PdDartWall(ctx, base, eye, at, da::g_rules.glass)) continue;
      if (!SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, my_chr, PdGeminiChr(base, name))) continue;
      best = how;
      found = name;
    }
    if (found.empty()) return;
    c.target = found;
    c.next60 = 60.0f / float(da::g_rules.coil_rate);
    da::Message m;
    m.kind = da::kCoilOn;
    m.owner = me;
    m.who = found;
    PdDartSend(ctx, base, m);
    return;
  }
  if (!where(c.target, &at, &dist, &off)) return let_go();  // dead or gone
  if (dist > float(da::g_rules.coil_break_range)) return let_go();
  if (off > float(da::g_rules.coil_break_angle)) return let_go();
  c.hidden60 = PdDartWall(ctx, base, eye, at, da::g_rules.glass) ? c.hidden60 + dt60 : 0.0f;
  if (c.hidden60 > da::g_rules.coil_break_wall * 60.0f) return let_go();
  c.on60 += dt60;
  if ((c.next60 -= dt60) > 0.0f) return;
  c.next60 += 60.0f / float(da::g_rules.coil_rate);
  const uint32_t clip = aibot ? aibot + pd::chr::kAibotLoadedAmmo : player + pd::custom::kPlayerHands + da::kHandLoadedAmmo;
  const int loaded = int(pl::LoadU32(base, clip));
  if (loaded <= 0) {
    c.held = false;  // a simulant goes on to its next shot (a player's is asked for again each frame)
    return let_go();
  }
  if (c.ticks++ % da::g_rules.coil_ticks_cell == 0) pl::StoreU32(base, clip, uint32_t(loaded - 1));
  const float damage = da::CoilDamage(c.on60);
  PdDartCoilHurt(ctx, base, PdGeminiChr(base, c.target), damage, my_prop);
  const float had = std::max(0.0f, pl::LoadF32(base, my_chr + pd::gemini::kChrShield));
  const float has = std::max(had, std::min(da::g_rules.coil_shield, had + damage * float(da::g_rules.coil_leech) / 100.0f));
  if (has > had) PdDartSetShield(ctx, base, my_chr, has);
}

// The coil's sound, on every PC: the buzz of the Laser's stream, for as long as a coil is on. As the
// game does for the Laser (sub_82173FF8): a looping sound started with a handle, which the sound
// system sets back to 0 once it ends, and stopped by it. One handle for each multiplayer number.
void PdDartCoilSounds(PPCContext& ctx, uint8_t* base) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  static uint32_t handles = 0;
  if (!handles) {
    handles = rex::system::kernel_state()->memory()->SystemHeapAlloc(16 * 4);
    if (!handles) return;
    std::memset(base + handles, 0, 16 * 4);
  }
  for (int n = 0; n < 16; ++n) {
    const uint32_t handle = handles + uint32_t(n) * 4, sound = pl::LoadU32(base, handle);
    const std::string who = PdGeminiName(base, n);
    // One's own also buzzes with no target, as its arcs show.
    const bool on = PdPhantomAlive(base, n) && (da::g_coils.count(who) != 0 || (n == 0 && da::g_coil.held));
    if (on == (sound != 0)) continue;
    const PPCContext saved = ctx;
    ctx.r1.u64 = saved.r1.u32 - 0x400;
    if (on) {
      ctx.r3.u64 = pl::LoadU32(base, da::kSoundSystem);
      ctx.r4.u64 = da::kSoundCoil;
      ctx.r5.u64 = handle;
      ctx.r6.u64 = pd::chr::PropOfChr(base, PdGeminiChr(base, who)) + pl::kPropPos;
      ctx.r7.u64 = pl::LoadU32(base, pl::kGVars + 1196);  // the player this PC plays for
      sub_82242028(ctx, base);  // snd_start
    } else {
      ctx.r3.u64 = sound;
      sub_8224E3B8(ctx, base);  // is it still playing?
      if (ctx.r3.u32 != 0) {
        ctx.r3.u64 = sound;
        sub_8224E310(ctx, base);  // stop it
      }
    }
    ctx = saved;
  }
}

// ---- Simulants with the rifle, on the host ----------------------------------------------------

// Once a frame. A simulant picks a level (or the coil) after each shot and waits as long as a
// player charges for it (BotShotInterval); meanwhile everyone sees its rifle charge.
void PdDartBotsTick(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace da = pd::dart;
  if (!pd::chr::RunsSimulants(base)) return;
  for (int n = 0; n < 8; ++n) {
    da::Bot& b = da::g_bots[n];
    const uint32_t chr = pd::chr::ChrOfMpNumber(base, 8 + n);
    const uint32_t aibot = pd::chr::AibotOf(base, chr);
    const bool holds = aibot && pd::player::LoadU32(base, aibot + pd::chr::kAibotWeapon) == da::kWeapon && PdPhantomAlive(base, 8 + n);
    if (!holds && b.shown == 0 && !b.coil.held) {
      b = {};
      continue;
    }
    b.since60 += dt60;
    if ((b.coil60 -= dt60) <= 0.0f || !holds) b.coil.held = false;
    PdDartCoilTick(ctx, base, dt60, 8 + n, b.coil);
    if (!b.coil.held) b.coil60 = 0.0f;
    if (b.fired) {  // what next: one time in four the coil (level 0), else what the clip can pay for
      b.fired = false;
      b.level = std::rand() % 4 ? da::LevelOf(float(std::rand() % (int(da::g_rules.charge[4] * 60.0f) + 60)), int(pd::player::LoadU32(base, aibot + pd::chr::kAibotLoadedAmmo))) : 0;
    }
    const bool charging = holds && !b.coil.held && b.since60 < 480.0f;  // not one that has no one to shoot
    const auto stun = da::g_stuns.find(PdGeminiName(base, 8 + n));
    if (stun != da::g_stuns.end() && stun->second.left60 > 0.0f) b.since60 = 0.0f;  // a stun loses the charge
    const int shown = b.since60 <= 0.0f ? 0 : charging ? std::min(b.level, da::LevelOf(b.since60, 99)) : 0;
    if (shown == b.shown) continue;
    b.shown = shown;
    da::Message m;
    m.kind = da::kCharging;
    m.level = shown;
    m.owner = PdGeminiName(base, 8 + n);
    PdDartSend(ctx, base, m);
  }
}
}  // namespace

// A simulant's shot, on the host (PdBotShot): its beams and cells, or its coil for 2.5 s.
void PdDartBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to) {
  namespace da = pd::dart;
  const int n = PdPhantomNumberOfChr(base, chr) - 8;
  if (n < 0 || n >= 8) return;
  da::Bot& b = da::g_bots[n];
  b.fired = true;  // a new choice, once this shot's hit is done (PdDartTick)
  b.since60 = 0.0f;
  if (b.level == 0) {
    b.coil60 = 150.0f;
    b.coil.held = true;
    return;
  }
  const uint32_t clip = pd::chr::AibotOf(base, chr) + pd::chr::kAibotLoadedAmmo;
  const int loaded = int(pd::player::LoadU32(base, clip));
  pd::player::StoreU32(base, clip, uint32_t(std::max(0, loaded - (da::g_rules.cells[b.level - 1] - 1))));
  da::Message m;
  m.kind = da::kShot;
  m.level = b.level;
  m.owner = PdGeminiName(base, 8 + n);
  m.a = from;
  m.b = to;
  PdDartSend(ctx, base, m);
}

// What the text by the ammo says ("Hold to Charge", "Level 3"): PerfectDarkApp::DrawDartCharge.
void PdDartChargeHud(const uint8_t* base) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  int show = -1;
  const uint32_t player = pl::Player(base, 0);
  if (PdPhantomAlive(base, 0) && base[player + pd::custom::kPlayerWeapon] == da::kWeapon && !da::HoldsFire()) {
    const uint32_t hand = player + pd::custom::kPlayerHands;
    const bool coil = (base[hand + da::kHandFunction] & 1) != 0;
    const bool loaded = int(pl::LoadU32(base, hand + da::kHandLoadedAmmo)) >= da::g_rules.cells[0];
    if (!coil && loaded) show = da::g_charge.level;  // an empty clip can't charge
  }
  if (show > 0) da::g_hud_charge_colour = da::g_look.colour[show - 1];
  da::g_hud_charge = show;
}

// Once a frame on every PC (PdTestPlayerTick).
void PdDartTick(PPCContext& ctx, uint8_t* base) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  static int told_level = 0;  // the charge the other PCs know of
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) da::Reset();  // a new level
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) {
    da::g_me_stunned = false;
    da::g_view_factor = 1.0f;
    da::g_hud_seconds = 0.0f;
    da::g_hud_charge = -1;
    return;
  }
  const float dt60 = pd::phantom::g_dt60;
  da::g_clock60 += dt60;
  if (da::g_charge.level != told_level) {
    // Letting go isn't told: the shot says it.
    if (da::g_charge.level > 0 || da::g_charge.press60 <= 0.0f) {
      da::Message m;
      m.kind = da::kCharging;
      m.level = da::g_charge.level;
      m.owner = PdGeminiName(base, 0);
      PdDartSend(ctx, base, m);
    }
    told_level = da::g_charge.level;
  }
  PdDartHits(ctx, base);
  PdDartCoilTick(ctx, base, dt60, 0, da::g_coil);
  PdDartBotsTick(ctx, base, dt60);
  PdDartCoilSounds(ctx, base);
  std::vector<da::Message> inbox;
  inbox.swap(da::g_inbox);
  for (const da::Message& m : inbox) PdDartHandle(ctx, base, m);
  PdDartAilments(ctx, base, dt60);
  PdDartChargeHud(base);
  for (da::Shot& s : da::g_shots) s.age60 += dt60;
  for (da::Ring& r : da::g_rings) r.age60 += dt60;
  std::erase_if(da::g_shots, [](const da::Shot& s) { return s.age60 >= da::kShot60 * da::g_look.time; });
  std::erase_if(da::g_rings, [](const da::Ring& r) { return r.age60 >= da::kRing60; });
}

// A stunned simulant's clock runs at this rate (PdSlowBotClock, on the host).
// Its tick follows, so this is also where we learn whose shot interval is asked for next.
float PdDartBotClock(const uint8_t* base, uint32_t chr) {
  const int n = PdPhantomNumberOfChr(base, chr);
  pd::dart::g_bot_now = n - 8;
  if (pd::dart::g_stuns.empty()) return 1.0f;
  return n >= 8 && pd::dart::Stunned(PdGeminiName(base, n)) ? 0.0f : 1.0f;
}

// ---- The Charge Dart Rifle: drawing ----------------------------------------------------------
namespace {
struct DartTextures {
  uint32_t beam = 0, ring = 0, spark = 0;
};
// Descriptions of our three white textures (make_dart.py), like the Laser's glow. Without our
// files the glow itself stands in for them.
DartTextures DartTexturesFor(uint8_t* base) {
  namespace pl = pd::player;
  static uint32_t configs = 0;
  if (!configs) configs = rex::system::kernel_state()->memory()->SystemHeapAlloc(3 * 12);
  const uint32_t glow = pl::LoadU32(base, 0x82649990);
  if (!configs || !glow) return {};
  const auto& slots = pd::fileoverride::Get().texture_slots;
  const auto make = [&](uint32_t i, uint32_t number) {
    std::memcpy(base + configs + i * 12, base + glow, 12);
    if (slots.count(number)) pl::StoreU32(base, configs + i * 12, number);
    return configs + i * 12;
  };
  return {make(0, pd::dart::kTexBeam), make(1, pd::dart::kTexRing), make(2, pd::dart::kTexSpark)};
}

uint32_t DartColour(uint32_t rgb, float alpha) {
  return rgb << 8 | uint32_t(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
}

// A line through `points` as flat strips that face the camera, `width` either side of it.
void DartStrip(const std::vector<rico::Vec>& points, rico::Vec camera, float width, std::vector<ShredQuad>& out) {
  namespace sh = pd::shredder;
  std::vector<rico::Vec> side(points.size());
  for (size_t i = 0; i < points.size(); ++i) {  // across the line at each point, so the strips meet
    const rico::Vec along = points[std::min(i + 1, points.size() - 1)] - points[i ? i - 1 : 0];
    side[i] = sh::Unit(sh::Cross(along, camera - points[i])) * width;
  }
  for (size_t i = 0; i + 1 < points.size(); ++i) {
    ShredQuad q;
    q.corner[0] = points[i] + side[i];
    q.corner[1] = points[i] - side[i];
    q.corner[2] = points[i + 1] + side[i + 1];
    q.corner[3] = points[i + 1] - side[i + 1];
    for (int k = 0; k < 4; ++k) {
      q.s[k] = k & 1 ? 1.0f : 0.0f;
      q.t[k] = k >> 1 ? 0.75f : 0.25f;
    }
    out.push_back(q);
  }
}

// Draws the strips: a wide glow in `rgb`, or a thin core. ShredDrawQuads wants everything within
// 3200 units of its first corner, so a long beam goes in parts.
uint32_t DartDraw(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t texture, uint32_t colour,
                  const std::vector<ShredQuad>& quads, float steps = 10.0f, bool walls = true) {
  std::vector<ShredQuad> part;
  for (const ShredQuad& q : quads) {
    if (!part.empty() && (rico::Length(q.corner[2] - part[0].corner[0]) > 2800.0f || part.size() >= 64)) {
      gdl = ShredDrawQuads(ctx, base, gdl, texture, colour, part, steps, walls);
      part.clear();
    }
    part.push_back(q);
  }
  return ShredDrawQuads(ctx, base, gdl, texture, colour, part, steps, walls);
}

// A square that faces the camera.
ShredQuad DartBillboard(rico::Vec at, rico::Vec camera, float size, float turn = 0.0f) {
  namespace sh = pd::shredder;
  rico::Vec u, v;
  sh::Across(sh::Unit(camera - at), &u, &v);
  const rico::Vec a = (u * std::cos(turn) + v * std::sin(turn)) * size, b = (v * std::cos(turn) - u * std::sin(turn)) * size;
  ShredQuad q;
  q.corner[0] = at - a - b;
  q.corner[1] = at + a - b;
  q.corner[2] = at - a + b;
  q.corner[3] = at + a + b;
  for (int i = 0; i < 4; ++i) {
    q.s[i] = float(i & 1);
    q.t[i] = float(i >> 1);
  }
  return q;
}

// The points of beam `k` of `beams` along the curve `middle(t)` (t from 0 to 1): it winds round
// the curve and is knocked about by up to `rough` units; both ends stay where they are. A new
// `shape` is a new set of knocks. A shot's beams give an `eye`: a shooter looks along them, so near
// the eye they are thin and close together, a little further they are as far apart as `wind` says,
// and they close in on the hit. Their points are closer together near the muzzle, as the first few
// steps fill most of the screen.
template <typename Curve>
std::vector<rico::Vec> DartLightning(Curve middle, int points, int k, int beams, float wind, float rough, uint32_t shape,
                                     const rico::Vec* eye = nullptr) {
  namespace da = pd::dart;
  namespace sh = pd::shredder;
  const float length = rico::Length(middle(1.0f) - middle(0.0f));
  const float near_by = std::clamp(length / 600.0f, 0.2f, 1.0f);  // a short beam moves less
  // How much closer together an eye's points are near the muzzle: half of them in the first quarter of
  // the way, and never past 750 units, or a shot at the sky would be a straight line.
  const float crowd = 2.0f + std::log2(std::max(1.0f, length / 3000.0f));
  // One knock, -1 to 1: big bends (one every 4 points, straight between them) with small kinks.
  const auto knock = [&](int i, uint32_t which) {
    const float a = da::Noise(shape, uint32_t(i / 4), which), b = da::Noise(shape, uint32_t(i / 4) + 1u, which);
    const float bend = a + (b - a) * float(i % 4) / 4.0f;
    return (bend - 0.5f) * 1.5f + (da::Noise(shape, uint32_t(i) + 100u, which) - 0.5f) * 0.7f;
  };
  std::vector<rico::Vec> out;
  for (int i = 0; i <= points; ++i) {
    const float step = float(i) / float(points);
    const float t = eye ? std::pow(step, crowd) : step;
    const rico::Vec at = middle(t);
    rico::Vec u, v;
    sh::Across(sh::Unit(middle(std::min(1.0f, t + 0.02f)) - middle(std::max(0.0f, t - 0.02f))), &u, &v);
    float ends = std::min(1.0f, std::min(t, 1.0f - t) * 6.0f);  // 0 at both ends
    float size = near_by, turned = t * length / 170.0f;
    if (eye) {
      ends = std::min({1.0f, 0.3f + step * 5.0f, (1.0f - step) * 2.0f});
      size = std::min(near_by, rico::Length(at - *eye) / 600.0f);  // the same size on the screen up to 600 units away
      turned = step * 9.0f;  // about one and a half turns, so they cross and don't run side by side
    }
    const float round = 6.2831853f * float(k) / float(beams) + turned + da::g_clock60 * 0.05f;
    const float x = (std::cos(round) * wind + knock(i, uint32_t(k) * 2u) * rough) * size;
    const float y = (std::sin(round) * wind + knock(i, uint32_t(k) * 2u + 1u) * rough) * size;
    out.push_back(at + (u * x + v * y) * ends);
  }
  return out;
}

// A place or direction as the camera sees it (x right, y up, z backwards) in the world's axes; a
// place also needs the camera's own position added.
rico::Vec DartFromView(const uint8_t* base, uint32_t player, rico::Vec seen) {
  namespace pl = pd::player;
  const rico::Vec look = RicoLoadVec(base, player + pl::kCamLook), up = RicoLoadVec(base, player + pl::kCamUp);
  const rico::Vec right{look.y * up.z - look.z * up.y, look.z * up.x - look.x * up.z, look.x * up.y - look.y * up.x};
  return right * seen.x + up * seen.y - look * seen.z;
}

// A Demolition Bow's bolt that sticks in a character, as the game has just posed it: where its tail is.
void XbowNoteStuck(const uint8_t* base, uint32_t obj, uint32_t model) {
  namespace xbow = pd::crossbow;
  if (!xbow::g_detonator_bolts.count(obj)) return;
  const uint32_t matrix = pd::player::LoadU32(base, model + 12), player = GuestU32(base, pd::player::kGVars + 1188);
  if (!matrix || !player) return;
  const rico::Vec seen = RicoLoadVec(base, matrix + 48) + RicoLoadVec(base, matrix + 32) * (xbow::kBoltTail * 10.0f);
  const rico::Vec at = RicoLoadVec(base, player + rico::kPlayerCamera) + DartFromView(base, player, seen);
  xbow::BoltPlace& p = xbow::g_bolt_places[obj];
  p.tail[0] = at.x, p.tail[1] = at.y, p.tail[2] = at.z;
  p.posed = xbow::LoadU32(base, xbow::kLevelFrames);
}

// The muzzle of the rifle others see a fighter hold (PdDartSeenGun). False: not in view.
bool DartSeenMuzzle(const uint8_t* base, const std::string& name, rico::Vec* at) {
  const auto it = pd::dart::g_seen_muzzles.find(PdGeminiChr(base, name));
  if (it == pd::dart::g_seen_muzzles.end()) return false;
  if (GuestU32(base, pd::player::kLevelFrames) - it->second.frame > 1) return false;
  *at = {it->second.at.x, it->second.at.y, it->second.at.z};
  return true;
}

// Where a fighter's gun ends: this PC's player's own muzzle, the one seen in another's hands, or for
// someone out of view a guess in front of the chest.
bool DartMuzzle(const uint8_t* base, const std::string& name, rico::Vec* at) {
  namespace pl = pd::player;
  const int n = PdGeminiNumber(base, name);
  pl::Vec chest;
  if (!PdGeminiChest(base, name, &chest)) return false;
  *at = {chest.x, chest.y, chest.z};
  if (n != 0 && DartSeenMuzzle(base, name, at)) return true;
  if (n < 0 || n >= 8) return true;
  const uint32_t player = pl::Player(base, n);
  const float theta = pl::LoadF32(base, player + pl::kTheta) * 3.14159265f / 180.0f;
  const rico::Vec ahead{-std::sin(theta), 0.0f, std::cos(theta)};
  if (n == 0) {
    const rico::Vec muzzle = RicoLoadVec(base, player + pd::custom::kPlayerHands + rico::kHandMuzzlePos);
    if (rico::Length(muzzle - *at) < 200.0f) {
      *at = muzzle;
      return true;
    }
  }
  *at = *at + ahead * 55.0f;
  return true;
}

// Where the held gun is, noted before the game draws it: drawing turns its matrices (hand+912, one
// per joint) into the GPU's format. They are 4x4 floats with the position in the last row, seen from
// the camera: x right, y up, z backwards. Joint 33 is the gun's body, at (0, 9.69, 3.26) in the mesh.
struct DartGun {
  bool known = false;
  rico::Vec body[4];  // joint 33's rows, in the world
  rico::Vec cell;     // the reload's cell (joint 47)
  float unit = 1.0f;  // one of the mesh's units in the world
} dart_gun;
void DartNoteGun(const uint8_t* base, uint32_t player) {
  namespace pl = pd::player;
  dart_gun.known = false;
  const uint32_t matrices = GuestU32(base, player + pd::custom::kPlayerHands + 912);
  if (!matrices) return;
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const auto world = [&](uint32_t joint, uint32_t row) {
    return DartFromView(base, player, RicoLoadVec(base, matrices + joint * 64 + row * 16));
  };
  for (uint32_t r = 0; r < 4; ++r) dart_gun.body[r] = world(33, r);
  dart_gun.body[3] = dart_gun.body[3] + camera;
  dart_gun.cell = world(pd::dart::kCellJoint, 3) + camera;
  dart_gun.unit = rico::Length(dart_gun.body[0]) * 10.0f;  // the mesh's units are 10 of the matrices'
  dart_gun.known = dart_gun.unit > 0.01f && dart_gun.unit < 100.0f;  // (false for not-a-number too)
}
// Where a point of the gun's mesh is in the world.
rico::Vec DartGunPoint(float x, float y, float z) {
  const DartGun& g = dart_gun;
  return g.body[3] + g.body[0] * (x * 10.0f) + g.body[1] * ((y - 9.69f) * 10.0f) + g.body[2] * ((z - 3.26f) * 10.0f);
}

// One set of beams: every beam's glow, then every beam's white core.
uint32_t DartBeams(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t texture, rico::Vec camera,
                   const std::vector<std::vector<rico::Vec>>& lines, uint32_t rgb, float width, float alpha) {
  std::vector<ShredQuad> glow, core;
  for (const auto& line : lines) {
    DartStrip(line, camera, width * 3.4f, glow);
    DartStrip(line, camera, width, core);
  }
  gdl = DartDraw(ctx, base, gdl, texture, DartColour(rgb, alpha * 0.75f), glow);
  return DartDraw(ctx, base, gdl, texture, DartColour(0xFFFFFF, alpha), core);
}

// The light at the muzzle of a rifle that charges: it grows and quickens with the level.
uint32_t DartChargeBall(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t texture, rico::Vec at, rico::Vec camera, int level, float scale) {
  namespace da = pd::dart;
  const da::Look& look = da::g_look;
  if (look.glow <= 0.0f || level < 1) return gdl;
  const float beat = 0.8f + 0.2f * std::sin(da::g_clock60 * (0.12f + 0.07f * float(level)));
  const float size = (3.0f + 2.2f * float(level)) * beat * std::sqrt(look.glow) * scale;
  const float alpha = std::min(1.0f, 0.8f * look.glow);
  gdl = DartDraw(ctx, base, gdl, texture, DartColour(look.colour[level - 1], alpha), {DartBillboard(at, camera, size, da::g_clock60 * 0.06f)});
  return DartDraw(ctx, base, gdl, texture, DartColour(0xFFFFFF, alpha * 0.9f), {DartBillboard(at, camera, size * 0.45f, da::g_clock60 * -0.1f)});
}
}  // namespace

// chr_tick_child, once it has posed a character's held gun (0x821088A0): notes where a Charge Dart
// Rifle's, a Riposte's or a Hydra's muzzle is. Like the first-person gun's, its matrix is as the camera sees it, and only good until it is drawn.
void PdDartSeenGun(const uint8_t* base, uint32_t chr, uint32_t obj, uint32_t model) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  constexpr uint32_t kObjType = 3, kTypeWeapon = 8, kWeaponNumber = 92, kModelMatrices = 12;
  if (!chr || base[obj + kObjType] != kTypeWeapon) return;
  if (base[obj + kWeaponNumber] == pd::crossbow::kWeaponBolt) return XbowNoteStuck(base, obj, model);
  const bool riposte = base[obj + kWeaponNumber] == pd::riposte::kWeapon;
  const bool hydra = base[obj + kWeaponNumber] == pd::hydra::kWeapon;
  if (base[obj + kWeaponNumber] != da::kWeapon && !riposte && !hydra) return;
  const uint32_t matrix = pl::LoadU32(base, model + kModelMatrices), player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!matrix || !player) return;
  const rico::Vec x = RicoLoadVec(base, matrix), y = RicoLoadVec(base, matrix + 16), z = RicoLoadVec(base, matrix + 32);
  const auto world = [&](pl::Vec p) -> pl::Vec {
    const rico::Vec seen = RicoLoadVec(base, matrix + 48) + x * p.x + y * p.y + z * p.z;
    const rico::Vec at = RicoLoadVec(base, player + rico::kPlayerCamera) + DartFromView(base, player, seen);
    return {at.x, at.y, at.z};
  };
  const uint32_t frame = GuestU32(base, pl::kLevelFrames);
  da::g_seen_muzzles[chr] = {world(riposte ? pd::riposte::SeenPoint(pd::riposte::kMuzzle) : hydra ? pd::hydra::kSeenMuzzle : da::kSeenMuzzle), frame};
  if (!riposte) return;
  pd::riposte::SeenBlades& blades = pd::riposte::g_seen_blades[chr];  // the Riposte: its blades too
  for (int k = 0; k < 4; ++k) blades.at[k] = world(pd::riposte::SeenPoint(pd::riposte::kBladeTips[k]));
  blades.frame = frame;
}

// In the player's render (PdRenderBeams): shots, coils, sparks on the stunned, charges, rings.
uint32_t PdDartRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  const bool held = player && base[player + rico::kPlayerWeapon] == da::kWeapon;
  if (held && player == pl::Player(base, 0)) DartNoteGun(base, player);
  if (!held && da::g_shots.empty() && da::g_rings.empty() && da::g_stuns.empty() && da::g_coils.empty() &&
      da::g_charging.empty()) {
    return gdl;
  }
  const DartTextures tex = DartTexturesFor(base);
  if (!tex.beam) return gdl;
  ShredWantTextures(ctx, base, {tex.beam, tex.ring, tex.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const da::Look& look = da::g_look;
  const auto beams = [&](const std::vector<std::vector<rico::Vec>>& lines, uint32_t rgb, float width, float alpha) {
    gdl = DartBeams(ctx, base, gdl, tex.beam, camera, lines, rgb, width, alpha);
  };

  for (const da::Shot& s : da::g_shots) {
    const float age = s.age60 / (da::kShot60 * look.time);
    const float alpha = std::clamp(1.0f - age * age, 0.0f, 1.0f);
    rico::Vec from{s.from.x, s.from.y, s.from.z};
    const rico::Vec to{s.to.x, s.to.y, s.to.z};
    // A shot stays on its gun: left where it was fired, this PC's own would drift across the view of
    // a player who strafes, and another's would start at that PC's first-person muzzle.
    const bool mine = !s.owner.empty() && PdGeminiNumber(base, s.owner) == 0;
    rico::Vec muzzle;
    if (mine ? held && player == pl::Player(base, 0) && DartMuzzle(base, s.owner, &muzzle)
             : !s.owner.empty() && DartSeenMuzzle(base, s.owner, &muzzle)) from = muzzle;
    const float length = rico::Length(to - from);
    if (length < 1.0f) continue;
    const uint32_t rgb = look.colour[s.level - 1];
    const float strong = 0.8f + 0.12f * float(s.level);
    const uint32_t shape = s.seed + uint32_t(s.age60 / 3.0f);  // a new shape every 3 60ths
    std::vector<std::vector<rico::Vec>> lines;
    const int points = std::clamp(int(length / 22.0f), 8, 48);
    for (int k = 0; k < s.beams; ++k) {
      lines.push_back(DartLightning([&](float t) { return from + (to - from) * t; }, points, k, s.beams,
                                    7.0f + 1.0f * float(s.beams), 9.0f * look.jagged, shape, &camera));
    }
    beams(lines, rgb, 0.9f * strong * look.width, alpha);
    const float turn = float(shape % 7u);
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(rgb, alpha), {DartBillboard(to, camera, 26.0f * strong * (1.0f + age), turn)});
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, alpha), {DartBillboard(to, camera, 13.0f * strong, turn + 0.5f)});
  }

  // The Shock Coil: thick strands that leave the muzzle the way the gun points and bend to the
  // target, and a green-white pulse that runs back to the owner.
  for (const auto& [owner, who] : da::g_coils) {
    rico::Vec from;
    pl::Vec chest;
    if (!DartMuzzle(base, owner, &from) || !PdGeminiChest(base, who, &chest)) continue;
    const rico::Vec to{chest.x, chest.y, chest.z};
    const int n = PdGeminiNumber(base, owner);
    const float length = rico::Length(to - from);
    rico::Vec aim = to - from;
    if (n == 0) aim = RicoLoadVec(base, player + pl::kCamLook) * length;
    const rico::Vec bend = from + aim * 0.5f;
    const auto curve = [&](float t) { return from * ((1 - t) * (1 - t)) + bend * (2 * t * (1 - t)) + to * (t * t); };
    const uint32_t shape = 77u + uint32_t(da::g_clock60 / 4.0f);
    const int points = std::clamp(int(length / 25.0f), 8, 40);
    std::vector<std::vector<rico::Vec>> lines;
    for (int k = 0; k < 3; ++k) lines.push_back(DartLightning(curve, points, k, 3, 9.0f, 9.0f * look.jagged, shape));
    beams(lines, look.coil_colour, 1.7f * look.width, 0.95f);
    const float back = 1.0f - std::fmod(da::g_clock60 * float(da::g_rules.coil_rate) / 60.0f, 1.0f);
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xB8FFC8, 0.95f), {DartBillboard(curve(back), camera, 16.0f * look.width)});
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(look.coil_colour, 0.9f), {DartBillboard(to, camera, 24.0f, da::g_clock60 * 0.3f)});
  }

  // Sparks crawling over the stunned (not over this PC's own eyes).
  for (const auto& [who, stun] : da::g_stuns) {
    pl::Vec chest;
    if (stun.left60 <= 0.0f || PdGeminiNumber(base, who) == 0 || !PdGeminiChest(base, who, &chest)) continue;
    const uint32_t shape = 991u + uint32_t(da::g_clock60 / 4.0f);
    std::vector<std::vector<rico::Vec>> lines;
    for (uint32_t k = 0; k < 4; ++k) {
      // A short arc round the body: from an angle and a height to others.
      const float a = 6.2831853f * da::Noise(shape, k, 1u), y = -85.0f + 125.0f * da::Noise(shape, k, 2u);
      const float turn = 0.8f + 1.4f * da::Noise(shape, k, 3u), climb = -30.0f + 60.0f * da::Noise(shape, k, 4u);
      std::vector<rico::Vec> line;
      for (int i = 0; i <= 5; ++i) {
        const float t = float(i) / 5.0f;
        const float r = 21.0f + 9.0f * da::Noise(shape, k * 8u + uint32_t(i), 5u);
        line.push_back({chest.x + std::cos(a + turn * t) * r, chest.y + y + climb * t + 10.0f * da::Noise(shape, k * 8u + uint32_t(i), 6u),
                        chest.z + std::sin(a + turn * t) * r});
      }
      lines.push_back(line);
    }
    beams(lines, look.colour[stun.level - 1], 1.0f * look.width, std::min(1.0f, stun.left60 / 20.0f));
  }

  // Charging: a ball of light at the muzzle (this PC's own is drawn over its gun: PdDartGunRender).
  for (const auto& [who, level] : da::g_charging) {
    rico::Vec at;
    if (PdGeminiNumber(base, who) != 0 && DartMuzzle(base, who, &at)) gdl = DartChargeBall(ctx, base, gdl, tex.spark, at, camera, level, 1.8f);
  }

  for (const da::Ring& r : da::g_rings) {  // the death burst: flat, and one that faces the camera
    const float age = r.age60 / da::kRing60, grown = 1.0f - (1.0f - age) * (1.0f - age);
    const float size = std::max(5.0f, float(da::g_rules.burst_range) * grown), alpha = 1.0f - age * age;
    const rico::Vec at{r.at.x, r.at.y, r.at.z};
    ShredQuad flat;
    for (int i = 0; i < 4; ++i) {
      flat.corner[i] = at + rico::Vec{i & 1 ? size : -size, -40.0f, i >> 1 ? size : -size};
      flat.s[i] = float(i & 1);
      flat.t[i] = float(i >> 1);
    }
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(look.colour[4], alpha), {flat});
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(look.colour[4], alpha * 0.6f), {DartBillboard(at, camera, size * 0.7f)});
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, alpha), {DartBillboard(at, camera, 60.0f + 60.0f * age)});
  }
  return gdl;
}

// Right after the game drew the held gun (0x820FC7B4): what lies on it, or the gun would hide it.
uint32_t PdDartGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace da = pd::dart;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0) || base[player + rico::kPlayerWeapon] != da::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0) return gdl;
  const DartTextures tex = DartTexturesFor(base);
  if (!tex.beam) return gdl;
  ShredWantTextures(ctx, base, {tex.beam, tex.ring, tex.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const da::Look& look = da::g_look;
  const auto beams = [&](const std::vector<std::vector<rico::Vec>>& lines, uint32_t rgb, float width, float alpha) {
    gdl = DartBeams(ctx, base, gdl, tex.beam, camera, lines, rgb, width, alpha);
  };

  // The coil held with no one near the sight: short arcs that lick out of the muzzle.
  if (rico::Vec at; da::g_coil.held && da::g_coil.target.empty() && DartMuzzle(base, PdGeminiName(base, 0), &at)) {
    const uint32_t shape = 505u + uint32_t(da::g_clock60 / 4.0f);
    const rico::Vec look_at = RicoLoadVec(base, player + pl::kCamLook), up = RicoLoadVec(base, player + pl::kCamUp);
    const rico::Vec right{look_at.y * up.z - look_at.z * up.y, look_at.z * up.x - look_at.x * up.z, look_at.x * up.y - look_at.y * up.x};
    std::vector<std::vector<rico::Vec>> lines;
    for (int k = 0; k < 3; ++k) {
      const float side = 24.0f * da::Noise(shape, uint32_t(k), 1u) - 12.0f, high = 24.0f * da::Noise(shape, uint32_t(k), 2u) - 12.0f;
      const rico::Vec to = at + look_at * (14.0f + 18.0f * da::Noise(shape, uint32_t(k), 3u)) + right * side + up * high;
      lines.push_back(DartLightning([&](float t) { return at + (to - at) * t; }, 7, k, 3, 1.0f, 4.0f * look.jagged, shape));
    }
    beams(lines, look.coil_colour, 0.5f * look.width, 0.8f);
  }

  // The held gun: its three copper coils glow while it charges, while the Shock Coil is on, and when
  // a reload's cell goes in: sparks jump from the intake to it, the intake flashes, and the glow runs
  // along the coils to the front.
  {
    const uint32_t hand = player + pd::custom::kPlayerHands;
    const auto mine = da::g_charging.find(PdGeminiName(base, 0));
    const int level = mine == da::g_charging.end() ? 0 : mine->second;
    const bool coil = da::g_coils.count(PdGeminiName(base, 0)) != 0;
    const bool there = dart_gun.known;
    const float unit = dart_gun.unit;
    const rico::Vec port = DartGunPoint(da::kPort.x, da::kPort.y, da::kPort.z), cell = dart_gun.cell;
    da::CellIn& in = da::g_cell_in;
    if (there && pl::LoadU32(base, hand + da::kHandState) == 1) {
      const float far_off = rico::Length(cell - port) / unit;
      if (!in.done && far_off < 1.5f) in = {true, 0.0f};
      if (!in.done && far_off < da::kSparkReach) {
        const uint32_t shape = 313u + uint32_t(da::g_clock60 / 3.0f);
        std::vector<std::vector<rico::Vec>> lines;
        for (int k = 0; k < 4; ++k) {  // from the contact ring to the cell
          const float a = 6.2831853f * (float(k) + da::Noise(shape, uint32_t(k), 3u)) / 4.0f;
          const rico::Vec contact = DartGunPoint(da::kPort.x, da::kPort.y + 4.0f * std::sin(a), da::kPort.z + 4.0f * std::cos(a));
          lines.push_back(DartLightning([&](float t) { return contact + (cell - contact) * t; }, 7, k, 4, 0.6f * unit, 1.6f * unit * look.jagged, shape));
        }
        beams(lines, look.coil_colour, 0.22f * unit * look.width, 1.0f);
      }
    } else if (in.age60 > da::kCellIn60) {
      in = {};
    }
    if (in.done) in.age60 += pd::phantom::g_dt60;
    if (rico::Vec muzzle; level > 0 && DartMuzzle(base, PdGeminiName(base, 0), &muzzle)) {
      gdl = DartChargeBall(ctx, base, gdl, tex.spark, muzzle, camera, level, 1.0f);
    }
    const float since = in.done ? in.age60 / da::kCellIn60 : 1.0f;  // 0 = just in, 1 = settled
    if (there && since < 0.4f) {
      const float a = 1.0f - since / 0.4f;
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(look.coil_colour, a), {DartBillboard(port, camera, unit * (6.0f + 8.0f * since))});
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, a), {DartBillboard(port, camera, unit * 4.0f)});
    }
    for (int i = 0; there && i < 3; ++i) {
      const rico::Vec at = DartGunPoint(0.0f, da::kCoilHeight, da::kCoilsAt[i]);
      const float beat = std::sin(da::g_clock60 * (0.12f + 0.07f * float(level)) - float(i) * 1.3f);
      float bright = coil ? 0.8f + 0.2f * beat : level > 0 ? (0.3f + 0.12f * float(level)) * (0.8f + 0.2f * beat) : 0.0f;
      bright = std::max(bright, 1.0f - std::abs(since * 4.0f - 1.0f - float(i)));  // the glow running by
      if (bright <= 0.02f) continue;
      const uint32_t rgb = level > 0 ? look.colour[level - 1] : look.coil_colour;
      const float alpha = std::min(1.0f, bright * look.glow);
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(rgb, alpha), {DartBillboard(at, camera, unit * 7.5f)});
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, alpha * 0.5f), {DartBillboard(at, camera, unit * 3.0f)});
    }
  }
  return gdl;
}

// ---- The Drone's launcher: the folded drone in its cradle (pd_drone.h, "The launcher in the hands") ----
// Before the gun is drawn. The drone hangs on the joint of what the Slayer loads, which the game animates in a
// reload; this moves that joint along the rail, or takes it away.
void DronePoseLauncher(uint8_t* base) {
  namespace dr = pd::drone;
  namespace pl = pd::player;
  dr::Launcher& l = dr::g_launcher;
  const float dt60 = pd::phantom::g_dt60;
  l.since_deploy60 = std::min(l.since_deploy60 + dt60, 1000.0f);
  l.known = false;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0) || base[player + pd::custom::kPlayerWeapon] != dr::kWeapon) return;
  const pd::custom::Weapon* w = pd::custom::Find(dr::kWeapon);
  if (!w || !pd::custom::HasOwnModels(*w)) return;  // the Slayer's own model: its rocket stays as it is
  const uint32_t hand = player + pd::custom::kPlayerHands;
  const uint32_t def = pl::LoadU32(base, hand + pd::custom::kHandGunModel + 8), matrices = GuestU32(base, hand + 912);
  // (A switch may be under way, with another gun's model still in the hand.)
  if (!pd::chr::Plausible(def) || !matrices || pl::LoadS16(base, def + 14) <= int(dr::kLauncherPropulsor)) return;
  const bool loaded = int32_t(pl::LoadU32(base, hand + dr::kHandLoadedAmmo)) > 0;
  const bool reloading = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload;
  l.reload60 = reloading ? l.reload60 + dt60 : 0.0f;

  // The drone: whether it is there, and how far along the rail from its seat. The propulsor: how far behind
  // its own (with more drones the game loads the next one without a reload: the spent propulsor drops out
  // behind, and the next pair slides in).
  bool there = loaded;
  float along = 0.0f, behind = 0.0f;
  if (reloading) {
    there = l.reload60 > dr::kHandBrings60;
  } else if (l.since_deploy60 < dr::kRail60) {
    const float t = l.since_deploy60 / dr::kRail60;
    there = true;
    along = dr::kRailLength * t * t;
  } else if (l.since_deploy60 < dr::kNext60 + dr::kNextIn60) {
    there = false;
    if (loaded && l.since_deploy60 >= dr::kNext60) {
      const float left = 1.0f - (l.since_deploy60 - dr::kNext60) / dr::kNextIn60;
      there = true;
      behind = dr::kNextFrom * left * left;
    } else if (loaded) {
      const float t = std::max(0.0f, l.since_deploy60 - (dr::kNext60 - dr::kDrop60)) / dr::kDrop60;
      behind = dr::kNextFrom * t * t;
    }
  }
  const uint32_t body = matrices + dr::kLauncherBody * 64, drone = matrices + dr::kLauncherDrone * 64;
  const uint32_t propulsor = matrices + dr::kLauncherPropulsor * 64;
  rico::Vec row[4];
  for (uint32_t r = 0; r < 4; ++r) row[r] = RicoLoadVec(base, body + r * 16);
  if (behind > 0.0f) {
    for (uint32_t r = 0; r < 3; ++r) RicoStoreVec(base, propulsor + r * 16, row[r]);
    RicoStoreVec(base, propulsor + 48, row[3] + row[1] * dr::kDroneSeatY + row[2] * (dr::kDroneSeatZ - behind));
  }
  // The drone goes where the propulsor is, also in the hand.
  rico::Vec on[4];
  for (uint32_t r = 0; r < 4; ++r) on[r] = RicoLoadVec(base, propulsor + r * 16);
  for (uint32_t r = 0; r < 3; ++r) RicoStoreVec(base, drone + r * 16, there ? on[r] : on[r] * 0.0f);  // hidden: no size
  RicoStoreVec(base, drone + 48, on[3] + on[2] * (dr::kDroneJoint + along));

  // Where it is in the world: the lights on it, and where a drone leaves it.
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  for (uint32_t r = 0; r < 4; ++r) {
    const rico::Vec v = DartFromView(base, player, row[r]) + (r == 3 ? camera : rico::Vec{});
    l.body[r] = {v.x, v.y, v.z};
  }
  l.end = dr::LauncherPoint(l, 0.0f, dr::kRailTop, dr::kRailEnd);
  l.known = true;
  l.frame = pl::LoadU32(base, pl::kLevelFrames);
}

// Right after the game drew the launcher: its lights shine. The rail's run to the front, the windows
// on the arms glow while a drone is loaded, and the propulsor flashes when it throws one.
uint32_t PdDroneGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace dr = pd::drone;
  namespace pl = pd::player;
  const dr::Launcher& l = dr::g_launcher;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!l.known || !player || player != pl::Player(base, 0) || base[player + pd::custom::kPlayerWeapon] != dr::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0) return gdl;
  const DartTextures tex = DartTexturesFor(base);
  if (!tex.spark) return gdl;
  ShredWantTextures(ctx, base, {tex.beam, tex.ring, tex.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float unit = rico::Length({l.body[0].x, l.body[0].y, l.body[0].z}) * 10.0f, clock = pd::phantom::g_clock60;
  const auto glow = [&](float x, float y, float z, float size, uint32_t rgb, float alpha) {
    const pl::Vec p = dr::LauncherPoint(l, x, y, z);
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(rgb, std::clamp(alpha, 0.0f, 1.0f)), {DartBillboard({p.x, p.y, p.z}, camera, unit * size)}, 100.0f);
  };
  constexpr uint32_t kOrange = 0xFF5A14, kPale = 0xFFC080;
  const bool loaded = int32_t(pl::LoadU32(base, player + pd::custom::kPlayerHands + dr::kHandLoadedAmmo)) > 0;
  const float beat = 0.85f + 0.15f * std::sin(clock * 0.07f);
  const float thrown = std::max(0.0f, 1.0f - l.since_deploy60 / dr::kGunFlash60);
  constexpr int kRailLights = 7;
  for (int i = 0; i < kRailLights; ++i) {
    // A spot that runs to the front, a second and a half a round.
    float d = std::fmod(clock / 90.0f * float(kRailLights) - float(i) + float(kRailLights) * 1000.0f, float(kRailLights));
    const float run = loaded ? std::max(0.0f, 1.0f - d / 2.0f) : 0.0f;
    if (i < 2 && loaded) continue;  // the drone is over it (these lights are drawn over the whole gun)
    glow(0.0f, -2.3f, 6.0f + 4.9f * float(i), 2.6f, kOrange, 0.22f * beat + 0.35f * run + 0.6f * thrown);
  }
  for (int k = 0; k < 3; ++k) {  // only the left arm's window: the other one looks away from the player
    const pl::Vec p = dr::WindowLight(1, k);
    glow(p.x, p.y, p.z, 2.3f, kOrange, (loaded ? 0.45f * beat : 0.12f) + 0.4f * thrown);
    glow(p.x, p.y, p.z, 0.9f, kPale, loaded ? 0.35f * beat : 0.0f);
  }
  if (thrown > 0.0f) {
    glow(0.0f, dr::kPropulsorY, dr::kPropulsorZ, 6.0f + 6.0f * (1.0f - thrown), kOrange, thrown);
    glow(0.0f, dr::kPropulsorY, dr::kPropulsorZ, 4.0f * thrown, kPale, thrown);
  }
  return gdl;
}

// ---- The Demolition Bow: the bolt in its channel, and the light on the bolts (pd_crossbow.h) ---
// Before the gun is drawn.
void XbowPoseBolt(PPCContext& ctx, uint8_t* base) {
  namespace xbow = pd::crossbow;
  namespace pl = pd::player;
  xbow::Channel& c = xbow::g_channel;
  const float dt60 = pd::phantom::g_dt60;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0)) return;  // another player's turn: what is noted here is ours, so it stays
  if (base[player + pd::custom::kPlayerWeapon] != xbow::kWeaponDetonator) {
    c = {};
    return;
  }
  const pd::custom::Weapon* w = pd::custom::Find(xbow::kWeaponDetonator);
  if (!w || !pd::custom::HasOwnModels(*w)) return;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  const uint32_t def = pl::LoadU32(base, hand + pd::custom::kHandGunModel + 8), matrices = GuestU32(base, hand + 912);
  if (!pd::chr::Plausible(def) || !matrices || pl::LoadS16(base, def + 14) <= int(xbow::kJointBolt)) return;
  const int32_t state = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState));
  const int32_t ammo = int32_t(pl::LoadU32(base, hand + pd::drone::kHandLoadedAmmo));
  rico::Vec body[4];
  for (uint32_t r = 0; r < 4; ++r) body[r] = RicoLoadVec(base, matrices + xbow::kJointBody * 64 + r * 16);
  const float size2 = std::max(rico::Dot(body[2], body[2]), 1e-6f);
  // A joint against the gun's body, and back (the mesh's units are 10 of the matrices').
  const auto read = [&](uint32_t joint) {
    const uint32_t m = matrices + joint * 64;
    xbow::JointPose p;
    const rico::Vec at = RicoLoadVec(base, m + 48) - body[3];
    for (uint32_t k = 0; k < 3; ++k) {
      for (uint32_t r = 0; r < 3; ++r) p.row[r][k] = rico::Dot(RicoLoadVec(base, m + r * 16), body[k]) / size2;
      p.at[k] = rico::Dot(at, body[k]) / size2 / 10.0f;
    }
    return p;
  };
  const auto write = [&](uint32_t joint, const xbow::JointPose& p) {
    const uint32_t m = matrices + joint * 64;
    const auto turned = [&](const float* v) { return body[0] * v[0] + body[1] * v[1] + body[2] * v[2]; };
    for (uint32_t r = 0; r < 3; ++r) RicoStoreVec(base, m + r * 16, turned(p.row[r]));
    RicoStoreVec(base, m + 48, body[3] + turned(p.at) * 10.0f);
  };
  const auto mix = [](const xbow::JointPose& a, const xbow::JointPose& b, float t) {
    xbow::JointPose p;
    for (int k = 0; k < 3; ++k) {
      for (int r = 0; r < 3; ++r) p.row[r][k] = a.row[r][k] + (b.row[r][k] - a.row[r][k]) * t;
      p.at[k] = a.at[k] + (b.at[k] - a.at[k]) * t;
    }
    return p;
  };
  const auto smooth = [](float t) { return t = std::clamp(t, 0.0f, 1.0f), t * t * (3.0f - 2.0f * t); };

  const bool reloading = state == pd::custom::kHandStateReload;
  if (!c.known) c.known = true, c.ammo = ammo, c.up = ammo > 0 ? 1.0f : 0.0f;
  if (ammo < c.ammo && !reloading) c.shot = true, c.let_go = false, c.shot60 = dt60;
  else c.shot60 += dt60;
  c.ammo = ammo;

  // Where the bolt is: its own turn and its tail. In its place it lies straight along the gun.
  xbow::JointPose bolt{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0.0f, -0.04f, xbow::kNockSeat}};
  if (reloading) {
    if (!c.reloading) c.seated = 0, c.hand_was = false, c.shot = false, c.slide60 = 1000.0f;
    c.slide60 += dt60;
    const bool hand_shows = PsgPartShown(ctx, base, player, xbow::kPartHandBolt);
    if (hand_shows) {
      // The hand's bolt lies along its joint's -x, its up is the joint's.
      const xbow::JointPose j = read(xbow::kJointHandBolt);
      for (int k = 0; k < 3; ++k) {
        c.hand.row[0][k] = j.row[2][k], c.hand.row[1][k] = j.row[1][k], c.hand.row[2][k] = -j.row[0][k];
        c.hand.at[k] = j.at[k] - 0.08f * j.row[1][k];
      }
    } else if (c.hand_was && std::abs(c.hand.at[0]) < 5.0f) {  // it has just put one down, in the bow
      ++c.seated;
      c.slide60 = 0.0f;
      c.up = 1.0f;
    }
    c.hand_was = hand_shows;
    // The hand comes with one (at first it only reaches for it): the one that is there makes room.
    if (hand_shows || c.seated == 0) c.up = std::max(c.up - dt60 / xbow::kSink60, 0.0f);
    if (c.slide60 < xbow::kSlide60) bolt = mix(c.hand, bolt, smooth(c.slide60 / xbow::kSlide60));
  } else if (c.shot) {
    const float string = read(xbow::kJointString).at[2];  // the game's own string
    c.let_go = c.let_go || string > xbow::kStringLoose;
    if (!c.let_go) {
      // The game's string still waits: ours has gone, and trembles a little.
      const float t = c.shot60 < xbow::kSnap60 ? c.shot60 / xbow::kSnap60 : 1.0f + 0.10f * std::exp((xbow::kSnap60 - c.shot60) / 3.0f) * std::sin((c.shot60 - xbow::kSnap60) * 1.7f);
      for (const xbow::LoosePose& l : xbow::kLoose) write(l.joint, mix(read(l.joint), l.pose, t));
    }
    // The bolt is gone at once: the real one is in the air from this frame on, along the aim and not along the bow.
    // The next one: up from the slot while the string comes back to it, then back with the string.
    const float nock = xbow::kNockSeat + xbow::kRiseAhead;
    c.up = c.let_go && ammo > 0 ? std::clamp((1.0f - string) / (1.0f - nock), 0.0f, 1.0f) : 0.0f;
    bolt.at[2] = std::clamp(string + (xbow::kNockSeat - xbow::kStringDrawn), xbow::kNockSeat, nock);
    if ((c.let_go && string < xbow::kStringDrawn + 0.3f && c.shot60 > 20.0f) || c.shot60 > 90.0f) c.shot = false;
  } else {
    // Ready, or empty; after a reload that was cut short, the one that had made room comes back.
    c.up = std::clamp(c.up + (ammo > 0 ? dt60 : -dt60) / xbow::kSink60, 0.0f, 1.0f);
  }
  c.reloading = reloading;
  const bool there = c.up > 0.0f;
  bolt.at[1] -= xbow::kFloorDrop * (1.0f - smooth(c.up));

  // From the bolt's tail to its joint, which is above and ahead of it (crossbow_model.py).
  for (int k = 0; k < 3; ++k) bolt.at[k] += 0.68f * bolt.row[1][k] + 0.36f * bolt.row[2][k];
  if (!there) std::memset(bolt.row, 0, sizeof(bolt.row));  // hidden: no size
  write(xbow::kJointBolt, bolt);
}

// In the player's render: the light at the tail of every Demolition Bow bolt, flying, in a wall or in someone.
uint32_t PdXbowRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace xbow = pd::crossbow;
  namespace pl = pd::player;
  const uint32_t frame = xbow::LoadU32(base, xbow::kLevelFrames);
  for (auto it = xbow::g_bolt_places.begin(); it != xbow::g_bolt_places.end();) {  // the ones that are gone
    it = xbow::g_detonator_bolts.count(it->first) && frame - it->second.frame < 30 ? std::next(it) : xbow::g_bolt_places.erase(it);
  }
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || xbow::g_bolt_tint == pd::custom::kNoTint || xbow::g_bolt_places.empty()) return gdl;
  const DartTextures tex = DartTexturesFor(base);
  if (!tex.spark) return gdl;
  ShredWantTextures(ctx, base, {tex.beam, tex.ring, tex.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float light = xbow::BoltLight(frame);
  for (const auto& [obj, place] : xbow::g_bolt_places) {
    if (frame - place.frame > 2) continue;
    rico::Vec at;
    if (!xbow::LoadU32(base, place.prop + xbow::kPropParent)) {
      at = RicoLoadVec(base, place.prop + xbow::kPropPos) + RicoLoadVec(base, obj + xbow::kObjRealRot + 24) * (xbow::kBoltTail * 10.0f);
    } else if (place.posed && frame - place.posed <= 2) {
      at = {place.tail[0], place.tail[1], place.tail[2]};
    } else {
      continue;  // in someone who is out of view
    }
    at = at + pd::shredder::Unit(camera - at) * 2.0f;  // a little towards the eye: not cut by the bolt itself
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(xbow::g_bolt_tint, light), {DartBillboard(at, camera, 5.0f + 5.0f * light)});
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFD0C0, light * light), {DartBillboard(at, camera, 2.2f)});
  }
  return gdl;
}

// ---- The Phantom: drawing (pd_phantom.h, "The spirit" and "The capsule") ---------------------
namespace {
constexpr float kPi2 = 6.2831853f;

rico::Vec PhantomVec(pd::player::Vec v) { return {v.x, v.y, v.z}; }

// Where a point of the held Phantom's mesh is in the world (DartNoteGun noted the gun).
rico::Vec PhantomGunPoint(float x, float y, float z) {
  const DartGun& g = dart_gun;
  const pd::player::Vec o = pd::phantom::kBodyOrigin;
  return g.body[3] + (g.body[0] * (x - o.x) + g.body[1] * (y - o.y) + g.body[2] * (z - o.z)) * 10.0f;
}

// The capsule in the chamber (before the gun is drawn). While the gun is loaded, its joint takes
// the gun body's rotation and the chamber's place, so it moves with the gun and not with the hand;
// it is shown while it is loaded, and hidden once it is fired. During a reload, until it counts
// as loaded, the game's own animation and script have it. `loaded60`: since it went in, 60ths of
// a second. (Also the Scorpion's pack, which is modelled in the same place.)
void PhantomSeatCapsule(PPCContext& ctx, uint8_t* base, uint32_t player, bool loaded, float loaded60) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  const uint32_t hand = player + pd::custom::kPlayerHands, model = hand + pd::custom::kHandGunModel;
  const uint32_t def = pl::LoadU32(base, model + 8), matrices = GuestU32(base, hand + 912);
  if (!pd::chr::Plausible(def) || !matrices) return;
  // Another gun's model (a switch is under way) may not have the joint or the part.
  constexpr uint32_t kDefParts = 8, kDefNumParts = 12, kDefNumMatrices = 14;
  if (pl::LoadS16(base, def + kDefNumMatrices) <= int(ph::kCapsuleJoint)) return;
  const uint32_t parts = pl::LoadU32(base, def + kDefParts), count = uint32_t(pl::LoadS16(base, def + kDefNumParts));
  uint32_t node = 0;  // the part numbers follow the node pointers
  for (uint32_t i = 0; parts && i < count; ++i) {
    if (uint16_t(pl::LoadS16(base, parts + count * 4 + i * 2)) == ph::kCapsulePart) node = pl::LoadU32(base, parts + i * 4);
  }
  if (!node) return;
  PPCContext call = ctx;
  call.r1.u64 = ctx.r1.u32 - 0x800;
  call.r3.u64 = model;
  call.r4.u64 = node;
  sub_8218EF30(call, base);  // model_get_node_rw_data: a toggle's first word is whether it shows
  const uint32_t shown = call.r3.u32;
  const bool reloading = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload;
  const uint32_t body = matrices + ph::kBodyJoint * 64, capsule = matrices + ph::kCapsuleJoint * 64;
  rico::Vec row[4];
  for (uint32_t r = 0; r < 4; ++r) row[r] = RicoLoadVec(base, body + r * 16);
  if (loaded) {
    // The joint's place that puts the capsule's middle on the seat.
    const auto place = [](float seat, float body_at, float middle, float joint) { return (seat - body_at - middle + joint) * 10.0f; };
    const rico::Vec at = row[3] +
                         row[0] * place(ph::kSeat.x, ph::kBodyOrigin.x, ph::kCapsuleMiddle.x, ph::kCapsuleOrigin.x) +
                         row[1] * place(ph::kSeat.y, ph::kBodyOrigin.y, ph::kCapsuleMiddle.y, ph::kCapsuleOrigin.y) +
                         row[2] * place(ph::kSeat.z, ph::kBodyOrigin.z, ph::kCapsuleMiddle.z, ph::kCapsuleOrigin.z);
    // Just let go of, it glides there from the hand: `held` is its pose as it counted as loaded, in
    // the gun's axes (or the turning gun would leave it behind).
    static rico::Vec held[4];
    const float size = rico::Dot(row[0], row[0]);
    const auto in_gun = [&](rico::Vec v) {
      return rico::Vec{rico::Dot(v, row[0]), rico::Dot(v, row[1]), rico::Dot(v, row[2])} * (1.0f / size);
    };
    if (loaded60 <= 0.0f) {
      for (uint32_t r = 0; r < 3; ++r) held[r] = in_gun(RicoLoadVec(base, capsule + r * 16));
      held[3] = in_gun(RicoLoadVec(base, capsule + 48) - at);
    }
    const float left = reloading ? std::max(0.0f, 1.0f - loaded60 / ph::kSettle60) : 0.0f;
    const rico::Vec seated[4] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}};
    for (uint32_t r = 0; r < 4; ++r) {
      rico::Vec v = seated[r] + (held[r] - seated[r]) * (left * left);
      if (r < 3) v = pd::shredder::Unit(v);
      v = row[0] * v.x + row[1] * v.y + row[2] * v.z;
      RicoStoreVec(base, capsule + r * 16, r < 3 ? v : at + v);
    }
  }
  if (shown && (loaded || !reloading)) pl::StoreU32(base, shown, loaded ? 1 : 0);
}

struct PhantomTextures {
  uint32_t ribbon = 0, soul = 0;
};
// Descriptions of our two white textures (make_phantom.py), like the Laser's glow, which stands
// in for them without our files (as DartTexturesFor).
PhantomTextures PhantomTexturesFor(uint8_t* base) {
  namespace pl = pd::player;
  static uint32_t configs = 0;
  if (!configs) configs = rex::system::kernel_state()->memory()->SystemHeapAlloc(2 * 12);
  const uint32_t glow = pl::LoadU32(base, 0x82649990);
  if (!configs || !glow) return {};
  const auto& slots = pd::fileoverride::Get().texture_slots;
  const uint32_t numbers[2] = {pd::phantom::kTexRibbon, pd::phantom::kTexSoul};
  for (uint32_t i = 0; i < 2; ++i) {
    std::memcpy(base + configs + i * 12, base + glow, 12);
    if (slots.count(numbers[i])) pl::StoreU32(base, configs + i * 12, numbers[i]);
  }
  return {configs, configs + 12};
}

// One point of a ribbon: where it is, half its width there, and how solid it is.
struct RibbonPoint {
  rico::Vec at;
  float width, alpha;
};

// Puts `steps` pieces between every two points, on a smooth curve through them (Catmull-Rom), so a
// ribbon seen from close by has no corners.
std::vector<RibbonPoint> PhantomSmooth(const std::vector<RibbonPoint>& r, int steps) {
  std::vector<RibbonPoint> out;
  for (size_t i = 0; i + 1 < r.size(); ++i) {
    const rico::Vec a = r[i ? i - 1 : 0].at, b = r[i].at, c = r[i + 1].at, d = r[std::min(i + 2, r.size() - 1)].at;
    for (int k = 0; k < steps; ++k) {
      const float t = float(k) / float(steps), t2 = t * t, t3 = t2 * t;
      const rico::Vec at = a * (-0.5f * t3 + t2 - 0.5f * t) + b * (1.5f * t3 - 2.5f * t2 + 1.0f) +
                           c * (-1.5f * t3 + 2.0f * t2 + 0.5f * t) + d * (0.5f * t3 - 0.5f * t2);
      out.push_back({at, r[i].width + (r[i + 1].width - r[i].width) * t, r[i].alpha + (r[i + 1].alpha - r[i].alpha) * t});
    }
  }
  if (!r.empty()) out.push_back(r.back());
  return out;
}

// Draws ribbons that face the camera. A draw has one colour, so the pieces are gathered by how
// solid they are, in kFades steps: not too many draws, and a fade without visible steps.
uint32_t PhantomRibbons(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t texture, rico::Vec camera, uint32_t rgb,
                        const std::vector<std::vector<RibbonPoint>>& ribbons) {
  namespace sh = pd::shredder;
  constexpr int kSteps = 3, kFades = 24;
  std::vector<ShredQuad> by_alpha[kFades];
  for (const auto& rough : ribbons) {
    const std::vector<RibbonPoint> r = PhantomSmooth(rough, kSteps);
    std::vector<rico::Vec> side(r.size());
    for (size_t i = 0; i < r.size(); ++i) {
      const rico::Vec along = r[std::min(i + 1, r.size() - 1)].at - r[i ? i - 1 : 0].at;
      side[i] = sh::Unit(sh::Cross(along, camera - r[i].at)) * r[i].width;
    }
    for (size_t i = 0; i + 1 < r.size(); ++i) {
      const int solid = int((r[i].alpha + r[i + 1].alpha) * 0.5f * kFades + 0.5f);
      if (solid < 1) continue;
      ShredQuad q;
      q.corner[0] = r[i].at + side[i];
      q.corner[1] = r[i].at - side[i];
      q.corner[2] = r[i + 1].at + side[i + 1];
      q.corner[3] = r[i + 1].at - side[i + 1];
      // The texture's smoke runs down and up along the ribbon in turn, so the pieces join. It
      // stays clear of the texture's ends, where the filter would mix in the other end.
      constexpr int kRun = 4 * kSteps;  // pieces from one end of the texture to the other
      for (int k = 0; k < 4; ++k) {
        const int n = int(i % (2 * kRun)) + (k >> 1);
        q.s[k] = k & 1 ? 1.0f : 0.0f;
        q.t[k] = 0.03f + 0.94f * float(n <= kRun ? n : 2 * kRun - n) / float(kRun);
      }
      by_alpha[std::min(solid, kFades) - 1].push_back(q);
    }
  }
  for (int i = 0; i < kFades; ++i) {
    if (!by_alpha[i].empty()) gdl = DartDraw(ctx, base, gdl, texture, DartColour(rgb, float(i + 1) / float(kFades)), by_alpha[i]);
  }
  return gdl;
}

// Things right at the camera would fill the screen: they fade out from 260 units to 60.
float PhantomNearFade(rico::Vec at, rico::Vec camera) {
  return std::clamp((rico::Length(at - camera) - 60.0f) / 200.0f, 0.0f, 1.0f);
}

// A spirit: its ribbons, its head, and at its end the burst.
uint32_t PhantomDrawSpirit(PPCContext& ctx, uint8_t* base, uint32_t gdl, const PhantomTextures& tex, rico::Vec camera,
                           const pd::phantom::Spirit& s, rico::Vec head) {
  namespace ph = pd::phantom;
  namespace sh = pd::shredder;
  const float size = ph::g_spirit_size, clock = ph::g_clock60;
  const bool flying = s.ended60 < 0.0f;
  const float age = flying ? 0.0f : s.ended60 / ph::kBurst60;  // of the burst, 0 to 1
  rico::Vec along = PhantomVec(s.along), u, v;
  along = rico::Length(along) > 0.001f ? sh::Unit(along) : rico::Vec{0.0f, 0.0f, 1.0f};
  sh::Across(along, &u, &v);

  // Points every 30 units back along the way it came.
  std::vector<rico::Vec> way{head};
  std::vector<float> back{0.0f};
  constexpr float kStep = 30.0f;
  float walked = 0.0f, next = kStep;
  rico::Vec at = head;
  for (size_t i = s.path.size(); i-- > 0 && walked < ph::g_spirit_length;) {
    const rico::Vec to = PhantomVec(s.path[i]);
    const float piece = rico::Length(to - at);
    while (piece > 0.01f && next <= walked + piece && next <= ph::g_spirit_length) {
      way.push_back(at + (to - at) * ((next - walked) / piece));
      back.push_back(next);
      next += kStep;
    }
    walked += piece;
    at = to;
  }

  // Five ribbons wind round that way, further from it and wider the further back they are.
  std::vector<std::vector<RibbonPoint>> smoke, cores;
  for (int k = 0; k < 5 && way.size() > 1; ++k) {
    const float own = pd::dart::Noise(s.shape, uint32_t(k), 7u), turn = k & 1 ? -1.0f : 1.0f;
    std::vector<RibbonPoint> ribbon, core;
    for (size_t i = 0; i < way.size(); ++i) {
      const float t = back[i] / ph::g_spirit_length;  // 0 at the head, 1 at the end
      const float angle = kPi2 * (float(k) / 5.0f + own * 0.15f) + turn * (back[i] * 0.011f - clock * 0.07f);
      const float sway = 0.75f + 0.25f * std::sin(back[i] * 0.024f + clock * 0.09f + own * 9.0f);
      const float off = size * (2.0f + 30.0f * std::pow(t, 0.7f) + 14.0f * age) * sway;
      const rico::Vec p = way[i] + u * (std::cos(angle) * off) + v * (std::sin(angle) * off) + rico::Vec{0.0f, 14.0f * size * t, 0.0f};
      const float fade = std::pow(1.0f - t, 1.3f) * (1.0f - age) * (1.0f - age) * PhantomNearFade(p, camera);
      ribbon.push_back({p, size * (5.0f + 13.0f * t), fade * 0.75f});
      core.push_back({p, size * (2.2f + 2.0f * t), fade * std::max(0.0f, 1.0f - 2.0f * t)});
    }
    smoke.push_back(std::move(ribbon));
    cores.push_back(std::move(core));
  }

  if (!flying) {
    // The burst: wisps that curl away from the place, mostly back the way the spirit came.
    for (int k = 0; k < 11; ++k) {
      const float n1 = pd::dart::Noise(s.shape, uint32_t(k), 21u), n2 = pd::dart::Noise(s.shape, uint32_t(k), 22u);
      const float angle = kPi2 * (float(k) + 0.6f * n1) / 11.0f;
      const rico::Vec out = u * std::cos(angle) + v * std::sin(angle), curl = sh::Cross(along, out);
      const float reach = size * (70.0f + 70.0f * n2) * (1.0f - (1.0f - age) * (1.0f - age));
      std::vector<RibbonPoint> wisp;
      for (int i = 0; i <= 8; ++i) {
        const float t = float(i) / 8.0f, r = reach * (0.35f * age + (1.0f - 0.35f * age) * t);
        const rico::Vec p = head + out * r + curl * (std::sin(t * 4.0f + n1 * 6.0f) * 16.0f * size * t) -
                            along * (r * (0.25f + 0.5f * n1)) + rico::Vec{0.0f, 22.0f * age * t, 0.0f};
        const float fade = (1.0f - age) * std::sin(3.1415927f * std::clamp(0.12f + 0.88f * t, 0.0f, 1.0f)) * PhantomNearFade(p, camera);
        wisp.push_back({p, size * 9.0f * (1.0f - 0.6f * t), fade});
      }
      smoke.push_back(std::move(wisp));
    }
  }
  gdl = PhantomRibbons(ctx, base, gdl, tex.ribbon, camera, ph::kSpiritColour, smoke);
  gdl = PhantomRibbons(ctx, base, gdl, tex.ribbon, camera, 0xE8FFFF, cores);

  // The head: a glow and a white-hot heart that beat a little; at the end a flash.
  const float beat = 1.0f + 0.10f * std::sin(clock * 0.5f);
  const float fade = PhantomNearFade(head, camera) * (flying ? 1.0f : std::max(0.0f, 1.0f - 2.5f * age));
  const float big = size * beat * (flying ? 1.0f : 1.0f + 4.0f * age);
  if (fade > 0.02f) {
    gdl = DartDraw(ctx, base, gdl, tex.soul, DartColour(ph::kSpiritColour, fade), {DartBillboard(head, camera, 34.0f * big, clock * 0.03f)});
    gdl = DartDraw(ctx, base, gdl, tex.soul, DartColour(0xFFFFFF, fade), {DartBillboard(head, camera, 16.0f * big, clock * -0.05f)});
  }
  return gdl;
}
}  // namespace

// In the player's render (PdRenderBeams), before the gun is drawn: the spirits, the capsule's
// place, and the soul's light in the chamber (the gun, drawn after it, has its ribs in front).
uint32_t PdPhantomRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  const bool held = player && player == pl::Player(base, 0) && base[player + rico::kPlayerWeapon] == ph::kWeapon &&
                    GuestU32(base, player + kPlayerIsDead) == 0;
  if (held) {
    PhantomSeatCapsule(ctx, base, player, int32_t(pl::LoadU32(base, player + pd::custom::kPlayerHands + ph::kHandLoadedAmmo)) > 0, ph::g_loaded60);
    DartNoteGun(base, player);
  }
  if (!player || (!held && ph::g_spirits.empty())) return gdl;
  const PhantomTextures tex = PhantomTexturesFor(base);
  if (!tex.ribbon) return gdl;
  ShredWantTextures(ctx, base, {tex.ribbon, tex.soul, tex.soul});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  for (const ph::Spirit& s : ph::g_spirits) {
    // Flying: where its orb is now (the path has the frames before this one).
    rico::Vec head = PhantomVec(s.path.back());
    for (const ph::Orb& o : ph::g_orbs) {
      if (s.ended60 < 0.0f && o.obj == s.obj && ph::OrbLive(base, o)) head = RicoLoadVec(base, o.prop + pl::kPropPos);
    }
    gdl = PhantomDrawSpirit(ctx, base, gdl, tex, camera, s, head);
  }
  const bool loaded = held && int32_t(pl::LoadU32(base, player + pd::custom::kPlayerHands + ph::kHandLoadedAmmo)) > 0;
  ph::g_loaded60 = loaded ? ph::g_loaded60 + ph::g_dt60 : 0.0f;
  if (loaded && dart_gun.known) {
    const rico::Vec soul = PhantomGunPoint(ph::kSeat.x, ph::kSeat.y, ph::kSeat.z);
    const float unit = dart_gun.unit, beat = 0.85f + 0.15f * std::sin(ph::g_clock60 * 0.08f);
    gdl = DartDraw(ctx, base, gdl, tex.soul, DartColour(ph::kSpiritColour, 0.9f * beat), {DartBillboard(soul, camera, unit * 14.0f)});
  }
  return gdl;
}

// Right after the game drew the held gun: light on the ribs. It runs from the chamber to the mouth
// as the capsule goes in, then stays low and breathes.
uint32_t PdPhantomGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace ph = pd::phantom;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0) || base[player + rico::kPlayerWeapon] != ph::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0 || !dart_gun.known || ph::g_loaded60 <= 0.0f) return gdl;
  const PhantomTextures tex = PhantomTexturesFor(base);
  if (!tex.soul) return gdl;
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  constexpr int kLights = 6;
  for (int i = 0; i < kLights; ++i) {
    const float t = float(i) / float(kLights - 1);
    const float since = ph::g_loaded60 / 7.0f - float(i);  // each a little after the one before it
    if (since <= 0.0f) break;
    const float flash = std::max(0.0f, 1.0f - since / 4.0f);
    const float bright = 0.20f + 0.06f * std::sin(ph::g_clock60 * 0.07f - t * 4.0f) + 0.35f * flash;
    const rico::Vec at = PhantomGunPoint(ph::kSeat.x, ph::kSeat.y, ph::kSeat.z + 24.0f * t);
    gdl = DartDraw(ctx, base, gdl, tex.soul, DartColour(ph::kSpiritColour, bright), {DartBillboard(at, camera, dart_gun.unit * (7.0f + 3.0f * flash))});
  }
  return gdl;
}

// ---- Chronos: the light of its charge (pd_slow.h, "Colours") -----------------------------------
// Before the gun is drawn, while its matrices are good: where it is.
void PdSlowNoteGun(const uint8_t* base) {
  const uint32_t player = GuestU32(base, pd::player::kGVars + 1188);
  if (player && player == pd::player::Player(base, 0) && base[player + rico::kPlayerWeapon] == pd::slow::kWeaponSlow) DartNoteGun(base, player);
}

// Right after the game drew the held gun.
uint32_t PdSlowGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace slow = pd::slow;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0)) return gdl;
  if (base[player + rico::kPlayerWeapon] != slow::kWeaponSlow || GuestU32(base, player + kPlayerIsDead) != 0) {
    slow::g_shown_charge = 0.0f;
    return gdl;
  }
  const float dt = pd::phantom::g_dt60, clock = pd::phantom::g_clock60;
  const float charge = std::clamp(pl::LoadF32(base, player + pd::custom::kPlayerHands + slow::kHandCharge), 0.0f, slow::kMaxCharge);
  slow::g_shown_charge = std::max(charge, slow::g_shown_charge - 0.25f * dt);  // gone a third of a second after the shot
  const float full = slow::g_shown_charge / slow::kMaxCharge;  // 0 to 1
  slow::g_mote_clock += dt * (1.0f - full);
  if (full <= 0.01f || !dart_gun.known) return gdl;
  const PhantomTextures tex = PhantomTexturesFor(base);
  if (!tex.soul) return gdl;
  ShredWantTextures(ctx, base, {tex.ribbon, tex.soul, tex.soul});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const uint32_t rgb = slow::g_charge_colour >> 8;
  const float unit = dart_gun.unit;
  // A point of the gun's mesh, `x` and `y` measured from the barrel's middle.
  const auto point = [&](float x, float y, float z) {
    const pl::Vec o = slow::kGunBodyOrigin;
    return dart_gun.body[3] + (dart_gun.body[0] * (x - o.x) + dart_gun.body[1] * (y + slow::kGunBore - o.y) + dart_gun.body[2] * (z - o.z)) * 10.0f;
  };
  const auto light = [&](rico::Vec at, uint32_t colour, float alpha, float size, float turn) {
    gdl = DartDraw(ctx, base, gdl, tex.soul, DartColour(colour, std::min(alpha, 1.0f)), {DartBillboard(at, camera, unit * size, turn)});
  };

  // The core fills from the drum to the muzzle, a white-hot front ahead of it.
  constexpr int kLights = 9;
  const float reach = full * float(kLights);
  for (int i = 0; i < kLights; ++i) {
    const float lit = std::clamp(reach - float(i), 0.0f, 1.0f);
    if (lit <= 0.0f) break;
    const float z = slow::kGunDrumZ + (slow::kGunMuzzleZ - slow::kGunDrumZ) * (float(i) + 0.5f) / float(kLights);
    const float beat = 0.85f + 0.15f * std::sin(clock * (0.10f + 0.25f * full) - float(i) * 0.8f);
    light(point(0.0f, 0.0f, z), rgb, (0.20f + 0.16f * full) * lit * beat, 2.6f + 1.0f * full, 0.0f);
    if (reach - float(i) <= 1.0f || full >= 1.0f) light(point(0.0f, 0.0f, z), 0xFFFFFF, 0.55f * lit * beat, 1.5f, 0.0f);
  }
  // The motes: each comes in from its own side, over and over; more of them the fuller it is.
  constexpr int kMotes = 18;
  for (int i = 0; i < kMotes; ++i) {
    const float strong = std::clamp(full * 1.4f * float(kMotes) - float(i), 0.0f, 1.0f);
    if (strong <= 0.0f) break;
    const float life = slow::g_mote_clock / 40.0f + pd::dart::Noise(71u, uint32_t(i), 1u);
    const uint32_t round = uint32_t(life);
    const float t = life - float(round);  // 0 = just appeared, 1 = in the barrel
    const float angle = 6.2831853f * pd::dart::Noise(round, uint32_t(i), 2u) + 0.8f * t;
    const float off = (4.5f + 7.0f * pd::dart::Noise(round, uint32_t(i), 3u)) * std::pow(1.0f - t, 1.2f) + 0.8f;
    const float z = -4.0f + 18.0f * pd::dart::Noise(round, uint32_t(i), 4u) + 3.0f * t;
    const float shine = strong * std::min(1.0f, 5.0f * t) * (0.8f + 0.2f * std::sin(clock * 0.2f + float(i)));
    const rico::Vec at = point(std::cos(angle) * off, std::sin(angle) * off, z);
    light(at, rgb, shine, 1.5f, 0.0f);
    light(at, 0xFFFFFF, shine, 0.55f, 0.0f);
  }
  // Nearly full: a light grows at the muzzle.
  if (const float ball = std::clamp((full - 0.6f) / 0.4f, 0.0f, 1.0f); ball > 0.0f) {
    const float beat = 0.88f + 0.12f * std::sin(clock * 0.35f);
    const rico::Vec at = point(0.0f, 0.0f, slow::kGunMuzzleZ + 0.6f);
    light(at, rgb, 0.75f * ball, 5.0f * ball * beat, clock * 0.03f);
    light(at, 0xFFFFFF, 0.9f * ball, 2.4f * ball * beat, clock * -0.05f);
  }
  return gdl;
}

// ---- The Riposte (pd_riposte.h) -------------------------------------------------------------
REXCVAR_DEFINE_DOUBLE(pd_riposte_damage, 1.4, "PerfectDark", "Warden: a Pulse Shot's damage (8 = full health)");
REXCVAR_DEFINE_INT32(pd_riposte_fire_rate, 100, "PerfectDark", "Warden: how soon it fires again, %");
REXCVAR_DEFINE_INT32(pd_riposte_clip, 20, "PerfectDark", "Warden: its clip, rounds");
REXCVAR_DEFINE_DOUBLE(pd_riposte_absorb, 1.2, "PerfectDark", "Warden: the damage the barrier stops for each round in the clip (8 = full health)");
REXCVAR_DEFINE_DOUBLE(pd_riposte_drain, 1.5, "PerfectDark", "Warden: the rounds the barrier uses up a second while it is up");
REXCVAR_DEFINE_INT32(pd_riposte_arc, 60, "PerfectDark", "Warden: how far to each side the barrier covers, degrees");
REXCVAR_DEFINE_DOUBLE(pd_riposte_perfect, 0.3, "PerfectDark", "Warden: a hit this soon after raising the barrier is a perfect catch, seconds");
REXCVAR_DEFINE_INT32(pd_riposte_perfect_bonus, 50, "PerfectDark", "Warden: how much more a perfect catch stores, %");
REXCVAR_DEFINE_DOUBLE(pd_riposte_cooldown, 0.5, "PerfectDark", "Warden: the barrier can't be raised again for this long after it was lowered, seconds");
REXCVAR_DEFINE_DOUBLE(pd_riposte_store, 16.0, "PerfectDark", "Warden: the most damage it stores");
REXCVAR_DEFINE_INT32(pd_riposte_give_back, 60, "PerfectDark", "Warden: how much of the stored damage the lance does, %");
REXCVAR_DEFINE_INT32(pd_riposte_blast, 50, "PerfectDark", "Warden: how much of a blast from the front the barrier stops, %");
REXCVAR_DEFINE_INT32(pd_riposte_walk, 60, "PerfectDark", "Warden: how fast its owner walks with the barrier up, %");
REXCVAR_DEFINE_INT32(pd_riposte_sims, 40, "PerfectDark", "Warden: how often a simulant that is hit from the front raises the barrier, %");
REXCVAR_DEFINE_STRING(pd_riposte_colour, "#38E0D0", "PerfectDark", "Warden: the barrier's colour with nothing stored (a name or #RRGGBB)");
REXCVAR_DEFINE_STRING(pd_riposte_colour_full, "#FFA028", "PerfectDark", "Warden: the barrier's colour when it is full (a name or #RRGGBB)");
REXCVAR_DEFINE_INT32(pd_riposte_barrier, 100, "PerfectDark", "Warden: how solid the others' barriers look, %");
REXCVAR_DEFINE_INT32(pd_riposte_own_barrier, 100, "PerfectDark", "Warden: how solid your own barrier looks to you, %");

namespace {
bool riposte_hosting = false;
pd::riposte::Rules riposte_sent;
uint32_t riposte_poll_frames = 0;

pd::riposte::Rules PdRiposteOwnRules() {
  const auto number = [](double v, double low, double high) { return float(std::clamp(v, low, high)); };
  pd::riposte::Rules r;
  r.damage = number(REXCVAR_GET(pd_riposte_damage), 0.0, 50.0);
  r.fire_rate = std::clamp(REXCVAR_GET(pd_riposte_fire_rate), 10, 400);
  r.clip = std::clamp(REXCVAR_GET(pd_riposte_clip), 1, 200);
  r.absorb = number(REXCVAR_GET(pd_riposte_absorb), 0.1, 500.0);
  r.drain = number(REXCVAR_GET(pd_riposte_drain), 0.0, 100.0);
  r.arc = std::clamp(REXCVAR_GET(pd_riposte_arc), 10, 180);
  r.perfect = number(REXCVAR_GET(pd_riposte_perfect), 0.0, 5.0);
  r.perfect_bonus = std::clamp(REXCVAR_GET(pd_riposte_perfect_bonus), 0, 500);
  r.cooldown = number(REXCVAR_GET(pd_riposte_cooldown), 0.0, 60.0);
  r.store = number(REXCVAR_GET(pd_riposte_store), 0.5, 500.0);
  r.give_back = std::clamp(REXCVAR_GET(pd_riposte_give_back), 0, 500);
  r.blast = std::clamp(REXCVAR_GET(pd_riposte_blast), 0, 100);
  r.walk = std::clamp(REXCVAR_GET(pd_riposte_walk), 10, 100);
  r.sims = std::clamp(REXCVAR_GET(pd_riposte_sims), 0, 100);
  return r;
}
void PdRiposteLogRules(const char* who, const pd::riposte::Rules& r) {
  REXLOG_INFO("[riposte] {}: pulse {:.2f}, fire rate {}%, clip {}; barrier: a round stops {:.2f}, uses {:.2f} a second, "
              "arc {}, cooldown {:.2f} s", who, r.damage, r.fire_rate, r.clip, r.absorb, r.drain, r.arc, r.cooldown);
  REXLOG_INFO("[riposte] {}: perfect {:.2f} s +{}%, stores {:.2f}, gives back {}%, blast {}%, walk {}%, simulants {}%", who,
              r.perfect, r.perfect_bonus, r.store, r.give_back, r.blast, r.walk, r.sims);
}

// The host sends its rules, a joined PC uses them (as PdGeminiRulesFrame).
void PdRiposteRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace ri = pd::riposte;
  const ri::Rules own = PdRiposteOwnRules();
  if (netplay::IsHostingSession()) {
    if (!riposte_hosting || own != riposte_sent) {
      const std::vector<uint8_t> blob = ri::EncodeBlob(own);
      netplay::SetHostBlob(ri::kBlobKey, blob.data(), blob.size());
      PdRiposteLogRules("hosting: rules sent to the joined PCs", own);
      riposte_hosting = true;
      riposte_sent = own;
    }
    ri::g_rules = own;
    return;
  }
  riposte_hosting = false;
  if (!netplay::IsJoinedSession()) {
    ri::g_rules = own;
    return;
  }
  if (++riposte_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  ri::Rules host;
  const bool heard = netplay::LatestHostBlob(ri::kBlobKey, &blob) && ri::DecodeBlob(blob.data, &host);
  if (host != ri::g_rules) PdRiposteLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  ri::g_rules = host;
}
}  // namespace

// Each frame (game thread, PdNoteGameFrame): the rules and this PC's own look.
void PdRiposteFrame(uint8_t* base) {
  namespace ri = pd::riposte;
  const auto colour = [](const std::string& text, uint32_t* out) {
    const uint32_t c = pd::custom::ParseTint(text);
    *out = c == pd::custom::kNoTint ? 0xFFFFFF : c;
  };
  colour(REXCVAR_GET(pd_riposte_colour), &ri::g_look.empty);
  colour(REXCVAR_GET(pd_riposte_colour_full), &ri::g_look.full);
  ri::g_look.barrier = float(std::clamp(REXCVAR_GET(pd_riposte_barrier), 20, 300)) / 100.0f;
  ri::g_look.own = float(std::clamp(REXCVAR_GET(pd_riposte_own_barrier), 0, 300)) / 100.0f;
  PdRiposteRulesFrame();
  if (pd::custom::g_installed) ri::ApplyDamage(base);
}

// ---- The Riposte: the trigger -----------------------------------------------------------------

namespace {
// The barrier lives on the rounds in the clip (ri::Sync): `clip` = where the game keeps their number.
void PdRiposteClip(uint8_t* base, pd::riposte::Wall& w, uint32_t clip) {
  const int loaded = int32_t(pd::player::LoadU32(base, clip));
  const int left = pd::riposte::Sync(w, loaded);
  if (left != loaded) pd::player::StoreU32(base, clip, uint32_t(left));
}
}  // namespace

// The player's input step just before it hands the trigger to the gun (0x820F4190, after the Charge
// Dart Rifle's own): what the gun is told. Only this PC's player.
uint32_t PdRiposteTrigger(uint8_t* base, uint32_t trigger) {
  namespace ri = pd::riposte;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, kGVarsCurrentPlayer);
  if (!player || player != pl::Player(base, 0) || GuestU32(base, kGVarsMpRunning) == 0) return trigger;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  const bool holds = base[player + pd::custom::kPlayerWeapon] == ri::kWeapon && GuestU32(base, player + kPlayerIsDead) == 0;
  if (!holds || pd::dart::HoldsFire() || !(base[hand + ri::kHandFunction] & 1)) {
    ri::Lower(ri::g_wall);  // dead, stunned, another weapon or function: what it stored is lost
    ri::g_press60 = 0.0f;
    return trigger;
  }
  const bool idle = pl::LoadU32(base, hand + ri::kHandState) == 0;
  PdRiposteClip(base, ri::g_wall, hand + ri::kHandLoadedAmmo);
  if (!idle && ri::g_wall.up) ri::Lower(ri::g_wall);  // a reload with the barrier up: what it stored is lost
  // Empty: the game reloads once it was told of a click and the trigger is let go. So it hears a
  // short click, even if the trigger is still held from a barrier that broke.
  static bool clicked = false;
  if (trigger == 0) clicked = false;
  if (ri::g_wall.rounds <= 0.0f && !ri::g_wall.up && ri::g_press60 <= 0.0f) {
    const bool click = trigger != 0 && idle && !clicked;
    clicked |= click;
    return click ? 1 : 0;
  }
  const bool waiting = ri::g_press60 > 0.0f;
  const bool press = ri::BarrierTrigger(trigger != 0, idle, pd::phantom::g_dt60);
  if (press && !waiting) ri::g_lance_due = true;
  if (press && !waiting) {  // the lance's round is a gift: an empty clip can't stop it
    const uint32_t loaded = pl::LoadU32(base, hand + ri::kHandLoadedAmmo);
    pl::StoreU32(base, hand + ri::kHandLoadedAmmo, loaded + 1);
  }
  return press ? 1 : 0;
}

// How fast this PC's player moves (PdSlowMoveClock).
float PdRiposteWalk() {
  return pd::riposte::g_wall.up ? float(pd::riposte::g_rules.walk) / 100.0f : 1.0f;
}

// ---- The Riposte: stopping hits -------------------------------------------------------------------
namespace {
// Where fighter `n` is, and the way they face, in degrees as a player's theta. A simulant's prop
// turns with its walk; what it aims at is its look angle, which counts the other way round.
bool PdRipostePlaceOf(const uint8_t* base, int n, pd::player::Vec* at, int16_t* room, float* theta) {
  if (!PdSwapPlaceOf(base, n, at, room, theta)) return false;
  const uint32_t bot = n >= 8 ? pd::chr::AibotOf(base, pd::chr::ChrOfMpNumber(base, n)) : 0;
  if (bot) *theta = -pd::player::LoadF32(base, bot + pd::sims::kAibotLookAngle) * 180.0f / 3.14159265f;
  return true;
}

// Is `from` in front of fighter `n` (their multiplayer number), as their barrier covers it?
bool PdRiposteCovers(const uint8_t* base, int n, const pd::player::Vec& from) {
  pd::player::Vec at;
  int16_t room = 0;
  float theta = 0.0f;
  if (n < 0 || !PdRipostePlaceOf(base, n, &at, &room, &theta)) return false;
  const float a = theta * 3.14159265f / 180.0f;
  const float x = from.x - at.x, z = from.z - at.z, away = std::hypot(x, z);
  if (away < 1.0f) return false;
  const float along = (-std::sin(a) * x + std::cos(a) * z) / away;  // 1 = straight ahead
  return along >= std::cos(float(pd::riposte::g_rules.arc) * 3.14159265f / 180.0f);
}

// The barrier a fighter this PC runs has: this PC's player's, or on the host a simulant's.
pd::riposte::Wall* PdRiposteWallOf(const uint8_t* base, int n) {
  namespace ri = pd::riposte;
  if (n == 0) return &ri::g_wall;
  return n >= 8 && n < 16 && pd::chr::RunsSimulants(base) ? &ri::g_bots[n - 8].wall : nullptr;
}
bool PdRiposteHolds(const uint8_t* base, int n) { return pd::phantom::Holds(base, n, pd::riposte::kWeapon); }

// A simulant was hit from the front: it may raise the barrier, for what comes next.
void PdRiposteBotHit(const uint8_t* base, int n, int attacker) {
  namespace ri = pd::riposte;
  ri::Bot& b = ri::g_bots[n - 8];
  if (!PdRiposteHolds(base, n) || !PdPhantomAlive(base, n) || !ri::CanRaise(b.wall)) return;
  if (std::rand() % 100 >= ri::g_rules.sims) return;
  ri::Raise(b.wall);
  b.hold60 = 60.0f + float(std::rand() % 60);
  b.attacker = PdGeminiName(base, attacker);
}

// Does the barrier of `victim`, whom this PC runs, stop `damage` coming from `from`? (`attacker`
// and `victim`: multiplayer numbers.) If it does, the hit is stored.
bool PdRiposteStops(const uint8_t* base, int attacker, int victim, const pd::player::Vec& from, float damage) {
  namespace ri = pd::riposte;
  ri::Wall* w = PdRiposteWallOf(base, victim);
  if (!w || attacker == victim || !PdRiposteCovers(base, victim, from)) return false;
  if (!w->up) {
    if (victim >= 8) PdRiposteBotHit(base, victim, attacker);
    return false;
  }
  const ri::Caught c = ri::Catch(*w, damage);
  ri::Catches& all = victim == 0 ? ri::g_catches : ri::g_bots[victim - 8].catches;
  all.damage += damage;
  all.perfect |= c.perfect;
  all.broke |= c.broke;
  all.any = true;
  all.from = from;
  if (victim >= 8) ri::g_bots[victim - 8].attacker = PdGeminiName(base, attacker);
  return true;
}
}  // namespace

// chr_damage's entry (PdHookCustomPower), on the PC that works out a hit: is it one that a barrier
// here must let through? Its result waits for PdRiposteHitEntry, called from inside chr_damage.
// `shield` (r9): 0 for what goes past a shield too (poison).
void PdRiposteNote(const uint8_t* base, uint32_t chr, uint32_t gset, uint32_t attacker_prop, uint32_t shield) {
  namespace ri = pd::riposte;
  namespace pl = pd::player;
  const int victim = PdPhantomNumberOfChr(base, chr);
  const ri::Wall* w = PdRiposteWallOf(base, victim);
  if (!w) return;
  bool through = (shield & 0xFF) == 0 || attacker_prop == pd::chr::PropOfChr(base, chr) || !gset;  // (!gset: a blast, cut already)
  if (gset && base[gset] < 0x5E) {
    const uint32_t def = pl::LoadU32(base, pd::custom::kWeapons + uint32_t(base[gset]) * 4);
    const uint32_t func = def ? pl::LoadU32(base, def + (base[gset + 3] & 1 ? ri::kDefSecondary : ri::kDefPrimary)) : 0;
    through |= func && (pl::LoadU32(base, func + ri::kFuncType) & 0xFF) == ri::kTypeMelee;
  }
  ri::g_let_through = through ? GuestU32(base, pl::kLevelFrames) : ri::kNoFrame;
}

namespace {
// A hit from another PC says nothing of its weapon. It is taken for a punch when the attacker's
// weapon can only punch, or when they are at arm's length with one that can (a pistol whip).
bool PdRipostePunch(const uint8_t* base, int attacker, int victim) {
  namespace ri = pd::riposte;
  namespace pl = pd::player;
  for (uint32_t weapon = 1; weapon < 0x5E; ++weapon) {
    if (!pd::phantom::Holds(base, attacker, uint8_t(weapon))) continue;
    const uint32_t def = pl::LoadU32(base, pd::custom::kWeapons + weapon * 4);
    int functions = 0, punches = 0;
    for (const uint32_t slot : {ri::kDefPrimary, ri::kDefSecondary}) {
      const uint32_t func = def ? pl::LoadU32(base, def + slot) : 0;
      if (!func) continue;
      ++functions;
      punches += (pl::LoadU32(base, func + ri::kFuncType) & 0xFF) == ri::kTypeMelee;
    }
    if (punches == 0) return false;
    if (punches == functions) return true;
    pl::Vec a, b;
    return PdGeminiChest(base, PdGeminiName(base, attacker), &a) && PdGeminiChest(base, PdGeminiName(base, victim), &b) &&
           PdDroneDist(a, b) < ri::kArmsLength;
  }
  return false;
}
}  // namespace

// The player-hit function's entry (0x821274A0; the attacker's and the victim's multiplayer numbers,
// f2 = the health it takes, 1 = all of it). True: the hit never happened. `here`: the hit was worked
// out on this PC, so PdRiposteNote knows its weapon and there is no need to guess at a punch.
bool PdRiposteHitEntry(const uint8_t* base, int attacker, int victim, double health, bool here) {
  namespace ri = pd::riposte;
  const bool through = ri::g_let_through == GuestU32(base, pd::player::kLevelFrames) ||
                       (!here && attacker >= 0 && PdRiposteWallOf(base, victim) && PdRipostePunch(base, attacker, victim));
  ri::g_let_through = ri::kNoFrame;
  const ri::Wall* w = PdRiposteWallOf(base, victim);
  if (!w || (!w->up && victim == 0)) return false;
  pd::player::Vec from;
  if (through || attacker < 0 || !PdGeminiChest(base, PdGeminiName(base, attacker), &from)) return false;
  if (health <= 0.0) return w->up && PdRiposteCovers(base, victim, from);
  return PdRiposteStops(base, attacker, victim, from, float(health) * pd::gemini::kFullHealth);
}

// The same at chr_damage's entry, for a hit worked out on the PC that runs the victim: any hit on a
// simulant, and on the host's own player one by a simulant. The game takes the health right there
// and never calls the player-hit function. True: the hit never happened.
bool PdRiposteStopsHere(const uint8_t* base, uint32_t chr, uint32_t attacker_prop, uint32_t hitpart, double damage) {
  // A mod's own damage (a lance, what is left of a blast, poison): the barrier had its say already.
  if (pd::dart::g_dealing || pd::gemini::g_dealing) return false;
  const int victim = PdPhantomNumberOfChr(base, chr);
  if (!PdRiposteWallOf(base, victim)) return false;  // another PC runs them
  // chr_damage multiplies the damage by the part that was hit, but only later.
  const double part = pd::sniper::PartMultiplier(hitpart);
  return PdRiposteHitEntry(base, PdPhantomNumberOfProp(base, attacker_prop), victim, damage * part / pd::gemini::kFullHealth, true);
}

// chr_damage_by_explosion's entry (0x8212DF58; r6 = who set it off, r7 = where): the damage left,
// below 0 when the hit is sent our own way (pd_riposte.h, g_blasts).
double PdRiposteBlast(const uint8_t* base, uint32_t chr, uint32_t attacker_prop, uint32_t at, double damage) {
  namespace ri = pd::riposte;
  const int victim = PdPhantomNumberOfChr(base, chr);
  const int attacker = PdPhantomNumberOfProp(base, attacker_prop);
  if (!at || victim < 0 || attacker < 0) return damage;
  pd::player::Vec from = pd::player::LoadVec(base, at), chest;
  if (PdGeminiChest(base, PdGeminiName(base, victim), &chest) && std::hypot(from.x - chest.x, from.z - chest.z) < ri::kAtTheBody) {
    PdGeminiChest(base, PdGeminiName(base, attacker), &from);
  }
  const ri::Wall* w = PdRiposteWallOf(base, victim);
  const float stops = float(damage) * float(ri::g_rules.blast) / 100.0f;
  if (!w) {  // someone another PC runs
    const auto it = ri::g_shown.find(PdGeminiName(base, victim));
    if (it == ri::g_shown.end() || !it->second.up) return damage;
    ri::Blast& b = ri::g_blasts[victim];
    b.damage += float(damage);
    b.attacker = attacker;
    b.at = from;
    return -1.0;
  }
  if (!w->up || stops <= 0.0f) return damage;
  return PdRiposteStops(base, attacker, victim, from, stops) ? damage - stops : damage;
}

// Another mod's own hit message (a Charge Dart Rifle's): does `who`'s barrier stop it? The PC that
// runs `who` decides and stores it; the others only need to know what to draw.
bool PdRiposteStopsMessage(const uint8_t* base, const std::string& owner, const std::string& who, float damage) {
  namespace ri = pd::riposte;
  pd::player::Vec from;
  const int n = PdGeminiNumber(base, who);
  if (n < 0 || !PdGeminiChest(base, owner, &from)) return false;
  if (PdRiposteWallOf(base, n)) return PdRiposteStops(base, PdGeminiNumber(base, owner), n, from, damage);
  const auto it = ri::g_shown.find(who);
  return it != ri::g_shown.end() && it->second.up && PdRiposteCovers(base, n, from);
}

// ---- The Riposte: the lance ----------------------------------------------------------------------

// chr_damage just before it sends a hit (PdSlowHitSend), on the shooter's PC.
void PdRiposteHitSend(const uint8_t* base, uint32_t gset, uint32_t attacker, uint32_t victim) {
  namespace ri = pd::riposte;
  if (base[gset] != ri::kWeapon || !(base[gset + 3] & 1) || pd::dart::g_dealing || attacker != 0) return;
  ri::g_hits.push_back({int(attacker), int(victim)});
}

namespace {
void PdRiposteSend(PPCContext& ctx, uint8_t* base, pd::riposte::Message m) {
  namespace ri = pd::riposte;
  m.from = PdGeminiName(base, 0);
  m.number = ri::g_next_message++;
  const std::vector<uint8_t> data = ri::Encode(m);
  pd::netmsg::Send(ctx, base, ri::kChannel, data.data(), data.size());
  ri::g_inbox.push_back(m);
}
// A message about fighter `owner`, with how their barrier is now.
pd::riposte::Message PdRiposteAbout(pd::riposte::Kind kind, const std::string& owner, const pd::riposte::Wall& w) {
  pd::riposte::Message m;
  m.kind = kind;
  m.owner = owner;
  m.energy = w.rounds / float(pd::riposte::g_rules.clip);
  m.stored = w.stored / pd::riposte::g_rules.store;
  return m;
}
}  // namespace
void PdRiposteOnPacket(const pd::netmsg::Packet& p) {
  pd::riposte::Message m;
  if (pd::riposte::Decode(p.data, &m)) pd::riposte::g_inbox.push_back(m);
}

// shot_create's hook (PdShotCreated), this PC's player's shot: a lance is shown everywhere.
void PdRiposteShot(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t hand) {
  namespace ri = pd::riposte;
  namespace pl = pd::player;
  if (player != pl::Player(base, 0) || !(base[hand + ri::kHandFunction] & 1)) return;
  if (!ri::g_lance_due) return;  // the game makes its shot more than once
  ri::g_lance_due = false;
  ri::Message m = PdRiposteAbout(ri::kLance, PdGeminiName(base, 0), ri::g_wall);
  m.amount = ri::g_lance;
  const pl::Vec eye = pl::LoadVec(base, ctx.r1.u32 + 144), dir = pl::LoadVec(base, ctx.r1.u32 + 112);
  m.a = pl::LoadVec(base, hand + rico::kHandMuzzlePos);
  if (PdDroneDist(m.a, eye) > 200.0f) m.a = {eye.x + dir.x * 40.0f, eye.y + dir.y * 40.0f, eye.z + dir.z * 40.0f};
  m.b = pl::LoadVec(base, hand + rico::kHandHitPos);
  PdRiposteSend(ctx, base, m);
}

namespace {
// Tells the others how fighter `n`'s barrier (run here) changed, and what it caught.
void PdRiposteTell(PPCContext& ctx, uint8_t* base, int n, const pd::riposte::Wall& w, pd::riposte::Catches& c, float dt60) {
  namespace ri = pd::riposte;
  const std::string name = PdGeminiName(base, n);
  const auto it = ri::g_shown.find(name);
  const bool shown = it != ri::g_shown.end() && it->second.up;
  if (w.up && !shown) PdRiposteSend(ctx, base, PdRiposteAbout(ri::kUp, name, w));
  c.wait60 -= dt60;
  if (c.any && (c.wait60 <= 0.0f || c.broke)) {
    ri::Message m = PdRiposteAbout(ri::kCaught, name, w);
    m.amount = c.damage;
    m.flags = c.perfect ? ri::kFlagPerfect : 0;
    m.a = c.from;
    PdRiposteSend(ctx, base, m);
    c = {};
    c.wait60 = 5.0f;
  }
  if (!w.up && shown) PdRiposteSend(ctx, base, PdRiposteAbout(w.broke ? ri::kBroke : ri::kDown, name, w));
}

// This PC's lances that hit someone, once a frame.
void PdRiposteHits(PPCContext& ctx, uint8_t* base) {
  namespace ri = pd::riposte;
  std::vector<ri::Hit> hits;
  hits.swap(ri::g_hits);
  for (const ri::Hit& h : hits) {
    ri::Message m;
    m.kind = ri::kHit;
    m.owner = PdGeminiName(base, h.attacker);
    m.who = PdGeminiName(base, h.victim);
    m.amount = ri::g_lance;
    const uint32_t owner_chr = PdGeminiChr(base, m.owner), who_chr = PdGeminiChr(base, m.who);
    if (!owner_chr || !who_chr || h.attacker == h.victim || m.amount <= 0.0f) continue;
    if (!SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, owner_chr, who_chr)) continue;  // a teammate
    PdRiposteSend(ctx, base, m);
    ri::g_lance = 0.0f;  // one lance hurts one fighter
  }
}

// Explosions against a barrier on another PC: the first at once, then what adds up in 5 frames.
void PdRiposteBlasts(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace ri = pd::riposte;
  for (auto it = ri::g_blasts.begin(); it != ri::g_blasts.end();) {
    ri::Blast& b = it->second;
    b.wait60 -= dt60;
    if (b.wait60 <= 0.0f && b.damage <= 0.0f) {
      it = ri::g_blasts.erase(it);
      continue;
    }
    if (b.wait60 <= 0.0f) {
      ri::Message m;
      m.kind = ri::kBlast;
      m.owner = PdGeminiName(base, b.attacker);
      m.who = PdGeminiName(base, it->first);
      m.amount = b.damage;
      m.a = b.at;
      PdRiposteSend(ctx, base, m);
      b.damage = 0.0f;
      b.wait60 = 5.0f;
    }
    ++it;
  }
}

// Damage to a fighter this PC runs: the shield takes it first, the kill goes to `by`.
void PdRiposteHurt(PPCContext& ctx, uint8_t* base, const std::string& who, float damage, const std::string& by, uint8_t weapon) {
  const uint32_t chr = PdGeminiChr(base, who);
  if (!chr || damage <= 0.0f) return;
  const float shield = std::max(0.0f, LoadF32(base, chr + pd::gemini::kChrShield));
  const float taken = std::min(shield, damage);
  if (taken > 0.0f) PdDartSetShield(ctx, base, chr, shield - taken);
  PdDartHurt(ctx, base, who, damage - taken, by, weapon);
}

// One message, on every PC (the sender handles its own too).
void PdRiposteHandle(PPCContext& ctx, uint8_t* base, const pd::riposte::Message& m) {
  namespace ri = pd::riposte;
  if (!ri::g_seen.insert({m.from, m.number}).second) return;  // it came twice
  if (m.kind == ri::kBlast) {
    const int n = PdGeminiNumber(base, m.who);
    if (n < 0 || !PdGeminiRuns(base, m.who) || !PdPhantomAlive(base, n)) return;
    const float stops = m.amount * float(ri::g_rules.blast) / 100.0f;
    const bool stopped = stops > 0.0f && PdRiposteStops(base, PdGeminiNumber(base, m.owner), n, m.a, stops);
    PdRiposteHurt(ctx, base, m.who, stopped ? m.amount - stops : m.amount, m.owner, ri::kBlastWeapon);
    return;
  }
  ri::Shown& s = ri::g_shown[m.owner];
  if (m.kind != ri::kHit) {
    s.energy = m.energy;
    s.stored = m.stored;
  }
  if (m.kind == ri::kUp || m.kind == ri::kDown || m.kind == ri::kBroke) {
    s.up = m.kind == ri::kUp;
    s.broke = m.kind == ri::kBroke;
    s.since60 = 0.0f;
    if (s.up) s.ripples.clear();
    if (s.broke && PdGeminiNumber(base, m.owner) == 0) ri::g_hud_broken = 1.0f;
    PdGeminiSoundAt(ctx, base, s.up ? pd::gemini::kSoundMark : s.broke ? pd::gemini::kSoundShock : pd::gemini::kSoundSnap, m.owner);
  } else if (m.kind == ri::kCaught) {
    pd::player::Vec chest;
    if (!PdGeminiChest(base, m.owner, &chest)) return;
    const float away = std::max(1.0f, PdDroneDist(m.a, chest));
    ri::Ripple r;
    r.way = {(m.a.x - chest.x) / away, (m.a.y - chest.y) / away, (m.a.z - chest.z) / away};
    r.size = std::clamp(0.7f + m.amount * 0.12f, 0.7f, 2.0f);
    r.perfect = (m.flags & ri::kFlagPerfect) != 0;
    if (s.ripples.size() >= 8) s.ripples.erase(s.ripples.begin());
    s.ripples.push_back(r);
    PdGeminiSoundAt(ctx, base, r.perfect ? pd::gemini::kSoundBind : pd::gemini::kSoundEcho, m.owner);
    if (r.perfect && PdGeminiNumber(base, m.owner) == 0) ri::g_hud_perfect = 1.0f;
  } else if (m.kind == ri::kLance) {
    ri::g_lances.push_back({m.a, m.b, m.amount, 0.0f, uint32_t(m.number) * 7919u + 1u, m.owner});
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundShock, m.a);
  } else if (m.kind == ri::kHit) {
    const int n = PdGeminiNumber(base, m.who);
    if (!PdGeminiRuns(base, m.who) || !PdPhantomAlive(base, n)) return;
    if (PdRiposteStopsMessage(base, m.owner, m.who, m.amount)) return;  // sent back at another Riposte
    PdRiposteHurt(ctx, base, m.who, m.amount, m.owner, ri::kWeapon);
  }
}

// ---- Simulants with the Riposte, on the host -------------------------------------------------------

// A simulant lowers its barrier: what it stored goes to whoever it last caught, if it can see them.
void PdRiposteBotLance(PPCContext& ctx, uint8_t* base, int n, pd::riposte::Bot& b) {
  namespace ri = pd::riposte;
  const float damage = ri::LanceDamage(ri::Lower(b.wall));
  const std::string me = PdGeminiName(base, n);
  pd::player::Vec from, to;
  if (damage <= 0.0f || !PdGeminiChest(base, me, &from) || !PdGeminiChest(base, b.attacker, &to)) return;
  const bool alive = PdPhantomAlive(base, PdGeminiNumber(base, b.attacker)), front = PdRiposteCovers(base, n, to);
  const bool wall = PdDartWall(ctx, base, from, to, true);
  if (!alive || !front || wall) return;
  const bool hits = std::rand() % 100 < 65;
  if (!hits) {  // wide of them, and on past
    to.x += (to.x - from.x) * 0.5f + 70.0f;
    to.y += (to.y - from.y) * 0.5f + 20.0f;
    to.z += (to.z - from.z) * 0.5f - 70.0f;
  }
  ri::Message m = PdRiposteAbout(ri::kLance, me, b.wall);
  m.amount = damage;
  m.a = from;
  m.b = to;
  PdRiposteSend(ctx, base, m);
  if (!hits) return;
  m.kind = ri::kHit;
  m.who = b.attacker;
  PdRiposteSend(ctx, base, m);
}

void PdRiposteBotsTick(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace ri = pd::riposte;
  if (!pd::chr::RunsSimulants(base)) return;
  for (int n = 0; n < 8; ++n) {
    ri::Bot& b = ri::g_bots[n];
    const bool holds = PdRiposteHolds(base, 8 + n) && PdPhantomAlive(base, 8 + n);
    if (!holds && !b.wall.up && !b.catches.any) {
      b = {};
      continue;
    }
    const uint32_t bot = holds ? pd::chr::AibotOf(base, pd::chr::ChrOfMpNumber(base, 8 + n)) : 0;
    if (bot) PdRiposteClip(base, b.wall, bot + pd::chr::kAibotLoadedAmmo);  // what the game changed
    ri::Pass(b.wall, dt60);
    if (bot) PdRiposteClip(base, b.wall, bot + pd::chr::kAibotLoadedAmmo);  // what the barrier used
    if (!holds) ri::Lower(b.wall);
    // It holds on for its time, but lets go early once it has nearly all it can store.
    if (b.wall.up && ((b.hold60 -= dt60) <= 0.0f || b.wall.stored >= ri::g_rules.store * 0.9f)) PdRiposteBotLance(ctx, base, 8 + n, b);
    PdRiposteTell(ctx, base, 8 + n, b.wall, b.catches, dt60);
  }
}
}  // namespace

// A simulant behind its barrier doesn't shoot (botact_get_shoot_interval60; the simulant whose turn
// it is was noted by PdDartBotClock).
int32_t PdRiposteBotInterval(int32_t recoil) {
  const int n = pd::dart::g_bot_now;
  return n >= 0 && n < 8 && pd::riposte::g_bots[n].wall.up ? 600 : recoil + 12;
}

// Once a frame on every PC (PdTestPlayerTick).
void PdRiposteTick(PPCContext& ctx, uint8_t* base) {
  namespace ri = pd::riposte;
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) ri::Reset();  // a new level
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) {
    ri::g_hud_on = false;
    return;
  }
  const float dt60 = pd::phantom::g_dt60;
  if (GuestU32(base, pl::Player(base, 0) + kPlayerIsDead) != 0) {  // a new life starts with a new barrier
    const bool was_up = ri::g_wall.up;
    ri::g_wall = {};
    ri::g_wall.up = false;
    if (was_up) ri::g_catches = {};
  }
  const uint32_t me = pl::Player(base, 0), clip = me + pd::custom::kPlayerHands + ri::kHandLoadedAmmo;
  const bool in_hand = base[me + pd::custom::kPlayerWeapon] == ri::kWeapon && GuestU32(base, me + kPlayerIsDead) == 0;
  if (in_hand) PdRiposteClip(base, ri::g_wall, clip);  // what the game changed
  else ri::g_wall.seen = -1;                           // the hand's clip is another gun's now
  ri::Pass(ri::g_wall, dt60);
  if (in_hand) PdRiposteClip(base, ri::g_wall, clip);  // what the barrier used
  PdRiposteTell(ctx, base, 0, ri::g_wall, ri::g_catches, dt60);
  PdRiposteHits(ctx, base);
  PdRiposteBlasts(ctx, base, dt60);
  PdRiposteBotsTick(ctx, base, dt60);
  std::vector<ri::Message> inbox;
  inbox.swap(ri::g_inbox);
  for (const ri::Message& m : inbox) PdRiposteHandle(ctx, base, m);

  for (auto it = ri::g_shown.begin(); it != ri::g_shown.end();) {
    ri::Shown& s = it->second;
    s.since60 += dt60;
    const int n = PdGeminiNumber(base, it->first);
    if (s.up && !PdPhantomAlive(base, n)) s.up = false;  // (or they left)
    if (const ri::Wall* w = PdRiposteWallOf(base, n); s.up && w && w->up) {  // this PC knows it exactly,
      s.energy = w->rounds / float(ri::g_rules.clip);
      s.stored = w->stored / ri::g_rules.store;
    } else if (s.up) {  // or follows its drain between two messages
      s.energy = std::max(0.0f, s.energy - ri::g_rules.drain * dt60 / 60.0f / float(ri::g_rules.clip));
    }
    for (ri::Ripple& r : s.ripples) r.age60 += dt60;
    std::erase_if(s.ripples, [](const ri::Ripple& r) { return r.age60 >= ri::kRipple60; });
    it = !s.up && s.since60 > 120.0f ? ri::g_shown.erase(it) : std::next(it);
  }
  for (ri::Lance& l : ri::g_lances) l.age60 += dt60;
  std::erase_if(ri::g_lances, [](const ri::Lance& l) { return l.age60 >= ri::kLance60; });

  // The HUD: with the weapon in hand.
  ri::g_hud_on = PdRiposteHolds(base, 0) && PdPhantomAlive(base, 0);
  ri::g_hud_stored = ri::g_wall.stored / ri::g_rules.store;
  ri::g_hud_broken = std::max(0.0f, ri::g_hud_broken.load() - dt60 / 60.0f);
  ri::g_hud_perfect = std::max(0.0f, ri::g_hud_perfect.load() - dt60 / 45.0f);
}

// ---- The Riposte: drawing ----------------------------------------------------------------------
namespace {
uint32_t RiposteHexTexture(uint8_t* base) {
  namespace pl = pd::player;
  static uint32_t config = 0;
  if (!config) config = rex::system::kernel_state()->memory()->SystemHeapAlloc(12);
  const uint32_t glow = pl::LoadU32(base, 0x82649990);
  if (!config || !glow) return 0;
  std::memcpy(base + config, base + glow, 12);
  if (pd::fileoverride::Get().texture_slots.count(pd::riposte::kTexHex)) pl::StoreU32(base, config, pd::riposte::kTexHex);
  return config;
}

// A barrier is a piece of a ball round its owner: `middle` its centre, `ahead`, `side`, `up` its
// directions, and how far it reaches (radians) to each side and up and down.
struct RiposteShell {
  rico::Vec middle, ahead, side, up;
  float radius = 62.0f, tall = 1.25f;  // tall: stretched upwards, to cover a body
  float wide = 1.0f, high = 0.9f;
  rico::Vec At(float yaw, float pitch, float grow = 1.0f) const {  // yaw to `side`, pitch to `up`
    const float r = radius * grow;
    return middle + ahead * (std::cos(yaw) * std::cos(pitch) * r) + side * (std::sin(yaw) * std::cos(pitch) * r) +
           up * (std::sin(pitch) * r * tall);
  }
};

// Draws one barrier. `alpha`: how solid; `grow`: 1, more as it bursts apart.
uint32_t RiposteDrawShell(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& tex, uint32_t hex, rico::Vec camera,
                          const RiposteShell& shell, const pd::riposte::Shown& s, float alpha, float grow, bool own) {
  namespace ri = pd::riposte;
  constexpr int kAcross = 10, kDown = 8;
  const uint32_t rgb = ri::ColourFor(s.stored);
  // The hexagons, fainter in the middle than at the rim (so its owner can aim through it).
  std::vector<ShredQuad> bands[3];
  for (int i = 0; i < kAcross; ++i) {
    for (int j = 0; j < kDown; ++j) {
      ShredQuad q;
      for (int k = 0; k < 4; ++k) {
        const float u = float(i + (k & 1)) / kAcross, v = float(j + (k >> 1)) / kDown;
        q.corner[k] = shell.At((u * 2.0f - 1.0f) * shell.wide, (v * 2.0f - 1.0f) * shell.high, grow);
        q.s[k] = float(i % 2 + (k & 1)) * 0.5f;  // the texture repeats every two squares
        q.t[k] = own ? float(j % 4 + (k >> 1)) * 0.25f : float(j % 2 + (k >> 1)) * 0.5f;  // (its squares are lower)
      }
      const float out = std::max(std::abs((i + 0.5f) / kAcross * 2.0f - 1.0f), std::abs((j + 0.5f) / kDown * 2.0f - 1.0f));
      bands[out > 0.8f ? 2 : out > 0.5f ? 1 : 0].push_back(q);
    }
  }
  const float solid[3] = {own ? 0.10f : 0.34f, own ? 0.20f : 0.44f, own ? 0.42f : 0.62f};
  for (int b = 0; b < 3; ++b) gdl = DartDraw(ctx, base, gdl, hex, DartColour(rgb, alpha * solid[b]), bands[b]);
  // The rim: a line of light round it, flickering when few rounds are left.
  std::vector<rico::Vec> rim;
  for (int side = 0; side < 4; ++side) {
    for (int k = 0; k < 10; ++k) {
      const float t = float(k) / 10.0f * 2.0f - 1.0f;
      const float u = side == 0 ? t : side == 1 ? 1.0f : side == 2 ? -t : -1.0f, v = side == 0 ? -1.0f : side == 1 ? t : side == 2 ? 1.0f : -t;
      rim.push_back(shell.At(u * shell.wide, v * shell.high, grow));
    }
  }
  rim.push_back(rim.front());
  const float weak = s.energy < 0.3f ? 0.55f + 0.45f * std::sin(pd::dart::g_clock60 * 0.9f) : 1.0f;
  gdl = DartBeams(ctx, base, gdl, tex.beam, camera, {rim}, rgb, own ? 0.55f : 0.9f, alpha * weak * 0.9f);
  // Where it was hit: a ring that spreads over it, round a flash.
  for (const ri::Ripple& r : s.ripples) {
    const float x = r.way.x * shell.side.x + r.way.y * shell.side.y + r.way.z * shell.side.z;
    const float y = r.way.x * shell.up.x + r.way.y * shell.up.y + r.way.z * shell.up.z;
    const float z = r.way.x * shell.ahead.x + r.way.y * shell.ahead.y + r.way.z * shell.ahead.z;
    const float yaw = std::clamp(std::atan2(x, z), -shell.wide, shell.wide), pitch = std::clamp(std::asin(std::clamp(y, -1.0f, 1.0f)), -shell.high, shell.high);
    const rico::Vec at = shell.At(yaw, pitch, grow * 1.01f);
    const rico::Vec du = pd::shredder::Unit(shell.At(yaw + 0.05f, pitch) - shell.At(yaw - 0.05f, pitch));
    const rico::Vec dv = pd::shredder::Unit(shell.At(yaw, pitch + 0.05f) - shell.At(yaw, pitch - 0.05f));
    const float t = std::clamp(r.age60 / ri::kRipple60, 0.0f, 1.0f), fade = (1.0f - t) * (1.0f - t) * alpha;
    const float size = (own ? 9.0f : 12.0f) * r.size * (0.6f + 1.8f * t);
    ShredQuad ring;
    for (int k = 0; k < 4; ++k) {
      ring.corner[k] = at + du * (k & 1 ? size : -size) + dv * (k >> 1 ? size : -size);
      ring.s[k] = float(k & 1);
      ring.t[k] = float(k >> 1);
    }
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(r.perfect ? 0xFFFFFF : rgb, fade), {ring});
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, fade), {DartBillboard(at, camera, size * (r.perfect ? 1.1f : 0.6f) * (1.0f - t))});
  }
  return gdl;
}

// Where a point of the held Riposte's mesh is in the world (DartNoteGun noted the gun).
rico::Vec RiposteGunPoint(pd::player::Vec p) {
  const DartGun& g = dart_gun;
  const pd::player::Vec o = pd::riposte::kBodyOrigin;
  return g.body[3] + (g.body[0] * (p.x - o.x) + g.body[1] * (p.y - o.y) + g.body[2] * (p.z - o.z)) * 10.0f;
}

// The gun throws the barrier: from each of its four blades a line of light, bowed a little outwards
// and never quite still, to the barrier's corner on that side.
uint32_t RiposteDrawLines(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t texture, rico::Vec camera, const RiposteShell& shell,
                          const rico::Vec (&blades)[4], uint32_t rgb, float alpha, float grow, bool own) {
  const rico::Vec middle = (blades[0] + blades[1] + blades[2] + blades[3]) * 0.25f;
  const uint32_t shape = uint32_t(pd::dart::g_clock60 / 4.0f);  // a new shape every 4 60ths
  std::vector<std::vector<rico::Vec>> lines;
  for (int k = 0; k < 4; ++k) {
    const rico::Vec out = blades[k] - middle;
    const float u = rico::Dot(out, shell.side) > 0.0f ? 1.0f : -1.0f, v = rico::Dot(out, shell.up) > 0.0f ? 1.0f : -1.0f;
    const rico::Vec from = blades[k], to = shell.At(u * shell.wide, v * shell.high, grow);
    const rico::Vec bow = (shell.side * u + shell.up * v) * (rico::Length(to - from) * 0.10f);
    std::vector<rico::Vec> line;
    constexpr int kPoints = 14;
    for (int i = 0; i <= kPoints; ++i) {
      const float t = float(i) / kPoints, free = std::sin(t * 3.1415927f);  // 0 at both ends
      const auto shake = [&](uint32_t which) { return (pd::dart::Noise(shape * 4u + uint32_t(k), uint32_t(i), which) - 0.5f) * (own ? 1.6f : 3.0f) * free; };
      line.push_back(from + (to - from) * t + bow * free + shell.side * shake(1u) + shell.up * shake(2u));
    }
    lines.push_back(std::move(line));
  }
  return DartBeams(ctx, base, gdl, texture, camera, lines, rgb, own ? 0.28f : 0.55f, alpha * (own ? 0.65f : 0.85f));
}
}  // namespace

// In the player's render (PdRenderBeams): barriers and lances.
uint32_t PdRiposteRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace ri = pd::riposte;
  namespace pl = pd::player;
  if (ri::g_shown.empty() && ri::g_lances.empty()) return gdl;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  const DartTextures tex = DartTexturesFor(base);
  const uint32_t hex = RiposteHexTexture(base);
  if (!player || !tex.beam || !hex) return gdl;
  const bool held = player == pl::Player(base, 0) && base[player + rico::kPlayerWeapon] == ri::kWeapon;
  if (held) DartNoteGun(base, player);
  ShredWantTextures(ctx, base, {tex.beam, tex.ring, tex.spark});
  ShredWantTextures(ctx, base, {hex, hex, hex});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  for (const auto& [name, s] : ri::g_shown) {
    // It opens in a few frames; lowered, it fades; broken, it bursts apart.
    const float t = s.since60 / (s.up ? ri::kFade60 : s.broke ? ri::kShatter60 : ri::kFade60);
    if (!s.up && t >= 1.0f) continue;
    const int n = PdGeminiNumber(base, name);
    pl::Vec at;
    int16_t room = 0;
    float theta = 0.0f;
    if (n < 0 || !PdRipostePlaceOf(base, n, &at, &room, &theta)) continue;
    RiposteShell shell;
    const bool own = n == 0;
    float alpha = (own ? ri::g_look.own : ri::g_look.barrier) * (s.up ? std::min(1.0f, t) : 1.0f - t);
    if (own) {  // in the player's own view it frames the picture, whichever way they look
      shell.middle = camera;
      shell.ahead = RicoLoadVec(base, player + pl::kCamLook);
      shell.up = RicoLoadVec(base, player + pl::kCamUp);
      shell.radius = 70.0f;
      shell.tall = 1.0f;
      shell.wide = 0.62f;
      shell.high = 0.42f;
    } else {
      const float a = theta * 3.14159265f / 180.0f;
      pl::Vec chest;
      if (!PdGeminiChest(base, name, &chest)) continue;
      shell.middle = {chest.x, chest.y - 24.0f, chest.z};  // from over the head to the feet
      shell.tall = 1.55f;
      shell.ahead = {-std::sin(a), 0.0f, std::cos(a)};
      shell.up = {0.0f, 1.0f, 0.0f};
      shell.wide = std::min(float(ri::g_rules.arc), 80.0f) * 3.14159265f / 180.0f;
    }
    shell.side = pd::shredder::Cross(shell.ahead, shell.up);
    const float grow = s.up ? 0.8f + 0.2f * std::min(1.0f, t) : s.broke ? 1.0f + 0.7f * t : 1.0f;
    gdl = RiposteDrawShell(ctx, base, gdl, tex, hex, camera, shell, s, alpha, grow, own);
    // The lines to its corners: from the gun in this player's hands, or the one others are seen to hold.
    rico::Vec blades[4];
    bool known = false;
    if (own) {
      known = held && dart_gun.known;
      for (int k = 0; k < 4; ++k) blades[k] = RiposteGunPoint(ri::kBladeTips[k]);
    } else if (const auto it = ri::g_seen_blades.find(PdGeminiChr(base, name)); it != ri::g_seen_blades.end()) {
      known = GuestU32(base, pl::kLevelFrames) - it->second.frame <= 1;
      for (int k = 0; k < 4; ++k) blades[k] = {it->second.at[k].x, it->second.at[k].y, it->second.at[k].z};
    }
    if (known && !s.broke) gdl = RiposteDrawLines(ctx, base, gdl, tex.beam, camera, shell, blades, ri::ColourFor(s.stored), alpha, grow, own);
  }
  for (const ri::Lance& l : ri::g_lances) {
    const float t = l.age60 / ri::kLance60, alpha = std::clamp(1.0f - t * t, 0.0f, 1.0f);
    const float strong = std::clamp(l.amount / std::max(0.5f, ri::LanceDamage(ri::g_rules.store)), 0.15f, 1.0f);
    const uint32_t rgb = ri::ColourFor(strong);
    rico::Vec from{l.from.x, l.from.y, l.from.z};
    const rico::Vec to{l.to.x, l.to.y, l.to.z};
    // It stays on its gun: the player's own, or the one another is seen to hold.
    if (rico::Vec muzzle; PdGeminiNumber(base, l.owner) == 0 ? DartMuzzle(base, l.owner, &muzzle) : DartSeenMuzzle(base, l.owner, &muzzle)) from = muzzle;
    const float length = rico::Length(to - from);
    if (!(length > 1.0f)) continue;
    // One thick beam, two that wind round it, rings along the way, a burst at the end.
    const auto line = [&](float along) { return from + (to - from) * along; };
    const int points = std::clamp(int(length / 60.0f), 8, 60);
    std::vector<rico::Vec> core;
    for (int i = 0; i <= points; ++i) core.push_back(line(std::pow(float(i) / float(points), 1.6f)));
    gdl = DartBeams(ctx, base, gdl, tex.beam, camera, {core}, rgb, (1.6f + 3.4f * strong) * (1.0f - 0.6f * t), alpha);
    std::vector<std::vector<rico::Vec>> winding;
    for (int k = 0; k < 2; ++k) winding.push_back(DartLightning(line, points, k, 2, 7.0f + 9.0f * strong + 8.0f * t, 3.0f, l.seed, &camera));
    gdl = DartBeams(ctx, base, gdl, tex.beam, camera, winding, rgb, 0.7f, alpha * 0.8f);
    rico::Vec u, v;
    const rico::Vec way = pd::shredder::Unit(to - from);
    pd::shredder::Across(way, &u, &v);
    for (int k = 1; k <= 3; ++k) {
      const float far_off = 90.0f * float(k);
      if (far_off > length) break;
      const float size = (6.0f + 12.0f * strong) * (0.6f + 1.6f * t) / float(k);
      const rico::Vec at = from + way * far_off;
      ShredQuad q;
      for (int c = 0; c < 4; ++c) {
        q.corner[c] = at + u * (c & 1 ? size : -size) + v * (c >> 1 ? size : -size);
        q.s[c] = float(c & 1);
        q.t[c] = float(c >> 1);
      }
      gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(rgb, alpha * 0.7f), {q});
    }
    const float size = (22.0f + 46.0f * strong) * (0.7f + 0.6f * t);
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(rgb, alpha), {DartBillboard(to, camera, size, float(l.seed % 63u) * 0.1f)});
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, alpha), {DartBillboard(to, camera, size * 0.5f, 0.5f)});
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(rgb, alpha * 0.8f), {DartBillboard(to, camera, size * (0.6f + 1.2f * t))});
  }
  return gdl;
}

// ---- The PSG (pd_psg.h) -----------------------------------------------------------------------
REXCVAR_DEFINE_DOUBLE(pd_psg_touch, 2.0, "PerfectDark", "PSG: the orb's damage to an enemy it touches, once out and once back (8 = full health)");
REXCVAR_DEFINE_INT32(pd_psg_speed, 900, "PerfectDark", "PSG: how fast the orb flies, units a second");
REXCVAR_DEFINE_INT32(pd_psg_back_speed, 1400, "PerfectDark", "PSG: how fast the orb comes back, units a second");
REXCVAR_DEFINE_INT32(pd_psg_range, 3000, "PerfectDark", "PSG: the farthest the orb flies, units");
REXCVAR_DEFINE_INT32(pd_psg_idle, 20, "PerfectDark", "PSG: an orb left alone for this long comes back by itself, seconds");
REXCVAR_DEFINE_DOUBLE(pd_psg_pull_time, 1.2, "PerfectDark", "PSG: how long a collapse drags before it bursts, seconds");
REXCVAR_DEFINE_INT32(pd_psg_pull_radius, 500, "PerfectDark", "PSG: how far a collapse drags from, units");
REXCVAR_DEFINE_INT32(pd_psg_pull_speed, 700, "PerfectDark", "PSG: how fast a collapse drags at its centre, units a second");
REXCVAR_DEFINE_INT32(pd_psg_pull_edge, 150, "PerfectDark", "PSG: how fast a collapse drags at its edge, units a second");
REXCVAR_DEFINE_DOUBLE(pd_psg_burst, 8.0, "PerfectDark", "PSG: the burst's damage to everyone in its radius (8 or more kills, shield or not)");
REXCVAR_DEFINE_BOOL(pd_psg_glass, true, "PerfectDark", "PSG: glass stops the pull and the burst");
REXCVAR_DEFINE_INT32(pd_psg_burst_radius, 250, "PerfectDark", "PSG: how far the burst reaches, units");
REXCVAR_DEFINE_INT32(pd_psg_clip, 3, "PerfectDark", "PSG: its clip, cells");
REXCVAR_DEFINE_INT32(pd_psg_max_ammo, 9, "PerfectDark", "PSG: the most cells a player carries, the clip's included");
REXCVAR_DEFINE_INT32(pd_psg_pickup_cells, 6, "PerfectDark", "PSG: cells in a pickup");
REXCVAR_DEFINE_STRING(pd_psg_colour, "#8A5CFF", "PerfectDark", "PSG: the colour of the light round its orbs (a name or #RRGGBB)");

namespace {
bool psg_hosting = false;
pd::psg::Rules psg_sent;
uint32_t psg_poll_frames = 0;

pd::psg::Rules PdPsgOwnRules() {
  pd::psg::Rules r;
  r.touch = float(std::clamp(REXCVAR_GET(pd_psg_touch), 0.0, 500.0));
  r.speed = std::clamp(REXCVAR_GET(pd_psg_speed), 50, 10000);
  r.back_speed = std::clamp(REXCVAR_GET(pd_psg_back_speed), 50, 10000);
  r.range = std::clamp(REXCVAR_GET(pd_psg_range), 100, 20000);
  r.idle = std::clamp(REXCVAR_GET(pd_psg_idle), 1, 600);
  r.pull_time = float(std::clamp(REXCVAR_GET(pd_psg_pull_time), 0.0, 20.0));
  r.pull_radius = std::clamp(REXCVAR_GET(pd_psg_pull_radius), 1, 5000);
  r.pull_speed = std::clamp(REXCVAR_GET(pd_psg_pull_speed), 0, 3000);
  r.pull_edge = std::clamp(REXCVAR_GET(pd_psg_pull_edge), 0, 3000);
  r.burst = float(std::clamp(REXCVAR_GET(pd_psg_burst), 0.0, 500.0));
  r.glass = REXCVAR_GET(pd_psg_glass);
  r.burst_radius = std::clamp(REXCVAR_GET(pd_psg_burst_radius), 1, 5000);
  r.clip = std::clamp(REXCVAR_GET(pd_psg_clip), 1, 100);
  r.carry_most = std::max(r.clip, std::clamp(REXCVAR_GET(pd_psg_max_ammo), 1, 1000));
  r.pickup_cells = std::clamp(REXCVAR_GET(pd_psg_pickup_cells), 1, 1000);
  return r;
}
void PdPsgLogRules(const char* who, const pd::psg::Rules& r) {
  REXLOG_INFO("[psg] {}: touch {:.2f}, speed {}, back {}, range {}, idle {} s; pull {:.2f} s, radius {}, speed {}-{}; burst {:.2f}, "
              "radius {}; clip {}, carries {}, pickup {}", who, r.touch, r.speed, r.back_speed, r.range, r.idle, r.pull_time,
              r.pull_radius, r.pull_speed, r.pull_edge, r.burst, r.burst_radius, r.clip, r.carry_most, r.pickup_cells);
}

// The host sends its rules, a joined PC uses them (as PdGeminiRulesFrame).
void PdPsgRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace ps = pd::psg;
  const ps::Rules own = PdPsgOwnRules();
  if (netplay::IsHostingSession()) {
    if (!psg_hosting || own != psg_sent) {
      const std::vector<uint8_t> blob = ps::EncodeBlob(own);
      netplay::SetHostBlob(ps::kBlobKey, blob.data(), blob.size());
      PdPsgLogRules("hosting: rules sent to the joined PCs", own);
      psg_hosting = true;
      psg_sent = own;
    }
    ps::g_rules = own;
    return;
  }
  psg_hosting = false;
  if (!netplay::IsJoinedSession()) {
    ps::g_rules = own;
    return;
  }
  if (++psg_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  ps::Rules host;
  const bool heard = netplay::LatestHostBlob(ps::kBlobKey, &blob) && ps::DecodeBlob(blob.data, &host);
  if (host != ps::g_rules) PdPsgLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  ps::g_rules = host;
}
}  // namespace

// Each frame (game thread, PdNoteGameFrame): the rules.
void PdPsgFrame(uint8_t* base) {
  const uint32_t colour = pd::custom::ParseTint(REXCVAR_GET(pd_psg_colour));
  pd::psg::g_look.colour = colour == pd::custom::kNoTint ? 0xFFFFFF : colour;
  PdPsgRulesFrame();
  if (pd::custom::g_installed) pd::psg::ApplyCapacity(base);
}

// The player's input step just before it hands the trigger to the gun (0x820F4190, after the
// Riposte's): the gun hears nothing of it, except a click that makes it reload. Only this PC's player.
uint32_t PdPsgTrigger(uint8_t* base, uint32_t trigger) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, kGVarsCurrentPlayer);
  if (!player || player != pl::Player(base, 0) || GuestU32(base, kGVarsMpRunning) == 0) return trigger;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  const bool holds = base[player + pd::custom::kPlayerWeapon] == ps::kWeapon && GuestU32(base, player + kPlayerIsDead) == 0;
  const auto mine = ps::g_orbs.find(PdGeminiName(base, 0));
  const ps::Orb* orb = mine == ps::g_orbs.end() ? nullptr : &mine->second;
  if (!holds || pd::dart::HoldsFire()) {  // dead, stunned or another weapon: as if it was let go
    if (ps::g_trigger.sending) ps::g_trigger.order = ps::kStopIt;
    ps::g_trigger.sending = false;
    ps::g_trigger.was = true;  // a trigger still held when the gun comes back doesn't count
    return trigger;
  }
  const bool collapse = (base[hand + ps::kHandFunction] & 1) != 0;
  const int cells = int32_t(pl::LoadU32(base, hand + ps::kHandLoadedAmmo));
  const bool idle = pl::LoadU32(base, hand + ps::kHandState) == 0;
  return ps::Press(ps::g_trigger, trigger != 0, collapse, orb, cells, idle) ? 1 : 0;
}

// The Detonate press (E+R / pad A+B; PdHookSwapPress, on every PC): for a PSG holder it collapses
// the orb without changing the function. True: no remote mine goes off.
bool PdPsgPress(const uint8_t* base, uint32_t player) {
  namespace pl = pd::player;
  if (player > 7) return false;
  const uint32_t p = pl::Player(base, int(player));
  if (!p || base[p + pd::custom::kPlayerWeapon] != pd::psg::kWeapon) return false;
  if (player == 0 && pd::psg::g_orbs.count(PdGeminiName(base, 0))) pd::psg::g_trigger.order = pd::psg::kCollapseIt;
  return true;
}

namespace {
void PdPsgSend(PPCContext& ctx, uint8_t* base, pd::psg::Message m) {
  namespace ps = pd::psg;
  m.from = PdGeminiName(base, 0);
  m.number = ps::g_next_message++;
  const std::vector<uint8_t> data = ps::Encode(m);
  pd::netmsg::Send(ctx, base, ps::kChannel, data.data(), data.size());
  ps::g_inbox.push_back(m);
}
void PdPsgSendState(PPCContext& ctx, uint8_t* base, const std::string& owner, pd::psg::State state, const pd::player::Vec& at) {
  pd::psg::Message m;
  m.kind = pd::psg::kState;
  m.state = state;
  m.owner = owner;
  m.a = at;
  PdPsgSend(ctx, base, m);
}

// A fighter's body, from the feet to the head (as FirstChr sees it). False: not here, or down.
bool PsgBody(const uint8_t* base, int n, rico::Vec* feet, rico::Vec* head) {
  namespace pl = pd::player;
  if (!PdPhantomAlive(base, n)) return false;
  if (n >= 8) {
    pl::Vec f, h;
    pd::chr::BotBody(base, pd::chr::ChrOfMpNumber(base, n), &f, &h);
    *feet = {f.x, f.y, f.z};
    *head = {h.x, h.y, h.z};
    return true;
  }
  const uint32_t player = pl::Player(base, n);
  const rico::Vec eye = RicoLoadVec(base, pl::PropOf(base, player) + pl::kPropPos);
  float eye_height = pl::LoadF32(base, player + pl::kEyeHeight);
  if (!(eye_height > 20.0f && eye_height < 400.0f)) eye_height = 160.0f;
  *feet = {eye.x, eye.y - eye_height, eye.z};
  *head = {eye.x, eye.y + rico::kPlayerAboveEyes, eye.z};
  return true;
}
// How far a fighter's body is from the line between two points (or from one point: a == b).
float PsgAway(const uint8_t* base, int n, pd::player::Vec a, pd::player::Vec b) {
  rico::Vec feet, head;
  if (!PsgBody(base, n, &feet, &head)) return 1.0e6f;
  float along = 0.0f;
  return std::sqrt(rico::SegmentDistance2({a.x, a.y, a.z}, {b.x, b.y, b.z}, feet, head, &along));
}

// `owner`'s orb leaves from `eye` along `dir`, as far as the first wall, door or object that way.
void PdPsgLaunch(PPCContext& ctx, uint8_t* base, const std::string& owner, rico::Vec eye, rico::Vec dir) {
  namespace ps = pd::psg;
  pd::shredder::Bolt line;
  line.dir = dir;
  ShredNextSurface(ctx, base, line, eye, -1);
  const float reach = std::clamp(line.to_go - ps::kRadius, 0.0f, float(ps::g_rules.range));
  const rico::Vec a = eye + dir * std::min(reach, ps::kFirstStep), b = eye + dir * reach;
  ps::Message m;
  m.kind = ps::kSent;
  m.owner = owner;
  m.a = {a.x, a.y, a.z};
  m.b = {b.x, b.y, b.z};
  PdPsgSend(ctx, base, m);
}

// Where this PC's player aims: exactly at the sight (the game's own aim,
// bgun_calculate_player_shot_spread, without the spread; it gives the direction as the camera sees it).
rico::Vec PdPlayerAim(PPCContext& ctx, uint8_t* base, uint32_t me) {
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  call.r3.u64 = scratch;
  call.r4.u64 = scratch + 16;
  call.r5.u64 = 0;  // the right hand
  call.r6.u64 = 0;  // no spread
  sub_8217BF88(call, base);
  return pd::shredder::Unit(DartFromView(base, me, RicoLoadVec(base, scratch + 16)));
}

// This PC's player sends an orb: from the eyes, exactly where the sight is.
void PdPsgSendOrb(PPCContext& ctx, uint8_t* base) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  const uint32_t me = pl::Player(base, 0), clip = me + pd::custom::kPlayerHands + ps::kHandLoadedAmmo;
  const int cells = int32_t(pl::LoadU32(base, clip));
  if (cells <= 0) return;
  const rico::Vec dir = PdPlayerAim(ctx, base, me);
  pl::StoreU32(base, clip, uint32_t(cells - 1));
  PdPsgLaunch(ctx, base, PdGeminiName(base, 0), RicoLoadVec(base, me + rico::kPlayerCamera), dir);
}

// An orb came back to this PC's player: its cell goes into the clip, or to the spare ones.
void PdPsgGiveCell(uint8_t* base) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  const uint32_t me = pl::Player(base, 0), hand = me + pd::custom::kPlayerHands;
  const uint32_t clip = hand + ps::kHandLoadedAmmo, spare = me + ps::kPlayerAmmoHeld + ps::kAmmoType * 4;
  const int in_clip = int32_t(pl::LoadU32(base, clip)), in_spare = int32_t(pl::LoadU32(base, spare));
  const bool held = base[me + pd::custom::kPlayerWeapon] == ps::kWeapon;
  const bool ready = held && pl::LoadU32(base, hand + ps::kHandState) == 0;
  // With another gun in hand the game keeps the clip's cells with the spare ones.
  const int most = held ? ps::SpareMost() : ps::g_rules.carry_most;
  if (ready && in_clip < ps::g_rules.clip) pl::StoreU32(base, clip, uint32_t(in_clip + 1));
  else if (in_spare < most) pl::StoreU32(base, spare, uint32_t(in_spare + 1));
}

// The same for a simulant.
void PdPsgGiveBotCell(uint8_t* base, int n) {
  const uint32_t bot = pd::chr::AibotOf(base, pd::chr::ChrOfMpNumber(base, n));
  if (!bot || !pd::phantom::Holds(base, n, pd::psg::kWeapon)) return;
  const uint32_t clip = bot + pd::chr::kAibotLoadedAmmo;
  const int cells = int32_t(pd::player::LoadU32(base, clip));
  if (cells < pd::psg::g_rules.clip) pd::player::StoreU32(base, clip, uint32_t(cells + 1));
}

// The orb of fighter `n`, whom this PC runs, once a frame: what its owner wants (`order`), walls,
// touches, coming home.
void PdPsgOwnOrb(PPCContext& ctx, uint8_t* base, int n, pd::psg::Order order, float dt60) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  const std::string me = PdGeminiName(base, n);
  const auto it = ps::g_orbs.find(me);
  if (it == ps::g_orbs.end()) {
    if (order == ps::kSendIt && n == 0) PdPsgSendOrb(ctx, base);
    return;
  }
  ps::Orb& o = it->second;
  if (o.state == ps::kCollapse) return;  // nothing stops it now
  if (!PdPhantomAlive(base, n)) {
    ps::Message m;
    m.kind = ps::kGone;
    m.owner = me;
    m.a = o.at;
    return PdPsgSend(ctx, base, m);
  }
  // A door that closed in front of it (the walls were looked for as it was sent).
  bool blocked = o.state == ps::kOut && o.left <= 0.0f;
  if (o.state == ps::kOut && PdDartWall(ctx, base, o.was, o.at, true)) {
    o.at = o.was;
    blocked = true;
  }
  // Whom it touches: each enemy once on the way out, once on the way back.
  if (o.state == ps::kOut || o.state == ps::kBack) {
    for (int other = 0; other < 16; ++other) {
      if (other == n || PsgAway(base, other, o.was, o.at) > ps::kRadius + rico::kPlayerRadius) continue;
      const std::string who = PdGeminiName(base, other);
      if (o.touched.count(who)) continue;
      if (!SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, me), PdGeminiChr(base, who))) continue;
      o.touched.insert(who);
      ps::Message m;
      m.kind = ps::kTouched;
      m.owner = me;
      m.who = who;
      m.a = o.at;
      PdPsgSend(ctx, base, m);
    }
  }
  pl::Vec home;
  const bool here = PdGeminiChest(base, me, &home);
  if (o.state == ps::kBack && here && PdDroneDist(o.at, home) <= ps::kHome) {
    if (n == 0) PdPsgGiveCell(base);
    else PdPsgGiveBotCell(base, n);
    ps::Message m;
    m.kind = ps::kGone;
    m.owner = me;
    m.a = o.at;
    return PdPsgSend(ctx, base, m);
  }
  if (order == ps::kCollapseIt) return PdPsgSendState(ctx, base, me, ps::kCollapse, o.at);
  if (order == ps::kCallIt && o.state != ps::kBack) return PdPsgSendState(ctx, base, me, ps::kBack, o.at);
  if (o.state == ps::kOut && (blocked || order == ps::kStopIt)) return PdPsgSendState(ctx, base, me, ps::kStopped, o.at);
  if (o.state == ps::kStopped && (o.quiet60 += dt60) >= float(ps::g_rules.idle) * 60.0f) {
    PdPsgSendState(ctx, base, me, ps::kBack, o.at);
  }
}

// What a simulant wants of its orb: it stops it beside its target. There it makes a black hole, if
// that is what it meant to do and it stands clear itself; else it calls the orb back.
pd::psg::Order PdPsgBotOrder(PPCContext& ctx, uint8_t* base, int n) {
  namespace ps = pd::psg;
  const auto it = ps::g_orbs.find(PdGeminiName(base, n));
  if (it == ps::g_orbs.end()) return ps::kNothing;
  const ps::Orb& o = it->second;
  const ps::Bot& b = ps::g_bots[n - 8];
  const float to_target = b.target >= 0 ? PsgAway(base, b.target, o.at, o.at) : 1.0e6f;
  if (o.state == ps::kOut) return b.collapses && to_target < 90.0f ? ps::kStopIt : ps::kNothing;
  if (o.state != ps::kStopped) return ps::kNothing;
  const bool clear = PsgAway(base, n, o.at, o.at) > float(ps::g_rules.pull_radius) * 0.85f;
  if (b.collapses && clear && to_target < float(ps::g_rules.burst_radius)) return ps::kCollapseIt;
  return o.state60 > 40.0f ? ps::kCallIt : ps::kNothing;
}

// A black hole drags this PC's own player: the game's knockback speed takes them towards it (about
// 2.1 units per 60th of a second for each unit of it), so walls and floors work as ever.
void PdPsgPull(PPCContext& ctx, uint8_t* base, const pd::psg::Orb& o) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  const uint32_t me = pl::Player(base, 0);
  pl::Vec chest;
  if (!PdPhantomAlive(base, 0) || !PdGeminiChest(base, PdGeminiName(base, 0), &chest)) return;
  const float away = PsgAway(base, 0, o.at, o.at);
  const float dx = o.at.x - chest.x, dz = o.at.z - chest.z, across = std::hypot(dx, dz);
  const float speed = std::min(ps::PullSpeed(away), across * 0.5f);
  const bool wall = speed > 0.0f && PdDartWall(ctx, base, chest, o.at, ps::g_rules.glass);
  if (speed <= 0.0f || across < 1.0f || wall) return;
  constexpr float kPush = 1.0f / 2.1f;
  pl::StoreVec(base, me + pl::kShotSpeed, {dx / across * speed * kPush, 0.0f, dz / across * speed * kPush});
}

void PdPsgHurt(PPCContext& ctx, uint8_t* base, const std::string& who, float damage, const std::string& by) {
  PdRiposteHurt(ctx, base, who, damage, by, pd::psg::kWeapon);
}

// The collapse ends in a burst: every PC works it out for the fighters it runs.
void PdPsgBurst(PPCContext& ctx, uint8_t* base, const std::string& owner, pd::player::Vec at) {
  namespace ps = pd::psg;
  for (int n = 0; n < 16; ++n) {
    const std::string who = PdGeminiName(base, n);
    if (!PdGeminiRuns(base, who) || !PdPhantomAlive(base, n)) continue;
    const float away = PsgAway(base, n, at, at);
    float damage = ps::BurstDamage(away);
    pd::player::Vec chest;
    if (damage <= 0.0f || !PdGeminiChest(base, who, &chest)) continue;
    const bool wall = PdDartWall(ctx, base, chest, at, ps::g_rules.glass);
    // Teammates are spared; its owner isn't.
    const bool enemy = who == owner || SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, owner), PdGeminiChr(base, who));
    if (wall || !enemy) continue;
    // A Warden's barrier stops a part of it, as of any blast from the front.
    const float stops = damage * float(pd::riposte::g_rules.blast) / 100.0f;
    if (stops > 0.0f && PdRiposteStops(base, PdGeminiNumber(base, owner), n, at, stops)) damage -= stops;
    // From full health up it kills, whatever shield they have (a barrier's part is off already).
    if (damage >= ps::kKills) PdDartHurt(ctx, base, who, 1000.0f, owner, ps::kWeapon);
    else PdPsgHurt(ctx, base, who, damage, owner);
  }
}

// One message, on every PC (the sender handles its own too).
void PdPsgHandle(PPCContext& ctx, uint8_t* base, const pd::psg::Message& m) {
  namespace ps = pd::psg;
  if (!ps::g_seen.insert({m.from, m.number}).second) return;  // it came twice
  if (m.kind == ps::kSent) {
    ps::Orb o;
    ps::Enter(o, ps::kOut, m.a);
    const pd::player::Vec way{m.b.x - m.a.x, m.b.y - m.a.y, m.b.z - m.a.z};
    o.left = ps::Length(way);
    if (o.left > 0.01f) o.dir = {way.x / o.left, way.y / o.left, way.z / o.left};
    o.seed = uint32_t(m.number) * 7919u + 1u;
    ps::g_orbs[m.owner] = o;
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundMark, m.a);
  } else if (m.kind == ps::kState) {
    const auto it = ps::g_orbs.find(m.owner);
    if (it == ps::g_orbs.end()) return;
    ps::Enter(it->second, ps::State(m.state), m.a);
    PdPlaySoundAt(ctx, base, m.state == ps::kCollapse ? pd::gemini::kSoundShock : pd::gemini::kSoundSnap, m.a);
  } else if (m.kind == ps::kGone) {
    ps::g_orbs.erase(m.owner);
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundBind, m.a);
  } else if (m.kind == ps::kTouched) {
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundEcho, m.a);
    if (!PdGeminiRuns(base, m.who) || !PdPhantomAlive(base, PdGeminiNumber(base, m.who))) return;
    if (PdRiposteStopsMessage(base, m.owner, m.who, ps::g_rules.touch)) return;
    PdPsgHurt(ctx, base, m.who, ps::g_rules.touch, m.owner);
  }
}
}  // namespace

void PdPsgOnPacket(const pd::netmsg::Packet& p) {
  pd::psg::Message m;
  if (pd::psg::Decode(p.data, &m)) pd::psg::g_inbox.push_back(m);
}

// A simulant near a black hole walks into it (PdSimsMove, on the host): its own speed for this
// step is replaced by the pull. True: it is being dragged.
bool PdPsgDragsBot(PPCContext& ctx, uint8_t* base, uint32_t chr, uint32_t aibot) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  const int n = PdPhantomNumberOfChr(base, chr);
  for (const auto& [owner, o] : ps::g_orbs) {
    if (o.state != ps::kCollapse || n < 8 || !PdPhantomAlive(base, n)) continue;
    const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
    const float across = std::hypot(o.at.x - at.x, o.at.z - at.z);
    const float speed = std::min(ps::PullSpeed(PsgAway(base, n, o.at, o.at)), across * 0.5f);
    if (speed <= 0.0f || across < 5.0f || PdDartWall(ctx, base, at, o.at, ps::g_rules.glass)) continue;
    // SideVector: roty 0 goes along +z, a quarter turn along +x. A running simulant's speed is 1.
    constexpr float kRun = 8.0f;  // units per 60th of a second, about
    pl::StoreF32(base, aibot + pd::sims::kAibotRotY, std::atan2(o.at.x - at.x, o.at.z - at.z));
    pl::StoreF32(base, aibot + pd::sims::kAibotSpeedForwards, speed / kRun);
    pl::StoreF32(base, aibot + pd::sims::kAibotSpeedSideways, 0.0f);
    return true;
  }
  return false;
}

// A simulant's shot, on the host (PdBotShot): the game has taken its cell, and the orb leaves.
void PdPsgBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to) {
  namespace ps = pd::psg;
  const int n = PdPhantomNumberOfChr(base, chr);
  const rico::Vec a{from.x, from.y, from.z}, b{to.x, to.y, to.z};
  if (n < 8 || n >= 16 || rico::Length(b - a) < 1.0f) return;
  const std::string me = PdGeminiName(base, n);
  if (ps::g_orbs.count(me)) return PdPsgGiveBotCell(base, n);  // one orb each: the cell stays
  ps::Bot& bot = ps::g_bots[n - 8];
  bot.collapses = std::rand() % 100 < 60;
  bot.target = -1;
  float nearest = 150.0f;  // whoever stands closest to where it aims
  const rico::Vec aim = a + pd::shredder::Unit(b - a) * 3000.0f;
  for (int other = 0; other < 16; ++other) {
    if (other == n) continue;
    const float away = PsgAway(base, other, from, {aim.x, aim.y, aim.z});
    if (away < nearest) nearest = away, bot.target = other;
  }
  PdPsgLaunch(ctx, base, me, a, pd::shredder::Unit(b - a));
}

// While its orb is out a simulant doesn't shoot (botact_get_shoot_interval60, as PdRiposteBotInterval).
int32_t PdPsgBotInterval(const uint8_t* base, int32_t recoil) {
  const int n = pd::dart::g_bot_now;
  return n >= 0 && n < 8 && pd::psg::g_orbs.count(PdGeminiName(base, 8 + n)) ? 600 : recoil + 45;
}

// Once a frame on every PC (PdTestPlayerTick).
void PdPsgTick(PPCContext& ctx, uint8_t* base) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) ps::Reset();  // a new level
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) return;
  const float dt60 = pd::phantom::g_dt60;

  for (ps::Burst& b : ps::g_bursts) b.age60 += dt60;
  std::erase_if(ps::g_bursts, [](const ps::Burst& b) { return b.age60 >= ps::kBurst60; });

  ps::AgeTrails(dt60);
  // Every PC moves every orb; then this PC decides about those of the fighters it runs.
  for (auto& [owner, o] : ps::g_orbs) {
    pl::Vec home = o.at;
    PdGeminiChest(base, owner, &home);
    ps::Move(o, dt60, home);
    ps::LeaveTrail(owner, o);
  }
  PdPsgOwnOrb(ctx, base, 0, std::exchange(ps::g_trigger.order, ps::kNothing), dt60);
  for (int n = 8; n < 16 && pd::chr::RunsSimulants(base); ++n) PdPsgOwnOrb(ctx, base, n, PdPsgBotOrder(ctx, base, n), dt60);

  std::vector<ps::Message> inbox;
  inbox.swap(ps::g_inbox);
  for (const ps::Message& m : inbox) PdPsgHandle(ctx, base, m);

  for (auto it = ps::g_orbs.begin(); it != ps::g_orbs.end();) {
    ps::Orb& o = it->second;
    const bool left_match = PdGeminiNumber(base, it->first) < 0;
    if (o.state == ps::kCollapse && !left_match) {
      if (o.state60 < ps::g_rules.pull_time * 60.0f) {
        PdPsgPull(ctx, base, o);
      } else {
        const std::string owner = it->first;
        const pl::Vec at = o.at;
        ps::g_bursts.push_back({at, 0.0f, o.seed});
        it = ps::g_orbs.erase(it);
        PdPlaySoundAt(ctx, base, pd::gemini::kSoundShock, at);
        PdPsgBurst(ctx, base, owner, at);
        continue;
      }
    }
    it = left_match ? ps::g_orbs.erase(it) : std::next(it);
  }
}

// ---- The PSG: drawing ----------------------------------------------------------------------------
namespace {
struct PsgTextures {
  uint32_t core = 0, rim = 0, disc = 0;
};
// Descriptions of the orb's three white textures (make_psg.py), as DartTexturesFor.
PsgTextures PsgTexturesFor(uint8_t* base) {
  namespace pl = pd::player;
  static uint32_t configs = 0;
  if (!configs) configs = rex::system::kernel_state()->memory()->SystemHeapAlloc(3 * 12);
  const uint32_t glow = pl::LoadU32(base, 0x82649990);
  if (!configs || !glow) return {};
  const auto& slots = pd::fileoverride::Get().texture_slots;
  const auto make = [&](uint32_t i, uint32_t number) {
    std::memcpy(base + configs + i * 12, base + glow, 12);
    if (slots.count(number)) pl::StoreU32(base, configs + i * 12, number);
    return configs + i * 12;
  };
  return {make(0, pd::psg::kTexCore), make(1, pd::psg::kTexRim), make(2, pd::psg::kTexDisc)};
}

// Half of the disc of light round an orb: the half behind the core (drawn before it) or the one in
// front. `u`, `v`: the disc's plane, v towards the camera. It is made of slices from the middle to
// the edge, so its texture can turn by `spin` without its corners showing.
std::vector<ShredQuad> PsgHalfDisc(rico::Vec at, rico::Vec u, rico::Vec v, float size, float spin, bool front) {
  constexpr int kSlices = 8;
  std::vector<ShredQuad> out;
  for (int i = 0; i < kSlices; ++i) {
    ShredQuad q;
    for (int k = 0; k < 4; ++k) {  // corners 0, 1: near the middle; 2, 3: at the edge
      const float a = (float(i + (k & 1)) / kSlices + (front ? 0.0f : 1.0f)) * 3.1415927f, r = k >> 1 ? 1.0f : 0.25f;
      q.corner[k] = at + (u * std::cos(a) + v * std::sin(a)) * (r * size);
      q.s[k] = 0.5f + 0.5f * r * std::cos(a + spin);
      q.t[k] = 0.5f + 0.5f * r * std::sin(a + spin);
    }
    out.push_back(q);
  }
  return out;
}

// A direction that only depends on `seed` and `i`.
rico::Vec PsgWay(uint32_t seed, uint32_t i) {
  const float a = pd::dart::Noise(seed, i, 1u) * 6.2831853f, y = pd::dart::Noise(seed, i, 2u) * 2.0f - 1.0f;
  const float across = std::sqrt(std::max(0.0f, 1.0f - y * y));
  return {std::cos(a) * across, y, std::sin(a) * across};
}

// One orb of `size` (its core's radius): `wild` 0 at rest, up to 1 as the collapse peaks; `solid`
// fades it when the camera is almost inside it.
uint32_t PsgDrawOrb(PPCContext& ctx, uint8_t* base, uint32_t gdl, const PsgTextures& tex, const DartTextures& lights, rico::Vec camera,
                    rico::Vec at, float size, float wild, float solid, uint32_t seed, float clock) {
  namespace ps = pd::psg;
  namespace sh = pd::shredder;
  const uint32_t rgb = ps::g_look.colour, pale = pd::riposte::Mix(rgb, 0xFFFFFF, 0.65f);
  // The disc's plane leans over, and the lean goes slowly round.
  const float lean = 0.42f + 0.12f * std::sin(clock * 0.013f), round = clock * 0.008f + float(seed % 63u) * 0.1f;
  const rico::Vec normal{std::sin(lean) * std::cos(round), std::cos(lean), std::sin(lean) * std::sin(round)};
  const rico::Vec u = sh::Unit(sh::Cross(normal, camera - at)), v = sh::Cross(u, normal);
  const rico::Vec facing = rico::Dot(v, camera - at) >= 0.0f ? v : v * -1.0f;  // towards the camera
  const float wide = size * (2.7f + 1.6f * wild), spin = clock * (0.06f + 0.25f * wild);
  gdl = DartDraw(ctx, base, gdl, tex.disc, DartColour(rgb, 0.95f * solid), PsgHalfDisc(at, u, facing, wide, spin, false));
  gdl = DartDraw(ctx, base, gdl, tex.core, DartColour(0x000000, solid), {DartBillboard(at, camera, size)});
  const float beat = 0.9f + 0.1f * std::sin(clock * 0.21f);
  gdl = DartDraw(ctx, base, gdl, tex.rim, DartColour(rgb, solid), {DartBillboard(at, camera, size * ps::kRimScale * 1.12f * beat)});
  gdl = DartDraw(ctx, base, gdl, tex.rim, DartColour(pale, solid), {DartBillboard(at, camera, size * ps::kRimScale)});
  gdl = DartDraw(ctx, base, gdl, tex.disc, DartColour(pale, 0.95f * solid), PsgHalfDisc(at, u, facing, wide, spin, true));
  // Motes that wind their way in, along the disc.
  std::vector<ShredQuad> motes;
  for (uint32_t i = 0; i < 7; ++i) {
    const float t = std::fmod(clock * (0.010f + 0.03f * wild) + float(i) / 7.0f, 1.0f), r = wide * (1.15f - 0.75f * t);
    const float a = float(i) * 2.4f + t * t * 9.0f;
    motes.push_back(DartBillboard(at + (u * std::cos(a) + facing * std::sin(a)) * r, camera, size * 0.16f * std::sin(t * 3.1415927f)));
  }
  return DartDraw(ctx, base, gdl, lights.spark, DartColour(pale, solid), motes);
}

// The collapse's own light: lines rushing in from the edge of the pull and rings that close in on
// it, so everyone sees what is happening and how far it reaches.
uint32_t PsgDrawPull(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& lights, rico::Vec camera, const pd::psg::Orb& o) {
  namespace ps = pd::psg;
  const rico::Vec at{o.at.x, o.at.y, o.at.z};
  const float reach = float(ps::g_rules.pull_radius), fade_in = std::min(1.0f, o.state60 / 8.0f);
  std::vector<std::vector<rico::Vec>> lines;
  for (uint32_t i = 0; i < 26; ++i) {
    const float turn = o.state60 / 26.0f + pd::dart::Noise(o.seed, i, 3u);
    const float t = turn - std::floor(turn);  // 0 at the edge, 1 at the hole
    const rico::Vec way = PsgWay(o.seed + uint32_t(turn), i);
    const float head = reach * (1.0f - t) * (1.0f - t), tail = std::min(reach, head + reach * 0.30f * t + 12.0f);
    lines.push_back({at + way * tail, at + way * ((head + tail) * 0.5f), at + way * head});
  }
  gdl = DartBeams(ctx, base, gdl, lights.beam, camera, lines, ps::g_look.colour, 0.7f, 0.75f * fade_in);
  for (int k = 0; k < 2; ++k) {
    const float t = std::fmod(o.state60 / 30.0f + 0.5f * float(k), 1.0f), radius = reach * (1.0f - t * t);
    ShredQuad ring;  // flat, at the hole's height
    for (int c = 0; c < 4; ++c) {
      ring.corner[c] = at + rico::Vec{c & 1 ? radius : -radius, 0.0f, c >> 1 ? radius : -radius};
      ring.s[c] = float(c & 1);
      ring.t[c] = float(c >> 1);
    }
    gdl = DartDraw(ctx, base, gdl, lights.ring, DartColour(ps::g_look.colour, 0.55f * std::sin(t * 3.1415927f) * fade_in), {ring});
  }
  return gdl;
}

// The burst: a white flash, a ring as wide as it hurts, and lines flung outwards.
uint32_t PsgDrawBurst(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& lights, rico::Vec camera, const pd::psg::Burst& b) {
  namespace ps = pd::psg;
  const rico::Vec at{b.at.x, b.at.y, b.at.z};
  const float t = std::clamp(b.age60 / ps::kBurst60, 0.0f, 1.0f), left = 1.0f - t, reach = float(ps::g_rules.burst_radius);
  const float out = 1.0f - left * left * left;  // fast at first
  std::vector<std::vector<rico::Vec>> lines;
  for (uint32_t i = 0; i < 22; ++i) {
    const rico::Vec way = PsgWay(b.seed, i);
    const float head = reach * out * (0.6f + 0.6f * pd::dart::Noise(b.seed, i, 4u)), tail = head * (0.35f + 0.6f * t);
    lines.push_back({at + way * tail, at + way * head});
  }
  gdl = DartBeams(ctx, base, gdl, lights.beam, camera, lines, ps::g_look.colour, 1.3f * left + 0.2f, left);
  gdl = DartDraw(ctx, base, gdl, lights.ring, DartColour(ps::g_look.colour, left), {DartBillboard(at, camera, reach * out)});
  gdl = DartDraw(ctx, base, gdl, lights.ring, DartColour(0xFFFFFF, left * left), {DartBillboard(at, camera, reach * out * 0.8f)});
  const float flash = std::max(0.0f, 1.0f - t * 2.2f);
  gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(ps::g_look.colour, flash * 0.8f), {DartBillboard(at, camera, reach * 0.95f, 0.3f)});
  const rico::Vec nearer = at + pd::shredder::Unit(camera - at) * 8.0f;  // in the same place the two would fight
  return DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, flash), {DartBillboard(nearer, camera, reach * 0.65f * (0.5f + flash))});
}
}  // namespace

// The gun in the hands, before it is drawn: what its front shows, and how high a reload plays.
void PsgPoseGun(uint8_t* base, uint32_t player) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  const uint32_t hand = player + pd::custom::kPlayerHands, model = hand + pd::custom::kHandGunModel;
  const uint32_t def = pl::LoadU32(base, model + 8), matrices = GuestU32(base, hand + 912);
  constexpr uint32_t kDefNumMatrices = 14;
  if (!pd::chr::Plausible(def) || !matrices || pl::LoadS16(base, def + kDefNumMatrices) <= int(ps::kHandJoint)) return;
  const auto mine = ps::g_orbs.find(PdGeminiName(base, 0));
  const bool reloading = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload;
  ps::TickFront(ps::g_front, pd::dart::g_clock60, mine == ps::g_orbs.end() ? nullptr : &mine->second,
                int32_t(pl::LoadU32(base, hand + ps::kHandLoadedAmmo)), reloading);
  // The reload plays higher up than the Reaper's, or the new canister would stay below the screen: every
  // joint, the hands' too, moves up in the view.
  const float lift = ps::g_front.lift * ps::g_front.lift * (3.0f - 2.0f * ps::g_front.lift) * ps::kReloadLift;
  for (uint32_t j = 0; lift > 0.0f && j < uint32_t(pl::LoadS16(base, def + kDefNumMatrices)); ++j) {
    RicoStoreVec(base, matrices + j * 64 + 48, RicoLoadVec(base, matrices + j * 64 + 48) + rico::Vec{0.0f, lift, 0.0f});
  }
  // The prongs: the body's own matrix, turned round the line that runs forward through the hole.
  rico::Vec body[4];
  for (uint32_t r = 0; r < 4; ++r) body[r] = RicoLoadVec(base, matrices + ps::kBodyJoint * 64 + r * 16);
  const float c = std::cos(ps::g_front.angle), s = std::sin(ps::g_front.angle);
  const rico::Vec across = body[0] * c + body[1] * s, up = body[1] * c - body[0] * s;  // the mesh's x and y, turned
  const uint32_t rotor = matrices + ps::kRotorJoint * 64;
  RicoStoreVec(base, rotor, across);
  RicoStoreVec(base, rotor + 16, up);
  RicoStoreVec(base, rotor + 32, body[2]);
  // Where the joint itself goes, so that the hole's place stays where it is.
  const pl::Vec o = ps::kRotorOrigin, mid = ps::kHoleAt, from = ps::kBodyOrigin;
  RicoStoreVec(base, rotor + 48, body[3] + (body[0] * (mid.x - from.x) + body[1] * (mid.y - from.y) + body[2] * (o.z - from.z) +
                                            across * (o.x - mid.x) + up * (o.y - mid.y)) * 10.0f);
}

// Whether a part of the gun in the hands is shown (the reload hides and shows its canisters).
bool PsgPartShown(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t part) {
  namespace pl = pd::player;
  const uint32_t model = player + pd::custom::kPlayerHands + pd::custom::kHandGunModel, def = pl::LoadU32(base, model + 8);
  if (!pd::chr::Plausible(def)) return false;
  constexpr uint32_t kDefParts = 8, kDefNumParts = 12;
  const uint32_t parts = pl::LoadU32(base, def + kDefParts), count = uint32_t(pl::LoadS16(base, def + kDefNumParts));
  for (uint32_t i = 0; parts && i < count; ++i) {  // the part numbers follow the node pointers
    if (uint16_t(pl::LoadS16(base, parts + count * 4 + i * 2)) != part) continue;
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x800;
    call.r3.u64 = model;
    call.r4.u64 = pl::LoadU32(base, parts + i * 4);
    sub_8218EF30(call, base);  // model_get_node_rw_data: a toggle's first word is whether it shows
    return call.r3.u32 && pl::LoadU32(base, call.r3.u32) != 0;
  }
  return false;
}

// Where the gun's body, its canister and the one in the left hand are in the world: noted before the
// gun is drawn, while its matrices are good.
struct PsgGun {
  rico::Vec body[4], canister[4], hand[4];
};
PsgGun psg_gun;
void PsgNoteGun(const uint8_t* base, uint32_t player) {
  namespace ps = pd::psg;
  const uint32_t matrices = GuestU32(base, player + pd::custom::kPlayerHands + 912);
  if (!matrices) return;
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const auto note = [&](uint32_t joint, rico::Vec* row) {
    for (uint32_t r = 0; r < 4; ++r) row[r] = DartFromView(base, player, RicoLoadVec(base, matrices + joint * 64 + r * 16));
    row[3] = row[3] + camera;
  };
  note(ps::kBodyJoint, psg_gun.body);
  note(ps::kCanisterJoint, psg_gun.canister);
  note(ps::kHandJoint, psg_gun.hand);
}

// Right after the game drew the held gun: the black hole between its prongs, and in the canister a tiny
// black hole for each cell in the clip (the new canister in the left hand has those it brings).
uint32_t PdPsgGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace ps = pd::psg;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0) || base[player + pd::custom::kPlayerWeapon] != ps::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0 || !dart_gun.known) return gdl;
  const DartTextures lights = DartTexturesFor(base);
  const PsgTextures tex = PsgTexturesFor(base);
  if (!lights.beam || !tex.core) return gdl;
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float clock = pd::dart::g_clock60, unit = dart_gun.unit;
  // Where a point of the mesh is that moves with a joint.
  const auto on_joint = [](const rico::Vec* row, pl::Vec origin, pl::Vec p) {
    return row[3] + (row[0] * (p.x - origin.x) + row[1] * (p.y - origin.y) + row[2] * (p.z - origin.z)) * 10.0f;
  };
  const int cells = int32_t(pl::LoadU32(base, player + pd::custom::kPlayerHands + ps::kHandLoadedAmmo));
  // (These lights are drawn over the gun, whatever is in front of them: so each one fades where the
  // gun would hide it. The canister in the gun is open above only.)
  const auto holes = [&](const rico::Vec* joint, int count, bool in_gun) {
    for (int k = 0; k < std::min(count, 3); ++k) {
      const rico::Vec at = on_joint(joint, ps::kCanisterOrigin, {0.0f, ps::kBayY, ps::kBays[k]});
      const float above = rico::Dot(pd::shredder::Unit(joint[1]), pd::shredder::Unit(camera - at));
      const float seen = in_gun ? std::clamp((above - 0.2f) / 0.2f, 0.0f, 1.0f) : 1.0f;
      if (seen <= 0.0f) continue;
      gdl = PsgDrawOrb(ctx, base, gdl, tex, lights, camera, at, unit * 0.85f, 0.0f, seen, uint32_t(k) * 20u, clock + float(k) * 40.0f);
    }
  };
  if (PsgPartShown(ctx, base, player, ps::kCanisterPart)) holes(psg_gun.canister, cells, true);
  if (PsgPartShown(ctx, base, player, ps::kHandPart)) holes(psg_gun.hand, ps::g_rules.clip, false);
  // The front: a beam from each prong's emitter to the hole between them. While the orb is out the
  // emitters only spark; when it collapses, one arc burns from prong to prong.
  const ps::Front& front = ps::g_front;
  const uint32_t rgb = ps::g_look.colour, shape = uint32_t(clock / 3.0f);
  const rico::Vec mid = on_joint(psg_gun.body, ps::kBodyOrigin, ps::kHoleAt);
  const float out_x = ps::kTipOut * std::cos(front.angle), out_y = ps::kTipOut * std::sin(front.angle);  // they turn with the prongs
  const rico::Vec tip[2] = {on_joint(psg_gun.body, ps::kBodyOrigin, {ps::kHoleAt.x + out_x, ps::kHoleAt.y + out_y, ps::kHoleAt.z}),
                            on_joint(psg_gun.body, ps::kBodyOrigin, {ps::kHoleAt.x - out_x, ps::kHoleAt.y - out_y, ps::kHoleAt.z})};
  const auto bolt = [&](rico::Vec from, rico::Vec to, int k, float rough, uint32_t which) {
    return DartLightning([&](float t) { return from + (to - from) * t; }, 7, k, 2, 0.25f * unit, rough * unit, shape + which);
  };
  const float grown = std::min(1.0f, front.hole60 / 24.0f), size = grown * grown * (3.0f - 2.0f * grown);
  std::vector<std::vector<rico::Vec>> beams;
  if (front.hole60 > 0.0f) {
    for (int e = 0; e < 2; ++e) {
      const rico::Vec end = tip[e] + (mid - tip[e]) * std::min(1.0f, front.hole60 / 10.0f);  // they reach out first
      for (int k = 0; k < 2; ++k) beams.push_back(bolt(tip[e], end, k, 0.7f, uint32_t(e * 2 + k) * 40u));
    }
    gdl = DartBeams(ctx, base, gdl, lights.beam, camera, beams, rgb, 0.20f * unit, 1.0f);
    gdl = PsgDrawOrb(ctx, base, gdl, tex, lights, camera, mid, unit * 2.0f * size, 0.0f, 1.0f, 5u, clock);
  } else if (front.line > 0.0f) {
    for (int k = 0; k < 2; ++k) beams.push_back(bolt(tip[0], tip[1], k, 2.4f, uint32_t(k) * 40u));
    gdl = DartBeams(ctx, base, gdl, lights.beam, camera, beams, rgb, 0.24f * unit, front.line * (1.0f - front.lift));
  }
  // The lamps on the handles and their arms breathe; they burn while the orb is out.
  const float glow = (0.40f + 0.12f * std::sin(clock * 0.06f) + (front.hole60 > 0.0f ? 0.0f : 0.25f)) * (1.0f - front.lift);
  std::vector<ShredQuad> lamps;
  for (const pl::Vec& l : ps::kLights) {
    for (const float side : {1.0f, -1.0f}) lamps.push_back(DartBillboard(on_joint(psg_gun.body, ps::kBodyOrigin, {l.x * side, l.y, l.z}), camera, unit * 2.6f));
  }
  gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, glow), lamps);
  const float live = std::max(0.45f, std::max(size, front.line)) * (1.0f - 0.7f * front.lift);
  const float beat = 1.0f + 0.2f * std::sin(clock * 0.31f);
  gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, live), {DartBillboard(tip[0], camera, unit * (1.3f + front.line) * beat, clock * 0.1f),
                                                                      DartBillboard(tip[1], camera, unit * (1.3f + front.line) * beat, clock * -0.1f)});
  return gdl;
}

// The way an orb came: two violet threads that wind round it and a dark wake between them, all fading.
uint32_t PsgDrawTrail(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& lights, rico::Vec camera, const std::vector<pd::psg::TrailPoint>& trail) {
  namespace ps = pd::psg;
  if (trail.size() < 2) return gdl;
  std::vector<rico::Vec> across(trail.size()), up(trail.size());
  for (size_t i = 0; i < trail.size(); ++i) {
    const pd::player::Vec &a = trail[i ? i - 1 : 0].at, &b = trail[std::min(i + 1, trail.size() - 1)].at;
    pd::shredder::Across(pd::shredder::Unit(rico::Vec{b.x - a.x, b.y - a.y, b.z - a.z}), &across[i], &up[i]);
  }
  // Beams have one strength along their whole length: so the trail is drawn in short pieces, by age.
  constexpr size_t kPiece = 3;
  for (size_t from = 0; from + 1 < trail.size(); from += kPiece) {
    const size_t to = std::min(from + kPiece, trail.size() - 1);
    const float left = 1.0f - trail[to].age60 / ps::kTrail60;
    if (left <= 0.0f) continue;
    const auto line = [&](float angle, float out) {
      std::vector<rico::Vec> points;
      for (size_t i = from; i <= to; ++i) {
        const float age = trail[i].age60 / ps::kTrail60, a = trail[i].along * 0.045f + angle;
        const float r = ps::kRadius * out * std::min(1.0f, age * 5.0f + 0.25f) * (1.0f - 0.75f * age);  // it closes behind the orb
        points.push_back(rico::Vec{trail[i].at.x, trail[i].at.y, trail[i].at.z} + (across[i] * std::cos(a) + up[i] * std::sin(a)) * r);
      }
      return points;
    };
    gdl = DartBeams(ctx, base, gdl, lights.beam, camera, {line(0.0f, 0.55f), line(3.1415927f, 0.55f)}, ps::g_look.colour, 0.5f + 1.1f * left, 0.85f * left);
    gdl = DartBeams(ctx, base, gdl, lights.beam, camera, {line(0.0f, 0.0f)}, ps::g_look.colour, 0.6f + ps::kRadius * 0.16f * left, 0.35f * left * left);
  }
  return gdl;
}

// In the player's render (PdRenderBeams): the orbs, black holes and bursts.
uint32_t PdPsgRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace ps = pd::psg;
  const uint32_t player = pd::player::LoadU32(base, pd::player::kGVars + 1188);
  if (!player) return gdl;
  // Holding the gun is enough to load the textures: they are there for the first orb.
  const bool held = base[player + pd::custom::kPlayerWeapon] == ps::kWeapon;
  if (!held && ps::g_orbs.empty() && ps::g_bursts.empty() && ps::g_trails.empty()) return gdl;
  const DartTextures lights = DartTexturesFor(base);
  const PsgTextures tex = PsgTexturesFor(base);
  if (!lights.beam || !tex.core) return gdl;
  ShredWantTextures(ctx, base, {lights.beam, lights.ring, lights.spark});
  ShredWantTextures(ctx, base, {tex.core, tex.rim, tex.disc});
  if (held && player == pd::player::Player(base, 0)) {
    PsgPoseGun(base, player);
    PsgNoteGun(base, player);
    DartNoteGun(base, player);
  }
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float clock = pd::dart::g_clock60;
  for (const auto& [owner, trail] : ps::g_trails) gdl = PsgDrawTrail(ctx, base, gdl, lights, camera, trail);
  for (const auto& [owner, o] : ps::g_orbs) {
    const rico::Vec at{o.at.x, o.at.y, o.at.z};
    float size = ps::kRadius * 0.62f, wild = 0.0f;
    if (o.state == ps::kCollapse) {  // it swells, and shrinks to a point just before the burst
      const float t = std::clamp(o.state60 / std::max(1.0f, ps::g_rules.pull_time * 60.0f), 0.0f, 1.0f);
      wild = std::min(1.0f, t * 1.6f);
      size *= (1.0f + 1.5f * wild) * (1.0f - 0.85f * std::pow(t, 10.0f));
      gdl = PsgDrawPull(ctx, base, gdl, lights, camera, o);
    } else if (o.state == ps::kOut) {
      size *= std::min(1.0f, 0.3f + o.state60 / 8.0f);  // it grows as it leaves the gun
    }
    // Whoever is dragged into the hole must still see something.
    const float solid = std::clamp((rico::Length(camera - at) - size) / (size * 4.0f), 0.12f, 1.0f);
    gdl = PsgDrawOrb(ctx, base, gdl, tex, lights, camera, at, size, wild, solid, o.seed, clock);
  }
  for (const ps::Burst& b : ps::g_bursts) gdl = PsgDrawBurst(ctx, base, gdl, lights, camera, b);
  return gdl;
}

// ---- The Thunder Fence, "Arclight MKII" in the game (pd_fence.h) --------------------------------------------------------------
REXCVAR_DEFINE_INT32(pd_fence_reach, 600, "PerfectDark", "Arclight MKII: nodes this near each other join, units");
REXCVAR_DEFINE_INT32(pd_fence_nodes, 3, "PerfectDark", "Arclight MKII: the most emitters one player has out; one more blows up the others");
REXCVAR_DEFINE_DOUBLE(pd_fence_blast, 1.5, "PerfectDark", "Arclight MKII: an emitter's damage to enemies as it blows up without an Overload (8 = full health)");
REXCVAR_DEFINE_INT32(pd_fence_blast_reach, 130, "PerfectDark", "Arclight MKII: how far that reaches, units");
REXCVAR_DEFINE_DOUBLE(pd_fence_touch, 1.5, "PerfectDark", "Arclight MKII: the damage to an enemy who touches it (8 = full health)");
REXCVAR_DEFINE_DOUBLE(pd_fence_touch_every, 0.75, "PerfectDark", "Arclight MKII: a fighter is hurt once in this many seconds at most");
REXCVAR_DEFINE_INT32(pd_fence_push, 6, "PerfectDark", "Arclight MKII: how hard it shocks them back (0 = not)");
REXCVAR_DEFINE_DOUBLE(pd_fence_overload, 5.0, "PerfectDark", "Arclight MKII: the Overload's damage");
REXCVAR_DEFINE_INT32(pd_fence_beside, 150, "PerfectDark", "Arclight MKII: the Overload hits enemies this near a fence, units");
REXCVAR_DEFINE_INT32(pd_fence_jumps, 3, "PerfectDark", "Arclight MKII: how often the Overload jumps on to another enemy");
REXCVAR_DEFINE_INT32(pd_fence_jump_reach, 400, "PerfectDark", "Arclight MKII: how far it jumps, units");
REXCVAR_DEFINE_INT32(pd_fence_jump_keeps, 65, "PerfectDark", "Arclight MKII: each jump keeps this much of the damage, percent");
REXCVAR_DEFINE_INT32(pd_fence_node_hits, 3, "PerfectDark", "Arclight MKII: shots a node takes");
REXCVAR_DEFINE_INT32(pd_fence_node_life, 45, "PerfectDark", "Arclight MKII: how long a node lasts, seconds");
REXCVAR_DEFINE_BOOL(pd_fence_glass, true, "PerfectDark", "Arclight MKII: glass stops its fences, its lightning and its blasts");
REXCVAR_DEFINE_INT32(pd_fence_stops, 0, "PerfectDark", "Arclight MKII: whom a fence stops: 0 = enemies, 1 = everyone but its owner, 2 = everyone");
REXCVAR_DEFINE_INT32(pd_fence_clip, 3, "PerfectDark", "Arclight MKII: its clip, nodes");
REXCVAR_DEFINE_INT32(pd_fence_max_ammo, 12, "PerfectDark", "Arclight MKII: the most nodes a player carries, the clip's included");
REXCVAR_DEFINE_INT32(pd_fence_pickup_nodes, 3, "PerfectDark", "Arclight MKII: nodes in a pickup");
REXCVAR_DEFINE_STRING(pd_fence_colour, "#4FA8FF", "PerfectDark", "Arclight MKII: the colour of the fences you can walk through (a name or #RRGGBB)");
REXCVAR_DEFINE_STRING(pd_fence_enemy_colour, "#FF4A2A", "PerfectDark", "Arclight MKII: the colour of the fences that stop you (a name or #RRGGBB)");

namespace {
bool fence_hosting = false;
pd::fence::Rules fence_sent;
uint32_t fence_poll_frames = 0;

pd::fence::Rules PdFenceOwnRules() {
  pd::fence::Rules r;
  r.reach = std::clamp(REXCVAR_GET(pd_fence_reach), 50, 3000);
  r.nodes = std::clamp(REXCVAR_GET(pd_fence_nodes), 1, 12);
  r.blast = float(std::clamp(REXCVAR_GET(pd_fence_blast), 0.0, 500.0));
  r.blast_reach = std::clamp(REXCVAR_GET(pd_fence_blast_reach), 0, 3000);
  r.touch = float(std::clamp(REXCVAR_GET(pd_fence_touch), 0.0, 500.0));
  r.touch_every = float(std::clamp(REXCVAR_GET(pd_fence_touch_every), 0.1, 60.0));
  r.push = std::clamp(REXCVAR_GET(pd_fence_push), 0, 30);
  r.overload = float(std::clamp(REXCVAR_GET(pd_fence_overload), 0.0, 500.0));
  r.beside = std::clamp(REXCVAR_GET(pd_fence_beside), 0, 3000);
  r.jumps = std::clamp(REXCVAR_GET(pd_fence_jumps), 0, 15);
  r.jump_reach = std::clamp(REXCVAR_GET(pd_fence_jump_reach), 0, 5000);
  r.jump_keeps = std::clamp(REXCVAR_GET(pd_fence_jump_keeps), 0, 200);
  r.node_hits = std::clamp(REXCVAR_GET(pd_fence_node_hits), 1, 1000);
  r.node_life = std::clamp(REXCVAR_GET(pd_fence_node_life), 1, 3600);
  r.glass = REXCVAR_GET(pd_fence_glass);
  r.stops = std::clamp(REXCVAR_GET(pd_fence_stops), 0, 2);
  r.clip = std::clamp(REXCVAR_GET(pd_fence_clip), 1, 100);
  r.carry_most = std::max(r.clip, std::clamp(REXCVAR_GET(pd_fence_max_ammo), 1, 1000));
  r.pickup_nodes = std::clamp(REXCVAR_GET(pd_fence_pickup_nodes), 1, 1000);
  return r;
}
void PdFenceLogRules(const char* who, const pd::fence::Rules& r) {
  REXLOG_INFO("[fence] {}: reach {}, nodes {}, blast {:.2f} within {}; touch {:.2f} every {:.2f} s, push {}, stops {}; overload {:.2f} within {}, "
              "{} jumps of {}, keeps {}%; a node takes {} hits, lasts {} s; clip {}, carries {}, pickup {}", who, r.reach, r.nodes, r.blast, r.blast_reach,
              r.touch, r.touch_every, r.push, r.stops, r.overload, r.beside, r.jumps, r.jump_reach, r.jump_keeps, r.node_hits,
              r.node_life, r.clip, r.carry_most, r.pickup_nodes);
}

// The host sends its rules, a joined PC uses them (as PdPsgRulesFrame).
void PdFenceRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace fe = pd::fence;
  const fe::Rules own = PdFenceOwnRules();
  if (netplay::IsHostingSession()) {
    if (!fence_hosting || own != fence_sent) {
      const std::vector<uint8_t> blob = fe::EncodeBlob(own);
      netplay::SetHostBlob(fe::kBlobKey, blob.data(), blob.size());
      PdFenceLogRules("hosting: rules sent to the joined PCs", own);
      fence_hosting = true;
      fence_sent = own;
    }
    fe::g_rules = own;
    return;
  }
  fence_hosting = false;
  if (!netplay::IsJoinedSession()) {
    fe::g_rules = own;
    return;
  }
  if (++fence_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  fe::Rules host;
  const bool heard = netplay::LatestHostBlob(fe::kBlobKey, &blob) && fe::DecodeBlob(blob.data, &host);
  if (host != fe::g_rules) PdFenceLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  fe::g_rules = host;
}

int FenceStuckNodes(const std::string& owner) {
  return int(std::count_if(pd::fence::g_nodes.begin(), pd::fence::g_nodes.end(),
                           [&](const pd::fence::Node& n) { return n.owner == owner && n.stuck() && !n.discharges; }));
}
}  // namespace

// Each frame (game thread, PdNoteGameFrame): the rules.
void PdFenceFrame(uint8_t* base) {
  const auto colour = [](const std::string& text) {
    const uint32_t c = pd::custom::ParseTint(text);
    return c == pd::custom::kNoTint ? 0xFFFFFFu : c;
  };
  pd::fence::g_look = {colour(REXCVAR_GET(pd_fence_colour)), colour(REXCVAR_GET(pd_fence_enemy_colour))};
  PdFenceRulesFrame();
  if (pd::custom::g_installed) pd::fence::ApplyCapacity(base);
}

// The player's trigger (0x820F4190, after the PSG's), as PdPsgTrigger.
uint32_t PdFenceTrigger(uint8_t* base, uint32_t trigger) {
  namespace fe = pd::fence;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, kGVarsCurrentPlayer);
  if (!player || player != pl::Player(base, 0) || GuestU32(base, kGVarsMpRunning) == 0) return trigger;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  if (base[player + pd::custom::kPlayerWeapon] != fe::kWeapon || GuestU32(base, player + kPlayerIsDead) != 0 || pd::dart::HoldsFire()) {
    fe::g_trigger.was = true;  // a trigger still held when the gun comes back doesn't count
    return trigger;
  }
  const bool overload = (base[hand + pd::psg::kHandFunction] & 1) != 0;
  const int cells = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  const bool idle = pl::LoadU32(base, hand + pd::psg::kHandState) == 0;
  return fe::Press(fe::g_trigger, trigger != 0, overload, FenceStuckNodes(PdGeminiName(base, 0)), cells, idle) ? 1 : 0;
}

// The Detonate press (E+R / pad A+B), as PdPsgPress: overloads without changing the function.
bool PdFencePress(const uint8_t* base, uint32_t player) {
  namespace fe = pd::fence;
  if (player > 7) return false;
  const uint32_t p = pd::player::Player(base, int(player));
  if (!p || base[p + pd::custom::kPlayerWeapon] != fe::kWeapon) return false;
  if (player == 0 && FenceStuckNodes(PdGeminiName(base, 0)) > 0) fe::g_trigger.order = fe::kOverloadIt;
  return true;
}

// A shot of this PC's player (its tracer, PdHookBeamCreate) or, on the host, of a simulant (PdBotShot):
// the tick looks whether it hit a node.
void PdFenceNoteShot(uint8_t* base, int n, const pd::player::Vec& from, const pd::player::Vec& to) {
  namespace fe = pd::fence;
  if (n >= 0 && !fe::g_nodes.empty() && fe::g_shots.size() < 64) fe::g_shots.push_back({from, to, PdGeminiName(base, n)});
}
void PdFenceNoteBotShot(uint8_t* base, uint32_t chr, const pd::player::Vec& from, const pd::player::Vec& to) {
  if (pd::chr::RunsSimulants(base)) PdFenceNoteShot(base, PdPhantomNumberOfChr(base, chr), from, to);
}

namespace {
// Whether a fence of `owner` stops `who`.
bool FenceStops(PPCContext& ctx, const uint8_t* base, const std::string& owner, const std::string& who) {
  const int rule = pd::fence::g_rules.stops;
  if (rule == 2) return true;
  if (who == owner) return false;
  if (rule == 1) return true;
  return SimsEnemies(ctx, const_cast<uint8_t*>(base), ctx.r1.u32 - 0x400, PdGeminiChr(base, owner), PdGeminiChr(base, who));
}
// A move of fighter `n` (`mx`, `mz`) against the fences that stop them. True: one did.
template <typename Stops>
bool FenceClip(const uint8_t* base, int n, Stops stops, float* mx, float* mz) {
  namespace fe = pd::fence;
  rico::Vec feet, head;
  if (fe::g_fences.empty() || !PsgBody(base, n, &feet, &head)) return false;
  bool stopped = false;
  for (int pass = 0; pass < 2; ++pass) {  // twice: sliding along one fence can lead into another
    for (fe::Fence& f : fe::g_fences) {
      if (!stops(f)) continue;
      const float was_x = *mx, was_z = *mz;
      if (!fe::Clip(f, feet.x, feet.z, feet.y, head.y, mx, mz)) continue;
      stopped = true;
      const float px = *mx - was_x, pz = *mz - was_z, p = std::hypot(px, pz);
      if (p < 0.02f || fe::g_contacts.size() >= 16) continue;
      fe::Contact c;
      c.who = PdGeminiName(base, n);
      c.owner = f.owner;
      c.ids[0] = f.ids[0];
      c.ids[1] = f.ids[1];
      c.at = {feet.x - px / p * fe::kBody, std::clamp((f.a.y + f.b.y) * 0.5f, feet.y, head.y), feet.z - pz / p * fe::kBody};
      c.push_x = px / p;
      c.push_z = pz / p;
      fe::g_contacts.push_back(c);
    }
  }
  return stopped;
}
}  // namespace

// A step of the current player's walk (bwalk_try_delta_nopush's entry, PdHookPhantomWalkTypes; `delta` =
// the move): this PC's player is stopped by enemies' fences.
void PdFenceWalk(uint8_t* base, uint32_t delta) {
  namespace pl = pd::player;
  if (pd::fence::g_fences.empty() || !delta) return;
  const uint32_t me = pl::Player(base, 0);
  if (!me || GuestU32(base, kGVarsCurrentPlayer) != me) return;
  float mx = pl::LoadF32(base, delta), mz = pl::LoadF32(base, delta + 8);
  // Just shocked: the shock moves them, less and less, until it lets go.
  pd::fence::Back& back = pd::fence::g_back;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  const bool thrown = back.left60 > 0.0f && back.frame != frame;
  if (thrown) {
    const float step = float(pd::fence::g_rules.push) * 2.0f * back.left60 / pd::fence::kBack60 * pd::phantom::g_dt60;
    mx = back.x * step;
    mz = back.z * step;
    back.frame = frame;
  }
  if (!FenceClip(base, 0, [](const pd::fence::Fence& f) { return f.against_us; }, &mx, &mz) && !thrown) return;
  pl::StoreF32(base, delta, mx);
  pl::StoreF32(base, delta + 8, mz);
}

// The same for a simulant (PdSimsMove, on the host): the speeds it chose for this step. True: a fence
// has just shocked it, and it steps back whatever it wanted.
bool PdFenceStopsBot(PPCContext& ctx, uint8_t* base, uint32_t chr, uint32_t aibot) {
  namespace fe = pd::fence;
  namespace pl = pd::player;
  const int n = PdPhantomNumberOfChr(base, chr);
  if (n < 8 || n >= 16) return false;
  fe::Bot& bot = fe::g_bots[n - 8];
  const float turn = pl::LoadF32(base, aibot + pd::sims::kAibotRotY);
  constexpr float kRun = 8.0f;  // units per 60th of a second at speed 1, about
  // The way it faces, and its right-hand side as the game counts it (pd_sims.h SideVector).
  const float fx = std::sin(turn), fz = std::cos(turn), sx = std::cos(turn), sz = -std::sin(turn);
  const auto set = [&](float mx, float mz) {
    pl::StoreF32(base, aibot + pd::sims::kAibotSpeedForwards, (mx * fx + mz * fz) / kRun);
    pl::StoreF32(base, aibot + pd::sims::kAibotSpeedSideways, (mx * sx + mz * sz) / kRun);
  };
  if (fe::g_fences.empty() && bot.back60 <= 0.0f) return false;
  const float forwards = pl::LoadF32(base, aibot + pd::sims::kAibotSpeedForwards) * kRun;
  const float sideways = pl::LoadF32(base, aibot + pd::sims::kAibotSpeedSideways) * kRun;
  float mx = fx * forwards + sx * sideways, mz = fz * forwards + sz * sideways;
  const bool back = bot.back60 > 0.0f;
  if (back) mx = bot.back_x * kRun * 0.6f, mz = bot.back_z * kRun * 0.6f;
  const std::string me = PdGeminiName(base, n);
  // (It is looked for a frame and a half ahead, two 60ths of a second at least: its real speed is not
  // exactly the one we reckon with, and a slow frame carries it further.)
  const float ahead = std::max(2.0f, pd::phantom::g_dt60 * 1.5f + 1.0f);
  mx *= ahead, mz *= ahead;
  const bool stopped = FenceClip(base, n, [&](const fe::Fence& f) { return FenceStops(ctx, base, f.owner, me); }, &mx, &mz);
  if (stopped || back) set(mx / ahead, mz / ahead);
  return back;
}

namespace {
void PdFenceSend(PPCContext& ctx, uint8_t* base, pd::fence::Message m) {
  namespace fe = pd::fence;
  m.from = PdGeminiName(base, 0);
  m.number = fe::g_next_message++;
  if (m.kind == fe::kFired) m.id = m.number;
  const std::vector<uint8_t> data = fe::Encode(m);
  pd::netmsg::Send(ctx, base, fe::kChannel, data.data(), data.size());
  fe::g_inbox.push_back(m);
}

// `owner` fires a node from `eye` along `dir`. False: there is nothing there that it sticks to (a
// door, an object, glass, the sky, too far): it fizzles, and costs nothing.
bool PdFenceFire(PPCContext& ctx, uint8_t* base, const std::string& owner, rico::Vec eye, rico::Vec dir, bool discharges) {
  namespace fe = pd::fence;
  pd::shredder::Bolt line;
  line.dir = dir;
  ShredNextSurface(ctx, base, line, eye, -1);
  const rico::Vec wall = eye + dir * std::min(line.to_go, fe::kRange);
  bool sticks = line.wall && line.to_go <= fe::kRange;
  if (sticks) {  // a door or an object?
    const RicoScratch s(ctx);
    rico::Vec at, normal;
    sticks = !GlassBetween(base, eye, wall + dir * 2.0f) &&
             !RicoFindWall(ctx, base, s, eye, wall + dir * 2.0f, RicoRoomsAt(ctx, base, s, eye), &at, &normal, rico::kCdTypeProps);
  }
  // It is seen leaving the gun's fork: ahead of the eye, a little to the right and below.
  const float ahead = std::min(60.0f, line.to_go * 0.5f), across = std::max(0.01f, std::hypot(dir.x, dir.z));
  const rico::Vec right{-dir.z / across, 0.0f, dir.x / across};
  const rico::Vec from = eye + dir * ahead + right * (ahead * 0.15f) - rico::Vec{0.0f, ahead * 0.25f, 0.0f};
  fe::Message m;
  m.kind = sticks ? fe::kFired : fe::kFizzled;
  m.owner = owner;
  m.value = discharges ? 1 : 0;
  // Its antenna points out of the surface, towards whoever fired it.
  const rico::Vec up = rico::Dot(line.normal, dir) > 0.0f ? line.normal * -1.0f : line.normal;
  m.a = {from.x, from.y, from.z};
  m.b = {wall.x, wall.y, wall.z};
  m.up = {up.x, up.y, up.z};
  PdFenceSend(ctx, base, m);
  if (!sticks) return false;
  // Whoever it passes is shocked.
  for (int n = 0; n < 16; ++n) {
    const std::string who = PdGeminiName(base, n);
    if (who == owner || PsgAway(base, n, m.a, m.b) > rico::kPlayerRadius + 6.0f) continue;
    if (!SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, owner), PdGeminiChr(base, who))) continue;
    fe::Message t;
    t.kind = fe::kTouched;
    t.owner = owner;
    t.who = who;
    PdGeminiChest(base, who, &t.a);
    t.b = {t.a.x + dir.x, t.a.y, t.a.z + dir.z};
    PdFenceSend(ctx, base, t);
  }
  return true;
}

// The lightning of `owner` (on the PC that runs them): along the fences, and round the nodes; or of one
// node only (`id`). First whoever is beside one, then on from enemy to enemy.
void PdFenceOverload(PPCContext& ctx, uint8_t* base, const std::string& owner, uint16_t id) {
  namespace fe = pd::fence;
  namespace pl = pd::player;
  struct Line {
    pl::Vec a, b;
    float bottom[2], top[2];
  };
  std::vector<Line> lines;
  for (const fe::Node& n : fe::g_nodes) {
    if (n.owner == owner && n.stuck() && (id ? n.id == id : !n.discharges)) lines.push_back({n.at, n.at, {n.at.y, n.at.y}, {n.at.y, n.at.y}});
  }
  for (const fe::Fence& f : fe::g_fences) {
    if (f.owner == owner && !id) lines.push_back({f.a, f.b, {f.bottom[0], f.bottom[1]}, {f.top[0], f.top[1]}});
  }
  fe::Message m;
  m.kind = fe::kOverload;
  m.owner = owner;
  m.id = id;
  PdFenceSend(ctx, base, m);

  struct Victim {
    std::string who;
    pl::Vec chest;
    float damage;
  };
  std::vector<Victim> struck, rest;
  for (int n = 0; n < 16; ++n) {
    Victim v{PdGeminiName(base, n), {}, 0.0f};
    if (v.who == owner || !PdPhantomAlive(base, n) || !PdGeminiChest(base, v.who, &v.chest)) continue;
    if (!SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, owner), PdGeminiChr(base, v.who))) continue;
    float nearest = float(fe::g_rules.beside);
    pl::Vec from{};
    for (const Line& l : lines) {
      const float dx = l.b.x - l.a.x, dz = l.b.z - l.a.z, l2 = dx * dx + dz * dz;
      const float k = l2 > 1.0f ? std::clamp(((v.chest.x - l.a.x) * dx + (v.chest.z - l.a.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
      const pl::Vec p{l.a.x + dx * k, std::clamp(v.chest.y, l.bottom[0] + (l.bottom[1] - l.bottom[0]) * k, l.top[0] + (l.top[1] - l.top[0]) * k), l.a.z + dz * k};
      const float dist = fe::Dist(p, v.chest);
      if (dist > nearest || PdDartWall(ctx, base, p, v.chest, fe::g_rules.glass)) continue;
      nearest = dist;
      from = p;
      v.damage = fe::g_rules.overload;
    }
    if (v.damage <= 0.0f) {
      rest.push_back(v);
      continue;
    }
    struck.push_back(v);
    fe::Message s;
    s.kind = fe::kStruck;
    s.owner = owner;
    s.who = v.who;
    s.value = uint16_t(std::lround(std::min(v.damage, 600.0f) * 100.0f));
    s.a = from;
    s.b = v.chest;
    PdFenceSend(ctx, base, s);
  }
  for (int jump = 0; jump < fe::g_rules.jumps && !struck.empty(); ++jump) {
    const Victim* from = nullptr;
    size_t to = rest.size();
    float nearest = float(fe::g_rules.jump_reach);
    for (const Victim& s : struck) {
      for (size_t i = 0; i < rest.size(); ++i) {
        const float dist = fe::Dist(s.chest, rest[i].chest);
        if (dist > nearest || PdDartWall(ctx, base, s.chest, rest[i].chest, fe::g_rules.glass)) continue;
        nearest = dist;
        from = &s;
        to = i;
      }
    }
    if (!from) break;
    Victim v = rest[to];
    v.damage = from->damage * float(fe::g_rules.jump_keeps) / 100.0f;
    fe::Message s;
    s.kind = fe::kStruck;
    s.owner = owner;
    s.who = v.who;
    s.value = uint16_t(std::lround(std::min(v.damage, 600.0f) * 100.0f));
    s.a = from->chest;
    s.b = v.chest;
    PdFenceSend(ctx, base, s);
    rest.erase(rest.begin() + ptrdiff_t(to));
    struck.push_back(v);
  }
}

// What this PC's player asked for with the trigger.
void PdFenceOrder(PPCContext& ctx, uint8_t* base, pd::fence::Order order) {
  namespace fe = pd::fence;
  namespace pl = pd::player;
  if (order == fe::kNothing || !PdPhantomAlive(base, 0)) return;
  const std::string name = PdGeminiName(base, 0);
  if (order == fe::kOverloadIt) {
    fe::g_gun.power60 = fe::kPower60;
    return PdFenceOverload(ctx, base, name, 0);
  }
  const uint32_t me = pl::Player(base, 0), clip = me + pd::custom::kPlayerHands + pd::psg::kHandLoadedAmmo;
  const int cells = int32_t(pl::LoadU32(base, clip));
  if (cells <= 0) return;
  fe::g_trigger.wait60 = fe::kWait60;
  if (PdFenceFire(ctx, base, name, RicoLoadVec(base, me + rico::kPlayerCamera), PdPlayerAim(ctx, base, me), order == fe::kFireDischarge)) {
    pl::StoreU32(base, clip, uint32_t(cells - 1));
    fe::g_gun.kick60 = fe::kKick60;
  }
}

void PdFenceHurt(PPCContext& ctx, uint8_t* base, const std::string& who, float damage, const std::string& by) {
  if (!PdGeminiRuns(base, who) || !PdPhantomAlive(base, PdGeminiNumber(base, who))) return;
  if (PdRiposteStopsMessage(base, by, who, damage)) return;
  PdRiposteHurt(ctx, base, who, damage, by, pd::fence::kWeapon);
}

void PdFenceSpark(const pd::fence::Node& n, bool against_us) {
  pd::fence::g_bolts.push_back({n.at, n.at, 0.0f, against_us, uint32_t(n.id) * 7919u + 1u});
}

// A node blows up, as every PC shows it. `strike`: an Overload's lightning does it.
void PdFenceShowBlast(PPCContext& ctx, uint8_t* base, const pd::fence::Node& n, bool against_us, bool strike) {
  namespace fe = pd::fence;
  fe::Blast b;
  b.at = n.at, b.foot = n.foot, b.up = n.up;
  b.strike = strike, b.against_us = against_us;
  b.seed = uint32_t(n.id) * 7919u + 1u;
  if (strike) {  // the lightning comes from the ceiling over it, or from high up
    const RicoScratch s(ctx);
    rico::Vec roof, normal;
    const rico::Vec at{n.at.x, n.at.y, n.at.z};
    const bool found = RicoFindWall(ctx, base, s, at, at + rico::Vec{0.0f, fe::kSkyMost, 0.0f}, RicoRoomsAt(ctx, base, s, at), &roof, &normal);
    b.sky = found ? std::max(20.0f, roof.y - at.y) : fe::kSkyMost;
  }
  fe::g_blasts.push_back(b);
  // The sound of the game's own grenade explosion: in its table of explosion types.
  constexpr uint32_t kTypes = 0x825CBC70, kTypeSize = 44, kTypeSound = 0x26, kGrenade = 12;
  PdPlaySoundAt(ctx, base, uint16_t(pd::player::LoadS16(base, kTypes + kGrenade * kTypeSize + kTypeSound)), n.at);
  if (strike) PdPlaySoundAt(ctx, base, pd::gemini::kSoundShock, n.at);
}

// A node blows up without an Overload: each PC works out what that does to the fighters it runs.
void PdFenceBlowUp(PPCContext& ctx, uint8_t* base, const pd::fence::Node& n) {
  namespace fe = pd::fence;
  PdFenceShowBlast(ctx, base, n, FenceStops(ctx, base, n.owner, PdGeminiName(base, 0)), false);
  const float reach = float(fe::g_rules.blast_reach);
  if (PdGeminiNumber(base, n.owner) < 0 || fe::g_rules.blast <= 0.0f || reach <= 0.0f) return;
  for (int i = 0; i < 16; ++i) {
    const std::string who = PdGeminiName(base, i);
    pd::player::Vec chest;
    if (who == n.owner || !PdGeminiRuns(base, who) || !PdPhantomAlive(base, i) || !PdGeminiChest(base, who, &chest)) continue;
    const float away = fe::Dist(chest, n.at);
    if (away > reach || !SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, n.owner), PdGeminiChr(base, who))) continue;
    if (!PdDartWall(ctx, base, n.at, chest, fe::g_rules.glass)) PdFenceHurt(ctx, base, who, fe::g_rules.blast * (1.0f - 0.5f * away / reach), n.owner);
  }
}

// One message, on every PC (the sender handles its own too).
void PdFenceHandle(PPCContext& ctx, uint8_t* base, const pd::fence::Message& m) {
  namespace fe = pd::fence;
  namespace pl = pd::player;
  if (!fe::g_seen.insert({m.from, m.number}).second) return;  // it came twice
  const std::string me = PdGeminiName(base, 0);
  const bool against_us = FenceStops(ctx, base, m.owner, me);
  if (m.kind == fe::kFired) {
    fe::Node n;
    n.owner = m.owner;
    n.id = m.id;
    n.from = m.a;
    n.foot = m.b;
    n.up = m.up;
    n.at = {m.b.x + m.up.x * fe::kTall, m.b.y + m.up.y * fe::kTall, m.b.z + m.up.z * fe::kTall};
    n.discharges = m.value == 1;
    const float far_off = fe::Dist(m.a, m.b);
    n.flight60 = far_off / fe::kFlight * 60.0f;
    // One more than allowed: the others blow up, as a Laptop Gun does when its owner puts out another.
    const auto other = [&](const fe::Node& o) { return o.owner == m.owner && !o.discharges; };
    if (!n.discharges && std::count_if(fe::g_nodes.begin(), fe::g_nodes.end(), other) >= fe::g_rules.nodes) {
      std::vector<fe::Node> old;
      std::copy_if(fe::g_nodes.begin(), fe::g_nodes.end(), std::back_inserter(old), other);
      std::erase_if(fe::g_nodes, other);
      for (const fe::Node& o : old) PdFenceBlowUp(ctx, base, o);
    }
    fe::g_nodes.push_back(n);
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundMark, m.a);
  } else if (m.kind == fe::kNodeHit) {
    const auto it = std::find_if(fe::g_nodes.begin(), fe::g_nodes.end(), [&](const fe::Node& n) { return n.owner == m.owner && n.id == m.id; });
    if (it == fe::g_nodes.end()) return;
    PdFenceSpark(*it, against_us);
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundEcho, it->at);
    if (++it->hits >= fe::g_rules.node_hits) {
      const fe::Node shot = *it;
      fe::g_nodes.erase(it);
      PdFenceBlowUp(ctx, base, shot);
    }
  } else if (m.kind == fe::kTouched) {
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundEcho, m.a);
    fe::g_bolts.push_back({m.a, m.a, 0.0f, against_us, uint32_t(m.number) * 7919u + 1u});
    for (fe::Fence& f : fe::g_fences) {
      if (f.owner == m.owner && (f.ids[0] == m.id || f.ids[1] == m.id)) f.flash60 = 20.0f;
    }
    PdFenceHurt(ctx, base, m.who, fe::g_rules.touch, m.owner);
  } else if (m.kind == fe::kOverload) {
    for (const fe::Fence& f : fe::g_fences) {
      if (f.owner == m.owner && !m.id) fe::g_dying.push_back({f, 0.0f});
    }
    const auto goes = [&](const fe::Node& n) { return n.owner == m.owner && (m.id ? n.id == m.id : n.stuck() && !n.discharges); };
    for (const fe::Node& n : fe::g_nodes) {
      if (goes(n)) PdFenceShowBlast(ctx, base, n, against_us, true);
    }
    std::erase_if(fe::g_nodes, goes);
  } else if (m.kind == fe::kStruck) {
    fe::g_bolts.push_back({m.a, m.b, 0.0f, against_us, uint32_t(m.number) * 7919u + 1u});
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundShock, m.b);
    PdFenceHurt(ctx, base, m.who, float(m.value) / 100.0f, m.owner);
  } else if (m.kind == fe::kFizzled) {
    fe::g_bolts.push_back({m.b, m.b, 0.0f, against_us, uint32_t(m.number) * 7919u + 1u});
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundEcho, m.b);
  }
}

// Which nodes join: every two of one owner that stick, are near enough and have nothing between
// them. (Every PC finds the same ones: the nodes and the walls are the same.)
void PdFenceLink(PPCContext& ctx, uint8_t* base) {
  namespace fe = pd::fence;
  const std::string me = PdGeminiName(base, 0);
  std::vector<fe::Fence> now;
  for (size_t i = 0; i < fe::g_nodes.size(); ++i) {
    for (size_t j = i + 1; j < fe::g_nodes.size(); ++j) {
      const fe::Node &a = fe::g_nodes[i], &b = fe::g_nodes[j];
      if (a.owner != b.owner || !a.stuck() || !b.stuck() || a.discharges || b.discharges) continue;
      if (fe::Dist(a.at, b.at) > float(fe::g_rules.reach) || PdDartWall(ctx, base, a.at, b.at, fe::g_rules.glass)) continue;
      fe::Fence f;
      f.owner = a.owner;
      f.ids[0] = a.id;
      f.ids[1] = b.id;
      f.seed = uint32_t(a.id) * 7919u + uint32_t(b.id);
      f.against_us = FenceStops(ctx, base, f.owner, me);
      fe::Shape(f, a, b);
      const auto old = std::find_if(fe::g_fences.begin(), fe::g_fences.end(), [&](const fe::Fence& o) {
        return o.owner == f.owner && o.ids[0] == f.ids[0] && o.ids[1] == f.ids[1];
      });
      if (old != fe::g_fences.end()) {
        f.age60 = old->age60;
        f.flash60 = old->flash60;
      } else {
        PdPlaySoundAt(ctx, base, pd::gemini::kSoundBind, b.at);
      }
      now.push_back(f);
    }
  }
  fe::g_fences.swap(now);
}
}  // namespace

void PdFenceOnPacket(const pd::netmsg::Packet& p) {
  pd::fence::Message m;
  if (pd::fence::Decode(p.data, &m)) pd::fence::g_inbox.push_back(m);
}

// A simulant's shot, on the host (PdBotShot): it fires a node.
void PdFenceBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to) {
  const int n = PdPhantomNumberOfChr(base, chr);
  const rico::Vec a{from.x, from.y, from.z}, b{to.x, to.y, to.z};
  if (n < 8 || n >= 16 || rico::Length(b - a) < 1.0f) return;
  // Half of them where it aims, past its target; the others lower, into the floor near the target's feet.
  rico::Vec dir = pd::shredder::Unit(b - a);
  if (std::rand() % 2) dir = pd::shredder::Unit(dir + rico::Vec{0.0f, -0.12f - 0.10f * float(std::rand() % 100) / 100.0f, 0.0f});
  PdFenceFire(ctx, base, PdGeminiName(base, n), a, dir, false);
}

// Once a frame on every PC (PdTestPlayerTick).
void PdFenceTick(PPCContext& ctx, uint8_t* base) {
  namespace fe = pd::fence;
  namespace pl = pd::player;
  static uint32_t last_frame = 0, link_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) fe::Reset(), link_frame = 0;  // a new level
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) return;
  const float dt60 = pd::phantom::g_dt60;
  const bool runs_sims = pd::chr::RunsSimulants(base);

  // Time passes for everything.
  fe::g_trigger.wait60 = std::max(0.0f, fe::g_trigger.wait60 - dt60);
  fe::g_back.left60 = std::max(0.0f, fe::g_back.left60 - dt60);
  std::erase_if(fe::g_shocked60, [&](auto& s) { return (s.second -= dt60) <= 0.0f; });
  for (fe::Bolt& b : fe::g_bolts) b.age60 += dt60;
  std::erase_if(fe::g_bolts, [](const fe::Bolt& b) { return b.age60 >= fe::kBolt60; });
  for (fe::Dying& d : fe::g_dying) d.age60 += dt60;
  std::erase_if(fe::g_dying, [](const fe::Dying& d) { return d.age60 >= fe::kDying60; });
  for (fe::Blast& b : fe::g_blasts) b.age60 += dt60;
  std::erase_if(fe::g_blasts, [](const fe::Blast& b) { return b.age60 >= fe::kBlast60; });
  for (fe::Fence& f : fe::g_fences) f.age60 += dt60, f.flash60 = std::max(0.0f, f.flash60 - dt60);
  bool changed = false;
  std::vector<std::pair<std::string, uint16_t>> landed;
  for (fe::Node& n : fe::g_nodes) {
    const bool was = n.stuck();
    n.age60 += dt60;
    if (was || !n.stuck()) continue;
    changed = true;
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundSnap, n.at);
    if (n.discharges && PdGeminiRuns(base, n.owner)) landed.push_back({n.owner, n.id});
  }
  for (const auto& [owner, id] : landed) PdFenceOverload(ctx, base, owner, id);

  // What the fighters this PC runs did.
  PdFenceOrder(ctx, base, std::exchange(fe::g_trigger.order, fe::kNothing));
  std::vector<fe::Shot> shots;
  shots.swap(fe::g_shots);
  std::set<std::pair<std::string, uint32_t>> counted;  // (a shot can make two beams, or many pellets: one hit)
  for (const fe::Shot& s : shots) {
    const float length = fe::Dist(s.from, s.to);
    const float k = length > 1.0f ? 1.0f + 14.0f / length : 1.0f;  // a little into the wall it ended in
    const rico::Vec a{s.from.x, s.from.y, s.from.z}, b{s.from.x + (s.to.x - s.from.x) * k, s.from.y + (s.to.y - s.from.y) * k, s.from.z + (s.to.z - s.from.z) * k};
    for (const fe::Node& n : fe::g_nodes) {
      const rico::Vec foot{n.foot.x, n.foot.y, n.foot.z}, at{n.at.x, n.at.y, n.at.z};
      float along = 0.0f;
      if (!n.stuck() || std::sqrt(rico::SegmentDistance2(a, b, foot, at, &along)) > fe::kTargetRadius) continue;
      if (!counted.insert({s.by + "\n" + n.owner, n.id}).second) break;
      fe::Message m;
      m.kind = fe::kNodeHit;
      m.owner = n.owner;
      m.who = s.by;
      m.id = n.id;
      PdFenceSend(ctx, base, m);
      break;
    }
  }
  std::vector<fe::Contact> contacts;
  contacts.swap(fe::g_contacts);
  for (const fe::Contact& c : contacts) {
    if (fe::g_shocked60.count(c.who)) continue;
    const int n = PdGeminiNumber(base, c.who);
    if (n < 0 || !PdPhantomAlive(base, n)) continue;
    fe::g_shocked60[c.who] = fe::g_rules.touch_every * 60.0f;
    fe::Message m;
    m.kind = fe::kTouched;
    m.owner = c.owner;
    m.who = c.who;
    m.id = c.ids[0];
    m.a = c.at;
    m.b = {c.push_x, 0.0f, c.push_z};
    PdFenceSend(ctx, base, m);
    if (n == 0 && fe::g_rules.push > 0) {
      const float push = float(fe::g_rules.push);
      pl::StoreVec(base, pl::Player(base, 0) + pl::kShotSpeed, {c.push_x * push, 0.0f, c.push_z * push});
      fe::g_back = {fe::kBack60, c.push_x, c.push_z, 0};
    }
    if (n >= 8) {
      if (fe::g_rules.push > 0) fe::g_bots[n - 8] = {float(fe::g_rules.push) * 3.0f, c.push_x, c.push_z, fe::g_bots[n - 8].next60};
      // It also shoots at the nearer node: that is how a simulant gets a fence out of its way.
      const fe::Node* node = nullptr;
      for (const fe::Node& o : fe::g_nodes) {
        if (o.owner != c.owner || (o.id != c.ids[0] && o.id != c.ids[1])) continue;
        if (!node || fe::Dist(o.at, c.at) < fe::Dist(node->at, c.at)) node = &o;
      }
      if (node) {
        fe::Message h;
        h.kind = fe::kNodeHit;
        h.owner = c.owner;
        h.who = c.who;
        h.id = node->id;
        PdFenceSend(ctx, base, h);
      }
    }
  }
  // A simulant overloads when an enemy is beside one of its fences, now and then.
  for (int i = 0; i < 8 && runs_sims; ++i) {
    fe::Bot& bot = fe::g_bots[i];
    bot.back60 = std::max(0.0f, bot.back60 - dt60);
    if ((bot.next60 -= dt60) > 0.0f || !PdPhantomAlive(base, 8 + i)) continue;
    bot.next60 = 40.0f + float(std::rand() % 40);
    const std::string me = PdGeminiName(base, 8 + i);
    if (!pd::phantom::Holds(base, 8 + i, fe::kWeapon)) continue;
    bool beside = false;
    for (const fe::Fence& f : fe::g_fences) {
      for (int n = 0; n < 16 && f.owner == me && !beside; ++n) {
        if (n == 8 + i || PsgAway(base, n, f.a, f.b) > float(fe::g_rules.beside) * 0.8f) continue;
        beside = SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, me), PdGeminiChr(base, PdGeminiName(base, n)));
      }
    }
    if (beside && std::rand() % 100 < 60) PdFenceOverload(ctx, base, me, 0);
  }

  std::vector<fe::Message> inbox;
  inbox.swap(fe::g_inbox);
  for (const fe::Message& m : inbox) PdFenceHandle(ctx, base, m);
  const size_t before = fe::g_nodes.size();
  std::vector<fe::Node> spent;
  std::erase_if(fe::g_nodes, [&](const fe::Node& n) {  // too old, or its owner left the match
    const bool gone = n.age60 >= float(fe::g_rules.node_life) * 60.0f || PdGeminiNumber(base, n.owner) < 0;
    if (gone) spent.push_back(n);
    return gone;
  });
  for (const fe::Node& n : spent) PdFenceBlowUp(ctx, base, n);
  changed = changed || !inbox.empty() || before != fe::g_nodes.size();
  // What a node fired now would join, for this PC's player.
  if (frame % 3 == 0) {
    const uint32_t me = pl::Player(base, 0);
    const std::string name = PdGeminiName(base, 0);
    fe::g_preview = {};
    if (me && base[me + pd::custom::kPlayerWeapon] == fe::kWeapon && PdPhantomAlive(base, 0) && FenceStuckNodes(name) > 0) {
      pd::shredder::Bolt line;
      const rico::Vec eye = RicoLoadVec(base, me + rico::kPlayerCamera);
      line.dir = PdPlayerAim(ctx, base, me);
      ShredNextSurface(ctx, base, line, eye, -1);
      if (line.wall && line.to_go <= fe::kRange) {
        const rico::Vec spot = eye + line.dir * line.to_go, up = rico::Dot(line.normal, line.dir) > 0.0f ? line.normal * -1.0f : line.normal, tip = spot + up * fe::kTall;
        fe::g_preview.foot = {spot.x, spot.y, spot.z};
        fe::g_preview.up = {up.x, up.y, up.z};
        fe::g_preview.at = {tip.x, tip.y, tip.z};
        for (const fe::Node& n : fe::g_nodes) {
          if (n.owner != name || !n.stuck() || n.discharges || fe::Dist(n.at, fe::g_preview.at) > float(fe::g_rules.reach)) continue;
          if (!PdDartWall(ctx, base, n.at, fe::g_preview.at, fe::g_rules.glass)) fe::g_preview.joins.push_back(n.at);
        }
        fe::g_preview.on = !fe::g_preview.joins.empty();
      }
    }
  }
  // (Now and then in any case: a door may have opened or shut between two nodes.)
  if (changed || frame >= link_frame) {
    PdFenceLink(ctx, base);
    link_frame = frame + 15;
  }
}

// ---- The Thunder Fence: drawing ------------------------------------------------------------------------
namespace {
rico::Vec FenceVec(const pd::player::Vec& v) { return {v.x, v.y, v.z}; }

// The skin in texture slot `slot`, as PsgTexturesFor. 0: its file is not there.
uint32_t SkinTexture(uint8_t* base, uint32_t slot) {
  namespace pl = pd::player;
  static std::map<uint32_t, uint32_t> configs;
  uint32_t& config = configs[slot];
  if (!config) config = rex::system::kernel_state()->memory()->SystemHeapAlloc(12);
  const uint32_t glow = pl::LoadU32(base, 0x82649990);
  if (!config || !glow || !pd::fileoverride::Get().texture_slots.count(slot)) return 0;
  std::memcpy(base + config, base + glow, 12);
  pl::StoreU32(base, config, slot);
  return config;
}

// A thing turned on a lathe round its axis, from `foot` along `way`. Each ring: how far along, its
// radius, its row in the skin (0 to 1). Only the sides that face the camera: these quads are drawn one
// over the other, without looking which is nearer.
std::vector<ShredQuad> LatheShape(rico::Vec foot, rico::Vec way, rico::Vec camera, const std::vector<std::array<float, 3>>& rings) {
  constexpr int kSides = 12;
  rico::Vec u, v;
  pd::shredder::Across(way, &u, &v);
  const auto out = [&](int side) {
    const float a = float(side) / float(kSides) * 6.2831853f;
    return u * std::cos(a) + v * std::sin(a);
  };
  std::vector<ShredQuad> quads;
  // From the end that is further from the camera to the nearer one.
  const bool tip_near = rico::Dot(camera - foot, way) > 0.0f;
  const int count = int(rings.size());
  for (int i = 0; i + 1 < count; ++i) {
    const int r = tip_near ? i : count - 2 - i;
    const float rise = rings[r + 1][0] - rings[r][0], wider = rings[r + 1][1] - rings[r][1];
    if (rise * rise + wider * wider < 0.0001f) continue;  // two rings in one place: a joint in the skin
    for (int s = 0; s < kSides; ++s) {
      ShredQuad q;
      for (int c = 0; c < 4; ++c) {
        const auto& ring = rings[r + (c >> 1)];
        q.corner[c] = foot + way * ring[0] + out(s + (c & 1)) * ring[1];
        q.s[c] = float(s + (c & 1)) / float(kSides);
        q.t[c] = ring[2];
      }
      // Which way it faces: out, and up as far as it slopes in.
      const rico::Vec middle = (q.corner[0] + q.corner[3]) * 0.5f, face = (out(s) + out(s + 1)) * (rise * 0.5f) - way * wider;
      if (rico::Dot(face, camera - middle) > 0.0f) quads.push_back(q);
    }
  }
  return quads;
}

// A node: from the wall (`foot`) along `way`; its antenna `raised` 0 to 1.
std::vector<ShredQuad> FenceNodeShape(rico::Vec foot, rico::Vec way, rico::Vec camera, float raised) {
  namespace fe = pd::fence;
  std::vector<std::array<float, 3>> rings;
  for (const auto& ring : fe::kNodeShape) {
    rings.push_back({ring[0] <= fe::kLid ? ring[0] : fe::kLid + (ring[0] - fe::kLid) * raised, ring[1], ring[2]});
  }
  return LatheShape(foot, way, camera, rings);
}

// A fence, `strong` 1 as it stands (more when it is touched or overloads, less as it dies): the beam
// between two antennas. A steady glow, one thick arc and one thin one along it, and sparks that run
// from end to end. (Kept to a few pieces: a match can have many of these.)
uint32_t FenceDraw(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& lights, rico::Vec camera, const pd::fence::Fence& f,
                   float strong, float clock) {
  const uint32_t rgb = f.against_us ? pd::fence::g_look.against : pd::fence::g_look.own;
  const float grown = std::min(1.0f, f.age60 / 14.0f);  // it runs from one node to the other as they join
  const rico::Vec a = FenceVec(f.a), b = a + (FenceVec(f.b) - a) * grown;
  const auto on = [&](float t) { return a + (b - a) * t; };
  const uint32_t shape = f.seed + uint32_t(clock / 4.0f);  // a new shape 15 times a second
  const int points = std::clamp(int(rico::Length(b - a) / 32.0f), 4, 18);
  const float beat = 0.9f + 0.1f * std::sin(clock * 0.4f + float(f.seed % 7u));
  std::vector<std::vector<rico::Vec>> main, thin;
  main.push_back(DartLightning(on, points, 0, 1, 3.0f, 16.0f, shape));
  thin.push_back(DartLightning(on, points, 0, 1, 8.0f, 40.0f, shape + 200u));
  gdl = DartBeams(ctx, base, gdl, lights.beam, camera, {{on(0.0f), on(0.5f), on(1.0f)}}, rgb, 2.6f * beat * std::min(2.0f, strong), std::min(1.0f, 0.55f * strong));
  gdl = DartBeams(ctx, base, gdl, lights.beam, camera, main, rgb, 1.5f * std::min(2.0f, strong), std::min(1.0f, 0.95f * strong));
  gdl = DartBeams(ctx, base, gdl, lights.beam, camera, thin, rgb, 0.7f * std::min(2.0f, strong), std::min(1.0f, 0.7f * strong));
  std::vector<ShredQuad> sparks;
  for (int k = 0; k < 2; ++k) sparks.push_back(DartBillboard(on(std::fmod(clock * 0.022f + float(k) / 2.0f, 1.0f)), camera, 11.0f * std::min(2.0f, strong), clock * 0.1f));
  return DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, std::min(1.0f, 0.8f * strong)), sparks);
}

// A ring that lies on the surface at `foot`, as the Shredder's waves do.
ShredQuad FenceRing(rico::Vec foot, rico::Vec up, float radius) {
  rico::Vec u, v;
  pd::shredder::Across(up, &u, &v);
  ShredQuad q;
  for (int c = 0; c < 4; ++c) {
    q.corner[c] = foot + up * 3.0f + u * (c & 1 ? radius : -radius) + v * (c >> 1 ? radius : -radius);
    q.s[c] = float(c & 1);
    q.t[c] = float(c >> 1);
  }
  return q;
}

// A node blows up. An Overload's: lightning comes down on its antenna first. Then the wave runs out along
// the surface, as far as it hurts, over the explosion's fire.
uint32_t FenceDrawBlast(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& lights, rico::Vec camera, const pd::fence::Blast& b, float clock) {
  namespace fe = pd::fence;
  const uint32_t rgb = b.against_us ? fe::g_look.against : fe::g_look.own;
  const rico::Vec tip = FenceVec(b.at), foot = FenceVec(b.foot), up = FenceVec(b.up);
  const auto noise = [&](uint32_t i, uint32_t which) { return pd::dart::Noise(b.seed, i, which); };
  constexpr float kBoltGone60 = 24.0f;
  if (b.strike && b.age60 < kBoltGone60) {
    const float left = 1.0f - b.age60 / kBoltGone60;
    const rico::Vec sky = tip + rico::Vec{(noise(1, 7u) - 0.5f) * b.sky * 0.3f, b.sky, (noise(2, 7u) - 0.5f) * b.sky * 0.3f};
    const auto down = [&](float t) { return sky + (tip - sky) * t; };
    const uint32_t shape = b.seed + uint32_t(b.age60 / 4.0f) * 31u;
    std::vector<std::vector<rico::Vec>> bolt, forks;
    for (int k = 0; k < 2; ++k) bolt.push_back(DartLightning(down, std::clamp(int(b.sky / 26.0f), 5, 26), k, 2, 6.0f, 70.0f, shape + 50u * uint32_t(k)));
    for (uint32_t k = 0; k < 4; ++k) {  // it branches on its way
      const rico::Vec from = bolt[k & 1][size_t(float(bolt[k & 1].size() - 1) * (0.2f + 0.18f * float(k)))];
      const rico::Vec side = PsgWay(shape, k), to = from + rico::Vec{side.x, -std::abs(side.y) * 0.8f, side.z} * (b.sky * 0.22f + 20.0f);
      forks.push_back(DartLightning([&](float t) { return from + (to - from) * t; }, 7, 0, 1, 2.0f, 40.0f, shape + k));
    }
    gdl = DartBeams(ctx, base, gdl, lights.beam, camera, bolt, rgb, 1.0f + 4.0f * left, std::min(1.0f, left * 1.6f));
    gdl = DartBeams(ctx, base, gdl, lights.beam, camera, forks, rgb, 0.5f + 1.3f * left, left);
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, left), {DartBillboard(tip, camera, 30.0f + 50.0f * left, clock * 0.2f)});
  }
  const float age = b.age60 - (b.strike ? fe::kStrike60 : 0.0f);
  if (age < 0.0f) return gdl;
  const float reach = float(b.strike ? fe::g_rules.beside : fe::g_rules.blast_reach);
  for (int k = 0; k < 2; ++k) {  // the wave, and a second one behind it
    const float t = (age - 5.0f * float(k)) / 26.0f;
    if (t < 0.0f || t > 1.0f) continue;
    const float radius = reach * (0.12f + 0.88f * (1.0f - (1.0f - t) * (1.0f - t))) * (k ? 0.75f : 1.0f);
    gdl = DartDraw(ctx, base, gdl, lights.ring, DartColour(k ? 0xFFFFFF : rgb, 1.0f - t * t), {FenceRing(foot, up, radius)});
  }
  const float t = age / (fe::kBlast60 - fe::kStrike60), left = std::max(0.0f, 1.0f - t), out = 1.0f - left * left * left;
  const rico::Vec middle = foot + up * 14.0f;
  std::vector<ShredQuad> fire, hot;
  for (uint32_t i = 0; i < 7; ++i) {
    rico::Vec way = PsgWay(b.seed, i);
    if (rico::Dot(way, up) < 0.0f) way = way * -1.0f;  // away from the wall
    const float size = (34.0f + 30.0f * noise(i, 8u)) * (0.4f + 0.9f * out);
    fire.push_back(DartBillboard(middle + way * (52.0f * out * (0.4f + noise(i, 9u))), camera, size, noise(i, 10u) * 6.0f));
    hot.push_back(DartBillboard(middle + way * (30.0f * out), camera, size * 0.6f, noise(i, 11u) * 6.0f));
  }
  gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFF7A22, left * left), fire);
  gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFE2A0, std::max(0.0f, 1.0f - t * 1.8f)), hot);
  std::vector<std::vector<rico::Vec>> embers;
  for (uint32_t i = 0; i < 12; ++i) {
    rico::Vec way = PsgWay(b.seed + 5u, i);
    if (rico::Dot(way, up) < 0.0f) way = way * -1.0f;
    const float head = 110.0f * out * (0.5f + 0.7f * noise(i, 12u));
    const rico::Vec fall{0.0f, -30.0f * t * t, 0.0f};
    embers.push_back({middle + way * (head * (0.55f + 0.35f * t)) + fall, middle + way * head + fall});
  }
  gdl = DartBeams(ctx, base, gdl, lights.beam, camera, embers, 0xFFB040, 0.4f + 0.9f * left, left);
  const float flash = std::max(0.0f, 1.0f - age / 9.0f);
  return DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, flash), {DartBillboard(middle, camera, 70.0f * (0.6f + flash * 0.6f))});
}
}  // namespace

namespace {
// Where the gun's parts are in the world: noted before the gun is drawn, while its matrices are good.
struct FenceGun {
  rico::Vec body[4], fork[4], nodes[4];
} fence_gun;

// The gun in the hands, before it is drawn: its kick, and the mines moving up in the magazine.
void FencePoseGun(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace fe = pd::fence;
  namespace pl = pd::player;
  const uint32_t hand = player + pd::custom::kPlayerHands, model = hand + pd::custom::kHandGunModel;
  const uint32_t def = pl::LoadU32(base, model + 8), matrices = GuestU32(base, hand + 912);
  constexpr uint32_t kDefNumMatrices = 14;
  if (!pd::chr::Plausible(def) || !matrices || pl::LoadS16(base, def + kDefNumMatrices) <= int(fe::kNodeJoint)) return;
  const float dt60 = pd::phantom::g_dt60;
  fe::Gun& gun = fe::g_gun;
  const bool reloading = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload;
  if (gun.reloading && !reloading) gun.power60 = fe::kPower60;  // the new magazine is in: it charges the gun
  gun.reloading = reloading;
  gun.power60 = std::max(0.0f, gun.power60 - dt60);
  gun.kick60 = std::max(0.0f, gun.kick60 - dt60);

  const float want = fe::MineSlide(int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo)));
  if (!gun.known || !PsgPartShown(ctx, base, player, fe::kDrumPart)) gun.slide = want;  // out of sight: at once
  gun.known = true;
  gun.slide += std::clamp(want - gun.slide, -0.6f * dt60, 0.6f * dt60);

  // The kick: every joint, the hands' too, back towards the eye and up; the fork a little more.
  const float t = gun.kick60 / fe::kKick60, kick = t * t * (3.0f - 2.0f * t);
  for (uint32_t j = 0; kick > 0.0f && j < uint32_t(pl::LoadS16(base, def + kDefNumMatrices)); ++j) {
    const float more = j == fe::kForkJoint ? 1.35f : 1.0f;
    RicoStoreVec(base, matrices + j * 64 + 48, RicoLoadVec(base, matrices + j * 64 + 48) + rico::Vec{0.0f, 3.0f * kick, 16.0f * kick * more});
  }

  // The magazine's spring: the mines move up along the gun.
  const uint32_t mines = matrices + fe::kNodeJoint * 64;
  RicoStoreVec(base, mines + 48, RicoLoadVec(base, mines + 48) + RicoLoadVec(base, mines + 32) * (gun.slide * 10.0f));

  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const auto note = [&](uint32_t joint, rico::Vec* row) {
    for (uint32_t r = 0; r < 4; ++r) row[r] = DartFromView(base, player, RicoLoadVec(base, matrices + joint * 64 + r * 16));
    row[3] = row[3] + camera;
  };
  note(fe::kBodyJoint, fence_gun.body);
  note(fe::kForkJoint, fence_gun.fork);
  note(fe::kNodeJoint, fence_gun.nodes);
}
}  // namespace

// Right after the game drew the held gun: the arc between the rails' tips (stronger while fences
// stand, a flash with each shot, none with an empty gun), a glow on the magazine's mines, and after a
// reload the arc that runs from the magazine along the rails to their tips.
uint32_t PdFenceGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace fe = pd::fence;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0) || base[player + pd::custom::kPlayerWeapon] != fe::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0 || !dart_gun.known || !fe::g_gun.known) return gdl;
  const DartTextures lights = DartTexturesFor(base);
  if (!lights.beam) return gdl;
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float clock = pd::dart::g_clock60, unit = dart_gun.unit;
  const uint32_t rgb = fe::g_look.own;
  const auto on_joint = [](const rico::Vec* row, pl::Vec origin, pl::Vec p) {
    return row[3] + (row[0] * (p.x - origin.x) + row[1] * (p.y - origin.y) + row[2] * (p.z - origin.z)) * 10.0f;
  };
  const int cells = int32_t(pl::LoadU32(base, player + pd::custom::kPlayerHands + pd::psg::kHandLoadedAmmo));
  const bool drum = PsgPartShown(ctx, base, player, fe::kDrumPart);
  if (drum) {
    std::vector<ShredQuad> glow;
    for (int k = 0; k < std::clamp(cells, 0, 3); ++k) {
      const rico::Vec lamp = on_joint(fence_gun.nodes, fe::kNodeOrigin, {fe::kMinesOut, fe::kMinesHigh, fe::kMinesAt[k]});
      glow.push_back(DartBillboard(lamp, camera, unit * (2.0f + 0.3f * std::sin(clock * 0.12f + float(k) * 1.5f)), float(k)));
    }
    if (!glow.empty()) gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, 0.55f), glow);
  }
  const rico::Vec left = on_joint(fence_gun.fork, fe::kForkOrigin, fe::kForkTip);
  const rico::Vec right = on_joint(fence_gun.fork, fe::kForkOrigin, {-fe::kForkTip.x, fe::kForkTip.y, fe::kForkTip.z});
  const float shot = fe::g_gun.kick60 / fe::kKick60, power = fe::g_gun.power60 / fe::kPower60;
  const bool standing = FenceStuckNodes(PdGeminiName(base, 0)) > 0;
  if (power > 0.0f) {  // it climbs: its head runs ahead, its tail follows
    const float head = std::min(1.0f, (1.0f - power) * 1.8f), tail = std::max(0.0f, head - 0.55f);
    const auto way = [&](float t) {
      t = tail + (head - tail) * t;
      return on_joint(fence_gun.body, fe::kBodyOrigin, {3.2f * (1.0f - 0.5f * t) * std::cos(t * 9.0f), 6.4f - 2.8f * t, 2.0f + 37.0f * t});
    };
    std::vector<std::vector<rico::Vec>> lines;
    for (int k = 0; k < 2; ++k) lines.push_back(DartLightning(way, 12, k, 2, 0.8f * unit, 2.6f * unit, uint32_t(clock / 2.0f) + 40u * uint32_t(k)));
    gdl = DartBeams(ctx, base, gdl, lights.beam, camera, lines, rgb, 0.16f * unit, 1.0f);
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, 0.9f), {DartBillboard(way(1.0f), camera, 3.0f * unit, clock * 0.2f)});
  }
  if (cells <= 0 && !standing && shot <= 0.0f) return gdl;
  const float strong = (standing ? 1.0f : 0.6f) + 1.6f * shot + (power > 0.0f && power < 0.45f ? 1.5f : 0.0f);
  const rico::Vec rise = fence_gun.fork[1] * 10.0f * (1.0f + 0.8f * std::sin(clock * 0.11f));  // the arc bows upwards, and breathes
  std::vector<std::vector<rico::Vec>> arcs;
  for (int k = 0; k < 2; ++k) {
    arcs.push_back(DartLightning([&](float t) { return left + (right - left) * t + rise * (4.0f * t * (1.0f - t)); }, 8, k, 2, 0.5f * unit, 1.6f * unit,
                                 uint32_t(clock / 3.0f) + 90u * uint32_t(k)));
  }
  gdl = DartBeams(ctx, base, gdl, lights.beam, camera, arcs, rgb, 0.09f * unit * std::min(2.5f, strong + 0.4f), std::min(1.0f, 0.55f + 0.4f * strong));
  return DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, std::min(1.0f, 0.7f * strong)),
                  {DartBillboard(left, camera, unit * (1.6f + 1.4f * shot), clock * 0.1f), DartBillboard(right, camera, unit * (1.6f + 1.4f * shot), clock * -0.1f)});
}

// In the player's render (PdRenderBeams): nodes, fences and lightning.
uint32_t PdFenceRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace fe = pd::fence;
  const uint32_t player = pd::player::LoadU32(base, pd::player::kGVars + 1188);
  if (!player) return gdl;
  const bool held = base[player + pd::custom::kPlayerWeapon] == fe::kWeapon;
  if (!held && fe::g_nodes.empty() && fe::g_bolts.empty() && fe::g_dying.empty() && fe::g_blasts.empty()) return gdl;
  const DartTextures lights = DartTexturesFor(base);
  if (!lights.beam) return gdl;
  ShredWantTextures(ctx, base, {lights.beam, lights.ring, lights.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float clock = pd::dart::g_clock60;
  const std::string me = PdGeminiName(base, 0);
  const uint32_t skin = SkinTexture(base, pd::fence::kNodeSkin);
  if (skin) ShredWantTextures(ctx, base, {skin, skin, skin});  // (it takes three)
  if (held && player == pd::player::Player(base, 0)) {
    FencePoseGun(ctx, base, player);
    DartNoteGun(base, player);
    if (fe::g_preview.on) {  // which nodes the next one would join: a faint line, and a spark at the spot
      const rico::Vec spot = FenceVec(fe::g_preview.at);
      std::vector<std::vector<rico::Vec>> joins;
      for (const auto& j : fe::g_preview.joins) {
        const rico::Vec from = FenceVec(j);
        joins.push_back(DartLightning([&](float t) { return from + (spot - from) * t; }, 12, 0, 1, 0.5f, 8.0f, uint32_t(clock / 8.0f)));
      }
      gdl = DartBeams(ctx, base, gdl, lights.beam, camera, joins, fe::g_look.own, 0.45f, 0.35f);
      gdl = DartDraw(ctx, base, gdl, lights.ring, DartColour(fe::g_look.own, 0.5f), {FenceRing(FenceVec(fe::g_preview.foot), FenceVec(fe::g_preview.up), 20.0f + 3.0f * std::sin(clock * 0.2f))});
    }
  }
  for (const fe::Fence& f : fe::g_fences) {
    gdl = FenceDraw(ctx, base, gdl, lights, camera, f, 1.0f + f.flash60 / 8.0f, clock);
  }
  for (const fe::Dying& d : fe::g_dying) {
    const float t = d.age60 / fe::kDying60;
    gdl = FenceDraw(ctx, base, gdl, lights, camera, d.fence, 3.0f * (1.0f - t), clock * 2.0f);
  }
  for (const fe::Node& n : fe::g_nodes) {
    const bool against = n.owner != me && FenceStops(ctx, base, n.owner, me);
    const uint32_t rgb = against ? fe::g_look.against : fe::g_look.own;
    const float t = n.flight60 > 0.0f ? std::min(1.0f, n.age60 / n.flight60) : 1.0f;
    const rico::Vec way = FenceVec(n.up), from = FenceVec(n.from), foot = from + (FenceVec(n.foot) - from) * t;
    const float raised = std::clamp((n.age60 - n.flight60) / fe::kRise60, 0.0f, 1.0f);
    const rico::Vec at = foot + way * (n.stuck() ? fe::kLid + (fe::kTall - fe::kLid) * raised : 4.0f);  // its tip; in flight its middle
    if (!n.stuck()) gdl = DartBeams(ctx, base, gdl, lights.beam, camera, {{at - pd::shredder::Unit(FenceVec(n.foot) - from) * 60.0f, at}}, rgb, 1.4f, 0.9f);
    // (Just fired and still in front of the eye it would fill the screen: then only its trail is drawn.)
    if (skin && (n.stuck() || rico::Length(at - camera) > 150.0f)) gdl = DartDraw(ctx, base, gdl, skin, 0xFFFFFFFFu, FenceNodeShape(foot, way, camera, raised));
    if (n.stuck()) {  // short arcs lick round it: it is live
      const uint32_t shape = uint32_t(n.id) * 131u + uint32_t(clock / 5.0f);
      std::vector<std::vector<rico::Vec>> licks;
      for (uint32_t k = 0; k < 2; ++k) {
        rico::Vec to = PsgWay(shape, k);
        if (rico::Dot(to, way) < 0.0f) to = to * -1.0f;
        to = at + to * (10.0f + 14.0f * pd::dart::Noise(shape, k, 5u));
        licks.push_back(DartLightning([&](float t) { return at + (to - at) * t; }, 5, 0, 1, 0.5f, 7.0f, shape + k));
      }
      gdl = DartBeams(ctx, base, gdl, lights.beam, camera, licks, rgb, 0.35f, 0.8f);
    }
    const float beat = 0.85f + 0.15f * std::sin(clock * 0.3f + float(n.id));
    const rico::Vec tip = at, lamp = foot + way * (fe::kLid + 0.6f);
    if (rico::Dot(camera - lamp, way) > 0.0f) gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, 0.8f), {DartBillboard(lamp, camera, 12.0f * beat)});
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, 0.9f), {DartBillboard(tip, camera, 11.0f * beat, clock * 0.05f)});
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, 0.9f), {DartBillboard(tip, camera, 5.0f * beat, clock * -0.07f)});
  }
  for (const fe::Blast& b : fe::g_blasts) gdl = FenceDrawBlast(ctx, base, gdl, lights, camera, b, clock);
  for (const fe::Bolt& b : fe::g_bolts) {
    const float left = 1.0f - b.age60 / fe::kBolt60;
    const uint32_t rgb = b.against_us ? fe::g_look.against : fe::g_look.own;
    const rico::Vec from = FenceVec(b.a), to = FenceVec(b.b);
    if (rico::Length(to - from) > 1.0f) {
      const uint32_t shape = b.seed + uint32_t(clock / 3.0f);
      const int points = std::clamp(int(rico::Length(to - from) / 22.0f), 4, 24);
      std::vector<std::vector<rico::Vec>> lines;
      for (int k = 0; k < 3; ++k) lines.push_back(DartLightning([&](float t) { return from + (to - from) * t; }, points, k, 3, 5.0f, 34.0f, shape + 50u * uint32_t(k)));
      gdl = DartBeams(ctx, base, gdl, lights.beam, camera, lines, rgb, 2.2f * left + 0.3f, left);
    }
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, left), {DartBillboard(to, camera, 55.0f * (1.3f - left * 0.5f), float(b.seed % 63u) * 0.1f)});
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, left), {DartBillboard(to, camera, 26.0f * left, 0.4f)});
  }
  return gdl;
}

// ---- The Scorpion (pd_scorpion.h) ---------------------------------------------------------------------
REXCVAR_DEFINE_DOUBLE(pd_scorp_damage, 0.3, "PerfectDark", "Scorpion: one missile's damage, on the scale of pd_xbow_damage");
REXCVAR_DEFINE_INT32(pd_scorp_blast_radius, 120, "PerfectDark", "Scorpion: how far a blast reaches at once, units");
REXCVAR_DEFINE_INT32(pd_scorp_damage_radius, 220, "PerfectDark", "Scorpion: how far it reaches in all, units");
REXCVAR_DEFINE_INT32(pd_scorp_speed, 1300, "PerfectDark", "Scorpion: how fast a missile flies, units a second");
REXCVAR_DEFINE_INT32(pd_scorp_turn, 120, "PerfectDark", "Scorpion: how fast a seeking missile turns, degrees a second");
REXCVAR_DEFINE_INT32(pd_scorp_turn_guided, 200, "PerfectDark", "Scorpion: how fast a guided missile turns, degrees a second");
REXCVAR_DEFINE_INT32(pd_scorp_cone, 35, "PerfectDark", "Scorpion: enemies this near the sight are sought, degrees");
REXCVAR_DEFINE_INT32(pd_scorp_range, 3000, "PerfectDark", "Scorpion: and this near, units");
REXCVAR_DEFINE_DOUBLE(pd_scorp_life, 5.0, "PerfectDark", "Scorpion: a missile explodes after this many seconds");
REXCVAR_DEFINE_DOUBLE(pd_scorp_wait, 1.0, "PerfectDark", "Scorpion: seconds between two salvos");
REXCVAR_DEFINE_INT32(pd_scorp_clip, 2, "PerfectDark", "Scorpion: its clip, packs of three missiles");
REXCVAR_DEFINE_INT32(pd_scorp_max_ammo, 8, "PerfectDark", "Scorpion: the most packs a player carries, the clip's included");
REXCVAR_DEFINE_INT32(pd_scorp_pickup_packs, 2, "PerfectDark", "Scorpion: packs in a pickup");
REXCVAR_DEFINE_STRING(pd_scorp_colour, "#7CFF4A", "PerfectDark", "Scorpion: the colour of its lights and brackets, Seeker Salvo (a name or #RRGGBB)");
REXCVAR_DEFINE_STRING(pd_scorp_guided_colour, "#4AB4FF", "PerfectDark", "Scorpion: the colour of its lights, Guided Salvo (a name or #RRGGBB)");

namespace {
// Where the mouth of prong `i` of the gun in the hands is: one up, two below, as sc::Corner has them.
rico::Vec ScorpProng(int i) {
  namespace sc = pd::scorpion;
  const float a = float(i) * 120.0f * sc::kDegree;
  return PhantomGunPoint(sc::kMiddleX + sc::kTubesOut * std::sin(a), sc::kTubesHigh + sc::kTubesOut * std::cos(a), sc::kTubesEnd);
}

bool scorp_hosting = false;
pd::scorpion::Rules scorp_sent;
uint32_t scorp_poll_frames = 0;

pd::scorpion::Rules PdScorpOwnRules() {
  pd::scorpion::Rules r;
  r.damage = float(std::clamp(REXCVAR_GET(pd_scorp_damage), 0.0, 10.0));
  r.blast_radius = std::clamp(REXCVAR_GET(pd_scorp_blast_radius), 1, 1000);
  r.reach = std::clamp(REXCVAR_GET(pd_scorp_damage_radius), 1, 2000);
  r.speed = std::clamp(REXCVAR_GET(pd_scorp_speed), 50, 10000);
  r.turn = std::clamp(REXCVAR_GET(pd_scorp_turn), 0, 2000);
  r.turn_guided = std::clamp(REXCVAR_GET(pd_scorp_turn_guided), 0, 2000);
  r.cone = std::clamp(REXCVAR_GET(pd_scorp_cone), 0, 180);
  r.range = std::clamp(REXCVAR_GET(pd_scorp_range), 1, 20000);
  r.life = float(std::clamp(REXCVAR_GET(pd_scorp_life), 0.1, 60.0));
  r.wait = float(std::clamp(REXCVAR_GET(pd_scorp_wait), 0.0, 20.0));
  r.clip = std::clamp(REXCVAR_GET(pd_scorp_clip), 1, 100);
  r.carry_most = std::max(r.clip, std::clamp(REXCVAR_GET(pd_scorp_max_ammo), 1, 1000));
  r.pickup_packs = std::clamp(REXCVAR_GET(pd_scorp_pickup_packs), 1, 1000);
  return r;
}
void PdScorpLogRules(const char* who, const pd::scorpion::Rules& r) {
  REXLOG_INFO("[scorp] {}: damage {:.2f}, blast radius {}, reach {}; speed {}, turns {} / {} (guided) a second; cone {}, range {}; lasts {:.2f} s, "
              "{:.2f} s between salvos; clip {}, carries {}, pickup {}", who, r.damage, r.blast_radius, r.reach, r.speed, r.turn, r.turn_guided,
              r.cone, r.range, r.life, r.wait, r.clip, r.carry_most, r.pickup_packs);
}

// The host sends its rules, a joined PC uses them (as PdPsgRulesFrame).
void PdScorpRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace sc = pd::scorpion;
  const sc::Rules own = PdScorpOwnRules();
  if (netplay::IsHostingSession()) {
    if (!scorp_hosting || own != scorp_sent) {
      const std::vector<uint8_t> blob = sc::EncodeBlob(own);
      netplay::SetHostBlob(sc::kBlobKey, blob.data(), blob.size());
      PdScorpLogRules("hosting: rules sent to the joined PCs", own);
      scorp_hosting = true;
      scorp_sent = own;
    }
    sc::g_rules = own;
    return;
  }
  scorp_hosting = false;
  if (!netplay::IsJoinedSession()) {
    sc::g_rules = own;
    return;
  }
  if (++scorp_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  sc::Rules host;
  const bool heard = netplay::LatestHostBlob(sc::kBlobKey, &blob) && sc::DecodeBlob(blob.data, &host);
  if (host != sc::g_rules) PdScorpLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  sc::g_rules = host;
}
}  // namespace

// Each frame (game thread, PdNoteGameFrame): the rules.
void PdScorpFrame(uint8_t* base) {
  const uint32_t colours[2] = {pd::custom::ParseTint(REXCVAR_GET(pd_scorp_colour)), pd::custom::ParseTint(REXCVAR_GET(pd_scorp_guided_colour))};
  for (int i = 0; i < 2; ++i) pd::scorpion::g_look.colour[i] = colours[i] == pd::custom::kNoTint ? 0xFFFFFF : colours[i];
  PdScorpRulesFrame();
  if (!pd::custom::g_installed) return;
  pd::scorpion::ApplyCapacity(base);
  pd::scorpion::InstallOwnRow(base);
}

// The player's trigger (0x820F4190, after the Thunder Fence's), as PdPsgTrigger.
uint32_t PdScorpTrigger(uint8_t* base, uint32_t trigger) {
  namespace sc = pd::scorpion;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, kGVarsCurrentPlayer);
  if (!player || player != pl::Player(base, 0) || GuestU32(base, kGVarsMpRunning) == 0) return trigger;
  if (base[player + pd::custom::kPlayerWeapon] != sc::kWeapon || GuestU32(base, player + kPlayerIsDead) != 0 || pd::dart::HoldsFire()) {
    sc::g_trigger.was = true;  // a trigger still held when the gun comes back doesn't count
    return trigger;
  }
  const uint32_t hand = player + pd::custom::kPlayerHands;
  const bool guided = (base[hand + pd::psg::kHandFunction] & 1) != 0;
  const int packs = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  const bool idle = pl::LoadU32(base, hand + pd::psg::kHandState) == 0;
  return sc::Press(sc::g_trigger, trigger != 0, guided, packs, idle) ? 1 : 0;
}

namespace {
void PdScorpSend(PPCContext& ctx, uint8_t* base, pd::scorpion::Message m) {
  namespace sc = pd::scorpion;
  m.from = PdGeminiName(base, 0);
  m.number = sc::g_next_message++;
  if (m.kind == sc::kFired) m.id = m.number;
  const std::vector<uint8_t> data = sc::Encode(m);
  pd::netmsg::Send(ctx, base, sc::kChannel, data.data(), data.size());
  if (m.kind != sc::kWhere) sc::g_inbox.push_back(m);
}

// The enemies fighter `n` could seek from `eye` along `dir`: in the cone, near enough, in clear sight.
// Nobody cloaked, and no teammate.
std::vector<pd::scorpion::Candidate> ScorpCandidates(PPCContext& ctx, uint8_t* base, int n, pd::player::Vec eye, pd::player::Vec dir) {
  namespace sc = pd::scorpion;
  std::vector<sc::Candidate> found;
  const uint32_t me = PdGeminiChr(base, PdGeminiName(base, n));
  for (int i = 0; i < 16; ++i) {
    const std::string who = PdGeminiName(base, i);
    pd::player::Vec chest;
    if (i == n || !PdPhantomAlive(base, i) || !PdGeminiChest(base, who, &chest)) continue;
    const pd::player::Vec to = sc::Sub(chest, eye);
    const float angle = std::acos(std::clamp(sc::Dot(sc::Unit(to), dir), -1.0f, 1.0f));
    if (sc::Length(to) > float(sc::g_rules.range) || angle > float(sc::g_rules.cone) * sc::kDegree) continue;
    const uint32_t chr = PdGeminiChr(base, who);
    const bool cloaked = (pd::player::LoadU32(base, chr + pd::cham::kChrHidden) & pd::cham::kChrHiddenCloaked) != 0;
    if (cloaked || !SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, me, chr)) continue;
    if (!PdDartWall(ctx, base, eye, chest)) found.push_back({who, angle});
  }
  return found;
}

// The point under the sight: the first body, wall or object from `eye` along `dir`.
pd::player::Vec ScorpAimPoint(PPCContext& ctx, uint8_t* base, rico::Vec eye, rico::Vec dir, uint32_t skip_chr) {
  pd::shredder::Bolt line;
  line.dir = dir;
  ShredNextSurface(ctx, base, line, eye, -1);
  float reach = line.to_go, along = 0.0f;
  if (FirstChr(base, eye, eye + dir * reach, skip_chr, &along)) reach *= along;
  const rico::Vec at = eye + dir * reach;
  return {at.x, at.y, at.z};
}

// Fighter `n` fires a salvo from `eye` along `dir`.
void PdScorpLaunch(PPCContext& ctx, uint8_t* base, int n, rico::Vec eye, rico::Vec dir, bool guided) {
  namespace sc = pd::scorpion;
  sc::Message m;
  m.kind = sc::kFired;
  m.value = guided ? 1 : 0;
  m.owner = PdGeminiName(base, n);
  const pd::player::Vec from{eye.x, eye.y, eye.z}, way{dir.x, dir.y, dir.z};
  m.points = {from, way, guided ? ScorpAimPoint(ctx, base, eye, dir, PdGeminiChr(base, m.owner)) : from};
  if (!guided) m.names = sc::Share(ScorpCandidates(ctx, base, n, from, way));
  m.names.resize(sc::kMissiles);
  PdScorpSend(ctx, base, m);
}

// What this PC's player asked for with the trigger.
void PdScorpOrder(PPCContext& ctx, uint8_t* base, pd::scorpion::Order order) {
  namespace sc = pd::scorpion;
  namespace pl = pd::player;
  if (order == sc::kNothing || !PdPhantomAlive(base, 0)) return;
  const uint32_t me = pl::Player(base, 0), clip = me + pd::custom::kPlayerHands + pd::psg::kHandLoadedAmmo;
  const int packs = int32_t(pl::LoadU32(base, clip));
  if (packs <= 0) return;
  pl::StoreU32(base, clip, uint32_t(packs - 1));
  sc::g_trigger.wait60 = sc::g_rules.wait * 60.0f;
  sc::g_gun.kick60 = sc::kKick60;
  PdScorpLaunch(ctx, base, 0, RicoLoadVec(base, me + rico::kPlayerCamera), PdPlayerAim(ctx, base, me), order == sc::kFireGuided);
}

// One of the game's own explosions at `at`, for `owner`'s credit (as PdPhantomExplode, which takes the
// rooms from a prop). It is sent on to the other PCs. False: no room for another one now, or `at` is in no room.
bool ScorpExplode(PPCContext& ctx, uint8_t* base, const std::string& owner, pd::player::Vec at) {
  namespace pl = pd::player;
  const int n = PdGeminiNumber(base, owner);
  if (n < 0) return false;
  int16_t rooms[8];
  {
    const RicoScratch s(ctx);
    const uint32_t list = RicoSafeRooms(base, s, RicoRoomsAt(ctx, base, s, {at.x, at.y, at.z}));
    for (uint32_t i = 0; i < 8; ++i) rooms[i] = pl::LoadS16(base, list + i * 2);
  }
  if (rooms[0] < 0) return false;
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  pl::StoreVec(base, scratch, at);
  for (uint32_t i = 0; i < 8; ++i) pl::StoreS16(base, scratch + 16 + i * 2, rooms[i]);
  pl::StoreS16(base, scratch + 32, -1);
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  call.r3.u64 = 0;
  call.r4.u64 = scratch;
  call.r5.u64 = scratch + 16;
  call.r6.u64 = pd::scorpion::kOwnType;
  call.r7.u64 = uint64_t(int64_t(pd::chr::ChrIndexOfMpNumber(base, n)));
  call.r8.u64 = 0;
  call.r9.s64 = kPhantomNoSource;
  call.r10.u64 = 0;
  sub_8214A048(call, base);  // explosion_create_complex
  return call.r3.u32 != 0;
}

// The missiles of a fighter this PC runs, after they flew a frame: what did they hit?
void PdScorpHits(PPCContext& ctx, uint8_t* base, pd::scorpion::Salvo& salvo) {
  namespace sc = pd::scorpion;
  const int owner = PdGeminiNumber(base, salvo.owner);
  for (int i = 0; i < sc::kMissiles; ++i) {
    sc::Missile& m = salvo.m[i];
    if (!m.flying) continue;
    const char* what = nullptr;
    pd::player::Vec at = m.at;
    const float step = sc::Length(sc::Sub(m.at, m.was));
    pd::shredder::Bolt line;
    line.dir = {m.dir.x, m.dir.y, m.dir.z};
    ShredNextSurface(ctx, base, line, {m.was.x, m.was.y, m.was.z}, -1);
    const float free = line.wall ? std::max(0.0f, line.to_go - sc::kMissileRadius) : 1.0e6f;
    if (free <= step) {  // (the blast stands a little off the wall, so that it is in the room)
      what = "a wall";
      at = sc::Add(m.was, m.dir, free);
    }
    for (int n = 0; n < 16; ++n) {
      if (n == owner || PsgAway(base, n, m.was, at) > sc::kMissileRadius + rico::kPlayerRadius) continue;
      what = "a body";
      break;
    }
    if (!what && salvo.age60 >= sc::g_rules.life * 60.0f) what = "its time was up";
    if (!what) continue;
    m.flying = false;  // (its message only comes with the next inbox)
    sc::Message b;
    b.kind = sc::kBlown;
    b.owner = salvo.owner;
    b.id = salvo.id;
    b.value = uint8_t(i);
    b.points = {at};
    PdScorpSend(ctx, base, b);
    sc::g_blasts.push_back({salvo.owner, at, 0});
  }
}

// The blasts of the fighters this PC runs.
void PdScorpBlasts(PPCContext& ctx, uint8_t* base) {
  namespace sc = pd::scorpion;
  std::vector<sc::Blast> blasts;
  blasts.swap(sc::g_blasts);
  for (sc::Blast& b : blasts) {
    if (PdGeminiNumber(base, b.owner) < 0 || ScorpExplode(ctx, base, b.owner, b.at)) continue;
    if (++b.tries < sc::kTriesMost) {
      sc::g_blasts.push_back(b);
      continue;
    }
    REXLOG_INFO("[scorp] no room for another explosion: {}'s burst goes without", b.owner);
    sc::Message m;
    m.kind = sc::kBurst;
    m.owner = b.owner;
    m.points = {b.at};
    PdScorpSend(ctx, base, m);
  }
}

// One message, on every PC (the sender handles its own too, except where its own missiles are).
void PdScorpHandle(PPCContext& ctx, uint8_t* base, const pd::scorpion::Message& m) {
  namespace sc = pd::scorpion;
  if (m.kind != sc::kWhere && !sc::g_seen.insert({m.from, m.number}).second) return;  // it came twice
  const auto salvo = std::find_if(sc::g_salvos.begin(), sc::g_salvos.end(), [&](const sc::Salvo& s) { return s.owner == m.owner && s.id == m.id; });
  if (m.kind == sc::kFired) {
    if (salvo != sc::g_salvos.end()) return;
    sc::Salvo s;
    s.owner = m.owner;
    s.id = m.id;
    s.guided = m.value == 1;
    s.has_goal = s.guided;
    s.heading = m.points[1];
    s.goal = m.points[2];
    // They fly from the eye, exactly along the sight, but are seen to leave the gun: ahead of the eye, to
    // the right and below.
    const pd::player::Vec eye = m.points[0], dir = sc::Unit(m.points[1]);
    const float flat = std::max(0.01f, std::hypot(dir.x, dir.z));
    const pd::player::Vec muzzle = sc::Add(sc::Add(dir, {-dir.z / flat, 0.0f, dir.x / flat}, 0.25f), {0.0f, -1.0f, 0.0f}, 0.25f);
    const bool own_gun = m.owner == PdGeminiName(base, 0) && dart_gun.known &&
                         base[pd::player::Player(base, 0) + pd::custom::kPlayerWeapon] == sc::kWeapon;
    for (int i = 0; i < sc::kMissiles; ++i) {
      sc::Missile& one = s.m[i];
      one.at = one.was = eye;
      one.off = sc::Add({muzzle.x * 60.0f, muzzle.y * 60.0f, muzzle.z * 60.0f}, sc::Corner(dir, i), 9.0f);
      if (own_gun) {  // in one's own view, exactly out of the gun's prongs
        const rico::Vec prong = ScorpProng(i) - rico::Vec{eye.x, eye.y, eye.z};
        if (rico::Length(prong) < 200.0f) one.off = {prong.x, prong.y, prong.z};
      }
      one.target = m.names[i];
      pd::player::Vec chest, to;
      const bool seeks = !one.target.empty() && PdGeminiChest(base, one.target, &chest);
      if (seeks) to = sc::Unit(sc::Sub(chest, eye));
      one.dir = sc::FirstDir(dir, i, s.guided, seeks ? &to : nullptr);
    }
    sc::g_salvos.push_back(s);
    const uint32_t launcher = pd::player::LoadU32(base, pd::custom::kWeapons + sc::kRocketLauncher * 4);
    const uint32_t rocket = launcher ? pd::player::LoadU32(base, launcher + pd::shredder::kDefPrimary) : 0;
    if (rocket) PdPlaySoundAt(ctx, base, uint16_t(pd::player::LoadS16(base, rocket + pd::shredder::kFuncSound)), sc::Add(eye, dir, 40.0f));
  } else if (m.kind == sc::kWhere) {
    if (salvo == sc::g_salvos.end() || (salvo->last_told && int16_t(m.number - salvo->last_told) <= 0)) return;  // older than what we know
    salvo->last_told = m.number;
    salvo->has_goal = (m.value & 8) != 0;
    salvo->goal = m.points[0];
    for (int i = 0; i < sc::kMissiles; ++i) {
      sc::Missile& one = salvo->m[i];
      if (!(m.value & (1 << i)) || !one.flying) continue;
      const pd::player::Vec at = m.points[1 + i * 2];
      one.off = sc::Add(one.off, sc::Sub(one.at, at));
      one.at = one.was = at;
      one.dir = sc::Unit(m.points[2 + i * 2]);
    }
  } else if (m.kind == sc::kBlown) {
    if (salvo != sc::g_salvos.end() && m.value < sc::kMissiles) salvo->m[m.value].flying = false;
  } else if (m.kind == sc::kBurst) {
    sc::g_bursts.push_back({m.points[0], 0.0f});
    PdPlaySoundAt(ctx, base, sc::kSoundBurst, m.points[0]);
    for (int n = 0; n < 16; ++n) {
      const std::string who = PdGeminiName(base, n);
      pd::player::Vec chest;
      if (!PdGeminiRuns(base, who) || !PdPhantomAlive(base, n) || !PdGeminiChest(base, who, &chest)) continue;
      const float damage = sc::BurstDamage(sc::Length(sc::Sub(chest, m.points[0])));
      if (damage <= 0.0f || PdDartWall(ctx, base, m.points[0], chest, true) || PdRiposteStopsMessage(base, m.owner, who, damage)) continue;
      PdRiposteHurt(ctx, base, who, damage, m.owner, sc::kWeapon);
    }
  }
}
}  // namespace

// The engines, on every PC: a looping sound for each salvo in the air, as PdDartCoilSounds does it. The
// game reads where it comes from at the address we give, so it moves with the missiles.
void PdScorpSounds(PPCContext& ctx, uint8_t* base) {
  namespace sc = pd::scorpion;
  namespace pl = pd::player;
  static uint32_t memory = 0;  // for each sound its handle, then its place
  static std::string heard[sc::kSoundsMost];
  constexpr uint32_t kEach = 16;
  if (!memory) {
    memory = rex::system::kernel_state()->memory()->SystemHeapAlloc(sc::kSoundsMost * kEach);
    if (!memory) return;
    std::memset(base + memory, 0, sc::kSoundsMost * kEach);
  }
  std::map<std::string, pl::Vec> flying;
  for (const sc::Salvo& s : sc::g_salvos) {
    pl::Vec sum{};
    float count = 0.0f;
    for (const sc::Missile& m : s.m) {
      if (m.flying) sum = sc::Add(sum, m.at), count += 1.0f;
    }
    if (count > 0.0f) flying[s.owner + "#" + std::to_string(s.id)] = {sum.x / count, sum.y / count, sum.z / count};
  }
  const auto call = [&](void (*function)(PPCContext&, uint8_t*), uint32_t sound) {
    const PPCContext saved = ctx;
    ctx.r1.u64 = saved.r1.u32 - 0x400;
    ctx.r3.u64 = sound;
    function(ctx, base);
    const uint32_t result = ctx.r3.u32;
    ctx = saved;
    return result;
  };
  for (uint32_t i = 0; i < sc::kSoundsMost; ++i) {
    const uint32_t handle = memory + i * kEach;
    const auto salvo = flying.find(heard[i]);
    if (salvo != flying.end()) {
      pl::StoreVec(base, handle + 4, salvo->second);
      flying.erase(salvo);
    } else if (!heard[i].empty()) {
      const uint32_t sound = pl::LoadU32(base, handle);
      if (sound && call(sub_8224E3B8, sound)) call(sub_8224E310, sound);  // still playing: stop it
      heard[i].clear();
    }
  }
  for (const auto& [salvo, at] : flying) {
    for (uint32_t i = 0; i < sc::kSoundsMost; ++i) {
      const uint32_t handle = memory + i * kEach;
      if (!heard[i].empty() || pl::LoadU32(base, handle)) continue;  // taken, or the last one is not over yet
      heard[i] = salvo;
      pl::StoreVec(base, handle + 4, at);
      const PPCContext saved = ctx;
      ctx.r1.u64 = saved.r1.u32 - 0x400;
      ctx.r3.u64 = pl::LoadU32(base, pd::dart::kSoundSystem);
      ctx.r4.u64 = sc::kSoundEngine;
      ctx.r5.u64 = handle;
      ctx.r6.u64 = handle + 4;
      ctx.r7.u64 = pl::LoadU32(base, pl::kGVars + 1196);  // the player this PC plays for
      sub_82242028(ctx, base);  // snd_start
      ctx = saved;
      break;
    }
  }
}

void PdScorpOnPacket(const pd::netmsg::Packet& p) {
  pd::scorpion::Message m;
  if (pd::scorpion::Decode(p.data, &m)) pd::scorpion::g_inbox.push_back(m);
}

// A simulant's shot, on the host (PdBotShot): the game has taken its pack, and a seeker salvo leaves.
void PdScorpBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to) {
  const int n = PdPhantomNumberOfChr(base, chr);
  const rico::Vec a{from.x, from.y, from.z}, b{to.x, to.y, to.z};
  if (n < 8 || n >= 16 || rico::Length(b - a) < 1.0f) return;
  PdScorpLaunch(ctx, base, n, a, pd::shredder::Unit(b - a), false);
}

// Once a frame on every PC (PdTestPlayerTick).
void PdScorpTick(PPCContext& ctx, uint8_t* base) {
  namespace sc = pd::scorpion;
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) sc::Reset();  // a new level
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) return;
  const float dt60 = pd::phantom::g_dt60;
  sc::g_trigger.wait60 = std::max(0.0f, sc::g_trigger.wait60 - dt60);

  const uint32_t me = pl::Player(base, 0);
  const bool holds = me && base[me + pd::custom::kPlayerWeapon] == sc::kWeapon && PdPhantomAlive(base, 0);
  const bool guides = holds && (base[me + pd::custom::kPlayerHands + pd::psg::kHandFunction] & 1);
  const std::string name = PdGeminiName(base, 0);

  for (sc::Salvo& s : sc::g_salvos) {
    const bool ours = PdGeminiRuns(base, s.owner);
    s.age60 += dt60;
    if (ours && s.guided && s.Flying()) {  // its shooter steers for as long as they hold the gun in this function
      s.has_goal = guides && s.owner == name;
      if (s.has_goal) s.goal = ScorpAimPoint(ctx, base, RicoLoadVec(base, me + rico::kPlayerCamera), PdPlayerAim(ctx, base, me), PdGeminiChr(base, name));
    }
    for (int i = 0; i < sc::kMissiles; ++i) {
      sc::Missile& m = s.m[i];
      if (m.flying) {
        pl::Vec goal{};
        bool has_goal = s.guided && s.has_goal;
        if (has_goal) goal = s.goal;
        if (!m.target.empty()) {
          has_goal = PdPhantomAlive(base, PdGeminiNumber(base, m.target)) && PdGeminiChest(base, m.target, &goal);
          // A missile that has flown past its target has missed: it flies straight on.
          if (has_goal && sc::Dot(sc::Sub(goal, m.at), m.dir) < 0.0f) has_goal = false;
          if (!has_goal) m.target.clear();
        }
        if (has_goal) goal = sc::Add(goal, sc::Corner(s.heading, i), sc::kApart);
        const bool plain = !s.guided && s.m[0].target.empty() && s.m[1].target.empty() && s.m[2].target.empty() && s.age60 < 30.0f;
        const float turn = s.age60 < sc::kFree60 ? 0.0f : float(s.guided ? sc::g_rules.turn_guided : sc::g_rules.turn);
        sc::Fly(m, dt60, has_goal ? &goal : nullptr, plain ? &s.heading : nullptr, turn);
        // (Should the message that ends it get lost.)
        if (!ours && s.age60 > (sc::g_rules.life + 1.0f) * 60.0f) m.flying = false;
      }
      sc::AgeTrail(m, dt60);
    }
    if (!ours) continue;
    PdScorpHits(ctx, base, s);
    if ((s.told60 += dt60) < sc::kTold60 || !s.Flying()) continue;
    s.told60 = 0.0f;
    sc::Message m;
    m.kind = sc::kWhere;
    m.owner = s.owner;
    m.id = s.id;
    m.value = s.has_goal ? 8 : 0;
    m.points = {s.goal};
    for (int i = 0; i < sc::kMissiles; ++i) {
      if (s.m[i].flying) m.value |= uint8_t(1 << i);
      m.points.push_back(s.m[i].at);
      m.points.push_back(s.m[i].dir);
    }
    PdScorpSend(ctx, base, m);
  }
  PdScorpBlasts(ctx, base);
  for (sc::Burst& b : sc::g_bursts) b.age60 += dt60;
  std::erase_if(sc::g_bursts, [](const sc::Burst& b) { return b.age60 >= sc::kBurst60; });
  std::erase_if(sc::g_salvos, [&](const sc::Salvo& s) {
    return PdGeminiNumber(base, s.owner) < 0 || (!s.Flying() && s.m[0].trail.empty() && s.m[1].trail.empty() && s.m[2].trail.empty());
  });

  PdScorpOrder(ctx, base, std::exchange(sc::g_trigger.order, sc::kNothing));
  std::vector<sc::Message> inbox;
  inbox.swap(sc::g_inbox);
  for (const sc::Message& m : inbox) PdScorpHandle(ctx, base, m);
  PdScorpSounds(ctx, base);

  // Whom a salvo fired now would seek: this player sees a bracket on each.
  if (frame % 3 == 0) {
    sc::g_marked.clear();
    if (holds && !guides && int32_t(pl::LoadU32(base, me + pd::custom::kPlayerHands + pd::psg::kHandLoadedAmmo)) > 0) {
      const rico::Vec eye = RicoLoadVec(base, me + rico::kPlayerCamera), dir = PdPlayerAim(ctx, base, me);
      sc::g_marked = sc::Share(ScorpCandidates(ctx, base, 0, {eye.x, eye.y, eye.z}, {dir.x, dir.y, dir.z}));
    }
  }
}

// ---- The Scorpion: drawing ------------------------------------------------------------------------------
namespace {
// A bracket round a fighter a salvo would seek: four corners, and over them a dot for each missile it gets.
uint32_t ScorpDrawBracket(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& lights, rico::Vec camera, int n, int missiles) {
  namespace sc = pd::scorpion;
  rico::Vec feet, head;
  if (!PsgBody(base, n, &feet, &head)) return gdl;
  const rico::Vec middle = (feet + head) * 0.5f;
  const float away = rico::Length(middle - camera), thin = std::max(0.8f, away / 520.0f);  // as thick on the screen from any distance
  const float high = rico::Length(head - feet) * 0.5f + 8.0f, wide = high * 0.62f, arm = high * 0.3f;
  const rico::Vec up{0.0f, 1.0f, 0.0f}, right = pd::shredder::Unit(pd::shredder::Cross(middle - camera, up));
  std::vector<std::vector<rico::Vec>> lines;
  for (const float x : {-1.0f, 1.0f}) {
    for (const float y : {-1.0f, 1.0f}) {
      const rico::Vec corner = middle + right * (wide * x) + up * (y > 0.0f ? high : 13.0f - high);  // (the lower ones above the floor)
      lines.push_back({corner - right * (arm * x), corner});
      lines.push_back({corner, corner - up * (arm * y)});
    }
  }
  gdl = DartBeams(ctx, base, gdl, lights.beam, camera, lines, sc::g_look.colour[0], thin, 0.85f);
  std::vector<ShredQuad> dots;
  for (int i = 0; i < missiles; ++i) {
    dots.push_back(DartBillboard(middle + up * (high + 6.0f * thin) + right * ((float(i) - float(missiles - 1) * 0.5f) * 8.0f * thin), camera, 5.0f * thin));
  }
  return DartDraw(ctx, base, gdl, lights.spark, DartColour(sc::g_look.colour[0], 1.0f), dots);
}

// The gun in the hands, before it is drawn: its kick, and the pack of missiles in its chamber.
void PdScorpPoseGun(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace sc = pd::scorpion;
  namespace pl = pd::player;
  sc::Gun& gun = sc::g_gun;
  const float dt60 = pd::phantom::g_dt60;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  const int packs = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  const bool reloading = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload;
  if (reloading && !gun.reloading) gun.packs_before = packs, gun.reload60 = 0.0f, gun.filled = false;
  gun.reloading = reloading;
  gun.reload60 += dt60;
  gun.kick60 = std::max(0.0f, gun.kick60 - dt60);

  // The kick: every joint, the hands' too, back towards the eye and up.
  const uint32_t def = pl::LoadU32(base, hand + pd::custom::kHandGunModel + 8), matrices = GuestU32(base, hand + 912);
  constexpr uint32_t kDefNumMatrices = 14;
  const float t = gun.kick60 / sc::kKick60, kick = t * t * (3.0f - 2.0f * t);
  if (kick > 0.0f && pd::chr::Plausible(def) && matrices) {
    for (uint32_t j = 0; j < uint32_t(pl::LoadS16(base, def + kDefNumMatrices)); ++j) {
      RicoStoreVec(base, matrices + j * 64 + 48, RicoLoadVec(base, matrices + j * 64 + 48) + rico::Vec{0.0f, 4.0f * kick, 24.0f * kick});
    }
  }

  // The pack. A reload with one still in the gun: that one stays until the hand brings the new one.
  if (reloading && packs > gun.packs_before && !gun.filled) gun.filled = true, gun.loaded60 = 0.0f;
  const bool loaded = packs > 0 && (!reloading || gun.filled || gun.reload60 < sc::kOldPack60);
  PhantomSeatCapsule(ctx, base, player, loaded, gun.loaded60);
  gun.loaded60 = loaded ? gun.loaded60 + dt60 : 0.0f;
  DartNoteGun(base, player);
}
}  // namespace

// Right after the game drew the held gun: the light of its two cells, and the flash at its three tubes.
uint32_t PdScorpGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace sc = pd::scorpion;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0) || base[player + pd::custom::kPlayerWeapon] != sc::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0 || !dart_gun.known) return gdl;
  const DartTextures lights = DartTexturesFor(base);
  if (!lights.beam) return gdl;
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float unit = dart_gun.unit, clock = pd::dart::g_clock60;
  const uint32_t hand = player + pd::custom::kPlayerHands, rgb = sc::g_look.colour[base[hand + pd::psg::kHandFunction] & 1];
  const int packs = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  std::vector<ShredQuad> cells;
  for (int k = 0; k < std::clamp(packs, 0, 2); ++k) {
    const float beat = 1.0f + 0.06f * std::sin(clock * 0.09f + float(k) * 2.0f);
    cells.push_back(DartBillboard(PhantomGunPoint(sc::kMiddleX, sc::kCellsHigh, sc::kCellsAt[k]), camera, unit * 3.6f * beat));
  }
  const PhantomTextures soft = PhantomTexturesFor(base);  // (a round glow without rays)
  if (!cells.empty() && soft.soul) gdl = DartDraw(ctx, base, gdl, soft.soul, DartColour(rgb, 0.75f), cells);

  const float flash = 1.0f - (sc::kKick60 - sc::g_gun.kick60) / sc::kFlash60;  // 1 at the shot
  if (sc::g_gun.kick60 <= 0.0f || flash <= 0.0f) return gdl;
  std::vector<ShredQuad> glow, core;
  for (int i = 0; i < 3; ++i) {  // one at each prong
    const rico::Vec at = ScorpProng(i);
    glow.push_back(DartBillboard(at, camera, unit * (7.0f + 5.0f * (1.0f - flash)), clock * 0.2f + float(i)));
    core.push_back(DartBillboard(at, camera, unit * 3.5f, clock * -0.3f));
  }
  gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, 0.9f * flash), glow);
  return DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, flash), core);
}

// The game is about to draw a part of a remastered mesh with this texture (PdHookMeshTexture): which one it gets.
// `skinned`: the mesh moves with joints, as only first-person guns' do (the gun others hold is one stiff piece).
uint32_t PdScorpGunTexture(uint32_t texture, bool skinned) {
  namespace sc = pd::scorpion;
  return texture == sc::kTexGun && skinned && sc::g_look.blue_gun ? sc::kTexGuided : texture;
}

// In the player's render (PdRenderBeams), before the gun: the brackets, the missiles and their smoke.
uint32_t PdScorpRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace sc = pd::scorpion;
  const uint32_t player = pd::player::LoadU32(base, pd::player::kGVars + 1188);
  if (!player) return gdl;
  const bool held = base[player + pd::custom::kPlayerWeapon] == sc::kWeapon;
  if (held && player == pd::player::Player(base, 0) && GuestU32(base, player + kPlayerIsDead) == 0) PdScorpPoseGun(ctx, base, player);
  if (player == pd::player::Player(base, 0)) {
    // The gun's blue texture is asked for in both functions, so that it is there when the function changes.
    const uint32_t blue = held ? SkinTexture(base, sc::kTexGuided) : 0;
    if (blue) ShredWantTextures(ctx, base, {blue, blue, blue});
    const uint32_t record = pd::player::LoadU32(base, pd::phantom::kTexManager + 2864) + sc::kTexGuided * 52;
    const bool loaded = blue && base[record + 50] == 0 && base[record + 51] == 3;
    sc::g_look.blue_gun = loaded && (base[player + pd::custom::kPlayerHands + pd::psg::kHandFunction] & 1);
  }
  if (!held && sc::g_salvos.empty() && sc::g_bursts.empty()) return gdl;
  const DartTextures lights = DartTexturesFor(base);
  const PhantomTextures smoke = PhantomTexturesFor(base);
  if (!lights.beam || !smoke.ribbon) return gdl;
  ShredWantTextures(ctx, base, {lights.beam, lights.ring, lights.spark});
  ShredWantTextures(ctx, base, {smoke.ribbon, smoke.soul, smoke.soul});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  uint32_t skins[2] = {SkinTexture(base, sc::kMissileSkins[0]), SkinTexture(base, sc::kMissileSkins[1])};
  if (!skins[1]) skins[1] = skins[0];
  if (skins[0]) ShredWantTextures(ctx, base, {skins[0], skins[1], skins[1]});
  std::vector<std::array<float, 3>> shape;
  for (const auto& ring : sc::kMissileShape) shape.push_back({ring[0], ring[1], ring[2]});
  const auto vec = [](const pd::player::Vec& v) { return rico::Vec{v.x, v.y, v.z}; };
  const float clock = pd::dart::g_clock60;
  if (held && player == pd::player::Player(base, 0)) {
    std::map<std::string, int> marked;
    for (const std::string& who : sc::g_marked) ++marked[who];
    for (const auto& [who, missiles] : marked) gdl = ScorpDrawBracket(ctx, base, gdl, lights, camera, PdGeminiNumber(base, who), missiles);
  }
  for (const sc::Burst& b : sc::g_bursts) {
    const float t = b.age60 / sc::kBurst60, left = 1.0f - t, grown = std::sqrt(t);
    const rico::Vec at = vec(b.at);
    gdl = DartDraw(ctx, base, gdl, smoke.soul, DartColour(0xFF6A18, left), {DartBillboard(at, camera, 50.0f + 90.0f * grown, t * 2.0f)});
    gdl = DartDraw(ctx, base, gdl, smoke.soul, DartColour(0xFFE9A0, left * left), {DartBillboard(at, camera, 40.0f + 40.0f * grown, -t)});
  }
  for (const sc::Salvo& s : sc::g_salvos) {
    std::vector<std::vector<RibbonPoint>> trails;
    std::vector<ShredQuad> glow, core, bodies;
    for (int i = 0; i < sc::kMissiles; ++i) {
      const sc::Missile& m = s.m[i];
      const rico::Vec at = vec(m.at) + vec(m.off);
      std::vector<RibbonPoint> trail;
      for (const sc::TrailPoint& p : m.trail) {
        const float t = p.age60 / sc::kTrail60;
        trail.push_back({vec(p.at) + rico::Vec{0.0f, t * 6.0f, 0.0f}, 4.0f + 10.0f * t, 0.55f * (1.0f - t) * PhantomNearFade(vec(p.at), camera)});
      }
      if (m.flying) trail.push_back({at, 3.0f, 0.55f * PhantomNearFade(at, camera)});
      if (trail.size() > 1) trails.push_back(trail);
      if (!m.flying) continue;
      const float beat = 0.85f + 0.15f * std::sin(clock * 0.9f + float(i) * 2.0f);
      const rico::Vec tail = at - vec(m.dir) * (sc::kMissileMiddle + 2.0f);
      for (const ShredQuad& q : LatheShape(at - vec(m.dir) * sc::kMissileMiddle, vec(m.dir), camera, shape)) bodies.push_back(q);
      glow.push_back(DartBillboard(tail, camera, 11.0f * beat, clock * 0.1f + float(i)));
      core.push_back(DartBillboard(tail, camera, 4.5f * beat, clock * -0.13f));
    }
    if (!trails.empty()) gdl = PhantomRibbons(ctx, base, gdl, smoke.ribbon, camera, 0xC8D0C8, trails);
    if (glow.empty()) continue;
    if (skins[s.guided]) gdl = DartDraw(ctx, base, gdl, skins[s.guided], 0xFFFFFFFFu, bodies);
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(sc::g_look.colour[s.guided], 0.9f), glow);
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, 0.95f), core);
  }
  return gdl;
}

// ---- The orb launcher: the "Pulsar DD-4E" (pd_pulsar.h) --------------------------------------------------
REXCVAR_DEFINE_INT32(pd_pulsar_speed, 1500, "PerfectDark", "Pulsar: how fast an orb is launched, units a second");
REXCVAR_DEFINE_DOUBLE(pd_pulsar_floats, 1.0, "PerfectDark", "Pulsar: how long an orb falls and bounces before it floats, seconds");
REXCVAR_DEFINE_DOUBLE(pd_pulsar_touch, 0.5, "PerfectDark", "Pulsar: the damage of an orb that bounces off someone (8 = full health)");
REXCVAR_DEFINE_BOOL(pd_pulsar_shootable, true, "PerfectDark", "Pulsar: any shot that hits an orb sets it off");
REXCVAR_DEFINE_DOUBLE(pd_pulsar_fuse, 2.5, "PerfectDark", "Pulsar: a Timed orb goes off this long after the shot, seconds");
REXCVAR_DEFINE_INT32(pd_pulsar_sensor, 200, "PerfectDark", "Pulsar: a floating Proximity orb goes off when an enemy or its owner is this near, units");
REXCVAR_DEFINE_DOUBLE(pd_pulsar_delay, 0.3, "PerfectDark", "Pulsar: how long after it noticed them, seconds");
REXCVAR_DEFINE_INT32(pd_pulsar_most, 3, "PerfectDark", "Pulsar: the most Proximity orbs one player has out; one more sets off the oldest");
REXCVAR_DEFINE_INT32(pd_pulsar_shards, 16, "PerfectDark", "Pulsar: how many shards an orb bursts into");
REXCVAR_DEFINE_DOUBLE(pd_pulsar_shard_damage, 1.0, "PerfectDark", "Pulsar: each shard's damage before its first bounce (8 = full health)");
REXCVAR_DEFINE_INT32(pd_pulsar_shard_loss, 35, "PerfectDark", "Pulsar: the damage each bounce takes from a shard, % of what was left");
REXCVAR_DEFINE_INT32(pd_pulsar_shard_bounces, 3, "PerfectDark", "Pulsar: how many times a shard bounces");
REXCVAR_DEFINE_DOUBLE(pd_pulsar_blast, 1.0, "PerfectDark", "Pulsar: the explosion's damage (8 = full health)");
REXCVAR_DEFINE_INT32(pd_pulsar_blast_reach, 150, "PerfectDark", "Pulsar: how far the explosion reaches, units");
REXCVAR_DEFINE_DOUBLE(pd_pulsar_wait, 0.8, "PerfectDark", "Pulsar: the time between two shots, seconds");
REXCVAR_DEFINE_INT32(pd_pulsar_clip, 4, "PerfectDark", "Pulsar: its clip, orbs");
REXCVAR_DEFINE_INT32(pd_pulsar_max_ammo, 12, "PerfectDark", "Pulsar: the most orbs a player carries, the clip's included");
REXCVAR_DEFINE_INT32(pd_pulsar_pickup_orbs, 4, "PerfectDark", "Pulsar: orbs in a pickup");

namespace {
bool pulsar_hosting = false;
pd::pulsar::Rules pulsar_sent;
uint32_t pulsar_poll_frames = 0;

pd::pulsar::Rules PdPulsarOwnRules() {
  pd::pulsar::Rules r;
  r.speed = std::clamp(REXCVAR_GET(pd_pulsar_speed), 100, 6000);
  r.floats = float(std::clamp(REXCVAR_GET(pd_pulsar_floats), 0.1, 60.0));
  r.touch = float(std::clamp(REXCVAR_GET(pd_pulsar_touch), 0.0, 500.0));
  r.shootable = REXCVAR_GET(pd_pulsar_shootable) ? 1 : 0;
  r.fuse = float(std::clamp(REXCVAR_GET(pd_pulsar_fuse), 0.1, 300.0));
  r.sensor = std::clamp(REXCVAR_GET(pd_pulsar_sensor), 1, 5000);
  r.delay = float(std::clamp(REXCVAR_GET(pd_pulsar_delay), 0.0, 60.0));
  r.most = std::clamp(REXCVAR_GET(pd_pulsar_most), 1, 12);
  r.shards = std::clamp(REXCVAR_GET(pd_pulsar_shards), 0, 48);
  r.shard_damage = float(std::clamp(REXCVAR_GET(pd_pulsar_shard_damage), 0.0, 500.0));
  r.shard_loss = std::clamp(REXCVAR_GET(pd_pulsar_shard_loss), 0, 100);
  r.shard_bounces = std::clamp(REXCVAR_GET(pd_pulsar_shard_bounces), 0, 30);
  r.blast = float(std::clamp(REXCVAR_GET(pd_pulsar_blast), 0.0, 500.0));
  r.blast_reach = std::clamp(REXCVAR_GET(pd_pulsar_blast_reach), 1, 5000);
  r.wait = float(std::clamp(REXCVAR_GET(pd_pulsar_wait), 0.1, 60.0));
  r.clip = std::clamp(REXCVAR_GET(pd_pulsar_clip), 1, 100);
  r.carry_most = std::max(r.clip, std::clamp(REXCVAR_GET(pd_pulsar_max_ammo), 1, 1000));
  r.pickup_orbs = std::clamp(REXCVAR_GET(pd_pulsar_pickup_orbs), 1, 1000);
  return r;
}
void PdPulsarLogRules(const char* who, const pd::pulsar::Rules& r) {
  REXLOG_INFO("[pulsar] {}: speed {}, floats after {:.2f} s, touch {:.2f}, can be shot {}; fuse {:.2f} s; sensor {}, delay {:.2f} s, most {}; "
              "{} shards of {:.2f}, loss {}%, {} bounces; blast {:.2f} within {}; wait {:.2f} s, clip {}, carries {}, pickup {}", who, r.speed,
              r.floats, r.touch, r.shootable, r.fuse, r.sensor, r.delay, r.most, r.shards, r.shard_damage, r.shard_loss, r.shard_bounces,
              r.blast, r.blast_reach, r.wait, r.clip, r.carry_most, r.pickup_orbs);
}

// The host sends its rules, a joined PC uses them (as PdPsgRulesFrame).
void PdPulsarRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace pu = pd::pulsar;
  const pu::Rules own = PdPulsarOwnRules();
  if (netplay::IsHostingSession()) {
    if (!pulsar_hosting || own != pulsar_sent) {
      const std::vector<uint8_t> blob = pu::EncodeBlob(own);
      netplay::SetHostBlob(pu::kBlobKey, blob.data(), blob.size());
      PdPulsarLogRules("hosting: rules sent to the joined PCs", own);
      pulsar_hosting = true;
      pulsar_sent = own;
    }
    pu::g_rules = own;
    return;
  }
  pulsar_hosting = false;
  if (!netplay::IsJoinedSession()) {
    pu::g_rules = own;
    return;
  }
  if (++pulsar_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  pu::Rules host;
  const bool heard = netplay::LatestHostBlob(pu::kBlobKey, &blob) && pu::DecodeBlob(blob.data, &host);
  if (host != pu::g_rules) PdPulsarLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  pu::g_rules = host;
}

pd::player::Vec PulsarGuest(rico::Vec v) { return {v.x, v.y, v.z}; }
rico::Vec PulsarVec(const pd::player::Vec& v) { return {v.x, v.y, v.z}; }
}  // namespace

// Each frame (game thread, PdNoteGameFrame): the rules.
void PdPulsarFrame(uint8_t* base) {
  PdPulsarRulesFrame();
  if (!pd::custom::g_installed) return;
  pd::pulsar::ApplyCapacity(base);
  pd::pulsar::InstallBlast(base);
}

// The player's trigger (0x820F4190, after the Thunder Fence's), as PdPsgTrigger.
uint32_t PdPulsarTrigger(uint8_t* base, uint32_t trigger) {
  namespace pu = pd::pulsar;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, kGVarsCurrentPlayer);
  if (!player || player != pl::Player(base, 0) || GuestU32(base, kGVarsMpRunning) == 0) return trigger;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  if (base[player + pd::custom::kPlayerWeapon] != pu::kWeapon || GuestU32(base, player + kPlayerIsDead) != 0 || pd::dart::HoldsFire()) {
    pu::g_trigger.was = pu::g_trigger.blocked = true;  // a trigger still held when the gun comes back doesn't count
    return trigger;
  }
  const int orbs = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  const bool idle = pl::LoadU32(base, hand + pd::psg::kHandState) == 0;
  return pu::Press(pu::g_trigger, trigger != 0, orbs, idle) ? 1 : 0;
}

// A shot of this PC's player (its tracer, PdHookBeamCreate) or, on the host, of a simulant (PdBotShot):
// the tick looks whether it hit an orb.
void PdPulsarNoteShot(const uint8_t* base, int n, const pd::player::Vec& from, const pd::player::Vec& to) {
  namespace pu = pd::pulsar;
  if (n < 0 || pu::g_orbs.empty() || !pu::g_rules.shootable || pu::g_shots.size() >= 64) return;
  pu::g_shots.push_back({PulsarVec(from), PulsarVec(to), PdGeminiName(base, n)});
}
void PdPulsarNoteBotShot(const uint8_t* base, uint32_t chr, const pd::player::Vec& from, const pd::player::Vec& to) {
  if (pd::chr::RunsSimulants(base)) PdPulsarNoteShot(base, PdPhantomNumberOfChr(base, chr), from, to);
}

namespace {
void PdPulsarSend(PPCContext& ctx, uint8_t* base, pd::pulsar::Message m) {
  namespace pu = pd::pulsar;
  m.from = PdGeminiName(base, 0);
  m.number = pu::g_next_message++;
  if (m.kind == pu::kFired) m.id = m.number;
  const std::vector<uint8_t> data = pu::Encode(m);
  pd::netmsg::Send(ctx, base, pu::kChannel, data.data(), data.size());
  pu::g_inbox.push_back(m);
}
// A message about orb `o`, with where it is.
void PdPulsarTell(PPCContext& ctx, uint8_t* base, pd::pulsar::Kind kind, const pd::pulsar::Orb& o, const std::string& who = "") {
  pd::pulsar::Message m;
  m.kind = kind;
  m.function = o.function;
  m.id = o.id;
  m.age60 = uint16_t(std::min(o.age60, 0xFFFF));
  m.at = o.at;
  m.speed = o.speed;
  m.rise_to = o.rise_to;
  m.owner = o.owner;
  m.who = who;
  PdPulsarSend(ctx, base, m);
}

// The first surface between two points: what one sees, what one walks into, doors and objects.
bool PulsarWall(PPCContext& ctx, uint8_t* base, rico::Vec from, rico::Vec to, rico::Vec* at, rico::Vec* normal) {
  const RicoScratch s(ctx);
  int16_t room;
  bool found = RicoFindWallVisible(ctx, base, s, from, to, RicoRoomsAt(ctx, base, s, from), at, normal, &room);
  // (The visible search follows the line past its end: only what is before it counts.)
  if (found && rico::Length(*at - from) > rico::Length(to - from)) found = false;
  rico::Vec other, other_normal;
  if (RicoFindWall(ctx, base, s, from, found ? *at : to, RicoRoomsAt(ctx, base, s, from), &other, &other_normal,
                   rico::kCdTypeWalls | rico::kCdTypeProps)) {
    *at = other;
    *normal = other_normal;
    found = true;
  }
  if (GlassBetween(base, from, found ? *at : to, &other, &other_normal)) {
    *at = other;
    *normal = other_normal;
    found = true;
  }
  return found;
}

// `owner` launches an orb from `eye` along `dir`.
void PdPulsarLaunch(PPCContext& ctx, uint8_t* base, const std::string& owner, rico::Vec eye, rico::Vec dir, uint8_t function) {
  namespace pu = pd::pulsar;
  constexpr float kAhead = 45.0f;  // it starts this far in front of the eye, or short of a wall
  rico::Vec wall, normal;
  const bool near_wall = PulsarWall(ctx, base, eye, eye + dir * (kAhead + pu::kRadius), &wall, &normal);
  pu::Message m;
  m.kind = pu::kFired;
  m.function = function;
  m.owner = owner;
  m.at = eye + dir * (near_wall ? std::max(0.0f, rico::Length(wall - eye) - pu::kRadius) : kAhead);
  m.speed = dir * float(pu::g_rules.speed);
  PdPulsarSend(ctx, base, m);
}

// How high an orb at `at` should hang: at chest height above the floor, but not in the ceiling.
float PdPulsarRise(PPCContext& ctx, uint8_t* base, rico::Vec at) {
  namespace pu = pd::pulsar;
  rico::Vec floor, roof, normal;
  if (!PulsarWall(ctx, base, at, at - rico::Vec{0.0f, pu::kChest, 0.0f}, &floor, &normal)) return at.y;
  const float want = floor.y + pu::kChest;
  if (!PulsarWall(ctx, base, at, rico::Vec{at.x, want + 40.0f, at.z}, &roof, &normal)) return want;
  return std::max(at.y, std::min(want, (floor.y + roof.y) * 0.5f));  // a low ceiling: halfway
}

// The explosion of an orb: a real one, so the game shows it, hurts with it and sends it to the others.
// The game has room for six at once; without one the shards fly all the same.
// (`row`: which of the game's explosions.)
bool PulsarExplosion(PPCContext& ctx, uint8_t* base, rico::Vec at, int owner, uint32_t row) {
  const RicoScratch s(ctx);
  const uint32_t rooms = RicoRoomsAt(ctx, base, s, at);
  if (!RicoValidRoom(base, pd::player::LoadS16(base, rooms))) return false;
  const uint32_t scratch = ctx.r1.u32 - 0x400;
  uint16_t list[8];
  for (uint32_t i = 0; i < 8; ++i) list[i] = uint16_t(pd::player::LoadS16(base, rooms + i * 2));
  RicoStoreVec(base, scratch, at);
  bool ended = false;
  for (uint32_t i = 0; i < 8; ++i) {
    ended = ended || int16_t(list[i]) < 0;
    pd::player::StoreS16(base, scratch + 16 + i * 2, ended ? int16_t(-1) : int16_t(list[i]));
  }
  pd::player::StoreS16(base, scratch + 32, -1);
  PPCContext call = ctx;
  call.r1.u64 = scratch - 0x200;
  call.r3.u64 = 0;
  call.r4.u64 = scratch;
  call.r5.u64 = scratch + 16;
  call.r6.u64 = row;
  call.r7.u64 = uint64_t(int64_t(pd::chr::ChrIndexOfMpNumber(base, owner)));
  call.r8.u64 = 0;
  call.r9.u64 = uint64_t(int64_t(-2));  // it comes from no object (as kPhantomNoSource)
  call.r10.u64 = 0;
  sub_8214A048(call, base);  // explosion_create_complex
  return call.r3.u32 != 0;
}

bool PdPulsarExplode(PPCContext& ctx, uint8_t* base, rico::Vec at, int owner) { return PulsarExplosion(ctx, base, at, owner, pd::pulsar::kBlastRow); }

// An orb goes off, on every PC: the flash and the shards. Its owner's PC makes the explosion, and its
// shards are the ones that hurt.
void PdPulsarBurst(PPCContext& ctx, uint8_t* base, const pd::pulsar::Orb& o) {
  namespace pu = pd::pulsar;
  namespace sh = pd::shredder;
  const bool ours = PdGeminiRuns(base, o.owner);
  const uint32_t seed = uint32_t(o.id) * 7919u + 1u;
  pu::g_flashes.push_back({o.at, o.function, seed, 0.0f});
  if (ours && pu::g_rules.blast > 0.0f) PdPulsarExplode(ctx, base, o.at, PdGeminiNumber(base, o.owner));
  const uint32_t chr = PdGeminiChr(base, o.owner);
  for (int i = 0; i < pu::g_rules.shards && sh::g_bolts.size() < sh::kBoltsMost; ++i) {
    sh::Bolt b;
    b.shard = true;
    b.weapon = pu::kWeapon;
    b.function = o.function;
    b.skin = uint8_t(o.function + 1);
    b.damage = pu::g_rules.shard_damage;
    b.loss = pu::g_rules.shard_loss;
    b.most_bounces = pu::g_rules.shard_bounces;
    b.deals_damage = ours;
    b.shooter = chr ? pd::chr::PropOfChr(base, chr) : 0;
    b.dir = pu::ShardDirection(seed, i, pu::g_rules.shards);
    ShredNextSurface(ctx, base, b, o.at, -1);
    b.path.push_back(o.at);
    sh::g_bolts.push_back(std::move(b));
  }
}

// Where an orb is drawn: between two steps, and gliding to its place after a correction.
rico::Vec PulsarShown(const pd::pulsar::Orb& o) { return o.at + o.speed * (pd::pulsar::g_part60 / 60.0f) + o.shown_off; }

// One message, on every PC (the sender handles its own too).
void PdPulsarHandle(PPCContext& ctx, uint8_t* base, const pd::pulsar::Message& m) {
  namespace pu = pd::pulsar;
  if (!pu::g_seen.insert({m.from, m.number}).second) return;  // it came twice
  if (m.kind == pu::kFired) {
    pu::Orb o;
    o.owner = m.owner;
    o.id = m.id;
    o.function = m.function;
    o.at = m.at;
    o.speed = m.speed;
    const float across = std::max(0.01f, std::hypot(m.speed.x, m.speed.z));
    o.shown_off = {-m.speed.z / across * 14.0f, -14.0f, m.speed.x / across * 14.0f};  // from the gun, not from the eye
    pu::g_orbs.push_back(o);
    pu::g_shots_lit.push_back({m.owner, m.at, m.function, 0.0f});
    // The Devastator's thump, and the hum of the orb waking up.
    const uint32_t launcher = pd::player::LoadU32(base, pd::custom::kWeapons + pd::fence::kDevastator * 4u);
    const uint32_t thump = launcher ? pd::player::LoadU32(base, launcher + pd::drone::kDefPrimary) : 0;
    if (thump) PdPlaySoundAt(ctx, base, uint16_t(pd::player::LoadS16(base, thump + pd::drone::kFuncSound)), PulsarGuest(m.at));
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundMark, PulsarGuest(m.at));
    // One Proximity orb more than allowed: the oldest goes off.
    if (!PdGeminiRuns(base, m.owner) || m.function != pu::kProximity) return;
    int more = -pu::g_rules.most;
    for (const pu::Orb& other : pu::g_orbs) more += other.owner == m.owner && other.function == pu::kProximity;
    for (size_t i = 0; i < pu::g_orbs.size() && more > 0; ++i) {
      const pu::Orb oldest = pu::g_orbs[i];
      if (oldest.owner != m.owner || oldest.function != pu::kProximity) continue;
      PdPulsarTell(ctx, base, pu::kBurst, oldest);
      --more;
    }
    return;
  }
  pu::Orb* o = pu::Find(m.owner, m.id);
  if (!o) return;  // it has just gone off
  if (m.kind == pu::kShot) {
    if (PdGeminiRuns(base, m.owner)) PdPulsarTell(ctx, base, pu::kBurst, *o, m.who);
    return;
  }
  if (m.kind == pu::kNoticed) {
    o->triggered60 = o->age60;
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundEcho, PulsarGuest(o->at));
    return;
  }
  // The other kinds say where it is.
  const rico::Vec was = PulsarShown(*o);
  o->at = m.at;
  o->speed = m.speed;
  o->age60 = m.age60;
  o->rise_to = m.rise_to;
  o->rests = false;
  o->shown_off = {};
  o->shown_off = was - PulsarShown(*o);
  if (rico::Length(o->shown_off) > 300.0f) o->shown_off = {};
  if (m.kind == pu::kBurst) {
    const pu::Orb gone = *o;
    std::erase_if(pu::g_orbs, [&](const pu::Orb& x) { return x.id == gone.id && x.owner == gone.owner; });
    PdPulsarBurst(ctx, base, gone);
  } else if (m.kind == pu::kTouched) {
    o->touched60 = o->age60 + 20;
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundEcho, PulsarGuest(m.at));
    const uint32_t chr = PdGeminiChr(base, m.who);
    if (!chr || !PdGeminiRuns(base, m.who) || !PdPhantomAlive(base, PdGeminiNumber(base, m.who))) return;
    if (!SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, m.owner), chr)) return;
    if (!PdRiposteStopsMessage(base, m.owner, m.who, pu::g_rules.touch)) PdRiposteHurt(ctx, base, m.who, pu::g_rules.touch, m.owner, pu::kWeapon);
  }
}

// What happens to an orb whose owner this PC runs, after it moved from `was`: fighters in its way, the
// sensor, the clock. `bounced`: off a surface.
void PdPulsarDecide(PPCContext& ctx, uint8_t* base, pd::pulsar::Orb& o, rico::Vec was, int age_was, bool bounced) {
  namespace pu = pd::pulsar;
  const int floats60 = int(pu::g_rules.floats * 60.0f);
  if (!o.floating() && o.age60 >= o.touched60) {
    for (int n = 0; n < 16; ++n) {
      if (PdGeminiName(base, n) == o.owner || PsgAway(base, n, PulsarGuest(was), PulsarGuest(o.at)) > rico::kPlayerRadius + pu::kRadius) continue;
      rico::Vec feet, head;
      if (!PsgBody(base, n, &feet, &head)) continue;
      pu::BounceOff(o, feet);
      PdPulsarTell(ctx, base, pu::kTouched, o, PdGeminiName(base, n));
      return;
    }
  }
  const auto passed = [&](int age) { return age_was < age && o.age60 >= age; };
  if (passed(floats60) || passed(floats60 + pu::kSettle60)) {
    o.rise_to = PdPulsarRise(ctx, base, o.at);
    PdPulsarTell(ctx, base, pu::kMoves, o);
  } else if (bounced) {
    PdPulsarTell(ctx, base, pu::kMoves, o);
  }
  if (o.function == pu::kTimed) {
    if (o.age60 >= int(pu::g_rules.fuse * 60.0f)) PdPulsarTell(ctx, base, pu::kBurst, o);
    return;
  }
  if (o.triggered60 >= 0) {
    if (o.age60 - o.triggered60 >= int(pu::g_rules.delay * 60.0f)) PdPulsarTell(ctx, base, pu::kBurst, o);
    return;
  }
  if (!o.floating()) return;
  for (int n = 0; n < 16; ++n) {
    const std::string who = PdGeminiName(base, n);
    pd::player::Vec chest;
    if (PsgAway(base, n, PulsarGuest(o.at), PulsarGuest(o.at)) > float(pu::g_rules.sensor) || !PdGeminiChest(base, who, &chest)) continue;
    // Its owner too, as with a proximity mine, but not their teammates.
    if (who != o.owner && !SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, o.owner), PdGeminiChr(base, who))) continue;
    if (PdDartWall(ctx, base, PulsarGuest(o.at), chest, true)) continue;
    o.triggered60 = o.age60;
    PdPulsarTell(ctx, base, pu::kNoticed, o, who);
    return;
  }
}
}  // namespace

void PdPulsarOnPacket(const pd::netmsg::Packet& p) {
  pd::pulsar::Message m;
  if (pd::pulsar::Decode(p.data, &m)) pd::pulsar::g_inbox.push_back(m);
}

// A simulant's shot, on the host (PdBotShot): it launches an orb, a little upwards, so that it comes
// down where the simulant aimed.
void PdPulsarBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to) {
  namespace pu = pd::pulsar;
  const int n = PdPhantomNumberOfChr(base, chr);
  const rico::Vec a = PulsarVec(from), way = PulsarVec(to) - a;
  const float distance = rico::Length(way);
  if (n < 8 || n >= 16 || distance < 1.0f) return;
  const float flight = std::min(distance / float(pu::g_rules.speed), pu::g_rules.floats);
  const rico::Vec up{0.0f, 0.5f * pu::kGravity * flight / float(pu::g_rules.speed), 0.0f};
  PdPulsarLaunch(ctx, base, PdGeminiName(base, n), a, pd::shredder::Unit(way * (1.0f / distance) + up), pu::kTimed);
}

// Once a frame on every PC (PdTestPlayerTick).
void PdPulsarTick(PPCContext& ctx, uint8_t* base) {
  namespace pu = pd::pulsar;
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) pu::Reset();  // a new level
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) return;
  const float dt60 = pd::phantom::g_dt60;
  pu::g_trigger.wait60 = std::max(0.0f, pu::g_trigger.wait60 - dt60);
  for (pu::Flash& f : pu::g_flashes) f.age60 += dt60;
  std::erase_if(pu::g_flashes, [](const pu::Flash& f) { return f.age60 >= pu::kFlash60; });
  for (pu::Lit& l : pu::g_shots_lit) l.age60 += dt60;
  std::erase_if(pu::g_shots_lit, [](const pu::Lit& l) { return l.age60 >= pu::kLit60; });
  std::erase_if(pu::g_orbs, [&](const pu::Orb& o) { return PdGeminiNumber(base, o.owner) < 0; });  // its owner left the match

  // This PC's player fires.
  if (std::exchange(pu::g_trigger.order, false) && PdPhantomAlive(base, 0)) {
    const uint32_t me = pl::Player(base, 0), hand = me + pd::custom::kPlayerHands;
    const int orbs = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
    if (orbs > 0) {
      pu::g_trigger.wait60 = pu::g_rules.wait * 60.0f;
      pu::g_kick60 = pu::kKick60;
      pu::g_slide = pu::kOrbsAt[0] - pu::kOrbsAt[1];  // the others move up
      pl::StoreU32(base, hand + pd::psg::kHandLoadedAmmo, uint32_t(orbs - 1));
      PdPulsarLaunch(ctx, base, PdGeminiName(base, 0), RicoLoadVec(base, me + rico::kPlayerCamera), PdPlayerAim(ctx, base, me),
                     base[hand + pd::psg::kHandFunction] & 1);
    }
  }

  // The orbs move, in whole steps.
  const auto wall = [&](rico::Vec from, rico::Vec to, rico::Vec* at, rico::Vec* normal) { return PulsarWall(ctx, base, from, to, at, normal); };
  pu::g_part60 += std::min(dt60, 10.0f);
  const int steps = int(pu::g_part60);
  pu::g_part60 -= float(steps);
  for (pu::Orb& o : pu::g_orbs) {
    const rico::Vec was = o.at;
    const int age_was = o.age60;
    bool bounced = false;
    for (int i = 0; i < steps; ++i) {
      bounced = pu::Step(o, wall) || bounced;
      o.shown_off = o.shown_off * 0.85f;
    }
    if (bounced) PdPlaySoundAt(ctx, base, pd::gemini::kSoundSnap, PulsarGuest(o.at));
    if (steps > 0 && PdGeminiRuns(base, o.owner)) PdPulsarDecide(ctx, base, o, was, age_was, bounced);
  }

  // The shots of the fighters this PC runs.
  std::vector<pu::Shot> shots;
  shots.swap(pu::g_shots);
  std::set<std::pair<std::string, uint16_t>> hit;  // (a shotgun's pellets: one message)
  for (const pu::Shot& s : shots) {
    for (const pu::Orb& o : pu::g_orbs) {
      float along = 0.0f;
      if (std::sqrt(rico::SegmentDistance2(s.from, s.to, o.at, o.at + rico::Vec{0.0f, 0.1f, 0.0f}, &along)) > pu::kTargetRadius) continue;
      if (hit.insert({o.owner, o.id}).second) PdPulsarTell(ctx, base, pu::kShot, o, s.by);
    }
  }

  std::vector<pu::Message> inbox;
  inbox.swap(pu::g_inbox);
  for (const pu::Message& m : inbox) PdPulsarHandle(ctx, base, m);
}

namespace {
// The orbs' skins, one for each function (0: not in the override folder).
uint32_t PulsarSkin(PPCContext& ctx, uint8_t* base, uint8_t function) {
  namespace pl = pd::player;
  static uint32_t configs = 0;
  if (!configs) configs = rex::system::kernel_state()->memory()->SystemHeapAlloc(24);
  const uint32_t glow = pl::LoadU32(base, 0x82649990), number = pd::pulsar::kTexSkin[function];
  if (!configs || !glow || !pd::fileoverride::Get().texture_slots.count(number)) return 0;
  const uint32_t config = configs + function * 12u;
  std::memcpy(base + config, base + glow, 12);
  pl::StoreU32(base, config, number);
  // Drawing with a texture doesn't load it: without this the orb gets whichever one was used last.
  ShredWantTextures(ctx, base, {config, config, glow});
  return config;
}

// The orb's shape (pd_pulsar.h, "naval mine") at `at`, `size` big, its axes along x, y and z. Its back is
// drawn first and its front last, because these quads are drawn one over the other. `light`, 0 to 1:
// how bright the light inside is. `simple`: without the plates' sides, for small or distant ones.
uint32_t PulsarBall(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t skin, rico::Vec at, const rico::Vec (&axes)[3], float size, rico::Vec camera, float light, bool simple, float steps = 10.0f) {
  namespace pu = pd::pulsar;
  namespace sh = pd::shredder;
  // The metal is a picture of a polished ball, lit from above. Each corner takes its place in it from
  // where it faces as the camera sees it, so the shine stays where it is while the orb turns.
  const rico::Vec ahead = sh::Unit(camera - at);
  rico::Vec right, up;
  sh::Across(ahead, &right, &up);
  struct Corner {
    rico::Vec at;
    float s, t;
  };
  const auto metal = [&](rico::Vec place, rico::Vec facing, const float (&middle)[2]) {
    facing = sh::Unit(facing);
    return Corner{at + place * size, middle[0] + pu::kSkinHalf * rico::Dot(facing, right), middle[1] - pu::kSkinHalf * rico::Dot(facing, up)};
  };
  std::vector<ShredQuad> quads;
  const auto add = [&](const Corner& a, const Corner& b, const Corner& c, const Corner& d, rico::Vec facing) {
    if (rico::Dot(facing, camera - (a.at + b.at + c.at + d.at) * 0.25f) <= 0.0f) return;
    ShredQuad q;
    int k = 0;
    for (const Corner* p : {&a, &b, &c, &d}) q.corner[k] = p->at, q.s[k] = p->s, q.t[k++] = p->t;
    quads.push_back(q);
  };

  const auto plate = [&](rico::Vec n, rico::Vec towards) {
    // Five corners round the middle `n`, the first one towards a corner that three plates share. On the
    // ball itself they lie 37.4 degrees from the middle.
    const rico::Vec u = sh::Unit(towards - n * rico::Dot(towards, n)), v = sh::Cross(n, u);
    const auto out = [&](int i, float turn = 0.0f) {
      const float a = (float(i) + turn) * 1.2566371f;
      return u * std::cos(a) + v * std::sin(a);
    };
    const auto on_ball = [&](int i, float wide, float high) { return sh::Unit(n + out(i) * (0.7639f * wide)) * high; };
    for (int i = 0; i < 5; ++i) {
      const rico::Vec side = out(i, 0.5f);
      const rico::Vec foot0 = on_ball(i, pu::kPlateWide, pu::kPlateFoot), foot1 = on_ball(i + 1, pu::kPlateWide, pu::kPlateFoot);
      const rico::Vec edge0 = on_ball(i, pu::kPlateWide, pu::kPlateEdge), edge1 = on_ball(i + 1, pu::kPlateWide, pu::kPlateEdge);
      const rico::Vec top0 = on_ball(i, pu::kPlateWide * 0.88f, pu::kPlateTop), top1 = on_ball(i + 1, pu::kPlateWide * 0.88f, pu::kPlateTop);
      const auto wall = [&](rico::Vec p, float t) { return Corner{at + p * size, pu::kSkinWall, t}; };
      if (!simple) add(wall(foot0, pu::kSkinWallFoot), wall(foot1, pu::kSkinWallFoot), wall(edge0, pu::kSkinWallEdge), wall(edge1, pu::kSkinWallEdge), side);
      const rico::Vec slant0 = n + out(i) * 1.1f, slant1 = n + out(i + 1) * 1.1f;
      add(metal(edge0, slant0, pu::kSkinMetal), metal(edge1, slant1, pu::kSkinMetal), metal(top0, slant0, pu::kSkinMetal), metal(top1, slant1, pu::kSkinMetal), n + side);
    }
    const auto top = [&](int i) { return metal(on_ball(i, pu::kPlateWide * 0.88f, pu::kPlateTop), n + out(i) * 0.75f, pu::kSkinMetal); };
    const Corner middle = metal(n * pu::kPlateTop, n, pu::kSkinMetal);
    // (A quad's corners are 0 1 / 2 3: two triangles that share the line 0-3.)
    for (int i = 0; i < 5; i += 2) add(middle, i < 4 ? top(i + 2) : top(i + 1), top(i), top(i + 1), n);

    // The stud.
    const auto stud = [&](int i, float wide, float high) { return metal(n * high + out(i) * wide, out(i) + n * 0.35f, pu::kSkinStud); };
    for (int i = 0; i < 5; ++i) {
      add(stud(i, pu::kStudWide, 0.97f), stud(i + 1, pu::kStudWide, 0.97f), stud(i, pu::kStudTop, pu::kStudHigh), stud(i + 1, pu::kStudTop, pu::kStudHigh), out(i, 0.5f) + n * 0.2f);
    }
    const auto cap = [&](int i) { return metal(n * pu::kStudHigh + out(i) * pu::kStudTop, n + out(i) * 0.4f, pu::kSkinStud); };
    add(cap(0), cap(3), cap(1), cap(2), n);
    add(cap(0), cap(4), cap(3), cap(4), n);
  };

  std::vector<std::pair<float, int>> order;
  rico::Vec middles[12];
  for (int i = 0; i < 12; ++i) {
    const rico::Vec m = pu::PlateMiddle(i);
    middles[i] = axes[0] * m.x + axes[1] * m.y + axes[2] * m.z;
    order.push_back({rico::Dot(middles[i], ahead), i});
  }
  std::sort(order.begin(), order.end());
  const auto plates = [&](bool front) {
    quads.clear();
    for (const auto& [facing_us, i] : order) {
      if ((facing_us > 0.0f) != front) continue;
      // Towards a corner of the plate: between two of its five neighbours, which touch each other.
      int first = -1;
      rico::Vec towards = middles[i];
      for (int j = 0; j < 12; ++j) {
        if (rico::Dot(middles[i], middles[j]) < 0.4f || j == i) continue;  // (neighbours: 0.447)
        if (first < 0) {
          first = j;
        } else if (rico::Dot(middles[first], middles[j]) > 0.4f) {
          towards = middles[first] + middles[j];
          break;
        }
      }
      plate(middles[i], towards);
    }
    gdl = DartDraw(ctx, base, gdl, skin, 0xFFFFFFFFu, quads, steps);
  };
  plates(false);
  ShredQuad core = DartBillboard(at, camera, size * pu::kCore, order[0].first);
  for (int k = 0; k < 4; ++k) {
    core.s[k] = pu::kSkinCore[0] + pu::kSkinHalf * (core.s[k] * 2.0f - 1.0f);
    core.t[k] = pu::kSkinCore[1] + pu::kSkinHalf * (core.t[k] * 2.0f - 1.0f);
  }
  const uint32_t grey = uint32_t(255.0f * (0.55f + 0.45f * light));
  gdl = DartDraw(ctx, base, gdl, skin, grey << 24 | grey << 16 | grey << 8 | 0xFFu, {core}, steps);
  plates(true);
  return gdl;
}

// An orb: light between metal plates, in a halo that beats (Light in pd_pulsar.h).
uint32_t PulsarDrawOrb(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& lights, rico::Vec camera, const pd::pulsar::Orb& o, float clock) {
  namespace pu = pd::pulsar;
  const rico::Vec at = PulsarShown(o);
  const float light = pu::Light(o);
  const uint32_t rgb = pu::kColour[o.function];
  // The halo lies behind the ball, a faint one in front of it.
  gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, 0.45f + 0.55f * light), {DartBillboard(at, camera, 26.0f + 16.0f * light, clock * 0.02f)});
  const bool in_the_eye = o.age60 < 6 && rico::Length(at - camera) < 150.0f;  // just fired, it would fill the screen
  if (const uint32_t skin = PulsarSkin(ctx, base, o.function); skin && !in_the_eye) {
    // It tumbles as it flies and turns slowly as it floats.
    const float flies60 = std::min(float(o.age60), pu::g_rules.floats * 60.0f), turn = flies60 * 0.18f + (float(o.age60) - flies60) * 0.02f;
    const float side = float(o.id % 63u) * 0.1f;
    rico::Vec axes[3] = {{}, {std::sin(turn) * std::cos(side), std::cos(turn), std::sin(turn) * std::sin(side)}, {-std::sin(side), 0.0f, std::cos(side)}};
    axes[0] = pd::shredder::Cross(axes[1], axes[2]);
    gdl = PulsarBall(ctx, base, gdl, skin, at, axes, pu::kBall, camera, light, rico::Length(at - camera) > 700.0f);
  } else {
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, 0.9f), {DartBillboard(at, camera, 14.0f, clock * -0.05f)});
  }
  return DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, 0.05f + 0.13f * light), {DartBillboard(at + pd::shredder::Unit(camera - at) * pu::kBall, camera, 22.0f)});
}
}  // namespace

namespace {
// Where the gun's parts are in the world, noted while its matrices are good: each joint's rows.
struct PulsarGun {
  bool known = false, reloading = false;
  float unit = 1.0f;  // one of the mesh's units in the world
  rico::Vec body[4];
} pulsar_gun;

// The gun in the hands, before it is drawn, while its matrices are good (as FencePoseGun): its kick, and
// the magazines of a reload.
void PulsarPoseGun(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace pu = pd::pulsar;
  namespace pl = pd::player;
  const uint32_t hand = player + pd::custom::kPlayerHands, model = hand + pd::custom::kHandGunModel;
  const uint32_t def = pl::LoadU32(base, model + 8), matrices = GuestU32(base, hand + 912);
  constexpr uint32_t kDefNumMatrices = 14;
  pulsar_gun.known = false;
  if (!pd::chr::Plausible(def) || !matrices || pl::LoadS16(base, def + kDefNumMatrices) <= int(pu::kSpareJoint)) return;
  pu::g_slide = std::max(0.0f, pu::g_slide - 0.45f * pd::phantom::g_dt60);
  pu::g_kick60 = std::max(0.0f, pu::g_kick60 - pd::phantom::g_dt60);
  const float t = pu::g_kick60 / pu::kKick60, kick = t * t * (3.0f - 2.0f * t);
  // Every joint, the hands' too, back towards the eye and up.
  for (uint32_t j = 0; kick > 0.0f && j < uint32_t(pl::LoadS16(base, def + kDefNumMatrices)); ++j) {
    RicoStoreVec(base, matrices + j * 64 + 48, RicoLoadVec(base, matrices + j * 64 + 48) + rico::Vec{0.0f, 3.0f * kick, 9.0f * kick});
  }
  // The rack is filled as the hand pulls the charging handle; until then it shows what was left.
  pulsar_gun.reloading = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload;
  const rico::Vec ahead = RicoLoadVec(base, matrices + pu::kBodyJoint * 64 + 32);
  const rico::Vec bolt = RicoLoadVec(base, matrices + pu::kBoltJoint * 64 + 48) - RicoLoadVec(base, matrices + pu::kBodyJoint * 64 + 48);
  const float pulled = pu::kBoltRest - rico::Dot(bolt, ahead) / (10.0f * rico::Dot(ahead, ahead));
  const int in_gun_now = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  if (!pulsar_gun.reloading) pu::g_full = false;
  // (The last shot is taken off the clip only as the reload begins: hence the smaller of the two.)
  pu::g_before = pulsar_gun.reloading ? std::min(pu::g_before, in_gun_now) : in_gun_now;
  if (pulsar_gun.reloading && pulled > pu::kBoltPulled) {
    pu::g_full = true;
  }

  // The old magazine is back in its place while the hand still pushes the new one in: ours would be seen
  // twice, so the old one goes behind the camera.
  if (pulsar_gun.reloading && PsgPartShown(ctx, base, player, pu::kSparePart)) {
    const uint32_t old = matrices + pu::kMagazineJoint * 64 + 48;
    RicoStoreVec(base, old, RicoLoadVec(base, old) + rico::Vec{0.0f, 0.0f, 5000.0f});
  }

  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const auto note = [&](uint32_t joint, rico::Vec* row) {
    for (uint32_t r = 0; r < 4; ++r) row[r] = DartFromView(base, player, RicoLoadVec(base, matrices + joint * 64 + r * 16));
    row[3] = row[3] + camera;
  };
  note(pu::kBodyJoint, pulsar_gun.body);
  pulsar_gun.unit = rico::Length(pulsar_gun.body[0]) * 10.0f;  // the mesh's units are 10 of the matrices'
  pulsar_gun.known = pulsar_gun.unit > 0.01f && pulsar_gun.unit < 100.0f;
}
}  // namespace

// In the player's render (PdRenderBeams): the orbs, their flashes and the light at the gun that fired.
uint32_t PdPulsarRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace pu = pd::pulsar;
  const uint32_t player = pd::player::LoadU32(base, pd::player::kGVars + 1188);
  if (!player) return gdl;
  const bool held = base[player + pd::custom::kPlayerWeapon] == pu::kWeapon;
  if (!held && pu::g_orbs.empty() && pu::g_flashes.empty() && pu::g_shots_lit.empty()) return gdl;
  const DartTextures lights = DartTexturesFor(base);
  if (!lights.beam) return gdl;
  ShredWantTextures(ctx, base, {lights.beam, lights.ring, lights.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float clock = pd::dart::g_clock60;
  if (held && player == pd::player::Player(base, 0)) PulsarPoseGun(ctx, base, player);
  for (const pu::Orb& o : pu::g_orbs) gdl = PulsarDrawOrb(ctx, base, gdl, lights, camera, o, clock);
  for (const pu::Lit& l : pu::g_shots_lit) {
    rico::Vec at = l.at;
    if (PdGeminiNumber(base, l.owner) == 0) DartMuzzle(base, l.owner, &at);  // this PC's own gun moves with the view
    const float left = 1.0f - l.age60 / pu::kLit60;
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(pu::kColour[l.function], left), {DartBillboard(at, camera, 14.0f + 16.0f * (1.0f - left), clock * 0.1f)});
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, left), {DartBillboard(at, camera, 9.0f * left)});
  }
  for (const pu::Flash& f : pu::g_flashes) {
    const float left = 1.0f - f.age60 / pu::kFlash60;
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(pu::kColour[f.function], left), {DartBillboard(f.at, camera, 40.0f + 110.0f * (1.0f - left * left))});
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFFFFF, left * left), {DartBillboard(f.at, camera, 60.0f * left)});
  }
  return gdl;
}

// The Pulsar's gun: right after the game drew it (PdHookRenderOnGun), what lies on it: the orbs in
// its rack in the function's colour, one less with each shot, and its lights.
uint32_t PdPulsarGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace pu = pd::pulsar;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0) || base[player + pd::custom::kPlayerWeapon] != pu::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0 || !pulsar_gun.known) return gdl;
  if (!pd::fileoverride::Get().texture_slots.count(pu::kTexGun)) return gdl;  // the RC-P120's own body: no tube on it
  const DartTextures lights = DartTexturesFor(base);
  if (!lights.beam) return gdl;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  const uint8_t function = base[hand + pd::psg::kHandFunction] & 1;
  const uint32_t rgb = pu::kColour[function], skin = PulsarSkin(ctx, base, function);
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float clock = pd::dart::g_clock60, unit = pulsar_gun.unit;
  constexpr float kFine = 100.0f;  // steps a unit: the gun is small and right before the camera
  // A place in the mesh, and a direction (as long as one of the mesh's units), in the world.
  const auto way = [&](float x, float y, float z) { return (pulsar_gun.body[0] * x + pulsar_gun.body[1] * y + pulsar_gun.body[2] * z) * 10.0f; };
  const auto place = [&](float x, float y, float z) { return pulsar_gun.body[3] + way(x - pu::kBodyOrigin.x, y - pu::kBodyOrigin.y, z - pu::kBodyOrigin.z); };
  // A band of light that lies flat on the gun: along `points`, `across[i]` to either side. (A strip that
  // turns to the camera, as DartStrip's do, would slide over the metal as the gun sways.)
  const auto band = [&](const std::vector<rico::Vec>& points, const std::vector<rico::Vec>& across, float alpha) {
    std::vector<ShredQuad> quads;
    for (size_t i = 0; i + 1 < points.size(); ++i) {
      ShredQuad q;
      for (int k = 0; k < 4; ++k) {
        const size_t p = i + (k >> 1);
        q.corner[k] = k & 1 ? points[p] - across[p] : points[p] + across[p];
        q.s[k] = k & 1 ? 1.0f : 0.0f;
        q.t[k] = k >> 1 ? 0.75f : 0.25f;
      }
      quads.push_back(q);
    }
    gdl = DartDraw(ctx, base, gdl, lights.beam, DartColour(rgb, alpha), quads, kFine);
  };
  const float shot = pu::g_kick60 / pu::kKick60, since = pu::kKick60 - pu::g_kick60;  // since the last shot

  // The line along the housing's edge, in its slanted corner: a soft glow and a thin core.
  for (const auto& [wide, alpha] : {std::pair{pu::kLineGlow, 0.20f + 0.40f * shot}, std::pair{pu::kLineWide, 0.85f + 0.15f * shot}}) {
    std::vector<rico::Vec> points, across;
    for (const pl::Vec& p : pu::kEdgeLine) {
      points.push_back(place(p.x, p.y, p.z));
      across.push_back(way(-0.707f, 0.707f, 0.0f) * wide);
    }
    band(points, across, alpha);
  }
  // The arcs in the grooves of the coils: a shot runs through them to the front. In a reload the hand is
  // before them.
  for (int k = 0; k < 3 && !pulsar_gun.reloading; ++k) {
    const float flash = pu::g_kick60 > 0.0f ? std::max(0.0f, 1.0f - std::abs(since - 2.0f - 3.0f * float(k)) / 4.0f) : 0.0f;
    std::vector<rico::Vec> points, across;
    for (int i = 0; i <= 6; ++i) {
      const float a = (pu::kArcFrom + (pu::kArcTo - pu::kArcFrom) * float(i) / 6.0f) * 3.1415927f / 180.0f;
      points.push_back(place(pu::kCoils[k].radius * std::sin(a), pu::kBarrelHigh + pu::kCoils[k].radius * std::cos(a), pu::kCoils[k].z));
      across.push_back(way(0.0f, 0.0f, 0.34f + 0.12f * flash));
    }
    band(points, across, 0.75f + 0.25f * flash);
  }

  // The orbs in the rack. They lie still, a stud up and a stud down, and move up when the first one goes.
  const int loaded = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  const int spares = int32_t(pl::LoadU32(base, player + pd::psg::kPlayerAmmoHeld + pu::kAmmoType * 4));
  const int orbs = !pulsar_gun.reloading ? loaded : pu::g_full ? std::min(pu::g_rules.clip, loaded + spares) : pu::g_before;
  for (int k = 0; k < pu::kSeats; ++k) {
    if (k >= orbs) {
      pu::g_rise[k] = 0.0f;
    } else if (k == 0 || pu::g_rise[k - 1] > 0.6f) {  // one after the other
      pu::g_rise[k] = std::min(1.0f, pu::g_rise[k] + 0.14f * pd::phantom::g_dt60);
    }
  }
  constexpr float kLean = 0.5257311f, kUpright = 0.8506508f;  // pd_pulsar.h PlateMiddle's first plate, turned up
  const rico::Vec axes[3] = {pd::shredder::Unit(way(kUpright, kLean, 0.0f)), pd::shredder::Unit(way(-kLean, kUpright, 0.0f)), pd::shredder::Unit(way(0.0f, 0.0f, 1.0f))};
  for (int k = 0; k < pu::kSeats; ++k) {  // the furthest one first
    if (pu::g_rise[k] <= 0.0f || !skin) continue;
    const rico::Vec at = place(0.0f, pu::kRackHigh, pu::kOrbsAt[k] - pu::g_slide);
    const float light = 0.75f + 0.25f * std::sin(clock * 0.05f - float(k) * 0.8f);  // a slow wave along the rack
    gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(rgb, 0.22f * pu::g_rise[k]), {DartBillboard(at, camera, unit * pu::kRackHalo)}, kFine);
    gdl = PulsarBall(ctx, base, gdl, skin, at, axes, unit * pu::kOrbInRack * pu::g_rise[k], camera, light, false, kFine);
  }
  return gdl;
}

// ---- The Hydra (pd_hydra.h) -------------------------------------------------------------------------------
REXCVAR_DEFINE_DOUBLE(pd_hydra_hit, 2.0, "PerfectDark", "Hydra: Chain Shot's own hit (8 = full health)");
REXCVAR_DEFINE_DOUBLE(pd_hydra_hit_step, 0.5, "PerfectDark", "Hydra: how much more that hit does with each step of the charge");
REXCVAR_DEFINE_DOUBLE(pd_hydra_hop, 1.5, "PerfectDark", "Hydra: the damage of each hop to another enemy (8 = full health)");
REXCVAR_DEFINE_INT32(pd_hydra_hops, 2, "PerfectDark", "Hydra: how many times Chain Shot hops without a charge");
REXCVAR_DEFINE_INT32(pd_hydra_hops_step, 2, "PerfectDark", "Hydra: how many hops more with each step of the charge");
REXCVAR_DEFINE_INT32(pd_hydra_reach, 500, "PerfectDark", "Hydra: how far Chain Shot hops, units");
REXCVAR_DEFINE_DOUBLE(pd_hydra_every, 0.12, "PerfectDark", "Hydra: the time between two hops, seconds");
REXCVAR_DEFINE_DOUBLE(pd_hydra_mark_hit, 1.0, "PerfectDark", "Hydra: the damage of the shot that marks (8 = full health)");
REXCVAR_DEFINE_DOUBLE(pd_hydra_mark_near, 2.0, "PerfectDark", "Hydra: a mark's chain, to the enemy who came near (8 = full health)");
REXCVAR_DEFINE_DOUBLE(pd_hydra_mark_bearer, 1.0, "PerfectDark", "Hydra: a mark's chain, to the marked one (8 = full health)");
REXCVAR_DEFINE_INT32(pd_hydra_mark_chains, 2, "PerfectDark", "Hydra: how many chains a mark holds without a charge");
REXCVAR_DEFINE_INT32(pd_hydra_mark_step, 1, "PerfectDark", "Hydra: how many chains more with each step of the charge");
REXCVAR_DEFINE_INT32(pd_hydra_mark_reach, 400, "PerfectDark", "Hydra: a mark strikes another enemy this near, units");
REXCVAR_DEFINE_DOUBLE(pd_hydra_mark_every, 1.0, "PerfectDark", "Hydra: the time between two chains of a mark, seconds");
REXCVAR_DEFINE_DOUBLE(pd_hydra_mark_time, 20.0, "PerfectDark", "Hydra: how long a mark lasts, seconds");
REXCVAR_DEFINE_INT32(pd_hydra_steps, 3, "PerfectDark", "Hydra: how many steps the charge has");
REXCVAR_DEFINE_DOUBLE(pd_hydra_step_time, 0.6, "PerfectDark", "Hydra: how long the trigger is held for each step, seconds");
REXCVAR_DEFINE_INT32(pd_hydra_cells, 1, "PerfectDark", "Hydra: how many cells Chain Shot costs without a charge");
REXCVAR_DEFINE_INT32(pd_hydra_step_cells, 1, "PerfectDark", "Hydra: how many cells more Chain Shot costs with each step");
REXCVAR_DEFINE_INT32(pd_hydra_mark_cells, 1, "PerfectDark", "Hydra: how many cells Hydra Mark costs without a charge");
REXCVAR_DEFINE_INT32(pd_hydra_mark_step_cells, 1, "PerfectDark", "Hydra: how many cells more Hydra Mark costs with each step");
REXCVAR_DEFINE_INT32(pd_hydra_mark_speed, 3000, "PerfectDark", "Hydra: how fast Hydra Mark's orb flies, units a second");
REXCVAR_DEFINE_BOOL(pd_hydra_glass, true, "PerfectDark", "Hydra: glass stops its chains");
REXCVAR_DEFINE_BOOL(pd_hydra_mark_owner, true, "PerfectDark", "Hydra: a mark also strikes the player who placed it, when they come near");
REXCVAR_DEFINE_DOUBLE(pd_hydra_wait, 0.4, "PerfectDark", "Hydra: the time between two shots, seconds");
REXCVAR_DEFINE_INT32(pd_hydra_clip, 12, "PerfectDark", "Hydra: its clip, cells");
REXCVAR_DEFINE_INT32(pd_hydra_max_ammo, 48, "PerfectDark", "Hydra: the most cells a player carries, the clip's included");
REXCVAR_DEFINE_INT32(pd_hydra_pickup_cells, 24, "PerfectDark", "Hydra: cells in a pickup");

namespace {
bool hydra_hosting = false;
pd::hydra::Rules hydra_sent;
uint32_t hydra_poll_frames = 0;

pd::hydra::Rules PdHydraOwnRules() {
  const auto number = [](double v, double least, double most) { return float(std::clamp(v, least, most)); };
  pd::hydra::Rules r;
  r.steps = std::clamp(REXCVAR_GET(pd_hydra_steps), 0, pd::hydra::kStepsMost);
  r.step_time = number(REXCVAR_GET(pd_hydra_step_time), 0.05, 60.0);
  r.cells = std::clamp(REXCVAR_GET(pd_hydra_cells), 1, 200);
  r.step_cells = std::clamp(REXCVAR_GET(pd_hydra_step_cells), 0, 100);
  r.mark_cells = std::clamp(REXCVAR_GET(pd_hydra_mark_cells), 1, 200);
  r.mark_step_cells = std::clamp(REXCVAR_GET(pd_hydra_mark_step_cells), 0, 100);
  r.mark_speed = std::clamp(REXCVAR_GET(pd_hydra_mark_speed), 100, 60000);
  r.glass = REXCVAR_GET(pd_hydra_glass);
  r.mark_owner = REXCVAR_GET(pd_hydra_mark_owner);
  r.hit = number(REXCVAR_GET(pd_hydra_hit), 0.0, 500.0);
  r.hit_step = number(REXCVAR_GET(pd_hydra_hit_step), 0.0, 500.0);
  r.hop = number(REXCVAR_GET(pd_hydra_hop), 0.0, 500.0);
  r.hops = std::clamp(REXCVAR_GET(pd_hydra_hops), 0, 100);
  r.hops_step = std::clamp(REXCVAR_GET(pd_hydra_hops_step), 0, 20);
  r.reach = std::clamp(REXCVAR_GET(pd_hydra_reach), 1, 20000);
  r.every = number(REXCVAR_GET(pd_hydra_every), 0.02, 10.0);
  r.mark_hit = number(REXCVAR_GET(pd_hydra_mark_hit), 0.0, 500.0);
  r.mark_near = number(REXCVAR_GET(pd_hydra_mark_near), 0.0, 500.0);
  r.mark_bearer = number(REXCVAR_GET(pd_hydra_mark_bearer), 0.0, 500.0);
  r.mark_chains = std::clamp(REXCVAR_GET(pd_hydra_mark_chains), 1, 100);
  r.mark_step = std::clamp(REXCVAR_GET(pd_hydra_mark_step), 0, 20);
  r.mark_reach = std::clamp(REXCVAR_GET(pd_hydra_mark_reach), 1, 20000);
  r.mark_every = number(REXCVAR_GET(pd_hydra_mark_every), 0.1, 300.0);
  r.mark_time = number(REXCVAR_GET(pd_hydra_mark_time), 0.5, 600.0);
  r.wait = number(REXCVAR_GET(pd_hydra_wait), 0.1, 10.0);
  r.clip = std::clamp(REXCVAR_GET(pd_hydra_clip), 1, 200);
  r.carry_most = std::max(r.clip, std::clamp(REXCVAR_GET(pd_hydra_max_ammo), 1, 1000));
  r.pickup_cells = std::clamp(REXCVAR_GET(pd_hydra_pickup_cells), 1, 1000);
  return r;
}
void PdHydraLogRules(const char* who, const pd::hydra::Rules& r) {
  REXLOG_INFO("[hydra] {}: hit {:.2f} +{:.2f}, hop {:.2f}, hops {} +{}, reach {}, every {:.2f} s; charge {} x {:.2f} s, {} +{} cells; "
              "mark hit {:.2f}, near {:.2f}, bearer {:.2f}, chains {} +{}, reach {}, every {:.2f} s, lasts {:.1f} s, {} +{} cells, orb speed {}, {} its shooter; "
              "wait {:.2f} s, clip {}, carries {}, pickup {}", who, r.hit, r.hit_step, r.hop, r.hops, r.hops_step, r.reach, r.every, r.steps, r.step_time, r.cells, r.step_cells,
              r.mark_hit, r.mark_near, r.mark_bearer, r.mark_chains, r.mark_step, r.mark_reach, r.mark_every, r.mark_time, r.mark_cells,
              r.mark_step_cells, r.mark_speed, r.mark_owner ? "strikes" : "spares", r.wait, r.clip,
              r.carry_most, r.pickup_cells);
}

// The host sends its rules, a joined PC uses them (as PdPsgRulesFrame).
void PdHydraRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace hy = pd::hydra;
  const hy::Rules own = PdHydraOwnRules();
  if (netplay::IsHostingSession()) {
    if (!hydra_hosting || own != hydra_sent) {
      const std::vector<uint8_t> blob = hy::EncodeBlob(own);
      netplay::SetHostBlob(hy::kBlobKey, blob.data(), blob.size());
      PdHydraLogRules("hosting: rules sent to the joined PCs", own);
      hydra_hosting = true;
      hydra_sent = own;
    }
    hy::g_rules = own;
    return;
  }
  hydra_hosting = false;
  if (!netplay::IsJoinedSession()) {
    hy::g_rules = own;
    return;
  }
  if (++hydra_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  hy::Rules host;
  const bool heard = netplay::LatestHostBlob(hy::kBlobKey, &blob) && hy::DecodeBlob(blob.data, &host);
  if (host != hy::g_rules) PdHydraLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  hy::g_rules = host;
}

rico::Vec HydraVec(const pd::player::Vec& v) { return {v.x, v.y, v.z}; }
}  // namespace

// Each frame (game thread, PdNoteGameFrame): the rules.
void PdHydraFrame(uint8_t* base) {
  PdHydraRulesFrame();
  if (!pd::custom::g_installed) return;
  pd::hydra::ApplyDamage(base);
  pd::hydra::ApplyCapacity(base);
}

// The player's trigger (0x820F4190, after the Pulsar's): held back while it charges, then one press.
uint32_t PdHydraTrigger(uint8_t* base, uint32_t trigger) {
  namespace hy = pd::hydra;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, kGVarsCurrentPlayer);
  if (!player || player != pl::Player(base, 0) || GuestU32(base, kGVarsMpRunning) == 0) return trigger;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  if (base[player + pd::custom::kPlayerWeapon] != hy::kWeapon || GuestU32(base, player + kPlayerIsDead) != 0 || pd::dart::HoldsFire()) {
    hy::LoseCharge(true);  // a trigger still held when the gun comes back doesn't count
    return trigger;
  }
  static uint8_t last_function = 0;
  const uint8_t function = base[hand + pd::psg::kHandFunction] & 1;
  if (function != last_function && (hy::g_charge.held || hy::g_charge.press60 > 0.0f)) hy::LoseCharge(true);  // the other function: start again
  last_function = function;
  const bool idle = pl::LoadU32(base, hand + pd::psg::kHandState) == 0;
  int loaded = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  const int spare = int32_t(pl::LoadU32(base, player + pd::psg::kPlayerAmmoHeld + hy::kAmmoType * 4));
  const int need = hy::CellsOf(function, 0);
  hy::g_hud_short = idle && loaded + spare < need ? need : 0;
  if (trigger != 0 && idle && loaded > 0 && loaded < need && loaded + spare >= need && hy::g_charge.press60 <= 0.0f) {
    // Too few cells in the clip for this function. The game reloads by itself only an empty one, so what is
    // left goes to the spares: the reload brings it back.
    pl::StoreU32(base, player + pd::psg::kPlayerAmmoHeld + hy::kAmmoType * 4, uint32_t(spare + loaded));
    pl::StoreU32(base, hand + pd::psg::kHandLoadedAmmo, 0);
    loaded = 0;
  }
  const bool fires = hy::Trigger(function, trigger != 0, idle, loaded, pd::phantom::g_dt60);
  return fires ? 1 : 0;
}

namespace {
void PdHydraSend(PPCContext& ctx, uint8_t* base, pd::hydra::Message m) {
  namespace hy = pd::hydra;
  m.from = PdGeminiName(base, 0);
  m.number = hy::g_next_message++;
  const std::vector<uint8_t> data = hy::Encode(m);
  pd::netmsg::Send(ctx, base, hy::kChannel, data.data(), data.size());
  hy::g_inbox.push_back(m);
}
}  // namespace
void PdHydraOnPacket(const pd::netmsg::Packet& p) {
  pd::hydra::Message m;
  if (pd::hydra::Decode(p.data, &m)) pd::hydra::g_inbox.push_back(m);
}

// chr_damage's entry (PdHookCustomPower): a Hydra's shot reached `chr`. Only the PC that runs the shooter
// takes note. (Here and not as the game sends the hit: a barrier may stop it before that.)
void PdHydraTouch(const uint8_t* base, uint32_t chr, uint32_t gset, uint32_t attacker_prop) {
  namespace hy = pd::hydra;
  if (!gset || base[gset] != hy::kWeapon || pd::dart::g_dealing || pd::gemini::g_dealing) return;
  const int attacker = PdPhantomNumberOfProp(base, attacker_prop), victim = PdPhantomNumberOfChr(base, chr);
  if (attacker < 0 || victim < 0 || attacker == victim || !PdGeminiRuns(base, PdGeminiName(base, attacker))) return;
  for (const hy::Hit& h : hy::g_hits) {
    if (h.attacker == attacker) return;  // one shot, one hit
  }
  hy::g_hits.push_back({attacker, victim, attacker == 0 ? hy::g_fired_step : hy::g_bots[attacker - 8].step, uint8_t(base[gset + 3] & 1)});
}

// shot_create's hook (PdShotCreated), this PC's player's shot: the cells it costs beyond the one the game
// took, and its beam, here and on the other PCs.
void PdHydraShot(PPCContext& ctx, uint8_t* base, uint32_t player, uint32_t hand) {
  namespace hy = pd::hydra;
  namespace pl = pd::player;
  if (player != pl::Player(base, 0) || !std::exchange(hy::g_shot_due, false)) return;
  const int loaded = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  const uint8_t function = base[hand + pd::psg::kHandFunction] & 1;
  const int left = std::max(0, loaded - (hy::CellsOf(function, hy::g_fired_step) - 1));
  pl::StoreU32(base, hand + pd::psg::kHandLoadedAmmo, uint32_t(left));
  hy::Message m;
  m.kind = hy::kShot;
  m.function = function;
  m.value = uint8_t(hy::g_fired_step);
  m.owner = PdGeminiName(base, 0);
  const pl::Vec eye = pl::LoadVec(base, ctx.r1.u32 + 144), dir = pl::LoadVec(base, ctx.r1.u32 + 112);
  m.a = pl::LoadVec(base, hand + rico::kHandMuzzlePos);
  if (PdDroneDist(m.a, eye) > 200.0f) m.a = {eye.x + dir.x * 40.0f, eye.y + dir.y * 40.0f, eye.z + dir.z * 40.0f};
  m.b = pl::LoadVec(base, hand + rico::kHandHitPos);
  if (function == hy::kMark) {
    hy::g_fired = {true, 0, m};  // an orb: told once its hit is known (PdHydraOrbs)
  } else {
    PdHydraSend(ctx, base, m);
  }
}

// A simulant's shot, on the host (PdBotShot).
void PdHydraBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to) {
  namespace hy = pd::hydra;
  const int n = PdPhantomNumberOfChr(base, chr) - 8;
  if (n < 0 || n >= 8) return;
  hy::Bot& b = hy::g_bots[n];
  b.fired = true;  // a new choice, once this shot's hit is done (PdHydraBotsTick)
  b.since60 = 0.0f;
  const uint32_t clip = pd::chr::AibotOf(base, chr) + pd::chr::kAibotLoadedAmmo;
  const int loaded = int32_t(pd::player::LoadU32(base, clip));
  pd::player::StoreU32(base, clip, uint32_t(std::max(0, loaded - (hy::CellsOf(hy::kChain, b.step) - 1))));
  hy::Message m;
  m.kind = hy::kShot;
  m.value = uint8_t(b.step);
  m.owner = PdGeminiName(base, 8 + n);
  m.a = from;
  m.b = to;
  PdHydraSend(ctx, base, m);
}

namespace {
// The nearest enemy of `owner` a chain could reach from `at` (nobody cloaked, nobody behind a wall), as
// `better` says; not `on`, where the chain is.
bool HydraNext(PPCContext& ctx, uint8_t* base, const std::string& owner, const std::string& on, const pd::player::Vec& at, float reach,
               const pd::hydra::Chain& chain, pd::hydra::Candidate* best) {
  namespace hy = pd::hydra;
  const uint32_t owner_chr = PdGeminiChr(base, owner);
  bool found = false;
  for (int n = 0; owner_chr && n < 16; ++n) {
    hy::Candidate c;
    c.who = PdGeminiName(base, n);
    if (c.who == owner || c.who == on || !PdPhantomAlive(base, n) || !PdGeminiChest(base, c.who, &c.at)) continue;
    c.away = PdDroneDist(at, c.at);
    if (c.away > reach || (found && !hy::Better(chain, c, *best))) continue;
    const uint32_t chr = PdGeminiChr(base, c.who);
    const bool cloaked = (pd::player::LoadU32(base, chr + pd::cham::kChrHidden) & pd::cham::kChrHiddenCloaked) != 0;
    if (cloaked || !SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, owner_chr, chr) || PdDartWall(ctx, base, at, c.at, hy::g_rules.glass)) continue;
    *best = c;
    found = true;
  }
  return found;
}

// The shots of the fighters this PC runs that hit someone, once a frame.
void PdHydraHits(PPCContext& ctx, uint8_t* base) {
  namespace hy = pd::hydra;
  std::vector<hy::Hit> hits;
  hits.swap(hy::g_hits);
  for (const hy::Hit& h : hits) {
    hy::Message m;
    m.kind = hy::kHit;
    m.function = h.function;
    m.owner = PdGeminiName(base, h.attacker);
    m.who = PdGeminiName(base, h.victim);
    const uint32_t owner_chr = PdGeminiChr(base, m.owner), who_chr = PdGeminiChr(base, m.who);
    if (!owner_chr || !who_chr || !SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, owner_chr, who_chr)) continue;  // a teammate
    const bool mark = h.function == hy::kMark;
    m.value = uint8_t(std::min(mark ? hy::ChainsOf(h.step) : 0, 255));
    m.damage = mark ? hy::g_rules.mark_hit : hy::HitOf(h.step);
    PdGeminiChest(base, m.owner, &m.a);
    PdGeminiChest(base, m.who, &m.b);
    if (mark) {  // it takes hold when the orb gets there
      hy::g_landings.push_back({m, hy::Flight60(hy::g_fired.due ? hy::g_fired.shot.a : m.a, m.b)});
      if (hy::g_fired.due) hy::g_fired.shot.who = m.who, hy::g_fired.shot.b = m.b;
      continue;
    }
    PdHydraSend(ctx, base, m);
    hy::Chain c;
    c.owner = m.owner;
    c.on = m.who;
    c.at = m.b;
    c.hit = {m.who};
    c.left = hy::HopsOf(h.step);
    c.next60 = hy::g_rules.every * 60.0f;
    if (c.left > 0) hy::g_chains.push_back(c);
  }
}

// Hydra Mark's orbs: this PC's player's is told to everyone, and takes hold when it gets there.
void PdHydraOrbs(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace hy = pd::hydra;
  if (hy::g_fired.due && (!hy::g_fired.shot.who.empty() || ++hy::g_fired.frames >= 2)) {
    hy::g_fired.due = false;
    PdHydraSend(ctx, base, hy::g_fired.shot);
  }
  for (hy::Landing& l : hy::g_landings) {
    if ((l.left60 -= dt60) <= 0.0f) PdHydraSend(ctx, base, l.hit);
  }
  std::erase_if(hy::g_landings, [](const hy::Landing& l) { return l.left60 <= 0.0f; });
}

// The chains of the fighters this PC runs hop on. The next one is chosen as the hop is due.
void PdHydraChains(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace hy = pd::hydra;
  for (hy::Chain& c : hy::g_chains) {
    if (PdPhantomAlive(base, PdGeminiNumber(base, c.on))) PdGeminiChest(base, c.on, &c.at);  // it moves with whom it is on
    if ((c.next60 -= dt60) > 0.0f) continue;
    c.next60 += hy::g_rules.every * 60.0f;
    hy::Message m;
    m.owner = c.owner;
    m.a = c.at;
    hy::Candidate next;
    if (!HydraNext(ctx, base, c.owner, c.on, c.at, float(hy::g_rules.reach), c, &next)) {  // into the floor beside them
      m.kind = hy::kFizzle;
      const float turn = 6.2831853f * float(std::rand() % 100) / 100.0f;
      m.b = {c.at.x + 45.0f * std::cos(turn), c.at.y - 130.0f, c.at.z + 45.0f * std::sin(turn)};
      c.left = 0;
      PdHydraSend(ctx, base, m);
      continue;
    }
    m.kind = hy::kHop;
    m.who = next.who;
    m.b = next.at;
    m.damage = hy::g_rules.hop;
    m.value = uint8_t(std::min(++c.done, 255));
    PdHydraSend(ctx, base, m);
    c.on = next.who;
    c.at = next.at;
    c.hit.insert(next.who);
    --c.left;
  }
  std::erase_if(hy::g_chains, [](const hy::Chain& c) { return c.left <= 0; });
}

// The marks: every PC lets their time run; the PC that runs the shooter looks who comes near.
void PdHydraMarks(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace hy = pd::hydra;
  for (auto it = hy::g_marks.begin(); it != hy::g_marks.end();) {
    hy::Mark& k = it->second;
    const std::string& who = it->first;
    k.age60 += dt60;
    k.quiet60 -= dt60;
    k.flash60 = std::max(0.0f, k.flash60 - dt60);
    const bool alive = PdPhantomAlive(base, PdGeminiNumber(base, who));
    if (!alive || k.left <= 0 || k.age60 >= hy::g_rules.mark_time * 60.0f || PdGeminiNumber(base, k.owner) < 0) {
      it = hy::g_marks.erase(it);
      continue;
    }
    hy::Message m;
    hy::Candidate near_by;
    bool strikes = false;
    if (k.quiet60 <= 0.0f && PdGeminiRuns(base, k.owner) && PdGeminiChest(base, who, &m.a)) {
      strikes = HydraNext(ctx, base, k.owner, who, m.a, float(hy::g_rules.mark_reach), {}, &near_by);
      // The shooter's own mark spares them no more than others: whoever is nearer.
      hy::Candidate own{k.owner};
      if (hy::g_rules.mark_owner && k.owner != who && PdPhantomAlive(base, PdGeminiNumber(base, k.owner)) && PdGeminiChest(base, k.owner, &own.at)) {
        own.away = PdDroneDist(m.a, own.at);
        if (own.away <= float(hy::g_rules.mark_reach) && (!strikes || own.away < near_by.away) && !PdDartWall(ctx, base, m.a, own.at, hy::g_rules.glass)) {
          near_by = own;
          strikes = true;
        }
      }
    }
    if (strikes) {
      m.kind = hy::kStrike;
      m.owner = k.owner;
      m.other = who;
      m.who = near_by.who;
      m.b = near_by.at;
      m.value = uint8_t(k.left - 1);
      k.quiet60 = hy::g_rules.mark_every * 60.0f;
      PdHydraSend(ctx, base, m);
    }
    ++it;
  }
}

// Damage from `at` to `who`, on the PC that runs them. False: a Warden's barrier stopped it (or they are
// dead, or another PC's).
bool PdHydraHurt(PPCContext& ctx, uint8_t* base, const std::string& who, float damage, const std::string& by, const pd::player::Vec& at) {
  const int n = PdGeminiNumber(base, who);
  if (!PdGeminiRuns(base, who) || !PdPhantomAlive(base, n)) return false;
  if (PdRiposteStops(base, PdGeminiNumber(base, by), n, at, damage)) return false;
  PdRiposteHurt(ctx, base, who, damage, by, pd::hydra::kWeapon);
  return true;
}

// A hop's note at `at`: the same short sound, two semitones higher with each hop (two octaves at most). As
// the game pitches a sound that plays: through its handle (PdSnipeShotSound).
void PdHydraNote(PPCContext& ctx, uint8_t* base, const pd::player::Vec& at, int hop) {
  namespace pl = pd::player;
  constexpr uint32_t kNotes = 8, kNote = 16;  // each: its handle, and where it sounds
  static uint32_t notes = 0, next = 0;
  if (!notes) {
    notes = rex::system::kernel_state()->memory()->SystemHeapAlloc(kNotes * kNote);
    if (!notes) return;
    std::memset(base + notes, 0, kNotes * kNote);
  }
  uint32_t note = 0;  // one whose sound has ended (the game sets its handle back to 0)
  for (uint32_t i = 0; i < kNotes && !note; ++i, ++next) {
    if (pl::LoadU32(base, notes + next % kNotes * kNote) == 0) note = notes + next % kNotes * kNote;
  }
  if (!note) {
    PdPlaySoundAt(ctx, base, pd::gemini::kSoundShock, at);
    return;
  }
  pl::StoreVec(base, note + 4, at);
  const PPCContext saved = ctx;
  ctx.r1.u64 = saved.r1.u32 - 0x400;
  ctx.r3.u64 = pl::LoadU32(base, pd::dart::kSoundSystem);
  ctx.r4.u64 = pd::gemini::kSoundShock;
  ctx.r5.u64 = note;
  ctx.r6.u64 = note + 4;
  ctx.r7.u64 = pl::LoadU32(base, pl::kGVars + 1196);  // the player this PC plays for
  sub_82242028(ctx, base);  // snd_start
  const uint32_t handle = pl::LoadU32(base, note);
  if (handle) {
    const float pitch = std::pow(2.0f, float(std::min(2 * hop, 24)) / 12.0f);
    uint32_t bits;
    std::memcpy(&bits, &pitch, 4);
    ctx.r1.u64 = saved.r1.u32 - 0x400;
    ctx.r3.u64 = handle;
    ctx.r4.u64 = 16;
    ctx.r5.u64 = bits;
    sub_8224E368(ctx, base);
  }
  ctx = saved;
}

// One message, on every PC (the sender handles its own too).
void PdHydraHandle(PPCContext& ctx, uint8_t* base, const pd::hydra::Message& m) {
  namespace hy = pd::hydra;
  if (!hy::g_seen.insert({m.from, m.number}).second) return;  // it came twice
  const uint32_t seed = uint32_t(m.number) * 7919u + 1u;
  switch (m.kind) {
    case hy::kCharging:
      if (m.value == hy::kStopped) {
        hy::g_charging.erase(m.owner);
        return;
      }
      hy::g_charging[m.owner] = m.value;
      if (m.value > 0) PdGeminiSoundAt(ctx, base, pd::gemini::kSoundEcho, m.owner);
      return;
    case hy::kShot:
      hy::g_charging.erase(m.owner);
      if (m.function == hy::kMark) {
        hy::g_orbs.push_back({m.a, m.b, m.owner, m.who, hy::ChainsOf(m.value), 0.0f, hy::Flight60(m.a, m.b)});
        PdPlaySoundAt(ctx, base, pd::gemini::kSoundBind, m.a);
        return;
      }
      hy::g_beams.push_back({m.a, m.b, m.owner, "", 1.0f + 0.15f * float(m.value), 0.0f, seed});
      return;
    case hy::kHit: {
      const bool hurt = PdHydraHurt(ctx, base, m.who, m.damage, m.owner, m.a);
      if (!hurt || m.function != hy::kMark || !PdPhantomAlive(base, PdGeminiNumber(base, m.who))) return;
      if (!hy::CanMark(m.who, m.owner)) return;
      hy::Message k;
      k.kind = hy::kMarked;
      k.owner = m.owner;
      k.who = m.who;
      k.value = m.value;
      PdHydraSend(ctx, base, k);
      return;
    }
    case hy::kHop:
      hy::g_beams.push_back({m.a, m.b, "", m.who, 1.0f + 0.12f * float(std::min<int>(m.value, 8)), 0.0f, seed});
      PdHydraNote(ctx, base, m.b, m.value);
      PdHydraHurt(ctx, base, m.who, m.damage, m.owner, m.a);
      return;
    case hy::kFizzle:
      hy::g_beams.push_back({m.a, m.b, "", "", 0.5f, 0.0f, seed});
      PdPlaySoundAt(ctx, base, pd::gemini::kSoundSnap, m.b);
      return;
    case hy::kMarked:
      hy::g_marks[m.who] = {m.owner, m.value, m.value, 0.0f, 30.0f, 0.0f};  // half a second, to see it before it strikes
      PdGeminiSoundAt(ctx, base, pd::gemini::kSoundMark, m.who);
      return;
    case hy::kStrike: {
      const auto mark = hy::g_marks.find(m.other);
      if (mark != hy::g_marks.end() && mark->second.owner == m.owner) {
        mark->second.left = m.value;
        mark->second.quiet60 = hy::g_rules.mark_every * 60.0f;
        mark->second.flash60 = hy::kBeam60;
      }
      hy::g_beams.push_back({m.a, m.b, "", m.who, 1.5f, 0.0f, seed});
      PdHydraNote(ctx, base, m.b, 3);
      PdHydraHurt(ctx, base, m.who, hy::g_rules.mark_near, m.owner, m.a);
      const float bearer = hy::g_rules.mark_bearer;
      if (bearer > 0.0f && PdGeminiRuns(base, m.other) && PdPhantomAlive(base, PdGeminiNumber(base, m.other))) {
        PdRiposteHurt(ctx, base, m.other, bearer, m.owner, hy::kWeapon);  // from their own mark: no barrier is in its way
      }
      return;
    }
  }
}

// Simulants with it, on the host: each picks a charge after a shot (BotInterval waits for it), and
// everyone sees it charge.
void PdHydraBotsTick(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace hy = pd::hydra;
  if (!pd::chr::RunsSimulants(base)) return;
  for (int n = 0; n < 8; ++n) {
    hy::Bot& b = hy::g_bots[n];
    const uint32_t aibot = pd::chr::AibotOf(base, pd::chr::ChrOfMpNumber(base, 8 + n));
    const bool holds = aibot && pd::player::LoadU32(base, aibot + pd::chr::kAibotWeapon) == hy::kWeapon && PdPhantomAlive(base, 8 + n);
    if (!holds && b.shown < 0) {
      b = {};
      continue;
    }
    b.since60 += dt60;
    if (std::exchange(b.fired, false)) {
      const int loaded = int32_t(pd::player::LoadU32(base, aibot + pd::chr::kAibotLoadedAmmo));
      b.step = std::rand() % (hy::g_rules.steps + 1);
      while (b.step > 0 && loaded < hy::CellsOf(hy::kChain, b.step)) --b.step;
    }
    const bool charging = holds && b.step > 0 && b.since60 > 0.0f && b.since60 < 480.0f;  // not one that has no one to shoot
    const int shown = charging ? std::min(b.step, int(b.since60 / (hy::g_rules.step_time * 60.0f))) : -1;
    if (shown == b.shown) continue;
    b.shown = shown;
    hy::Message m;
    m.kind = hy::kCharging;
    m.value = shown < 0 ? hy::kStopped : uint8_t(shown);
    m.owner = PdGeminiName(base, 8 + n);
    PdHydraSend(ctx, base, m);
  }
}

// What the texts on the screen say (PerfectDarkApp::DrawHydra).
void PdHydraHud(const uint8_t* base) {
  namespace hy = pd::hydra;
  namespace pl = pd::player;
  int show = -1;
  const uint32_t player = pl::Player(base, 0), hand = player + pd::custom::kPlayerHands;
  const bool alive = PdPhantomAlive(base, 0);
  if (alive && base[player + pd::custom::kPlayerWeapon] == hy::kWeapon && !pd::dart::HoldsFire() && hy::g_rules.steps > 0 &&
      int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo)) > 0) {
    const bool marks = (base[hand + pd::psg::kHandFunction] & 1) != 0;
    const int step = hy::g_charge.step;
    hy::g_hud_marks = marks;
    if (hy::g_hud_short > 0) show = hy::g_hud_short;
    else show = step == 0 ? 0 : marks ? hy::ChainsOf(step) : hy::HopsOf(step);
  }
  if (show < 0) hy::g_hud_short = 0;
  hy::g_hud_charge = show;
  const auto mine = hy::g_marks.find(PdGeminiName(base, 0));
  hy::g_hud_marked = alive && mine != hy::g_marks.end() ? mine->second.left : 0;
}
}  // namespace

// Once a frame on every PC (PdTestPlayerTick).
void PdHydraTick(PPCContext& ctx, uint8_t* base) {
  namespace hy = pd::hydra;
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  static int told = -1;  // the charge the other PCs know of (-1 = none)
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) {  // a new level
    hy::Reset();
    told = -1;
  }
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) {
    hy::g_hud_charge = -1;
    hy::g_hud_short = 0;
    hy::g_hud_marked = 0;
    return;
  }
  const float dt60 = pd::phantom::g_dt60;
  const int charge = hy::g_charge.held ? hy::g_charge.step : -1;
  if (charge != told) {
    if (charge >= 0 || hy::g_charge.press60 <= 0.0f) {  // (letting go isn't told: the shot says it)
      hy::Message m;
      m.kind = hy::kCharging;
      m.value = charge < 0 ? hy::kStopped : uint8_t(charge);
      m.owner = PdGeminiName(base, 0);
      PdHydraSend(ctx, base, m);
    }
    told = charge;
  }
  PdHydraHits(ctx, base);
  PdHydraOrbs(ctx, base, dt60);
  PdHydraChains(ctx, base, dt60);
  PdHydraMarks(ctx, base, dt60);
  PdHydraBotsTick(ctx, base, dt60);
  std::vector<hy::Message> inbox;
  inbox.swap(hy::g_inbox);
  for (const hy::Message& m : inbox) PdHydraHandle(ctx, base, m);
  for (hy::Beam& b : hy::g_beams) b.age60 += dt60;
  for (hy::Orb& o : hy::g_orbs) o.age60 += dt60;
  std::erase_if(hy::g_orbs, [](const hy::Orb& o) { return o.age60 >= o.flight60 + hy::kBurst60; });
  std::erase_if(hy::g_beams, [](const hy::Beam& b) { return b.age60 >= hy::kBeam60; });
  while (hy::g_beams.size() > hy::kMostBeams) hy::g_beams.erase(hy::g_beams.begin());
  PdHydraHud(base);
}

namespace {
// The light at the mouth of a Hydra that charges.
uint32_t HydraChargeLight(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t texture, rico::Vec at, rico::Vec camera, int step, float scale) {
  const float clock = pd::dart::g_clock60;
  const float beat = 0.85f + 0.15f * std::sin(clock * (0.15f + 0.08f * float(step)));
  const float size = (3.0f + 3.0f * float(step)) * beat * scale;
  gdl = DartDraw(ctx, base, gdl, texture, DartColour(pd::hydra::kColour, 0.85f), {DartBillboard(at, camera, size, clock * 0.05f)});
  return DartDraw(ctx, base, gdl, texture, DartColour(pd::hydra::kPale, 0.8f), {DartBillboard(at, camera, size * 0.4f, clock * -0.08f)});
}
}  // namespace

namespace {
// Where the gun in the hands is in the world, noted while its matrices are good (as PulsarPoseGun).
struct HydraGun {
  bool known = false;
  float unit = 1.0f;  // one of the mesh's units in the world
  rico::Vec body[4];

  rico::Vec Place(pd::player::Vec p) const {
    const pd::player::Vec o = pd::hydra::kBodyOrigin;
    return body[3] + (body[0] * (p.x - o.x) + body[1] * (p.y - o.y) + body[2] * (p.z - o.z)) * 10.0f;
  }
} hydra_gun;

// The orb of a reload (part 40 of the gun in the hands) and when it went in: for the guns that swallow it.
struct Gulp {
  bool orb_out = false;
  float age60 = 1000.0f;  // since it went in

  void Tick(PPCContext& ctx, uint8_t* base, uint32_t player) {
    const uint32_t hand = player + pd::custom::kPlayerHands;
    const bool reloading = int32_t(pd::player::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload;
    const bool orb = reloading && PsgPartShown(ctx, base, player, 0x28);
    age60 = reloading && orb_out && !orb ? 0.0f : age60 + pd::phantom::g_dt60;
    orb_out = orb;
  }
  // How far a part is swollen (0-1) that starts `start` 60ths after the orb went in and swells for `lasts`.
  float Wave(float start, float lasts) const {
    const float t = (age60 - start) / lasts;
    if (t <= 0.0f || t >= 1.0f) return 0.0f;
    const float wave = std::sin(3.14159265f * t);
    return wave * wave;
  }
};

void HydraNoteGun(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace hy = pd::hydra;
  namespace pl = pd::player;
  const uint32_t hand = player + pd::custom::kPlayerHands, model = hand + pd::custom::kHandGunModel;
  const uint32_t def = pl::LoadU32(base, model + 8), matrices = GuestU32(base, hand + 912);
  constexpr uint32_t kDefNumMatrices = 14;
  hydra_gun.known = false;
  if (!pd::chr::Plausible(def) || !matrices || pl::LoadS16(base, def + kDefNumMatrices) <= int(hy::kOrbJoint)) return;
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  for (uint32_t r = 0; r < 4; ++r) hydra_gun.body[r] = DartFromView(base, player, RicoLoadVec(base, matrices + hy::kBodyJoint * 64 + r * 16));
  hydra_gun.body[3] = hydra_gun.body[3] + camera;
  hydra_gun.unit = rico::Length(hydra_gun.body[0]) * 10.0f;  // the mesh's units are 10 of the matrices'
  hydra_gun.known = hydra_gun.unit > 0.01f && hydra_gun.unit < 100.0f;
  // The orb of a reload has gone in: the gun swallows it. A swelling runs from the belly over the sides to the
  // coil, through the joints that the reload's animation moves too (hydra_model.py joints).
  static Gulp gulp;
  gulp.Tick(ctx, base, player);
  for (const auto& [joint, start, most] : {std::tuple{37u, 0.0f, 0.45f}, {38u, 0.0f, 0.45f}, {35u, 9.0f, 0.38f}, {36u, 9.0f, 0.38f}, {39u, 20.0f, 0.32f}}) {
    const float wave = gulp.Wave(start, 26.0f);
    if (wave <= 0.0f) continue;
    for (uint32_t r = 0; r < 3; ++r) {  // round the joint: its axes grow, its place stays
      const uint32_t row = matrices + joint * 64 + r * 16;
      RicoStoreVec(base, row, RicoLoadVec(base, row) * (1.0f + most * wave));
    }
  }
}
}  // namespace

// ---- Gemini: drawing (pd_gemini.h) ----------------------------------------------------------
namespace {
// The gun in the hands, before it is drawn: when a reload's cell has gone in, a swelling runs from the
// cell over the shell behind it and out along the horns. Those parts of the mesh hang on four joints
// (tools/models/blender/gemini_model.py swelling) that the Phoenix's animation uses for something else,
// so all four are placed here every frame: with the gun's own joint, and grown round their middle line.
void GeminiPoseGun(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace pl = pd::player;
  const uint32_t hand = player + pd::custom::kPlayerHands, model = hand + pd::custom::kHandGunModel;
  const uint32_t def = pl::LoadU32(base, model + 8), matrices = GuestU32(base, hand + 912);
  constexpr uint32_t kDefNumMatrices = 14, kBody = 33;
  if (!pd::chr::Plausible(def) || !matrices || pl::LoadS16(base, def + kDefNumMatrices) <= 39) return;
  static Gulp gulp;
  gulp.Tick(ctx, base, player);
  struct Part {
    uint32_t joint;
    rico::Vec origin;    // where the joint is in the mesh
    float x, y;          // the line it grows round, along the gun
    float start, most;   // when it swells after the cell went in (60ths), and by how much
  };
  constexpr float kLasts = 24.0f;
  static const Part kParts[] = {{38, {6.088f, 3.360f, 0.546f}, 0.0f, 4.4f, 0.0f, 0.30f},
                                {39, {6.088f, 3.353f, 11.171f}, 0.0f, 4.8f, 9.0f, 0.34f},
                                {35, {2.437f, 3.195f, 2.512f}, 4.8f, 4.5f, 12.0f, 0.40f},
                                {36, {2.790f, 3.099f, 8.727f}, -4.8f, 4.5f, 12.0f, 0.40f}};
  const rico::Vec from{0.0f, 2.445f, -8.987f};  // the gun's joint in the mesh
  rico::Vec body[4];
  for (uint32_t r = 0; r < 4; ++r) body[r] = RicoLoadVec(base, matrices + kBody * 64 + r * 16);
  for (const Part& p : kParts) {
    const float k = 1.0f + p.most * gulp.Wave(p.start, kLasts);
    const uint32_t joint = matrices + p.joint * 64;
    RicoStoreVec(base, joint, body[0] * k);
    RicoStoreVec(base, joint + 16, body[1] * k);
    RicoStoreVec(base, joint + 32, body[2]);
    // The joint goes where the middle line stays put (the matrices' units are a tenth of the mesh's).
    RicoStoreVec(base, joint + 48, body[3] + (body[0] * (p.x - from.x + (p.origin.x - p.x) * k) + body[1] * (p.y - from.y + (p.origin.y - p.y) * k) +
                                              body[2] * (p.origin.z - from.z)) * 10.0f);
  }
}

// The two strands, amber (0) and cyan (1), that wind round the line from a to b: the points of one of
// them from t0 to t1 (0 = at a, 1 = at b).
std::vector<rico::Vec> GeminiStrand(rico::Vec a, rico::Vec b, int which, float t0, float t1, float turns, float spin, float radius,
                                    float sag) {
  constexpr float kPi = 3.1415927f;
  rico::Vec u, v;
  pd::shredder::Across(pd::shredder::Unit(b - a), &u, &v);
  const int pieces = std::clamp(int((t1 - t0) * turns * 13.0f), 4, 64);
  std::vector<rico::Vec> out;
  for (int i = 0; i <= pieces; ++i) {
    const float t = t0 + (t1 - t0) * float(i) / float(pieces);
    const float angle = 2.0f * kPi * (t * turns + spin) + kPi * float(which);
    const float r = radius * std::sqrt(std::max(0.0f, std::sin(kPi * std::clamp(t, 0.02f, 0.98f))));  // they meet at both ends
    rico::Vec p = a + (b - a) * t + (u * std::cos(angle) + v * std::sin(angle)) * r;
    p.y -= sag * std::sin(kPi * t);
    out.push_back(p);
  }
  return out;
}

// Both strands from t0 to t1. All of it in four draws, however long.
uint32_t GeminiTwist(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t texture, rico::Vec camera, rico::Vec a, rico::Vec b,
                     float t0, float t1, float turns, float spin, float radius, float sag, float width, float alpha) {
  if (t1 - t0 < 0.001f || alpha < 0.02f) return gdl;
  for (int which = 0; which < 2; ++which) {
    gdl = DartBeams(ctx, base, gdl, texture, camera, {GeminiStrand(a, b, which, t0, t1, turns, spin, radius, sag)},
                    which ? pd::gemini::kCyan : pd::gemini::kAmber, width, alpha);
  }
  return gdl;
}

// The mark over a bound fighter's head: a small see-through pyramid that points down at them and turns
// slowly, as large on the screen from afar as from 500 units. `struck` (0-1): an echo has just hit them.
// `walls`: hidden by walls.
uint32_t GeminiMark(PPCContext& ctx, uint8_t* base, uint32_t gdl, const DartTextures& tex, rico::Vec camera, rico::Vec head,
                    uint32_t rgb, float struck, bool walls) {
  const float away = rico::Length(head - camera);
  if (away < 1.0f) return gdl;
  const float calm = 6.5f * pd::gemini::g_mark_size * std::max(1.0f, away / 500.0f);
  const rico::Vec up{0.0f, 1.0f, 0.0f}, over = head + up * (38.0f + calm * 1.5f);  // (above the name)
  // Drawn a little nearer to the camera, and smaller by as much: it looks the same, but a low ceiling
  // doesn't cut its top off.
  const float nearer = 1.0f - std::min(60.0f / away, 0.3f);
  const rico::Vec at = camera + (over - camera) * nearer;
  const float size = calm * (1.0f + 0.8f * struck) * nearer;

  // Its corners: the tip, and the square on top (0-3, round it).
  const rico::Vec tip = at - up * (size * 1.25f);
  rico::Vec top[4];
  for (int i = 0; i < 4; ++i) {
    const float angle = pd::gemini::g_clock60 / 60.0f * 0.9f + 1.5707963f * float(i);
    top[i] = at + up * (size * 0.95f) + rico::Vec{std::cos(angle), 0.0f, std::sin(angle)} * (size * 1.15f);
  }
  // Its faces. All are see-through, so the far ones are drawn first, darker, and show through the near
  // ones; each has its own shade by where it looks, as if lit from above and one side.
  struct Face {
    ShredQuad quad;
    float shade;
    bool faces_us;
  };
  std::vector<Face> faces;
  const auto add = [&](rico::Vec a, rico::Vec b, rico::Vec c, rico::Vec d) {  // a quad is the triangles (a, c, d) and (a, d, b)
    Face f;
    f.quad.corner[0] = a, f.quad.corner[1] = b, f.quad.corner[2] = c, f.quad.corner[3] = d;
    for (int i = 0; i < 4; ++i) f.quad.s[i] = f.quad.t[i] = 0.5f;  // the texture's middle, which is solid: a plain colour
    rico::Vec out = pd::shredder::Unit(pd::shredder::Cross(c - a, d - a));
    if (rico::Dot(out, a - at) < 0.0f) out = out * -1.0f;
    f.shade = 0.5f + 0.5f * rico::Dot(out, pd::shredder::Unit({0.6f, 0.7f, 0.4f}));
    f.faces_us = rico::Dot(out, camera - a) > 0.0f;
    faces.push_back(f);
  };
  for (int i = 0; i < 4; ++i) add(tip, top[(i + 1) % 4], top[i], top[(i + 1) % 4]);
  add(top[0], top[1], top[3], top[2]);
  const auto mix = [](uint32_t from, uint32_t to, float t) {
    uint32_t out = 0;
    for (int shift = 0; shift < 24; shift += 8) {
      const float a = float(from >> shift & 255), b = float(to >> shift & 255);
      out |= uint32_t(a + (b - a) * std::clamp(t, 0.0f, 1.0f)) << shift;
    }
    return out;
  };
  constexpr float kFine = 40.0f;  // steps a unit (ShredDrawQuads)
  gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(rgb, 0.15f + 0.65f * struck), {DartBillboard(at, camera, size * 2.6f)}, 10.0f, walls);
  for (const bool near_ones : {false, true}) {
    for (const Face& f : faces) {
      if (f.faces_us != near_ones) continue;
      const uint32_t dark = mix(0x000000, rgb, 0.6f + 0.4f * f.shade), colour = mix(dark, 0xFFFFFF, 0.3f * f.shade * f.shade + 0.2f * struck);
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(colour, (near_ones ? 0.62f : 0.5f) + 0.25f * struck), {f.quad}, kFine, walls);
    }
  }
  // Its edges, thin and bright: they keep its shape readable from afar.
  std::vector<ShredQuad> edges;
  for (int i = 0; i < 4; ++i) {
    DartStrip({tip, top[i]}, camera, size * 0.07f, edges);
    DartStrip({top[i], top[(i + 1) % 4]}, camera, size * 0.07f, edges);
  }
  for (ShredQuad& q : edges) {
    for (int i = 0; i < 4; ++i) q.s[i] = q.t[i] = 0.5f;
  }
  return DartDraw(ctx, base, gdl, tex.spark, DartColour(mix(rgb, 0xFFFFFF, 0.35f + 0.3f * struck), 0.9f), edges, kFine, walls);
}
}  // namespace

// The player's render (r3 = the display list): the shots, the marks, and what a bond shows for a moment.
uint32_t PdGeminiRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace gm = pd::gemini;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (player && player == pl::Player(base, 0) && base[player + pd::custom::kPlayerWeapon] == gm::kWeapon) GeminiPoseGun(ctx, base, player);
  if (gm::g_bonds.empty() && gm::g_shots.empty() && gm::g_shocks.empty() && gm::g_stopped.empty()) return gdl;
  const DartTextures tex = DartTexturesFor(base);
  if (!player || !tex.beam) return gdl;
  ShredWantTextures(ctx, base, {tex.beam, tex.ring, tex.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const std::string me = PdGeminiName(base, 0);
  const auto vec = [](const pl::Vec& v) { return rico::Vec{v.x, v.y, v.z}; };
  // Where the cord ends on a fighter. On this PC's own player: below the view, not through it.
  const auto end = [&](const std::string& who, rico::Vec* at) {
    pl::Vec chest;
    if (!PdGeminiChest(base, who, &chest)) return false;
    *at = vec(chest);
    if (who == me) at->y -= 35.0f;
    return true;
  };

  for (const gm::Shot& shot : gm::g_shots) {
    const rico::Vec from = vec(shot.from), to = vec(shot.to);
    const float length = rico::Length(to - from);
    if (length < 5.0f) continue;
    const float flight = std::min(gm::kShotFlight60, length / gm::kShotSpeed);
    const float head = std::min(1.0f, shot.age60 / std::max(0.5f, flight));  // where the sparks are (1 = arrived)
    const float after = std::max(0.0f, shot.age60 - flight) / gm::kShotFade60;   // 0-1 after that
    if (after >= 1.0f) continue;
    const float tail = std::max(0.0f, head - std::min(0.5f, 110.0f / length));   // the sparks' own length
    const float turns = std::clamp(length / 110.0f, 1.5f, 6.0f), spin = gm::g_clock60 / -40.0f, radius = 4.0f + 7.0f * after;
    gdl = GeminiTwist(ctx, base, gdl, tex.beam, camera, from, to, 0.0f, tail, turns, spin, radius, 0.0f, 0.35f, 0.5f * (1.0f - after));
    gdl = GeminiTwist(ctx, base, gdl, tex.beam, camera, from, to, tail, head, turns, spin, radius, 0.0f, 1.2f, 1.0f - after);
    if (head < 1.0f) continue;
    const rico::Vec at = to - pd::shredder::Unit(to - from) * 3.0f;  // where it hit: two rings
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(gm::kAmber, 1.0f - after), {DartBillboard(at, camera, 4.0f + 34.0f * after)});
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(gm::kCyan, 1.0f - after), {DartBillboard(at, camera, 2.0f + 20.0f * after)});
  }

  for (const auto& [owner, bond] : gm::g_bonds) {
    rico::Vec a, b;
    if (bond.age60 < gm::kFlash60 && end(bond.a, &a) && end(bond.b, &b) && rico::Length(b - a) > 20.0f) {
      // Just tied: the cord shows who is bound to whom, and fades.
      const float length = rico::Length(b - a), left = 1.0f - bond.age60 / gm::kFlash60;
      gdl = GeminiTwist(ctx, base, gdl, tex.beam, camera, a, b, 0.0f, 1.0f, std::clamp(length / 90.0f, 2.0f, 6.0f), gm::g_clock60 / 40.0f,
                        4.0f + 8.0f * (1.0f - left), std::min(40.0f, length * 0.04f), 1.4f * left + 0.3f, left);
    }
    for (const std::string& who : {bond.a, bond.b}) {
      const int n = PdGeminiNumber(base, who);
      const uint32_t chr = PdGeminiChr(base, who);
      rico::Vec feet, head;
      if (n == 0 || !chr || !PsgBody(base, n, &feet, &head)) continue;  // (nobody sees their own: the HUD tells them)
      if (pl::LoadU32(base, chr + pd::cham::kChrHidden) & pd::cham::kChrHiddenCloaked) continue;
      const int which = who == bond.a ? 0 : 1;
      gdl = GeminiMark(ctx, base, gdl, tex, camera, head, which ? gm::kCyan : gm::kAmber, bond.struck60[which] / gm::Bond::kStruck60,
                       !bond.Has(me));
    }
  }

  // The shocks: from the dead one to the other, or from the middle of a severed bond to both ends.
  // Bright at the head, dying away behind it.
  for (const gm::Shock& shock : gm::g_shocks) {
    const rico::Vec from = vec(shock.from);
    const float head = std::min(1.0f, shock.age60 / shock.Arrives60());
    for (const std::string& who : {shock.bond.a, shock.bond.b}) {
      rico::Vec to;
      if (who == shock.dead || !end(who, &to)) continue;
      const float length = rico::Length(to - from);
      if (length < 20.0f) continue;
      const float turns = std::clamp(length / 160.0f, 1.0f, 6.0f), spin = gm::g_clock60 / -25.0f, front = std::max(0.0f, head - 0.3f);
      gdl = GeminiTwist(ctx, base, gdl, tex.beam, camera, from, to, 0.0f, front, turns, spin, 7.0f, 0.0f, 0.8f, 0.45f);
      gdl = GeminiTwist(ctx, base, gdl, tex.beam, camera, from, to, front, head, turns, spin, 12.0f, 0.0f, 2.2f, 1.0f);
      const rico::Vec at = from + (to - from) * head;
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(who == shock.bond.a ? gm::kAmber : gm::kCyan, 0.9f), {DartBillboard(at, camera, 30.0f, spin)});
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, 0.9f), {DartBillboard(at, camera, 13.0f, -spin)});
    }
    if (shock.dead.empty()) {  // severed: it bursts in the middle
      gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(0xFFFFFF, 1.0f - head), {DartBillboard(from, camera, 10.0f + 60.0f * head)});
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, 1.0f - head), {DartBillboard(from, camera, 45.0f * (1.0f - 0.5f * head))});
    }
  }

  // A shot the immunity stopped: a small spark of both colours on whoever it hit.
  for (const gm::Stopped& s : gm::g_stopped) {
    rico::Vec at;
    if (s.who == me || !end(s.who, &at)) continue;
    const float t = s.age60 / gm::kStopped60;
    at = at + pd::shredder::Unit(camera - at) * 25.0f;  // before the body, not in it
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(gm::kAmber, 1.0f - t), {DartBillboard(at, camera, 10.0f + 22.0f * t)});
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(gm::kCyan, 1.0f - t), {DartBillboard(at, camera, 6.0f + 14.0f * t)});
  }
  return gdl;
}

// In the player's render (PdRenderBeams): shots, hops, marks and others' charging guns.
uint32_t PdHydraRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace hy = pd::hydra;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player) return gdl;
  const bool held = base[player + pd::custom::kPlayerWeapon] == hy::kWeapon;
  if (held && player == pl::Player(base, 0)) HydraNoteGun(ctx, base, player);
  if (!held && hy::g_beams.empty() && hy::g_orbs.empty() && hy::g_marks.empty() && hy::g_charging.empty()) return gdl;
  const DartTextures tex = DartTexturesFor(base);
  if (!tex.beam) return gdl;
  ShredWantTextures(ctx, base, {tex.beam, tex.ring, tex.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float clock = pd::dart::g_clock60;

  for (const hy::Beam& b : hy::g_beams) {
    const float age = b.age60 / hy::kBeam60, alpha = std::clamp(1.0f - age * age, 0.0f, 1.0f);
    rico::Vec from = HydraVec(b.from), to = HydraVec(b.to);
    // It stays on its gun, and on whom it hit.
    const bool mine = !b.owner.empty() && PdGeminiNumber(base, b.owner) == 0;
    if (rico::Vec muzzle; mine ? held && DartMuzzle(base, b.owner, &muzzle) : !b.owner.empty() && DartSeenMuzzle(base, b.owner, &muzzle)) from = muzzle;
    if (pl::Vec chest; !b.who.empty() && PdGeminiNumber(base, b.who) != 0 && PdGeminiChest(base, b.who, &chest)) to = HydraVec(chest);
    const float length = rico::Length(to - from);
    if (length < 1.0f) continue;
    // A straight laser. (In a few pieces: a quad reaches 3200 units at most, ShredDrawQuads.)
    const int pieces = std::clamp(int(length / 800.0f) + 1, 2, 24);
    std::vector<rico::Vec> line;
    for (int i = 0; i <= pieces; ++i) line.push_back(from + (to - from) * (float(i) / float(pieces)));
    gdl = DartBeams(ctx, base, gdl, tex.beam, camera, {line}, hy::kColour, 1.7f * b.strong * (1.0f - 0.5f * age), alpha);
    const float flash = 26.0f * b.strong * (1.0f + 0.6f * age), turn = float(b.seed % 7u);
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(hy::kColour, alpha), {DartBillboard(to, camera, flash, turn)});
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(hy::kPale, alpha), {DartBillboard(to, camera, flash * 0.45f, turn + 0.5f)});
  }

  // A mark on its way: an orb with a short tail, and the motes that will circle whom it hits.
  for (const hy::Orb& o : hy::g_orbs) {
    rico::Vec from = HydraVec(o.from), to = HydraVec(o.to);
    if (rico::Vec muzzle; o.age60 < 6.0f && PdGeminiNumber(base, o.owner) == 0 && held && DartMuzzle(base, o.owner, &muzzle)) from = muzzle;
    if (pl::Vec chest; !o.who.empty() && PdGeminiNumber(base, o.who) != 0 && PdGeminiChest(base, o.who, &chest)) to = HydraVec(chest);
    const rico::Vec way = to - from;
    const float length = std::max(1.0f, rico::Length(way)), t = std::min(1.0f, o.age60 / o.flight60);
    const rico::Vec at = from + way * t;
    if (t >= 1.0f) {  // it bursts
      const float age = (o.age60 - o.flight60) / hy::kBurst60, alpha = std::clamp(1.0f - age, 0.0f, 1.0f);
      gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(hy::kColour, alpha), {DartBillboard(at, camera, 14.0f + 50.0f * age)});
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(hy::kPale, alpha), {DartBillboard(at, camera, 22.0f * (1.0f - 0.5f * age), clock * 0.05f)});
      continue;
    }
    const float grown = std::min(1.0f, 0.35f + o.age60 / 8.0f), beat = 1.0f + 0.12f * std::sin(clock * 0.5f);
    const float tail = std::min(110.0f, length * t);
    gdl = DartBeams(ctx, base, gdl, tex.beam, camera, {{at - way * (tail / length), at - way * (0.45f * tail / length), at}}, hy::kColour, 2.6f * grown, 0.45f);
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(hy::kColour, 1.0f), {DartBillboard(at, camera, 24.0f * grown * beat, clock * 0.08f)});
    gdl = DartDraw(ctx, base, gdl, tex.ring, DartColour(hy::kColour, 0.8f), {DartBillboard(at, camera, 11.0f * grown * beat)});
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(0xFFFFFF, 1.0f), {DartBillboard(at, camera, 10.0f * grown, clock * -0.1f)});
    rico::Vec u, v;
    pd::shredder::Across(pd::shredder::Unit(way), &u, &v);
    std::vector<ShredQuad> motes;
    for (int i = 0; i < std::min(o.motes, 12); ++i) {
      const float turn = clock * 0.35f + 6.2831853f * float(i) / float(std::max(1, std::min(o.motes, 12)));
      motes.push_back(DartBillboard(at + (u * std::cos(turn) + v * std::sin(turn)) * (17.0f * grown), camera, 7.0f * grown));
    }
    gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(hy::kPale, 1.0f), motes);
  }

  // A mark: one mote for each chain it still holds, on a slow ring round its bearer (not round this PC's
  // own eyes: its player reads it).
  for (const auto& [who, k] : hy::g_marks) {
    pl::Vec chest;
    if (PdGeminiNumber(base, who) == 0 || !PdGeminiChest(base, who, &chest)) continue;
    const rico::Vec middle = HydraVec(chest);
    const float bright = k.age60 < 20.0f ? k.age60 / 20.0f : 1.0f, struck = k.flash60 / hy::kBeam60;
    for (int i = 0; i < k.left; ++i) {
      std::vector<rico::Vec> tail;
      for (int j = 0; j < 6; ++j) {  // the mote, and where it just was
        const float turn = clock * 0.055f + 6.2831853f * float(i) / float(k.left) - 0.11f * float(j);
        const float round = 42.0f + 25.0f * struck;
        tail.push_back(middle + rico::Vec{std::cos(turn) * round, 14.0f * std::sin(turn * 2.0f + float(i)), std::sin(turn) * round});
      }
      gdl = DartBeams(ctx, base, gdl, tex.beam, camera, {tail}, hy::kColour, 0.9f, 0.7f * bright);
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(hy::kColour, bright), {DartBillboard(tail[0], camera, 13.0f + 10.0f * struck, clock * 0.05f)});
      gdl = DartDraw(ctx, base, gdl, tex.spark, DartColour(hy::kPale, bright), {DartBillboard(tail[0], camera, 6.0f, clock * -0.07f)});
    }
  }

  for (const auto& [who, step] : hy::g_charging) {  // (this PC's own is drawn over its gun: PdHydraGunRender)
    rico::Vec at;
    if (PdGeminiNumber(base, who) != 0 && DartMuzzle(base, who, &at)) gdl = HydraChargeLight(ctx, base, gdl, tex.spark, at, camera, step, 1.6f);
  }
  return gdl;
}

// Right after the game drew the held gun (PdHookRenderOnGun): the lights in the pits on its side while it charges.
// Each step lights one more, the next one already glimmers. The gun can't hide what is drawn here, so a light
// deep in a pit is drawn flat in the pit's opening, moved to where the eye sees the floor through it: it never
// lies over the rim, and it shifts against it as the gun sways.
uint32_t PdHydraGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace hy = pd::hydra;
  const uint32_t player = pd::player::LoadU32(base, pd::player::kGVars + 1188);
  if (!player || player != pd::player::Player(base, 0) || base[player + pd::custom::kPlayerWeapon] != hy::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0 || !hy::g_charge.held) return gdl;
  const DartTextures tex = DartTexturesFor(base);
  if (!tex.beam) return gdl;
  ShredWantTextures(ctx, base, {tex.beam, tex.ring, tex.spark});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const int step = hy::g_charge.step;
  if (!hydra_gun.known || !pd::fileoverride::Get().texture_slots.count(hy::kTexGun)) {  // the Callisto's own body has no pores
    rico::Vec at;
    return DartMuzzle(base, PdGeminiName(base, 0), &at) ? HydraChargeLight(ctx, base, gdl, tex.spark, at, camera, step, 0.6f) : gdl;
  }
  const uint32_t disc = PsgTexturesFor(base).core;  // a plain white disc
  ShredWantTextures(ctx, base, {disc, disc, disc});
  constexpr float kFine = 100.0f;  // steps a unit: the gun is small and right before the camera
  const float clock = pd::dart::g_clock60, reached = hy::g_charge.held60 / std::max(1.0f, hy::g_rules.step_time * 60.0f);
  for (int k = 0; k < 3; ++k) {
    const float lit = k < step ? 1.0f : k == step ? 0.45f * std::clamp(reached - float(k), 0.0f, 1.0f) : 0.0f;
    if (lit <= 0.02f) continue;
    const rico::Vec top = hydra_gun.Place(hy::kPits[k].top), floor = hydra_gun.Place(hy::kPits[k].floor);
    const rico::Vec out = pd::shredder::Unit(top - floor), across = pd::shredder::Unit(pd::shredder::Cross(out, hydra_gun.body[2])), along = pd::shredder::Cross(out, across);
    const float size = hy::kPits[k].size * hydra_gun.unit, above = rico::Dot(camera - top, out), depth = rico::Length(top - floor);
    if (above <= 0.0f) continue;  // seen from below
    // Where the line from the eye to the floor passes the opening; at most half its width from the middle.
    rico::Vec shift = (camera - floor) * (depth / (above + depth)) - out * depth;
    if (const float off = rico::Length(shift); off > 0.5f * size) shift = shift * (0.5f * size / off);
    const float beat = 0.90f + 0.10f * std::sin(clock * 0.2f + float(k));
    const auto light = [&](rico::Vec at, float wide, uint32_t colour, float alpha) {
      ShredQuad q;
      for (int i = 0; i < 4; ++i) {
        q.corner[i] = at + across * (i & 1 ? wide : -wide) + along * (i >> 1 ? wide : -wide);
        q.s[i] = float(i & 1);
        q.t[i] = float(i >> 1);
      }
      gdl = DartDraw(ctx, base, gdl, disc, DartColour(colour, alpha), {q}, kFine);
    };
    // Plain discs, one in the other: together a soft round glow, deep magenta on the walls and pale on the floor.
    light(top + shift * 0.2f, size * 0.95f, hy::kColour, 0.30f * lit);
    light(top + shift * 0.4f, size * 0.82f, hy::kColour, 0.40f * lit);
    light(top + shift * 0.7f, size * 0.68f, hy::kColour, 0.70f * lit);
    light(top + shift, size * 0.50f * beat, hy::kPale, 0.45f * lit);
    light(top + shift, size * 0.34f * beat, hy::kPale, 0.80f * lit);
  }
  return gdl;
}


// ---- The gas weapon (pd_gas.h) ----------------------------------------------------------------------------
REXCVAR_DEFINE_INT32(pd_gas_radius, 350, "PerfectDark", "Toxious N5: how far the gas spreads from its mine, units");
REXCVAR_DEFINE_DOUBLE(pd_gas_opens, 0.5, "PerfectDark", "Toxious N5: a mine opens this long after it stuck, seconds");
REXCVAR_DEFINE_DOUBLE(pd_gas_grows, 1.5, "PerfectDark", "Toxious N5: the cloud needs this long to its full size, seconds");
REXCVAR_DEFINE_DOUBLE(pd_gas_lasts, 12.0, "PerfectDark", "Toxious N5: the cloud stays this long at its full size, seconds");
REXCVAR_DEFINE_DOUBLE(pd_gas_thins, 1.0, "PerfectDark", "Toxious N5: the cloud needs this long to thin out, seconds");
REXCVAR_DEFINE_DOUBLE(pd_gas_poison, 1.0, "PerfectDark", "Toxious N5: the poison's damage a second (8 = full health)");
REXCVAR_DEFINE_INT32(pd_gas_near, 150, "PerfectDark", "Toxious N5: it hides nobody who is this near, units");
REXCVAR_DEFINE_INT32(pd_gas_lights, 1, "PerfectDark", "Toxious N5: what sets it on fire: 0 any shot or blast, 1 the Igniter and blasts, 2 only the Igniter");
REXCVAR_DEFINE_DOUBLE(pd_gas_fire, 4.0, "PerfectDark", "Toxious N5: the damage of the fire's burst in the middle of the cloud (8 = full health)");
REXCVAR_DEFINE_DOUBLE(pd_gas_fire_edge, 2.0, "PerfectDark", "Toxious N5: the damage of the fire's burst at the edge of the cloud");
REXCVAR_DEFINE_DOUBLE(pd_gas_burns, 2.5, "PerfectDark", "Toxious N5: the place burns on this long after the burst, seconds");
REXCVAR_DEFINE_DOUBLE(pd_gas_burn, 3.0, "PerfectDark", "Toxious N5: the damage a second of the fire that burns on (8 = full health)");
REXCVAR_DEFINE_INT32(pd_gas_most, 1, "PerfectDark", "Toxious N5: the most mines one player has out at once; one more and the oldest thins out");
REXCVAR_DEFINE_DOUBLE(pd_gas_shot, 0.5, "PerfectDark", "Toxious N5: the Igniter's own damage (8 = full health)");
REXCVAR_DEFINE_INT32(pd_gas_speed, 1400, "PerfectDark", "Toxious N5: how fast a mine is thrown, units a second");
REXCVAR_DEFINE_DOUBLE(pd_gas_wait, 0.8, "PerfectDark", "Toxious N5: the time between two mines, seconds");
REXCVAR_DEFINE_INT32(pd_gas_clip, 2, "PerfectDark", "Toxious N5: its clip, mines");
REXCVAR_DEFINE_INT32(pd_gas_max_ammo, 6, "PerfectDark", "Toxious N5: the most mines a player carries, the clip's included");
REXCVAR_DEFINE_INT32(pd_gas_pickup_mines, 2, "PerfectDark", "Toxious N5: mines in a pickup");
REXCVAR_DEFINE_INT32(pd_gas_rounds, 8, "PerfectDark", "Toxious N5: the Igniter's magazine, rounds");

namespace {
bool gas_hosting = false;
pd::gas::Rules gas_sent;
uint32_t gas_poll_frames = 0;

pd::gas::Rules PdGasOwnRules() {
  pd::gas::Rules r;
  r.radius = std::clamp(REXCVAR_GET(pd_gas_radius), 100, 800);
  r.opens = float(std::clamp(REXCVAR_GET(pd_gas_opens), 0.0, 60.0));
  r.grows = float(std::clamp(REXCVAR_GET(pd_gas_grows), 0.1, 30.0));
  r.lasts = float(std::clamp(REXCVAR_GET(pd_gas_lasts), 0.0, 300.0));
  r.thins = float(std::clamp(REXCVAR_GET(pd_gas_thins), 0.1, 30.0));
  r.poison = float(std::clamp(REXCVAR_GET(pd_gas_poison), 0.0, 100.0));
  r.near_to = std::clamp(REXCVAR_GET(pd_gas_near), 0, 5000);
  r.lights = std::clamp(REXCVAR_GET(pd_gas_lights), 0, 2);
  r.fire = float(std::clamp(REXCVAR_GET(pd_gas_fire), 0.0, 100.0));
  r.fire_edge = float(std::clamp(REXCVAR_GET(pd_gas_fire_edge), 0.0, 100.0));
  r.burns = float(std::clamp(REXCVAR_GET(pd_gas_burns), 0.0, 60.0));
  r.burn = float(std::clamp(REXCVAR_GET(pd_gas_burn), 0.0, 100.0));
  r.most = std::clamp(REXCVAR_GET(pd_gas_most), 1, 6);
  r.shot = float(std::clamp(REXCVAR_GET(pd_gas_shot), 0.0, 100.0));
  r.speed = std::clamp(REXCVAR_GET(pd_gas_speed), 200, 6000);
  r.wait = float(std::clamp(REXCVAR_GET(pd_gas_wait), 0.1, 30.0));
  r.clip = std::clamp(REXCVAR_GET(pd_gas_clip), 1, 20);
  r.carry_most = std::max(r.clip, std::clamp(REXCVAR_GET(pd_gas_max_ammo), 1, 200));
  r.pickup_mines = std::clamp(REXCVAR_GET(pd_gas_pickup_mines), 1, 100);
  r.rounds = std::clamp(REXCVAR_GET(pd_gas_rounds), 1, 100);
  return r;
}
void PdGasLogRules(const char* who, const pd::gas::Rules& r) {
  REXLOG_INFO("[gas] {}: radius {}, opens {:.2f} s, grows {:.2f} s, lasts {:.2f} s, thins {:.2f} s; poison {:.2f} a second, near {}; lit by {}, burst {:.2f} / "
              "{:.2f}, burns on {:.2f} s, {:.2f} a second; most {}; shot {:.2f}; mine speed {}, wait {:.2f} s, clip {}, carries {}, pickup {}; {} rounds", who, r.radius, r.opens, r.grows,
              r.lasts, r.thins, r.poison, r.near_to, r.lights, r.fire, r.fire_edge, r.burns, r.burn, r.most, r.shot, r.speed, r.wait, r.clip, r.carry_most,
              r.pickup_mines, r.rounds);
}

// The host sends its rules, a joined PC uses them (as PdPsgRulesFrame).
void PdGasRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace gas = pd::gas;
  const gas::Rules own = PdGasOwnRules();
  if (netplay::IsHostingSession()) {
    if (!gas_hosting || own != gas_sent) {
      const std::vector<uint8_t> blob = gas::EncodeBlob(own);
      netplay::SetHostBlob(gas::kBlobKey, blob.data(), blob.size());
      PdGasLogRules("hosting: rules sent to the joined PCs", own);
      gas_hosting = true;
      gas_sent = own;
    }
    gas::g_rules = own;
    return;
  }
  gas_hosting = false;
  if (!netplay::IsJoinedSession()) {
    gas::g_rules = own;
    return;
  }
  if (++gas_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  gas::Rules host;
  const bool heard = netplay::LatestHostBlob(gas::kBlobKey, &blob) && gas::DecodeBlob(blob.data, &host);
  if (host != gas::g_rules) PdGasLogRules(heard ? "joined: the host's rules" : "joined: default rules (nothing heard)", host);
  gas::g_rules = host;
}
}  // namespace

// Each frame (game thread, PdNoteGameFrame): the rules.
void PdGasFrame(uint8_t* base) {
  PdGasRulesFrame();
  if (!pd::custom::g_installed) return;
  pd::gas::ApplyEachFrame(base);
  pd::gas::InstallBlast(base);
}

// The player's trigger (0x820F4190, after the Hydra's). Only the mines' is ours, as the Pulsar's; the
// Igniter is an ordinary shot.
uint32_t PdGasTrigger(uint8_t* base, uint32_t trigger) {
  namespace gas = pd::gas;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, kGVarsCurrentPlayer);
  if (!player || player != pl::Player(base, 0) || GuestU32(base, kGVarsMpRunning) == 0) return trigger;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  if (base[player + pd::custom::kPlayerWeapon] != gas::kWeapon || GuestU32(base, player + kPlayerIsDead) != 0 ||
      pd::dart::HoldsFire() || (base[hand + pd::psg::kHandFunction] & 1) == gas::kIgniter) {
    gas::g_trigger.was = gas::g_trigger.blocked = true;  // a trigger still held when the mines come back doesn't count
    return trigger;
  }
  const int mines = int32_t(pl::LoadU32(base, hand + gas::kHandMines));
  const bool idle = pl::LoadU32(base, hand + pd::psg::kHandState) == 0;
  return gas::Press(gas::g_trigger, trigger != 0, mines, idle) ? 1 : 0;
}

// The weapon was picked up by this PC's player (0x8221D020, where the game gives the SuperDragon its second
// ammo): rounds for the Igniter too.
void PdGasPickedUp(PPCContext& ctx, uint8_t* base) {
  constexpr int kRounds = 16;
  const auto ask = [&](auto&& function, uint32_t a, uint32_t b) {
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x400;
    call.r3.u64 = a;
    call.r4.u64 = b;
    function(call, base);
    return int32_t(call.r3.u32);
  };
  const int held = ask(sub_821778A8, pd::gas::kPistolAmmo, 0), most = ask(sub_821779C8, pd::gas::kPistolAmmo, 0);
  if (held < most) ask(sub_8217D528, pd::gas::kPistolAmmo, uint32_t(held + kRounds));  // (it keeps to the most itself)
}

// ---- Who sees whom, and shots and blasts that may light it ----
namespace {
rico::Vec GasBody(const uint8_t* base, int n, bool* there) {  // the middle of a fighter's chest
  rico::Vec feet, head;
  *there = PsgBody(base, n, &feet, &head);
  return *there ? feet + (head - feet) * 0.7f : rico::Vec{};
}
}  // namespace

// Is one fighter hidden from another by gas (chrs)?
bool PdGasHides(const uint8_t* base, uint32_t viewer, uint32_t target) {
  if (pd::gas::g_mines.empty()) return false;
  bool a_there, b_there;
  const rico::Vec a = GasBody(base, PdPhantomNumberOfChr(base, viewer), &a_there), b = GasBody(base, PdPhantomNumberOfChr(base, target), &b_there);
  return a_there && b_there && pd::gas::Hides(a, b);
}

// chr_has_los_to_chr's answer (0x821184E8), asked for every name tag and by the simulants.
void PdGasSees(const uint8_t* base, uint32_t viewer, uint32_t target, uint32_t& seen) {
  if (!seen || !PdGasHides(base, viewer, target)) return;
  seen = 0;
}

// What the player aims at (0x8218B460, player + 5708: the crosshair and the auto-aim follow it): nobody, if
// gas hides them.
void PdGasAimed(uint8_t* base, uint32_t player) {
  namespace pl = pd::player;
  constexpr uint32_t kPlayerAimedAt = 5708;
  if (pd::gas::g_mines.empty() || !pd::chr::Plausible(player)) return;
  const uint32_t prop = pl::LoadU32(base, player + kPlayerAimedAt), own = pl::LoadU32(base, player + pd::crossbow::kPlayerProp);
  if (!pd::chr::Plausible(prop) || !pd::chr::Plausible(own)) return;
  if (base[prop] != 3 && base[prop] != 6) return;  // a simulant, a player
  if (!PdGasHides(base, pl::LoadU32(base, own + 4), pl::LoadU32(base, prop + 4))) return;
  pl::StoreU32(base, player + kPlayerAimedAt, 0);
}

// A shot of a fighter this PC runs: the tick looks which gas it went through.
void PdGasNoteShot(const uint8_t* base, int n, const pd::player::Vec& from, const pd::player::Vec& to, bool igniter) {
  namespace gas = pd::gas;
  if (n < 0) return;
  if (igniter) {  // a flare: it lights what it touches as it flies (PdGasTick)
    if (gas::g_flares_due.size() < 16) gas::g_flares_due.push_back({PulsarVec(from), PulsarVec(to), PdGeminiName(base, n), true});
    return;
  }
  if (gas::g_mines.empty() || !gas::ShotLights(false) || gas::g_shots.size() >= 64) return;
  gas::g_shots.push_back({PulsarVec(from), PulsarVec(to), PdGeminiName(base, n), igniter});
}
void PdGasNoteBotShot(const uint8_t* base, uint32_t chr, const pd::player::Vec& from, const pd::player::Vec& to) {
  if (pd::chr::RunsSimulants(base)) PdGasNoteShot(base, PdPhantomNumberOfChr(base, chr), from, to, false);
}
// Every explosion, on every PC (0x8214A0A0): `type` = its row.
void PdGasNoteBoom(const pd::player::Vec& at, float radius, int type) {
  namespace gas = pd::gas;
  if (gas::g_mines.empty() || !gas::BlastLights() || type == int(gas::kBlastRow) || gas::g_booms.size() >= 32) return;
  gas::g_booms.push_back({PulsarVec(at), radius});
}

// This PC's player's shot, as the game makes it (PdShotCreated): from the eye to the first surface.
void PdGasShotCreated(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace gas = pd::gas;
  if (!player || player != pd::player::Player(base, 0)) return;
  const bool igniter = base[player + pd::custom::kPlayerWeapon] == gas::kWeapon;
  if (!igniter && gas::g_mines.empty()) return;
  const rico::Vec eye = RicoLoadVec(base, ctx.r1.u32 + 144), dir = pd::shredder::Unit(RicoLoadVec(base, ctx.r1.u32 + 112));
  rico::Vec to = eye + dir * 6000.0f, at, normal;
  if (PulsarWall(ctx, base, eye, to, &at, &normal)) to = at;
  PdGasNoteShot(base, 0, PulsarGuest(eye), PulsarGuest(to), igniter);
}

namespace {
void PdGasSend(PPCContext& ctx, uint8_t* base, pd::gas::Message m) {
  namespace gas = pd::gas;
  m.from = PdGeminiName(base, 0);
  m.number = gas::g_next_message++;
  if (m.kind == gas::kThrown) m.id = m.number;
  const std::vector<uint8_t> data = gas::Encode(m);
  pd::netmsg::Send(ctx, base, gas::kChannel, data.data(), data.size());
  gas::g_inbox.push_back(m);
}
// A message about mine `o`: `at` and `speed` (or the way its surface faces).
void PdGasTell(PPCContext& ctx, uint8_t* base, pd::gas::Kind kind, const pd::gas::Mine& o, rico::Vec at, rico::Vec speed = {}, const std::string& who = "") {
  pd::gas::Message m;
  m.kind = kind;
  m.id = o.id;
  m.age60 = uint16_t(std::min(o.age60, 0xFFFF));
  m.at = at;
  m.speed = speed;
  m.owner = o.owner;
  m.who = who;
  PdGasSend(ctx, base, m);
}

// `owner` throws a mine from `eye` along `dir` (as PdPulsarLaunch).
void PdGasThrow(PPCContext& ctx, uint8_t* base, const std::string& owner, rico::Vec eye, rico::Vec dir) {
  namespace gas = pd::gas;
  constexpr float kAhead = 45.0f;
  rico::Vec wall, normal;
  const bool near_wall = PulsarWall(ctx, base, eye, eye + dir * (kAhead + gas::kBody), &wall, &normal);
  gas::Message m;
  m.kind = gas::kThrown;
  m.owner = owner;
  m.at = eye + dir * (near_wall ? std::max(0.0f, rico::Length(wall - eye) - gas::kBody - 1.0f) : kAhead);
  m.speed = dir * float(gas::g_rules.speed);
  PdGasSend(ctx, base, m);
}

rico::Vec GasShown(const pd::gas::Mine& m) { return m.at + (m.stuck || m.halted ? rico::Vec{} : m.speed * (pd::gas::g_part60 / 60.0f)) + m.shown_off; }

// The flash of a burning cloud: an explosion of a row that hurts nobody. Every PC makes its own fire
// (PdGasRender); this one the owner's PC makes, and the game sends it to the others.
void PdGasExplode(PPCContext& ctx, uint8_t* base, rico::Vec at, int owner) { PulsarExplosion(ctx, base, at, owner, pd::gas::kBlastRow); }
}  // namespace

// The game is about to draw a burning cloud's explosion (`exp` = its record): every ball of fire that is new goes to a
// place in the gas that burns, so the fire has the cloud's shape, runs through it from the spark, and stays on this
// side of the walls. A ball is new when it is not where we put it.
void PdGasShapeFire(uint8_t* base, uint32_t exp) {
  namespace gas = pd::gas;
  namespace pl = pd::player;
  static std::map<uint32_t, std::array<rico::Vec, gas::kBalls>> placed;  // for each record; the game has six, and uses them again
  static uint32_t count = 0;
  const uint32_t prop = pl::LoadU32(base, exp);
  if (!pd::chr::Plausible(prop)) return;
  const rico::Vec middle = RicoLoadVec(base, prop + 8);
  const gas::Mine* m = nullptr;
  float nearest = 200.0f;
  for (const gas::Mine& o : gas::g_mines) {
    const float away = rico::Length(o.at + o.normal * 40.0f - middle);
    if (o.lit60 >= 0.0f && !o.puffs.empty() && away < nearest) m = &o, nearest = away;
  }
  if (!m) return;
  base[exp + gas::kExplosionBoxes] = 0;  // the game would cut the balls off at the edges of the rooms it first found
  const float grown = gas::Grown(*m);
  std::vector<const gas::Puff*> burning;
  for (const gas::Puff& p : m->puffs) if (p.burns60 <= m->lit60) burning.push_back(&p);
  auto& were = placed[exp];
  for (uint32_t i = 0; i < gas::kBalls; ++i) {
    const uint32_t ball = exp + i * gas::kBallSize;
    if (pl::LoadS16(base, ball + gas::kBallFrame) <= 0 || rico::Length(RicoLoadVec(base, ball + gas::kBallAt) - were[i]) < 0.5f) continue;
    rico::Vec at = m->spark;
    ++count;
    if (!burning.empty()) {
      const gas::Puff& p = *burning[std::min(burning.size() - 1, size_t(pd::dart::Noise(count, i, 1) * float(burning.size())))];
      const rico::Vec off{pd::dart::Noise(count, i, 2) - 0.5f, pd::dart::Noise(count, i, 3) - 0.5f, pd::dart::Noise(count, i, 4) - 0.5f};
      at = gas::PuffAt(p, grown) + off * (p.size * 0.8f);
    }
    RicoStoreVec(base, ball + gas::kBallAt, at);
    were[i] = at;
    // The first ones are of all ages: the fire is there at once, and they don't come and go in step.
    if (m->lit60 < gas::kCatches60) pl::StoreS16(base, ball + gas::kBallFrame, int16_t(4.0f + 22.0f * pd::dart::Noise(count, i, 5)));
  }
}

namespace {
// One message, on every PC (the sender handles its own too).
void PdGasHandle(PPCContext& ctx, uint8_t* base, const pd::gas::Message& m) {
  namespace gas = pd::gas;
  if (!gas::g_seen.insert({m.from, m.number}).second) return;  // it came twice
  const bool ours = PdGeminiRuns(base, m.owner);
  if (m.kind == gas::kFlare) {
    gas::Flare f;
    f.owner = m.owner;
    f.from = m.at;
    f.to = m.speed;
    rico::Vec muzzle = m.at;
    DartMuzzle(base, m.owner, &muzzle);
    f.off = muzzle - m.at;
    if (rico::Length(f.off) > 150.0f) f.off = {};
    gas::g_flares.push_back(f);
    gas::g_shots_lit.push_back({m.owner, muzzle, pd::shredder::Unit(m.speed - m.at), true, 0.0f});
    PdPlaySoundAt(ctx, base, gas::kSoundFlare, PulsarGuest(muzzle), gas::kPitchFlare);
    return;
  }
  if (m.kind == gas::kThrown) {
    gas::Mine o;
    o.owner = m.owner;
    o.id = m.id;
    o.at = m.at;
    o.speed = m.speed;
    const float across = std::max(0.01f, std::hypot(m.speed.x, m.speed.z));
    o.shown_off = {-m.speed.z / across * 14.0f, -14.0f, m.speed.x / across * 14.0f};  // from the gun, not from the eye
    gas::g_mines.push_back(o);
    gas::g_shots_lit.push_back({m.owner, m.at, pd::shredder::Unit(m.speed), false, 0.0f});
    PdPlaySoundAt(ctx, base, gas::kSoundThrow, PulsarGuest(m.at));
    if (!ours) return;
    // One cloud more than allowed: the oldest thins out.
    int more = -gas::g_rules.most;
    const auto counts = [&](const gas::Mine& x) { return x.owner == m.owner && x.lit60 < 0.0f && x.thin60 < 0.0f; };
    for (const gas::Mine& x : gas::g_mines) more += counts(x) ? 1 : 0;
    for (size_t i = 0; i < gas::g_mines.size() && more > 0; ++i) {
      if (!counts(gas::g_mines[i])) continue;
      PdGasTell(ctx, base, gas::kThins, gas::g_mines[i], gas::g_mines[i].at);
      --more;
    }
    return;
  }
  gas::Mine* o = gas::Find(m.owner, m.id);
  if (!o) return;  // it is gone
  switch (m.kind) {
    case gas::kMoves:
    case gas::kStuck: {
      const rico::Vec was = GasShown(*o);
      o->at = m.at;
      o->age60 = m.age60;
      o->halted = false;
      o->stuck = m.kind == gas::kStuck;
      o->stuck60 = 0.0f;
      o->puffs.clear();
      if (o->stuck) {
        o->normal = m.speed;
        o->speed = {};
        PdPlaySoundAt(ctx, base, gas::kSoundStick, PulsarGuest(m.at));
      } else {
        o->speed = m.speed;
        o->touched60 = o->age60 + 20;
      }
      o->shown_off = {};
      o->shown_off = was - GasShown(*o);
      if (rico::Length(o->shown_off) > 300.0f) o->shown_off = {};
      return;
    }
    case gas::kHot:
      if (ours && gas::Gassy(*o)) PdGasTell(ctx, base, gas::kLit, *o, m.at, {}, m.who);
      return;
    case gas::kLit:
      if (o->lit60 < 0.0f) gas::Light(*o, m.at);
      return;
    case gas::kThins:
      if (o->thin60 < 0.0f) o->thin60 = gas::Grown(*o) > 0.0f ? 0.0f : 1.0e6f;  // not open yet: it is gone at once
      return;
    default: return;
  }
}

// A mine in the air whose owner this PC runs, after it moved from `was`: somebody in its way.
void GasTouches(PPCContext& ctx, uint8_t* base, pd::gas::Mine& o, rico::Vec was) {
  namespace gas = pd::gas;
  if (o.age60 < o.touched60) return;
  for (int n = 0; n < 16; ++n) {
    if (PdGeminiName(base, n) == o.owner || PsgAway(base, n, PulsarGuest(was), PulsarGuest(o.at)) > rico::kPlayerRadius + gas::kBody) continue;
    rico::Vec feet, head;
    if (!PsgBody(base, n, &feet, &head)) continue;
    gas::BounceOff(o, feet);
    PdGasTell(ctx, base, gas::kMoves, o, o.at, o.speed, PdGeminiName(base, n));
    return;
  }
}

// The poison, twice a second, on the fighters this PC runs: the thrower and their enemies, but nobody who holds
// this gun. More clouds don't poison more.
void GasPoison(PPCContext& ctx, uint8_t* base) {
  namespace gas = pd::gas;
  for (int n = 0; n < 16; ++n) {
    const std::string who = PdGeminiName(base, n);
    bool there = false;
    const rico::Vec chest = GasBody(base, n, &there);
    if (!there || !PdGeminiRuns(base, who) || pd::phantom::Holds(base, n, gas::kWeapon)) continue;
    for (const gas::Mine& m : gas::g_mines) {
      if (!gas::Inside(m, chest)) continue;
      const uint32_t owner = PdGeminiChr(base, m.owner);
      if (!owner || (who != m.owner && !SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, owner, PdGeminiChr(base, who)))) continue;
      PdRiposteHurt(ctx, base, who, gas::g_rules.poison * 0.5f, m.owner, gas::kWeapon);
      break;
    }
  }
}

// The fire that burns on after the burst, twice a second too. Several fires don't hurt more than one.
void GasFlames(PPCContext& ctx, uint8_t* base) {
  namespace gas = pd::gas;
  for (int n = 0; n < 16; ++n) {
    const std::string who = PdGeminiName(base, n);
    bool there = false;
    const rico::Vec chest = GasBody(base, n, &there);
    if (!there || !PdGeminiRuns(base, who)) continue;
    for (const gas::Mine& m : gas::g_mines) {
      if (!gas::InFlames(m, chest)) continue;
      if (who != m.owner && !SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, m.owner), PdGeminiChr(base, who))) continue;
      const float damage = gas::g_rules.burn * 0.5f * m.strength;
      PdRiposteHurt(ctx, base, who, damage, m.owner, gas::kWeapon);
      break;
    }
  }
}

// A burning cloud: its burst hurts whom it reaches, once each; it lights the clouds it touches.
void GasBurns(PPCContext& ctx, uint8_t* base, pd::gas::Mine& m) {
  namespace gas = pd::gas;
  const float grown = gas::Grown(m);
  for (int n = 0; n < 16 && m.lit60 <= gas::kSpread60 + 4.0f; ++n) {
    const std::string who = PdGeminiName(base, n);
    bool there = false;
    const rico::Vec chest = GasBody(base, n, &there);
    if (!there || !PdGeminiRuns(base, who) || m.burned.count(who)) continue;
    for (const gas::Puff& p : m.puffs) {
      const rico::Vec at = gas::PuffAt(p, grown);
      if (p.burns60 > m.lit60 || rico::Length(at - chest) > gas::PuffSize(p, grown)) continue;
      if (PdDartWall(ctx, base, PulsarGuest(at), PulsarGuest(chest), true)) continue;
      m.burned.insert(who);
      // The thrower too, but not their teammates.
      if (who != m.owner && !SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, PdGeminiChr(base, m.owner), PdGeminiChr(base, who))) break;
      const float damage = gas::FireDamage(m, chest);
      PdRiposteHurt(ctx, base, who, damage, m.owner, gas::kWeapon);
      break;
    }
  }
  for (const gas::Mine& other : gas::g_mines) {
    if (!gas::Gassy(other) || !PdGeminiRuns(base, other.owner) || (other.owner == m.owner && other.id == m.id)) continue;
    const std::string name = other.owner + "/" + std::to_string(other.id);
    if (m.passed_on.count(name) || rico::Length(other.at - m.at) > float(gas::g_rules.radius) * 2.6f) continue;
    const float other_grown = gas::Grown(other);
    for (const gas::Puff& p : m.puffs) {
      if (p.burns60 > m.lit60) continue;
      const rico::Vec at = gas::PuffAt(p, grown);
      const auto touches = [&](const gas::Puff& q) {
        return rico::Length(gas::PuffAt(q, other_grown) - at) < (gas::PuffSize(p, grown) + gas::PuffSize(q, other_grown)) * 0.7f;
      };
      const auto q = std::find_if(other.puffs.begin(), other.puffs.end(), touches);
      if (q == other.puffs.end()) continue;
      m.passed_on.insert(name);
      PdGasTell(ctx, base, gas::kLit, other, gas::PuffAt(*q, other_grown), {}, m.owner);
      break;
    }
  }
}

// The flares: those fired here since the last tick leave, and all of them fly. The PC that runs the shooter asks
// after the gas in the way.
void GasFlares(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace gas = pd::gas;
  std::vector<gas::Shot> due;
  due.swap(gas::g_flares_due);
  for (const gas::Shot& s : due) {
    gas::Message m;
    m.kind = gas::kFlare;
    m.owner = s.by;
    m.at = s.from;
    m.speed = s.to;
    // The bullet stops at the first fighter in its way.
    const rico::Vec dir = pd::shredder::Unit(s.to - s.from);
    float nearest = rico::Length(s.to - s.from);
    for (int n = 0; n < 16; ++n) {
      bool there = false;
      const rico::Vec chest = GasBody(base, n, &there);
      if (!there || PdGeminiName(base, n) == s.by || PsgAway(base, n, PulsarGuest(s.from), PulsarGuest(s.to)) > rico::kPlayerRadius) continue;
      const float ahead = rico::Dot(chest - s.from, dir);
      if (ahead <= 0.0f || ahead >= nearest) continue;
      nearest = ahead;
      m.speed = s.from + dir * ahead;
    }
    PdGasSend(ctx, base, m);
  }
  for (gas::Flare& f : gas::g_flares) {
    const rico::Vec was = gas::FlareAt(f, f.gone);
    f.age60 += dt60;
    f.gone += gas::kFlareSpeed60 * dt60;
    if (f.gone >= gas::Way(f)) f.rest60 += dt60;
    if (f.rest60 > dt60) continue;  // it is out
    if (PdGeminiRuns(base, f.owner) && gas::g_shots.size() < 64) gas::g_shots.push_back({was, gas::FlareAt(f, f.gone), f.owner, true});
  }
  std::erase_if(gas::g_flares, [](const gas::Flare& f) { return gas::Out(f); });
}

// The shots of our own weapons that aren't the game's bullets: what flies or burns, of the fighters this PC runs,
// lights the gas it is in.
void GasNoteFlying(const uint8_t* base) {
  if (pd::gas::g_mines.empty() || !pd::gas::ShotLights(false)) return;
  const auto note = [&](const std::string& owner, const pd::player::Vec& from, const pd::player::Vec& to) {
    if (PdGeminiRuns(base, owner)) PdGasNoteShot(base, PdGeminiNumber(base, owner), from, to, false);
  };
  for (const auto& [owner, o] : pd::psg::g_orbs) note(owner, o.at, o.at);
  for (const pd::pulsar::Orb& o : pd::pulsar::g_orbs) note(o.owner, PulsarGuest(o.at), PulsarGuest(o.at));
  for (const pd::fence::Fence& f : pd::fence::g_fences) note(f.owner, f.a, f.b);  // the Arclight's beams
  for (const pd::scorpion::Salvo& s : pd::scorpion::g_salvos) {
    for (const pd::scorpion::Missile& m : s.m) {
      if (m.flying) note(s.owner, m.was, m.at);
    }
  }
  for (const pd::phantom::Orb& o : pd::phantom::g_orbs) {
    if (o.popped || o.owner < 0 || !pd::phantom::OrbLive(base, o)) continue;
    const pd::player::Vec at = pd::player::LoadVec(base, o.prop + pd::player::kPropPos);
    note(PdGeminiName(base, o.owner), at, at);
  }
}

// The simulants' Igniter, on the host. They don't see whom their gas hides, so they never shoot through it by
// themselves: a simulant that holds this gun lights its own cloud a moment after an enemy is in it, from outside.
void GasBotsIgnite(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace gas = pd::gas;
  if (!pd::chr::RunsSimulants(base)) return;
  for (gas::Mine& m : gas::g_mines) {
    const int n = PdGeminiNumber(base, m.owner);
    if (n < 8 || gas::Grown(m) < 0.8f || !gas::Gassy(m)) continue;
    bool there = false;
    const rico::Vec me = GasBody(base, n, &there);
    if (!there || !pd::phantom::BotHolds(base, n, gas::kWeapon)) continue;
    const uint32_t chr = PdGeminiChr(base, m.owner);
    bool caught = false;
    for (int i = 0; i < 16 && !caught; ++i) {
      bool here = false;
      const rico::Vec chest = i == n ? me : GasBody(base, i, &here);
      caught = here && gas::Inside(m, chest) && SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, chr, PdGeminiChr(base, PdGeminiName(base, i)));
    }
    if (!caught || gas::Inside(m, me) || rico::Length(m.at - me) > 2500.0f || PdDartWall(ctx, base, PulsarGuest(me), PulsarGuest(m.at), true)) continue;
    if ((m.caught60 += dt60) < gas::kBotWaits60) continue;
    m.caught60 = 0.0f;
    PdGasNoteShot(base, n, PulsarGuest(me), PulsarGuest(m.at), true);
  }
}

}  // namespace

void PdGasOnPacket(const pd::netmsg::Packet& p) {
  pd::gas::Message m;
  if (pd::gas::Decode(p.data, &m)) pd::gas::g_inbox.push_back(m);
}

// A simulant's shot, on the host (PdBotShot): the Igniter if whom it shoots at is behind or in its own gas,
// else a mine, thrown so that it comes down where the simulant aimed.
void PdGasBotShot(PPCContext& ctx, uint8_t* base, uint32_t chr, pd::player::Vec from, pd::player::Vec to) {
  namespace gas = pd::gas;
  const int n = PdPhantomNumberOfChr(base, chr);
  const rico::Vec a = PulsarVec(from), b = PulsarVec(to), way = b - a;
  const float distance = rico::Length(way);
  if (n < 8 || n >= 16 || distance < 1.0f) return;
  const std::string me = PdGeminiName(base, n);
  for (const gas::Mine& m : gas::g_mines) {
    rico::Vec spark;
    if (m.owner != me || gas::Grown(m) < 0.8f || gas::Inside(m, a) || !gas::Crosses(m, a, b, &spark)) continue;
    PdGasNoteShot(base, n, from, to, true);
    return;
  }
  const float flight = std::min(distance / float(gas::g_rules.speed), 1.5f);
  const rico::Vec up{0.0f, 0.5f * gas::kGravity * flight / float(gas::g_rules.speed), 0.0f};
  PdGasThrow(ctx, base, me, a, pd::shredder::Unit(way * (1.0f / distance) + up));
}

// Once a frame on every PC (PdTestPlayerTick).
void PdGasTick(PPCContext& ctx, uint8_t* base) {
  namespace gas = pd::gas;
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  static float poison60 = 0.0f;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) gas::Reset();  // a new level
  last_frame = frame;
  if (GuestU32(base, kGVarsMpRunning) == 0) return;
  const float dt60 = pd::phantom::g_dt60;
  gas::g_trigger.wait60 = std::max(0.0f, gas::g_trigger.wait60 - dt60);
  for (gas::Lit& l : gas::g_shots_lit) l.age60 += dt60;
  std::erase_if(gas::g_shots_lit, [](const gas::Lit& l) { return l.age60 >= gas::kLit60; });
  std::erase_if(gas::g_mines, [&](const gas::Mine& m) {
    // Gone, its owner left the match, or it fell out of the world.
    return gas::Gone(m) || PdGeminiNumber(base, m.owner) < 0 || (!m.stuck && m.age60 > 900);
  });

  // This PC's player throws a mine.
  if (std::exchange(gas::g_trigger.order, false) && PdPhantomAlive(base, 0)) {
    const uint32_t me = pl::Player(base, 0), hand = me + pd::custom::kPlayerHands;
    const int mines = int32_t(pl::LoadU32(base, hand + gas::kHandMines));
    if (mines > 0 && base[me + pd::custom::kPlayerWeapon] == gas::kWeapon) {
      gas::g_trigger.wait60 = gas::g_rules.wait * 60.0f;
      gas::g_kick60 = gas::kKick60;
      pl::StoreU32(base, hand + gas::kHandMines, uint32_t(mines - 1));
      PdGasThrow(ctx, base, PdGeminiName(base, 0), RicoLoadVec(base, me + rico::kPlayerCamera), PdPlayerAim(ctx, base, me));
    }
  }

  // The mines, in whole steps while they fly.
  const auto wall = [&](rico::Vec from, rico::Vec to, rico::Vec* at, rico::Vec* normal) { return PulsarWall(ctx, base, from, to, at, normal); };
  gas::g_part60 += std::min(dt60, 10.0f);
  const int steps = int(gas::g_part60);
  gas::g_part60 -= float(steps);
  for (gas::Mine& m : gas::g_mines) {
    const bool ours = PdGeminiRuns(base, m.owner);
    for (int i = 0; i < steps; ++i) m.shown_off = m.shown_off * 0.85f;
    if (!m.stuck && !m.halted) {
      const rico::Vec was = m.at;
      for (int i = 0; i < steps && !m.halted; ++i) m.halted = gas::Step(m, wall);
      if (m.halted && ours) PdGasTell(ctx, base, gas::kStuck, m, m.at, m.normal);
      if (!m.halted && ours && steps > 0) GasTouches(ctx, base, m, was);
    }
    if (!m.stuck) continue;
    if (m.lit60 >= 0.0f) {
      if (!std::exchange(m.boomed, true)) {
        PdPlaySoundAt(ctx, base, gas::kSoundFire, PulsarGuest(m.spark));
        if (ours) PdGasExplode(ctx, base, m.at + m.normal * 40.0f, PdGeminiNumber(base, m.owner));
      }
      GasBurns(ctx, base, m);
      // The place that burns on roars, every two seconds anew.
      const float on = m.lit60 - gas::kBurn60;
      if (gas::g_rules.burns > 0.0f && on + dt60 >= 0.0f && on < gas::g_rules.burns * 60.0f && std::floor(on / 120.0f) != std::floor((on + dt60) / 120.0f)) {
        PdPlaySoundAt(ctx, base, gas::kSoundOpen, PulsarGuest(m.at), gas::kPitchBurns);
      }
      m.lit60 += dt60;
      continue;
    }
    // The door it stuck to has moved away: it falls on.
    if (ours && gas::Grown(m) <= 0.0f && int(m.stuck60 / 15.0f) != int((m.stuck60 + dt60) / 15.0f)) {
      rico::Vec at, normal;
      if (!wall(m.at + m.normal * 4.0f, m.at - m.normal * 8.0f, &at, &normal)) PdGasTell(ctx, base, gas::kMoves, m, m.at + m.normal * 6.0f);
    }
    // Its puffs, a few a frame until it opens (each takes several looks at the walls).
    const int due = gas::Grown(m) > 0.0f ? gas::kPuffs : 3;
    for (int i = 0; i < due && int(m.puffs.size()) < gas::kPuffs; ++i) m.puffs.push_back(gas::MakePuff(m, int(m.puffs.size()), wall));
    const bool closed = gas::Grown(m) <= 0.0f;
    m.stuck60 += dt60;
    if (m.thin60 >= 0.0f) m.thin60 += dt60;
    if (closed && gas::Grown(m) > 0.0f) {
      PdPlaySoundAt(ctx, base, gas::kSoundOpen, PulsarGuest(m.at));
    }
  }
  poison60 += dt60;
  if (poison60 >= 30.0f) {
    poison60 = std::fmod(poison60, 30.0f);
    GasPoison(ctx, base);
    GasFlames(ctx, base);
  }
  GasBotsIgnite(ctx, base, dt60);

  // What may light a cloud. A shot: the PC of its shooter asks the PC of the cloud's owner. A blast: every PC
  // sees it, so the owner's PC looks for itself.
  GasNoteFlying(base);
  GasFlares(ctx, base, dt60);
  std::vector<gas::Shot> shots;
  shots.swap(gas::g_shots);
  std::vector<gas::Boom> booms;
  booms.swap(gas::g_booms);
  for (const gas::Mine& m : gas::g_mines) {
    rico::Vec spark;
    const auto through = std::find_if(shots.begin(), shots.end(), [&](const gas::Shot& s) { return gas::Crosses(m, s.from, s.to, &spark); });
    if (through != shots.end()) PdGasTell(ctx, base, gas::kHot, m, spark, {}, through->by);
    if (!PdGeminiRuns(base, m.owner)) continue;
    for (const gas::Boom& b : booms) {
      const float grown = gas::Grown(m);
      const auto p = std::find_if(m.puffs.begin(), m.puffs.end(), [&](const gas::Puff& x) { return rico::Length(gas::PuffAt(x, grown) - b.at) < gas::PuffSize(x, grown) + b.radius * 0.5f; });
      if (p == m.puffs.end() || !gas::Gassy(m)) continue;
      PdGasTell(ctx, base, gas::kLit, m, gas::PuffAt(*p, grown), {}, "a blast");
      break;
    }
  }

  std::vector<gas::Message> inbox;
  inbox.swap(gas::g_inbox);
  for (const gas::Message& m : inbox) PdGasHandle(ctx, base, m);
}

// ---- The gas weapon: drawing ----
namespace {
// Quads of one texture and one colour, sorted into a few steps of transparency: one call to draw each.
struct GasFades {
  static constexpr int kSteps = 8;
  std::vector<ShredQuad> quads[kSteps];
  void Add(const ShredQuad& q, float alpha) {
    const int step = int(std::lround(std::clamp(alpha, 0.0f, 1.0f) * float(kSteps)));
    if (step > 0) quads[step - 1].push_back(q);
  }
  uint32_t Draw(PPCContext& ctx, uint8_t* base, uint32_t gdl, uint32_t texture, uint32_t rgb) const {
    for (int i = 0; i < kSteps; ++i) {
      if (!quads[i].empty()) gdl = DartDraw(ctx, base, gdl, texture, DartColour(rgb, float(i + 1) / float(kSteps)), quads[i]);
    }
    return gdl;
  }
};

uint32_t GasMix(uint32_t a, uint32_t b, float t) {
  uint32_t out = 0;
  for (int shift = 0; shift < 24; shift += 8) {
    const float x = float(a >> shift & 0xFF), y = float(b >> shift & 0xFF);
    out |= uint32_t(std::clamp(x + (y - x) * t, 0.0f, 255.0f)) << shift;
  }
  return out;
}
// The green fire's pictures (pd_gas.h FireSlot): asked for while there is gas or a gun that makes it, so they are
// there when it burns. The game's explosions draw them with the size of the pictures they stand for.
void GasWantFire(PPCContext& ctx, uint8_t* base) {
  const uint32_t records = pd::player::LoadU32(base, pd::fileoverride::kTextureRecords);
  for (uint32_t i = 0; i < pd::gas::kFireFrames; ++i) {
    const uint32_t number = pd::gas::FireSlot(i);
    if (records) {
      const uint32_t slot = records + number * 52, donor = records + pd::gas::FireDonor(i) * 52;
      for (const uint32_t size : {12u, 16u}) pd::player::StoreU32(base, slot + size, pd::player::LoadU32(base, donor + size));
    }
    PPCContext call = ctx;
    call.r1.u64 = ctx.r1.u32 - 0x800;
    call.r3.u64 = pd::phantom::kTexManager;
    call.r4.u64 = number;
    sub_82263688(call, base);  // tex_request
  }
}

// The Igniter's flare: a white-hot head in a red glow, sparks behind it, and smoke that stays along its way.
uint32_t GasDrawFlare(PPCContext& ctx, uint8_t* base, uint32_t gdl, const pd::gas::Flare& f, rico::Vec camera, uint32_t puff, const DartTextures& lights) {
  namespace gas = pd::gas;
  const float way = gas::Way(f), gone = std::min(f.gone, way);
  const auto shown = [&](float at) { return gas::FlareAt(f, at) + f.off * std::max(0.0f, 1.0f - at / 500.0f); };
  // The smoke, for the first part of its way.
  for (int k = 1; k <= 16 && float(k) * 90.0f < gone; ++k) {
    const float since = f.age60 - float(k) * 90.0f / gas::kFlareSpeed60, t = since / gas::kFlareSmoke60;
    if (t < 0.0f || t >= 1.0f) continue;
    const rico::Vec at = shown(float(k) * 90.0f) + rico::Vec{0.0f, 14.0f * t, 0.0f};
    gdl = DartDraw(ctx, base, gdl, puff, DartColour(GasMix(0xE8A070, 0x8C8884, std::min(1.0f, t * 3.0f)), 0.32f * (1.0f - t) * PhantomNearFade(at, camera)), {DartBillboard(at, camera, 7.0f + 16.0f * t, float(k))});
  }
  if (f.gone >= way) return gdl;  // it has hit something: only the smoke is left
  const uint32_t beat = uint32_t(f.age60 / 2.0f);
  const float flicker = 0.8f + 0.4f * pd::dart::Noise(beat, 7, 1);
  const rico::Vec dir = pd::shredder::Unit(f.to - f.from), head = shown(gone);
  std::vector<ShredQuad> glow, core, sparks;
  const std::vector<rico::Vec> line{shown(std::max(0.0f, gone - 330.0f)), head};
  DartStrip(line, camera, 6.0f, glow);
  DartStrip(line, camera, 1.8f, core);
  gdl = DartDraw(ctx, base, gdl, lights.beam, DartColour(0xFF5A18, 0.7f), glow);
  gdl = DartDraw(ctx, base, gdl, lights.beam, DartColour(0xFFE0A0, 0.9f), core);
  for (uint32_t k = 0; k < 12; ++k) {
    const float life = std::fmod(f.age60 + float(k) * 1.7f, 20.0f) / 20.0f;
    const uint32_t which = k + 13u * uint32_t((f.age60 + float(k) * 1.7f) / 20.0f);
    const rico::Vec out{pd::dart::Noise(which, 1, 5) - 0.5f, pd::dart::Noise(which, 2, 5) - 0.6f, pd::dart::Noise(which, 3, 5) - 0.5f};
    const rico::Vec at = head + out * (45.0f * life) - dir * (260.0f * life);
    sparks.push_back(DartBillboard(at, camera, 3.2f * (1.0f - life)));
  }
  gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(0xFFB050, 0.9f), sparks);
  const float shine = PhantomNearFade(head, camera);
  gdl = DartDraw(ctx, base, gdl, puff, DartColour(0xFF4818, 0.55f * shine), {DartBillboard(head, camera, 34.0f * flicker, float(beat))});
  gdl = DartDraw(ctx, base, gdl, puff, DartColour(0xFFF2D8, 1.0f), {DartBillboard(head, camera, 8.0f * flicker, float(beat))});
  return gdl;
}
}  // namespace

// The gun, before it is drawn, while its matrices are good (as HydraNoteGun): the gas in its canister, as high as
// mines are left, turning slowly.
namespace {
struct {
  bool glows = false;
  rico::Vec middle;       // of the gas, in the world
  rico::Vec mine;         // the vent of the mine in the launcher
  float filled = 0.0f;    // 0 to 1: that mine is there
  float unit = 1.0f;      // one of the mesh's units in the world
  float full = 0.0f;      // how full the canister is, 0 to 1
} gas_gun;

void GasPoseGun(PPCContext& ctx, uint8_t* base, uint32_t player) {
  namespace gas = pd::gas;
  namespace pl = pd::player;
  gas_gun.glows = false;
  gas::g_kick60 = std::max(0.0f, gas::g_kick60 - pd::phantom::g_dt60);
  const uint32_t hand = player + pd::custom::kPlayerHands, matrices = GuestU32(base, hand + 912);
  const uint32_t def = pl::LoadU32(base, hand + pd::custom::kHandGunModel + 8);
  constexpr uint32_t kDefNumMatrices = 14;
  if (!matrices || !pd::chr::Plausible(def) || pl::LoadS16(base, def + kDefNumMatrices) <= int(gas::kCanJoint)) return;
  // The kick of a mine: every joint, the hands' too, back towards the eye and up.
  const float t = gas::g_kick60 / gas::kKick60, kick = t * t * (3.0f - 2.0f * t);
  for (uint32_t j = 0; kick > 0.0f && j < uint32_t(pl::LoadS16(base, def + kDefNumMatrices)); ++j) {
    RicoStoreVec(base, matrices + j * 64 + 48, RicoLoadVec(base, matrices + j * 64 + 48) + rico::Vec{0.0f, 5.0f * kick, 26.0f * kick});
  }
  // A reload of the launcher shows a full canister in the hand, then this one again: from there on it is full.
  static bool changed = false;
  const bool reloading = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState)) == pd::custom::kHandStateReload;
  const bool in_hand = PsgPartShown(ctx, base, player, gas::kSpareCanPart);
  changed = reloading && (changed || in_hand);
  const int mines = int32_t(pl::LoadU32(base, hand + gas::kHandMines));
  const float want = changed ? 1.0f : std::clamp(float(mines) / float(std::max(1, gas::g_rules.clip)), 0.0f, 1.0f);
  if (changed) gas_gun.full = 1.0f;
  gas_gun.full += std::clamp(want - gas_gun.full, -0.03f * pd::phantom::g_dt60, 0.08f * pd::phantom::g_dt60);

  // The left arm, moved to our grip: back while it rests, and forward while it has the canister. In between, it goes
  // from one to the other with its way from where it rests.
  {
    rico::Vec body[4];
    for (uint32_t r = 0; r < 4; ++r) body[r] = RicoLoadVec(base, matrices + gas::kBodyJoint * 64 + r * 16);
    const rico::Vec wrist = RicoLoadVec(base, matrices + gas::kWristJoint * 64 + 48) - body[3];
    const auto along = [&](rico::Vec axis) { return rico::Dot(wrist, axis) / rico::Dot(axis, axis) * 0.1f; };
    const float gone = std::clamp((rico::Length(rico::Vec{along(body[0]), along(body[1]), along(body[2])} - gas::kWristRests) - 2.5f) / 9.5f, 0.0f, 1.0f);
    const float away = gone * gone * (3.0f - 2.0f * gone);
    const bool launchers = reloading && (base[hand + pd::psg::kHandFunction] & 1) != gas::kIgniter;
    const rico::Vec held = RicoLoadVec(base, matrices + (in_hand ? gas::kGasJoint : gas::kCanJoint) * 64 + 32);
    const rico::Vec move = body[2] * (-10.0f * gas::kHandBack * (1.0f - away)) + held * (launchers ? 10.0f * gas::kHandForward * away : 0.0f);
    for (uint32_t j = gas::kArmFirst; j <= gas::kArmLast; ++j) RicoStoreVec(base, matrices + j * 64 + 48, RicoLoadVec(base, matrices + j * 64 + 48) + move);
  }

  // The gas is on the joint of the canister in the hand (make_gas.py). While the hand has none, that joint gets the
  // place of the gun's canister, turned about the glass's axis and stretched from its right end, which is the bottom
  // when the gun is held flat. `foot` = where that end is, seen from the canister's joint; ten of the matrices' units
  // are one of the mesh's.
  rico::Vec can[4];
  for (uint32_t r = 0; r < 4; ++r) can[r] = RicoLoadVec(base, matrices + gas::kCanJoint * 64 + r * 16);
  const float full = std::max(0.002f, gas_gun.full), turn = std::fmod(pd::dart::g_clock60 * 0.012f, 6.2831853f);
  const rico::Vec x = can[0] * full, y = can[1] * std::cos(turn) + can[2] * std::sin(turn), z = can[2] * std::cos(turn) - can[1] * std::sin(turn);
  const rico::Vec end = gas::kCanAxis + rico::Vec{gas::kCanLow, 0.0f, 0.0f} - gas::kCanOrigin;
  const rico::Vec foot = can[3] + (can[0] * end.x + can[1] * end.y + can[2] * end.z) * 10.0f;
  const auto store = [&](uint32_t joint, rico::Vec a, rico::Vec b, rico::Vec c, rico::Vec at) {
    const uint32_t own = matrices + joint * 64;
    RicoStoreVec(base, own, a);
    RicoStoreVec(base, own + 16, b);
    RicoStoreVec(base, own + 32, c);
    RicoStoreVec(base, own + 48, at);
  };
  if (!in_hand) store(gas::kGasJoint, x, y, z, foot - (x * end.x + y * end.y + z * end.z) * 10.0f);

  // The Igniter's magazine: the one shape is the old one, then the one the hand brings.
  if (PsgPartShown(ctx, base, player, gas::kSpareMagPart)) {
    std::memcpy(base + matrices + gas::kMagJoint * 64, base + matrices + gas::kMineJoint * 64, 64);
  }

  // The mine in the launcher: gone with the shot; the next one comes up out of the drum just before the gun is ready
  // again. None is left when the clip is empty.
  const float ready = changed || mines > 0 ? std::clamp(1.0f - (gas::g_trigger.wait60 - 6.0f) / gas::kMineRises60, 0.0f, 1.0f) : 0.0f;
  rico::Vec gun[4];
  for (uint32_t r = 0; r < 4; ++r) gun[r] = RicoLoadVec(base, matrices + gas::kBodyJoint * 64 + r * 16);
  const float up = ready * ready * (3.0f - 2.0f * ready);
  const rico::Vec mine = gun[3] + gun[0] * ((up - 1.0f) * gas::kMineDeep * 10.0f);
  if (ready > 0.0f) {
    store(gas::kMineJoint, gun[0], gun[1], gun[2], mine);
  } else {
    store(gas::kMineJoint, gun[0] * 0.001f, gun[1] * 0.001f, gun[2] * 0.001f, gun[3]);  // not there: a speck inside the gun
  }

  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const rico::Vec vent = gas::kMinePlace - gas::kBodyOrigin;
  gas_gun.middle = DartFromView(base, player, foot + x * ((gas::kCanHigh - gas::kCanLow) * 5.0f)) + camera;
  gas_gun.mine = DartFromView(base, player, mine + (gun[0] * vent.x + gun[1] * vent.y + gun[2] * vent.z) * 10.0f) + camera;
  gas_gun.unit = rico::Length(can[1]) * 10.0f;
  const int state = int32_t(pl::LoadU32(base, hand + pd::custom::kHandState));
  gas_gun.glows = (state == 0 || state == 4) && gas_gun.full > 0.02f && PsgPartShown(ctx, base, player, gas::kCanPart);
  gas_gun.filled = state == 0 || state == 4 ? up : 0.0f;
}
}  // namespace

// The gas weapon's gun: right after the game drew it (PdHookRenderOnGun), a soft light round the canister and on the mine.
uint32_t PdGasGunRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace gas = pd::gas;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, pl::kGVars + 1188);
  if (!player || player != pl::Player(base, 0) || base[player + pd::custom::kPlayerWeapon] != gas::kWeapon) return gdl;
  if (GuestU32(base, player + kPlayerIsDead) != 0 || (!gas_gun.glows && gas_gun.filled <= 0.0f)) return gdl;
  if (!pd::fileoverride::Get().texture_slots.count(gas::kTexGun)) return gdl;  // the SuperDragon's own body
  const uint32_t glow = ShredTexturesFor(base).glow;  // a soft round light
  if (!glow) return gdl;
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float beat = 0.16f + 0.03f * std::sin(pd::dart::g_clock60 * 0.08f);
  if (gas_gun.glows) gdl = DartDraw(ctx, base, gdl, glow, DartColour(gas::kLamp, beat * gas_gun.full), {DartBillboard(gas_gun.middle, camera, gas_gun.unit * 7.0f)}, 100.0f);
  // The mine's vent flashes as the hoses fill it, then glows on.
  const float fresh = std::clamp((gas::g_trigger.wait60 + 4.0f) / 10.0f, 0.0f, 1.0f);
  if (gas_gun.filled > 0.5f) gdl = DartDraw(ctx, base, gdl, glow, DartColour(gas::kLamp, beat + 0.5f * fresh * gas_gun.filled), {DartBillboard(gas_gun.mine, camera, gas_gun.unit * (3.0f + 2.5f * fresh))}, 100.0f);
  return gdl;
}

// In the player's render (PdRenderBeams): mines, gas and fire.
uint32_t PdGasRender(PPCContext& ctx, uint8_t* base, uint32_t gdl) {
  namespace gas = pd::gas;
  const uint32_t player = pd::player::LoadU32(base, pd::player::kGVars + 1188);
  if (!player) return gdl;
  // Only for this PC's own player. The game may come here for others too, and what is kept from one frame to the
  // next (the haze below) must not be mixed up between them.
  if (player != pd::player::Player(base, 0)) return gdl;
  const bool held = base[player + pd::custom::kPlayerWeapon] == gas::kWeapon;
  if (held) GasPoseGun(ctx, base, player);
  if (!held && gas::g_mines.empty() && gas::g_shots_lit.empty() && gas::g_flares.empty()) return gdl;
  const DartTextures lights = DartTexturesFor(base);
  if (!lights.beam) return gdl;
  const uint32_t own_puff = SkinTexture(base, gas::kTexPuff), skin = SkinTexture(base, gas::kTexMine);
  const uint32_t puff = own_puff ? own_puff : lights.spark;
  ShredWantTextures(ctx, base, {lights.beam, lights.ring, lights.spark});
  ShredWantTextures(ctx, base, {puff, skin ? skin : puff, puff});
  const rico::Vec camera = RicoLoadVec(base, player + rico::kPlayerCamera);
  const float clock = pd::dart::g_clock60;
  if (gas::g_fire_table) GasWantFire(ctx, base);

  // The mines, before the gas they are in.
  for (const gas::Mine& m : gas::g_mines) {
    if (m.lit60 >= 0.0f) continue;
    const rico::Vec at = GasShown(m);
    rico::Vec up = m.normal;
    if (!m.stuck) {  // it tumbles
      const float turn = float(m.age60) * 0.22f, side = float(m.id % 63u) * 0.1f;
      up = {std::sin(turn) * std::cos(side), std::cos(turn), std::sin(turn) * std::sin(side)};
    }
    const float open = gas::Grown(m);
    const bool lamp = open > 0.0f || !m.stuck || std::fmod(m.stuck60, 8.0f) < 4.0f;  // it blinks before it opens
    if (skin) gdl = DartDraw(ctx, base, gdl, skin, 0xFFFFFFFFu, LatheShape(at, up, camera, gas::MineShape(open)), 100.0f);
    if (!m.stuck && !m.halted) {  // gas trails behind it
      for (int k = std::min(8, m.age60 / 2); k > 0; --k) {
        const float t = float(k) / 9.0f;
        gdl = DartDraw(ctx, base, gdl, puff, DartColour(gas::kGreen, 0.55f * (1.0f - t) * PhantomNearFade(at, camera)), {DartBillboard(at - m.speed * (float(k) * 1.6f / 60.0f), camera, 5.0f + 9.0f * t, float(k))});
      }
    }
    if (lamp && rico::Length(at - camera) > 40.0f) {
      gdl = DartDraw(ctx, base, gdl, lights.spark, DartColour(gas::kLamp, 0.8f * gas::Thick(m)), {DartBillboard(at + up * (9.0f * gas::kMineSize), camera, (11.0f + 5.0f * open) * gas::kMineSize)});
    }
  }

  // The gas. Deep green at the bottom of the pile, paler where little of it is left.
  GasFades fades[3];
  float inside = 0.0f;
  for (const gas::Mine& m : gas::g_mines) {
    const float grown = gas::Grown(m), thick = gas::Thick(m);
    if (grown <= 0.0f) continue;
    for (size_t i = 0; i < m.puffs.size(); ++i) {
      const gas::Puff& p = m.puffs[i];
      const float drift = clock * 0.012f + p.spin;
      const rico::Vec at = gas::PuffAt(p, grown) + rico::Vec{std::sin(drift), std::sin(drift * 0.7f), std::cos(drift)} * (p.size * 0.10f);
      const float size = gas::PuffSize(p, grown), away = rico::Length(at - camera);
      // Where the fire is, the gas goes; the fire itself is an explosion of the game's (PdGasShapeFire).
      const float left = m.lit60 >= p.burns60 && m.lit60 >= 0.0f ? 1.0f - (m.lit60 - p.burns60) / gas::kGasFades60 : 1.0f;
      if (left <= 0.0f) continue;
      if (away < size) inside += (1.0f - away / size) * left;
      // Right at the eye a puff would be a flat wall: it fades, and the haze below stands for it.
      const float near_fade = std::clamp((away - 25.0f) / std::max(1.0f, size), 0.0f, 1.0f);
      fades[i % 3].Add(DartBillboard(at, camera, size * 1.25f, p.spin + clock * (i & 2 ? 0.004f : -0.004f)), gas::kPuffAlpha * thick * near_fade * left);
    }
  }
  gdl = fades[0].Draw(ctx, base, gdl, puff, gas::kGreen);
  gdl = fades[1].Draw(ctx, base, gdl, puff, GasMix(gas::kGreen, 0x1E430D, 0.75f));
  gdl = fades[2].Draw(ctx, base, gdl, puff, GasMix(gas::kGreen, 0x86B843, 0.35f));
  // The haze around somebody who is inside: one quad right before the eye, all of it the puff's thick middle.
  static float haze = 0.0f;
  haze += (std::clamp(inside * 0.7f, 0.0f, 1.0f) - haze) * std::min(1.0f, 0.15f * pd::phantom::g_dt60);
  if (haze > 0.02f) {
    ShredQuad q = DartBillboard(camera + DartFromView(base, player, {0.0f, 0.0f, -40.0f}), camera, 120.0f);
    for (int k = 0; k < 4; ++k) q.s[k] = 0.45f + 0.1f * float(k & 1), q.t[k] = 0.45f + 0.1f * float(k >> 1);
    gdl = DartDraw(ctx, base, gdl, puff, DartColour(gas::kGreen, gas::kHazeAlpha * haze), {q});
  }

  for (const gas::Lit& l : gas::g_shots_lit) {
    rico::Vec at = l.at;
    if (PdGeminiNumber(base, l.owner) == 0) DartMuzzle(base, l.owner, &at);  // this PC's own gun moves with the view
    const float t = l.age60 / gas::kLit60;
    if (l.flare) {  // a short hot flash, then a wisp of smoke
      const float flash = std::max(0.0f, 1.0f - l.age60 / 5.0f);
      if (flash > 0.0f) gdl = DartDraw(ctx, base, gdl, puff, DartColour(GasMix(0xFF7A20, 0xFFF4D0, flash), 0.9f * flash), {DartBillboard(at + l.dir * 6.0f, camera, 7.0f + 8.0f * (1.0f - flash), clock)});
      gdl = DartDraw(ctx, base, gdl, puff, DartColour(0x9A948C, 0.30f * (1.0f - t)), {DartBillboard(at + l.dir * (20.0f * t) + rico::Vec{0.0f, 12.0f * t, 0.0f}, camera, 5.0f + 12.0f * t, clock * 0.02f)});
      continue;
    }
    // The launch of a mine: a jet of gas out of the launcher, that spreads and stays behind.
    for (int k = 0; k < 5; ++k) {
      const float away = (1.0f - (1.0f - t) * (1.0f - t)) * (12.0f + 22.0f * float(k)), size = 5.0f + (8.0f + 3.0f * float(k)) * t;
      const rico::Vec here = at + l.dir * away + rico::Vec{std::sin(float(k) * 2.1f), std::cos(float(k) * 1.7f), std::cos(float(k) * 2.9f)} * (7.0f * t);
      gdl = DartDraw(ctx, base, gdl, puff, DartColour(GasMix(0xDDF0C0, gas::kGreen, std::min(1.0f, t * 3.0f)), 0.6f * (1.0f - t)), {DartBillboard(here, camera, size, float(k) + clock * 0.02f)});
    }
  }
  for (const gas::Flare& f : gas::g_flares) gdl = GasDrawFlare(ctx, base, gdl, f, camera, puff, lights);
  return gdl;
}

// The custom network message's inbox, once a frame on the game thread: each packet to its
// mod by channel.
void PdNetMsgTick(PPCContext& ctx, uint8_t* base) {
  pd::netmsg::Drain([&](const pd::netmsg::Packet& p) {
    if (p.channel == pd::drone::kChannel) PdDroneOnPacket(p);
    if (p.channel == pd::gemini::kChannel) PdGeminiOnPacket(p);
    if (p.channel == pd::shredder::kChannel) PdShredOnPacket(p);
    if (p.channel == pd::dart::kChannel) PdDartOnPacket(p);
    if (p.channel == pd::riposte::kChannel) PdRiposteOnPacket(p);
    if (p.channel == pd::psg::kChannel) PdPsgOnPacket(p);
    if (p.channel == pd::fence::kChannel) PdFenceOnPacket(p);
    if (p.channel == pd::scorpion::kChannel) PdScorpOnPacket(p);
    if (p.channel == pd::pulsar::kChannel) PdPulsarOnPacket(p);
    if (p.channel == pd::hydra::kChannel) PdHydraOnPacket(p);
    if (p.channel == pd::gas::kChannel) PdGasOnPacket(p);
    if (pd::swap::Gone g; p.channel == pd::swap::kChannel && pd::swap::DecodeGone(p.data, &g)) pd::swap::g_gone_in.push_back(g);
    if (pd::crossbow::Told t; p.channel == pd::crossbow::kChannel && pd::crossbow::Decode(p.data, &t)) pd::crossbow::g_told_in.push_back(t);
  });
  PdSwapGoneTick(ctx, base);
  PdXbowTellTick(ctx, base);
}

// The drone, every PC, once a level frame.
// Every PC, every frame: a drone launch looks like a Slayer shot. A drone still in its throw's
// flight is hidden (OBJFLAG2_INVISIBLE, this PC only): the owner's brain ends the flight at
// once where the throw left the gun, the other PCs' copies at the snap move a moment later.
// The first time a drone is seen in flight: the Slayer's launch sound and a puff of smoke
// there (each PC makes its own: smoke is only drawn; mechanics probes item 11).
constexpr uint32_t kDroneObjFlags2 = 0x0C;
constexpr uint32_t kDroneInvisible = 0x80000;  // OBJFLAG2_INVISIBLE
constexpr uint32_t kDroneLaunchSmoke = 1;      // small dark-grey puffs (smoke type 1; the hands-on found type 3, a pale plume, too big)
void PdDroneLaunchFx(PPCContext& ctx, uint8_t* base, float dt60) {
  namespace pl = pd::player;
  namespace dr = pd::drone;
  // A new drone stays hidden for a moment from when this PC first sees it in flight. The owner's brain ends the flight in the same frame, so hiding "while in
  // flight" would hide nothing: a timer of its own makes the "rocket" vanish into the
  // smoke, and the drone shows up once it has flown clear of the muzzle.
  constexpr float kHide60 = dr::kRail60;         // while it runs along the rail
  static std::map<uint32_t, float> hiding;       // drone obj -> 60ths left hidden
  static std::set<uint32_t> was_flying;          // drones in flight last frame
  std::set<uint32_t> flying;
  std::set<uint32_t> alive;
  dr::ForEachDrone(base, [&](uint32_t prop, uint32_t obj, int slot) {
    alive.insert(obj);
    const bool in_flight = pl::LoadU32(base, obj + dr::kObjProjectile) != 0;
    if (in_flight) flying.insert(obj);
    if (in_flight && !was_flying.count(obj)) {  // a new launch (a re-thrown drone too)
      hiding[obj] = kHide60;
      pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
      if (slot == 0 && dr::g_launcher.known) at = dr::g_launcher.end;  // this PC's own: from the rail
      const RicoScratch s(ctx);
      const uint32_t rooms = RicoRoomsAt(ctx, base, s, {at.x, at.y, at.z});  // s.from = the point
      PPCContext call = ctx;
      call.r1.u64 = s.Stack() - 0x200;
      call.r3.u64 = s.from;
      call.r4.u64 = rooms;
      call.r5.u64 = kDroneLaunchSmoke;
      sub_821601C0(call, base);  // smoke_create_simple(pos, rooms, type)
      const uint32_t slayer = pl::LoadU32(base, pd::custom::kWeapons + uint32_t(dr::kSlayer) * 4);
      const uint32_t shot = slayer ? pl::LoadU32(base, slayer + dr::kDefPrimary) : 0;
      if (shot) PdPlaySoundAt(ctx, base, uint16_t(pl::LoadS16(base, shot + dr::kFuncSound)), at);
      REXLOG_INFO("[drone] {}'s drone launched here at {:.0f} {:.0f} {:.0f}: smoke and sound", dr::NameOf(base, slot),
                  at.x, at.y, at.z);
    }
    auto it = hiding.find(obj);
    if (it == hiding.end()) return;
    const uint32_t flags2 = pl::LoadU32(base, obj + kDroneObjFlags2);
    it->second -= dt60;
    if (it->second > 0) {
      pl::StoreU32(base, obj + kDroneObjFlags2, flags2 | kDroneInvisible);
    } else {
      pl::StoreU32(base, obj + kDroneObjFlags2, flags2 & ~kDroneInvisible);
      hiding.erase(it);
    }
  });
  for (auto it = hiding.begin(); it != hiding.end();) it = alive.count(it->first) ? std::next(it) : hiding.erase(it);
  was_flying = std::move(flying);
}

void PdDroneTick(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  static uint32_t last_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) pd::drone::Reset();  // a new level
  last_frame = frame;
  const float dt60 = pl::LoadF32(base, pl::kGVars + 76);  // 60ths of a second this frame
  PdDroneOwnerTick(base, dt60);
  PdDroneRemoveEmpty(ctx, base);
  // This PC's shots that hit drones: sparks there, and the hits to their owners.
  for (const pd::drone::Spark& sp : pd::drone::g_sparks) {
    RicoSparks(ctx, base, {sp.at.x, sp.at.y, sp.at.z}, {sp.dir.x, sp.dir.y, sp.dir.z},
               {-sp.dir.x, -sp.dir.y, -sp.dir.z});
  }
  pd::drone::g_sparks.clear();
  for (const pd::drone::Hit& h : pd::drone::g_hits_out) {
    const std::vector<uint8_t> data = pd::drone::EncodeHit(h);
    pd::netmsg::Send(ctx, base, pd::drone::kChannel, data.data(), data.size());
    REXLOG_INFO("[drone] my shot hit {}'s drone for {:.2f}", h.owner, h.damage);
  }
  pd::drone::g_hits_out.clear();
  PdDroneOrphans(ctx, base, dt60);
  for (const std::string& owner : pd::drone::g_destroyed_in) PdDroneFreeCopy(ctx, base, owner, "shot down");
  pd::drone::g_destroyed_in.clear();
  PdDroneLaunchFx(ctx, base, dt60);
  PdDroneBrainTick(ctx, base, dt60);
  pd::drone::g_booms.clear();  // the explosions noted this frame (only the owner's brain uses them)
  pd::drone::g_last_pos.clear();
  pd::drone::ForEachDrone(base, [&](uint32_t prop, uint32_t obj, int) {
    pd::drone::g_last_pos[obj] = pd::player::LoadVec(base, prop + pd::player::kPropPos);
    // The game's own damage count on the object: blasts near a drone add to it on every PC
    // (the fifth hands-on: 247 of 1000 on a copy), and at its limit that PC's game would blow
    // the drone up by itself, wherever its copy is. Its health is the owner's brain's
    // (b.hp), so the game's count is kept at 0.
    pd::player::StoreS16(base, obj + pd::drone::kObjDamage, 0);
  });
  PdDroneShowTick(ctx, base, dt60);
  PdDroneMoveCopies(ctx, base, dt60);
}

// The shared function bit (pd_custom_weapons.h): when the weapon this PC's player holds changes, the
// one put away keeps its choice of function and the new one's goes into the bit. Before the gun's
// tick of the same frame reads it. The choices are forgotten at a new level, as the game's own are.
void PdSharedBitTick(uint8_t* base) {
  namespace pl = pd::player;
  namespace cw = pd::custom;
  static uint32_t last_frame = 0;
  static int last_held = -1;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  if (frame < last_frame) {
    std::memset(cw::g_shared_choice, 0, sizeof(cw::g_shared_choice));
    last_held = -1;
  }
  last_frame = frame;
  const uint32_t player = pl::Player(base, 0);
  const uint32_t stats = pl::LoadU32(base, pl::kGVars + 1188 + 4);  // currentplayerstats
  if (!player || !stats) return;
  const int held = int8_t(base[player + cw::kPlayerWeapon]);
  if (held == last_held) return;
  const uint32_t config = pl::kConfigs + pl::LoadU32(base, stats + 112) * pl::kConfigSize;
  constexpr int kBit = cw::kSharedFuncBitWeapon - 1;
  const uint32_t at = config + 199 + uint32_t(kBit >> 3);
  const uint8_t mask = uint8_t(1u << (kBit & 7));
  const int put_away = last_held >= 0 ? cw::IndexOf(uint32_t(last_held)) : -1;
  const int taken = held >= 0 ? cw::IndexOf(uint32_t(held)) : -1;
  if (put_away >= 0 && cw::kList[put_away].shared_bit) cw::g_shared_choice[put_away] = (base[at] & mask) ? 1 : 0;
  if (taken >= 0 && cw::kList[taken].shared_bit) {
    base[at] = cw::g_shared_choice[taken] ? uint8_t(base[at] | mask) : uint8_t(base[at] & ~mask);
  }
  last_held = held;
}

// Gives this PC's player a weapon, and fills every ammo type.
void TestGiveWeapon(PPCContext& ctx, uint8_t* base, uint32_t player, int weapon) {
  namespace pl = pd::player;
  // Drones are counted as play gives them (one a pickup): the full ammo below would give
  // three, one of them hidden in the left hand's clip.
  const uint32_t drones_at = player + pd::drone::kPlayerAmmoHeld + pd::drone::kAmmoType * 4;
  const uint32_t drones = pl::LoadU32(base, drones_at);
  PPCContext call = ctx;
  call.r3.u64 = uint32_t(weapon);
  sub_82107108(call, base);  // inv_give_single_weapon
  const uint32_t given = call.r3.u32;
  call = ctx;
  call.r3.u64 = 1;
  sub_8217D6D8(call, base);  // bgun_give_max_ammo(force): every ammo type full
  pl::StoreU32(base, drones_at, drones + (weapon == pd::drone::kWeapon ? 1u : 0u));
  REXLOG_INFO("[test] give {}: inv_give_single_weapon returned {}", weapon, given);
}

// ---- The autopilot (pd_autopilot.h; docs/plans/free-play.md) ------------------------------------

// A fighter's name in the recorder's file: "?" for nobody.
std::string PdRecorderName(const uint8_t* base, int n) { return n < 0 ? "?" : PdGeminiName(base, n); }

// What this PC sees of the match, for the flight recorder (pd_flight_recorder.h). The names of
// fighters are the same on every PC, and so should be everything else here, but for the
// recorder's own player's part ("me": health is only right on its own PC).
void PdRecorderTick(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  namespace ap = pd::autopilot;
  auto& rec = pd::recorder::g_recorder;
  if (!rec.on) return;
  static double last = 0.0, last_frame = 0.0, longest = 0.0;
  static int frames = 0;
  const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const uint32_t player = pl::Player(base, 0), prop = pl::PropOf(base, player);
  if (!prop) return;
  longest = std::max(longest, now - last_frame);
  last_frame = now;
  ++frames;

  // My health and shield: a drop is a hit, whatever did it.
  static float life = 0.0f;
  const uint32_t my_chr = ChrOfProp(base, prop);
  const float health = pl::LoadF32(base, player + 228) * 8.0f;
  const float shield = pl::LoadF32(base, my_chr + pd::sims::kChrShield);
  const bool dead = pl::LoadU32(base, player + kPlayerIsDead) != 0;
  if (health + shield < life - 0.01f) {
    rec.Write("hurt", fmt::format("\"by\":{:.2f},\"left\":{:.2f}", life - health - shield, health + shield));
  }
  life = health + shield;
  static bool was_dead = false;
  if (dead != was_dead) rec.Write(dead ? "died" : "back", "");
  was_dead = dead;
  if (!dead && health > 0.0f) pd::recorder::g_death_noted = false;

  if (now - last < 0.25) return;
  const uint32_t hand = player + pd::custom::kPlayerHands;
  std::string out = fmt::format("\"stage\":{},\"f\":{},\"fps\":{:.0f},\"slowest\":{:.0f}", pl::LoadU32(base, 0x826492E0),
                                pl::LoadU32(base, pl::kLevelFrames), last > 0 ? frames / (now - last) : 0.0, longest * 1000.0);
  last = now;
  frames = 0;
  longest = 0.0;
  out += fmt::format(",\"me\":{{\"n\":\"{}\",\"hp\":{:.2f},\"sh\":{:.2f},\"clip\":{},\"fn\":{},\"trig\":{},\"see\":{}}}", PdGeminiName(base, 0),
                     health, shield, int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo)),
                     base[hand + pd::psg::kHandFunction] & 1, ap::g_pilot.shots, ap::g_pilot.sees ? 1 : 0);
  // What could run out: the drawing buffers (the fullest frame, KB) and the free props (every object needs one;
  // list at g_Vars+1384, linked by prop+32).
  int props = 0;
  for (uint32_t p = pl::LoadU32(base, pl::kGVars + 1384); p && props < 4096; p = pl::LoadU32(base, p + 32)) ++props;
  out += fmt::format(",\"draw\":[{},{}],\"props\":{}", std::exchange(pd::recorder::g_most_corners, 0u) >> 10,
                     std::exchange(pd::recorder::g_most_commands, 0u) >> 10, props);
  // Everybody.
  out += ",\"who\":{";
  bool first = true;
  for (int n = 0; n < 16; ++n) {
    const std::string name = PdGeminiName(base, n);
    const uint32_t chr = PdGeminiChr(base, name);
    if (!chr || !pd::chr::IsLiveChr(base, chr)) continue;
    const pl::Vec at = pl::LoadVec(base, pd::chr::PropOfChr(base, chr) + pl::kPropPos);
    const uint32_t aibot = n >= 8 ? pd::chr::AibotOf(base, chr) : 0;
    const int weapon = n < 8 ? base[pl::Player(base, n) + pl::kWeapon]
                             : aibot ? int(pl::LoadU32(base, aibot + pd::chr::kAibotWeapon)) : -1;
    const bool down = n < 8 ? pl::LoadU32(base, pl::Player(base, n) + kPlayerIsDead) != 0 : pd::chr::IsDown(base, chr);
    out += fmt::format("{}\"{}\":[{:.0f},{:.0f},{:.0f},{},{}]", first ? "" : ",", name, at.x, at.y, at.z, weapon, down ? 1 : 0);
    first = false;
  }
  // What the weapons have in the world, as "name": what. Only what is there is written.
  out += "},\"w\":{";
  std::map<std::string, int> count;
  for (const auto& [owner, orb] : pd::psg::g_orbs) ++count["psg " + owner];
  for (const auto& n : pd::fence::g_nodes) ++count["fence " + n.owner];
  for (const auto& o : pd::pulsar::g_orbs) ++count["pulsar " + o.owner];
  for (const auto& m : pd::gas::g_mines) ++count["gas " + m.owner];
  for (const auto& s : pd::scorpion::g_salvos) count["salvo " + s.owner] += s.Flying() ? 1 : 0;
  for (const auto& [owner, bond] : pd::gemini::g_bonds) ++count["bond " + bond.a + "+" + bond.b];
  for (const auto& m : pd::swap::g_mines) ++count["swap " + PdGeminiName(base, m.owner)];
  for (const auto& o : pd::phantom::g_orbs) count["spirit " + PdGeminiName(base, o.owner)] += o.popped ? 0 : 1;
  for (const auto& [who, stun] : pd::dart::g_stuns) count["stun " + who] += stun.left60 > 0.0f ? 1 : 0;
  for (const auto& [owner, target] : pd::dart::g_coils) ++count["coil " + owner];
  for (const auto& [who, mark] : pd::hydra::g_marks) count["mark " + who] += mark.left > 0 ? 1 : 0;
  count["my chains"] = int(pd::hydra::g_chains.size());  // (the host's: the simulants' too)
  count["bolts of all"] = int(pd::crossbow::g_detonator_bolts.size());
  pd::drone::ForEachDrone(base, [&](uint32_t, uint32_t, int n) { ++count["drone " + PdGeminiName(base, n)]; });
  if (pd::phantom::g_watch.ghost >= 0) ++count["ghost " + PdGeminiName(base, pd::phantom::g_watch.ghost)];
  // Only this PC knows these of its own player.
  if (pd::riposte::g_wall.up) ++count["my wall"];
  if (pd::slow::g_state.left60 > 0.0f) ++count["my slow"];
  if (pd::slow::g_haste60 > 0.0f) ++count["my haste"];
  if (pd::phantom::g_ghost.on) ++count["my ghost"];
  if (pd::dart::g_static60 > 0.0f) ++count["my static"];
  first = true;
  for (const auto& [name, n] : count) {
    if (n <= 0) continue;
    out += fmt::format("{}\"{}\":{}", first ? "" : ",", name, n);
    first = false;
  }
  out += "}";
  static int snaps = 0;
  if (++snaps % 20 == 0) {  // every 5 s: the memory in use
    PROCESS_MEMORY_COUNTERS memory{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory))) {
      out += fmt::format(",\"mb\":{}", memory.PagefileUsage / (1024 * 1024));
    }
  }
  rec.Write("snap", out);
}

// Carries out the `auto ...` lines the test pipe handed over.
void PdAutopilotCommands(const uint8_t* base) {
  namespace ap = pd::autopilot;
  namespace pl = pd::player;
  ap::Pilot& p = ap::g_pilot;
  for (const std::vector<std::string>& words : ap::TakeCommands()) {
    const auto word = [&](size_t i) { return i < words.size() ? words[i] : std::string(); };
    const auto number = [&](size_t i) { return float(std::atof(word(i).c_str())); };
    if (word(0) == "on" || word(0) == "off") {
      p.on = word(0) == "on";
      p.NewStage();
    } else if (word(0) == "seed") {
      p.random.seed(uint32_t(std::atoi(word(1).c_str())));
    } else if (word(0) == "goal") {
      p.goal = word(1) == "hold" ? ap::Goal::kHold : word(1) == "goto" ? ap::Goal::kGoto
             : word(1) == "hunt" ? ap::Goal::kHunt : ap::Goal::kRoam;
      if (p.goal == ap::Goal::kGoto) p.goal_at = {number(2), number(3), number(4)};
      if (p.goal == ap::Goal::kHunt) p.hunted = word(2);
      p.NewStage();
    } else if (word(0) == "record") {
      const std::string path = "logs/freeplay-" + std::to_string(GetCurrentProcessId()) + ".jsonl";
      REXLOG_INFO("[auto] recording to {}: {}", path, pd::recorder::g_recorder.Open(path) ? "yes" : "FAILED");
      continue;
    } else if (word(0) == "mark") {  // auto mark <what> <match> [more]: for the analysis
      std::string more;
      for (size_t i = 3; i < words.size(); ++i) more += (more.empty() ? "" : " ") + words[i];
      pd::recorder::g_recorder.Write("mark", fmt::format("\"what\":\"{}\",\"match\":{},\"more\":\"{}\"", word(1),
                                                         std::atoi(word(2).c_str()), more));
      continue;
    } else if (word(0) == "mischief") {
      p.mischief = std::clamp(std::atoi(word(1).c_str()), 0, 100);
    } else if (word(0) == "skill") {
      p.skill = std::clamp(std::atoi(word(1).c_str()), 0, 100);
    } else if (word(0) == "loadout") {  // auto loadout <weapon> ...: given at every new life
      p.loadout.clear();
      for (size_t i = 1; i < words.size(); ++i) p.loadout.push_back(int(std::strtol(words[i].c_str(), nullptr, 0)));
      p.given = false;
    } else if (word(0) != "status") {
      REXLOG_WARN("[auto] unknown command {}", word(0));
      continue;
    }
    REXLOG_INFO("[auto] {} {}: {}, stage {}, net {}, goals {}, reached {}, no way {}, other way {}, stuck {}, walked {:.0f}, triggers {}, {}",
                word(0), word(1), p.on ? "on" : "off", p.graph.stage, p.graph.nodes.size(), p.goals, p.reached, p.noway,
                p.reroutes, p.stuck, p.walked, p.shots, pl::Describe(base, 0));
  }
}

// Once a frame, on this PC's player's turn (PdTestPlayerTick): what the player sees goes to the
// pilot, and what it wants goes to the test pad and the mouse.
void PdAutopilotTick(PPCContext& ctx, uint8_t* base) {
  namespace ap = pd::autopilot;
  namespace pl = pd::player;
  static const bool pipe = rex::cvar::GetFlagByName("pd_test_pipe") == "true";
  if (!pipe) return;
  PdAutopilotCommands(base);
  ap::Pilot& p = ap::g_pilot;
  static double before = 0.0;
  const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const float dt = float(std::clamp(now - before, 0.0, 0.1));
  before = now;
  const uint32_t player = pl::Player(base, 0), prop = pl::PropOf(base, player);
  if (!p.on || !prop) return;

  // Another stage (or the same one loaded again) has its net somewhere else, or the clock restarts.
  constexpr uint32_t kStageNum = 0x826492E0;
  static uint32_t last_frame = 0;
  const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
  const int stage = int(pl::LoadU32(base, kStageNum));
  if (frame < last_frame || p.graph.stage != stage || p.graph.waypoints != pl::LoadU32(base, ap::kStageSetup)) {
    p.NewStage();
    const bool ok = p.graph.Read(base, stage);
    size_t steps = 0, closed = 0;
    for (const ap::Node& n : p.graph.nodes) steps += n.next.size(), closed += n.usable ? 0 : 1;
    REXLOG_INFO("[auto] stage {}: net {} ({} points, {} left out, {} steps)", stage, ok ? "read" : "NOT READ",
                p.graph.nodes.size(), closed, steps);
  }
  last_frame = frame;
  if (p.graph.nodes.empty()) return;
  if (pl::LoadU32(base, player + kPlayerIsDead) != 0) {
    // Dead: a press of the trigger now and then, until the game lets the player come back.
    static double pressed = 0.0;
    if (now - pressed > 1.0) {
      pressed = now;
      pd::TestInputDriver::Triggers(0, 255, 120);
    }
    if (p.given) p.NewStage();
    p.given = false;
    return;
  }
  const auto equip = [&](int weapon) {
    PPCContext call = ctx;
    call.r3.u64 = uint32_t(weapon);
    sub_82172258(call, base);  // bgun_equip_weapon
  };
  if (!p.given) {  // a new life: the weapons, then a moment for the game to raise one
    p.given = true;
    for (const int weapon : p.loadout) TestGiveWeapon(ctx, base, player, weapon);
    if (!p.loadout.empty()) equip(p.loadout[p.random() % p.loadout.size()]);
    return;
  }

  ap::Senses s;
  s.now = now;
  s.dt = dt;
  s.eye = pl::LoadVec(base, prop + pl::kPropPos);
  s.feet = pl::LoadF32(base, player + pl::kManGround);
  s.theta = pl::LoadF32(base, player + pl::kTheta);
  s.verta = pl::LoadF32(base, player + pl::kTheta + 0x10);
  s.wall = [&](const pl::Vec& a, const pl::Vec& b) { return PdDartWall(ctx, base, a, b); };
  const uint32_t hand = player + pd::custom::kPlayerHands;
  s.weapon = base[player + pl::kWeapon];
  s.second = (base[hand + pd::psg::kHandFunction] & 1) != 0;
  s.loaded = int32_t(pl::LoadU32(base, hand + pd::psg::kHandLoadedAmmo));
  // The others. Whether one can be seen is worked out for one of them a frame: it is the dear part.
  static std::map<std::string, bool> seen;
  static uint32_t turn = 0;
  ++turn;
  const uint32_t my_chr = ChrOfProp(base, prop);
  std::vector<int> numbers;
  for (int n = 1; n < 16; ++n) {
    if (PdGeminiChr(base, PdGeminiName(base, n))) numbers.push_back(n);
  }
  for (size_t i = 0; i < numbers.size(); ++i) {
    const int n = numbers[i];
    ap::Fighter f;
    f.name = PdGeminiName(base, n);
    const uint32_t chr = PdGeminiChr(base, f.name);
    if (pd::chr::IsDown(base, chr) || (n < 8 && pl::LoadU32(base, pl::Player(base, n) + kPlayerIsDead) != 0)) {
      seen[f.name] = false;
      continue;
    }
    f.chest = PdDroneAimPoint(base, chr);
    if (turn % numbers.size() == i) {
      seen[f.name] = SimsEnemies(ctx, base, ctx.r1.u32 - 0x400, my_chr, chr) && PdDroneSees(ctx, base, s.eye, f.chest);
    }
    f.seen = seen[f.name];
    s.fighters.push_back(std::move(f));
  }
  const ap::Controls c = p.Tick(s);
  if (c.equip) {  // its fists were up: a weapon of its own again, and ammo
    TestGiveWeapon(ctx, base, player, c.equip);
    equip(c.equip);
  }

  // Everything is held for 100 ms only: if the game stops calling us, the pad lets go by itself.
  const auto axis = [](float v) { return int16_t(std::clamp(v, -1.0f, 1.0f) * 32767.0f); };
  pd::TestInputDriver::Stick(axis(c.right), axis(c.forward), 100);
  pd::TestInputDriver::Triggers(c.aim ? 255 : 0, c.fire ? 255 : 0, 100);
  const uint16_t buttons = uint16_t((c.use ? 0x1000 : 0) | (c.function ? 0x0200 : 0) | (c.reload ? 0x4000 : 0) |
                                    (c.next_weapon ? 0x8000 : 0));  // A, RB, X, Y
  if (buttons) pd::TestInputDriver::Buttons(buttons, 120);
  // Degrees to mouse counts, as OnMouseLookDelta turns them back (0.08 degrees a count, x the
  // sensitivity). The part of a count that is left over waits for the next frame.
  const float sensitivity = std::max(0.05f, float(std::atof(rex::cvar::GetFlagByName("mnk_sensitivity").c_str())));
  const float a_count = 0.08f * sensitivity * std::max(0.001f, pd::aimsens::Factor(base));
  static float left_x = 0.0f, left_y = 0.0f;
  left_x = std::clamp(left_x + c.turn_right / a_count, -20000.0f, 20000.0f);
  left_y = std::clamp(left_y - c.turn_up / a_count, -20000.0f, 20000.0f);
  const int dx = int(left_x), dy = int(left_y);
  left_x -= float(dx);
  left_y -= float(dy);
  PerfectDarkApp::OnMouseLookDelta(dx, dy);
  for (const std::string& e : std::exchange(p.events, {})) {
    if (e.rfind("stuck", 0) == 0) REXLOG_WARN("[auto] {}", e);
    pd::recorder::g_recorder.Write("auto", "\"what\":\"" + e + "\"");
  }
}

void PdTestPlayerTick(PPCContext& ctx, uint8_t* base) {
  namespace pl = pd::player;
  const uint32_t player = pl::Player(base, 0);
  if (!player || pl::LoadU32(base, 0x82648BF8 + 1188) != player) return;  // not the local player's turn
  PdSharedBitTick(base);   // custom weapons that share one function bit
  PdShredTick(ctx, base);  // the Shredder's bolts and waves (once a level frame)
  PdSlowPlayerTick(ctx, base);  // Chronos: stolen time, aged clip, rewind, poison
  PdSlowBotsTick(ctx, base);    // Chronos on simulants (host)
  PdSimsBotsTick(ctx, base);    // simulant behaviours (host)
  PdSwapPlayerTick(ctx, base);  // the Swap Mine: teleports, blasts, swaps
  PdPhantomPlayerTick(ctx, base);  // the Phantom: orbs, the ghost, souls
  PdSnipeTrailTick(ctx, base);  // the sniper's heat trails (Thermal)
  PdMapMechanicsTick(ctx, base);  // custom maps: teleporters, jump pads, zones
  PdNetMsgTick(ctx, base);        // the custom network message's inbox
  PdDroneTick(ctx, base);         // the Drone
  PdGeminiTick(ctx, base);        // Gemini: the bonds and their echoes
  PdDartTick(ctx, base);          // the Charge Dart Rifle: hits, stuns, the coil
  PdRiposteTick(ctx, base);       // the Riposte: the barrier, what it caught, lances
  PdPsgTick(ctx, base);           // the PSG: orbs, touches, black holes
  PdFenceTick(ctx, base);         // the Thunder Fence: nodes, fences, contacts, lightning
  PdScorpTick(ctx, base);         // the Scorpion: missiles, targets, blasts
  PdPulsarTick(ctx, base);        // the orb launcher: orbs, sensors, bursts
  PdHydraTick(ctx, base);         // the Hydra: hits, chains, marks
  PdGasTick(ctx, base);           // the gas weapon: mines, clouds, fire
  PdAutopilotTick(ctx, base);     // the autopilot (test pipe only)
  PdRecorderTick(ctx, base);      // the flight recorder (`auto record` only)

  if (pl::g_track_frames > 0) {
    const uint32_t frame = pl::LoadU32(base, pl::kLevelFrames);
    static uint32_t last = 0;
    if (frame < last || frame - last >= uint32_t(pl::g_track_frames)) {
      last = frame;
      REXLOG_INFO("[test] track frame {}: {}", frame, pl::Describe(base, 0));
    }
  }

  pl::Request r;
  if (!pl::Take(&r)) return;
  if (!r.who.empty()) {
    r.number = pl::PlayerByName(base, r.who);
    if (r.number < 0) REXLOG_WARN("[test] no player named {}", r.who);
  }
  switch (r.action) {
    case pl::Action::kGive:
      TestGiveWeapon(ctx, base, player, r.number);
      break;
    case pl::Action::kEquip: {
      PPCContext call = ctx;
      call.r3.u64 = uint32_t(r.number);
      sub_82172258(call, base);  // bgun_equip_weapon: switches to it as a weapon change does
      REXLOG_INFO("[test] equip {}", r.number);
      break;
    }
    case pl::Action::kLook:
      TestSetLook(base, player, r.a, r.b);
      REXLOG_INFO("[test] look {:.1f} {:.1f}", r.a, r.b);
      break;
    case pl::Action::kMouse: {
      // The same call the mouse driver makes once per input poll (on this thread too), so
      // the movement takes the real path: sensitivity, aim factor, and in a network
      // session the banked turn that the player's input step applies on its next run.
      const pd::aimsens::Parts aim = pd::aimsens::Compute(base);
      REXLOG_INFO("[test] mouse {} {}: theta {:.3f} verta {:.3f} aiming {} fovy {:.2f} aim factor {:.4f}", int(r.a),
                  int(r.b), pl::LoadF32(base, player + pl::kTheta), pl::LoadF32(base, player + pl::kTheta + 0x10),
                  aim.aiming, aim.fovy, aim.factor);
      PerfectDarkApp::OnMouseLookDelta(int32_t(r.a), int32_t(r.b));
      break;
    }
    case pl::Action::kFace: {
      const uint32_t other = TestTargetProp(base, r.number);
      if (!other) {
        REXLOG_WARN("[test] face {}: no such player", r.number);
        break;
      }
      pl::Vec target = pl::LoadVec(base, other + pl::kPropPos);
      // A player's prop is at eye height: aim at the chest. A simulant's is at its chest already.
      // aimat <player> <dy> (r.c == 2): at its eyes + dy instead.
      if (r.c == 2.0f) {
        target.y += r.b;
      } else if (r.number < pl::kBotTarget) {
        target.y -= 40.0f;
      }
      float theta, verta;
      pl::AnglesTowards(pl::LoadVec(base, pl::PropOf(base, player) + pl::kPropPos), target, &theta, &verta);
      if (r.c == 1.0f) verta = r.b;  // face <player> <verta>: that player's direction, this vertical angle
      theta = std::fmod(theta + r.d + 360.0f, 360.0f);  // face <player> <verta> <turn>: turned away from it
      TestSetLook(base, player, theta, verta);
      REXLOG_INFO("[test] face player {}: theta {:.1f} verta {:.1f}", r.number, theta, verta);
      break;
    }
    case pl::Action::kTeleport:
    case pl::Action::kTeleportNear: {
      pl::Vec want{r.a, r.b, r.c};
      float theta = r.d;
      int16_t first_room = -1;
      if (r.action == pl::Action::kTeleport && r.number >= 0 && !r.tag.empty()) {  // tp crate|pickup <n>: onto it
        const size_t n = size_t(r.number);
        uint32_t obj = 0;
        if (r.tag == "crate" && n < pd::weapons::g_crates.size()) obj = pd::weapons::g_crates[n].obj;
        if (r.tag == "pickup" && n < pd::weapons::g_pickups.size()) obj = pd::weapons::g_pickups[n].obj;
        const uint32_t prop = obj ? pl::LoadU32(base, obj + 20) : 0;
        if (!prop) {
          REXLOG_WARN("[test] tp {} {}: there is none", r.tag, r.number);
          break;
        }
        want = pl::LoadVec(base, prop + pl::kPropPos);
        want.y += 60.0f;
        first_room = pl::LoadS16(base, prop + pl::kPropRooms);
      }
      if (r.action == pl::Action::kTeleportNear) {
        // `distance` in front of the other player, facing it.
        const uint32_t other = TestTargetProp(base, r.number);
        if (!other) {
          REXLOG_WARN("[test] tp near {}: no such player", r.number);
          break;
        }
        const pl::Vec at = pl::LoadVec(base, other + pl::kPropPos);
        // A player's facing; a simulant's is not read (in front of it = theta 0).
        const uint32_t other_player = r.number < pl::kBotTarget ? pl::Player(base, r.number) : 0;
        const float facing = other_player ? pl::LoadF32(base, other_player + pl::kTheta) : 0.0f;
        // How far the other player can see along `theta` (up to r.a): the
        // collision test (cd_test_los_oobok_findclosest_autoflags, 0 = hit) and
        // where it hit (cd_get_obstacle_pos), as XbowAlignScorch uses them; 60
        // units are kept from the wall.
        auto clear = [&](float theta_deg) {
          const double rad = double(theta_deg) * 3.14159265358979323846 / 180.0;
          const float fx = float(-std::sin(rad)), fz = float(std::cos(rad));
          const uint32_t from = ctx.r1.u32 - 0x400, to = from + 16, hit = from + 32;
          pl::StoreVec(base, from, at);
          pl::StoreVec(base, to, {at.x + fx * r.a, at.y, at.z + fz * r.a});
          PPCContext call = ctx;
          call.r1.u64 = from - 0x200;
          call.r3.u64 = from;
          call.r4.u64 = other + pl::kPropRooms;
          call.r5.u64 = to;
          call.r6.u64 = 0x20 | 0x02 | 0x10;  // background, doors, path blockers
          sub_820E4E88(call, base);
          if (call.r3.s32 != 0) return r.a;
          call.r3.u64 = hit;
          call.r4.u64 = 0;
          call.r5.u64 = 0;
          sub_820DDDC0(call, base);
          const pl::Vec h = pl::LoadVec(base, hit);
          return std::max(0.0f, std::sqrt((h.x - at.x) * (h.x - at.x) + (h.z - at.z) * (h.z - at.z)) - 60.0f);
        };
        // In front of the other player, else behind, left or right: the first
        // direction clear for the whole distance, otherwise the clearest one.
        float best_theta = facing, best_distance = -1.0f;
        for (const float turn : {0.0f, 180.0f, 90.0f, 270.0f}) {
          const float t = std::fmod(facing + turn, 360.0f);
          const float d = clear(t);
          if (d > best_distance) {
            best_distance = d;
            best_theta = t;
          }
          if (d >= r.a) break;
        }
        const double rad = double(best_theta) * 3.14159265358979323846 / 180.0;
        want = {at.x + float(-std::sin(rad)) * best_distance, at.y, at.z + float(std::cos(rad)) * best_distance};
        REXLOG_INFO("[test] tp near player {}: {:.0f} units at theta {:.0f} (it faces {:.0f})", r.number,
                    best_distance, best_theta, facing);
        float verta;
        pl::AnglesTowards(want, at, &theta, &verta);
        first_room = pl::LoadS16(base, other + pl::kPropRooms);  // most likely the same room
      }
      const bool moved = TestTeleport(ctx, base, player, want, theta, first_room);
      REXLOG_INFO("[test] tp {:.1f} {:.1f} {:.1f}: {} - {}", want.x, want.y, want.z, moved ? "moved" : "NOT MOVED (no room there)",
                  pl::Describe(base, 0));
      break;
    }
    case pl::Action::kPos:
      for (int n = 0; n < 8; ++n) {
        if (pl::Player(base, n)) REXLOG_INFO("[test] pos {}: {}", r.tag, pl::Describe(base, n));
      }
      break;
    case pl::Action::kCrates: {
      // Every ammo crate that belongs to a weapon pickup: there or taken, its filled slots, the
      // custom ammo in the borrowed one, and how much of that this PC's player carries.
      // A prop is there while it is enabled (+1 bit 0x04, propEnable's). Its time to come back (+2,
      // 60ths of a second) doesn't say it: on a PC that didn't take it, it stays at some value.
      namespace weapons = pd::weapons;
      const auto there = [base](uint32_t prop) { return (base[prop + 1] & 0x04) != 0; };
      for (size_t i = 0; i < weapons::g_crates.size(); ++i) {
        const weapons::Crate& crate = weapons::g_crates[i];
        const uint32_t prop = pl::LoadU32(base, crate.obj + 20);
        if (!prop) {
          REXLOG_INFO("[test] crates {}: {} not made", r.tag, i);
          continue;
        }
        std::string filled;
        for (int t = 1; t <= weapons::kCrateSlotCount; ++t) {
          const uint16_t rounds = weapons::LoadU16(base, crate.obj + weapons::kCrateSlots + uint32_t(t - 1) * 4 + 2);
          if (rounds) filled += fmt::format(" {}x{}", t, rounds);
        }
        const pl::Vec at = pl::LoadVec(base, prop + pl::kPropPos);
        REXLOG_INFO("[test] crates {}: {} at {:.0f} {:.0f} {:.0f} {}, slots{}, own type 0x{:X} for weapon 0x{:X}, carried {}, regen {} flags {:02X}",
                    r.tag, i, at.x, at.y, at.z, there(prop) ? "there" : "taken",
                    filled.empty() ? " empty" : filled, crate.own_type, crate.own_weapon,
                    crate.own_type ? int(pl::LoadU32(base, player + pd::drone::kPlayerAmmoHeld + crate.own_type * 4u)) : 0,
                    pl::LoadS16(base, prop + 2), base[prop + 1]);
      }
      for (size_t i = 0; i < weapons::g_pickups.size(); ++i) {
        const uint32_t prop = pl::LoadU32(base, weapons::g_pickups[i].obj + 20);
        REXLOG_INFO("[test] pickups {}: {} weapon 0x{:X} {}", r.tag, i, weapons::WeaponNumber(base, weapons::g_pickups[i].index),
                    !prop ? "not made" : there(prop) ? "there" : "taken");
      }
      // And what each simulant carries of the custom types.
      for (int n = 0; pd::chr::Bot(base, n); ++n) {
        const uint32_t aibot = pl::LoadU32(base, pd::chr::Bot(base, n) + pd::chr::kChrAibot);
        const uint32_t held = aibot ? pl::LoadU32(base, aibot + pd::chr::kAibotAmmoHeld) : 0;
        if (!held) continue;
        std::string carried;
        for (uint32_t t = 0x10; t < 0x20; ++t) carried += fmt::format(" {:X}:{}", t, int(pl::LoadU32(base, held + t * 4)));
        REXLOG_INFO("[test] crates {}: bot{} carries{}", r.tag, n, carried);
      }
      break;
    }
    case pl::Action::kAmmo:
      pl::StoreU32(base, player + pd::drone::kPlayerAmmoHeld + uint32_t(r.number & 0x1F) * 4, uint32_t(std::max(0, int(r.a))));
      REXLOG_INFO("[test] ammo type 0x{:X}: {} spare rounds", r.number & 0x1F, int(r.a));
      break;
    case pl::Action::kBots:
      for (int n = 0; pd::chr::Bot(base, n); ++n) REXLOG_INFO("[test] bots {}: {}", r.tag, pd::chr::DescribeBot(base, n));
      break;
    case pl::Action::kSims:
      for (int n = 0; pd::chr::Bot(base, n); ++n) REXLOG_INFO("[test] sims {}: {}", r.tag, pd::sims::Describe(base, n));
      break;
    case pl::Action::kNone:
      break;
  }
  pl::Finish();
}
// ---- end of the test tools ---------------------------------------------------------------

// ---- The sniper (pd_sniper.h) ---------------------------------------------------------------
REXCVAR_DEFINE_BOOL(pd_sniper_head_kill, true, "PerfectDark", "Sniper: a head shot kills (through a shield too)");
REXCVAR_DEFINE_INT32(pd_sniper_body_pct, 70, "PerfectDark", "Sniper: a body hit's share of a full health, %");
REXCVAR_DEFINE_INT32(pd_sniper_limb_pct, 45, "PerfectDark", "Sniper: an arm or leg hit's share of a full health, %");
REXCVAR_DEFINE_INT32(pd_sniper_hip_spread, 45, "PerfectDark",
                     "Sniper: the shot's spread when not aiming (the Shotgun's is 30; 0 = none)");
REXCVAR_DEFINE_DOUBLE(pd_sniper_pitch, 0.85, "PerfectDark", "Sniper: the shot sound's pitch (1 = the Magnum's own)");
REXCVAR_DEFINE_INT32(pd_sniper_power, 100, "PerfectDark", "Sniper: its shots' damage, %");
REXCVAR_DEFINE_INT32(pd_sniper_fire_rate, 100, "PerfectDark", "Sniper: its fire rate, % (100: one shot every 1.25 s)");
REXCVAR_DEFINE_INT32(pd_sniper_clip, 4, "PerfectDark", "Sniper: its clip (rounds)");
REXCVAR_DEFINE_INT32(pd_sniper_zoom1, 10, "PerfectDark", "Sniper: its first zoom level (x)");
REXCVAR_DEFINE_INT32(pd_sniper_zoom2, 30, "PerfectDark", "Sniper: its second zoom level (x)");
REXCVAR_DEFINE_INT32(pd_sniper_zoom3, 50, "PerfectDark", "Sniper: its third zoom level (x)");
REXCVAR_DEFINE_DOUBLE(pd_sniper_knockback, 3.0, "PerfectDark", "Sniper: a hit's push, x the game's own");
REXCVAR_DEFINE_INT32(pd_sniper_flash_ms, 350, "PerfectDark", "Sniper: the victim's red flash, ms");
REXCVAR_DEFINE_INT32(pd_sniper_blur, 1000, "PerfectDark", "Sniper: the victim's blur (the game draws up to 5000)");
REXCVAR_DEFINE_DOUBLE(pd_sniper_flinch, 4.0, "PerfectDark", "Sniper: the victim's view kick, degrees");
REXCVAR_DEFINE_INT32(pd_sniper_camo_pct, 85, "PerfectDark", "Sniper: Camo, how hidden a scoped holder is (%)");
REXCVAR_DEFINE_DOUBLE(pd_sniper_camo_damage, 2.0, "PerfectDark", "Sniper: Camo, the damage a cloaked holder takes (x)");
// (A setting of its own, off, and not a trail time of 0: settings saved before have the time at 6.)
REXCVAR_DEFINE_BOOL(pd_sniper_trails, false, "PerfectDark", "Sniper: Thermal, the others leave footprints that glow");
REXCVAR_DEFINE_INT32(pd_sniper_trail_seconds, 6, "PerfectDark", "Sniper: Thermal, how long a heat trail's footprint glows (s)");
REXCVAR_DEFINE_BOOL(pd_sniper_trail_los, true, "PerfectDark", "Sniper: Thermal, walls hide the heat trails behind them");
REXCVAR_DEFINE_BOOL(pd_sniper_heat_sources, true, "PerfectDark", "Sniper: Thermal, placed mines, sentries, thrown Dragons and Detonator bolts glow");

// This PC's own sniper rules, from its settings (the host's reach the others in a later step).
pd::sniper::Rules PdSnipeOwnRules() {
  pd::sniper::Rules r;
  r.head_kill = REXCVAR_GET(pd_sniper_head_kill);
  r.body_pct = std::clamp(REXCVAR_GET(pd_sniper_body_pct), 0, 1000);
  r.limb_pct = std::clamp(REXCVAR_GET(pd_sniper_limb_pct), 0, 1000);
  r.hip_spread = std::clamp(REXCVAR_GET(pd_sniper_hip_spread), 0, 500);
  r.pitch = float(std::clamp(REXCVAR_GET(pd_sniper_pitch), 0.25, 4.0));
  r.power = std::clamp(REXCVAR_GET(pd_sniper_power), 0, 1000);
  r.fire_rate = std::clamp(REXCVAR_GET(pd_sniper_fire_rate), 10, 1000);
  r.clip = std::clamp(REXCVAR_GET(pd_sniper_clip), 1, 255);
  r.zoom[0] = std::clamp(REXCVAR_GET(pd_sniper_zoom1), 1, 200);
  r.zoom[1] = std::clamp(REXCVAR_GET(pd_sniper_zoom2), 1, 200);
  r.zoom[2] = std::clamp(REXCVAR_GET(pd_sniper_zoom3), 1, 200);
  r.knockback = float(std::clamp(REXCVAR_GET(pd_sniper_knockback), 0.0, 20.0));
  r.flash_ms = std::clamp(REXCVAR_GET(pd_sniper_flash_ms), 0, 3000);
  r.blur = std::clamp(REXCVAR_GET(pd_sniper_blur), 0, 5000);
  r.flinch = float(std::clamp(REXCVAR_GET(pd_sniper_flinch), 0.0, 45.0));
  r.camo_pct = std::clamp(REXCVAR_GET(pd_sniper_camo_pct), 0, 100);
  r.camo_damage = float(std::clamp(REXCVAR_GET(pd_sniper_camo_damage), 0.0, 20.0));
  r.trails = REXCVAR_GET(pd_sniper_trails);
  r.trail_seconds = std::clamp(REXCVAR_GET(pd_sniper_trail_seconds), 0, 60);
  r.trail_los = REXCVAR_GET(pd_sniper_trail_los);
  r.heat_sources = REXCVAR_GET(pd_sniper_heat_sources);
  return r;
}

// The rules in use: this PC's own offline or when hosting (sent to the joined PCs as the
// "SNIP" host blob); on a joined PC the host's (the defaults until they are heard). As the
// other custom weapons' (PdSwapRulesFrame).
bool snipe_hosting = false;
pd::sniper::Rules snipe_sent;
uint32_t snipe_poll_frames = 0;
void PdSnipeRulesFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  namespace sniper = pd::sniper;
  const sniper::Rules own = PdSnipeOwnRules();
  if (netplay::IsHostingSession()) {
    if (!snipe_hosting || !sniper::SameRules(own, snipe_sent)) {
      const std::vector<uint8_t> blob = sniper::EncodeBlob(own);
      netplay::SetHostBlob(sniper::kBlobKey, blob.data(), blob.size());
      REXLOG_INFO("[sniper] hosting: rules sent to the joined PCs: {}", sniper::Describe(own));
      snipe_hosting = true;
      snipe_sent = own;
    }
    sniper::g_rules = own;
    return;
  }
  snipe_hosting = false;
  if (!netplay::IsJoinedSession()) {
    sniper::g_rules = own;
    return;
  }
  if (++snipe_poll_frames % 30 != 0) return;
  netplay::HostBlob blob;
  sniper::Rules host;  // the defaults until the host's are heard
  const bool heard = netplay::LatestHostBlob(sniper::kBlobKey, &blob) && sniper::DecodeBlob(blob.data, &host);
  if (!sniper::SameRules(host, sniper::g_rules)) {
    REXLOG_INFO("[sniper] joined: {}: {}", heard ? "the host's rules" : "default rules (nothing heard)",
                sniper::Describe(host));
  }
  sniper::g_rules = host;
}

// Once a frame (game thread): the rules, and who holds the sniper.
void PdSnipeFrame(uint8_t* base) {
  namespace sniper = pd::sniper;
  namespace pl = pd::player;
  PdSnipeRulesFrame();
  if (pl::LoadU32(base, pd::cham::kGVarsMpRunning) == 0) {
    std::fill(std::begin(sniper::g_held_frame), std::end(sniper::g_held_frame), 0u);
    std::fill(std::begin(sniper::g_bot_held_frame), std::end(sniper::g_bot_held_frame), 0u);
    sniper::g_thermal = false;  // a new match starts with its own devices
    return;
  }
  sniper::NoteHolders(base, pl::LoadU32(base, pl::kLevelFrames));
  // The local player's zoom: back to the first level in a new life; while it holds the
  // sniper, the level's fov is the sniper's zoom fov (the view, the sight and the HUD read it).
  const uint32_t me = pl::Player(base, 0);
  if (!me) return;
  if (pl::LoadU32(base, me + sniper::kPlayerIsDead) != 0) sniper::g_zoom = {};
  if (sniper::Holds(base, me)) pl::StoreF32(base, me + sniper::kPlayerZoomFov, sniper::ZoomFov(sniper::g_rules, sniper::g_zoom.level));
  // Thermal: the IR scanner while aiming with the second function selected (pd_sniper.h "Thermal").
  const bool alive = pl::LoadU32(base, me + sniper::kPlayerIsDead) == 0;
  const bool thermal = alive && sniper::Holds(base, me) && sniper::SecondarySelected(base, 0) && sniper::Aiming(base, me);
  if (sniper::SetThermal(base, me, thermal)) {
    REXLOG_INFO("[sniper] thermal {} (devices {:08X})", thermal ? "on" : "off", pl::LoadU32(base, me + sniper::kPlayerDevices));
  }
}

// The input step before its zoom calls (0x820F4238; sp = r1, gvars = r27): for the sniper the
// zoom pushes (left stick up / down while aiming) step its zoom level (pd_sniper.h "Zoom"); true = jump past the game's
// continuous zoom (to 0x820F4260).
bool PdSnipeZoom(uint8_t* base, uint32_t sp, uint32_t gvars) {
  namespace sniper = pd::sniper;
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, gvars + 1188);  // the current player
  if (!sniper::Holds(base, player)) return false;
  const bool zoom_out = pl::LoadF32(base, sp + 240) > 0.0f;  // movedata zoomoutfovpersec
  const bool zoom_in = pl::LoadF32(base, sp + 244) > 0.0f;   // movedata zoominfovpersec
  if (sniper::StepZoom(zoom_in, zoom_out)) {
    REXLOG_INFO("[sniper] zoom level {} ({}x)", sniper::g_zoom.level + 1, sniper::g_rules.zoom[sniper::g_zoom.level]);
    pl::StoreF32(base, player + sniper::kPlayerZoomFov, sniper::ZoomFov(sniper::g_rules, sniper::g_zoom.level));
  }
  return true;
}

// chr_damage just before it sends a player hit (via PdSlowHitSend): a sniper hit is sent
// marked, disarm 1 with blur code 0 (pd_sniper.h, "a marked hit"). Returns true if it was.
bool PdSnipeHitSend(const uint8_t* base, uint32_t gset, uint32_t* disarm, uint32_t* blur_code) {
  if (!gset || base[gset] != pd::sniper::kWeapon) return false;
  *disarm = 1;
  *blur_code = 0;
  return true;
}

// The player-hit function's entry on the victim's PC (via PdSlowHitEntry): a marked hit from
// a sniper holder is noted for the rest of the replay, and its disarm cleared. Returns true
// if it was one. r3/r4 = the attacker's and the victim's numbers on this PC.
bool PdSnipeHitEntry(const uint8_t* base, uint32_t sp, uint32_t* disarm, uint32_t r3, uint32_t r4) {
  namespace sniper = pd::sniper;
  namespace pl = pd::player;
  sniper::g_marked = {};
  if (*disarm != 1 || base[sp + 87] != 0) return false;
  const int attacker = int(r3);
  if (pd::swap::Holds(base, attacker) || pd::swap::BotHolds(base, attacker)) return false;  // the Swap Mine's mark
  if (!sniper::HeldRecently(base, attacker, pl::LoadU32(base, pl::kLevelFrames))) return false;
  *disarm = 0;
  if (r4 == 0) sniper::g_marked = {true, attacker};  // this PC's player was hit
  REXLOG_INFO("[sniper] marked hit from player {} on player {}", attacker, r4);
  return true;
}

// The player-hit function at its shield check (0x821276EC; sp = its stack, f30 = the health
// the hit takes): a sniper's marked hit punches this PC's player (pd_sniper.h "Hit punch");
// true = jump past the shield (a sniper's killing head shot).
bool PdSnipePierceShield(uint8_t* base, uint32_t sp, uint32_t chr, double damage, double health_amount) {
  namespace sniper = pd::sniper;
  namespace pl = pd::player;
  if (sniper::g_marked.on) {
    const uint32_t player = pl::Player(base, 0);
    const sniper::Flinch f =
        sniper::Punch(base, sniper::g_rules, player, chr, sp, pl::LoadU32(base, pl::kLevelFrames));
    PerfectDarkApp::AddLookTurn(f.theta, f.verta);
  }
  const bool pierce = sniper::PierceShield(health_amount);
  if (pierce) REXLOG_INFO("[sniper] head shot: past the shield");
  return pierce;
}

// chr_damage's entry (the shooter's PC; chr = the victim): a sniper holder in camo takes
// camo_damage times the damage (pd_sniper.h "Camo").
double PdSnipeCamoDamage(const uint8_t* base, uint32_t chr, double damage) {
  const double d = pd::sniper::CamoDamage(base, pd::sniper::g_rules, chr, damage);
  if (d != damage) REXLOG_INFO("[sniper] camo: damage {:.2f} -> {:.2f}", damage, d);
  return d;
}

// obj_damage's glass check (0x82220CF0): a glass pane breaks once its damage (obj+76, s16)
// reaches its most (obj+78). A sniper shot raises the damage to the most, so every pane
// it goes through breaks with one shot (pd_sniper.h "Glass").
void PdSnipeGlass(uint8_t* base, uint32_t obj, uint32_t weapon, uint32_t playernum) {
  namespace pl = pd::player;
  const int16_t damage = pl::LoadS16(base, obj + 76);
  const int16_t most = pl::LoadS16(base, obj + 78);
  const uint32_t player = playernum < 8 ? pl::Player(base, int(playernum)) : 0;
  if (!pd::sniper::BreaksGlass(weapon, pd::sniper::Holds(base, player))) return;
  if (damage < most) pl::StoreS16(base, obj + 76, most);
}

// chr_damage's entry, before the power setting: a sniper shot's damage for the part it hit
// (pd_sniper.h Damage); a killing head shot also clears `*damage_shield` (r9).
double PdSnipeDamage(const uint8_t* base, uint32_t gset, uint32_t hitpart, uint32_t* damage_shield, double damage) {
  if (!gset || base[gset] != pd::sniper::kWeapon) return damage;
  const double d = pd::sniper::Damage(pd::sniper::g_rules, hitpart, damage, damage_shield);
  REXLOG_INFO("[sniper] hit part {}: damage {:.2f} -> {:.2f}{}", int32_t(hitpart), damage, d,
              *damage_shield ? "" : " (through the shield)");
  return d;
}

// A shot's spread, as the shot is built (r28/r30 = the player, the spread in f30/f31).
double PdSnipeShotSpread(const uint8_t* base, uint32_t player, double spread) {
  return pd::sniper::ShotSpread(base, player, spread);
}

// Just after a shot's sound started (r3 = its handle, `gset` = the gun's; +3 = the function): a
// sniper's shot and the Shredder's are pitched as the game pitches the Mauler's charged shot, sub_8224E368(handle, 16, pitch).
void PdSnipeShotSound(PPCContext& ctx, uint8_t* base, uint32_t gset, uint32_t handle) {
  if (!gset || !handle) return;
  float pitch;
  if (base[gset] == pd::sniper::kWeapon) {
    pitch = pd::sniper::g_rules.pitch;
  } else if (base[gset] == pd::shredder::kWeapon) {
    pitch = pd::shredder::PitchOf(base[gset + 3] & 1);
  } else {
    return;
  }
  uint32_t bits;
  std::memcpy(&bits, &pitch, 4);
  PPCContext call = ctx;
  call.r3.u64 = handle;
  call.r4.u64 = 16;
  call.r5.u64 = bits;
  sub_8224E368(call, base);
}



// ---- The mod menu (pd_mod_menu.h) ------------------------------------------------------
// The panel itself is PdModMenuDialog (perfect_dark_app.h), opened with this key.
REXCVAR_DEFINE_STRING(pd_mod_menu_key, "F8", "PerfectDark",
                      "Opens the mod menu (the custom weapons' and simulants' settings, changed in game): "
                      "F1-F12 (not F4, F7, F9, F12), a letter or a digit; empty turns it off");

// Each frame (game thread): the panel's changes go into the cvars here, where the game reads
// them, and the file is saved once the panel closes after a change.
void PdModMenuFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  if (pd::mod_menu::Frame(netplay::IsJoinedSession(), netplay::IsHostingSession())) {
    PerfectDarkApp::SavePcSettings();
    REXLOG_INFO("[modmenu] settings saved");
  }
}

// ---- The Arena Modifiers panel (pd_atmosphere.h) -----------------------------------------
// The panel is PdArenaModsDialog (perfect_dark_app.h), opened with this key.
REXCVAR_DEFINE_STRING(pd_arena_mods_key, "F9", "PerfectDark",
                      "Opens the Arena Modifiers panel (the map atmosphere: time of day, lights, fog): "
                      "F1-F12 (not F4, F7, F12), a letter or a digit; empty turns it off. While it is F9, F9 "
                      "doesn't open the developer settings panel");

void PdArenaModsFrame() {
  namespace netplay = rex::kernel::xam::netplay;
  if (pd::atmo::PanelFrame(netplay::IsJoinedSession(), netplay::IsHostingSession())) {
    PerfectDarkApp::SavePcSettings();
    REXLOG_INFO("[atmo] panel: settings saved");
  }
}

void PdNoteGameFrame(uint8_t* base) {
  PdModMenuFrame();  // first: this frame's weapon frames below already see the changes
  PdArenaModsFrame();
  PdCustomInstall(base);
  PdXbowNetFrame();
  PdShredFrame(base);
  PdDartFrame(base);
  PdRiposteFrame(base);
  PdPsgFrame(base);
  PdFenceFrame(base);
  PdScorpFrame(base);
  PdPulsarFrame(base);
  PdHydraFrame(base);
  PdGasFrame(base);
  PdSlowFrame(base);
  PdChamFrame(base);
  PdSwapFrame(base);
  PdPhantomFrame(base);
  PdDroneRulesFrame();
  PdGeminiRulesFrame();
  PdSnipeFrame(base);
  PdTuningFrame(base);
  PdFileOverrideNetFrame();
  PdCustomMapsNetFrame();
  PdMpMusicFrame(base);
  PdWeaponsFrame();
  PerfectDarkApp::NoteGameStage(
      _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + 0x826492E0)),   // stage
      _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + 0x82648BF8 + 0x0C)));  // level frames
  if (!rex::diag::TimingLogOn()) return;
  constexpr uint32_t kGVars = 0x82648BF8;
  static const int64_t freq = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f.QuadPart;
  }();
  static int64_t window_start = 0, last_frame = 0;
  static uint64_t frames = 0, steps = 0, doubles = 0, long_frames = 0, network_frames = 0;
  static uint32_t most = 0;
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  const uint32_t step = _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + kGVars));
  const bool network_clock = base[kGVars + 0x731] != 0;
  if (last_frame && now.QuadPart - last_frame < freq) {
    const double ms = double(now.QuadPart - last_frame) * 1000.0 / double(freq);
    ++frames;
    steps += step;
    most = std::max(most, step);
    if (step >= 2) ++(ms < 20.0 ? doubles : long_frames);
    if (network_clock) ++network_frames;
  }
  last_frame = now.QuadPart;
  // The game thread's own split over the window (issue #1): how much of each
  // frame it spent in the GPU-completion poll, and how much it was on a CPU.
  static uint64_t window_tsc = 0, window_cycles = 0;
  if (!window_start) {
    window_start = now.QuadPart;
    window_tsc = rex::diag::TscNow();
    window_cycles = rex::diag::ThreadCycles();
    t_gpu_poll_ticks = 0;
    t_gpu_poll_cycles = 0;
    t_gpu_poll_waits = 0;
  }
  if (now.QuadPart - window_start >= 10 * freq) {
    const double seconds = double(now.QuadPart - window_start) / double(freq);
    REXLOG_INFO("[timing] game steps: {} frames, game time {:.2f}% of real time, {} double "
                "steps (2+ steps in a frame under 20 ms), {} long frames with 2+ steps, most {} "
                "in one frame{}",
                frames, double(steps) / (seconds * 60.0) * 100.0, doubles, long_frames, most,
                network_frames ? fmt::format(", network clock for {} frames", network_frames)
                               : std::string());
    const uint64_t tsc = rex::diag::TscNow();
    const uint64_t cycles = rex::diag::ThreadCycles();
    if (frames && tsc > window_tsc) {
      const double wall_ms = seconds * 1000.0;
      const double tsc_per_ms = double(tsc - window_tsc) / wall_ms;
      const double n = double(frames);
      const double poll_ms = double(t_gpu_poll_ticks) * 1000.0 / double(freq);
      const double cpu_ms = double(cycles - window_cycles) / tsc_per_ms;
      const double poll_cpu_ms = double(t_gpu_poll_cycles) / tsc_per_ms;
      REXLOG_INFO("[timing] game thread per frame: {:.2f} ms = waiting for the GPU {:.2f} ms (on a "
                  "CPU {:.2f} ms, {:.1f} waits a frame), the rest {:.2f} ms (on a CPU {:.2f} ms)",
                  wall_ms / n, poll_ms / n, poll_cpu_ms / n, double(t_gpu_poll_waits) / n,
                  (wall_ms - poll_ms) / n, (cpu_ms - poll_cpu_ms) / n);
    }
    window_tsc = tsc;
    window_cycles = cycles;
    t_gpu_poll_ticks = 0;
    t_gpu_poll_cycles = 0;
    t_gpu_poll_waits = 0;
    window_start = now.QuadPart;
    frames = steps = doubles = long_frames = network_frames = 0;
    most = 0;
  }
}

bool PdIdleSleep() {
  if (!REXCVAR_GET(pd_sleep_in_waits)) return false;
  SleepHalfMillisecond();
  return true;
}

// A network match's frame wait (sub_8214D6C8, the loop at 0x8214D8A8 that reads the
// match clock until the next frame is due), each time it is about to go round again.
// Under Xenos the game thread has spent the frame waiting for the GPU before it gets
// here, so the loop seldom turns; with gpu_native nothing else waits and it spun
// through most of every frame (a native host: 16.6 ms on a CPU per 16.7 ms frame,
// 2026-11-03). Yield for the first 0.5 ms of a wait, then sleep in 0.5 ms steps.
void PdNetFrameWaitBackoff() {
  if (!REXCVAR_GET(pd_sleep_in_waits)) return;
  thread_local int64_t wait_start = 0;
  thread_local int64_t last_poll = 0;
  static const int64_t freq = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f.QuadPart;
  }();
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  if (now.QuadPart - last_poll > freq / 500) wait_start = now.QuadPart;  // a new wait
  if (now.QuadPart - wait_start < freq / 2000) {
    SwitchToThread();
  } else {
    SleepHalfMillisecond();
  }
  QueryPerformanceCounter(&now);
  last_poll = now.QuadPart;
}

// Menu rows the game skips (greyed out or hidden): called from the dialog tick in
// generated/default (perfect_dark_recomp.8.cpp sub_821C7198). See
// PerfectDarkApp::MenuItemSkipped.
// Photo faces: a pick asked for with P is made here, on the game thread (app FacePickOnGameThread).
void PdFacePickOnGameThread(uint32_t dialog) {
  PerfectDarkApp::FacePickOnGameThread(dialog);
}

bool PdMenuSkipScanWanted(uint32_t dialog) {
  return PerfectDarkApp::MenuSkipScanWanted(dialog);
}

void PdMenuSkipNote(uint32_t item, uint32_t skipped) {
  PerfectDarkApp::MenuSkipNote(item, skipped != 0);
}

// Mouse look in networked matches: called from the game's input code in
// generated/default (perfect_dark_recomp.15.cpp sub_82294F00, .13.cpp
// sub_8225D9F8, .6.cpp sub_82187900). See PerfectDarkApp::NetLookSend.
void PdNetLookSend(uint32_t input, uint32_t frame) {
  PerfectDarkApp::NetLookSend(input, frame);
}

void PdNetLookReceive(uint32_t record, uint32_t input) {
  PerfectDarkApp::NetLookReceive(record, input);
}

void PdNetLookApply(uint32_t pad) {
  PerfectDarkApp::NetLookApply(pad);
}

uint32_t PdNetLocalInput(uint32_t input) {
  return PerfectDarkApp::NetLocalInput(input);
}

REX_DEFINE_APP(perfect_dark, PerfectDarkApp::Create)

// The walk tick's fall step (sub_821032A0 at 0x821039C0: f13 = the gravity just
// loaded, r11 = the player): a custom map's gravity zone (pd_map_mechanics.h) scales it
// for this PC's player.
// It also notes how the floor went down, for PdLandsSoftly.
void PdMapGravity(PPCRegister& f13, PPCRegister& r11) {
  const uint8_t* base = rex::system::kernel_state()->memory()->virtual_membase();
  if (r11.u32 != pd::player::Player(base, 0)) return;
  pd::fixes::Falling(base, r11.u32);
  if (pd::mech::g_gravity_factor == 1.0f) return;
  f13.f64 *= double(pd::mech::g_gravity_factor);
}

// The same walk tick, as `player` lands and before the game lowers their view for it (0x82103BC0):
// true skips that (pd_game_fixes.h: they only ran down some stairs).
bool PdLandsSoftly(const uint8_t* base, uint32_t player) {
  if (player != pd::player::Player(base, 0)) return false;
  return pd::fixes::LandsSoftly();
}

// The head update (sub_820F0150, at 0x820F068C) is about to hand on this frame's head: its place at
// sp+80 (x, y = the height, z), its up at sp+96 and look at sp+112 (pd_game_fixes.h: the sinking view).
void PdSaneHead(uint8_t* base, uint32_t sp) {
  namespace pl = pd::player;
  const uint32_t player = pl::LoadU32(base, 0x82648BF8 + 1188);  // whose turn it is
  if (!player || player != pl::Player(base, 0) || pl::LoadU32(base, player + kPlayerIsDead) != 0) return;
  const float height = pl::LoadF32(base, sp + 84), sane = pd::fixes::SaneHeadHeight(base, player, height);
  static bool wrong = false;  // the last frame's too: one line in the log each time it happens
  if (sane != height) {
    pl::StoreF32(base, sp + 84, sane);
    if (!wrong) REXLOG_INFO("[fixes] the head animation gave a height of {:.1f}: {:.1f} kept instead", height, sane);
  }
  wrong = sane != height;
}

// A sliding door was just made (door_init, 0x8221F880): Felicity's goes deeper into its wall.
void PdDoorSlide(uint8_t* base, uint32_t door) {
  namespace stages = pd::stages;
  const uint32_t index = stages::U32(base + stages::kStageIndex);
  if (index >= stages::kStageCount) return;
  const int stage = stages::S16(base + stages::kStages + index * stages::kStageEntrySize + stages::kStageId);
  if (pd::fixes::SlideDeeper(base, door, stage))
    REXLOG_INFO("[fixes] stage 0x{:02X}: door at pad {} slides deeper into its wall", stage, pd::fixes::pl::LoadS16(base, door + pd::fixes::kDoorPad));
}
