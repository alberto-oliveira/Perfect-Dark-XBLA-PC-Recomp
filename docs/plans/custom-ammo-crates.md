# Custom ammo in ammo crates

Branch `custom-ammo-crates` (from `dev`, 2026-12-26). The Charge Dart Rifle, PSG, Arclight MKII, Scorpion and
Pulsar have ammo of their own and had no ammo crates. Now they have, as any other gun.

## Why they had none

- A crate (setup object type 20) has 19 slots, and the slot's number is the ammo type: types from 20 up have none.
  It can't grow: the next setup object follows it at once.
- Of types 1-19 only 16 and 17 are used by no multiplayer weapon; the Scorpion and Chronos have them.
- Our own code gave these weapons' table entries an amount of 0, which means "no crate" (also the Scorpion's).

## How it works

- A crate only holds the ammo of the weapon placed before it, so a custom weapon's crate **borrows slot 17**. The
  slot is filled as usual, and `Crate::own_type` (`src/pd_weapons.h`) says which ammo is really in it. The stage
  files have every slot of every crate empty, so nothing else is in it.
- A weapon asks for it with `kCrateAsPickup` as its table entry's first amount.
- Wherever the game turns a slot into an ammo type, a hook puts the real type in: the player's test and pickup, the
  simulants' test, pickup and search (`perfect_dark_config.toml`, "Custom ammo in crates").
- Online, each PC works it out from its own weapon list: no message. Everybody needs the same build.

## Decisions (the user's, 2026-12-26)

- Those five weapons only. Gemini, the Drone and the Swap Mine stay without crates: they are meant to be scarce.
- A crate gives what picking the weapon up gives, with the same settings (`pd_*_pickup_*`, the host's;
  `PdCustomPickupRounds`): 24 cells, 6 cells, 3 emitters, 2 packs, 4 orbs by default.

## Tests

Scenarios `crates` and `crates-sims` (tools/test-scripts/README.md), with the script commands `crates`, `ammo`,
`tp crate <n>` and `tp pickup <n>`.

Results (2026-12-26, all passed):

- Same crates on both PCs; none for the Drone; Chronos's and the Falcon 2's as before.
- Host and client: 24, 6, 3, 2 and 4 rounds. A player who is full leaves the crate.
- Respawn shuffle: the PSG's pickup came back as a Pulsar, and its two crates held orbs on both PCs.
- Simulants: ten crates taken in a minute, and the ammo went up and was used.

Found on the way, a bug of the game's own network code: what a joined player took out of the host's sight, crates and
weapon pickups, never came back. Fixed on branch `crate-respawn-fix` (main.cpp `PdRemotePickupTaken`).
