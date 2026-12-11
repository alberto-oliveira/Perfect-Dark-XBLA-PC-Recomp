// Perfect Dark XBLA PC Recomp - the custom weapons' settings, written into perfect_dark.toml.
//
// Every setting of the custom weapons (the Detonator Crossbow, the Carom LX, Chronos, the
// Chameleon, the Swap Mine, the sniper), each with a comment saying what it does and its default, so they can be
// changed by hand in one place. The block looks like:
//
//   # ==== Custom weapons ==== ...
//   # ---- Chronos ----
//   # How long a plain shot slows, seconds. [host] (default 15)
//   pd_slow_seconds = 15
//   ...
//   # ==== End of custom weapons ====
//
// The game's own save (rex::cvar::SaveConfig, from PerfectDarkApp::SavePcSettings) rewrites
// the whole file: it keeps only the settings that differ from their defaults, and no
// comments. So the block is written again after each save, and once at start-up:
// Write() takes the old block out, and any line the save wrote for one of these settings
// (a key may appear only once in a TOML file), then adds the block with every setting's
// current value.
//
// Header-only, C++17.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <rex/cvar.h>

namespace pd::weapon_settings {

// One setting: its name (the cvar), what it does, and whether the host's value is the
// one used by everybody in an online match (gameplay rules; colours are each player's).
struct Setting {
  const char* name;
  const char* what;
  bool host;
};
struct Section {
  const char* title;
  std::vector<Setting> settings;
};

inline const std::vector<Section>& Sections() {
  static const std::vector<Section> sections = {
      {"All custom weapons",
       {
           {"pd_custom_tint_strength", "How strongly a recoloured custom weapon shows its colour: 0-100.", false},
       }},
      {"Detonator Crossbow",
       {
           {"pd_xbow_tint", "The crossbow's colour: red, orange, yellow, green, cyan, blue, purple, pink, #RRGGBB, or off.",
            false},
           {"pd_xbow_bolt_tint", "Its bolts' colour: the same choices (off = like the crossbow's bolts).", false},
           {"pd_xbow_bolt_blink", "true = the bolts blink, false = they keep their colour steady.", false},
           {"pd_xbow_explosion",
            "The bolts' explosions: small (the Phoenix's), medium (a SuperDragon grenade's), large (a rocket's), "
            "or an explosion type 1-25.",
            true},
           {"pd_xbow_power", "Its bolts' own hit, % (the blast is pd_xbow_explosion).", true},
           {"pd_xbow_fire_rate", "How soon it fires again, % (100 = as made; 200 = twice as often).", true},
           {"pd_xbow_clip", "Its clip, bolts (5 = the crossbow's).", true},
       }},
      {"Carom LX (the Ricochet Laser)",
       {
           {"pd_rico_tint",
            "The gun's colour when it is drawn as a Mauler (no effect while its own model files are used, "
            "pd_file_override).",
            false},
           {"pd_rico_flash_tint", "Its muzzle flash colour, also only when drawn as a Mauler.", false},
           {"pd_rico_beam_tint", "The beams' colour: a colour name, #RRGGBB, or off (the Laser's own).", false},
           {"pd_rico_beam_width", "The beams' width, in % of the Laser's.", false},
           {"pd_rico_bounces", "How many times a shot bounces off walls: 0-10.", true},
           {"pd_rico_damage_growth", "The damage each bounce adds, in % of the shot's own.", true},
           {"pd_rico_kill_bounce",
            "A pulse that hits a player after this many bounces kills (0 = never; not the Stream).", true},
           {"pd_rico_power", "Its hits' damage, % (bounces included).", true},
           {"pd_rico_fire_rate", "How soon its pulse fires again, % (200 = twice as often; not the Stream).", true},
           {"pd_rico_stream_range", "How far the Stream (secondary) reaches, bounces included, units (the Laser's: 300).",
            true},
       }},
      {"Chronos (the Slow Gun): its look",
       {
           {"pd_slow_charge_tint", "The colour the gun glows as it charges: a colour name or #RRGGBB.", false},
           {"pd_slow_beam_tint", "The colour of its shots' tracers.", false},
           {"pd_slow_beam_width", "The tracers' width, in % of the Laser's (wider when charged).", false},
           {"pd_slow_player_tint", "The colour slowed players are drawn with on your screen (off = none).", false},
       }},
      {"Chronos: the slow",
       {
           {"pd_slow_seconds", "How long a plain shot slows, seconds.", true},
           {"pd_slow_full_charge", "A fully charged hit slows this many times as long.", true},
           {"pd_slow_move", "A slowed player's movement (and stick turning) speed, %.", true},
           {"pd_slow_aim", "A slowed player's mouse aim speed, %.", true},
           {"pd_slow_fire", "A slowed player's gun speed (fire rate, charge, reload), %.", true},
           {"pd_slow_blur", "The blur while slowed: 0-5000.", true},
           {"pd_slow_blur_full", "The blur after a fully charged hit: 0-5000.", true},
           {"pd_slow_sway", "How far a slowed player's view sways, degrees each way (0 = none).", true},
           {"pd_slow_sway_full", "The sway after a fully charged hit, degrees.", true},
           {"pd_slow_poison_seconds", "How long the poison lasts, seconds (one tick a second; death ends it).", true},
           {"pd_slow_poison_damage", "Each poison tick's damage (full health is about 8).", true},
       }},
      {"Chronos: its temporal effects",
       {
           {"pd_chronos_max_stacks", "The most stacks of slow; a hit beyond them changes nothing.", true},
           {"pd_chronos_full_stacks", "How many stacks a fully charged hit counts as.", true},
           {"pd_chronos_stack_step", "Each stack after the first takes this many % more speed (never below 15%).",
            true},
           {"pd_chronos_max_seconds", "The most slow that stacked hits can pile up, seconds.", true},
           {"pd_chronos_age_clip", "true = a hit empties the victim's loaded rounds.", true},
           {"pd_chronos_rewind", "A full charge throws the victim back this many seconds: 0-15 (0 = off).", true},
           {"pd_chronos_steal", "The shooter's haste per hit, seconds (0 = none).", true},
           {"pd_chronos_steal_full", "The shooter's haste per fully charged hit, seconds.", true},
           {"pd_chronos_haste", "The shooter's movement and gun speed while hasted, %: 100-300.", true},
           {"pd_chronos_shield", "The shield a fully charged hit gives the shooter (a full shield is 8; 0 = none).",
            true},
           {"pd_chronos_power", "Its shots' damage, % (not the poison's).", true},
           {"pd_chronos_fire_rate", "How soon it fires again, % (100 = a shot every ~2 s; 200 = twice as often).",
            true},
           {"pd_chronos_clip", "Its clip, rounds.", true},
           {"pd_chronos_max_ammo", "The most rounds a player can carry for it, its clip included.", true},
       }},
      {"Chameleon: its look",
       {
           {"pd_cham_beam_colour", "The colour of its shots' tracers: a colour name or #RRGGBB.", false},
           {"pd_cham_beam_width", "The tracers' width, in % of the Laser's.", false},
           {"pd_cham_xray_colours", "Its X-ray view's colours: scanner (the X-ray scanner's) or farsight.", false},
           {"pd_cham_mutual_alpha",
            "How visible another Chameleon holder is to you while you hold one: 0-255 (with Mutual sight).", false},
       }},
      {"Chameleon: how it plays",
       {
           {"pd_cham_damage", "A shot's damage (the Phoenix's is 1.1; full health is about 8).", true},
           {"pd_cham_reveal_ms", "How long firing shows you, milliseconds (the game's own cloak: 2000).", true},
           {"pd_cham_xray_distance", "The X-ray view's range, units (1 m = 100; it is also how far its shots go through walls).", true},
           {"pd_cham_sonar_seconds", "How long a Sonar Pulse marks the other players, seconds.", true},
           {"pd_cham_sonar_rounds", "The rounds a Sonar Pulse takes from the clip (0 = the whole clip).", true},
           {"pd_cham_sonar_cooldown", "Seconds from one Sonar Pulse to the next.", true},
           {"pd_cham_stillness", "true = a Chameleon holder standing still is fully invisible.", true},
           {"pd_cham_mutual", "true = Chameleon holders see each other despite the cloak.", true},
           {"pd_cham_power", "Its shots' damage, % of pd_cham_damage.", true},
           {"pd_cham_fire_rate", "How soon it fires again, % (100 = 2 shots a second; 200 = twice as often).", true},
           {"pd_cham_clip", "Its clip, rounds (8 = the Falcon 2's).", true},
       }},
      {"Swap Mine",
       {
           {"pd_swap_max_mines", "Mines one player can have placed: 1-8. Throwing one more blows up the oldest.", true},
           {"pd_swap_mine_uses", "Teleports a mine takes before it is gone: 1-9.", true},
           {"pd_swap_charge", "Seconds from pressing Teleport to the teleport (killed meanwhile: nothing happens).", true},
           {"pd_swap_radius", "How close a player must be to the landing spot to swap places: units (100 = 1 m).", true},
           {"pd_swap_shield", "The shield you get for a swap, % of a full shield.", true},
           {"pd_swap_blast", "The explosion where you were: small, medium, large or a type 1-25.", true},
           {"pd_swap_blast_delay", "Seconds from the teleport to that explosion.", true},
           {"pd_swap_blur", "The swapped player's blur: 0-5000.", true},
           {"pd_swap_disarm", "true = the swapped player drops their gun (where they stood).", true},
           {"pd_swap_turnaround", "true = the swapped player is turned around (with a frame of static).", true},
           {"pd_swap_credit_window",
            "Swap credit: the swapped player's death within this many seconds counts as your kill (0 = off).", true},
           {"pd_swap_pickup_mines", "Mines you get from picking the weapon up: 1-10.", true},
           {"pd_swap_bot_teleport", "true = simulants holding it teleport to their mines when an enemy is near one.", true},
           {"pd_swap_airborne",
            "true = a teleport keeps the mine's height: you can land in mid-air and fall (false = onto the floor under it).",
            true},
           {"pd_swap_shootable", "true = other players can shoot your mines to destroy them.", true},
       }},
      {"Sniper",
       {
           {"pd_sniper_head_kill", "true = a head shot kills, through a shield too.", true},
           {"pd_sniper_body_pct", "A body hit (chest, belly, pelvis) takes this % of a full health.", true},
           {"pd_sniper_limb_pct", "An arm or leg hit takes this % of a full health.", true},
           {"pd_sniper_hip_spread", "The spread when firing without aiming (the Shotgun's is 30).", true},
           {"pd_sniper_pitch", "The shot sound's pitch (1 = the Magnum's own; lower = deeper).", true},
           {"pd_sniper_zoom1", "The first zoom level, x (the stick steps through the three while aiming).", true},
           {"pd_sniper_zoom2", "The second zoom level, x.", true},
           {"pd_sniper_zoom3", "The third zoom level, x.", true},
           {"pd_sniper_power", "Its shots' damage, % (on top of the hit shares above).", true},
           {"pd_sniper_fire_rate", "How soon it fires again, % (100 = one shot every 1.25 s; 200 = twice as often).",
            true},
           {"pd_sniper_clip", "Its clip, rounds.", true},
           {"pd_sniper_knockback", "How hard a hit pushes the victim, x the game's own push.", true},
           {"pd_sniper_flash_ms", "The victim's red flash, milliseconds (0 = none).", true},
           {"pd_sniper_blur", "The victim's blur: 0-5000.", true},
           {"pd_sniper_flinch", "The victim's view kick, degrees.", true},
           {"pd_sniper_camo_pct", "Camo (scoped, first function): how hidden you are, % (0 = off).", true},
           {"pd_sniper_camo_damage", "Camo: the damage you take while in it, x.", true},
           {"pd_sniper_trail_seconds",
            "Thermal: how long the others' footprints glow, seconds (0 = no heat trails).", true},
           {"pd_sniper_trail_los", "Thermal: true = walls hide the footprints behind them (false = seen through).",
            true},
           {"pd_sniper_heat_sources", "Thermal: true = placed mines, Laptop sentries, thrown Dragons and Detonator bolts show in the bodies' heat orange.",
            true},
       }},
      // Not a weapon, but host settings of the same kind (src/pd_sims.h).
      {"Simulant behaviours",
       {
           {"pd_sims_retaliate", "true = a simulant shot by someone it is not fighting turns on them.", true},
           {"pd_sims_sidestep", "true = simulants sidestep while shooting, instead of standing still.", true},
           {"pd_sims_sidestep_min_difficulty",
            "The lowest difficulty that sidesteps: 0 Meat, 1 Easy, 2 Normal, 3 Hard, 4 Perfect, 5 Dark.", true},
           {"pd_sims_sidestep_speed", "Sidestep speed, % of the simulant's run speed.", true},
           {"pd_sims_retreat", "true = a badly hurt simulant backs off for a few seconds, once per life.", true},
           {"pd_sims_retreat_health", "The health left (%, shield not counted) that makes it back off.", true},
           {"pd_sims_retreat_seconds", "How long a retreat lasts, seconds.", true},
           {"pd_sims_lose_track",
            "true = a simulant looks for an unseen target where it last saw it (false = it always knows where you are).",
            true},
           {"pd_sims_search_seconds", "How long it searches that spot, seconds.", true},
           {"pd_sims_weapons",
            "true = simulants choose weapons by distance: shotgun close, sniper far, no rockets point-blank.", true},
       }},
      {"Ragdolls (each PC its own)",
       {
           {"pd_ragdoll", "true = dying characters fall as limp bodies; false = the game's death animations.", false},
           {"pd_ragdoll_push",
            "How much of the death animation's speed a body keeps when it goes limp, %: higher throws bodies further.",
            false},
           {"pd_ragdoll_gravity", "Gravity on the bodies, % of the game's own.", false},
           {"pd_ragdoll_max",
            "How many bodies can move at once; beyond it, the oldest one stops where it is (saves time on slow PCs).",
            false},
       }},
  };
  return sections;
}

constexpr const char* kBegin = "# ==== Custom weapons ====";
constexpr const char* kEnd = "# ==== End of custom weapons ====";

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
  out += "\n# Every setting of the custom weapons, with what it does and its default. Change the values\n"
         "# freely: the game writes this part again (with your values) when it starts and when it\n"
         "# saves its settings. [host] = in an online match, the host's value counts for everybody;\n"
         "# the others (the look) are each player's own.\n";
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

// Rewrites the file at `path` with the block at its end (see the top of this file).
inline void Write(const std::filesystem::path& path) {
  std::set<std::string> names;
  for (const Section& section : Sections()) {
    for (const Setting& s : section.settings) names.insert(s.name);
  }
  std::vector<std::string> kept;
  {
    std::ifstream in(path);
    std::string line;
    bool in_block = false;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      if (line.rfind(kBegin, 0) == 0) in_block = true;
      const bool was_in_block = in_block;
      if (line.rfind(kEnd, 0) == 0) in_block = false;
      if (was_in_block || names.count(KeyOf(line))) continue;  // the old block, or one of its settings
      kept.push_back(line);
    }
  }
  while (!kept.empty() && kept.back().empty()) kept.pop_back();
  std::ofstream out(path);
  if (!out) return;
  for (const std::string& line : kept) out << line << "\n";
  out << "\n" << Block();
}

}  // namespace pd::weapon_settings
