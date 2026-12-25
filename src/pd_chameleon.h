// Perfect Dark XBLA PC Recomp - the Chameleon, which players see as the "Stalker" (renamed
// 2026-12-26; the code, the pd_cham_* settings and the files keep the old name).
//
// A stealth gun: while you hold it you are cloaked and see the arena in X-ray, and its
// shots go through walls.
//   - Cloak: on as long as the gun is held (no ammo cost). Firing shows you for a moment
//     (the game's own reveal, pd_cham_reveal_ms); changing weapon ends the cloak.
//   - Stillness: a cloaked Chameleon holder standing still is fully invisible; moving,
//     the cloak's shimmer shows more.
//   - X-ray: the view of the X-ray scanner (solo item) while the gun is held.
//   - Through walls: the shot ignores walls, as the Farsight's does.
//   - The shot: the silenced Falcon 2's (its rate, sound, animations), the Phoenix's
//     damage (1.1), drawn as a laser-like tracer (teal by default).
//   - Mutual sight: two Chameleon holders see each other despite the cloak.
//   - Secondary, "Sonar Pulse": empties the clip and does not reveal you; for 4 s every
//     other player is marked on your screen, at any distance and through walls
//     (perfect_dark_app.h DrawChameleonSonar); 8 s between pulses.
//
// A custom weapon (pd_custom_weapons.h) made from the silenced Falcon 2 (weapon 3: its
// model, animations and ammo). The game glue (settings, hooks, the per-frame work) is in
// main.cpp and perfect_dark_hooks.cpp; the hook sites in perfect_dark_config.toml,
// "Chameleon". Research notes: docs/research/custom-weapons.md, "Chameleon".
//
// How each part works, with the game code it uses (N64 decomp names, XBLA addresses):
//
// Through walls. shot_calculate_hits (sub_821FBAA8) tests the shot against the level's
// walls room by room (bg_test_hit_in_room); a wall hit ends the shot there. The game
// skips that test for the Farsight, but only while its scope is in X-ray mode (`weapon
// == 22 && visionmode == XRAY` at 0x821FBD6C). For the Chameleon the hook there jumps
// straight past the wall loop (0x821FBF34), whatever the view: with no wall hit the
// shot's later wall code (shorter shot, bullet holes, sparks) is skipped too, as the
// Farsight's is. But the game tests the shot only against players it counts as on screen
// (g_Vars.onscreenprops): test R1's shots through a wall at 1180 units hit nothing, even
// with the X-ray range at 2000. So when a Chameleon shot hits no player in the game's own
// test (g_shot_hit_player: no hit was sent), the shooter's PC finds the first player on
// the shot's line within the X-ray distance itself (main.cpp PdChamShotHit, the body
// capsule the Shredder and Chronos use) and damages them with chr_damage_by_laser,
// which gives the shooter the frag and reaches the victim's PC.
//
// X-ray. bgun_tick_gameplay2 (sub_8217CD40) sets the player's view (player+16, u16
// visionmode: 0 normal, 1 X-ray) every frame: X-ray while the X-ray scanner is on (its
// colours) or the Farsight's scope is up, else normal. For the Chameleon the hook at
// the "else" (0x8217CE50) jumps to the scanner's branch (0x8217CE00). The colours (+601
// .. +603 ecol, +632..+634 epcol) can then be the Farsight's (pd_cham_xray_colours). The
// range: each frame the level renderer (sub_820D9270) copies the stage's X-ray range
// into player+36 (eraserpropdist: props further than this are not drawn, and not hit) and
// +40 (eraserbgdist: the walls, a little further). Felicity's is only 400 units (test R1:
// shots through a wall at 1180 units hit nothing), so a Chameleon holder's is set to
// pd_cham_xray_distance units instead (the walls' kept the stage's margin beyond it).
//
// Cloak. The RCP120's secondary turns on DEVICE_CLOAKRCP120 (0x80 in player+196,
// devicesactive). Then:
//   - the chr tick (sub_82108BD0, chr.c ~2193) cloaks the player when `weapon == RCP120`
//     and the device is on: the Chameleon answers as the RCP120 there (0x8210904C);
//   - the gun tick (bondgun.c ~8050) takes ammo for it while cloaked, and turns it off
//     when the weapon is no longer the RCP120 (0x8217D018). The Chameleon turns the
//     device on every frame (0x8217CF08) and jumps past the ammo part (0x8217CF2C ->
//     0x8217D0D4). Changing weapon then turns it off, as the game does for the RCP120.
//   - firing calls chr_uncloak_temporarily (sub_82108B90): uncloaked for 120 frames
//     (chr+730 cloakpause, 60ths of a second), cloaked again after. The Chameleon's
//     length is pd_cham_reveal_ms (0x82108BB4).
// The cloak itself (chr+20 bit 0x20000000) reaches the other PCs as the game's own does.
//
// How cloaked a player looks: chr_get_cloak_alpha (sub_821092E8, 0 invisible .. 255
// opaque; a finished cloak shimmers between 1 and 20) multiplies the chr's alpha when it
// is drawn. Its result is changed for Chameleon holders (CloakAlpha below): Stillness and
// Mutual sight. It runs on each PC for each chr it draws, so each PC decides from what
// it sees (the holder's movement, its own player's weapon).
//
// Sonar Pulse. The secondary is a "special" function (INVENTORYFUNCTYPE_SPECIAL, N64
// funcdef_special: +0x14 its special number, +0x18 recovery). Firing it, the hand's
// attack (hand_tick_attack sub_821FC9D8) switches on that number, and knows only 1-12:
// kSpecialSonar does nothing there, and no shot, sound or reveal happens. The hook at
// that switch (0x821FCB00) starts the pulse instead (Fire below). It is local: the
// markers are drawn on the shooter's screen only, and during it the radar shows cloaked
// players too (the radar's cloak check, 0x821F5FBC).
//
// Header-only, C++17.
#pragma once

#include "pd_chr.h"  // simulants

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <set>
#include <vector>

#include "pd_player.h"

namespace pd::cham {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x4F;    // the custom weapon's number (pd_custom_weapons.h)
constexpr uint8_t kFalcon2Silencer = 3;  // its base weapon (4 is the Falcon 2 with the scope)
constexpr uint8_t kRcp120 = 13;      // whose cloak it uses
constexpr uint8_t kFarsight = 22;
constexpr uint16_t kTextSonar = 0x4C8B;  // its secondary's name: L_GUN_139, the Horizon Scanner's (solo only)
inline const char* const kSonarName = "Sonar Pulse";

// ---- Player and chr fields (XBLA) -------------------------------------------------------
constexpr uint32_t kGVars = pl::kGVars;
constexpr uint32_t kGVarsCurrentPlayer = kGVars + 1188;
constexpr uint32_t kGVarsMpRunning = kGVars + 1336;
constexpr uint32_t kClockFreal = kGVars + 76;  // f32 lvupdate60freal: 60ths of a second this frame
constexpr uint32_t kPlayerVisionMode = 16;     // u16: 0 normal, 1 X-ray
constexpr uint32_t kPlayerDevices = 196;       // u32 devicesactive
constexpr uint32_t kPlayerIsDead = 224;
constexpr uint32_t kPlayerXrayPropDist = 36;   // f32 eraserpropdist
constexpr uint32_t kPlayerXrayBgDist = 40;     // f32 eraserbgdist
constexpr uint32_t kPlayerEcol = 601;          // u8 ecol_1..3 (+601..+603)
constexpr uint32_t kPlayerEpcol = 632;         // u8 epcol_0..2 (+632..+634)
constexpr uint32_t kPlayerHandLoaded = 1632 + 544;  // the right hand's s32 loadedammo[0]
constexpr uint32_t kDeviceCloakRcp120 = 0x80;
constexpr uint32_t kChrProp = 28;              // chr->prop
constexpr uint32_t kChrHidden = 20;            // u32 hidden flags
constexpr uint32_t kChrHiddenCloaked = 0x20000000;
constexpr uint32_t kChrCloakPause = 730;       // s16, 60ths of a second
constexpr uint32_t kChrCloakFade = 737;        // u8: bit 0 = cloakfadefinished, bits 1-7 = cloakfadefrac
constexpr uint8_t kPropTypePlayer = 6;

inline bool IsLocalPlayer(const uint8_t* base, uint32_t player) { return player && pl::Player(base, 0) == player; }
inline bool Holds(const uint8_t* base, uint32_t player) {
  return player && base[player + pl::kWeapon] == kWeapon;
}

// The player struct whose chr is `chr`, and its number on this PC (or -1).
inline int PlayerNumberOfChr(const uint8_t* base, uint32_t chr) {
  if (!chr) return -1;
  const uint32_t prop = pl::LoadU32(base, chr + kChrProp);
  if (!prop || base[prop] != kPropTypePlayer) return -1;
  for (int n = 0; n < 8; ++n) {
    const uint32_t player = pl::Player(base, n);
    if (player && pl::PropOf(base, player) == prop) return n;
  }
  return -1;
}

// ---- Its two functions --------------------------------------------------------------
//
// Its weapon definition is a copy of the silenced Falcon 2's (pd::custom::Install). That
// gun's shot (invfunc_falcon2silenced_singleshot: recovery 16 frames, the recoil timings
// unk24-unk27 3/5/2/0, damage 1.0) is the Phoenix primary's rate (also 16 and 3/5/2/0);
// the copy gets the Phoenix's damage (pd_cham_damage, 1.1). Struct funcdef_shoot: +0x18 s8
// recoverytime60, +0x1C f32 damage, +0x27 s8 unk27.
// Its fire rate: with unk27 >= 0 a NEW press of the trigger fires as soon as the recoil
// (unk24 + unk25 = 8 frames) is over, so mashing fired ~7 shots a second. With unk27 = -1
// (as Chronos's, pd_slow.h) every shot waits the recoil + recoverytime60: the copy gets -1
// and a recovery of 22 frames (30 frames a shot = 2 shots a second: fire rate 100%; the
// setting changes it from there, pd_weapon_tuning.h).
// The secondary is a special function made from nothing (N64 struct funcdef_special: +0
// type, +4 name, +7 ammoindex, +8 noise settings, +0x10 flags, +0x14 special number,
// +0x18 recovery): no ammo of its own (ammoindex -1: the pulse's cost is taken by Fire),
// the silenced shot's noise settings. (Not a copy of the RCP120's Cloak: on XBLA that
// function is an automatic shot, type 0x101, which only has the Cloak's name; copying it
// made the hand tick read the special number as a recoil-settings pointer, test R1.)
// The definition's flags (+0x4C) lose WEAPONFLAG_DUALWIELD: two Chameleons do not make
// a pair of guns.
constexpr uint32_t kDefPrimary = 0x14;
constexpr uint32_t kDefSecondary = 0x18;
constexpr uint32_t kDefFlags = 0x4C;
constexpr uint32_t kWeaponFlagDualWield = 0x1000;
constexpr uint32_t kFuncSize = 0x40;       // struct funcdef_shoot is 0x3D bytes
constexpr uint32_t kSpecialSize = 0x20;    // struct funcdef_special
constexpr uint32_t kFuncType = 0x00;
constexpr uint32_t kFuncTypeSpecial = 4;   // INVENTORYFUNCTYPE_SPECIAL
constexpr uint32_t kFuncName = 0x04;
constexpr uint32_t kFuncAmmoIndex = 0x07;
constexpr uint32_t kFuncNoise = 0x08;
constexpr uint32_t kFuncFlags = 0x10;
constexpr uint32_t kFuncRecovery = 0x18;
constexpr uint32_t kFuncDamage = 0x1C;
constexpr uint32_t kFuncUnk27 = 0x27;
constexpr uint32_t kSpecialNumber = 0x14;
constexpr uint32_t kSpecialRecovery = 0x18;
constexpr uint32_t kFuncFlagNoMuzzleFlash = 0x2000;
constexpr uint32_t kSpecialSonar = 21;     // a special number the game does not have (it knows 1-12)
constexpr uint32_t kSpecialRecovery60 = 30;
constexpr int8_t kRecovery60 = 22;         // its shot's recovery: 2 shots a second
constexpr int32_t kClip = 8;               // its clip as made (the silenced Falcon 2's)

inline uint32_t g_primary = 0;  // its primary's definition (its damage follows the rules)

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  if (!def) return;
  const uint32_t shot = pl::LoadU32(base, def + kDefPrimary);  // the silenced Falcon's shot
  const uint32_t primary = shot ? alloc(kFuncSize) : 0;
  if (primary) {
    std::memcpy(base + primary, base + shot, kFuncSize);
    pl::StoreF32(base, primary + kFuncDamage, 1.1f);
    base[primary + kFuncUnk27] = uint8_t(int8_t(-1));  // every shot waits its recovery (above)
    base[primary + kFuncRecovery] = uint8_t(kRecovery60);
    pl::StoreU32(base, def + kDefPrimary, primary);
    g_primary = primary;
  }
  const uint32_t sonar = shot ? alloc(kSpecialSize) : 0;
  if (sonar) {
    std::memset(base + sonar, 0, kSpecialSize);
    pl::StoreU32(base, sonar + kFuncType, kFuncTypeSpecial);
    pl::StoreU32(base, sonar + kFuncNoise, pl::LoadU32(base, shot + kFuncNoise));  // the silenced shot's (quiet)
    base[sonar + kFuncName] = uint8_t(kTextSonar >> 8);
    base[sonar + kFuncName + 1] = uint8_t(kTextSonar);
    base[sonar + kFuncAmmoIndex] = 0xFF;  // -1: no ammo of its own
    pl::StoreU32(base, sonar + kFuncFlags, kFuncFlagNoMuzzleFlash);
    pl::StoreU32(base, sonar + kSpecialNumber, kSpecialSonar);
    pl::StoreU32(base, sonar + kSpecialRecovery, kSpecialRecovery60);
    pl::StoreU32(base, def + kDefSecondary, sonar);
  }
  pl::StoreU32(base, def + kDefFlags, pl::LoadU32(base, def + kDefFlags) & ~kWeaponFlagDualWield);
}

// ---- The rules (the host's, online) ----------------------------------------------------
struct Rules {
  float damage = 1.1f;          // a shot's damage (the Phoenix's; full health is about 8)
  int32_t reveal_ms = 2000;     // how long firing shows you (the game's own: 2 s)
  int32_t xray_range = 2000;    // X-ray range, units (the arena's own is often 400)
  float sonar_seconds = 4.0f;   // how long a Sonar Pulse marks the others
  int32_t sonar_cost = 0;       // the rounds it takes (0 = the whole clip)
  float sonar_cooldown = 8.0f;  // seconds from one pulse to the next
  bool stillness = true;        // a holder standing still is invisible
  bool mutual = true;           // holders see each other
  int32_t power = 100;          // its shots' damage, % of `damage` (pd_weapon_tuning.h)
  int32_t fire_rate = 100;      // how soon it fires again, % (100: 2 shots a second)
  int32_t clip = kClip;         // its clip
};
inline Rules g_rules;

inline bool operator!=(const Rules& a, const Rules& b) {
  return a.damage != b.damage || a.reveal_ms != b.reveal_ms || a.xray_range != b.xray_range ||
         a.sonar_seconds != b.sonar_seconds || a.sonar_cost != b.sonar_cost ||
         a.sonar_cooldown != b.sonar_cooldown || a.stillness != b.stillness || a.mutual != b.mutual ||
         a.power != b.power || a.fire_rate != b.fire_rate || a.clip != b.clip;
}

// Blob "CHAM": [version], then u16s (big-endian): damage x100, reveal ms, X-ray range,
// sonar seconds x10, sonar cost, sonar cooldown x10, stillness (0/1), mutual sight (0/1),
// power %, fire rate %, clip.
constexpr uint32_t kBlobKey = 0x4348414D;  // "CHAM"
constexpr uint8_t kBlobVersion = 3;  // 3: power, fire rate and clip
constexpr int kBlobValues = 11;

inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const int32_t values[] = {int32_t(r.damage * 100.0f + 0.5f), r.reveal_ms, r.xray_range,
                            int32_t(r.sonar_seconds * 10.0f + 0.5f), r.sonar_cost,
                            int32_t(r.sonar_cooldown * 10.0f + 0.5f), r.stillness ? 1 : 0, r.mutual ? 1 : 0,
                            r.power, r.fire_rate, r.clip};
  std::vector<uint8_t> blob{kBlobVersion};
  for (const int32_t v : values) {
    const uint32_t u = uint32_t(std::clamp(v, 0, 0xFFFF));
    blob.push_back(uint8_t(u >> 8));
    blob.push_back(uint8_t(u));
  }
  return blob;
}
inline bool DecodeBlob(const std::vector<uint8_t>& blob, Rules* r) {
  if (blob.size() < 1 + kBlobValues * 2 || blob[0] != kBlobVersion) return false;
  auto at = [&](int i) { return int32_t((blob[1 + i * 2] << 8) | blob[2 + i * 2]); };
  r->damage = float(at(0)) / 100.0f;
  r->reveal_ms = at(1);
  r->xray_range = at(2);
  r->sonar_seconds = float(at(3)) / 10.0f;
  r->sonar_cost = at(4);
  r->sonar_cooldown = float(at(5)) / 10.0f;
  r->stillness = at(6) != 0;
  r->mutual = at(7) != 0;
  r->power = at(8);
  r->fire_rate = at(9);
  r->clip = at(10);
  return true;
}

// ---- This PC's own look settings (not the host's) ---------------------------------------
inline uint32_t g_beam_colour = 0x30E0C8;  // the tracer's colour (pd_cham_beam_colour)
inline int32_t g_beam_width = 150;         // % of the Laser beam's width
inline bool g_farsight_colours = false;    // pd_cham_xray_colours = farsight
inline int32_t g_mutual_alpha = 150;       // how visible another holder is (0-255)

// ---- Tracers ----------------------------------------------------------------------
// As Chronos's (pd_slow.h, "Tracers"): beam_create_for_hand fills a shot's beams with
// the weapon number the beam renderer reads; the Chameleon's get the Laser's (29: the
// laser texture and streak), and are noted so beam_render gives them their colour.
constexpr uint32_t kBeamTextureWeapon = 29;
inline std::set<uint32_t> g_beams;  // beam addresses
inline bool g_filling = false;
inline void NoteBeam(uint32_t beam) {
  if (g_filling) {
    g_beams.insert(beam);
  } else {
    g_beams.erase(beam);
  }
}
inline bool IsBeam(uint32_t beam) { return g_beams.count(beam) != 0; }

// ---- Through walls: did the game's own test hit a player? ---------------------------------
// Cleared as this PC's Chameleon attacks (the hand's attack switch, before shot_create),
// set when chr_damage sends a Chameleon hit on a player (main.cpp PdSlowHitSend).
inline bool g_shot_hit_player = false;

// ---- Stillness: how much each player moves, as this PC sees it ----------------------------
// The prop's position each frame (the other PCs' players move by network updates, so their
// own speed fields are not kept up here); smoothed over a few frames.
constexpr float kStillSpeed = 0.6f;  // units per 60th of a second; walking is about 4-6
struct Motion {
  bool known = false;
  float x = 0, z = 0;
  float speed = 0;  // smoothed, units per 60th
};
inline Motion g_motion[8];

inline void TickMotion(const uint8_t* base, float dt60) {
  for (int n = 0; n < 8; ++n) {
    Motion& m = g_motion[n];
    const uint32_t player = pl::Player(base, n);
    const uint32_t prop = player ? pl::PropOf(base, player) : 0;
    if (!prop) {
      m = {};
      continue;
    }
    const pl::Vec pos = pl::LoadVec(base, prop + pl::kPropPos);
    if (m.known && dt60 > 0.0f) {
      const float dx = pos.x - m.x, dz = pos.z - m.z;
      const float step = std::sqrt(dx * dx + dz * dz) / dt60;
      // a jump of many units (a respawn, a teleport) is not movement
      if (step < 100.0f) m.speed = m.speed * 0.8f + step * 0.2f;
    }
    m.known = true;
    m.x = pos.x;
    m.z = pos.z;
  }
}

// chr_get_cloak_alpha's answer for `chr`, given the game's (`alpha`). Only a Chameleon
// holder whose cloak has finished fading in (cloakfadefinished, the shimmer) is changed:
//   - Mutual sight: when this PC's player also holds one, it shows at g_mutual_alpha;
//   - Stillness: standing still it is invisible (0 would be drawn as 1 by the game, which
//     still hides it); moving, its shimmer is twice as strong.
inline int32_t CloakAlpha(const uint8_t* base, uint32_t chr, int32_t alpha) {
  if (!chr || (pl::LoadU32(base, chr + kChrHidden) & kChrHiddenCloaked) == 0) return alpha;
  if ((base[chr + kChrCloakFade] & 1) == 0) return alpha;  // still fading in or out
  const int n = PlayerNumberOfChr(base, chr);
  if (n < 0) return alpha;
  const uint32_t player = pl::Player(base, n);
  if (!Holds(base, player)) return alpha;
  if (g_rules.mutual && n != 0 && Holds(base, pl::Player(base, 0))) return std::max(alpha, g_mutual_alpha);
  if (!g_rules.stillness) return alpha;
  if (g_motion[n].known && g_motion[n].speed < kStillSpeed) return 1;
  return std::min(alpha * 2, 255);
}

// ---- Sonar Pulse ------------------------------------------------------------------------
inline float g_sonar_left60 = 0.0f;      // the pulse's time left, 60ths of a second
inline float g_sonar_cooldown60 = 0.0f;  // until the next pulse may start

// The secondary fired (the hand's attack switch, game thread; `player` = the shooter, who
// is this PC's own player). Starts a pulse if the cooldown is over and the clip holds the
// pulse's rounds, which it takes. Returns whether a pulse started.
inline bool Fire(uint8_t* base, uint32_t player) {
  if (!IsLocalPlayer(base, player) || g_sonar_cooldown60 > 0.0f) return false;
  const int32_t loaded = int32_t(pl::LoadU32(base, player + kPlayerHandLoaded));
  // The cost: the whole clip (sonar_cost 0, at least one round loaded), or that many rounds.
  const int32_t cost = g_rules.sonar_cost > 0 ? g_rules.sonar_cost : std::max(loaded, 1);
  if (loaded < cost) return false;
  pl::StoreU32(base, player + kPlayerHandLoaded, uint32_t(loaded - cost));
  g_sonar_left60 = g_rules.sonar_seconds * 60.0f;
  g_sonar_cooldown60 = g_rules.sonar_cooldown * 60.0f;
  return true;
}

// A marker: where another player is, as seen from this PC's camera, for the UI thread.
// x and y are the direction's tangents over the view's (x right, y up), so the drawing
// only needs the screen's size and the vertical field of view: on screen when |y| < 1
// and |x| < the screen's width/height. `behind`: the player is behind the camera.
struct Marker {
  float x = 0, y = 0;
  float metres = 0;
  bool behind = false;
};
inline std::mutex g_marker_mutex;
inline std::vector<Marker> g_markers;     // under g_marker_mutex
inline std::atomic<float> g_hud_sonar{0.0f};     // seconds of pulse left (0 = none)
inline std::atomic<float> g_hud_cooldown{0.0f};  // seconds until the next pulse (holder only)
inline std::atomic<bool> g_hud_holding{false};   // this PC's player holds a Chameleon
constexpr float kFovY = 60.0f;  // the game's vertical field of view without zoom (degrees)

// Where point `p` (world) is on this PC's screen, from the camera's copy of the view
// (player+7128 pos, +7140 look, +7152 up), as a Marker. False if there is no local player.
// `fov_y`: the view's vertical field of view (the sniper's heat trails pass the zoomed one).
// Shared with the Swap Mine's markers on its mines (pd_swap.h).
inline bool MarkerAt(const uint8_t* base, const pl::Vec& p, Marker* out, float fov_y = kFovY) {
  const uint32_t me = pl::Player(base, 0);
  if (!me) return false;
  const pl::Vec cam = pl::LoadVec(base, me + pl::kCamPos);
  pl::Vec look = pl::LoadVec(base, me + pl::kCamLook);
  pl::Vec up = pl::LoadVec(base, me + pl::kCamUp);
  // right = look x up (PD: y up; this sign is checked by test R3, `face` then a turn)
  pl::Vec right{look.y * up.z - look.z * up.y, look.z * up.x - look.x * up.z, look.x * up.y - look.y * up.x};
  auto norm = [](pl::Vec v) {
    const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return l > 1e-6f ? pl::Vec{v.x / l, v.y / l, v.z / l} : v;
  };
  look = norm(look);
  up = norm(up);
  right = norm(right);
  const float t = std::tan(fov_y * 0.5f * 3.14159265f / 180.0f);
  const pl::Vec d{p.x - cam.x, p.y - cam.y, p.z - cam.z};
  const float z = d.x * look.x + d.y * look.y + d.z * look.z;
  Marker m;
  m.metres = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z) / 100.0f;
  m.behind = z <= 1.0f;
  const float depth = std::max(std::fabs(z), 1.0f);
  m.x = (d.x * right.x + d.y * right.y + d.z * right.z) / depth / t;
  m.y = (d.x * up.x + d.y * up.y + d.z * up.z) / depth / t;
  *out = m;
  return true;
}

// The markers for this frame (game thread): every other player alive, and every simulant
// standing, while a pulse lasts.
inline void BuildMarkers(const uint8_t* base) {
  std::vector<Marker> markers;
  if (pl::Player(base, 0) && g_sonar_left60 > 0.0f) {
    for (int n = 1; n < 8; ++n) {
      const uint32_t player = pl::Player(base, n);
      const uint32_t prop = player ? pl::PropOf(base, player) : 0;
      if (!prop || pl::LoadU32(base, player + kPlayerIsDead) != 0) continue;
      pl::Vec p = pl::LoadVec(base, prop + pl::kPropPos);
      p.y -= 20.0f;  // a little under the eyes: the chest
      Marker m;
      if (MarkerAt(base, p, &m)) markers.push_back(m);
    }
    // The simulants too (their prop is about chest high already).
    for (int n = 0;; ++n) {
      const uint32_t chr = pd::chr::Bot(base, n);
      if (!chr) break;
      const uint32_t prop = pd::chr::PropOfChr(base, chr);
      if (!prop || pd::chr::IsDown(base, chr)) continue;
      Marker m;
      if (MarkerAt(base, pl::LoadVec(base, prop + pl::kPropPos), &m)) markers.push_back(m);
    }
  }
  std::lock_guard<std::mutex> lock(g_marker_mutex);
  g_markers.swap(markers);
}

// ---- Simulants holding the Chameleon ---------------------------------------------------
//
// A simulant holding it is cloaked too (the user's decision, 2026-11-30), through the
// game's own simulant cloak: the aibot's "cloak device on" bit (aibot+0x4C, 0x02, N64
// cloakdeviceenabled), with which the chr tick (chr.c ~2105) cloaks it while it has
// cloak ammo (ammoheld[AMMOTYPE_CLOAK], kept full here). Each PC sets it for its copy
// (the simulants' weapons reach every PC). Firing shows it for a moment
// (chr_uncloak_temporarily, from main.cpp's simulant shot hook). Its shots go through
// walls the way simulants fire the Farsight (pd::custom::BotAs).
constexpr uint8_t kAibotCloakDevice = 0x02;   // aibot+0x4C bit
constexpr uint32_t kAmmoTypeCloak = 0x14;     // AMMOTYPE_CLOAK
inline bool g_bot_cloak[8] = {};              // the bit was set by us (cleared when it lets go)

// Once a frame (game thread): each simulant's cloak follows whether it holds a Chameleon.
inline void TickBotCloaks(uint8_t* base) {
  for (int n = 0; n < 8; ++n) {
    const uint32_t chr = pd::chr::Bot(base, n);
    const uint32_t aibot = pd::chr::AibotOf(base, chr);
    if (!aibot) {
      g_bot_cloak[n] = false;
      continue;
    }
    const bool holds = pl::LoadU32(base, aibot + pd::chr::kAibotWeapon) == kWeapon && !pd::chr::IsDown(base, chr);
    if (holds) {
      base[aibot + pd::chr::kAibotFlags] |= kAibotCloakDevice;
      const uint32_t ammoheld = pl::LoadU32(base, aibot + pd::chr::kAibotAmmoHeld);
      if (ammoheld) pl::StoreU32(base, ammoheld + kAmmoTypeCloak * 4, 3600);
      g_bot_cloak[n] = true;
    } else if (g_bot_cloak[n]) {
      base[aibot + pd::chr::kAibotFlags] &= uint8_t(~kAibotCloakDevice);
      g_bot_cloak[n] = false;
    }
  }
}

// Whether simulant chr `chr` holds a Chameleon.
inline bool BotHolds(const uint8_t* base, uint32_t chr) {
  const uint32_t aibot = pd::chr::AibotOf(base, chr);
  return aibot && pl::LoadU32(base, aibot + pd::chr::kAibotWeapon) == kWeapon;
}

}  // namespace pd::cham
