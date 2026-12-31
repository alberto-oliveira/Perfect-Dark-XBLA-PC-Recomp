# The Scorpion: a launcher that fires three seeking missiles

## Context

You want Turok 2's Scorpion as a custom weapon: one trigger pull fires three weak missiles, each seeking a different target when there are enough. With the other session's launcher it starts a family of area-of-effect weapons. The model is new, in dataDyne style.

Your decisions: the 2nd function is **Guided salvo**, the body is the **Rocket Launcher's**, and each missile has the Detonator's friends-release strength (**damage 0.3, reach 220**).

## How it plays

| | 1st function: Seeker salvo | 2nd function: Guided salvo |
|---|---|---|
| Aim | Chooses up to 3 enemies near the crosshair that you can see | All three follow the point under your crosshair until they hit |
| Flight | They fan out, then each curves to its own target | A tight group; you can walk and bend them round corners |
| Best at | Several enemies at once | One spot, hit hard |
| Cost | 1 pack | 1 pack |

- **Sharing out targets:** the enemy nearest the crosshair comes first. With 3 enemies, one missile each; with 2, the nearest gets two; with 1, all three. With none, they fly straight.
- **It explains itself:** while you hold the gun in the 1st function, a green bracket marks each enemy that would be chosen. Two brackets show two targets before you fire.
- **They can be dodged:** the turn rate is limited, walls stop them, and the flight sound and smoke warn the target. Teammates and cloaked players are never chosen.
- **Your own missiles can hurt you,** as rockets do.
- **Ammo:** its own packs, 2 in the gun and 6 carried. The two green cells on top are the packs left: each goes dark when used.
- **Simulants** use only the 1st function, by the same rules.

Starting values, all `[host]` settings (`pd_scorp_*`, also in F8):

| Setting | Start | Setting | Start |
|---|---|---|---|
| Missile damage / reach at once / full reach | 0.3 / 120 / 220 | Flight time at most | 5 s |
| Speed | 1300 units a second | Packs in the gun / carried / per pickup | 2 / 6 / 2 |
| Turn rate, seeking / guided | 120 / 200 degrees a second | Time between shots | 1 s |
| Seeking cone / range | 35 degrees / 3000 units | | |

## How it works

**Missiles of our own, not the game's rocket.** I read the homing rocket's code: it makes one networked rocket per shot, takes its single target from aim mode, and simulants fire through a different path. The PSG's orb and the Arclight's emitters already fly as points of our own, with messages, on every PC, so I use that way and copy only the game's steering idea (turn towards the target by a limited angle each frame).

- **Every PC moves its own copy** by the same rules. The shooter's PC (the host for simulants) chooses targets, finds walls and hits, and sends: *fired*, *position and direction* (about 10 times a second, plus the guided aim point), and *exploded*. Drift therefore never adds up.
- **The blast is a real game explosion,** made once on the shooter's PC, so damage, kill credit and the Warden's barrier work as they do now. It has its own row in the explosion table, as the Detonator's has (`pd_crossbow.h`, `kOwnType`).
- **Limit:** the game allows six explosions at once. If none is free, the missile waits up to 10 frames, then uses our own blast damage, as the Arclight's mines do.
- **Looks and sound:** a small missile of our own, an engine glow, a smoke ribbon, and the rocket's engine sound.

**Code that is reused** (`src/main.cpp` unless named): `PdPlayerAim`, `PdDartWall`, `RicoFindWall`, `FirstChr`, `SimsEnemies`, `PdDroneCloakHides`, `PdPhantomExplode` / `PdSwapExplode`, `PdRiposteHurt`, `PhantomRibbons`, `DartBeams`, `FenceNodeShape`; `InstallFunctions`, `InstallAmmo`, `AddAmmoName`, `Press` and the rules blob in `src/pd_psg.h`.

**Files**

| File | Change |
|---|---|
| `src/pd_scorpion.h` (new, header-only) | Rules, target sharing, steering, messages, trigger |
| `src/main.cpp` | Glue: tick, firing, blasts, drawing, simulants |
| `src/pd_custom_weapons.h` | Row in `kList` (before the Wraith Hands, shared function bit), `BotAs`, `BotPrimaryOnly` |
| `src/pd_weapon_settings.h`, `src/pd_weapon_tuning.h` | F8 rows, clip and fire rate |
| `src/perfect_dark_hooks.cpp`, `perfect_dark_config.toml` | Only if step 1 shows a check that lacks our number |
| `tools/models/make_scorpion.py`, `tools/models/blender/scorpion_model.py` (new), `packaging/modpack.txt` | Model |
| `docs/plans/scorpion.md`, `docs/handoff.md`, `docs/research/custom-weapons.md` | Plan, IDs, findings |

## Keeping clear of session 79c6f01d

It builds the Pulsar, an orb launcher on the RC-P120's body, in the worktree. The split both sessions agreed on:

| | Scorpion | Pulsar |
|---|---|---|
| Weapon number | 0x4C | 0x4E |
| Files | 0x2B0-0x2B3 | 0x2B4-0x2B7 |
| Texture slots | 0xD92-0xD97 | 0xD98-0xD9F |
| Message channel | 14 | 15 |
| Explosion row | 19 | 15 |
| Ammo type | 0x10 (homing rockets, unused) | 0x19 |
| Texts | 0x4CD0-0x4CD3 | 0x4CC4-0x4CC7 |
| Third-person model number | 0x1B0 | 0x1A7 |
| Rules blob | SCRP | PLSR |

- The `game` folder is shared by both checkouts, so I only add files with my own numbers there.
- Both weapons add a row at the same place in `kList`. Whichever PR is merged second takes `dev` in and moves its menu index up by one.
- I never touch the worktree, its clients or its copies.

## The model

**From the picture, kept:** the barrel split into an upper and a lower half with a gap between, the two green cells on top, the round plate and angular ring handle at the rear, green panels on grey metal.

**Changed to be a dataDyne gun:** dark gunmetal and brushed steel with clean bevels, thin lines of light on the edges, the green as lit glass and small panels, a dataDyne-style marking, and three visible missile tubes at the muzzle. The SuperDragon and the Rocket Launcher are my references in the game.

**Changed after the first hands-on:** the front is not two halves but **three prongs in a three-pointed star**, one up and two below, as Turok's. Each missile and its flash leave their own prong.

- **Moving parts:** the prongs go on the Rocket Launcher's two chamber sides, so the gun opens for the reload; the hand puts in a pack of three missiles where the rocket was (as the Phantom's capsule does).
- **Rules learned from earlier guns:** shape first, checked from the player's view and in the reload's key frames; darker and simpler beats more detail; no rust, no flat colours; low shine; bake at 2048 and shrink. Tools: `gun_kit.py` (`polished`, `lamp`) and `gun_build.py`.
- At least two texture rounds, compared in the game with the SuperDragon.

## Steps

Branch `scorpion` from `origin/dev`, in the main clone. Each step is committed and pushed after its scripted test passes.

| # | Step | Scripted test (copies) |
|---|---|---|
| 0 | ID split with the other session; branch; plan to `docs/plans/scorpion.md` | Build |
| 1 | Weapon in the registry: Rocket Launcher body on the DY357's rules (as the PSG does with the Reaper), own ammo, names, reload | `scorp-base` (2): fire, reload, pickup, dropped on disarm |
| 2 | One missile: flight, wall and body hits, blast, messages | `scorp-fly` (2): same path on both PCs, damage by distance, kill credit |
| 3 | Seeker salvo: choosing, sharing out, steering, brackets | `scorp-seek` (3): 1, 2 and no targets; behind a wall; a teammate; cloaked. `scorp-seek3` (3, plus 1 MeatSim) for three targets |
| 4 | Guided salvo | `scorp-guide` (3): round a corner, aim swung away, owner dies in flight |
| 5 | Missile, smoke, glow, sounds, muzzle flash; settings in F8 | `scorp-look` (2), screenshots; frame time with 3 players firing |
| 6 | Model: shape, reload, then texture rounds | Blender renders; `scorp-model` (2): in hand, reload, other player's view, on the floor |
| 7 | Simulants | `scorp-sims` (2, plus 2 NormalSims: needed here) |
| 8 | `scorp-handson`, run once by me, then **your hands-on** | |
| 9 | Your changes; cleanup (`TEMP_*` and scenarios to `tools/debug-bank/`); docs; PR to `dev` | Build, `scorp-seek` and `scorp-guide` again |

**If something fails:** in step 1, I keep the Rocket Launcher's own rules underneath, as the Phantom does. In step 2, if our own missiles can't be made to agree between PCs, I go back to the game's homing rocket fired three times. If neither works, I stop and tell you.

**Debug code (`TEMP_SCORP`):** `pd_temp_scorp_log` (each choice, position every few frames, hit and blast, on every PC). Now in `tools/debug-bank/scorpion.cpp`.

## Testing

- I start and stop the main clone's copies myself (monitor 1, muted). Before each run I list the running `perfect_dark` processes: if a main-clone copy is open that I didn't start, I wait and ask. I close only my own, by process id.
- Example: `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario scorp-seek -ExtraArgs pd_file_override`

**Your hands-on, at the end:** `"tools\Build and Test.bat" -Copies 3 -Mute -Scenario scorp-handson -ExtraArgs pd_file_override`

You can do it alone: the two other copies and one MeatSim are the three targets. Felicity, no Shields, every custom slot is the Scorpion, with a Falcon and a CMP150 as regular weapons. `scorp-handson-villa` is the same in the open.

1. Before reading anything, fire both functions. Do they explain themselves?
2. Seeker: are the brackets clear, do the missiles split as you expect, and can a running player dodge them?
3. Guided: does steering feel direct, and can you hit someone round a corner?
4. Strength: is 0.3 right for one missile, and for all three on one player?
5. Model: in hand, the reload, in another player's hands, on the floor. Does it read as the Scorpion and as dataDyne?
6. Sounds, smoke and smoothness when several salvos are in the air.

## Results (2026-12-26)

All steps done; the user approved it after two hands-ons ("very fun to use"; the prongs were their one request).

- **Strength:** one direct hit takes about 42% of a player's life, two 85%, three kill.
- **Checked by scripts:** both salvos, two targets and one; nobody sought behind a wall or cloaked; the reload, full and with one pack left; simulants, which fire and share out targets; 60 fps with several salvos in the air. The copies of a missile on two PCs were at most 45 units apart.
- **Not checked:** three different targets at once, a teammate in the cone (left out by the code), the shooter dying while they guide a salvo, dropping it when disarmed, the packs a pickup gives, the three-pronged model on the floor.
- **Scenarios:** the plan's `scorp-fly`, `scorp-seek3` and `scorp-guide` became part of `scorp-seek`. The development scenarios are in `tools/debug-bank/scorpion-scenarios/`.

**An older crash, found in a hands-on and fixed here:** leaving a match with simulants crashed both joined PCs (exe+0x2A194E). For about the first four frames of the next stage, the game's list of characters still holds the freed ones, whose prop pointers are garbage. `pd::chr::IsLiveChr` now reads a prop only if it lies in the game's own prop array (`IsProp`). `sims-leave` checks it.

**Known look (2026-12-31):** the lamps on the gun look a little odd in dark places. The user saw it and chose to leave it.
