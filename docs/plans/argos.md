# Argos R1: a launcher whose spiders attack whoever looks at them

**Status:** finished 2026-12-30 (branch `argos`). The sections below are in the order things happened: where they differ, the last one counts. The final numbers are at the end.

## Context

You want a trap that attacks when it is looked at. No other weapon of ours uses the victim's eyes. To shoot the spider you have to look at it, and that is what wakes it. Research: `docs/research/argos.md`.

**Your decisions**
- A gun that deploys the spider, not something thrown by hand. dataDyne. Name: Argos R1.
- 1st function: a continuous laser at whoever looks.
- 2nd function: it runs at whoever looks, swerves from their crosshair, stops a moment after they look away, pounces, explodes and poisons.
- Only enemies wake it. The blast hurts everyone near, you included.
- 2 spiders a player, as a setting. Whoever doesn't look can walk past.

## How it plays

| | 1st function: Watcher | 2nd function: Hunter |
|---|---|---|
| Does | Sticks to floor, wall or ceiling, and burns whoever looks at it | Waits on the floor, and runs at whoever looks at it |
| Eye | Red | Green |
| Ammo | One spider | One spider, the same supply |
| Best at | Guarding your back, a door, a corridor | Breaking up a fight, chasing someone out |

"Watcher" and "Hunter" are working names for the functions.

**Looking** means that the spider is within 15 degrees of the middle of your view, in range, with no wall or glass between. With a scope the angle shrinks by as much as the view is zoomed.

**Watcher**
1. The eye opens and turns to you, with a rising sound and a thin beam that does nothing for 0.4 s.
2. Then it burns, more the longer you stare. Looking away stops it at once.
3. One target at a time: the first who looked.

**Hunter**
1. The eye opens and it stands up, 0.4 s.
2. It runs at you in short zigzags. When your crosshair gets close it swerves, then pauses for a moment: that is when to hit it.
3. It stops 1 s after you look away, and goes back to sleep where it is.
4. Within 250 units it crouches for 0.35 s, leaps and explodes. From the crouch on, looking away doesn't stop it.
5. The blast poisons the enemies it hits: one tick a second. There is no cloud.
6. Launched at a wall or a ceiling, it drops to the floor first. If it can't reach you, it gets as near as it can and waits.

**Both**
- Two hits destroy a spider, and any explosion does. A Hunter that is shot doesn't explode: shooting it in time is the reward.
- A third spider makes your oldest one fold up and disappear.
- They stay until destroyed, also after you die, as mines do. They go when you leave the match.
- Kills are the owner's. A shield takes the damage first, and a Warden's barrier stops the laser.
- Alone against one enemy it still works: put it near yourself, and aiming at you means looking at it.

**What people see:** the victim sees the eye open and hears it. A bystander sees the beam or the run. You see your own spiders with a dim eye.

**Starting values:** `[host]` settings `pd_argos_*`, also in F8 (full health = 8)

| Setting | Start | Setting | Start |
|---|---|---|---|
| Spiders a player | 2 | Run speed | 550 units a second (a player runs about 480) |
| Hits to destroy one | 2 | Stops after you look away | 1 s |
| Looking angle | 15 degrees | Swerves when the crosshair is within | 8 degrees |
| Laser range | 2000 units | Pause after a swerve | 0.25 s |
| Hunter's sight | 1500 units | Pounces within | 250 units |
| Warning before either attacks | 0.4 s | Blast damage / reach | 2 (was 4) / 220 units |
| Size of a spider | 80% (was 100) | Lasers in the blast / damage of each | 8 / 0.7 |
| Laser, at first / after 2 s | 1 / 2.5 a second (was 1.5 / 4) | Poison | 4 ticks of 0.4 |
| Laser against simulants | 50% | Clip / carried / pickup | 1 (was 2) / 6 / 2 |

The laser is weaker against simulants because they can't choose to look away.

## The skeleton and the placeholder

**Changed on 2026-12-29 to the Tranquilizer's body**: see "The launcher on the Tranquilizer" at the end. As first planned:

**The AR34's body**, with the DY357's rules underneath, as in our last guns. None of our weapons use it. In its reload the old magazine is gone at frame 21, the new one is in the hand at 50 and is seated at 72: time for the hand to bring in a folded spider.

- **Placeholder:** the AR34's own model. The spider starts as a plain box with an eye and stick legs.
- **Depends on the model:** where the spider leaves the gun, the spider seen in the gun, the eye's light, the reload's timing.
- **Fallback:** the Dragon's body, also unused.

## The model

**The launcher.** dataDyne: dark gunmetal, clean bevels, thin edges of light, no wear.
- **Signature:** an open cradle at the front that holds the next spider, folded, its eye looking ahead. The eye is red or green with the function, and dark when the gun is empty. Now and then it looks around.
- **Reload:** the hand pushes a folded spider up into the cradle from below, and its eye lights up.
- **Not like the AR34:** a short, heavy front and no long barrel. I compare the outlines before you see it.

**The spider.** About 35 units across: a low, smooth, dark shell, eight thin metal legs with two joints, one large camera eye with lids. Folded, it is a capsule that fits the cradle.

## How it works

- **The spiders are ours, not game objects**, as the Pulsar's orbs and the Toxious' mines: named by owner and number, the same on every PC.
- **Every PC knows only what its own player looks at**, and says so in a message.

| Decided | By |
|---|---|
| Landing, health, whom it attacks, the oldest one goes | the owner's PC (the host for simulants) |
| The laser's damage | the victim's PC, so looking away works at once |
| Running, swerving, pouncing | the PC of whoever it chases: only there is the crosshair exact. It sends 10 places a second, and the owner's PC takes over if that player dies or leaves |
| The explosion | the owner's PC, where the runner's PC says |

| For | Reused (`src/main.cpp` unless named) |
|---|---|
| Launch, flight, sticking | `src/pd_gas.h` `Step`, `PulsarWall`, `PdPulsarLaunch` as a pattern |
| Running | `TestFindGround`, `PulsarWall` |
| Looking | `PdDroneSees`, `ZoomFactor` (`src/pd_aim_sens.h`), `SimsEnemies` |
| Beam and buzz | `DartStrip`, `DartDraw`, `PdDartCoilSounds` as a pattern |
| Damage, barrier | `PdRiposteHurt`, `PdRiposteStopsMessage` |
| Poison | the Charge Dart Rifle's `g_poisons` as a pattern |
| Shots and blasts that hit it | `PdPulsarNoteShot`, `PdPulsarNoteBotShot`, `PdHookDroneExplosion` |
| Explosion | `PulsarExplosion`, with a row of its own |
| Weapon, ammo, rules, messages | `InstallFunctions`, `AddAmmoName`, `EachValue` (`src/pd_psg.h`), `src/pd_net_msg.h` |

**Files**
- **New:** `src/pd_argos.h`, `src/pd_argos_mesh.h` (the spider's shape, exported from Blender), `tools/models/make_argos.py`, `tools/models/blender/argos_model.py`, scenarios `argos-*`, `docs/plans/argos.md`, `docs/plans/argos-autopilot.md`.
- **Changed:** `src/main.cpp`, `src/perfect_dark_app.h`, `src/pd_custom_weapons.h`, `src/pd_weapon_settings.h`, `src/pd_weapons.h` (crates), `src/pd_net_msg.h` (channel list), `packaging/`, `docs/`, `TODO.md`. No new hook is expected.

**Numbers:** weapon 0x3A (AutoSurgeon, solo only), menu index 64 (the Wraith Hands move to 65), ammo type 0x16, message channel 20, rules key "ARGO", the shared function bit. Files, model number, textures (checked with `slot_users.py`), texts and explosion row are picked in step 1.

## Proven and new

| Piece | |
|---|---|
| Launch, sticking, beam, damage, poison, blast, being shot | tested by earlier weapons |
| Knowing who looks; the solid drawing mode; the AR34's reload | read in the code |
| Running over floors and stairs; one PC handing the spider to another | parts tested, the whole is new |

## Steps

**Mechanics, on the placeholder.** Each step is committed once its test passes.

| # | Step | Scripted test (copies) |
|---|---|---|
| 0 | This plan to `docs/plans/argos.md` | - |
| 1 | The weapon: AR34 body, ammo, reload, function change, pickup, crates | `argos-base` (2) |
| 2 | **Probes:** running after the host; boxes in the solid drawing mode | `argos-run` (2): Felicity, G5's stairs, Villa's slopes. Height above the floor, times stuck, frame time |
| 3 | Launch, sticking, the limit of two, being shot and blown up | `argos-stick` (3): same place on every PC |
| 4 | Looking: angle, range, wall, glass, zoom, teammates left out | `argos-look` (3): each with and without |
| 5 | Watcher: warning, beam, growing damage, one target, credit, shield, barrier | `argos-laser` (3) |
| 6 | Hunter: waking, zigzag, swerve, stopping, falling asleep, the PC that runs it changing | `argos-hunt` (3): compares the three positions; the chased player dies, and leaves |
| 7 | Pounce, blast, poison; shot in time it doesn't explode; the owner hurt too, but not poisoned | `argos-blast` (3) |
| 8 | Legs, eye, sounds, texts, F8 rows, the host's rules on the others | `argos-rules` (2), screenshots |
| 9 | Simulants as users and as victims, also one that shoots the host | `argos-sims` (2 + 2 simulants) |

**Model, in parallel**

| # | Step | Checked by |
|---|---|---|
| M1 | Shape of the launcher and the spider (folded, standing, running, crouching) | you, in Blender |
| M2 | Textures of both | you, in Blender |
| M3 | Into the game, and what depends on the model | script: `argos-model` (2) |

**Both done:** the hands-on, your changes, cleanup to `tools/debug-bank/`, docs, PR to `dev`.

**Main risks**

| Risk | Settled in | If it fails |
|---|---|---|
| Running looks wrong on stairs or gets stuck | 2 | Short hops from place to place, which need the floor only where it lands. If those fail too, I ask you |
| The spider jumps about when another PC takes over | 6 | The owner's PC always runs it, and the swerve answers the crosshair a little late |
| The solid drawing mode doesn't work | 2 | Parts sorted from back to front, as the Pulsar's orb |
| It shines in dark rooms | 8 | A darker skin, with only the eye bright |
| Staring is punished too hard in small arenas | hands-on | Angle, warning and damage are settings |

**Debug code (`TEMP_ARGOS`):** `pd_temp_argos_log` (looks, targets, hand-overs, damage on every PC), `pd_temp_argos_at` (a spider at a given point), `pd_temp_argos_hold` (a pose or beam that stays on for screenshots).

## Verification

- From the worktree: `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario argos-hunt -ExtraArgs pd_file_override`. The scripts pick the worktree's own copies and monitor 2.
- I run these myself, list the `perfect_dark` processes first, and leave the main clone's copies alone.
- I read the logs of all PCs and the screenshots. I can't judge sounds, feel or fairness.
- Teammates: checked in the code only, unless a scenario can set up teams.

**Your hands-on, at the end:** `"tools\Build and Test.bat" -Copies 3 -Mute -Scenario argos-handson -ExtraArgs pd_file_override`

Three copies on Felicity, no simulants, no Shields; every custom slot is the Argos, with a Falcon 2 and a CMP150. The clients launch spiders at the start, so you can be the victim alone.

1. The launcher in first person, in another player's hands and on the floor; its reload and change of function.
2. The spider: its shape, its walk, the eye.
3. Without reading anything: is it clear that looking wakes it, and what each function does?
4. As the victim: do you notice it in time? Is there a fair way out?
5. The swerve: clever, or annoying?
6. Numbers in F8, sounds, the names of the two functions.

**Left for the autopilot:** `docs/plans/argos-autopilot.md`, filled in while building: many spiders at once, ledges and pits, lifts, players leaving in the middle of a chase.

## Results so far

| Step | Scenario | Result |
|---|---|---|
| 1 | `argos-base` | pass |
| 2 | `argos-run`, `-run-g5`, `-run-villa` | pass: 12,000 to 15,600 units at about 550 a second, always on the floor |
| 3 | `argos-stick` | pass: two shots or any blast destroy it, a shot beside it doesn't, off a ceiling it falls |
| 4 | `argos-look` | pass; teammates checked in the code only |
| 5 | `argos-laser` | pass, also behind the Warden's barrier |
| 6 | `argos-hunt` | pass: it swerves, stops 1 s after they look away, and sleeps when they leave the match |
| 7 | `argos-blast` | pass: enemies are hurt and poisoned, the owner only hurt; walking past is safe |
| 8 | `argos-rules` | pass; the sounds can't be judged by script |
| 9 | `argos-sims` | pass: they use both functions, wake both kinds and are burnt. Hunters seldom reach them (1 to 2 blasts in 90 s, one poisoning): blast damage to a simulant is not seen yet |

**What changed on the way**
- The Warden's barrier is asked about the spider's place, not its owner's (`PdRiposteStopsMessage`, `at`).
- An explosion made by our code could hurt nobody where rooms overlap, as in Felicity's corridor: the game spreads it from the
  first room in the list. `PulsarExplosion` (now `ExplodeAt`) puts the room whose floor is below first. This also helps the Pulsar.
- A Hunter jumps down 120 units at most, unless its target is below: it can't climb out of a hole.

**The user on the shapes (2026-12-29)**

| Asked for | Done |
|---|---|
| Spider: good; balls of "energy" at the leg joints | a ball of light at each knee in the function's colour, dim asleep, bright awake |
| Launcher: too much like a gun, should be a device like the Drone's | redesigned: open sled, the spider held in four jointed arms, a ramp of lights, a canister of spares |
| Second launcher: not the drum with the spares; perhaps the wrong base weapon, a device should be held differently | the Tranquilizer's body, chosen by the user, with its capsule as a spider's egg: below |

## The launcher on the Tranquilizer

Shape v3, approved on 2026-12-29 ("looks interesting"), with one egg to a clip, so that every shot is followed by the hand putting in a new one. It is held in one hand, and a capsule goes in from above: here that is the spider's egg.

- **The egg:** a dark shell, the spider's eight legs folded over it with a ball of light at each knee, and an eye in the end
  that faces the player. In the game that end points almost straight at the player's eye, so the egg looks at them.
- **The ring** holds the egg, on a hinge. A reload tips it up, the left hand puts in a new egg, and it tips back.
- **In front** a gate of light and two fangs, jointed as the spider's legs. No barrel, no magazine.

Measured in the game (scenario `argos-hands`), in the mesh's units, seen from joint 33, which rests at (0, -2.5, 0):

| | Place |
|---|---|
| Player's eye | (10.3, 13.4, -32.1), looking along +z |
| Joint 36, the capsule in the gun | (0, 3.58, -1.91), its y axis (0, 0.47, -0.88); upright in a reload: (0, 4.70, 0.05) |
| Joint 37 | always at (0, 2.5, 10), turns with joint 36, has no part on it: the ring goes there, and our code must put it at joint 36 |

Reload: frame 1 the old capsule flies out (joint 35) and the hand shows a new one (joint 38); frame 39 it is in the gun.

In the game (`ArgosPoseGun`, `PdArgosGunRender`; scenario `argos-model`): a launched egg flies out through the gate and
leaves the ring empty; the eye and the balls of light shine in the function's colour, and the eye blinks and glances about.
A host's clip of more than one works too: the next egg grows in the ring.

The spiders' metal follows the light of the room they are in (`ArgosLight`): before, they shone white in dark places.

**All rule tests passed again on this body** (2026-12-29), and more was seen: a Hunter's blast hurts simulants too, and the
Pulsar's and the Toxious' explosions, which share changed code, still hurt (`argos-shared`). The Scorpion's hurt nobody in
Felicity's corridor: an older bug of its own, fixed after the first hands-on (below).

## The first hands-on (2026-12-30)

The spiders "look and behave great", the Hunter "works super well", the sounds are great, no notes on the launcher.

| Asked for | Done |
|---|---|
| Spiders a bit smaller | 80% of the model, and hit in the same measure: `pd_argos_size` |
| Laser thinner, like the Laser's stream | from up to 11 units to either side to about 2 with its glow; the game's stream is 1 |
| Laser weaker, it kills too quickly | 1 to 2.5 a second (was 1.5 to 4): about 3.6 s from full health to death, was 2.5 s |
| Something where the laser leaves the eye | it starts at the lens itself now (it began a little above it), in a flare that turns and flickers, as a cone of light that narrows to the laser, with rings running out along it. In the warning the rings close in on the eye instead |
| The Hunter's explosion like the Pulsar's, fewer lasers, no ricochet | the Pulsar's green flash and small explosion with 8 lasers (the Pulsar has 16) that end at the first wall: `pd_argos_shards`, `pd_argos_shard_damage` |
| Fix the Scorpion | its missiles use the same explosion function as the others (`ExplodeAt`), and hurt in Felicity's corridor |

About three of the 8 lasers hit whoever it leapt at, so a direct hit takes about 4 of 8 health (2 from the explosion, 0.7 for each
laser), then 1.6 more by poison. A laser that misses goes on to the next wall and can hit somebody further away; it hurts, but doesn't poison.

Pictures: scenario `argos-beam`. Also found and fixed: with a warning or a crouch longer than 1.5 s (only when raised in F8) the
owner's PC took the Hunter for abandoned and put it to sleep before it leapt (`argos-slow`).

## The looks, second round (2026-12-30)

| The user | Done |
|---|---|
| The spider's texture looks weird: bright and dark patches | The game reads a texture half a texel of the N64's small picture further on: 16 pixels on ours, so faces showed strips of their neighbours. Put right for solid things (`ShredDrawQuads`). The picture was also upside down, and the shell's pieces are now baked one by one, without black areas |
| The grip clips with the hand | The grip and the body above it follow the Tranquilizer's where the hand is |
| The spider is a bit plain: more metallic and reflective | Dark polished gunmetal with lighter plates, lit by a "showroom" of its own (`argos_spider_model.py`). Chosen from three, after trying a bright steel shell in the game |

An idea left out: reflections that move with the view.

"It looks perfect now", with one glitch: a spider launched from close to a wall was only seen from afar. A spider is left out for its
first five frames, so that it doesn't fill the screen, and its age stood still once it had landed. Walls and ceilings had it,
the floor only when nearer than one stands. Test: `argos-near`.

## Final numbers

Full health is 8. All are `[host]` settings, `pd_argos_*`.

| | Watcher | | Hunter |
|---|---|---|---|
| Range | 2000 | Sight | 1500 |
| Warning | 0.4 s | Warning, crouch | 0.4 s, 0.35 s |
| Laser | 1 a second, 2.5 after 2 s | Runs, pounces within | 550 a second, 250 |
| Against simulants | 50% | Blast | 2 within 220, and 8 lasers of 0.7 |
| | | Poison | 4 times 0.4 |

2 spiders a player, 2 hits each, 80% of the model's size. Clip 1, carries 6, a pickup gives 2.

**The CI Rogue** can turn or snatch a spider since branch `rogue-spiders`: `docs/plans/hijack.md`.

**Tested later by the autopilot** (teammates, long matches, players leaving, stress): [argos-autopilot.md](argos-autopilot.md).
**Never tested:** the metal in every arena's light.
