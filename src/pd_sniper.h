// Perfect Dark XBLA PC Recomp - the custom sniper rifle (working name "Longshot").
//
// A sniper that has to be aimed and hits hard:
//   - The shot: slow (one every 1.25 s), loud (the DY357 Magnum's sound, pitched down) and
//     strong: a head shot kills (through a shield, too), a body shot (torso, pelvis) takes
//     ~70% of the health, an arm or leg ~45%.
//   - Hip fire: allowed, but the shot flies off in a wide cone (wider than the Shotgun's);
//     scoped (aiming) it goes where the crosshair is.
//   - Zoom: in steps, 10x / 30x / 50x, instead of the sniper's slow continuous zoom.
//   - Secondary, "Thermal Imager": the same shot, with the IR scanner's view, and the
//     other players' and simulants' heat trails (glowing footprints, Heat trails below).
//
// A custom weapon (pd_custom_weapons.h) made from the vanilla Sniper Rifle (weapon 21: its
// model, scope, zoom and ammo). The game glue (settings, hooks, the per-frame work) is in
// main.cpp and perfect_dark_hooks.cpp; the hook sites in perfect_dark_config.toml,
// "Sniper". Research notes: docs/research/custom-weapons.md, "Sniper".
//
// How each part works, with the game code it uses (N64 decomp names, XBLA addresses):
//
// Damage. chr_damage (sub_82128200) multiplies a hit by its hit part: the head (part 8) x4,
// the torso (15) x2 (200 and 201 are the torso at x0.5 and x0.25 first), anything else x1;
// a player then loses damage x 0.125 of a full health of 1.0 (probe P1: 1.2 at the head
// took 0.6). So for each part the shot's damage is set at chr_damage's entry (Damage
// below) to the share of the health the rules give that part. A head shot sets a damage
// far over a full health, and clears chr_damage's "damage the shield first" argument (r9)
// so a shield does not save the victim. chr_damage runs on the shooter's PC only (the
// victim's PC replays the hit), so all of this is decided there.
//
// Hip spread. A shot's direction is the crosshair's plus a random offset scaled by the
// shot's spread (funcdef +0x20; the sniper's is 0). Online the shot is built by
// sub_8217C1E0, whose final spread is f30 at 0x8217C358 (r28 = the player); offline by
// bgun_calculate_player_shot_spread (sub_8217BF88), f31 at 0x8217C064 (r30 = the player).
// For a sniper held by a player who is not aiming (player+296 insightaimmode == 0) both
// get the rules' hip spread instead. Online the offset is 0.01 x spread x a random value
// from -0.5 to 0.5 per axis: the Shotgun's 30 is up to about 8 degrees each way.
//
// Sound. The shot's sound is the funcdef's (+0x3A): the Magnum's 0x8066 instead of the
// sniper's quiet 0x8058, and the Magnum's noise settings (+0x08: how far guards and
// simulants hear it). Right after the sound starts (sub_82179620 at 0x821799AC, r3 = the
// sound's handle, r31 = the gset) the game pitches the Mauler's charged shot with
// sub_8224E368(handle, 16, pitch); the sniper's shot gets the rules' pitch the same way.
// Every PC plays every player's shot through that path (probe P1), so all hear it pitched.
//
// Zoom. While aiming, the input step (bmove_process_input sub_820F2988) sets the movedata's
// zoom-out and zoom-in speeds (240(r1) / 244(r1), above 0 while held) and calls
// gset_zoom_out / gset_zoom_in (0x820F4248 / 0x820F425C), which change the sniper's
// zoom fov (player+5916, gunzoomfovs[0]) a little each frame. For the sniper the hook before
// them (0x820F4238) jumps past both (to 0x820F4260) and steps the zoom level once per press
// instead (Zoom below); the level's fov is written into gunzoomfovs[0] every frame, which the
// game reads for the view (player_tween_fov_y, about 2 degrees a frame), the scope's sight
// and the HUD's "10.00X". Zoom = 60 / fov: 10x = fov 6, 30x = 2, 50x = 1.2 (below the
// game's own 2.0 limit; test P1 drew it fine). A new life starts at the first level.
// The zoom input is the LEFT STICK pushed up or down while aiming (the move keys): the
// pad reader sub_8225D9F8 turns stick Y > 10000 into pad bit 0x00800000 (zoom in) and
// Y < -10000 into 0x00400000 (zoom out), and the input step reads them at 0x820F3B58.
//
// Header-only, C++17.
#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include "pd_chameleon.h"       // MarkerAt: a world point on the screen
#include "pd_crossbow.h"        // the Detonator Crossbow's bolts (heat sources)
#include "pd_chr.h"             // simulants (their held weapon)
#include "pd_custom_weapons.h"  // its function bit (FuncBitWeapon)
#include "pd_player.h"

namespace pd::sniper {

namespace pl = pd::player;

constexpr uint8_t kWeapon = 0x42;   // the custom weapon's number (pd_custom_weapons.h)
constexpr uint8_t kSniper = 21;     // its base: the vanilla Sniper Rifle
constexpr uint8_t kMagnum = 8;      // whose sound and noise its shot uses
constexpr uint16_t kTextThermal = 0x4C8A;  // its secondary's name: L_GUN_138 "Thermal Imager" (solo only)
inline const char* const kThermalName = "Thermal Imager";

// ---- Player fields (XBLA) ----------------------------------------------------------------
constexpr uint32_t kPlayerAimMode = 296;    // u32 insightaimmode: 1 while aiming (scoped)
constexpr uint32_t kPlayerHealth = 228;     // f32 bondhealth: 1.0 = full
constexpr uint32_t kPlayerIsDead = 224;
constexpr uint32_t kPlayerZoomFov = 5916;   // f32 gunzoomfovs[0]: the sniper's zoom fov

inline bool Holds(const uint8_t* base, uint32_t player) { return player && base[player + pl::kWeapon] == kWeapon; }
inline bool Aiming(const uint8_t* base, uint32_t player) { return pl::LoadU32(base, player + kPlayerAimMode) != 0; }

// ---- Its two functions --------------------------------------------------------------------
//
// Its weapon definition is a copy of the sniper's (pd::custom::Install). The sniper's shot
// (invfunc_sniperrifle_singleshot: recoil unk24/unk25 6/10 frames, recovery 16, damage 1.2,
// spread 0) becomes its primary with:
//   - unk27 = -1 (every shot waits the recoil + the recovery: pd_chameleon.h explains) and
//     a recovery of 59 frames: one shot every 75 frames, 1.25 s (fire rate 100%);
//   - the Magnum's sound (+0x3A) and noise settings (+0x08), and a muzzle flash (the
//     NOMUZZLEFLASH flag, 0x2000 in +0x10, cleared);
//   - a penetration (+0x3C) of 2: shot_calculate_hits stops a shot at the n-th thing that
//     slows bullets (a player), so with 2 it goes on through the first player and can hit
//     a second one behind (collateral).
// Its secondary is a copy of that shot named "Thermal Imager": the trigger fires the same
// shot in both functions; the function itself switches the view (later step). It replaces
// the sniper's Crouch (a special function, which only works for weapon 21 anyway).
// Struct funcdef_shoot: +0x04 u16 name, +0x08 noise settings, +0x10 flags, +0x18 s8
// recoverytime60, +0x1C f32 damage, +0x20 f32 spread, +0x24..+0x27 s8 unk24..unk27,
// +0x3A u16 shoot sound, +0x3C u8 penetration.
constexpr uint32_t kDefPrimary = 0x14;
constexpr uint32_t kDefSecondary = 0x18;
constexpr uint32_t kFuncSize = 0x40;
constexpr uint32_t kFuncName = 0x04;
constexpr uint32_t kFuncNoise = 0x08;
constexpr uint32_t kFuncFlags = 0x10;
constexpr uint32_t kFuncRecovery = 0x18;
constexpr uint32_t kFuncUnk27 = 0x27;
constexpr uint32_t kFuncSound = 0x3A;
constexpr uint32_t kFuncPenetration = 0x3C;
constexpr uint8_t kPenetration = 2;
constexpr uint32_t kFuncFlagNoMuzzleFlash = 0x2000;
constexpr int8_t kRecovery60 = 59;
constexpr int32_t kClip = 5;  // its clip as made (the sniper's is 8)

inline uint32_t g_primary = 0;    // its two functions' definitions
inline uint32_t g_secondary = 0;

template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, Alloc alloc) {
  const uint32_t def = pl::LoadU32(base, weapons_table + kWeapon * 4);
  const uint32_t magnum = pl::LoadU32(base, weapons_table + kMagnum * 4);
  if (!def || !magnum) return;
  const uint32_t shot = pl::LoadU32(base, def + kDefPrimary);         // the sniper's shot
  const uint32_t magnum_shot = pl::LoadU32(base, magnum + kDefPrimary);
  if (!shot || !magnum_shot) return;
  const uint32_t primary = alloc(kFuncSize);
  const uint32_t secondary = alloc(kFuncSize);
  if (!primary || !secondary) return;
  std::memcpy(base + primary, base + shot, kFuncSize);
  base[primary + kFuncUnk27] = uint8_t(int8_t(-1));  // every shot waits its recovery
  base[primary + kFuncRecovery] = uint8_t(kRecovery60);
  std::memcpy(base + primary + kFuncSound, base + magnum_shot + kFuncSound, 2);  // the Magnum's bang
  pl::StoreU32(base, primary + kFuncNoise, pl::LoadU32(base, magnum_shot + kFuncNoise));
  pl::StoreU32(base, primary + kFuncFlags, pl::LoadU32(base, primary + kFuncFlags) & ~kFuncFlagNoMuzzleFlash);
  base[primary + kFuncPenetration] = kPenetration;  // on through one player
  // The secondary: the same shot under the Thermal Imager's name.
  std::memcpy(base + secondary, base + primary, kFuncSize);
  base[secondary + kFuncName] = uint8_t(kTextThermal >> 8);
  base[secondary + kFuncName + 1] = uint8_t(kTextThermal);
  pl::StoreU32(base, def + kDefPrimary, primary);
  pl::StoreU32(base, def + kDefSecondary, secondary);
  g_primary = primary;
  g_secondary = secondary;
}

// ---- The rules (the host's, online: a later step) ---------------------------------------
struct Rules {
  bool head_kill = true;       // a head shot kills, through a shield too
  int32_t body_pct = 70;       // a torso hit's share of a full health, %
  int32_t limb_pct = 45;       // an arm or leg hit's share, %
  int32_t hip_spread = 45;     // the spread when not aiming (the Shotgun's is 30)
  float pitch = 0.85f;         // the shot sound's pitch (1 = the Magnum's own)
  int32_t zoom[3] = {10, 30, 50};  // the zoom levels (x magnification)
  int32_t power = 100;         // its shots' damage, % (pd_weapon_tuning.h)
  int32_t fire_rate = 100;     // how soon it fires again, % (100: one shot every 1.25 s)
  int32_t clip = kClip;        // its clip
  float knockback = 3.0f;      // a hit's push, x the game's own (Hit punch)
  int32_t flash_ms = 350;      // the victim's red flash, ms
  int32_t blur = 1500;         // the victim's blur (chr+728; the game draws up to 5000)
  float flinch = 4.0f;         // the victim's view kick, degrees up (and up to half that sideways)
  int32_t camo_pct = 30;       // Camo: how hidden a scoped holder is, % (30: 70% visible)
  float camo_damage = 2.0f;    // Camo: the damage a cloaked holder takes, x
  int32_t trail_seconds = 6;   // Thermal: how long a footprint glows, s (0 = no heat trails)
  bool trail_los = true;       // Thermal: footprints behind walls are hidden (false = seen through)
  bool heat_sources = true;    // Thermal: placed mines, Laptop sentries and Detonator bolts glow
};
inline Rules g_rules;

// The host blob (as the other custom weapons'): online every PC uses the host's rules, sent
// as [version] then u16s (big-endian) in this order; fractions are x100 (pitch, camo
// damage) or x10 (knockback, flinch). Version 2 added the heat trails (and the heat sources,
// in the last value).
constexpr uint32_t kBlobKey = 0x534E4950;  // "SNIP"
constexpr uint8_t kBlobVersion = 2;
constexpr int kBlobValues = 20;

inline void RulesValues(const Rules& r, int32_t* v) {
  const int32_t values[kBlobValues] = {r.head_kill ? 1 : 0,
                                       r.body_pct,
                                       r.limb_pct,
                                       r.hip_spread,
                                       int32_t(r.pitch * 100.0f + 0.5f),
                                       r.zoom[0],
                                       r.zoom[1],
                                       r.zoom[2],
                                       r.power,
                                       r.fire_rate,
                                       r.clip,
                                       int32_t(r.knockback * 10.0f + 0.5f),
                                       r.flash_ms,
                                       r.blur,
                                       int32_t(r.flinch * 10.0f + 0.5f),
                                       r.camo_pct,
                                       int32_t(r.camo_damage * 100.0f + 0.5f),
                                       r.trail_seconds,
                                       r.trail_los ? 1 : 0,
                                       r.heat_sources ? 1 : 0};
  std::memcpy(v, values, sizeof(values));
}
inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  int32_t values[kBlobValues];
  RulesValues(r, values);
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
  r->head_kill = at(0) != 0;
  r->body_pct = at(1);
  r->limb_pct = at(2);
  r->hip_spread = at(3);
  r->pitch = float(at(4)) / 100.0f;
  r->zoom[0] = at(5);
  r->zoom[1] = at(6);
  r->zoom[2] = at(7);
  r->power = at(8);
  r->fire_rate = at(9);
  r->clip = at(10);
  r->knockback = float(at(11)) / 10.0f;
  r->flash_ms = at(12);
  r->blur = at(13);
  r->flinch = float(at(14)) / 10.0f;
  r->camo_pct = at(15);
  r->camo_damage = float(at(16)) / 100.0f;
  r->trail_seconds = at(17);
  r->trail_los = at(18) != 0;
  r->heat_sources = at(19) != 0;
  return true;
}
inline bool SameRules(const Rules& a, const Rules& b) { return EncodeBlob(a) == EncodeBlob(b); }

// The rules as one line, for the logs.
inline std::string Describe(const Rules& r) {
  char text[480];
  std::snprintf(text, sizeof(text),
                "head kill %d, body %d%%, limb %d%%, hip spread %d, pitch %.2f, zoom %d/%d/%dx, power %d%%, fire rate "
                "%d%%, clip %d, knockback x%.1f, flash %d ms, blur %d, flinch %.1f, camo %d%% (damage x%.2f), "
                "trails %d s (walls hide them %d), heat sources %d",
                r.head_kill ? 1 : 0, r.body_pct, r.limb_pct, r.hip_spread, r.pitch, r.zoom[0], r.zoom[1], r.zoom[2],
                r.power, r.fire_rate, r.clip, r.knockback, r.flash_ms, r.blur, r.flinch, r.camo_pct, r.camo_damage,
                r.trail_seconds, r.trail_los ? 1 : 0, r.heat_sources ? 1 : 0);
  return text;
}

// ---- Damage -------------------------------------------------------------------------------
// Hit parts (N64 HITPART_*) and chr_damage's multiplier for each.
constexpr uint32_t kHitPelvis = 7;
constexpr uint32_t kHitHead = 8;
constexpr uint32_t kHitTorso = 15;
constexpr uint32_t kHitGeneral = 200;      // torso x0.5
constexpr uint32_t kHitGeneralHalf = 201;  // torso x0.25
constexpr uint32_t kHitGun = 100;          // the gun in the hand: no damage
constexpr uint32_t kHitHat = 110;          // no damage
constexpr double kHealthPerDamage = 0.125;  // a player loses damage x 0.125 of a full health (1.0)
constexpr double kKillDamage = 100.0;       // far beyond a full health at any multiplier

inline double PartMultiplier(uint32_t hitpart) {
  switch (hitpart) {
    case kHitHead: return 4.0;
    case kHitTorso: return 2.0;
    case kHitGeneral: return 1.0;      // 0.5 x torso
    case kHitGeneralHalf: return 0.5;  // 0.25 x torso
    case kHitGun:
    case kHitHat: return 0.0;
    default: return 1.0;  // arms and legs
  }
}

// The damage a sniper shot should give chr_damage for hit part `hitpart`, before the
// power setting. `*damage_shield` is chr_damage's "the shield takes it first" argument:
// cleared for a killing head shot. Returns `damage` unchanged for the parts that take none.
inline double Damage(const Rules& r, uint32_t hitpart, double damage, uint32_t* damage_shield) {
  const double mult = PartMultiplier(hitpart);
  if (mult <= 0.0) return damage;
  if (hitpart == kHitHead && r.head_kill) {
    *damage_shield = 0;
    return kKillDamage;
  }
  // The body: the head (when it does not kill), the torso and the pelvis; the rest (1-6
  // the legs, 9-14 the arms) are limbs.
  const bool body = hitpart == kHitHead || hitpart == kHitTorso || hitpart == kHitPelvis ||
                    hitpart == kHitGeneral || hitpart == kHitGeneralHalf;
  const double share = double(std::clamp(body ? r.body_pct : r.limb_pct, 0, 1000)) / 100.0;
  return share / (mult * kHealthPerDamage);
}

// ---- The victim's PC: a marked hit ------------------------------------------------------
//
// The shooter's PC decides the damage, but the victim's PC applies it: chr_damage sends the
// hit (sub_822ABD68 at 0x8212A598) and the victim's PC replays it in the player-hit
// function sub_821274A0. The message carries two 8-bit numbers: the damage for the shield
// (f1, (byte + 1) / 32, at most 8) and the health it takes (f2, (byte + 1) / 256, at most
// 1.0: a full health). At its shield check (0x821276EC) the replay spends the WHOLE hit on
// the victim's own shield if it has any (test snipe-r1: a head shot "through the shield"
// only took the client's shield); the shooter's "damage the shield first" (r9) only changes
// the damage it sends. So the victim's PC must know the hit is a sniper's:
//   - the shooter's PC sends every sniper hit marked: disarm flag 1 with blur code 0 (main.cpp
//     PdSnipeHitSend). That pair is also the Unarmed punch's disarm, but a punch never comes
//     from a player holding the sniper: the victim's PC tells them apart by the attacker's
//     weapon (HeldRecently: holding it now, or in the last 3 s, as the hit may arrive just
//     after a weapon switch). The Swap Mine's mark is the same pair; its attacker holds the
//     Swap Mine instead.
//   - at the replay's entry the mark is noted (g_marked) and the disarm cleared, before the
//     game disarms anyone;
//   - at the shield check a marked hit that takes a full health (only a killing head shot,
//     unless the body share is set to 100% or more) jumps past the shield (to 0x82127730),
//     so the victim loses the health and dies.
struct Marked {
  bool on = false;
  int attacker = -1;  // this PC's number of the shooter (players 0-7, simulants 8 and up)
};
inline Marked g_marked;

// When each player was last seen holding the sniper (level frame + 1; 0 = never this match).
inline uint32_t g_held_frame[8] = {};
constexpr uint32_t kHeldGraceFrames = 180;  // 3 s

// Simulants (multiplayer numbers 8 and up) fire it too (as the sniper rifle: pd_custom_weapons.h
// BotAs), and their hits are marked the same way: one holds it when its aibot's weapon is it.
inline bool BotHolds(const uint8_t* base, int n) {
  if (n < 8 || n > 15) return false;
  const uint32_t aibot = pd::chr::AibotOf(base, pd::chr::ChrOfMpNumber(base, n));
  return aibot && pl::LoadU32(base, aibot + pd::chr::kAibotWeapon) == kWeapon;
}
inline uint32_t g_bot_held_frame[8] = {};

inline bool HeldRecently(const uint8_t* base, int n, uint32_t frame) {
  if (n >= 8 && n <= 15) {
    if (BotHolds(base, n)) return true;
    const uint32_t seen = g_bot_held_frame[n - 8];
    return seen != 0 && frame + 1 - seen <= kHeldGraceFrames;
  }
  if (n < 0 || n > 7) return false;
  if (Holds(base, pl::Player(base, n))) return true;
  return g_held_frame[n] != 0 && frame + 1 - g_held_frame[n] <= kHeldGraceFrames;
}

// A simulant's frames between shots: the game's botact_get_shoot_interval60 (sub_820CD540)
// gives only the shot's recoil (unk24 + unk25: 16 frames for the rifle), so the sniper's
// recovery (its primary's, which the fire rate setting tunes) is added, as a player waits it.
inline int32_t BotShotInterval(const uint8_t* base, int32_t recoil) {
  if (!g_primary) return recoil;
  return recoil + int8_t(base[g_primary + kFuncRecovery]);
}

// Once a frame: who holds it now.
inline void NoteHolders(const uint8_t* base, uint32_t frame) {
  for (int n = 0; n < 8; ++n) {
    if (Holds(base, pl::Player(base, n))) g_held_frame[n] = frame + 1;
    if (BotHolds(base, 8 + n)) g_bot_held_frame[n] = frame + 1;
  }
}

constexpr double kFullHealthAmount = 0.999;  // a hit's health amount this big takes a full health

// At the replay's shield check: true = skip the shield (a marked hit that kills).
inline bool PierceShield(double health_amount) {
  return g_marked.on && g_rules.head_kill && health_amount >= kFullHealthAmount;
}

// ---- Zoom ---------------------------------------------------------------------------------
constexpr int kZoomLevels = 3;
struct Zoom {
  int level = 0;          // 0..kZoomLevels-1
  bool in_held = false;   // the zoom buttons last frame (for one step per press)
  bool out_held = false;
};
inline Zoom g_zoom;  // the local player's

// The view's fov for zoom level `level`.
inline float ZoomFov(const Rules& r, int level) {
  const int x = std::clamp(r.zoom[std::clamp(level, 0, kZoomLevels - 1)], 1, 200);
  return 60.0f / float(x);
}

// One input step's zoom buttons (true while held): one level per press. Returns true if the
// level changed.
inline bool StepZoom(bool zoom_in, bool zoom_out) {
  const int before = g_zoom.level;
  if (zoom_in && !g_zoom.in_held) g_zoom.level = std::min(g_zoom.level + 1, kZoomLevels - 1);
  if (zoom_out && !g_zoom.out_held) g_zoom.level = std::max(g_zoom.level - 1, 0);
  g_zoom.in_held = zoom_in;
  g_zoom.out_held = zoom_out;
  return g_zoom.level != before;
}

// ---- Hit punch (the victim's PC) -----------------------------------------------------------
// A marked hit (above) is replayed on the victim's PC by sub_821274A0. At its shield check
// (0x821276EC, the PierceShield hook) the hit's push is already worked out: a vector at
// 88(r1) / 92(r1) / 96(r1) (x, y, z), which the game then adds to the player's push
// (player+388 x, player+396 z) times a constant (f32 at 0x82002214) at 0x821277D4. For
// the sniper the punch adds (knockback - 1) more of that, so the push is `knockback` times
// the game's. It also adds blur (chr+728, as the Tranquilizer does, decaying by itself), a
// kick of the view (up, and a little to a random side), and starts a red flash that the
// app draws over the picture (perfect_dark_app.h DrawSniperFlash) for flash_ms.
constexpr uint32_t kPlayerPushX = 388;
constexpr uint32_t kPlayerPushZ = 396;
constexpr uint32_t kPushScale = 0x82002214;  // f32: the game's push per hit
constexpr uint32_t kChrBlur = 728;           // s16: the blur amount
constexpr int16_t kBlurMost = 5000;

// When the flash started (steady clock, ms) and how long it lasts: set on the game thread,
// read by the app's drawing.
inline std::atomic<int64_t> g_flash_start_ms{0};
inline std::atomic<int32_t> g_flash_ms{0};

inline int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// The flash's strength now: 1 at the hit, fading to 0 over flash_ms.
inline float FlashAlpha() {
  const int32_t length = g_flash_ms.load();
  if (length <= 0) return 0.0f;
  const int64_t age = NowMs() - g_flash_start_ms.load();
  if (age < 0 || age >= length) return 0.0f;
  return 1.0f - float(age) / float(length);
}

// The view kick of one punch, degrees (theta to the right, verta up): up by `flinch`, and
// sideways by up to half of it, to a side picked from the frame number.
struct Flinch {
  float theta, verta;
};
inline Flinch FlinchFor(const Rules& r, uint32_t frame) {
  const float side = float(int32_t(frame % 21) - 10) / 10.0f;  // -1..1
  return {side * r.flinch * 0.5f, r.flinch};
}

// The punch on this PC's player (game thread, in the hit's replay): the extra push, the
// blur and the flash. sp = the replay's stack, chr = the player's chr. The view kick is
// returned for the caller to apply (main.cpp, through the app's look path).
inline Flinch Punch(uint8_t* base, const Rules& r, uint32_t player, uint32_t chr, uint32_t sp, uint32_t frame) {
  const float scale = pl::LoadF32(base, kPushScale) * (r.knockback - 1.0f);
  pl::StoreF32(base, player + kPlayerPushX, pl::LoadF32(base, player + kPlayerPushX) + pl::LoadF32(base, sp + 88) * scale);
  pl::StoreF32(base, player + kPlayerPushZ, pl::LoadF32(base, player + kPlayerPushZ) + pl::LoadF32(base, sp + 96) * scale);
  const int32_t blur = std::min<int32_t>(pl::LoadS16(base, chr + kChrBlur) + r.blur, kBlurMost);
  pl::StoreS16(base, chr + kChrBlur, int16_t(blur));
  g_flash_ms.store(r.flash_ms);
  g_flash_start_ms.store(NowMs());
  return FlinchFor(r, frame);
}

// ---- Thermal (the second function) -------------------------------------------------------
// The second function is named "Thermal Imager" and switches on the game's own IR scanner
// (the solo mode's IR goggles): device bit 0x08 in the player's active devices (player+196).
// With it on, the HUD draws its red scanline lens (sub_820FC6E0) and chr_render draws
// players solid red, cloaked ones too. The game clears goggle bits now and then, so the
// bit is put back every frame while the player holds the sniper with its second function
// selected; it is taken off when that stops, on death, and when the match ends, but only if
// we put it there (g_thermal).
// The selected function is one bit per weapon in the player's config (gunfuncs, cfg+199,
// bit = weapon number - 1; player n uses config n): a custom weapon has a spare bit of its
// own, under the weapon number pd_custom_weapons.h FuncBitWeapon gives it.
constexpr uint32_t kConfigGunFuncs = 199;
constexpr uint32_t kPlayerDevices = 196;  // u32: devicesactive
constexpr uint32_t kDeviceIr = 0x08;

// The address and bit of player n's function choice for the sniper.
inline uint32_t FuncByte(int n, uint8_t* bit) {
  const int w = pd::custom::FuncBitWeapon(pd::custom::IndexOf(kWeapon)) - 1;
  *bit = uint8_t(1u << (w & 7));
  return pl::kConfigs + uint32_t(n) * pl::kConfigSize + kConfigGunFuncs + uint32_t(w >> 3);
}
inline bool SecondarySelected(const uint8_t* base, int n) {
  uint8_t bit;
  const uint32_t at = FuncByte(n, &bit);
  return (base[at] & bit) != 0;
}

inline bool g_thermal = false;  // the IR bit is ours

// Orange bodies under Thermal. The IR scanner draws a chr in a tint (255, 0, 0, at half
// strength: chr_render at 0x82113500) and the rooms fully lit, then its lens (sub_8215A388,
// N64 bview_draw_ir_lens) draws the picture again row by row in up to three spans (in a
// 640-wide space), each multiplied by a colour: a flickering red (v, 0, 0) set at
// 0x8215A6CC for most of the row, and a fixed 0xEE0000FF (0x8215A778) for a band right of
// the centre. Only red is left: everything comes out in shades of red. Under the sniper's
// Thermal:
//   - chr_render's tint becomes kHeatRgb at full strength (PdHookSnipeIrColour): a solid
//     silhouette;
//   - both lens colours let green and blue through in kLensRgb's proportions (LensColour),
//     the same in every span so a body looks the same wherever it is on the screen. A
//     multiply can't keep the rooms red and make the bodies orange at once (the rooms carry
//     green too), so the whole picture takes a heat palette instead: dim amber-brown rooms,
//     bright orange bodies, like the heat trails.
constexpr uint32_t kHeatRgb[3] = {255, 170, 60};
constexpr uint32_t kLensRgb[3] = {255, 205, 95};

// The lens colour (RGBA, red in the top byte) with the red's strength kept and green and
// blue added in kLensRgb's proportions.
inline uint32_t LensColour(uint32_t rgba) {
  const uint32_t v = rgba >> 24;
  const uint32_t g = v * kLensRgb[1] / kLensRgb[0], b = v * kLensRgb[2] / kLensRgb[0];
  return (v << 24) | (g << 16) | (b << 8) | (rgba & 0xFF);
}

// Once a frame for this PC's player: Thermal on or off. `want` = alive, holding the sniper,
// function 1. Returns true when it changed.
inline bool SetThermal(uint8_t* base, uint32_t player, bool want) {
  const uint32_t devices = pl::LoadU32(base, player + kPlayerDevices);
  if (want) {
    pl::StoreU32(base, player + kPlayerDevices, devices | kDeviceIr);
    const bool changed = !g_thermal;
    g_thermal = true;
    return changed;
  }
  if (!g_thermal) return false;
  pl::StoreU32(base, player + kPlayerDevices, devices & ~kDeviceIr);
  g_thermal = false;
  return true;
}

// ---- Camo (scoped with the primary function) --------------------------------------------
// While its holder is scoped with the first function, the sniper partly cloaks them; the
// price is double damage taken. The cloak is the game's own RCP120 cloak, as the
// Chameleon's (pd_chameleon.h "Cloak"), through the same three hooks:
//   - the gun tick (0x8217CF08) puts the cloak device (0x80 in player+196) on while the
//     holder wants the camo (WantsCamo);
//   - its RCP120 check (0x8217CF2C) jumps past the cloak's ammo cost and its "not the
//     RCP120: cloak off" while the camo is on; otherwise the game turns the device off
//     itself (unscoping, the second function, another weapon, death);
//   - the chr tick (0x8210904C) sees the sniper as the RCP120, so the device cloaks the
//     player; the cloak (chr+20 bit 0x20000000) reaches the other PCs as the game's does.
// Firing reveals the player for a moment (chr_uncloak_temporarily), as for any cloak.
// How cloaked it looks: chr_get_cloak_alpha's answer (0 invisible .. 255 opaque; a
// finished cloak shimmers between 1 and 20) is raised for a sniper holder (CamoAlpha), to
// (100 - camo_pct)% of opaque plus the shimmer, so the holder stays mostly visible.
// Thermal (IR) shows a cloaked player fully, as the game's IR does: a deliberate counter.
// The double damage is applied on the shooter's PC (chr_damage's entry), which sees the
// victim's cloak bit and held weapon.
constexpr uint32_t kDeviceCloak = 0x80;
constexpr uint32_t kChrHidden = 20;                // u32 hidden flags
constexpr uint32_t kChrHiddenCloaked = 0x20000000;
constexpr uint32_t kChrCloakFade = 737;            // u8: bit 0 = cloakfadefinished
constexpr uint32_t kRcp120 = 13;

inline bool g_camo = false;        // the camo of the player the gun tick is on (set and read in one tick)
inline bool g_local_camo = false;  // this PC's player's camo (for the log)

// Player n on this PC wants the camo: the camo is on in the rules, and the player is alive,
// holding the sniper, scoped, with the first function.
inline bool WantsCamo(const uint8_t* base, uint32_t player, int n) {
  return g_rules.camo_pct > 0 && player && n >= 0 && Holds(base, player) && Aiming(base, player) &&
         pl::LoadU32(base, player + kPlayerIsDead) == 0 && !SecondarySelected(base, n);
}

// The number on this PC of the player whose chr is `chr`, or -1.
inline int NumberOfChr(const uint8_t* base, uint32_t chr) {
  if (!chr) return -1;
  const uint32_t prop = pl::LoadU32(base, chr + 28);  // chr->prop
  for (int n = 0; prop && n < 8; ++n) {
    const uint32_t player = pl::Player(base, n);
    if (player && pl::PropOf(base, player) == prop) return n;
  }
  return -1;
}

inline bool Cloaked(const uint8_t* base, uint32_t chr) {
  return chr && (pl::LoadU32(base, chr + kChrHidden) & kChrHiddenCloaked) != 0;
}

// chr_get_cloak_alpha's answer for `chr`, given the game's (`alpha`): a cloaked sniper
// holder is shown at (100 - camo_pct)% at least; once its cloak has faded in, the game's
// shimmer (1-20) is added on top so the outline still flickers.
inline int32_t CamoAlpha(const uint8_t* base, const Rules& r, uint32_t chr, int32_t alpha) {
  if (!Cloaked(base, chr)) return alpha;
  const int n = NumberOfChr(base, chr);
  if (n < 0 || !Holds(base, pl::Player(base, n))) return alpha;
  const int32_t floor = 255 * (100 - std::clamp(r.camo_pct, 0, 100)) / 100;
  if (base[chr + kChrCloakFade] & 1) return std::min(floor + alpha, 255);
  return std::max(alpha, floor);
}

// The damage a hit on `chr` does (chr_damage's entry, the shooter's PC): x camo_damage
// when the victim is a cloaked sniper holder.
inline double CamoDamage(const uint8_t* base, const Rules& r, uint32_t chr, double damage) {
  if (!Cloaked(base, chr)) return damage;
  const int n = NumberOfChr(base, chr);
  if (n < 0 || !Holds(base, pl::Player(base, n))) return damage;
  return damage * r.camo_damage;
}

// ---- Glass --------------------------------------------------------------------------------
// A shot already goes on through breakable glass (shot_calculate_hits doesn't stop at it),
// and obj_damage gives every pane on the way the shot's damage. A pane breaks once its
// damage reaches its most (obj_damage's glass check, 0x82220CF0): for the sniper the hook
// there raises the damage to the most, so one shot breaks every pane it crosses.
// `weapon` is the weapon obj_damage was given; a sniper shot may come as the base rifle
// (21), which only counts when the player who fired holds the sniper.
inline bool BreaksGlass(uint32_t weapon, bool shooter_holds) {
  return weapon == kWeapon || (weapon == kSniper && shooter_holds);
}

// ---- Hip spread ---------------------------------------------------------------------------
// The spread for a shot of `player` whose spread so far is `spread`.
inline double ShotSpread(const uint8_t* base, uint32_t player, double spread) {
  if (!Holds(base, player) || Aiming(base, player)) return spread;
  return double(std::clamp(g_rules.hip_spread, 0, 500));
}

// ---- Heat trails (Thermal) ----------------------------------------------------------------
// While Thermal is on, the other players and the simulants leave glowing footprints that fade
// over the rules' trail_seconds. How:
//   - Recording (RecordTrails, every PC, all the time, so turning Thermal on shows the last
//     seconds too): every kTrailStepFrames level frames, each chr that walked at least
//     kTrailMinStep since its last footprint gets a new one at its feet (chr+0xB8 ground,
//     its prop's x/z), alternately a little left and right of the walk's line, like steps.
//     Positions are already synced between the PCs, so no messages are needed. A jump longer
//     than kTrailJump (a respawn, a teleport) starts the trail over.
//   - Line of sight (main.cpp PdSnipeTrailTick): with trail_los, a footprint is drawn only if
//     no wall or door is between the camera and it, tested with the game's own line test
//     (cd_test_los, as the Swap Mine's checks). It is too slow for every dot every frame, so
//     each on-screen footprint is tested every kTrailLosFrames frames and keeps its answer.
//     Without it, Thermal would show players through walls.
//   - Drawing (BuildTrailDots on the game thread, perfect_dark_app.h DrawSniperTrails on the
//     UI thread): each footprint becomes a dot on the picture, through cham::MarkerAt with
//     the view's real vertical fov (zoominfovy, player+6256: 60 unscoped, 6 / 2 / 1.2 at the
//     zoom levels), sized by its distance and brighter the newer it is.
constexpr uint32_t kTrailStepFrames = 10;     // a footprint every 10 level frames (6 a second)
constexpr uint32_t kTrailLosFrames = 6;       // the line tests are redone every 6 frames
constexpr float kTrailMinStep = 15.0f;        // moved less (standing still): no new footprint
constexpr float kTrailJump = 500.0f;          // moved more in one step: a respawn or teleport
constexpr float kTrailSide = 9.0f;            // left / right footprints: this far from the line
constexpr float kTrailDotRadius = 7.0f;       // a footprint's size in the world (100 = 1 m)
constexpr float kTrailLift = 3.0f;            // drawn this far over the floor
constexpr size_t kTrailMax = 400;             // footprints kept per chr at most
constexpr uint32_t kPlayerFovY = 6256;        // f32 zoominfovy: the view's vertical fov now

struct Footprint {
  pl::Vec pos;
  uint32_t frame = 0;    // the level frame it was made in
  bool visible = true;   // the last line test's answer: nothing between the camera and it
};
struct Trail {
  uint32_t chr = 0;      // whose trail this is (0: no chr in this slot)
  bool has_last = false;
  pl::Vec last{};        // where the chr's feet were at its last footprint
  bool left = false;     // the side of the next footprint
  std::deque<Footprint> prints;  // oldest first
};
inline Trail g_trails[pd::chr::kMaxMpChrs];  // by the chr's slot in g_MpAllChrPtrs
inline uint32_t g_trail_last_step = 0;

// A footprint as the UI thread draws it.
struct TrailDot {
  float x = 0, y = 0;    // as cham::Marker: the direction's tangents over the view's
  float radius = 0;      // the dot's radius, in the same units
  float heat = 0;        // 1 = just made .. 0 = about to go
  bool source = false;   // a heat source (a mine, a sentry, a bolt), not a footprint
};
inline std::mutex g_trail_mutex;
inline std::vector<TrailDot> g_trail_dots;  // under g_trail_mutex

inline uint32_t TrailFrames(const Rules& r) { return uint32_t(std::clamp(r.trail_seconds, 0, 60)) * 60u; }

// Once a level frame (the game thread): new footprints, and the ones too old dropped.
// `me_prop`: this PC's player's prop, which leaves no trail for itself.
inline void RecordTrails(const uint8_t* base, const Rules& r, uint32_t frame, uint32_t me_prop) {
  const uint32_t keep = TrailFrames(r);
  const bool step = frame < g_trail_last_step || frame - g_trail_last_step >= kTrailStepFrames;
  if (step) g_trail_last_step = frame;
  const int count = pd::chr::ChrCount(base);
  for (int i = 0; i < pd::chr::kMaxMpChrs; ++i) {
    Trail& t = g_trails[i];
    const uint32_t chr = i < count ? pl::LoadU32(base, pd::chr::kMpAllChrPtrs + uint32_t(i) * 4) : 0;
    if (chr != t.chr) {  // another chr in this slot (a new match): a new trail
      t = Trail{};
      t.chr = chr;
    }
    // Drop the old footprints (a frame count that went back means a new level: all of them).
    while (!t.prints.empty() &&
           (frame < t.prints.front().frame || frame - t.prints.front().frame >= keep || t.prints.size() > kTrailMax)) {
      t.prints.pop_front();
    }
    if (!chr || keep == 0 || !step) continue;
    const uint32_t prop = pd::chr::PropOfChr(base, chr);
    if (!prop || prop == me_prop || pd::chr::IsDown(base, chr)) continue;  // a dead chr's prints just fade
    pl::Vec feet, head;
    pd::chr::BotBody(base, chr, &feet, &head);
    if (!t.has_last) {
      t.has_last = true;
      t.last = feet;
      continue;
    }
    const float dx = feet.x - t.last.x, dz = feet.z - t.last.z;
    const float moved = std::sqrt(dx * dx + dz * dz);
    if (moved > kTrailJump) {  // a respawn or a teleport: the old trail no longer leads here
      t.prints.clear();
      t.last = feet;
      continue;
    }
    if (moved < kTrailMinStep) continue;  // keep `last`, so a slow walk still adds up
    // Sideways from the walk's line: (-dz, dx) is the line turned 90 degrees.
    const float side = (t.left ? kTrailSide : -kTrailSide) / moved;
    t.prints.push_back({{feet.x - dz * side, feet.y + kTrailLift, feet.z + dx * side}, frame, true});
    t.left = !t.left;
    t.last = feet;
  }
}

// Every footprint, for the line tests (main.cpp): f(Footprint&).
template <typename F>
inline void ForEachFootprint(F&& f) {
  for (Trail& t : g_trails) {
    for (Footprint& p : t.prints) f(p);
  }
}

// The view's vertical fov now (player+6256), with the unzoomed 60 for a value out of range.
inline float ViewFovY(const uint8_t* base, uint32_t me) {
  const float fov = pl::LoadF32(base, me + kPlayerFovY);
  return (fov > 0.1f && fov < 170.0f) ? fov : cham::kFovY;
}

// Where footprint `p` is on the screen, as a dot; false if it is behind the camera or well
// off the picture (|y| > 1.2: over the top or under the bottom; x up to 3, wider than any
// screen's width/height).
inline bool FootprintOnScreen(const uint8_t* base, const pl::Vec& p, float fov_y, TrailDot* out,
                              float world_radius = kTrailDotRadius) {
  cham::Marker m;
  if (!cham::MarkerAt(base, p, &m, fov_y) || m.behind) return false;
  if (std::fabs(m.y) > 1.2f || std::fabs(m.x) > 3.0f) return false;
  const float t = std::tan(fov_y * 0.5f * 3.14159265f / 180.0f);
  out->x = m.x;
  out->y = m.y;
  out->radius = world_radius / std::max(m.metres * 100.0f, 1.0f) / t;
  return true;
}

// ---- Heat sources (Thermal) ----------------------------------------------------------------
// While Thermal is on, placed mines, deployed Laptop Gun sentries and landed Detonator bolts
// show as bright, pulsing
// points (a hot core in an orange glow), hidden behind walls like the footprints when the
// rules hide those. They are found in the game's two prop lists (next at prop+32): the
// active props (g_Vars+1376) and the paused ones (g_Vars+1400), and in their props' children
// (a mine stuck to a crate or a door hangs from it: the first child at prop+28, the next
// ones through prop+32 again; not a chr's or a player's: the guns in their hands):
//   - a mine: a weapon prop (type 4) whose object (prop+4) holds a Timed (32), Proximity
//     (33), Remote (34) or Swap Mine (0x50), placed: its timer (obj+98, s16) is counting
//     (-1 = a mine dropped as a pickup, or one in a weapon slot);
//   - a sentry: an object prop (type 1) of object type 13 (OBJTYPE_AUTOGUN, obj+3), which
//     is what the Laptop Gun's "deploy as sentry gun" throws;
//   - a Detonator bolt: a weapon prop whose object is a crossbow bolt (weapon 86) that the
//     Detonator Crossbow fired (pd::crossbow::g_detonator_bolts, filled on every PC as each
//     shot is made or replayed), landed: its timer is 0 or more (-1 while it flies). A bolt
//     stuck in a player hangs from the player's prop, so a chr's or a player's children are
//     looked at for bolts only.
// Being deleted (`hidden`, obj+64, bits 28-31 = 4) leaves it out.
constexpr uint32_t kActivePropsHead = pl::kGVars + 1376;
constexpr uint32_t kPausedPropsHead = pl::kGVars + 1400;
constexpr uint32_t kPropNext = 32;
constexpr uint8_t kPropTypeObj = 1;
constexpr uint8_t kPropTypeWeapon = 4;
constexpr uint32_t kObjType = 3;
constexpr uint8_t kObjTypeAutogun = 13;
constexpr uint32_t kObjHidden = 64;
constexpr uint32_t kObjWeaponNum = 92;
constexpr uint32_t kObjTimer240 = 98;
constexpr float kSourceRadius = 12.0f;   // a heat source's size in the world (a footprint: 7)
constexpr float kSourceLift = 6.0f;      // its point is this far over the prop's position

struct HeatSource {
  uint32_t prop = 0;
  pl::Vec pos;
  bool visible = true;  // the last line test's answer
};
inline std::vector<HeatSource> g_sources;

// `bolts_only`: prop is a chr's or a player's child, where only a bolt counts (the other
// children are the guns in their hands).
inline bool IsHeatSource(const uint8_t* base, uint32_t prop, bool bolts_only = false) {
  const uint32_t obj = pl::LoadU32(base, prop + 4);
  if (!obj) return false;
  if ((pl::LoadU32(base, obj + kObjHidden) >> 28) == 4) return false;  // being deleted
  if (base[prop] == kPropTypeWeapon && base[obj + kObjWeaponNum] == pd::crossbow::kWeaponBolt) {
    return pd::crossbow::g_detonator_bolts.count(obj) &&
           pl::LoadS16(base, obj + kObjTimer240) >= 0;  // landed, not flying
  }
  if (bolts_only) return false;
  if (base[prop] == kPropTypeObj) return base[obj + kObjType] == kObjTypeAutogun;  // a sentry
  if (base[prop] != kPropTypeWeapon) return false;
  switch (base[obj + kObjWeaponNum]) {
    case 32: case 33: case 34: case 0x50:
      return pl::LoadS16(base, obj + kObjTimer240) >= 0;  // placed, not a pickup
    default:
      return false;
  }
}

constexpr uint32_t kPropChild = 28;

// The props in the list starting at `prop`, and their children (to `depth` levels), into `found`.
// `bolts_only`: these are a chr's or a player's children (see IsHeatSource).
inline void FindHeatSourcesIn(const uint8_t* base, uint32_t prop, int depth, std::vector<HeatSource>* found,
                              bool bolts_only = false) {
  for (int n = 0; prop && n < 4000; ++n, prop = pl::LoadU32(base, prop + kPropNext)) {
    if (depth > 0) {
      // A chr's (3) or a player's (6) children: the guns in their hands, and bolts stuck in them.
      const bool holder = base[prop] == 3 || base[prop] == 6;
      FindHeatSourcesIn(base, pl::LoadU32(base, prop + kPropChild), depth - 1, found, holder);
    }
    if (!IsHeatSource(base, prop, bolts_only)) continue;
    bool known = false;  // the active list may run on into the paused one
    for (const HeatSource& h : *found) known = known || h.prop == prop;
    if (known) continue;
    HeatSource h;
    h.prop = prop;
    h.pos = pl::LoadVec(base, prop + pl::kPropPos);
    h.pos.y += kSourceLift;
    for (const HeatSource& old : g_sources) {
      if (old.prop == prop) h.visible = old.visible;  // the last line test's answer
    }
    found->push_back(h);
  }
}

// Once a level frame (the game thread): this frame's heat sources.
inline void FindHeatSources(const uint8_t* base, const Rules& r) {
  std::vector<HeatSource> found;
  if (r.heat_sources) {
    FindHeatSourcesIn(base, pl::LoadU32(base, kActivePropsHead), 2, &found);
    FindHeatSourcesIn(base, pl::LoadU32(base, kPausedPropsHead), 2, &found);
  }
  g_sources.swap(found);
}

// Once a level frame (the game thread): the dots the UI thread draws, while `thermal` is
// on (none otherwise). Footprints the last line test found hidden are left out when the
// rules hide them. Returns how many dots there are.
inline size_t BuildTrailDots(const uint8_t* base, const Rules& r, uint32_t frame, uint32_t me, bool thermal) {
  std::vector<TrailDot> dots;
  const uint32_t keep = TrailFrames(r);
  if (thermal && me && keep > 0) {
    const float fov = ViewFovY(base, me);
    ForEachFootprint([&](const Footprint& p) {
      if (r.trail_los && !p.visible) return;
      TrailDot d;
      if (!FootprintOnScreen(base, p.pos, fov, &d)) return;
      d.heat = 1.0f - float(frame - p.frame) / float(keep);
      dots.push_back(d);
    });
  }
  if (thermal && me) {
    const float fov = ViewFovY(base, me);
    for (const HeatSource& h : g_sources) {
      if (r.trail_los && !h.visible) continue;
      TrailDot d;
      if (!FootprintOnScreen(base, h.pos, fov, &d, kSourceRadius)) continue;
      d.heat = 1.0f;
      d.source = true;
      dots.push_back(d);
    }
  }
  const size_t n = dots.size();
  std::lock_guard<std::mutex> lock(g_trail_mutex);
  g_trail_dots.swap(dots);
  return n;
}

}  // namespace pd::sniper
