# Weapons that share their ammo

Branch `shared-ammo` (from `dev`, 2027-01-01). All 13 ammo types that custom weapons can use were taken. Weapons that
carry about as much as each other now share one, which frees six: 0x10, 0x16, 0x18, 0x19, 0x1E and 0x20.

## The groups

| Ammo | Type | Weapons | Limit, clip included (before) | The limit's setting |
|---|---|---|---|---|
| Energy Cells | 0x1A | Charge Dart Rifle, Plasma Rifle, Hydra | 48, 44, 48 (the same) | `pd_dart_max_ammo` = 48 |
| Plasma Cores | 0x1B | PSG, Arclight MKII, Pulsar | 12, 12, 13 (9, 12, 12) | `pd_cores_max_ammo` = 13 |
| Canisters | 0x17 | Argos R1, Toxious N5's mines | 6, 7 (6, 6) | `pd_canisters_max_ammo` = 7 |
| Flux Cells | 0x11 | Chronos, CI Rogue | 21, 24 (30, 18) | `pd_flux_max_ammo` = 24 |
| Rockets | 0x08 | Rocket Launcher, Slayer, Phantom, Scorpion | Scorpion 5 (8) | the game's: 3 beside the clip |

## How it works

- `src/pd_ammo.h` has the types, the names and `SpareMost`; `PdSharedAmmoFrame` (`src/main.cpp`) sets each limit.
- The spare rounds are one number for the whole group, but the clips differ. The largest clip counts, so no gun carries
  more than the setting says.
- The three limits have new names, as a saved `mod_settings.toml` still holds the old ones with the old numbers.
- What a pickup or a crate gives is still each weapon's own setting. Chronos's crate is an ordinary one of 50 rounds, as
  before: it fills the supply, now for a CI Rogue too.

## Decisions (the user's, 2027-01-01)

- These five merges. The Scorpion may lose 3 rounds.
- Gemini, the Swap Mine and the Drone keep their own ammo: they are meant to be scarce.

## Tests

Scenario `shared-ammo` (tools/test-scripts/README.md). Results (2027-01-01), all passed:

- Limits on both PCs: 3 rockets, 18 Flux Cells, 5 Canisters, 36 Energy Cells, 9 Plasma Cores beside the clip.
- One supply from gun to gun, on both PCs: the clip goes back to the spares and the next gun loads from them; a shot takes
  one round from the whole group.
- Crates: 24 (Hydra), 4 (Pulsar), 2 (Argos R1), 6 (CI Rogue), 2 (Scorpion); Chronos's fills the supply.
- The pickup messages: "Picked up some Energy Cells / Plasma Cores / Canisters / Flux Cells."
- Simulants (`crates-sims`): they took eight crates of four weapons in a minute, never went past a limit, and loaded their guns from them.
- Not tested: the respawn shuffle, and changing the limits in F8.
