# Shot spread of the custom weapons

Branch `weapon-spread` (from `shared-ammo`, 2027-01-01). Most custom weapons shot exactly at the sight. Those that are
ordinary guns now spread a little, each with a setting: the host's rule, 0-60 in F8.

| Weapon | Function | Before | Now | Setting |
|---|---|---|---|---|
| Shredder | Scatter | 0 | 4 | `pd_shred_split_spread` |
| Shredder | Ricochet | 0 | 2 | `pd_shred_spread` |
| Plasma Rifle | Plasma Blast | 0 | 4 | `pd_plasma_spread` |
| CI Rogue | Turn | 0 | 3 | `pd_hijack_spread` |
| Hydra | both | 0.5 | 3 | `pd_hydra_spread` |
| Charge Dart Rifle | Charge Shot | 0 | 2 | `pd_dart_spread` |
| Warden | Pulse Shot | 0.5 (in effect 0.125) | 1 | `pd_riposte_spread` |

For comparison: Falcon 2 1, MagSec 6, CMP150 9, Shotgun 30.

## How it works

- The number is the game's own: +0x20 (f32) of a weapon function. Each axis of a shot is off by up to 0.005 x that number, in
  the middle far more often than at the edge: on average about 0.11 degrees for each point. Crouching halves it, as for the
  game's guns; aiming changes nothing.
- Each weapon's header writes its rule into its function every frame, and the game does the rest.
- The CI Rogue and the Plasma Rifle don't fire through the game. `PdPlayerAim(..., spread)` in `src/main.cpp` asks the game
  for the direction of their shots with the spread, and without it for everything else (sights, steering).
- Warden: the K7's aim settings have a flag that makes the first bullet of a burst spread a quarter as far, and each of its
  shots counted as a first one. It has a copy of them without the flag (`InstallFunctions` in `src/pd_riposte.h`).
- The simulants' aim (sub_82171D10) reads the same number, for every gun: a shot of the CI Rogue or the Plasma Rifle follows the
  line of the simulant's own shot in the game. From the code, not measured.

## Decisions (the user's, 2027-01-01)

- Chronos stays at 0: slow, with a small clip. The Warden gets 1: slow, so very accurate.
- Pulsar: no change, its bounces are random enough. Arclight MKII: no change, one must be able to place it.
- The Hunter's 1st function shouldn't always hit: it already didn't (`pd_beetle_accuracy`, 75%; "Shots that hit" in F8).

## Tests

Scenario `spread` (now in `tools/debug-bank/weapon-spread-scenarios/`): two players fire each gun at a wall, the log says how far each shot went from the sight. Passed
(2027-01-01), on both PCs; average and largest, in degrees, host / client:

| Weapon | Spread | Average | Largest |
|---|---|---|---|
| MagSec | 6 | 0.59 / 0.98 | 1.33 / 1.79 |
| Scatter | 4 | 0.50 / 0.49 | 0.82 / 0.87 |
| Ricochet | 2 | 0.15 / 0.13 | 0.29 / 0.29 |
| Charge Shot | 2 | 0.28 / 0.27 | 0.48 / 0.53 |
| Pulse Shot | 1 | 0.13 / 0.11 | 0.27 / 0.29 |
| Chain Shot | 3 | 0.51 / 0.44 | 0.84 / 0.76 |
| Hydra Mark | 3 | 0.29 / 0.29 | 0.85 / 0.45 |
| Turn | 3 | 0.28 / 0.26 | 0.62 / 0.58 |
| Plasma Blast | 4 | 0.44 / 0.43 | 0.79 / 0.80 |
| Plasma Sniper | 0 | 0 / 0 | 0 / 0 |
| Scatter, set to 30 by the host during the match | 30 | 3.64 / 4.03 | 6.82 / 6.72 |

4 to 12 shots each (Pulse Shot 30), so the averages are rough. Not measured: crouching, simulants.

Hands-on (`spread-handson`, 2027-01-01): approved by the user.
