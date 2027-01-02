// Perfect Dark XBLA PC Recomp - the mod settings, in their own file: mod_settings.toml.
//
// Every setting of the custom weapons (the Demolition Bow, the Shredder, Chronos, the
// Stalker, the Swap Mine, the sniper, the Phantom), each with a comment saying what it does and its default, so they can be
// changed by hand in one place. The block looks like:
//
//   # ==== Mod settings ==== ...
//   # ---- Chronos ----
//   # How long a plain shot slows, seconds. [host] (default 10)
//   pd_slow_seconds = 10
//   ...
//   # ==== End of the mod settings ====
//
// Where they live (docs/plans/pre-release-fixes.md, step 1): mod_settings.toml, BESIDE THE
// GAME'S EXE (resources\runtime in a release, a folder every release ZIP replaces; the build
// folder in a dev build). A release ships its own copy, so a new release replaces the
// friends' mod settings: that is how the settings are rebalanced between releases. The
// PC's own settings (keys, graphics, sensitivity...) stay in perfect_dark.toml, which a
// release never touches.
//
// At start-up (PerfectDarkApp::OnPreSetup, after the SDK has read perfect_dark.toml):
//   - LoadModFile(): when mod_settings.toml exists, every setting listed here goes back to
//     its default, then takes the file's value. The file is the whole truth: a mod value
//     still in perfect_dark.toml (from a release before this file) is ignored.
//     With no file (a dev build or a test copy from before), the values stay what
//     perfect_dark.toml gave, so nothing is lost; the next Write() makes the file.
//   - Write(): the block below, with every setting's current value, into mod_settings.toml,
//     and the listed settings (and the old block) out of perfect_dark.toml.
// The game's own save (rex::cvar::SaveConfig, from PerfectDarkApp::SavePcSettings) writes
// every setting that differs from its default into perfect_dark.toml, mod settings too, so
// Write() runs again after each save.
//
// Header-only, C++17.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <rex/cvar.h>
#include <toml++/toml.hpp>

namespace pd::weapon_settings {

// How the in-game mod menu (src/pd_mod_menu.h) shows a setting and steps its value.
// The kind of row comes from the cvar's own type:
//   - a bool: on/off;
//   - an int or a double: a number from min to max, in steps of `step`, shown with `unit`;
//   - a string with `choices` (space-separated, e.g. "small medium large"): one of them;
//   - a string without `choices`: a colour (the names of pd::custom_weapons::ParseTint, or off).
// Colour, choice and bool rows leave min/max/step at 0.
struct Menu {
  const char* label;          // the row's short name ("Bounces"); the toml keeps `what`
  double min = 0, max = 0, step = 0;
  const char* unit = "";      // "%", "s", "x", "ms", "\xC2\xB0" (degrees) or ""
  const char* choices = nullptr;
};

// One setting: its name (the cvar), what it does, whether the host's value is the
// one used by everybody in an online match (gameplay rules; colours are each player's),
// and how the mod menu shows it.
struct Setting {
  const char* name;
  const char* what;
  bool host;
  Menu menu;
};
struct Section {
  const char* title;
  std::vector<Setting> settings;
};

inline const std::vector<Section>& Sections() {
  static const std::vector<Section> sections = {
      {"All custom weapons",
       {
           {"pd_custom_tint_strength", "How strongly a recoloured custom weapon shows its colour: 0-100.", false, {"Tint strength", 0, 100, 5, "%"}},
       }},
      {"Demolition Bow",
       {
           {"pd_xbow_gun_tint", "A colour over the whole bow: red, orange, yellow, green, cyan, blue, purple, pink, #RRGGBB, or off (its own colours).",
            false, {"Bow colour"}},
           {"pd_xbow_bolt_tint", "The light at its bolts' tails: the same choices, or off.", false, {"Bolt light"}},
           {"pd_xbow_bolt_blink", "true = that light pulses, false = it is steady.", false, {"Light pulses"}},
           {"pd_xbow_explosion",
            "The bolts' explosions' look (flames, smoke, sound, how long they last): small (the Phoenix's), medium "
            "(a SuperDragon grenade's), large (a rocket's), or an explosion type 1-25. Their strength is the next three.",
            true, {"Explosion look", 0, 0, 0, "", "small medium large"}},
           {"pd_xbow_blast_radius",
            "The blast's reach as it goes off, units (100 = 1 m; small 100, medium 140, large 200; 0 = the look's own).",
            true, {"Blast radius", 0, 1000, 10, ""}},
           {"pd_xbow_damage_radius",
            "The reach it grows to as it burns, units (small 200, medium 270, large 400; 0 = the look's own).",
            true, {"Damage radius", 0, 2000, 10, ""}},
           {"pd_xbow_damage",
            "The blast's damage, less further out (small 0.25, medium 3.5, large 4; 0 = the look's own).",
            true, {"Blast damage", 0, 10, 0.1, ""}},
           {"pd_xbow_power", "Its bolts' own hit, % (100 = as made: very little; the blast: pd_xbow_damage and its radii).", true, {"Power", 0, 500, 10, "%"}},
           {"pd_xbow_fire_rate", "How soon it fires again, % (100 = as made; 200 = twice as often).", true, {"Fire rate", 10, 500, 10, "%"}},
           {"pd_xbow_clip", "Its clip, bolts (5 = the crossbow's).", true, {"Clip", 1, 50, 1, ""}},
       }},
      {"Shredder",
       {
           {"pd_shred_beam_look",
            "Its bolts' look: 0 the Cyclone's blue comet, 1 the Mauler's comet in electric blue, 2 the same with a "
            "longer, whiter core.",
            false, {"Bolt look", 0, 2, 1, ""}},
           {"pd_shred_beam_tint", "A colour laid over its bolts and waves (white = their own blue).", false, {"Bolt colour"}},
           {"pd_shred_beam_width", "Its bolts' width, %.", false, {"Bolt width", 10, 1000, 10, "%"}},
           {"pd_shred_beam_length", "Its bolts' length, %.", false, {"Bolt length", 10, 400, 10, "%"}},
           {"pd_shred_wave_size", "The size of the energy waves its ricochets make, % (0 = none).", false,
            {"Wave size", 0, 1000, 10, "%"}},
           {"pd_shred_sound",
            "The energy gun heard with the Shotgun's blast in its shots: 0 none, 1 the Laser, 2 the Mauler, 3 the "
            "Phoenix, 4 the Callisto.",
            false, {"Shot sound", 0, 4, 1, ""}},
           {"pd_shred_pitch", "The pitch of the blast in its shots, % of the Shotgun's (Ricochet's is lower still).", false,
            {"Shot pitch", 25, 200, 5, "%"}},
           {"pd_shred_split_damage", "Scatter: a direct hit's damage, before it splits.", true, {"Scatter damage", 0, 20, 0.5, ""}},
           {"pd_shred_shards", "Scatter: how many shards it splits into: 1-16.", true, {"Shards", 1, 16, 1, ""}},
           {"pd_shred_shard_damage", "Scatter: a shard's damage.", true, {"Shard damage", 0, 8, 0.1, ""}},
           {"pd_shred_shard_loss", "Scatter: the damage a shard loses at each bounce, %.", true, {"Shard loss", 0, 100, 5, "%"}},
           {"pd_shred_shard_bounces", "Scatter: how many times a shard bounces: 0-20.", true, {"Shard bounces", 0, 20, 1, ""}},
           {"pd_shred_damage", "Ricochet: a direct hit's damage (full health is 8).", true, {"Ricochet damage", 0, 20, 0.5, ""}},
           {"pd_shred_loss", "Ricochet: the damage lost at each bounce, %.", true, {"Loss per bounce", 0, 100, 5, "%"}},
           {"pd_shred_bounces", "Ricochet: how many times it bounces: 0-20.", true, {"Bounces", 0, 20, 1, ""}},
           {"pd_shred_shells", "Ricochet: how many shells it costs.", true, {"Shells a shot", 1, 9, 1, ""}},
           {"pd_shred_speed", "How fast its bolts fly, units in a 60th of a second.", true, {"Bolt speed", 20, 1000, 10, ""}},
           {"pd_shred_fire_rate", "How soon it fires again, % (200 = twice as often).", true, {"Fire rate", 10, 500, 10, "%"}},
           {"pd_shred_split_spread", "Scatter: how much its shots spread (0 = exact, the MagSec 6, the Shotgun 30; half as much while crouching).", true, {"Scatter: spread", 0, 60, 0.5, ""}},
           {"pd_shred_spread", "Ricochet: how much its shots spread (0 = exact, the MagSec 6, the Shotgun 30; half as much while crouching).", true, {"Ricochet: spread", 0, 60, 0.5, ""}},
           {"pd_shred_clip", "Its clip, shells.", true, {"Clip", 1, 50, 1, ""}},
       }},
      {"Chronos (the Slow Gun): its look",
       {
           {"pd_slow_charge_tint", "The colour the gun glows as it charges: a colour name or #RRGGBB.", false, {"Charge colour"}},
           {"pd_slow_beam_tint", "The colour of its shots' tracers.", false, {"Tracer colour"}},
           {"pd_slow_beam_width", "The tracers' width, in % of the Laser's (wider when charged).", false, {"Tracer width", 10, 1000, 10, "%"}},
           {"pd_slow_player_tint", "The colour slowed players are drawn with on your screen (off = none).", false, {"Slowed player colour"}},
       }},
      {"Chronos: the slow",
       {
           {"pd_slow_seconds", "How long a plain shot slows, seconds.", true, {"Slow length", 0, 120, 1, "s"}},
           {"pd_slow_full_charge", "A fully charged hit slows this many times as long.", true, {"Full charge slow", 1, 10, 0.5, "x"}},
           {"pd_slow_move", "A slowed player's movement (and stick turning) speed, %.", true, {"Move speed", 5, 100, 5, "%"}},
           {"pd_slow_aim", "A slowed player's mouse aim speed, %.", true, {"Aim speed", 5, 100, 5, "%"}},
           {"pd_slow_fire", "A slowed player's gun speed (fire rate, charge, reload), %.", true, {"Gun speed", 5, 100, 5, "%"}},
           {"pd_slow_blur", "The blur while slowed: 0-5000.", true, {"Blur", 0, 5000, 250, ""}},
           {"pd_slow_blur_full", "The blur after a fully charged hit: 0-5000.", true, {"Blur (full charge)", 0, 5000, 250, ""}},
           {"pd_slow_sway", "How far a slowed player's view sways, degrees each way (0 = none).", true, {"Sway", 0, 45, 0.5, "\xC2\xB0"}},
           {"pd_slow_sway_full", "The sway after a fully charged hit, degrees.", true, {"Sway (full charge)", 0, 45, 0.5, "\xC2\xB0"}},
           {"pd_slow_poison_seconds", "How long the poison lasts, seconds (one tick a second; death ends it).", true, {"Poison length", 0, 120, 1, "s"}},
           {"pd_slow_poison_damage", "Each poison tick's damage (full health is about 8).", true, {"Poison damage", 0, 8, 0.1, ""}},
       }},
      {"Chronos: its temporal effects",
       {
           {"pd_chronos_max_stacks", "The most stacks of slow; a hit beyond them changes nothing.", true, {"Max stacks", 1, 20, 1, ""}},
           {"pd_chronos_full_stacks", "How many stacks a fully charged hit counts as.", true, {"Full charge stacks", 1, 20, 1, ""}},
           {"pd_chronos_stack_step", "Each stack after the first takes this many % more speed (never below 15%).",
            true, {"Stack step", 0, 50, 5, "%"}},
           {"pd_chronos_max_seconds", "The most slow that stacked hits can pile up, seconds.", true, {"Max slow", 1, 600, 5, "s"}},
           {"pd_chronos_age_clip", "true = a hit empties the victim's loaded rounds.", true, {"Empties clip"}},
           {"pd_chronos_rewind", "A full charge throws the victim back this many seconds: 0-15 (0 = off).", true, {"Rewind", 0, 15, 1, "s"}},
           {"pd_chronos_steal", "The shooter's haste per hit, seconds (0 = none).", true, {"Haste per hit", 0, 60, 0.5, "s"}},
           {"pd_chronos_steal_full", "The shooter's haste per fully charged hit, seconds.", true, {"Haste (full charge)", 0, 60, 0.5, "s"}},
           {"pd_chronos_haste", "The shooter's movement and gun speed while hasted, %: 100-300.", true, {"Haste speed", 100, 300, 10, "%"}},
           {"pd_chronos_shield", "The shield a fully charged hit gives the shooter (a full shield is 8; 0 = none).",
            true, {"Shield (full charge)", 0, 8, 0.5, ""}},
           {"pd_chronos_power", "Its shots' damage, % (not the poison's).", true, {"Power", 0, 500, 10, "%"}},
           {"pd_chronos_fire_rate", "How soon it fires again, % (100 = a shot every ~2 s; 200 = twice as often).",
            true, {"Fire rate", 10, 500, 10, "%"}},
           {"pd_chronos_clip", "Its clip, rounds.", true, {"Clip", 1, 50, 1, ""}},
           {"pd_flux_max_ammo", "The most Flux Cells a player carries, the clip's included: shared with the CI Rogue.", true, {"Most Flux Cells", 1, 999, 1, ""}},
       }},
      {"Stalker: its look",
       {
           {"pd_cham_beam_colour", "The colour of its shots' tracers: a colour name or #RRGGBB.", false, {"Tracer colour"}},
           {"pd_cham_beam_width", "The tracers' width, in % of the Laser's.", false, {"Tracer width", 10, 1000, 10, "%"}},
           {"pd_cham_xray_colours", "Its X-ray view's colours: scanner (the X-ray scanner's) or farsight.", false, {"X-ray colours", 0, 0, 0, "", "scanner farsight"}},
           {"pd_cham_mutual_alpha",
            "How visible another Stalker holder is to you while you hold one: 0-255 (with Mutual sight).", false, {"Mutual sight alpha", 0, 255, 5, ""}},
       }},
      {"Stalker: how it plays",
       {
           {"pd_cham_damage", "A shot's damage (the Phoenix's is 1.1; full health is about 8).", true, {"Damage", 0, 10, 0.1, ""}},
           {"pd_cham_reveal_ms", "How long firing shows you, milliseconds (the game's own cloak: 2000).", true, {"Reveal on firing", 0, 20000, 250, "ms"}},
           {"pd_cham_xray_distance", "The X-ray view's range, units (1 m = 100; it is also how far its shots go through walls).", true, {"X-ray range", 200, 20000, 100, ""}},
           {"pd_cham_sonar_seconds", "How long a Sonar Pulse marks the other players, seconds.", true, {"Sonar length", 0, 60, 0.5, "s"}},
           {"pd_cham_sonar_rounds", "The rounds a Sonar Pulse takes from the clip (0 = the whole clip).", true, {"Sonar rounds", 0, 8, 1, ""}},
           {"pd_cham_sonar_cooldown", "Seconds from one Sonar Pulse to the next.", true, {"Sonar cooldown", 0, 120, 1, "s"}},
           {"pd_cham_stillness", "true = a Stalker holder standing still is fully invisible.", true, {"Still = invisible"}},
           {"pd_cham_mutual", "true = Stalker holders see each other despite the cloak.", true, {"Mutual sight"}},
           {"pd_cham_power", "Its shots' damage, % of pd_cham_damage.", true, {"Power", 0, 500, 10, "%"}},
           {"pd_cham_fire_rate", "How soon it fires again, % (100 = 2 shots a second; 200 = twice as often).", true, {"Fire rate", 10, 500, 10, "%"}},
           {"pd_cham_clip", "Its clip, rounds (8 = the Falcon 2's).", true, {"Clip", 1, 50, 1, ""}},
       }},
      {"Swap Mine",
       {
           {"pd_swap_max_mines", "Mines one player can have placed: 1-8. Throwing one more blows up the oldest.", true, {"Max mines", 1, 8, 1, ""}},
           {"pd_swap_mine_uses", "Teleports a mine takes before it is gone: 1-9.", true, {"Uses per mine", 1, 9, 1, ""}},
           {"pd_swap_charge", "Seconds from pressing Teleport to the teleport (killed meanwhile: nothing happens).", true, {"Teleport delay", 0, 10, 0.1, "s"}},
           {"pd_swap_radius", "How close a player must be to the landing spot to swap places: units (100 = 1 m).", true, {"Swap radius", 0, 2000, 25, ""}},
           {"pd_swap_shield", "The shield you get for a swap, % of a full shield.", true, {"Swap shield", 0, 100, 5, "%"}},
           {"pd_swap_blast", "The explosion where you were: small, medium, large or a type 1-25.", true, {"Blast", 0, 0, 0, "", "small medium large"}},
           {"pd_swap_blast_delay", "Seconds from the teleport to that explosion.", true, {"Blast delay", 0, 10, 0.1, "s"}},
           {"pd_swap_blur", "The swapped player's blur: 0-5000.", true, {"Blur", 0, 5000, 250, ""}},
           {"pd_swap_disarm", "true = the swapped player drops their gun (where they stood).", true, {"Disarms"}},
           {"pd_swap_turnaround", "true = the swapped player is turned around (with a frame of static).", true, {"Turns around"}},
           {"pd_swap_credit_window",
            "Swap credit: the swapped player's death within this many seconds counts as your kill (0 = off).", true, {"Kill credit", 0, 60, 0.5, "s"}},
           {"pd_swap_pickup_mines", "Mines you get from picking the weapon up: 1-10.", true, {"Mines per pickup", 1, 10, 1, ""}},
           {"pd_swap_bot_teleport", "true = simulants holding it teleport to their mines when an enemy is near one.", true, {"Simulants teleport"}},
           {"pd_swap_airborne",
            "true = a teleport keeps the mine's height: you can land in mid-air and fall (false = onto the floor under it).",
            true, {"Mid-air landing"}},
           {"pd_swap_shootable", "true = other players can shoot your mines to destroy them.", true, {"Shootable mines"}},
       }},
      {"Sniper",
       {
           {"pd_sniper_head_kill", "true = a head shot kills, through a shield too.", true, {"Head shot kills"}},
           {"pd_sniper_body_pct", "A body hit (chest, belly, pelvis) takes this % of a full health.", true, {"Body hit", 0, 200, 5, "%"}},
           {"pd_sniper_limb_pct", "An arm or leg hit takes this % of a full health.", true, {"Limb hit", 0, 200, 5, "%"}},
           {"pd_sniper_hip_spread", "The spread when firing without aiming (the Shotgun's is 30).", true, {"Hip spread", 0, 500, 5, ""}},
           {"pd_sniper_pitch", "The shot sound's pitch (1 = the Magnum's own; lower = deeper).", true, {"Sound pitch", 0.25, 4, 0.05, "x"}},
           {"pd_sniper_zoom1", "The first zoom level, x (the stick steps through the three while aiming).", true, {"Zoom 1", 1, 200, 1, "x"}},
           {"pd_sniper_zoom2", "The second zoom level, x.", true, {"Zoom 2", 1, 200, 1, "x"}},
           {"pd_sniper_zoom3", "The third zoom level, x.", true, {"Zoom 3", 1, 200, 1, "x"}},
           {"pd_sniper_power", "Its shots' damage, % (on top of the hit shares above).", true, {"Power", 0, 500, 10, "%"}},
           {"pd_sniper_fire_rate", "How soon it fires again, % (100 = one shot every 1.25 s; 200 = twice as often).",
            true, {"Fire rate", 10, 500, 10, "%"}},
           {"pd_sniper_clip", "Its clip, rounds.", true, {"Clip", 1, 50, 1, ""}},
           {"pd_sniper_knockback", "How hard a hit pushes the victim, x the game's own push.", true, {"Knockback", 0, 20, 0.5, "x"}},
           {"pd_sniper_flash_ms", "The victim's red flash, milliseconds (0 = none).", true, {"Hit flash", 0, 3000, 50, "ms"}},
           {"pd_sniper_blur", "The victim's blur: 0-5000.", true, {"Blur", 0, 5000, 250, ""}},
           {"pd_sniper_flinch", "The victim's view kick, degrees.", true, {"Flinch", 0, 45, 0.5, "\xC2\xB0"}},
           {"pd_sniper_camo_pct", "Camo (scoped, first function): how hidden you are, % (0 = off).", true, {"Camo", 0, 100, 5, "%"}},
           {"pd_sniper_camo_damage", "Camo: the damage you take while in it, x.", true, {"Camo damage taken", 0, 20, 0.25, "x"}},
           {"pd_sniper_trails", "Thermal: true = the others leave footprints that glow.", true, {"Heat trails"}},
           {"pd_sniper_trail_seconds",
            "Thermal: how long those footprints glow, seconds.", true, {"Trail time", 0, 60, 1, "s"}},
           {"pd_sniper_trail_los", "Thermal: true = walls hide the footprints behind them (false = seen through).",
            true, {"Walls hide trails"}},
           {"pd_sniper_heat_sources", "Thermal: true = placed mines, Laptop sentries, thrown Dragons and Detonator bolts show in the bodies' heat orange.",
            true, {"Heat sources"}},
       }},
      {"Phantom",
       {
           {"pd_phantom_time", "Seconds a ghost has to gather its souls before it dies (the kill goes to whoever made it).", true, {"Ghost time", 5, 600, 5, "s"}},
           {"pd_phantom_souls", "Souls (kills) that cure a ghost; the last one becomes the next ghost.", true, {"Souls needed", 1, 10, 1, ""}},
           {"pd_phantom_soul_time", "Seconds each soul adds to the ghost's clock (0 = none).", true, {"Time per soul", 0, 120, 1, "s"}},
           {"pd_phantom_speed", "The ghost's movement speed, %.", true, {"Ghost speed", 100, 200, 5, "%"}},
           {"pd_phantom_punch_damage", "A ghost's punch's damage (full health is 8; a Combat Knife slash is 2).", true, {"Punch damage", 0.5, 20, 0.5, ""}},
           {"pd_phantom_punch_range", "How far a ghost's punch reaches, units (the Combat Knife's: 70).", true, {"Punch reach", 30, 400, 10, ""}},
           {"pd_phantom_punch_blast", "The blast a ghost's landed punch sets off: small, medium, large, a type 1-25 (22 = the Phoenix's) or 0 = none.", true, {"Punch blast", 0, 0, 0, "", "0 small medium large 22"}},
           {"pd_phantom_cloak", "How see-through the ghost is, % (0 = not at all).", true, {"Ghost cloak", 0, 90, 5, "%"}},
           {"pd_phantom_shield", "The shield a new ghost gets (8 = full).", true, {"Ghost shield", 0, 8, 0.5, ""}},
           {"pd_phantom_pickup_orbs", "Orbs you get from picking the Phantom up.", true, {"Orbs per pickup", 1, 10, 1, ""}},
           {"pd_phantom_applier_kills", "true = each soul also gives a kill to whoever made the ghost.", true, {"Applier kills"}},
           {"pd_phantom_pass_doors", "true = the ghost walks through doors, windows and objects (not walls).", true, {"Through doors"}},
           {"pd_phantom_step", "How far the ghost's phase step goes (its function button), units; 0 = no phase step.", true, {"Phase step", 0, 600, 20, ""}},
           {"pd_phantom_step_cooldown", "Seconds between the ghost's phase steps.", true, {"Step cooldown", 0.5, 60, 0.5, "s"}},
           {"pd_phantom_wall_sight", "true = the ghost sees the others marked through walls.", true, {"Soul sight"}},
           {"pd_phantom_shot_speed", "How fast a Haunt orb flies, units a second (it flies straight).", true, {"Shot speed", 200, 3000, 50, ""}},
           {"pd_phantom_ghost_view", "How the ghost sees: xray (the X-ray view, in cyan), slayer (the Slayer rocket's picture, in cyan) or off.", true, {"Ghost view", 0, 0, 0, "", "xray slayer off"}},
           {"pd_phantom_xray_range", "How far the ghost's X-ray sees through walls, units (this PC only; the Stalker's: 2000).", false, {"Ghost X-ray range", 200, 20000, 100, ""}},
           {"pd_phantom_exorcise_width", "The width of Exorcise's cyan tracer, % of the Laser's beam (this PC only).", false, {"Exorcise tracer", 25, 2000, 25, "%"}},
           {"pd_phantom_spirit_length", "How long the ribbons behind the Phantom's shot are, units (this PC only).", false, {"Spirit length", 50, 2000, 50, ""}},
           {"pd_phantom_spirit_size", "How big the Phantom's shot looks, % (this PC only).", false, {"Spirit size", 25, 300, 5, "%"}},
       }},
      {"Drone",
       {
           {"pd_drone_health", "The drone's hit points (8 = a player's full health).", true, {"Drone health", 0.5, 100, 0.5, ""}},
           {"pd_drone_patrol_radius", "Patrol: how far from where it was deployed the drone patrols, units.", true, {"Patrol radius", 100, 3000, 50, ""}},
           {"pd_drone_lock_range", "An enemy this close (and in sight) is locked on, units.", true, {"Lock range", 100, 5000, 50, ""}},
           {"pd_drone_lose_range", "A locked enemy this far away is lost, units.", true, {"Lose range", 100, 8000, 50, ""}},
           {"pd_drone_chase_speed", "Chase speed, units a 60th of a second (a running player: about 6).", true, {"Chase speed", 0.5, 20, 0.5, ""}},
           {"pd_drone_patrol_speed", "Patrol speed between its points, units a 60th of a second.", true, {"Patrol speed", 0.5, 30, 0.5, ""}},
           {"pd_drone_guard_radius", "Guard: enemies this close to the drone's owner are attacked, units.", true, {"Guard radius", 100, 5000, 50, ""}},
           {"pd_drone_sees_cloaked", "true = the drone sees cloaked players (a Stalker holder, even standing still).", true, {"Sees cloaked"}},
           {"pd_drone_patrol_damage", "Patrol fires blasts (as the Laser's pulse): damage a pulse (8 = full health; the Laser's: 1).", true, {"Patrol damage", 0, 50, 0.5, ""}},
           {"pd_drone_patrol_interval", "Seconds between Patrol's blasts.", true, {"Patrol interval", 0.1, 10, 0.1, "s"}},
           {"pd_drone_patrol_accuracy", "How many of Patrol's blasts hit, %; the others fly by the target.", true, {"Patrol accuracy", 0, 100, 5, "%"}},
           {"pd_drone_blast_damage", "Guard fires blasts too: damage a pulse (the Laser's: 1).", true, {"Guard damage", 0, 50, 0.5, ""}},
           {"pd_drone_blast_interval", "Seconds between Guard's blasts.", true, {"Guard interval", 0.1, 10, 0.1, "s"}},
           {"pd_drone_blast_accuracy", "How many of Guard's blasts hit, %; the others fly by the target.", true, {"Guard accuracy", 0, 100, 5, "%"}},
       }},
      {"Gemini",
       {
           {"pd_gemini_share", "How much of the damage one bound fighter takes the other also gets, %.", true, {"Shared damage", 0, 200, 5, "%"}},
           {"pd_gemini_seconds", "How long a bond between two enemies lasts, seconds.", true, {"Bond time", 1, 300, 1, "s"}},
           {"pd_gemini_snap", "The bond snaps when the two are farther apart than this, units.", true, {"Snap distance", 200, 60000, 100, ""}},
           {"pd_gemini_shock", "When one of the two dies: the damage the other takes (8 = full health).", true, {"Death shock", 0, 50, 0.5, ""}},
           {"pd_gemini_sever", "Sever (the function button): the damage to each enemy on your bond (8 = full health).", true, {"Sever damage", 0, 50, 0.5, ""}},
           {"pd_gemini_damage", "A direct hit's damage (8 = full health).", true, {"Hit damage", 0, 50, 0.25, ""}},
           {"pd_gemini_fire_rate", "How soon it fires again, %.", true, {"Fire rate", 10, 400, 10, "%"}},
           {"pd_gemini_pickup_cells", "Twin cells (two shots each) in a pickup.", true, {"Cells per pickup", 1, 3, 1, ""}},
           {"pd_gemini_pair_immune", "true = two bound enemies can't hurt each other while bound.", true, {"Bound: immune to each other"}},
           {"pd_gemini_self_immune", "true = the enemy tied to you can't hurt you.", true, {"Tied to you: can't hurt you"}},
           {"pd_gemini_self_leech", "The shield you get for hurting the enemy tied to you, % of the damage (0 = none).", true, {"Tied to you: shield gained", 0, 200, 5, "%"}},
           {"pd_gemini_self_echo", "How much of the damage of the enemy tied to you also hits you, % (what hits you reaches them by \"Shared damage\").", true, {"Tied to you: their damage to you", 0, 200, 5, "%"}},
           {"pd_gemini_self_shock", "The damage you take when the enemy tied to you dies (8 = full health).", true, {"Tied to you: their death shock", 0, 50, 0.5, ""}},
           {"pd_gemini_self_seconds", "How long an enemy stays tied to you, seconds.", true, {"Tied to you: time", 1, 300, 1, "s"}},
           {"pd_gemini_mark_size", "How large the marks over bound fighters are, % (only on this PC).", false, {"Mark size", 30, 300, 10, "%"}},
       }},
      {"Charge Dart Rifle",
       {
           {"pd_dart_charge1", "Level 1: how long the trigger is held for it, seconds.", true, {"Level 1: charge", 0, 60, 0.25, "s"}},
           {"pd_dart_charge2", "Level 2: how long the trigger is held for it, seconds.", true, {"Level 2: charge", 0, 60, 0.25, "s"}},
           {"pd_dart_charge3", "Level 3: how long the trigger is held for it, seconds.", true, {"Level 3: charge", 0, 60, 0.25, "s"}},
           {"pd_dart_charge4", "Level 4: how long the trigger is held for it, seconds.", true, {"Level 4: charge", 0, 60, 0.25, "s"}},
           {"pd_dart_charge5", "Level 5: how long the trigger is held for it, seconds.", true, {"Level 5: charge", 0, 60, 0.25, "s"}},
           {"pd_dart_cells1", "Level 1: the energy cells a shot costs.", true, {"Level 1: cells", 1, 100, 1, ""}},
           {"pd_dart_cells2", "Level 2: the energy cells a shot costs.", true, {"Level 2: cells", 1, 100, 1, ""}},
           {"pd_dart_cells3", "Level 3: the energy cells a shot costs.", true, {"Level 3: cells", 1, 100, 1, ""}},
           {"pd_dart_cells4", "Level 4: the energy cells a shot costs.", true, {"Level 4: cells", 1, 100, 1, ""}},
           {"pd_dart_cells5", "Level 5: the energy cells a shot costs.", true, {"Level 5: cells", 1, 100, 1, ""}},
           {"pd_dart_stun1", "Level 1: how long it stuns, seconds (0 = no stun).", true, {"Level 1: stun", 0, 60, 0.5, "s"}},
           {"pd_dart_stun2", "Level 2: how long it stuns, seconds (0 = no stun).", true, {"Level 2: stun", 0, 60, 0.5, "s"}},
           {"pd_dart_stun3", "Level 3: how long it stuns, seconds (0 = no stun).", true, {"Level 3: stun", 0, 60, 0.5, "s"}},
           {"pd_dart_stun4", "Level 4: how long it stuns, seconds (0 = no stun).", true, {"Level 4: stun", 0, 60, 0.5, "s"}},
           {"pd_dart_stun5", "Level 5: how long it stuns, seconds (0 = no stun).", true, {"Level 5: stun", 0, 60, 0.5, "s"}},
           {"pd_dart_poison_ticks1", "Level 1: how many times its poison hurts, once a second (0 = no poison).", true, {"Level 1: poison hits", 0, 60, 1, ""}},
           {"pd_dart_poison_ticks2", "Level 2: how many times its poison hurts, once a second (0 = no poison).", true, {"Level 2: poison hits", 0, 60, 1, ""}},
           {"pd_dart_poison_ticks3", "Level 3: how many times its poison hurts, once a second (0 = no poison).", true, {"Level 3: poison hits", 0, 60, 1, ""}},
           {"pd_dart_poison_ticks4", "Level 4: how many times its poison hurts, once a second (0 = no poison).", true, {"Level 4: poison hits", 0, 60, 1, ""}},
           {"pd_dart_poison_ticks5", "Level 5: how many times its poison hurts, once a second (0 = no poison).", true, {"Level 5: poison hits", 0, 60, 1, ""}},
           {"pd_dart_poison_damage1", "Level 1: the damage each time its poison hurts (8 = full health).", true, {"Level 1: poison damage", 0, 50, 0.05, ""}},
           {"pd_dart_poison_damage2", "Level 2: the damage each time its poison hurts (8 = full health).", true, {"Level 2: poison damage", 0, 50, 0.05, ""}},
           {"pd_dart_poison_damage3", "Level 3: the damage each time its poison hurts (8 = full health).", true, {"Level 3: poison damage", 0, 50, 0.05, ""}},
           {"pd_dart_poison_damage4", "Level 4: the damage each time its poison hurts (8 = full health).", true, {"Level 4: poison damage", 0, 50, 0.05, ""}},
           {"pd_dart_poison_damage5", "Level 5: the damage each time its poison hurts (8 = full health).", true, {"Level 5: poison damage", 0, 50, 0.05, ""}},
           {"pd_dart_damage1", "Level 1: its hit's damage (8 = full health; 50 or more always kills, shield or not).", true, {"Level 1: damage", 0, 100, 0.5, ""}},
           {"pd_dart_damage2", "Level 2: its hit's damage (8 = full health; 50 or more always kills, shield or not).", true, {"Level 2: damage", 0, 100, 0.5, ""}},
           {"pd_dart_damage3", "Level 3: its hit's damage (8 = full health; 50 or more always kills, shield or not).", true, {"Level 3: damage", 0, 100, 0.5, ""}},
           {"pd_dart_damage4", "Level 4: its hit's damage (8 = full health; 50 or more always kills, shield or not).", true, {"Level 4: damage", 0, 100, 0.5, ""}},
           {"pd_dart_damage5", "Level 5: its hit's damage (8 = full health; 50 or more always kills, shield or not).", true, {"Level 5: damage", 0, 100, 0.5, ""}},
           {"pd_dart_blur1", "Level 1: how much it blurs the victim's view: 0-5000.", true, {"Level 1: blur", 0, 5000, 250, ""}},
           {"pd_dart_blur2", "Level 2: how much it blurs the victim's view: 0-5000.", true, {"Level 2: blur", 0, 5000, 250, ""}},
           {"pd_dart_blur3", "Level 3: how much it blurs the victim's view: 0-5000.", true, {"Level 3: blur", 0, 5000, 250, ""}},
           {"pd_dart_blur4", "Level 4: how much it blurs the victim's view: 0-5000.", true, {"Level 4: blur", 0, 5000, 250, ""}},
           {"pd_dart_blur5", "Level 5: how much it blurs the victim's view: 0-5000.", true, {"Level 5: blur", 0, 5000, 250, ""}},
           {"pd_dart_blur_time", "How long a blur of 5000 takes to fade, seconds (a smaller one fades sooner).", true, {"Blur time", 0.5, 60, 0.5, "s"}},
           {"pd_dart_stun_mode", "What a stunned player can do: 0 nothing, 1 look around slowly, 2 look around slowly and fire.", true, {"Stunned can (0-2)", 0, 2, 1, ""}},
           {"pd_dart_stun_view", "How fast a stunned player turns, % (modes 1 and 2).", true, {"Stunned view speed", 0, 100, 5, "%"}},
           {"pd_dart_immunity", "After a stun, no new one for this long, seconds.", true, {"Stun immunity", 0, 60, 0.5, "s"}},
           {"pd_dart_short_level", "Short circuit (takes shield, switches a cloak off, static on the screen) from this level up; 0 = never.", true, {"Short circuit from level", 0, 5, 1, ""}},
           {"pd_dart_short_shield", "Short circuit: the shield it takes (8 = a full one).", true, {"Short circuit: shield", 0, 8, 0.5, ""}},
           {"pd_dart_short_cloak", "Short circuit: true = it switches a cloak off.", true, {"Short circuit: uncloaks"}},
           {"pd_dart_short_static", "Short circuit: how long the victim's screen shows static, seconds.", true, {"Short circuit: static", 0, 5, 0.1, "s"}},
           {"pd_dart_arc_level", "Arc (jumps to another enemy and stuns them as level 1 does) from this level up; 0 = never.", true, {"Arc from level", 0, 5, 1, ""}},
           {"pd_dart_arc_range", "How far the arc jumps, units.", true, {"Arc range", 0, 5000, 50, ""}},
           {"pd_dart_burst_level", "Death burst (a kill stuns everyone near the victim) from this level up; 0 = never.", true, {"Death burst from level", 0, 5, 1, ""}},
           {"pd_dart_burst_range", "How far a death burst reaches, units.", true, {"Death burst range", 0, 5000, 50, ""}},
           {"pd_dart_burst_self", "true = a death burst stuns the shooter too.", true, {"Death burst: shooter too"}},
           {"pd_dart_coil_range", "Shock Coil: it locks on to an enemy this near, units.", true, {"Coil: range", 50, 10000, 50, ""}},
           {"pd_dart_coil_angle", "Shock Coil: it locks on this close to the sight, degrees.", true, {"Coil: lock angle", 1, 90, 1, "\xC2\xB0"}},
           {"pd_dart_coil_break_range", "Shock Coil: it lets go when the target is farther than this, units.", true, {"Coil: break range", 50, 10000, 50, ""}},
           {"pd_dart_coil_break_angle", "Shock Coil: it lets go this far off the sight, degrees.", true, {"Coil: break angle", 1, 180, 1, "\xC2\xB0"}},
           {"pd_dart_coil_break_wall", "Shock Coil: it lets go after this long behind a wall, seconds.", true, {"Coil: wall time", 0, 10, 0.1, "s"}},
           {"pd_dart_coil_rate", "Shock Coil: how many times a second it hurts.", true, {"Coil: hits a second", 1, 20, 1, ""}},
           {"pd_dart_coil_start", "Shock Coil: the damage each time, at first (8 = full health).", true, {"Coil: damage at first", 0, 20, 0.05, ""}},
           {"pd_dart_coil_end", "Shock Coil: the damage each time, once it has grown.", true, {"Coil: damage grown", 0, 20, 0.05, ""}},
           {"pd_dart_coil_ramp", "Shock Coil: how long its damage grows for, seconds.", true, {"Coil: growing time", 0, 60, 0.5, "s"}},
           {"pd_dart_coil_leech", "Shock Coil: the shield its owner gets, % of the damage.", true, {"Coil: shield gained", 0, 200, 5, "%"}},
           {"pd_dart_coil_shield", "Shock Coil: the most shield it gives (8 = a full one).", true, {"Coil: most shield", 0, 8, 0.5, ""}},
           {"pd_dart_coil_ticks_cell", "Shock Coil: how many times it hurts for one cell.", true, {"Coil: hits per cell", 1, 100, 1, ""}},
           {"pd_dart_glass", "Glass stops its arcs, its death burst and the Shock Coil (its normal shots never go through).", true, {"Glass stops arcs and coil"}},
           {"pd_dart_coil_blur", "Shock Coil: how much more each hit blurs the victim's view: 0-5000.", true, {"Coil: blur per hit", 0, 5000, 50, ""}},
           {"pd_dart_fire_rate", "How soon it fires again, %.", true, {"Fire rate", 10, 1000, 10, "%"}},
           {"pd_dart_spread", "Charge Shot: how much its shots spread (0 = exact, the MagSec 6, the Shotgun 30; half as much while crouching).", true, {"Charge Shot: spread", 0, 60, 0.5, ""}},
           {"pd_dart_clip", "Its clip, cells.", true, {"Clip", 1, 100, 1, ""}},
           {"pd_dart_max_ammo", "The most Energy Cells a player carries, the clip's included: shared with the Plasma Rifle and the Hydra.", true, {"Most Energy Cells", 1, 1000, 4, ""}},
           {"pd_dart_pickup_cells", "Cells in a pickup.", true, {"Cells per pickup", 1, 1000, 2, ""}},
           {"pd_dart_beams1", "Level 1: how many beams its shot has.", false, {"Level 1: beams", 1, 12, 1, ""}},
           {"pd_dart_beams2", "Level 2: how many beams its shot has.", false, {"Level 2: beams", 1, 12, 1, ""}},
           {"pd_dart_beams3", "Level 3: how many beams its shot has.", false, {"Level 3: beams", 1, 12, 1, ""}},
           {"pd_dart_beams4", "Level 4: how many beams its shot has.", false, {"Level 4: beams", 1, 12, 1, ""}},
           {"pd_dart_beams5", "Level 5: how many beams its shot has.", false, {"Level 5: beams", 1, 12, 1, ""}},
           {"pd_dart_colour1", "Level 1: the colour of its shot and charge: a colour name or #RRGGBB.", false, {"Level 1: colour"}},
           {"pd_dart_colour2", "Level 2: the colour of its shot and charge: a colour name or #RRGGBB.", false, {"Level 2: colour"}},
           {"pd_dart_colour3", "Level 3: the colour of its shot and charge: a colour name or #RRGGBB.", false, {"Level 3: colour"}},
           {"pd_dart_colour4", "Level 4: the colour of its shot and charge: a colour name or #RRGGBB.", false, {"Level 4: colour"}},
           {"pd_dart_colour5", "Level 5: the colour of its shot and charge: a colour name or #RRGGBB.", false, {"Level 5: colour"}},
           {"pd_dart_coil_colour", "The Shock Coil's colour: a colour name or #RRGGBB.", false, {"Coil: colour"}},
           {"pd_dart_beam_width", "How thick its beams are, %.", false, {"Beam thickness", 10, 500, 10, "%"}},
           {"pd_dart_beam_jagged", "How jagged its beams are, %.", false, {"Beam jaggedness", 0, 500, 10, "%"}},
           {"pd_dart_beam_time", "How long its beams are seen, % (100 = 0.35 seconds).", false, {"Beam time", 10, 1000, 10, "%"}},
           {"pd_dart_glow", "How much it glows as it charges, %.", false, {"Charge glow", 0, 300, 10, "%"}},
       }},
      {"Warden",
       {
           {"pd_riposte_damage", "A Pulse Shot's damage (8 = full health).", true, {"Pulse Shot: damage", 0, 50, 0.1, ""}},
           {"pd_riposte_fire_rate", "How soon it fires again, % (100 = up to 4.3 shots a second; 50 = half as many).", true, {"Pulse Shot: fire rate", 10, 400, 5, "%"}},
           {"pd_riposte_spread", "Pulse Shot: how much its shots spread (0 = exact, the MagSec 6, the Shotgun 30; half as much while crouching).", true, {"Pulse Shot: spread", 0, 60, 0.5, ""}},
           {"pd_riposte_clip", "Its clip, rounds: the barrier uses them too.", true, {"Clip", 1, 200, 1, ""}},
           {"pd_riposte_absorb", "The damage the barrier stops for each round in the clip (8 = full health). No rounds left: it breaks.", true, {"Barrier: a round stops", 0.1, 100, 0.1, ""}},
           {"pd_riposte_drain", "The rounds the barrier uses up a second while it is up.", true, {"Barrier: rounds a second", 0, 100, 0.25, ""}},
           {"pd_riposte_arc", "How far to each side the barrier covers, degrees (180 = all round).", true, {"Barrier: covers each side", 10, 180, 5, "\xC2\xB0"}},
           {"pd_riposte_cooldown", "The barrier can't be raised again for this long after it was lowered, seconds.", true, {"Barrier: raise again after", 0, 60, 0.1, "s"}},
           {"pd_riposte_blast", "How much of a blast from the front the barrier stops, %.", true, {"Barrier: stops of a blast", 0, 100, 5, "%"}},
           {"pd_riposte_walk", "How fast its owner walks with the barrier up, %.", true, {"Barrier: walking speed", 10, 100, 5, "%"}},
           {"pd_riposte_perfect", "A hit this soon after raising the barrier is a perfect catch: it costs no rounds. Seconds, 0 = never.", true, {"Perfect catch: within", 0, 5, 0.05, "s"}},
           {"pd_riposte_perfect_bonus", "How much more a perfect catch stores, %.", true, {"Perfect catch: stores more", 0, 500, 10, "%"}},
           {"pd_riposte_store", "The most damage it stores (8 = full health).", true, {"Lance: most stored", 1, 500, 1, ""}},
           {"pd_riposte_give_back", "How much of the stored damage the lance does, %.", true, {"Lance: gives back", 0, 500, 5, "%"}},
           {"pd_riposte_sims", "How often a simulant that is hit from the front raises the barrier, %.", true, {"Simulants: raise it", 0, 100, 5, "%"}},
           {"pd_riposte_colour", "The barrier's colour with nothing stored: a colour name or #RRGGBB.", false, {"Colour: empty"}},
           {"pd_riposte_colour_full", "The barrier's colour when it is full: a colour name or #RRGGBB.", false, {"Colour: full"}},
           {"pd_riposte_barrier", "How solid others' barriers look, %.", false, {"Others' barriers", 20, 300, 10, "%"}},
           {"pd_riposte_own_barrier", "How solid your own barrier looks to you, %.", false, {"Your own barrier", 0, 300, 10, "%"}},
       }},
      {"PSG",
       {
           {"pd_psg_speed", "How fast the orb flies, units a second (a player runs at about 450).", true, {"Orb: speed", 50, 10000, 50, ""}},
           {"pd_psg_back_speed", "How fast the orb comes back, units a second.", true, {"Orb: speed back", 50, 10000, 50, ""}},
           {"pd_psg_range", "The farthest the orb flies, units.", true, {"Orb: range", 100, 20000, 100, ""}},
           {"pd_psg_touch", "The orb's damage to an enemy it touches, once on the way out and once on the way back (8 = full health).", true, {"Orb: touch damage", 0, 50, 0.25, ""}},
           {"pd_psg_idle", "An orb left alone for this long comes back by itself, seconds.", true, {"Orb: comes back after", 1, 600, 1, "s"}},
           {"pd_psg_pull_time", "How long a collapse drags before it bursts, seconds.", true, {"Collapse: pull time", 0, 20, 0.1, "s"}},
           {"pd_psg_pull_radius", "How far a collapse drags from, units. Walls protect.", true, {"Collapse: pull radius", 1, 5000, 25, ""}},
           {"pd_psg_pull_speed", "How fast a collapse drags at its centre, units a second (a player runs at about 450).", true, {"Collapse: pull, centre", 0, 3000, 25, ""}},
           {"pd_psg_pull_edge", "How fast a collapse drags at its edge, units a second.", true, {"Collapse: pull, edge", 0, 3000, 25, ""}},
           {"pd_psg_burst", "The burst's damage to everyone in its radius (8 or more kills, shield or not).", true, {"Burst: damage", 0, 100, 0.5, ""}},
           {"pd_psg_glass", "Glass stops the pull and the burst (the orb itself never flies out through glass).", true, {"Glass stops pull and burst"}},
           {"pd_psg_burst_radius", "How far the burst reaches, units.", true, {"Burst: radius", 1, 5000, 10, ""}},
           {"pd_psg_clip", "Its clip, cells: an orb each.", true, {"Clip", 1, 100, 1, ""}},
           {"pd_cores_max_ammo", "The most Plasma Cores a player carries, the clip's included: shared with the Arclight MKII and the Pulsar.", true, {"Most Plasma Cores", 1, 1000, 1, ""}},
           {"pd_psg_pickup_cells", "Cells in a pickup.", true, {"Cells in a pickup", 1, 1000, 1, ""}},
           {"pd_psg_colour", "The colour of the light round its orbs: a colour name or #RRGGBB.", false, {"Colour"}},
       }},
      {"Arclight MKII",
       {
           {"pd_fence_glass", "Glass stops its fences, its lightning and its blasts (an emitter never sticks to glass).", true, {"Glass stops fences and arcs"}},
           {"pd_fence_stops", "Whom a fence stops: 0 = enemies, 1 = everyone but its owner, 2 = everyone.", true, {"Fence: stops", 0, 2, 1, ""}},
           {"pd_fence_reach", "Emitters this near each other join, units, if nothing is between them.", true, {"Fence: longest", 50, 3000, 50, ""}},
           {"pd_fence_touch", "The damage to an enemy who runs into a fence (8 = full health).", true, {"Fence: touch damage", 0, 50, 0.25, ""}},
           {"pd_fence_touch_every", "A fighter is hurt by fences once in this many seconds at most.", true, {"Fence: hurts every", 0.1, 60, 0.05, "s"}},
           {"pd_fence_push", "How hard a fence shocks them back (0 = not at all).", true, {"Fence: shock back", 0, 30, 1, ""}},
           {"pd_fence_overload", "The Overload's damage to those beside a fence (8 = full health).", true, {"Overload: damage", 0, 100, 0.5, ""}},
           {"pd_fence_beside", "The Overload strikes enemies this near a fence, units.", true, {"Overload: reach", 0, 3000, 10, ""}},
           {"pd_fence_jumps", "How often the Overload jumps on to another enemy.", true, {"Overload: jumps", 0, 15, 1, ""}},
           {"pd_fence_jump_reach", "How far it jumps, units.", true, {"Overload: jump reach", 0, 5000, 25, ""}},
           {"pd_fence_jump_keeps", "How much of the damage each jump keeps, %.", true, {"Overload: a jump keeps", 0, 200, 5, "%"}},
           {"pd_fence_nodes", "The most emitters one player has out; one more blows up the others.", true, {"Emitters: most out", 1, 12, 1, ""}},
           {"pd_fence_node_hits", "Shots an emitter takes, from anyone.", true, {"Emitters: hits they take", 1, 1000, 1, ""}},
           {"pd_fence_node_life", "How long an emitter lasts, seconds.", true, {"Emitters: last for", 1, 3600, 5, "s"}},
           {"pd_fence_blast", "An emitter's damage to enemies as it blows up without an Overload (8 = full health).", true, {"Emitters: blast damage", 0, 100, 0.25, ""}},
           {"pd_fence_blast_reach", "How far that blast reaches, units.", true, {"Emitters: blast reach", 0, 3000, 10, ""}},
           {"pd_fence_clip", "Its clip, emitters.", true, {"Clip", 1, 100, 1, ""}},
           {"pd_fence_pickup_nodes", "Emitters in a pickup.", true, {"Emitters in a pickup", 1, 1000, 1, ""}},
           {"pd_fence_colour", "The colour of the fences you can walk through: a colour name or #RRGGBB.", false, {"Colour: yours"}},
           {"pd_fence_enemy_colour", "The colour of the fences that stop you: a colour name or #RRGGBB.", false, {"Colour: enemies'"}},
       }},
      {"Scorpion",
       {
           {"pd_scorp_damage", "One missile's damage, as pd_xbow_damage counts it.", true, {"Missile: damage", 0, 10, 0.05, ""}},
           {"pd_scorp_blast_radius", "How far a blast reaches at once, units.", true, {"Missile: blast at once", 1, 1000, 10, ""}},
           {"pd_scorp_damage_radius", "How far a blast reaches in all, units; less damage further out.", true, {"Missile: blast reach", 1, 2000, 10, ""}},
           {"pd_scorp_speed", "How fast a missile flies, units a second (a player runs at about 450).", true, {"Missile: speed", 50, 10000, 50, ""}},
           {"pd_scorp_life", "A missile explodes after this many seconds.", true, {"Missile: lasts", 0.1, 60, 0.5, "s"}},
           {"pd_scorp_turn", "How fast a seeking missile turns, degrees a second: the lower, the easier to dodge.", true, {"Seeker: turns", 0, 2000, 10, ""}},
           {"pd_scorp_cone", "Enemies this near the sight are sought, degrees.", true, {"Seeker: cone", 0, 180, 5, ""}},
           {"pd_scorp_range", "Enemies this near are sought, units.", true, {"Seeker: range", 1, 20000, 100, ""}},
           {"pd_scorp_turn_guided", "How fast a guided missile turns, degrees a second.", true, {"Guided: turns", 0, 2000, 10, ""}},
           {"pd_scorp_wait", "Seconds between two salvos.", true, {"Time between salvos", 0, 20, 0.1, "s"}},
           {"pd_scorp_clip", "Its clip, packs of three missiles.", true, {"Clip", 1, 100, 1, ""}},
           {"pd_scorp_pickup_packs", "Packs in a pickup.", true, {"Packs in a pickup", 1, 1000, 1, ""}},
           {"pd_scorp_colour", "The colour of its lights and brackets, Seeker Salvo: a colour name or #RRGGBB.", false, {"Colour: Seeker"}},
           {"pd_scorp_guided_colour", "The colour of its lights, Guided Salvo: a colour name or #RRGGBB.", false, {"Colour: Guided"}},
       }},
      {"Pulsar DD-4E",
       {
           {"pd_pulsar_speed", "How fast an orb is launched, units a second (a player runs at about 450).", true, {"Orb: speed", 100, 6000, 100, ""}},
           {"pd_pulsar_floats", "How long an orb falls and bounces before it floats, seconds.", true, {"Orb: floats after", 0.1, 10, 0.1, "s"}},
           {"pd_pulsar_touch", "The damage of an orb that bounces off someone (8 = full health).", true, {"Orb: touch damage", 0, 20, 0.25, ""}},
           {"pd_pulsar_shootable", "true = any shot that hits an orb sets it off.", true, {"Orb: can be shot"}},
           {"pd_pulsar_fuse", "A Timed orb goes off this long after the shot, seconds.", true, {"Timed: fuse", 0.2, 30, 0.1, "s"}},
           {"pd_pulsar_sensor", "A floating Proximity orb goes off when an enemy or its owner is this near, units.", true, {"Proximity: reach", 20, 2000, 10, ""}},
           {"pd_pulsar_delay", "How long after it noticed them, seconds.", true, {"Proximity: delay", 0, 5, 0.05, "s"}},
           {"pd_pulsar_most", "The most Proximity orbs one player has out; one more sets off the oldest.", true, {"Proximity: most out", 1, 12, 1, ""}},
           {"pd_pulsar_shards", "How many shards an orb bursts into.", true, {"Shards", 0, 48, 1, ""}},
           {"pd_pulsar_shard_damage", "Each shard's damage before its first bounce (8 = full health).", true, {"Shards: damage", 0, 50, 0.25, ""}},
           {"pd_pulsar_shard_loss", "The damage each bounce takes from a shard, % of what was left.", true, {"Shards: lost per bounce", 0, 100, 5, "%"}},
           {"pd_pulsar_shard_bounces", "How many times a shard bounces.", true, {"Shards: bounces", 0, 30, 1, ""}},
           {"pd_pulsar_blast", "The explosion's damage (8 = full health).", true, {"Blast: damage", 0, 50, 0.25, ""}},
           {"pd_pulsar_blast_reach", "How far the explosion reaches, units.", true, {"Blast: reach", 1, 2000, 10, ""}},
           {"pd_pulsar_wait", "The time between two shots, seconds.", true, {"Time between shots", 0.1, 10, 0.1, "s"}},
           {"pd_pulsar_clip", "Its clip, orbs.", true, {"Clip", 1, 100, 1, ""}},
           {"pd_pulsar_pickup_orbs", "Orbs in a pickup.", true, {"Orbs in a pickup", 1, 1000, 1, ""}},
       }},
      {"Argos R1",
       {
           {"pd_argos_most", "Spiders one player has out; one more and the oldest folds up.", true, {"Spiders a player", 1, 8, 1, ""}},
           {"pd_argos_size", "How big a spider is, % (it is hit in the same measure).", true, {"Spider: size", 30, 300, 5, "%"}},
           {"pd_argos_hits", "Shots that destroy a spider (any explosion does).", true, {"Spider: shots to destroy", 1, 100, 1, ""}},
           {"pd_argos_angle", "A player looks at a spider when it is this near the middle of their view, degrees.", true, {"Looking: angle", 1, 60, 1, ""}},
           {"pd_argos_range", "A Watcher is woken from this far, units.", true, {"Watcher: range", 100, 10000, 100, ""}},
           {"pd_argos_sight", "A Hunter is woken from this far, units.", true, {"Hunter: range", 100, 10000, 100, ""}},
           {"pd_argos_warning", "The time between waking and attacking, seconds.", true, {"Warning", 0, 10, 0.1, "s"}},
           {"pd_argos_laser", "The laser's damage a second at first (8 = full health).", true, {"Laser: damage at first", 0, 100, 0.1, ""}},
           {"pd_argos_laser_full", "The laser's damage a second at its strongest (8 = full health).", true, {"Laser: damage at most", 0, 100, 0.1, ""}},
           {"pd_argos_laser_grows", "The laser is at its strongest after this long, seconds.", true, {"Laser: strongest after", 0, 60, 0.1, "s"}},
           {"pd_argos_laser_bots", "The laser's damage to simulants, %.", true, {"Laser: against simulants", 0, 500, 10, "%"}},
           {"pd_argos_run", "How fast a Hunter runs, units a second (a player: about 480).", true, {"Hunter: speed", 50, 2000, 25, ""}},
           {"pd_argos_stops", "A Hunter stops this long after its target looked away, seconds.", true, {"Hunter: stops after", 0, 60, 0.1, "s"}},
           {"pd_argos_swerve", "A Hunter swerves when the crosshair is this near, degrees (0: never).", true, {"Hunter: swerve angle", 0, 60, 1, ""}},
           {"pd_argos_pause", "A Hunter stands still this long after a swerve, seconds.", true, {"Hunter: pause", 0, 10, 0.05, "s"}},
           {"pd_argos_pounce", "A Hunter leaps from this near, units.", true, {"Hunter: leaps within", 50, 1000, 25, ""}},
           {"pd_argos_crouch", "A Hunter crouches this long before it leaps, seconds.", true, {"Hunter: crouches", 0, 10, 0.05, "s"}},
           {"pd_argos_blast", "The damage of a Hunter's explosion (8 = full health).", true, {"Blast: damage", 0, 100, 0.1, ""}},
           {"pd_argos_blast_reach", "How far a Hunter's explosion and its poison reach, units.", true, {"Blast: reach", 10, 2000, 10, ""}},
           {"pd_argos_shards", "Lasers that fly out of a Hunter's explosion (they don't bounce).", true, {"Blast: lasers", 0, 32, 1, ""}},
           {"pd_argos_shard_damage", "The damage of each of those lasers (8 = full health).", true, {"Blast: each laser", 0, 50, 0.1, ""}},
           {"pd_argos_poison_ticks", "How many times its poison hurts, once a second.", true, {"Poison: times", 0, 60, 1, ""}},
           {"pd_argos_poison", "The damage each time its poison hurts (8 = full health).", true, {"Poison: damage", 0, 50, 0.1, ""}},
           {"pd_argos_speed", "How fast a spider is launched, units a second.", true, {"Launch: speed", 200, 6000, 100, ""}},
           {"pd_argos_wait", "The time between two launches, seconds.", true, {"Launch: wait", 0.1, 30, 0.1, "s"}},
           {"pd_argos_clip", "Its clip, spiders.", true, {"Clip", 1, 20, 1, ""}},
           {"pd_canisters_max_ammo", "The most Canisters a player carries, the clip's included: shared with the Toxious N5.", true, {"Most Canisters", 1, 200, 1, ""}},
           {"pd_argos_pickup", "Spiders in a pickup.", true, {"Spiders in a pickup", 1, 100, 1, ""}},
       }},
      {"Toxious N5",
       {
           {"pd_gas_radius", "How far the gas spreads from its mine, units.", true, {"Cloud: radius", 100, 800, 25, ""}},
           {"pd_gas_opens", "A mine opens this long after it stuck, seconds.", true, {"Mine: opens after", 0, 10, 0.1, "s"}},
           {"pd_gas_grows", "The cloud needs this long to its full size, seconds.", true, {"Cloud: grows in", 0.1, 10, 0.1, "s"}},
           {"pd_gas_lasts", "The cloud stays this long at its full size, seconds.", true, {"Cloud: lasts", 0, 120, 1, "s"}},
           {"pd_gas_thins", "The cloud needs this long to thin out, seconds.", true, {"Cloud: thins out in", 0.1, 10, 0.1, "s"}},
           {"pd_gas_most", "The most gas mines one player has out at once; one more and the oldest thins out.", true, {"Mines: most out at once", 1, 6, 1, ""}},
           {"pd_gas_poison", "The poison's damage a second (8 = full health).", true, {"Poison: damage a second", 0, 20, 0.25, ""}},
           {"pd_gas_near", "The gas hides nobody who is this near, units.", true, {"Seen through gas within", 0, 1000, 25, ""}},
           {"pd_gas_lights", "What sets the gas on fire: 0 any shot or blast, 1 the Igniter and blasts, 2 only the Igniter.", true, {"Lit by (0 any, 1 +blasts, 2 own)", 0, 2, 1, ""}},
           {"pd_gas_fire", "The damage of the fire's burst in the middle of the cloud (8 = full health).", true, {"Burst: damage, middle", 0, 50, 0.5, ""}},
           {"pd_gas_fire_edge", "The damage of the fire's burst at the edge of the cloud.", true, {"Burst: damage, edge", 0, 50, 0.5, ""}},
           {"pd_gas_burns", "The place burns on this long after the burst, seconds.", true, {"Fire: burns on for", 0, 60, 0.5, "s"}},
           {"pd_gas_burn", "The damage a second of the fire that burns on (8 = full health).", true, {"Fire: damage a second", 0, 50, 0.25, ""}},
           {"pd_gas_shot", "The Igniter's own damage (8 = full health).", true, {"Igniter: damage", 0, 20, 0.25, ""}},
           {"pd_gas_speed", "How fast a mine is thrown, units a second.", true, {"Mine: speed", 200, 6000, 100, ""}},
           {"pd_gas_wait", "The time between two mines, seconds.", true, {"Time between mines", 0.1, 10, 0.1, "s"}},
           {"pd_gas_clip", "Its clip, mines.", true, {"Clip: mines", 1, 20, 1, ""}},
           {"pd_gas_pickup_mines", "Mines in a pickup.", true, {"Mines in a pickup", 1, 100, 1, ""}},
           {"pd_gas_rounds", "The Igniter's magazine, rounds.", true, {"Magazine: rounds", 1, 100, 1, ""}},
       }},
      {"CI Rogue",
       {
           {"pd_hijack_range", "How far Turn reaches, units.", true, {"Turn: reach", 100, 10000, 100, ""}},
           {"pd_hijack_faulty", "An enemy's gun that was hit is faulty this long, seconds.", true, {"Turn: gun is faulty", 0, 300, 1, "s"}},
           {"pd_hijack_glitch_every", "A faulty gun jams or goes off by itself about this often, seconds.", true, {"Faulty gun: glitch every", 0.5, 60, 0.5, "s"}},
           {"pd_hijack_glitch_time", "Such a glitch lasts this long, seconds.", true, {"Faulty gun: glitch lasts", 0.1, 10, 0.1, "s"}},
           {"pd_hijack_sentry_wait", "A sentry that changed sides holds its fire this long, seconds.", true, {"Turned sentry: waits", 0, 60, 0.5, "s"}},
           {"pd_hijack_mine_arms", "A mine that changed sides can go off after this long, seconds.", true, {"Turned mine: arms in", 0.1, 60, 0.1, "s"}},
           {"pd_hijack_wait", "The time between two shots of Turn, seconds.", true, {"Turn: time between", 0.1, 10, 0.1, "s"}},
           {"pd_hijack_pull_range", "How far Snatch's beam reaches, units.", true, {"Snatch: reach", 100, 10000, 100, ""}},
           {"pd_hijack_pull_device", "The beam pulls a device in after this long, seconds.", true, {"Snatch: device in", 0.05, 10, 0.05, "s"}},
           {"pd_hijack_pull_gun", "The beam pulls an enemy's gun in after this long, seconds.", true, {"Snatch: gun in", 0.05, 10, 0.05, "s"}},
           {"pd_hijack_speed", "How fast the catch is launched, units a second.", true, {"Launch: speed", 100, 6000, 100, ""}},
           {"pd_hijack_gun_time", "A launched gun hovers this long, seconds.", true, {"Hovering gun: lasts", 1, 300, 1, "s"}},
           {"pd_hijack_gun_health", "How much damage a hovering gun takes (8 = full health).", true, {"Hovering gun: health", 0.5, 100, 0.5, ""}},
           {"pd_hijack_gun_damage", "A hovering gun's shots, % of the gun's own damage.", true, {"Hovering gun: damage", 0, 500, 5, "%"}},
           {"pd_hijack_gun_range", "How far a hovering gun sees enemies, units.", true, {"Hovering gun: sees", 100, 10000, 100, ""}},
           {"pd_hijack_spread", "Turn: how much its shots spread (0 = exact, the MagSec 6, the Shotgun 30; half as much while crouching).", true, {"Turn: spread", 0, 60, 0.5, ""}},
           {"pd_hijack_clip", "Its clip, cells.", true, {"Clip", 1, 100, 1, ""}},
           {"pd_hijack_pickup_cells", "Cells in a pickup.", true, {"Cells in a pickup", 1, 1000, 1, ""}},
       }},
      {"Hunter",
       {
           {"pd_beetle_speed", "How fast the beetle flies out, units a second (a player runs about 480).", true, {"Speed out", 50, 10000, 50, ""}},
           {"pd_beetle_back_speed", "How fast it comes back, units a second.", true, {"Speed back", 50, 10000, 50, ""}},
           {"pd_beetle_range", "The farthest it flies from its owner, units.", true, {"Farthest from its owner", 200, 20000, 100, ""}},
           {"pd_beetle_turn_speed", "How fast it turns towards the sight, degrees a second. The Guided Salvo has 200.", true, {"Turns", 0, 2000, 20, ""}},
           {"pd_beetle_shot", "The damage of one of its shots (8 = full health).", true, {"Shot: damage", 0, 50, 0.05, ""}},
           {"pd_beetle_rate", "Its shots a second.", true, {"Shots a second", 0.1, 20, 0.1, ""}},
           {"pd_beetle_accuracy", "How many of its shots hit, %.", true, {"Shots that hit", 0, 100, 5, "%"}},
           {"pd_beetle_reach", "It shoots at enemies this near to it, units.", true, {"It shoots within", 50, 10000, 50, ""}},
           {"pd_beetle_back_shoots", "true = it shoots by itself on its way back too (the aim button, or another gun in hand).", true, {"Shoots on the way back"}},
           {"pd_beetle_hits", "Shots that destroy it. An explosion always does.", true, {"Hits to destroy it", 1, 100, 1, ""}},
           {"pd_beetle_eyes_shot", "Beetle Eyes: the damage of a laser that its owner shoots (8 = full health).", true, {"Eyes: laser damage", 0, 50, 0.05, ""}},
           {"pd_beetle_eyes_rate", "Beetle Eyes: those lasers a second.", true, {"Eyes: lasers a second", 0.1, 20, 0.25, ""}},
           {"pd_beetle_eyes_cooldown", "Beetle Eyes: the time from the end of the view until one can look through a beetle again, seconds.", true, {"Eyes: cooldown", 0, 60, 0.5, "s"}},
           {"pd_beetle_eyes_lines", "Beetle Eyes: the view has the lines of the Slayer's.", false, {"Eyes: lines in the view"}},
           {"pd_beetle_wait", "The time from a beetle that is home or lost to the next, seconds.", true, {"Wait before the next", 0, 30, 0.1, "s"}},
           {"pd_beetle_pickup", "Beetles in a pickup.", true, {"Beetles in a pickup", 1, 99, 1, ""}},
           {"pd_beetle_most", "The most beetles a player carries, the one outside included.", true, {"Most beetles", 1, 99, 1, ""}},
       }},
      {"Plasma Rifle",
       {
           {"pd_plasma_hit", "Plasma Blast: the damage of the bolt itself (8 = full health).", true, {"Blast: hit", 0, 50, 0.25, ""}},
           {"pd_plasma_blast", "Plasma Blast: the most damage of its explosion, added to the bolt's (8 = full health).", true, {"Blast: explosion", 0, 50, 0.25, ""}},
           {"pd_plasma_blast_reach", "Plasma Blast: how far the explosion reaches, units.", true, {"Blast: reach", 10, 2000, 10, ""}},
           {"pd_plasma_speed", "Plasma Blast: how fast the bolt flies, units a second (a player runs about 480).", true, {"Blast: speed", 100, 30000, 100, ""}},
           {"pd_plasma_wait", "Plasma Blast: the time between two shots, seconds.", true, {"Blast: time between", 0.1, 10, 0.05, "s"}},
           {"pd_plasma_cost", "Plasma Blast: the rounds a shot costs.", true, {"Blast: rounds", 1, 20, 1, ""}},
           {"pd_plasma_body", "Plasma Sniper: the damage to the body (8 = full health).", true, {"Sniper: body", 0, 50, 0.25, ""}},
           {"pd_plasma_head", "Plasma Sniper: the damage to the head (8 = full health).", true, {"Sniper: head", 0, 50, 0.25, ""}},
           {"pd_plasma_ball_speed", "Plasma Sniper: how fast the ball flies, units a second.", true, {"Sniper: speed", 100, 60000, 250, ""}},
           {"pd_plasma_ball_wait", "Plasma Sniper: the time between two shots, seconds.", true, {"Sniper: time between", 0.1, 10, 0.05, "s"}},
           {"pd_plasma_ball_cost", "Plasma Sniper: the rounds a shot costs.", true, {"Sniper: rounds", 1, 20, 1, ""}},
           {"pd_plasma_glow", "Afterglow: how long whoever a blast reached glows in the scope, through walls, seconds (0 = never).", true, {"Afterglow: lasts", 0, 60, 0.5, "s"}},
           {"pd_plasma_residue", "Residue: how long what a ball leaves stays, seconds (0 = it leaves nothing).", true, {"Residue: lasts", 0, 60, 0.5, "s"}},
           {"pd_plasma_most", "Residue: the most one player has; one more puts out the oldest.", true, {"Residue: most", 1, 12, 1, ""}},
           {"pd_plasma_burst", "Residue: the most damage of one that a blast sets off (8 = full health).", true, {"Residue: burst damage", 0, 50, 0.25, ""}},
           {"pd_plasma_burst_reach", "Residue: how far its burst reaches, units.", true, {"Residue: burst reach", 10, 2000, 10, ""}},
           {"pd_plasma_chain", "Residue: one that goes off sets off others near it.", true, {"Residue: sets off others"}},
           {"pd_plasma_zoom_1", "The scope's first zoom.", true, {"Scope: zoom 1", 1, 40, 0.5, "x"}},
           {"pd_plasma_zoom_2", "The scope's second zoom.", true, {"Scope: zoom 2", 1, 40, 0.5, "x"}},
           {"pd_plasma_zoom_3", "The scope's third zoom.", true, {"Scope: zoom 3", 1, 40, 0.5, "x"}},
           {"pd_plasma_walk", "How fast one walks in the scope, %.", true, {"Scope: walking", 0, 100, 5, "%"}},
           {"pd_plasma_marks", "The visor marks where to aim at a moving enemy.", true, {"Visor: marks ahead"}},
           {"pd_plasma_spread", "Plasma Blast: how much its shots spread (0 = exact, the MagSec 6, the Shotgun 30; half as much while crouching).", true, {"Blast: spread", 0, 60, 0.5, ""}},
           {"pd_plasma_clip", "Its clip, rounds.", true, {"Clip", 1, 100, 1, ""}},
           {"pd_plasma_pickup", "Energy Cells in a pickup (the Charge Dart Rifle's ammo; how many one carries is set there too).", true, {"Rounds in a pickup", 1, 250, 1, ""}},
           {"pd_plasma_sound", "Plasma Blast: how it sounds, on this PC.", false, {"Blast: sound", 0, 0, 0, "", "beam_heavy beam beam_sharp cannon"}},
           {"pd_plasma_ball_sound", "Plasma Sniper: how it sounds, on this PC.", false, {"Sniper: sound", 0, 0, 0, "", "bolt thump rifle laser"}},
           {"pd_plasma_visor_bright", "How bright the scope's visor is, on this PC, %.", false, {"Visor: brightness", 20, 100, 10, "%"}},
           {"pd_plasma_visor_moves", "The visor's lights beat and blink, on this PC.", false, {"Visor: lights move"}},
       }},
      {"Hydra",
       {
           {"pd_hydra_hit", "Chain Shot: the first hit's damage (8 = full health).", true, {"First hit: damage", 0, 50, 0.25, ""}},
           {"pd_hydra_hit_step", "Chain Shot: how much more the first hit does with each step of the charge.", true, {"First hit: more a step", 0, 50, 0.25, ""}},
           {"pd_hydra_hop", "Chain Shot: the damage of each hop to another enemy (8 = full health).", true, {"Hop: damage", 0, 50, 0.25, ""}},
           {"pd_hydra_hops", "Chain Shot: how many times it hops without a charge.", true, {"Hops", 0, 50, 1, ""}},
           {"pd_hydra_hops_step", "Chain Shot: how many hops more with each step of the charge.", true, {"Hops: more a step", 0, 50, 1, ""}},
           {"pd_hydra_reach", "Chain Shot: how far it hops, units.", true, {"Hop: reach", 50, 5000, 50, ""}},
           {"pd_hydra_every", "Chain Shot: the time between two hops, seconds.", true, {"Hop: time between", 0.02, 2, 0.02, "s"}},
           {"pd_hydra_mark_hit", "Hydra Mark: the damage of the shot that marks (8 = full health).", true, {"Mark: hit damage", 0, 50, 0.25, ""}},
           {"pd_hydra_mark_near", "Hydra Mark: a chain's damage to the enemy who came near the marked one.", true, {"Mark: to who comes near", 0, 50, 0.25, ""}},
           {"pd_hydra_mark_bearer", "Hydra Mark: a chain's damage to the marked one.", true, {"Mark: to the marked", 0, 50, 0.25, ""}},
           {"pd_hydra_mark_chains", "Hydra Mark: how many chains a mark holds without a charge.", true, {"Mark: chains", 1, 50, 1, ""}},
           {"pd_hydra_mark_step", "Hydra Mark: how many chains more with each step of the charge.", true, {"Mark: more a step", 0, 50, 1, ""}},
           {"pd_hydra_mark_reach", "Hydra Mark: how near another enemy has to come, units.", true, {"Mark: reach", 50, 5000, 50, ""}},
           {"pd_hydra_mark_every", "Hydra Mark: the time between two chains, seconds.", true, {"Mark: time between", 0.1, 30, 0.1, "s"}},
           {"pd_hydra_mark_time", "Hydra Mark: how long a mark lasts, seconds.", true, {"Mark: lasts", 1, 300, 1, "s"}},
           {"pd_hydra_mark_cells", "Hydra Mark: how many cells a shot costs without a charge.", true, {"Mark: cells", 1, 100, 1, ""}},
           {"pd_hydra_mark_step_cells", "Hydra Mark: how many cells more a shot costs with each step of the charge.", true, {"Mark: cells a step", 0, 20, 1, ""}},
           {"pd_hydra_mark_speed", "Hydra Mark: how fast its orb flies, units a second.", true, {"Mark: orb speed", 250, 30000, 250, ""}},
           {"pd_hydra_glass", "Glass stops its chains (the shot itself never goes through).", true, {"Glass stops chains"}},
           {"pd_hydra_mark_owner", "Hydra Mark: a mark also strikes the player who placed it, when they come near.", true, {"Mark: strikes its shooter too"}},
           {"pd_hydra_steps", "How many steps the charge has.", true, {"Charge: steps", 0, 6, 1, ""}},
           {"pd_hydra_step_time", "How long the trigger is held for each step, seconds.", true, {"Charge: time a step", 0.1, 10, 0.1, "s"}},
           {"pd_hydra_cells", "Chain Shot: how many cells a shot costs without a charge.", true, {"Chain Shot: cells", 1, 100, 1, ""}},
           {"pd_hydra_step_cells", "Chain Shot: how many cells more a shot costs with each step of the charge.", true, {"Chain Shot: cells a step", 0, 20, 1, ""}},
           {"pd_hydra_wait", "The time between two shots, seconds.", true, {"Time between shots", 0.1, 10, 0.1, "s"}},
           {"pd_hydra_spread", "How much its shots spread (0 = exact, the MagSec 6, the Shotgun 30; half as much while crouching).", true, {"Spread", 0, 60, 0.5, ""}},
           {"pd_hydra_clip", "Its clip, cells.", true, {"Clip", 1, 100, 1, ""}},
           {"pd_hydra_pickup_cells", "Cells in a pickup.", true, {"Cells in a pickup", 1, 1000, 1, ""}},
       }},
      // Not a weapon, but host settings of the same kind (src/pd_sims.h).
      {"Simulant behaviours",
       {
           {"pd_sims_retaliate", "true = a simulant shot by someone it is not fighting turns on them.", true, {"Retaliate"}},
           {"pd_sims_sidestep", "true = simulants sidestep while shooting, instead of standing still.", true, {"Sidestep"}},
           {"pd_sims_sidestep_min_difficulty",
            "The lowest difficulty that sidesteps: 0 Meat, 1 Easy, 2 Normal, 3 Hard, 4 Perfect, 5 Dark.", true, {"Sidestep from difficulty", 0, 5, 1, ""}},
           {"pd_sims_sidestep_speed", "Sidestep speed, % of the simulant's run speed.", true, {"Sidestep speed", 10, 100, 5, "%"}},
           {"pd_sims_retreat", "true = a badly hurt simulant backs off for a few seconds, once per life.", true, {"Retreat"}},
           {"pd_sims_retreat_health", "The health left (%, shield not counted) that makes it back off.", true, {"Retreat at health", 1, 99, 1, "%"}},
           {"pd_sims_retreat_seconds", "How long a retreat lasts, seconds.", true, {"Retreat length", 0.5, 30, 0.5, "s"}},
           {"pd_sims_lose_track",
            "true = a simulant looks for an unseen target where it last saw it (false = it always knows where you are).",
            true, {"Lose track"}},
           {"pd_sims_search_seconds", "How long it searches that spot, seconds.", true, {"Search length", 0, 30, 0.5, "s"}},
           {"pd_sims_weapons",
            "true = simulants choose weapons by distance: shotgun close, sniper far, no rockets point-blank.", true, {"Pick weapons by range"}},
       }},
      {"Ragdolls (each PC its own)",
       {
           {"pd_ragdoll", "true = dying characters fall as limp bodies; false = the game's death animations.", false, {"Ragdolls"}},
           {"pd_ragdoll_hit",
            "How hard the hit that kills pushes the body, %: 0 = it drops where it stood, higher throws it further.",
            false, {"Push of the hit", 0, 300, 10, "%"}},
           {"pd_ragdoll_gravity", "Gravity on the bodies, % of the game's own.", false, {"Gravity", 0, 300, 10, "%"}},
           {"pd_ragdoll_max",
            "How many bodies can move at once; beyond it, the oldest one stops where it is (saves time on slow PCs).",
            false, {"Max moving bodies", 1, 32, 1, ""}},
       }},
      // Character customization (src/pd_characters.h).
      {"Characters",
       {
           {"pd_mix_heads", "true = any head can be picked with any body, for players and simulants (as on the N64).",
            false},
           {"pd_sims_random_look", "true = a new simulant gets a random body and head instead of the game's.", true},
           {"pd_sims_random_behaviours",
            "true = a new simulant gets random behaviour switches and traits (Edit Simulant > Behaviours).", true},
           {"pd_sims_roster",
            "The file of saved simulants and squads (Game Setup > Simulants): beside the game's exe (a release: "
            "resources\\userdata).", true},
       }},
  };
  return sections;
}

constexpr const char* kBegin = "# ==== Mod settings ====";
constexpr const char* kEnd = "# ==== End of the mod settings ====";
// The markers of the block perfect_dark.toml held before mod_settings.toml (Write() takes it out).
constexpr const char* kOldBegin = "# ==== Custom weapons ====";
constexpr const char* kOldEnd = "# ==== End of custom weapons ====";

// A value as TOML wants it: a string in quotes; a number with no trailing zeros
// ("15", not "15.000000"); anything else (true/false) as it is.
inline std::string TomlValue(rex::cvar::FlagType type, const std::string& value) {
  using rex::cvar::FlagType;
  if (type == FlagType::String) {
    std::string quoted = "\"";
    for (const char c : value) {
      if (c == '"' || c == '\\') quoted += '\\';
      quoted += c;
    }
    return quoted + "\"";
  }
  if (type == FlagType::Double) {
    char text[32];
    std::snprintf(text, sizeof(text), "%g", std::strtod(value.c_str(), nullptr));
    return text;
  }
  return value;
}

// The block, with each setting's current value.
inline std::string Block() {
  std::string out;
  out += kBegin;
  out += "\n# The mod settings (the custom weapons, the simulants, the ragdolls, the characters), with\n"
         "# what each does and its default. The F8 panel changes them in a match; they can also be\n"
         "# changed here while the game is closed. A new release REPLACES this file with its own\n"
         "# values. [host] = in an online match, the host's value counts for everybody; the others\n"
         "# (the look) are each player's own.\n";
  for (const Section& section : Sections()) {
    out += "\n# ---- ";
    out += section.title;
    out += " ----\n";
    for (const Setting& s : section.settings) {
      const rex::cvar::FlagEntry* flag = rex::cvar::GetFlagInfo(s.name);
      if (!flag) continue;  // not in this build
      out += "# ";
      out += s.what;
      if (s.host) out += " [host]";
      out += " (default " + TomlValue(flag->type, flag->default_value) + ")\n";
      out += std::string(s.name) + " = " + TomlValue(flag->type, flag->getter()) + "\n";
    }
  }
  out += kEnd;
  out += "\n";
  return out;
}

// The key of a TOML line ("name = value"), or "" for a comment or blank line.
inline std::string KeyOf(const std::string& line) {
  const size_t eq = line.find('=');
  if (eq == std::string::npos || line.rfind('#', 0) == 0) return "";
  size_t a = line.find_first_not_of(" \t");
  size_t b = line.find_last_not_of(" \t", eq == 0 ? 0 : eq - 1);
  return a == std::string::npos || b == std::string::npos || b < a ? "" : line.substr(a, b - a + 1);
}

// The names of every setting listed here.
inline std::set<std::string> Names() {
  std::set<std::string> names;
  for (const Section& section : Sections()) {
    for (const Setting& s : section.settings) names.insert(s.name);
  }
  return names;
}

// A TOML value as the cvar wants it ("true", "15", "0.3", the text of a string); "" when
// the node is none of those.
inline std::string CvarText(const toml::node& node) {
  if (const auto* v = node.as_boolean()) return v->get() ? "true" : "false";
  if (const auto* v = node.as_integer()) return std::to_string(v->get());
  if (const auto* v = node.as_floating_point()) {
    char text[32];
    std::snprintf(text, sizeof(text), "%g", v->get());
    return text;
  }
  if (const auto* v = node.as_string()) return v->get();
  return "";
}

// What LoadModFile did, for the log.
struct LoadResult {
  bool found = false;   // the file exists
  bool read = false;    // and could be read (false: a TOML error, in `error`)
  int applied = 0;      // settings it gave a value
  std::string error;
};

// Applies mod_settings.toml (see the top of this file). A file that can't be read changes
// nothing (the values stay perfect_dark.toml's), and the error is returned for the log.
inline LoadResult LoadModFile(const std::filesystem::path& file) {
  LoadResult r;
  std::error_code ec;
  if (!std::filesystem::exists(file, ec)) return r;
  r.found = true;
  toml::table table;
  try {
    table = toml::parse_file(file.string());
  } catch (const toml::parse_error& err) {
    r.error = std::string(err.description());
    return r;
  }
  r.read = true;
  for (const std::string& name : Names()) {
    const rex::cvar::FlagEntry* flag = rex::cvar::GetFlagInfo(name);
    if (!flag) continue;  // not in this build
    std::string value = flag->default_value;  // not in the file: the default
    if (const toml::node* node = table.get(name)) {
      const std::string text = CvarText(*node);
      if (!text.empty() || node->is_string()) {
        value = text;
        ++r.applied;
      }
    }
    rex::cvar::SetFlagByName(name, value);
  }
  return r;
}

// A mod setting given when the game was started (`--pd_xbow_damage=3`, or a bare
// `--name` for true; a test copy's -ExtraArgs) wins over the file for that run.
// `args` is the command line after the exe. Returns the settings it set, by name.
inline std::vector<std::string> ApplyCommandLine(const std::string& args) {
  const std::set<std::string> names = Names();
  std::vector<std::string> applied;
  std::istringstream words(args);
  std::string word;
  while (words >> word) {
    if (word.rfind("--", 0) != 0) continue;
    const size_t eq = word.find('=');
    const std::string name = word.substr(2, eq == std::string::npos ? std::string::npos : eq - 2);
    if (!names.count(name)) continue;
    rex::cvar::SetFlagByName(name, eq == std::string::npos ? "true" : word.substr(eq + 1));
    applied.push_back(name);
  }
  return applied;
}

// Writes the block (every setting's current value) to `mod_file`, and takes the listed
// settings and the old block out of `config` (perfect_dark.toml).
inline void Write(const std::filesystem::path& config, const std::filesystem::path& mod_file) {
  const std::set<std::string> names = Names();
  std::vector<std::string> kept;
  {
    std::ifstream in(config);
    std::string line;
    bool in_block = false;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      if (line.rfind(kBegin, 0) == 0 || line.rfind(kOldBegin, 0) == 0) in_block = true;
      const bool was_in_block = in_block;
      if (line.rfind(kEnd, 0) == 0 || line.rfind(kOldEnd, 0) == 0) in_block = false;
      if (was_in_block || names.count(KeyOf(line))) continue;  // the old block, or one of its settings
      kept.push_back(line);
    }
  }
  while (!kept.empty() && kept.back().empty()) kept.pop_back();
  {
    std::ofstream out(config);
    if (out) {
      for (const std::string& line : kept) out << line << "\n";
    }
  }
  std::ofstream out(mod_file);
  if (out) out << Block();
}

}  // namespace pd::weapon_settings
