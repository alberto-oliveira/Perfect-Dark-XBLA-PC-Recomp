# The Toxious N5, the gas weapon

**Status:** finished 2026-12-29 (branch `gas-weapon`). "Gas" in the code. The sections below are in the order things happened: where they differ, the last one counts.


## Context

You want a weapon that throws a mine full of green, poisonous gas, and a weak shot that sets the gas on fire. The probes run on 2026-12-28 showed that the hard parts work: a cloud can hide name tags and blind simulants. This is the first weapon from that research, and the first with a Carrington Institute look.

**Your decisions**
- The mine sticks to walls and ceilings, and releases its gas soon after it sticks. The cloud's size is a setting.
- What ignites the gas is a setting.
- The gas poisons enemies only. The fire also hurts you.
- Two ammo supplies: mines, and pistol rounds for the weak shot.
- Model from scratch, Carrington Institute theme. You pick the name later.

## How it plays

| | 1st function: gas mine | 2nd function: igniter shot |
|---|---|---|
| Does | Flies in an arc, sticks to what it hits, hisses, then fills the place with green gas | A weak bullet that sets fire to any gas it passes through |
| Ammo | Its own | Pistol rounds |

**A cloud's life**
1. 0.5 s after it sticks, the mine opens. The gas grows to full size in 1.5 s.
2. It stays 12 s, then thins out over 2 s.
3. If lit, fire runs through it from the point that was hit, in about 0.3 s, and the gas is gone.

**Rules**
- **Hiding:** through the gas there are no name tags, the crosshair doesn't react, and simulants lose their target. Someone very near (150 units) can still be seen, so a fight inside is possible.
- **Poison:** a little damage twice a second while you are inside. Your own gas doesn't hurt you.
- **Fire:** damage to everyone inside except your teammates, you included. It is strongest in the middle, and weaker if the cloud is still growing or already thin. A burning cloud lights any cloud it touches.
- **Kills** go to whoever threw the mine, no matter who lit it.
- **Walls stop the gas:** it doesn't poison, burn or show through them. The cloud's shape is set when it opens, so a door opened later doesn't let it through.
- **Limit:** 2 clouds a player. One more makes the oldest thin out.
- A mine can't be shot to stop it.
- A mine that hits a person bounces off, then sticks to the next surface.

**Starting values:** `[host]` settings `pd_gas_*`, also in F8 (full health = 8)

| Setting | Start | Setting | Start |
|---|---|---|---|
| **Cloud radius** | **350 units** (100 to 800) | Fire damage, middle / edge | 6 / 3 |
| Opens after / grows in | 0.5 s / 1.5 s | Shot damage | 0.5 |
| Lasts / thins out | 12 s / 2 s | Clouds a player | 2 |
| Poison | 1 a second | Mines: clip / carried / pickup | 2 / 6 / 2 |
| Seen through gas within | 150 units | Rounds in the magazine | 8 |
| **Ignited by** | **0 any shot or blast**; 1 this weapon and blasts; 2 only this weapon | Time between mines | 0.8 s |

I chose "any shot" as the default: whoever stands in the gas has to choose between shooting and staying alive.

## The body: the SuperDragon

- **It already is this weapon:** a gun with a launcher under the barrel, two supplies, and **two reload animations**. I read both in the game's data: one changes the magazine, the other the launcher's own magazine. It also has an animation for changing function.
- No custom weapon uses this body yet.
- Our 1st function takes the launcher's supply and reload, and the 2nd the magazine's.
- The rules underneath stay the DY357's, as in our last guns.

**Fallback:** if two supplies don't work on a custom weapon, the shot becomes free with a wait between shots, and I tell you.

## The model

- **Carrington Institute:** clean off-white panels, brushed steel, deep blue accents and a small Institute marking. No wear, as you prefer. I compare it in the game with the Falcon 2 and the Institute's own rooms.
- **It explains itself:** a clear canister of glowing green gas under the barrel, and a slim barrel for the shot above it. The canister is nearly full or empty with the mines left.
- **Reloads:** in the launcher's, the hand takes out the empty canister and puts in a full one. In the other, a normal white magazine. I log every joint first, build the shape around the hand's path, and check the key frames before any texture.
- **The mine:** a small white and steel disc with a green window and three feet. The window blinks before it opens, and a vent glows while the gas comes out.
- Shape first, then at least two texture rounds judged in the game. It also gets a model for other players' hands and for pickups.

## How it works

- **The mine and cloud are ours, not game objects,** as the Pulsar's orb and the Arclight's emitters. Every PC moves the mine by the same rules. The thrower's PC (the host for simulants) decides where it sticks and when it lights, and sends that with the exact place, a seed and a start time.
- **The cloud is about 40 puffs.** Each is placed from the mine in a direction given by the seed, and stops at walls. The same puffs are used for drawing, hiding, poison and fire, so what you see is what counts.
- **Drawing is ours too,** with a green puff texture. The game's own smoke can't be coloured for one cloud alone. Inside the gas, a green haze covers the view.
- **Damage:** each PC hurts the fighters it runs. The game's explosion is only there for the look and sound, because only six fit at once.
- **Ignition:** the shooter's PC checks its shots against the puffs. Blasts are caught where every explosion starts.

| For | Reused (`src/main.cpp` unless named) |
|---|---|
| Hiding, blinding | Probe hook 0x821184E8 (`src/pd_weapon_probes.h`), turned into the real thing |
| Crosshair | New hook at 0x8218B460: read in the code, **not tried** |
| Flight, walls, launch, bounce off people | `pd::pulsar::Step` and `BounceOff`, `PulsarWall`, `PdPulsarLaunch` as patterns |
| Shots and blasts | `PdPulsarNoteShot`, `PdPulsarNoteBotShot`, hook 0x8214A0A0 (`PdHookDroneExplosion`) |
| Damage, credit, enemies | `PdRiposteHurt`, `SimsEnemies`, `PdDartWall` |
| Explosion | `PdPulsarExplode`, with a harmless row of its own |
| Drawing | `ShredDrawQuads`, `DrawRoomFor`, `DartBillboard`, `LatheShape`, `PhantomNearFade` |
| Weapon, ammo, rules, messages | `InstallFunctions`, `InstallAmmo`, `AddAmmoName`, `EachValue` (`src/pd_psg.h`), `src/pd_net_msg.h` |
| Model | `tools/models/gun_build.py`, `blender/gun_kit.py` (`clean`, `glass`, `lit`) |

**Files**
- **New:** `src/pd_gas.h`, `tools/models/make_gas.py`, `tools/models/blender/gas_model.py`, `docs/plans/gas.md`, scenarios `gas-*`.
- **Changed:** `src/main.cpp`, `src/perfect_dark_hooks.cpp`, `perfect_dark_config.toml`, `src/pd_custom_weapons.h`, `src/pd_weapon_settings.h`, `src/pd_weapon_tuning.h`, `src/pd_weapons.h` (crates), `src/pd_autopilot_weapons.h`, `tools/freeplay/*.py`, `packaging/`, `docs/handoff.md`, `docs/research/`, `TODO.md`.

**Numbers, checked in step 1:** weapon 0x39 (Door Decoder, solo only), menu index 63 (the Wraith Hands move to 64), files 0x2BC-0x2BF, textures 0xD9D and 0xDA6-0xDA8, mines' ammo type 0x17, message channel 18, rules key "GASM". The model number, explosion row and four texts are picked there.

## Steps

Each step is committed and pushed after its scripted test passes.

| # | Step | Scripted test (copies) |
|---|---|---|
| 0 | **Commit the probe code** to `mechanics-research` and push. New branch `gas-weapon` from `dev`, with `mechanics-research` merged in: it needs the hook and the research. This plan goes to `docs/plans/gas.md` | Build |
| 1 | The weapon: SuperDragon body, two supplies, both reloads logged joint by joint, function change, crates and pickup | `gas-base` (2) |
| 2 | The mine: flight, sticking to floor, wall, slope, ceiling, door; bouncing off a player | `gas-mine` (3): same place on every PC |
| 3 | The cloud: puffs, walls, growth, haze inside; frame time | `gas-cloud` (2): screenshots from outside and inside, small and large, next to a wall |
| 4 | Hiding, crosshair, blinding, poison | `gas-poison` (3 + 1 simulant): each rule with and without gas; the thrower unhurt |
| 5 | Igniter shot, the three ignition settings, fire, cloud lighting cloud, credit | `gas-fire` (3): each setting; the thrower hurt; behind a wall unhurt |
| 6 | Sounds, flash, lights, F8 rows, host's rules reaching the others | `gas-rules` (2) |
| 7 | Model: shape, both reloads, textures, mine, others' hands, floor | Blender renders, `gas-model` (2) |
| 8 | Simulants throw mines and use the shot on gas with an enemy inside | `gas-sims` (2 + 2 simulants) |
| 9 | Free play with the new weapon, 6 matches | `tools/freeplay/run.py` (3) |
| 10 | `gas-handson`, run once by me, then **your hands-on** | |
| 11 | Your changes and the name; `TEMP_*` code, probes included, to `tools/debug-bank/`; docs; PR to `dev` | Build, `gas-poison`, `gas-fire` |

**Main risks**
- **Frame time:** large see-through puffs are costly from inside. Step 3 measures four clouds with the camera in one. If it is too slow, I use fewer and larger puffs, and fewer still far away.
- **"Any shot" with our own weapons:** some of them don't fire ordinary bullets. Step 5 goes through them one by one, and I list any that can't light the gas.
- **Teammates:** my tests have no team game, so that rule is checked only in the code.

**Debug code (`TEMP_GAS`):** `pd_temp_gas_log` (each mine, cloud, poison tick and ignition on every PC), `pd_temp_gas_at` (a cloud at a given point), `pd_temp_gas_hold` (a cloud that never ends).

## Verification

- I run everything myself: main clone, monitor 1, muted. I list the `perfect_dark` processes before each run, close only my own copies by process id, and ask if a main-clone copy is open that I didn't start.
- Example: `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario gas-fire -ExtraArgs pd_file_override`
- I compare the logs of all PCs and look at the screenshots. I can't judge sounds, feel or movement.

**Your hands-on, at the end:** `"tools\Build and Test.bat" -Copies 3 -Mute -Scenario gas-handson -ExtraArgs pd_file_override`

It needs 3 copies, but you can do it alone: the other two stand as targets. Felicity, no simulants, no Shields. Every custom slot is this weapon, with a Falcon 2 and a CMP150. With it I send the summary of files changed and why.

1. Without reading anything, fire both functions. Is it clear that the shot lights the gas?
2. Is the green right, and does the cloud hide enough, from outside and inside?
3. Size, duration and poison: try the F8 sliders.
4. The fire: strong enough, and fair when it hits you?
5. "Any shot" or only this weapon: which plays better?
6. The model, both reloads, the mine on walls and ceilings, and in another player's hands. Does it read as Carrington Institute?
7. Sounds, and smoothness with several clouds.
8. The name.

## Results so far (2026-12-28)

Steps 0 to 9 are done; the user's hands-on is next.

- Each rule passed its scripted test: hiding (tags, crosshair, simulants), poison, the three ignition settings, a cloud lighting another, the thrower's own burns, nobody hurt behind a door, credit for the kill, the host's rules on the client.
- What lights the gas ("any shot"): all bullets, the Laser, Shredder, Chronos, Stalker, Longshot, Charge Dart Rifle, Warden, Hydra; the flying shots of the Phantom, PSG, Pulsar and Scorpion; the Arclight's beams; blasts. Not: grenades, bolts and mines before they go off. The Drone's shots are in the code, untested.
- Simulants light their own cloud one second after an enemy is in it (`GasBotsIgnite`): the gas blinds them, so they never shoot through it by themselves.
- Free play: 11 matches with the weapon, no crash or freeze, 60 frames a second, also with 8 simulants and everybody throwing gas.
- Not tested: teammates.

## Second version, after the user's hands-on (2026-12-28)

The user: "a great 1st version". To change:

| # | What the user asked | How |
|---|---|---|
| 1 | The igniting shot looks and sounds like a plain bullet; a flare-like sound | A flare: a burning head with a trail of sparks, its own sound, a glow where it lands |
| 2 | The green a bit darker | The three shades of the gas |
| 3 | A player in the cloud tints the others' view too | The haze is kept for this PC's player only (the game draws for the other players as well) |
| 4 | The fire is strong but short; if any shot lights the gas, the fire should last, so that an enemy chooses between crossing the poison, and lighting it and waiting | After the burst the place burns for some seconds and hurts whoever is in it: two settings, how long and how much a second |
| 5 | Mines per player: a setting, 1 by default | `pd_gas_most`, now 1: one more and the oldest thins out |
| 6 | The burst is green fire, as the Phantom's cyan one | The game's 50 frames of fire turned green, for the blast and for our own flames |
| 7 | The mine's launch: a grenade launcher's sound and an effect, "everything is too naked" | Sound, smoke and gas at the muzzle, a kick, a trail behind the mine |
| 8 | The mine smaller, as the one on the gun | `MineShape` |
| 9 | The gun looks like a toy: flat green panels, flat white | No lamps; the body of painted metal, with more panels and screws |
| 10 | The canister lies along the gun, on a metal bar: the hand holds the bar, its top plugs into the gun, and tubes go from there to the front | Bar and canister are the reload's magazine; the tubes stay on the gun |
| 11 | The gun's end is a mine launcher: the next mine stands in it with its vent to the left, so that it points up when the gun is held flat | A mine on a joint of its own: gone with the shot, then the next one comes and is filled |

**Numbers chosen**

- The burst is now 4 damage in the middle and 2 at the edge (it was 6 and 3), for the fire that follows adds its own: 5 seconds, 3 damage a second. Settings: `pd_gas_burns`, `pd_gas_burn`. The rules' version is 2.
- The flare flies 115 units a frame of 1/60 s and burns 1.7 s where it lands. The bullet still hurts at once; the flare lights the gas as it touches it, so a far cloud goes up a moment after the shot.
- Sounds: the mine 0x8073 (the shared shot sound of the Devastator and the SuperDragon's launcher), the flare 0x8053 (the Rocket Launcher's) at 1.7 times the pitch (`ps_create`'s f1 is the pitch), the fire that burns on 0x0037 at 0.55.
- Green fire: 25 of the game's 50 pictures, each shown twice as long, in slots 0xDA9-0xDB6 and 0xD32-0xD3C (0xDB7 and up are loaded at start-up and can't be taken).
- Two joints are free outside one of the reloads: 41 moves the gas in the canister, 42 the mine in the launcher. For that the Igniter's magazine is one shape on joint 39, which follows joint 42 while the hand brings the new one.
- A flare at rest is drawn 35 units before the wall it hit: the wall that is drawn can bulge out of the flat one that stops shots.

**Checked by script:** `gas-flames`, `gas-model`, `gas-rules`, `gas-fire`, `gas-poison`, `gas-sims`, `gas-shots`; no crash. Not checked: teammates, the Drone lighting the gas, sounds.

## Third version, after the second hands-on (2026-12-29)

| # | What the user asked | How |
|---|---|---|
| 1 | The panels look like stickers: make them bevels | Hollows cut into the body (`recess` in `gas_model.py`), with louvres standing in them; a rail with teeth on top; softer rounding of the baked edges |
| 2 | One handle too many | The front grip is gone: the canister's own grip is the front one (three left) |
| 3 | The canister across the gun and across its grip, clear of the hand | It lies on top of that grip. The left arm (joints 17 to 32) is moved: 8 units back at rest, 4.2 forward while it changes the canister (`GasPoseGun`) |
| 4 | No ball of fire where the flare hits | The flare ends there; only its smoke stays |
| 5 | The fire: the N64's explosion, for this weapon only | One of the game's explosions that lasts as long as the place burns. Our own flames, before and after the burst, are gone |

**The N64's explosion.** The XBLA version cut the duration of every row of the explosion table (0x825CBC70, s16 at +0x1C) to a quarter; upstream v0.9.2 puts the N64's back (`TickExplosionDurations`, 45 instead of 11 for the SuperDragon grenade) and doubles the smoke pool. We change row 10 only, which is our own, so all other explosions stay as they are. Until its duration is over, the game puts a new ball of fire wherever one has died, up to 40. `PdGasShapeFire` moves each new ball into the burning gas, so the fire has the cloud's shape; the first ones are of all ages, so it is there at once.

- Versions 1 and 2 had set that duration to 0 by mistake: +0x1C was taken for a second damage radius.
- The game has six explosions at a time, and a burning cloud holds one of them for its five seconds.

**Checked by script (third version):** `gas-flames`, `gas-model`, `gas-rules`, `gas-fire`, `gas-poison`, `gas-sims`, `gas-shots`; no crash, 60 frames a second. In `gas-shots` the Swap Mine, Drone, Devastator, Demolition Bow and Rocket Launcher light nothing, as in version 2 (`gas-fire` shows that a rocket's blast does). Not checked: teammates, the Drone lighting the gas, sounds.

## Final version, after the third hands-on (2026-12-29)

The sections above name texture slots 0xDA6-0xDB6. Grid, Sewers, Villa and Chicago draw some of those, so they are now 0xF83 (puff), 0xF84 (mine) and 0xF85-0xF92 (fire), which nothing draws.

The user liked the model, the reloads, the flare and the fire. Changes:

- **Name:** Toxious N5.
- **New defaults** (the user's values): the cloud thins out in 1 s (was 2), the place burns for 2.5 s (was 5), and the Igniter and blasts light the gas (was any shot).
- **Poison:** nobody who has a Toxious in their hands is poisoned. Everyone else is, the thrower too, but not the thrower's teammates. This is a hidden property: no text in the game and no guide for players mentions it. The fire is as before.

**Checked by script:** `gas-poison` (without the gun both the thrower and an enemy lose 0.5 every half second, with it neither does), `gas-grid` (Grid looks as it should, and the gas and fire draw from their new slots). Free play on the cleaned build: 6 matches, 150 s with only this weapon and 8 simulants, then 5 mixed ones on Pipes, Ravine, Atrium, Area 52 and Villa: no crash, 60 frames a second, nothing found on this weapon. The debug code and all scenarios but `gas-handson` are in `tools/debug-bank/` (`gas.cpp`, `gas-scenarios/`).
