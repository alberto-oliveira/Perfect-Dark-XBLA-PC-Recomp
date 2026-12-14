// Debug code of the character customization mod (branch character-custom, main clone;
// src/main.cpp). Not built; kept only so the code can be recovered.
//
// Removed in: the cleanup commit that added this file
// ("Character customization: move the TEMP_CHARCUST debug code to the debug bank").
//
// What for: the "[charcust] sim slot N ..." log lines the scripted tests read, to see each
// simulant's own settings reach the game's simulant code:
// - 1: in the behaviour switch lookup (Allowed, after `const bool own = sp::Allows(slot, b);`):
//   each change of a simulant's answer per behaviour (scenario sims-switches, step 4, 04e82dc);
// - 2: in the weapon scoring (after the favourite's factor is applied): the favourite's
//   x1.5 bonus (sims-tuning, step 5, 9cd9fa0);
// - 3: in PdSimTune (after `save.active = true;`): the scaled aim / shot-delay row;
// - 4: in PdSimRunSpeed (before the scaled return): the scaled run speed (sims-tuning);
// - 5: in PdTraitSite (before `return seen;`): what each trait group's checks see
//   (sims-traits, step 6, 763232a).
// The TEMP_PHEAD probe (step 8a, 963475e) was already replaced by the real Perfect Head
// hooks in 155e54a; its scenario phead-probe is kept here too.
// No debug-only hooks or toml entries: every hook of the mod stays.
// The scenarios that read these lines (sims-switches, sims-tuning, sims-traits, phead-probe)
// are in tools/debug-bank/character-custom-scenarios/.

// ---- 1
  // TEMP_CHARCUST: each change of a simulant's answer, so a test sees the switches
  // reach the behaviours (moved to the debug bank in the cleanup).
  static int8_t last[sp::kSlots][sp::kBehaviourCount];
  static bool primed = false;
  if (!primed) {
    std::memset(last, -1, sizeof(last));
    primed = true;
  }
  const int8_t now = int8_t((global ? 2 : 0) | (own ? 1 : 0));
  if (slot >= 0 && last[slot][b] != now) {
    last[slot][b] = now;
    REXLOG_INFO("[charcust] sim slot {} {}: {} (setting {}, own {})", slot, sp::BehaviourName(b),
                global && own ? "on" : "off", global ? "on" : "off", own ? "on" : "off");
  }

// ---- 2
  // TEMP_CHARCUST: the favourite's bonus, once per simulant and weapon.
  static uint32_t logged[sp::kSlots] = {};
  if (favourite != 0 && uint32_t(favourite) == weapon && slot >= 0 && logged[slot] != weapon) {
    logged[slot] = weapon;
    REXLOG_INFO("[charcust] sim slot {} favourite weapon {}: score {} -> {}", slot, weapon, was, *score);
  }

// ---- 3
  // TEMP_CHARCUST: what a tuned simulant reads, once per slot and kind.
  static int logged[sp::kSlots][2] = {};
  if (logged[slot][aim] != pct) {
    logged[slot][aim] = pct;
    if (aim) {
      REXLOG_INFO("[charcust] sim slot {} aim {}%: zero speed {:.4f}-{:.4f} time {} (game {:.4f}-{:.4f} {})", slot, pct,
                  pl::LoadF32(base, row + 4), pl::LoadF32(base, row + 8), base[row + 12] << 8 | base[row + 13],
                  std::bit_cast<float>(save.min_zero), std::bit_cast<float>(save.max_zero), save.zero_time);
    } else {
      REXLOG_INFO("[charcust] sim slot {} reaction {}%: shot delay {} (game {})", slot, pct, base[row], save.shoot_delay);
    }
  }

// ---- 4
  static int logged[sp::kSlots] = {};
  if (logged[slot] != pct) {  // TEMP_CHARCUST
    logged[slot] = pct;
    REXLOG_INFO("[charcust] sim slot {} run speed {}%: {:.2f} -> {:.2f}", slot, pct, speed, speed * pct / 100.0);
  }

// ---- 5
  // TEMP_CHARCUST: each change of what a group's checks see, so a test sees the traits
  // reach them (moved to the debug bank in the cleanup).
  static int logged[sp::kSlots][sp::kTraitCount + 1];
  static bool primed = false;
  if (!primed) {
    for (auto& row : logged)
      for (int& v : row) v = -1;
    primed = true;
  }
  const int key = (type << 8) | seen;
  if (logged[slot][group + 1] != key) {
    logged[slot][group + 1] = key;
    REXLOG_INFO("[charcust] sim slot {} trait group {}: type {} -> {}", slot, group, type, seen);
  }
