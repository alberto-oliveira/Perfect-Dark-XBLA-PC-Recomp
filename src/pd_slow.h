// Perfect Dark XBLA PC Recomp - Chronos, the "Slow Gun".
//
// A temporal gun: it slows time for its victim. Hitting someone with it is meant to be
// worth more than killing them, so its effects pile up and outlast death:
//   - the slow (movement, aim, fire rate) and the dizziness (blur, breathing, sway);
//   - a poison;
//   - time debt: hits stack (at most 3), each adding to the time left and deepening the
//     slow; a full charge counts as 2 stacks;
//   - an aged clip: the victim's loaded rounds are gone;
//   - rewind: a full charge throws the victim back to where they were 10 s before
//     (out of the shooter's reach: a defence as much as a punishment);
//   - a cure: a slowed player who hits someone else with Chronos is freed of every
//     effect, the blur included, however many stacks it had;
//   - stolen time: the shooter gets a few seconds of haste for each hit (moves and fires
//     faster, on its own PC only), and a shield for a fully charged one.
//
// A custom weapon (pd_custom_weapons.h) made from the DY357 Magnum (its model, its
// animations, its ammo), with a laser-like shot and the Mauler's charge as its
// secondary. A player it hits is slowed (movement, aim and fire rate) and made dizzy
// (blur, heavy breathing, a swaying view), and a poison takes some health away over a
// few seconds. The charge drains the whole clip; a charged hit slows for longer and
// is dizzier.
//
// How the victim's PC learns of a hit (docs/research/custom-weapons.md, "Slow Gun:
// static research"): gunfire is decided on the shooter's PC, in chr_damage. For a
// player hit, chr_damage sends a network message (sub_822ABD68) that carries a
// "blur code": 1 Tranquilizer, 2 crossbow bolt, 3 N-Bomb, 0 for anything else.
// The victim's PC (only it: probe P1) replays the hit through the player-hit function
// sub_821274A0, which adds blur by that code. The Slow Gun marks its hits (below);
// the victim's PC sees the mark, notes the hit, and clears it before the game uses it.
//
// Header-only, C++17. The game glue (settings, hooks) is in main.cpp and
// perfect_dark_hooks.cpp.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <atomic>
#include <cmath>
#include <map>
#include <vector>

#include "pd_player.h"

namespace pd::slow {

constexpr uint8_t kWeaponSlow = 0x44;   // the custom weapon's number (pd_custom_weapons.h)
constexpr uint8_t kWeaponMauler = 6;    // whose charge its secondary is
constexpr uint8_t kWeaponMagnum = 8;    // its base weapon (DY357 Magnum)

// The gset (N64 struct gset, 4 bytes) chr_damage gets: +0 weapon, +2 the Mauler's
// charge x 10 (0-50, gset_populate), +3 the function (0 primary, 1 secondary).
constexpr uint32_t kGsetWeapon = 0;
constexpr uint32_t kGsetCharge = 2;
constexpr uint32_t kGsetFunction = 3;

// The marker in the hit message. The message carries the blur code in only 2 bits
// (0-3: probe P1 sent 0x40 and 0x72, the victim's PC got 0 and 2), and a disarm flag
// (FUNCFLAG_DISARM, Unarmed's secondary). The game never sends both: blur codes come
// only from the Tranquilizer, bolts and the N-Bomb, which cannot disarm. So a Slow Gun
// hit is sent as "disarm + blur code", the blur code being the hit's tier:
//   1 = a primary shot, 2 = a part-charged shot, 3 = a fully charged one.
// The victim's PC catches the pair at the start of the player-hit function, before the
// game disarms anyone, and clears both.
constexpr uint32_t kTierShot = 1;
constexpr uint32_t kTierCharged = 2;
constexpr uint32_t kTierFull = 3;
constexpr uint32_t kChargeFull = 50;  // gset+2 at a full charge (5.0 x 10)

// The tier of a Slow Gun hit, from its gset.
inline uint32_t Tier(uint32_t function, uint32_t charge) {
  if (function == 0 || charge < 10) return kTierShot;  // the primary (or under one step of charge)
  return charge >= kChargeFull ? kTierFull : kTierCharged;
}
inline bool IsMarker(uint32_t disarm, uint32_t blur_code) { return disarm != 0 && blur_code != 0; }

// ---- Guest memory (big-endian) --------------------------------------------------------

inline uint32_t LoadU32(const uint8_t* base, uint32_t address) {
  uint32_t v;
  std::memcpy(&v, base + address, 4);
  return __builtin_bswap32(v);
}
inline void StoreU32(uint8_t* base, uint32_t address, uint32_t value) {
  value = __builtin_bswap32(value);
  std::memcpy(base + address, &value, 4);
}
inline float LoadF32(const uint8_t* base, uint32_t address) {
  const uint32_t bits = LoadU32(base, address);
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}
inline void StoreF32(uint8_t* base, uint32_t address, float f) {
  uint32_t bits;
  std::memcpy(&bits, &f, 4);
  StoreU32(base, address, bits);
}

// ---- Its two functions: the Magnum's shot, slower ------------------------------------
//
// A weapon definition points at one function definition per function (+0x14 the
// primary, +0x18 the secondary). Its definition is a copy of the Magnum's (its base),
// whose primary is a "shoot single" function (N64 struct funcdef_shoot,
// invitems.c invfunc_dy357_singleshot) and whose secondary is the pistol whip:
//   +0x04 u16 the function's name, +0x0C the fire animation (the Magnum's),
//   +0x18 s8 recoverytime60, +0x1C f32 damage, +0x24..+0x27 s8 the recoil animation's
//   timings (unk24-unk27), +0x3A u16 the shot sound.
// Both functions become copies of the Magnum's shot (its animations stay), with the
// Mauler's shot sound (the laser-like one); the secondary takes the name of the Mauler's
// charge ("Charge-up shot"): the charge itself is not in the function but in the
// game's checks for the Mauler, which see the Slow Gun as a Mauler (main.cpp,
// PdHookSlowAsMauler sites). When the gun may fire again (N64 bondgun.c,
// bgun_tick_inc_attacking_shoot's helper): once unk24 + unk25 frames (the recoil) have
// passed, a NEW press of the trigger fires at once if unk27 >= 0. With unk27 = -1 every
// shot waits unk24 + unk25 + recoverytime60. So the copies get unk27 = -1 and a long
// recovery time (kRecovery60; the fire rate setting changes it from there:
// pd_weapon_tuning.h), and a low damage (the hit's real work is the slow and the poison).
constexpr uint32_t kDefPrimary = 0x14;
constexpr uint32_t kDefSecondary = 0x18;
constexpr uint32_t kFuncSize = 0x40;  // struct funcdef_shoot is 0x3D bytes
constexpr uint32_t kFuncName = 0x04;
constexpr uint32_t kFuncRecovery = 0x18;
constexpr uint32_t kFuncDamage = 0x1C;
constexpr uint32_t kFuncUnk27 = 0x27;
constexpr uint32_t kFuncSound = 0x3A;
constexpr int8_t kRecovery60 = 90;   // + the Magnum's recoil = one shot per ~1.8 s (fire rate 100%)
constexpr float kDamage = 0.6f;      // a shot's damage (the Mauler's does 1.2; full health is about 8)

// Gives weapon `number`'s definition (already made by pd::custom::Install, a copy of the
// Magnum's) its own two functions. `alloc(size)` returns guest heap memory.
template <typename Alloc>
inline void InstallFunctions(uint8_t* base, uint32_t weapons_table, uint32_t number, Alloc alloc) {
  const uint32_t def = LoadU32(base, weapons_table + number * 4);
  const uint32_t mauler = LoadU32(base, weapons_table + kWeaponMauler * 4);
  if (!def || !mauler) return;
  const uint32_t shot = LoadU32(base, def + kDefPrimary);          // the Magnum's shot
  const uint32_t mauler_shot = LoadU32(base, mauler + kDefPrimary);
  const uint32_t mauler_charge = LoadU32(base, mauler + kDefSecondary);
  if (!shot || !mauler_shot || !mauler_charge) return;
  for (const uint32_t slot : {kDefPrimary, kDefSecondary}) {
    const uint32_t copy = alloc(kFuncSize);
    if (!copy) continue;
    std::memcpy(base + copy, base + shot, kFuncSize);
    base[copy + kFuncRecovery] = uint8_t(kRecovery60);
    base[copy + kFuncUnk27] = uint8_t(int8_t(-1));
    StoreF32(base, copy + kFuncDamage, kDamage);
    std::memcpy(base + copy + kFuncSound, base + mauler_shot + kFuncSound, 2);
    if (slot == kDefSecondary) std::memcpy(base + copy + kFuncName, base + mauler_charge + kFuncName, 2);
    StoreU32(base, def + slot, copy);
  }
}

// ---- Its ammo: a type of its own ------------------------------------------------------
//
// A weapon's ammo is an ammodef (weapondef +0x1C; N64 struct weaponammo, 0x14 bytes):
//   +0 s32 the ammo type, +4 the casing, +8 s16 the clip size, +0x0C the reload animation,
//   +0x10 flags.
// The Magnum's is {type 10 (AMMOTYPE_MAGNUM), clip 6}. Copied as it is, Chronos would share
// the Magnum's reserve (up to 200 rounds) and its clip. So its copy gets a clip of 3 and a
// type of its own, AMMOTYPE_DART
// (17): defined by the game, used by no weapon, and below 20, so multiplayer ammo crates can
// carry it (setup.c, `priammotype < 20`). How much of a type a player can carry besides the
// clip is that type's capacity in g_AmmoTypes (12 bytes per type, +0 s32): the Rules'
// max_ammo less a clip (main.cpp PdSlowFrame keeps it so).
constexpr uint32_t kDefAmmo = 0x1C;
constexpr uint32_t kAmmoDefSize = 0x14;
constexpr uint32_t kAmmoDefClip = 0x08;
constexpr uint32_t kAmmoTypes = 0x825CDAA8;  // g_AmmoTypes
constexpr uint32_t kAmmoTypeSize = 12;
constexpr uint32_t kAmmoType = 17;           // AMMOTYPE_DART
constexpr int32_t kClip = 3;                 // Chronos's clip as made (the Magnum's is 6; pd_chronos_clip)
constexpr uint32_t kEntryAmmoType = 1;       // the multiplayer table entry: its crates' ammo type
constexpr uint32_t kPlayerAmmoHeld = 6096;   // player: ammoheldarr, s32 reserve rounds by type

// Gives weapon `number`'s definition its own ammodef (the Magnum's, with Chronos's type), and
// its multiplayer table entry (`entry`, 0 if none) crates of that type.
template <typename Alloc>
inline void InstallAmmo(uint8_t* base, uint32_t weapons_table, uint32_t number, uint32_t entry, Alloc alloc) {
  const uint32_t def = LoadU32(base, weapons_table + number * 4);
  const uint32_t ammo = def ? LoadU32(base, def + kDefAmmo) : 0;
  const uint32_t copy = ammo ? alloc(kAmmoDefSize) : 0;
  if (!copy) return;
  std::memcpy(base + copy, base + ammo, kAmmoDefSize);
  StoreU32(base, copy + 0, kAmmoType);
  base[copy + kAmmoDefClip] = uint8_t(kClip >> 8);  // s16, big-endian
  base[copy + kAmmoDefClip + 1] = uint8_t(kClip);
  StoreU32(base, def + kDefAmmo, copy);
  if (entry) base[entry + kEntryAmmoType] = uint8_t(kAmmoType);
}
// The reserve a player may carry for the most rounds `max_ammo` (a clip of `clip` included).
inline int32_t ReserveCapacity(int32_t max_ammo, int32_t clip) { return std::max(max_ammo - clip, 0); }

// ---- The charge: the whole clip ------------------------------------------------------
//
// bgun_tick_mauler_charge (sub_82175F98) raises a hand's charge (hand+572, a float,
// 0-5) by 0.05 a frame while the secondary is selected and more than one round is
// loaded, and takes ONE round each time the charge passes a whole number
// (`loadedammo[0]--` at 0x821760A4): a full Mauler charge costs 5 rounds. The Slow
// Gun keeps the 0-5 scale (the damage, the colour and the sound follow it) but the
// steps share out the rounds there are, keeping one for the shot itself. The game only
// raises the charge while at least 2 rounds are loaded (bondgun.c: `loadedammo[0] >= 2`),
// so the rounds are taken by the LAST steps: with a full clip of 3 that is
// 0 + 0 + 0 + 1 + 1, and the shot fires the last round (a clip of 6: 1 + 1 + 1 + 1 + 1).
constexpr uint32_t kHandCharge = 572;       // f32 mm_maulercharge, 0-5
constexpr uint32_t kHandLoadedAmmo = 544;   // s32 loadedammo[0]
constexpr int32_t kChargeSteps = 5;

// The rounds the step up to charge `level` (1-5) takes from `loaded` (0 or more).
inline int32_t ChargeDrain(int32_t loaded, int32_t level) {
  const int32_t steps_left = kChargeSteps + 1 - std::clamp(level, 1, kChargeSteps);  // this one included
  const int32_t spare = loaded - 1;                                                   // one stays for the shot
  // Fewer spare rounds than steps to come: this step is not one of the last ones, it takes none.
  if (spare < steps_left) return 0;
  return (spare + steps_left - 1) / steps_left;  // shared out, rounded up: the last step empties the clip
}

// ---- Colours ---------------------------------------------------------------------------
//
// The gun renderer (sub_821761F8) blends a charging Mauler towards red (0xFF00007F,
// `colour_blend` at 0x821767D0, by charge x 50); the Slow Gun blends towards this
// colour instead (0xRRGGBBAA).
inline uint32_t g_charge_colour = 0x9030FF7F;
// That blend hardly shows on Chronos's dark metal, so our code draws light over the held gun too
// (main.cpp PdSlowGunRender): it fills the violet core from the drum to the muzzle, and motes are
// drawn into the barrel, slower and slower: at a full charge they stand still in the air.
// Places in the gun's own mesh units (chronos_model.py: BORE, MUZZLE; its middle is x = 0):
constexpr pd::player::Vec kGunBodyOrigin{0.0f, -1.64f, -19.42f};  // joint 33 in the Magnum's mesh
constexpr float kGunBore = 1.9f, kGunDrumZ = -9.0f, kGunMuzzleZ = 13.0f;
constexpr float kMaxCharge = 5.0f;
inline float g_shown_charge = 0.0f;  // 0-5: follows the charge up at once, and fades after the shot
inline float g_mote_clock = 0.0f;    // runs slower the fuller the charge

// ---- Tracers ------------------------------------------------------------------------------
//
// A Magnum shot leaves a short tracer beam (beam_create_for_hand sub_821823A8 fills the
// hand's beam and, in a match, the player's fireslot beam; every PC does this for every
// player's shot). beam_render picks the beam's texture and width by its weapon number
// and multiplies it by a colour: an unknown number gets the thin ORANGE texture, which a
// violet colour turns pinkish red (R1b screenshots). So the Slow Gun's beams get the
// Laser's number (the Laser's texture, width 50 and long streak: a laser-like shot) and
// are noted by address while beam_create_for_hand fills them (the Ricochet Laser's way,
// pd_ricochet.h); at beam_render's colour join (0x82182C90) a noted beam gets this
// colour, fully opaque, g_beam_width % as wide, and wider still the more the shot was
// charged (as the Mauler's charged beams are).
constexpr uint8_t kBeamTextureWeapon = 29;  // WEAPON_LASER: the Laser's beam
inline uint32_t g_beam_colour = 0xB050FF;   // 0xRRGGBB
inline int32_t g_beam_width = 200;          // % of the Laser's width (pd_slow_beam_width)
inline std::map<uint32_t, float> g_beams;   // beam address -> the shot's charge (0-5)
inline bool g_filling = false;              // beam_create_for_hand is filling a Slow Gun shot's beams
inline float g_fill_charge = 0.0f;

// beam_create (each beam it fills): noted for this shot, or no longer a Slow Gun beam.
inline void NoteBeam(uint32_t beam) {
  if (g_filling) {
    g_beams[beam] = g_fill_charge;
  } else {
    g_beams.erase(beam);
  }
}
// The beam's width factor if it is a Slow Gun beam, else 0: g_beam_width %, and up to 3.5
// times that for a full charge (5).
inline float BeamWidth(uint32_t beam) {
  const auto it = g_beams.find(beam);
  return it == g_beams.end() ? 0.0f : float(g_beam_width) / 100.0f * (1.0f + it->second * 0.5f);
}

// ---- The slow (on the victim's own PC) ------------------------------------------------
//
// Each PC keeps the slow of its own player only (players[0]): a player's movement, aim
// and gun run on that player's PC, and the others see the result.
//   - Movement and stick aim: the player's move tick (sub_820F4D40) runs the input step
//     (`bl 0x820f2988` at 0x820F4DB0) with g_Vars' frame clock (+52 lvupdate240, +56
//     lvupdate60, +76 lvupdate60freal), which combat boost doubles for a boosted player.
//     It saves the clock first and puts it back at 0x820F56C4, so the slow just scales
//     the clock at 0x820F4DB0 (on top of a boost: a boost cancels a 50% slow).
//   - Fire rate: the gun ticks elsewhere, in bgun_tick_gameplay2 (sub_8217CD40), called
//     from the player's per-frame function sub_820FC6E0 at 0x820FC798; the clock is
//     scaled before that call and put back after it (0x820FC79C).
//   - Mouse aim: the port's mouse look (perfect_dark_app.h OnMouseLookDelta) turns by
//     less (g_aim_factor).
//   - Dizziness, three ways:
//       blur: the player's chr blur amount (chr+728, the Tranquilizer's dizziness; the
//         game wears it off, and draws it up to amount 5000) is topped up each frame;
//       breathing: player+416 (N64 bondbreathing, +0x198 + 8: how out of breath the
//         player is, 0-1; the game makes the head bob and the gun sway up to 6 times as
//         much with it, bondhead.c) is held up;
//       sway: the view drifts to and fro, a slow wave on the turn and a faster one on the
//         pitch (as the game sways a drugged bot's aim, bot.c), through the port's mouse
//         look path (perfect_dark_app.h AddLookTurn), so the player can fight it.
// The timer only runs while the player is alive, so a slow carries into the next life.

// The settings (the host's, in a match: step 6). Percentages are of normal speed.
struct Rules {
  float seconds = 15.0f;       // a primary hit's slow
  float full_charge = 3.0f;    // a fully charged hit's slow lasts this much longer
  int32_t move = 50;           // movement (and stick aim) speed, %
  int32_t aim = 30;            // mouse aim speed, %
  int32_t fire = 50;           // gun speed (fire rate, charge, reload), %
  int32_t blur = 3000;         // the blur kept up while slowed (chr+728; the game draws up to 5000)
  int32_t blur_full = 5000;    // ... after a fully charged hit
  float sway = 4.0f;           // the view's sway, degrees each way (the pitch: 60% of it)
  float sway_full = 10.0f;     // ... after a fully charged hit
  // Chronos's temporal effects (0 turns one off):
  float max_seconds = 60.0f;   // time debt: the most slow that stacked hits can pile up
  int32_t stack_step = 10;     // time debt: each further stack takes this many % more speed (floor 15%)
  int32_t max_stacks = 3;      // time debt: the most stacks; a hit beyond them changes nothing
  int32_t full_stacks = 2;     // time debt: the stacks a fully charged hit counts as
  float steal = 3.0f;          // stolen time: the shooter's haste per hit, seconds
  float steal_full = 8.0f;     // ... per fully charged hit
  int32_t haste = 150;         // stolen time: the shooter's speed while hasted (movement, gun), %
  float shield = 4.0f;         // stolen time: the shield a fully charged hit gives the shooter (a full one is 8)
  int32_t power = 100;         // its shots' damage, % (pd_weapon_tuning.h; not the poison's)
  int32_t fire_rate = 100;     // how soon it fires again, % (100: a shot every ~2 s)
  int32_t clip = kClip;        // its clip
  bool age_clip = true;        // aged clip: a hit empties the victim's loaded rounds
  int32_t max_ammo = 30;       // the most rounds a player can carry for it, the clip's 6 included
  float rewind = 10.0f;        // rewind: a full charge throws the victim back this many seconds (0 = off)
  float poison_seconds = 8.0f; // how long the poison lasts (one tick a second)
  float poison_damage = 0.3f;  // the damage of each tick (chr_damage units; full health is about 8)
};
inline Rules g_rules;

// The host's rules (a slow and its poison are applied on the victim's own PC, so every PC
// must use the same ones: online, the host's). The host sends them as a host blob
// (netplay::SetHostBlob, as the Detonator Crossbow's and the Ricochet Laser's) and each
// joined PC uses what it last heard. Blob: [version], then u16s (big-endian): seconds x10,
// full charge x10, move, aim, fire, blur, blur after a full charge, poison seconds x10,
// poison damage x100, sway x10, sway after a full charge x10, the most slow x10, the stack
// step, stolen time x10, stolen time per full charge x10, aged clip
// (0/1), rewind x10, the most ammo, the most stacks, a full charge's stacks, haste %,
// shield x10, power %, fire rate %, clip.
constexpr uint32_t kBlobKey = 0x534C4F57;  // "SLOW"
constexpr uint8_t kBlobVersion = 6;  // 5: haste, shield (no more boost); 6: power, fire rate, clip
constexpr int kBlobValues = 25;

inline bool operator!=(const Rules& a, const Rules& b) {
  return a.seconds != b.seconds || a.full_charge != b.full_charge || a.move != b.move || a.aim != b.aim ||
         a.fire != b.fire || a.blur != b.blur || a.blur_full != b.blur_full ||
         a.poison_seconds != b.poison_seconds || a.poison_damage != b.poison_damage || a.sway != b.sway ||
         a.sway_full != b.sway_full || a.max_seconds != b.max_seconds || a.stack_step != b.stack_step ||
         a.steal != b.steal || a.steal_full != b.steal_full ||
         a.age_clip != b.age_clip || a.rewind != b.rewind ||
         a.max_ammo != b.max_ammo || a.max_stacks != b.max_stacks || a.full_stacks != b.full_stacks ||
         a.haste != b.haste || a.shield != b.shield || a.power != b.power || a.fire_rate != b.fire_rate ||
         a.clip != b.clip;
}

inline std::vector<uint8_t> EncodeBlob(const Rules& r) {
  const int32_t values[] = {int32_t(r.seconds * 10.0f + 0.5f), int32_t(r.full_charge * 10.0f + 0.5f), r.move, r.aim,
                            r.fire, r.blur, r.blur_full, int32_t(r.poison_seconds * 10.0f + 0.5f),
                            int32_t(r.poison_damage * 100.0f + 0.5f), int32_t(r.sway * 10.0f + 0.5f),
                            int32_t(r.sway_full * 10.0f + 0.5f), int32_t(r.max_seconds * 10.0f + 0.5f),
                            r.stack_step, int32_t(r.steal * 10.0f + 0.5f),
                            int32_t(r.steal_full * 10.0f + 0.5f), r.age_clip ? 1 : 0,
                            int32_t(r.rewind * 10.0f + 0.5f), r.max_ammo, r.max_stacks,
                            r.full_stacks, r.haste, int32_t(r.shield * 10.0f + 0.5f), r.power, r.fire_rate,
                            r.clip};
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
  r->seconds = float(at(0)) / 10.0f;
  r->full_charge = float(at(1)) / 10.0f;
  r->move = at(2);
  r->aim = at(3);
  r->fire = at(4);
  r->blur = at(5);
  r->blur_full = at(6);
  r->poison_seconds = float(at(7)) / 10.0f;
  r->poison_damage = float(at(8)) / 100.0f;
  r->sway = float(at(9)) / 10.0f;
  r->sway_full = float(at(10)) / 10.0f;
  r->max_seconds = float(at(11)) / 10.0f;
  r->stack_step = at(12);
  r->steal = float(at(13)) / 10.0f;
  r->steal_full = float(at(14)) / 10.0f;
  r->age_clip = at(15) != 0;
  r->rewind = float(at(16)) / 10.0f;
  r->max_ammo = at(17);
  r->max_stacks = at(18);
  r->full_stacks = at(19);
  r->haste = at(20);
  r->shield = float(at(21)) / 10.0f;
  r->power = at(22);
  r->fire_rate = at(23);
  r->clip = at(24);
  return true;
}

// The local player's slow.
struct State {
  float left60 = 0.0f;  // 60ths of a second of slow left (counts down while alive)
  uint32_t tier = 0;    // the hit that started it (kTierShot...)
  int32_t attacker = -1;  // who hit them (this PC's player number), for the poison's credit
  uint32_t attacker_prop = 0;  // a simulant attacker's prop (0: the attacker is player `attacker`)
  float poison_left60 = 0.0f;  // 60ths of a second of poison left (death ends it)
  float poison_next60 = 0.0f;  // 60ths of a second to the next tick
  int32_t poison_due = 0;      // ticks to apply (the frame tick counts, the player tick applies)
  int32_t stacks = 0;          // time debt: the hits within this slow (it outlasts death)
  // Done from the player's own tick (main.cpp PdSlowPlayerTick), where game functions can
  // be called with g_Vars.currentplayer = this PC's player:
  bool rewind_due = false;     // rewind
  bool age_due = false;        // aged clip
};
inline State g_state;

// Stolen time, on the SHOOTER's PC. It used to be a combat boost (bgun_add_boost), but the
// game's boost tick (sub_821787E0) turns on the GLOBAL slow motion (g_Vars+1684/+1676, N64
// speedpillon/speedpilltime) while any player is boosted: the whole match, every PC, went
// slow. So it is a haste of our own: for g_haste60 60ths of a second this PC's player runs
// at the rules' `haste` % (its move and gun clocks scaled up at the same sites as the slow
// scales them down; nothing is sent, nothing else changes). A fully charged hit also gives
// the shooter a shield (from its own tick: chr_set_shield sub_821169C0, g_shield_due).
inline float g_haste60 = 0.0f;
inline bool g_shield_due = false;
inline std::atomic<float> g_hud_haste{0.0f};  // the haste's seconds left, for the countdown box
constexpr float kFullShield = 8.0f;           // the most shield (a shield pickup's)
constexpr uint32_t kChrShield = 0x180;        // chrdata f32 cshield
inline int32_t StolenTime60(const Rules& r, uint32_t tier) {
  const float seconds = tier >= kTierFull ? r.steal_full : (tier == kTierCharged ? (r.steal + r.steal_full) / 2.0f : r.steal);
  return int32_t(seconds * 60.0f);
}

// Rewind: where this PC's player was, each frame of the last few seconds (only while
// alive), so a full-charge hit can put them back there.
struct Place {
  float x, y, z, theta;
  int16_t room;
};
constexpr int kHistoryFrames = 900;  // 15 s at 60 frames a second (rewind is at most that)
inline Place g_history[kHistoryFrames];
inline int g_history_next = 0, g_history_count = 0;
inline void Remember(const Place& p) {
  g_history[g_history_next] = p;
  g_history_next = (g_history_next + 1) % kHistoryFrames;
  g_history_count = std::min(g_history_count + 1, kHistoryFrames);
}
// Where the player was `frames` frames ago (or as long ago as is known), if anywhere.
inline bool PlaceAgo(int frames, Place* out) {
  if (g_history_count == 0) return false;
  frames = std::clamp(frames, 1, g_history_count);
  *out = g_history[(g_history_next - frames + kHistoryFrames) % kHistoryFrames];
  return true;
}

// True while the poison's own damage call runs: chr_damage then sends a hit with the
// Slow Gun's gset, which must not be marked as a new Slow Gun hit.
inline bool g_poisoning = false;

inline bool Active() { return g_state.left60 > 0.0f; }

// How much longer a hit of `tier` slows than a primary shot.
inline float TierLength(const Rules& r, uint32_t tier) {
  if (tier >= kTierFull) return r.full_charge;
  if (tier == kTierCharged) return (1.0f + r.full_charge) / 2.0f;
  return 1.0f;
}
inline int32_t TierBlur(const Rules& r, uint32_t tier) {
  if (tier >= kTierFull) return r.blur_full;
  if (tier == kTierCharged) return (r.blur + r.blur_full) / 2;
  return r.blur;
}
inline float TierSway(const Rules& r, uint32_t tier) {
  if (tier >= kTierFull) return r.sway_full;
  if (tier == kTierCharged) return (r.sway + r.sway_full) / 2.0f;
  return r.sway;
}
// The breathing held up (0-1): half for a shot, full for a full charge.
inline float TierBreathing(uint32_t tier) {
  if (tier >= kTierFull) return 1.0f;
  if (tier == kTierCharged) return 0.75f;
  return 0.5f;
}

// The view's sway: an offset (degrees) that follows two slow waves; each frame the view
// turns by how much the offset changed, so the player's own aiming still adds up. Its
// size fades in and out with the slow, so the view ends where the player left it.
struct Sway {
  float t60 = 0.0f;               // 60ths of a second of sway so far
  float theta = 0.0f, verta = 0.0f;  // the offset given so far
};
inline Sway g_sway;
// The offset at time t60 for a sway of `degrees`: the turn on a 3.2 s wave, the pitch
// (60% as big) on a 1.9 s one.
inline void SwayOffset(float t60, float degrees, float* theta, float* verta) {
  constexpr float kTwoPi = 6.2831853f;
  *theta = degrees * std::sin(kTwoPi * t60 / (3.2f * 60.0f));
  *verta = degrees * 0.6f * std::sin(kTwoPi * t60 / (1.9f * 60.0f) + 1.0f);
}

// A Slow Gun hit on the slow state `s` (the local player's g_state, or a simulant's).
// Returns false for a hit that changes nothing (the stacks were already at their most).
inline bool StartOn(State& s, uint32_t tier, int32_t attacker) {
  const float length = g_rules.seconds * 60.0f * TierLength(g_rules, tier);
  // Time debt: a hit while slowed adds its time to what is left (up to max_seconds) and
  // its stacks (a full charge full_stacks, any other hit 1), up to max_stacks. Once the
  // stacks are at their most, a hit changes nothing: no time, no fresh poison, no aged
  // clip, no rewind. So stacking shots is capped, and a full charge gets there faster.
  const int32_t add = tier >= kTierFull ? g_rules.full_stacks : 1;
  if (s.left60 > 0.0f) {
    if (s.stacks >= g_rules.max_stacks) return false;
    s.left60 = std::min(s.left60 + length, std::max(g_rules.max_seconds * 60.0f, length));
    s.stacks = std::min(s.stacks + add, g_rules.max_stacks);
  } else {
    s.left60 = length;
    s.stacks = std::min(add, g_rules.max_stacks);
  }
  s.tier = std::max(s.tier, tier);
  s.attacker = attacker;
  s.attacker_prop = 0;
  s.age_due = g_rules.age_clip;
  if (tier >= kTierFull && g_rules.rewind > 0.0f) s.rewind_due = true;
  // The poison starts again too: a tick a second from now, for poison_seconds.
  s.poison_left60 = g_rules.poison_seconds * 60.0f;
  s.poison_next60 = 60.0f;
  return true;
}
// A Slow Gun hit on the local player.
inline bool Start(uint32_t tier, int32_t attacker) { return StartOn(g_state, tier, attacker); }

// The cure: this PC's player, slowed, hit someone else with Chronos. Everything ends at
// once, whatever the stacks: the slow, the poison, the stacks, the effects still due, and
// (main.cpp PdSlowTick, through g_cure_due) the blur and the breathing the slow held up.
// The sway just stops where it is: the view keeps whatever turn it had, as when a slow runs
// out. Returns whether there was a slow to end.
inline bool g_cure_due = false;
inline bool Cure() {
  if (g_state.left60 <= 0.0f) return false;
  g_state = {};
  g_sway = {};
  g_cure_due = true;
  return true;
}

// The poison's clock for one frame of `dt60` 60ths (the player alive): counts the ticks
// that fall due; they are applied from the player's own tick (main.cpp, PdSlowPoison).
inline void PoisonClockOn(State& s, float dt60) {
  if (s.poison_left60 <= 0.0f) return;
  s.poison_left60 -= dt60;
  s.poison_next60 -= dt60;
  if (s.poison_next60 <= 0.0f) {
    ++s.poison_due;
    s.poison_next60 += 60.0f;
  }
}

inline void PoisonClock(float dt60) { PoisonClockOn(g_state, dt60); }

// The speed factor (0-1) for a percentage while slowed, 1 otherwise: each stack after the
// first takes stack_step % more (time debt), down to 15%.
inline float FactorOn(const State& s, int32_t percent) {
  if (s.left60 <= 0.0f) return 1.0f;
  const int32_t stacked = percent - std::max(s.stacks - 1, 0) * g_rules.stack_step;
  return std::clamp(stacked, 15, 100) / 100.0f;
}
inline float Factor(int32_t percent) { return FactorOn(g_state, percent); }

// The factor for the move and gun clocks: the slow's while slowed, else the haste's (above
// 1) while hasted (`haste60` left), else 1. A slow wins over a haste (a slowed shooter is
// cured by its hit anyway). The mouse aim only follows the slow (Factor).
inline float ClockFactorOn(const State& s, float haste60, int32_t percent) {
  if (s.left60 > 0.0f) return FactorOn(s, percent);
  return haste60 > 0.0f ? std::clamp(g_rules.haste, 100, 300) / 100.0f : 1.0f;
}
inline float ClockFactor(int32_t percent) { return ClockFactorOn(g_state, g_haste60, percent); }

// For the mouse look, read on the input thread.
inline std::atomic<float> g_aim_factor{1.0f};

// For the countdown on the victim's screen (perfect_dark_app.h DrawChronosCountdown), read
// on the UI thread: the seconds of slow left (0 when not slowed), the stacks, and whether
// the player is dead (the time waits for the next life).
inline std::atomic<float> g_hud_seconds{0.0f};
inline std::atomic<int32_t> g_hud_stacks{0};
inline std::atomic<bool> g_hud_paused{false};

// Scales g_Vars' frame clock by `factor`. The two integer counts keep their remainders
// from frame to frame, so a 50% clock alternates lvupdate60 1, 0, 1, 0... instead of
// rounding every frame down to 0.
struct ClockScaler {
  float rest240 = 0.0f, rest60 = 0.0f;
  int32_t saved240 = 0, saved60 = 0;
  float saved_freal = 0.0f;
};
constexpr uint32_t kGVars = 0x82648BF8;
constexpr uint32_t kClock240 = kGVars + 52, kClock60 = kGVars + 56, kClockFreal = kGVars + 76;

inline int32_t ScaleCount(int32_t value, float factor, float* rest) {
  const float exact = float(value) * factor + *rest;
  const int32_t whole = int32_t(exact);
  *rest = exact - float(whole);
  return whole;
}
inline void ScaleClock(uint8_t* base, float factor, ClockScaler* c) {
  c->saved240 = int32_t(LoadU32(base, kClock240));
  c->saved60 = int32_t(LoadU32(base, kClock60));
  c->saved_freal = LoadF32(base, kClockFreal);
  StoreU32(base, kClock240, uint32_t(ScaleCount(c->saved240, factor, &c->rest240)));
  StoreU32(base, kClock60, uint32_t(ScaleCount(c->saved60, factor, &c->rest60)));
  StoreF32(base, kClockFreal, c->saved_freal * factor);
}
inline void RestoreClock(uint8_t* base, const ClockScaler& c) {
  StoreU32(base, kClock240, uint32_t(c.saved240));
  StoreU32(base, kClock60, uint32_t(c.saved60));
  StoreF32(base, kClockFreal, c.saved_freal);
}
inline ClockScaler g_move_clock, g_gun_clock;
inline bool g_gun_clock_scaled = false;

// ---- Who is slowed, as each PC sees it --------------------------------------------------
//
// A slowed player is drawn with a sickly overlay on every PC. Only the victim's PC gets
// the hit message, but every PC replays every player's shot (shot_create runs there too,
// from the shooter's hand, and shot_calculate_hits finds what it hit: 0x821FC9B8, r3 = the
// prop hit), so each PC marks a player hit by a Slow Gun shot itself, for the slow's length
// by the shot's charge. It can disagree with the victim's PC on a shot that barely hit
// or missed: it is only the look. The mark, like the slow, waits while its player is dead.
inline float g_marked60[8] = {};      // by this PC's player number: 60ths of a second left
inline uint32_t g_player_tint = 0x80FF30;  // 0xRRGGBB (pd_slow_player_tint), or kNoTint
inline uint32_t g_player_tint_strength = 50;  // %

inline uint32_t TierOfCharge(float charge) {
  if (charge < 1.0f) return kTierShot;
  return charge >= 5.0f ? kTierFull : kTierCharged;
}
inline void MarkSlowed(int player, uint32_t tier) {
  if (player < 0 || player >= 8) return;
  g_marked60[player] = std::max(g_marked60[player], g_rules.seconds * 60.0f * TierLength(g_rules, tier));
}

// ---- Simulants -----------------------------------------------------------------------
//
// Chronos hits simulants as it hits players (the user's "full parity", 2026-11-30): the
// slow (their whole clock: movement, aim, fire), the blur, the aged clip, the rewind,
// the poison and the stacks; and a simulant that hits with Chronos gets the stolen time
// (a haste) and, for a full charge, the shield. Simulants live on the host (it runs their
// AI and shots), so all of this is kept there, in one BotState per simulant
// (pd::chr::Bot numbering); the other PCs see the result through the game's own sync.
// main.cpp: PdSlowHitSend (hits), PdSlowBotsTick (timers and effects), PdSlowBotClock
// (around bot_tick: the clock).

// Where a simulant was, each frame of the last few seconds (as g_history for the player).
struct History {
  Place places[kHistoryFrames];
  int next = 0, count = 0;
  void Remember(const Place& p) {
    places[next] = p;
    next = (next + 1) % kHistoryFrames;
    count = std::min(count + 1, kHistoryFrames);
  }
  bool Ago(int frames, Place* out) const {
    if (count == 0) return false;
    frames = std::clamp(frames, 1, count);
    *out = places[(next - frames + kHistoryFrames) % kHistoryFrames];
    return true;
  }
};

struct BotState {
  uint32_t chr = 0;         // the simulant this belongs to (a new chr starts it afresh)
  State st;                 // its slow, as the local player's
  float haste60 = 0.0f;     // stolen time: its haste left
  bool shield_due = false;  // stolen time: a shield to give (a full-charge hit)
  History history;          // for the rewind
  ClockScaler clock;        // its scaled clock (PdSlowBotClock)
};
inline BotState g_bots[8];
inline int g_bot_clock_scaled = -1;  // which simulant's clock is scaled right now, -1 none

// Who this PC sees slowed among the simulants (the tint), by this PC's simulant number.
inline float g_bot_marked60[8] = {};
inline void MarkBotSlowed(int bot, uint32_t tier) {
  if (bot < 0 || bot >= 8) return;
  g_bot_marked60[bot] = std::max(g_bot_marked60[bot], g_rules.seconds * 60.0f * TierLength(g_rules, tier));
}

}  // namespace pd::slow
