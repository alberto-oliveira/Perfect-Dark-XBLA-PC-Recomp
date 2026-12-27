# The Charge Dart Rifle (Turok 2) with a Shock Coil (Metroid Prime Hunters)

## Context

You want a second Turok 2 weapon after the Shredder: a rifle whose electric shot is charged through five levels, from a short stun to a kill. Its second function is the Shock Coil: a beam that ties you to a target, hurts it in ticks and turns each tick into shield for you. The look is ours to improve, and nearly everything must be a host setting.

It is a new weapon: nothing is replaced. It is online first and works for and against simulants.

## How it plays

### 1st function: Charge Shot
Hold to charge, release to fire. The shot hits at once, where the sight points.

| Level | Colour | Held for | Beams | Stun | Poison (1 tick/s) | Damage (full health = 8) | Cells | Extra |
|---|---|---|---|---|---|---|---|---|
| 1 | Orange | a tap | 2 | 1.5 s | - | - | 1 | - |
| 2 | Yellow | 1 s | 3 | 2.5 s | 3 x 0.25 | - | 2 | Short circuit |
| 3 | Red | 2.25 s | 4 | 3.5 s | 5 x 0.3 | - | 3 | Short circuit, Arc |
| 4 | Blue | 3.5 s | 5 | 4.5 s | 6 x 0.3 | 3 | 4 | Short circuit, Arc |
| 5 | Violet | 5 s | 6 | - | - | kills, shield or not | 6 | Death burst |

- **The charge** stops at the highest level the clip can pay for. A full charge can be held. Everyone sees and hears a rifle charging, so level 5 can be dodged or punished.
- **Lost charge:** dying, being stunned or switching weapon or function loses the charge and costs no cells.

**Stunned** (`pd_dart_stun_mode`, your "make it configurable"):

| Value | The victim can |
|---|---|
| 0 | do nothing |
| 1 (default) | turn the view, slowed; no walking, firing or switching |
| 2 | turn and fire; no walking |

- After a stun, 3 s of immunity to new stuns. Poison and damage still land.
- The victim sees a short countdown. Everyone sees sparks crawling over them in the level's colour.

**Blur:** levels 3 and 4 blur the victim's view, 4 more than 3 (`pd_dart_blur1` to `5`, 0-5000: 2000 and 4000). It fades in about 3 s and 6 s (`pd_dart_blur_time`). Players only: a simulant isn't made dizzy.

**Text by the ammo:** "Hold to Charge", then "Level 1" to "Level 5" in the level's colour while it charges.

**The extras you chose**, each with its own switch:
- **Short circuit (2+):** takes 2 points of shield (a full one is 8), switches a cloak off, and puts a burst of static on the victim's screen.
- **Arc (3+):** jumps to the closest other enemy within 500 units who isn't behind a wall, for a level 1 stun. One jump.
- **Death burst (5):** the victim's body lets off a violet ring. Everyone within 400 units gets a level 1 stun, the shooter too.

**Not built, for later:** disarm at level 4 (you left it out), a blackout of the room's lights, an electrified patch of floor, scrambled radar.

### 2nd function: Shock Coil
Hold the trigger with an enemy near the sight: the beam locks on and stays on while you keep them roughly in view.

| Rule | Default |
|---|---|
| Lock on | within 900 units and 12 degrees of the sight, no wall between |
| Breaks | past 1200 units, 25 degrees off, behind a wall for 0.3 s, or on release |
| Damage | 5 ticks a second: 0.2 each, growing to 0.5 over 3 s without a break |
| Shield for you | 50% of the damage done, up to 4 (half a shield) |
| Blur | each tick blurs the victim's view a little more (`pd_dart_coil_blur`, 200); it builds up while the coil holds |
| Cells | 1 every 2 ticks; none with no target (short arcs at the muzzle) |

Uninterrupted, it kills an unshielded player in about 4 s. The growing damage is how I remember the original; set the start and end values equal for a flat one.

**Ammo:** its own cells, a clip of 12, 48 carried at most, 24 in a pickup. All of it is configurable.

## The look

**The gun: worn industrial.** Not a copy of Turok's.
- **Kept from the reference:** the heavy angular front housing, ochre-yellow plates over dark metal, the open middle, the square rear block, the slanted grip.
- **New:** a slimmer body, and three copper coils with ceramic insulators where the red tubes are. The plates are chipped at the edges, with heat stains near the coils and a small warning marking.
- **The coils glow in the charge level's colour**, and pulse faster as it rises.
- **Texture:** made as the Shredder's was (`tools/models/blender/shredder_model.py`): four materials, wear and light baked in Cycles, 1024x1024. At least two rounds, compared with the SuperDragon and the Shredder.

**Base gun: the FarSight's body on a plain gun's rules.** It is the closest long, heavy, single-shot rifle, so its hold, recoil and reload suit this one. The DY357's rules stay underneath, so no wall-piercing or X-ray comes along. Step 1 tests this; the SuperDragon's body is the fallback.

**The reload: the gun swallows a ball of lightning.** The FarSight's reload has the hand bring an orb that the gun absorbs, so the model is designed around it:
- **The intake:** an open electrical socket exactly where the animation takes the orb in: a dark recess ringed by copper contacts and ceramic insulators, with a faint glow inside. It must look like part of the gun when idle too, not like a hole.
- **The orb becomes the energy cell:** a crackling pale blue ball in a small copper cage, in place of the FarSight's.
- **The absorption:** as the orb goes in, short arcs jump from the contacts to it, the socket flashes, and the glow runs along the three coils from the intake to the front. Then they settle to idle.
- **Order of work:** step 1 records the orb's path and the moment it disappears (which model part and joint it is, screenshots through the reload). The intake's place is fixed from that before any modelling, and the rest of the gun is shaped around it.
- If the arcs can't follow the orb, the flash and the coils' glow are timed to the reload instead.

**The shot:** thin jagged beams that twist round each other from the muzzle to the hit, change shape several times, and fade in about 0.35 s. Each is a white-hot core with a glow in the level's colour, ending in sparks and a small flash.

**The Shock Coil:** a thick, pale blue twisting beam that bends towards the target, with a green-white pulse running back to you on each tick that gives shield.

**Visual settings** (each player's own, F8): beams at each level, thickness, jaggedness, how long they last, how much the gun glows, the coil's colour. The five level colours are settings too.

## How it works (code)

| Piece | How | Already proven by |
|---|---|---|
| Charging | At 0x820F4190 the game hands the trigger to the gun. While you hold, the gun gets "not pressed" and we count. On release it gets one press and fires a normal shot | The "jam" probe (`tools/debug-bank/mechanics-probes/`) |
| Who was hit | The shooter's PC decides, from the hit it is about to send (`PdSlowHitSend` in `src/main.cpp`, as Gemini does) | Gemini, Chronos |
| Stun, poison, extras | One message names the victim and the level. The victim's own PC (the host for simulants) applies it | Gemini, Chronos |
| Poison and kill credit | `chr_damage_by_dizziness`, as in `PdSlowPoison` | Chronos |
| Damage, coil ticks | `chr_damage_by_laser`, as in `ShredDamage` | Shredder |
| Your shield | `chr_set_shield`, as in `PdSlowPlayerTick` | Chronos |
| Beams | `ShredDrawQuads`, with one white texture tinted to any colour | Shredder |
| Host rules, messages, ammo, F8 rows | The patterns of `src/pd_shredder.h` and `src/pd_gemini.h` | Both |
| **Stopping a player's walk without leaving them hanging in the air** | Movement input set to zero, so gravity goes on. Fallback: skip the walk step while on the ground | **New: probe** |
| **Own charge and hold-to-beam logic** | As above | **New: probe** |

**Files**
- New: `src/pd_dart.h` (rules, charge, stun, coil, messages), `tools/models/make_dart.py`, `tools/models/blender/dart_model.py`, scenarios in `tools/test-scripts/`.
- Changed: `src/main.cpp`, `src/perfect_dark_hooks.cpp`, `perfect_dark_config.toml`, `src/pd_custom_weapons.h`, `src/pd_weapon_settings.h`, `src/pd_net_msg.h` (channel list), `src/perfect_dark_app.h` (countdown), `packaging/modpack.txt`, `packaging/mod_settings.toml`.

**Numbers to use**, confirmed free in step 1:
- Weapon 0x48 (a solo key card), menu index 56. The Wraith Hands move to 57, as they must stay last. This takes 11 of the 13 function bits.
- Files 0x2C0-0x2C3, textures from 0xD84, message channel 10, rules key "DART".
- An ammo type, a model number and text ids: picked in step 1.

**Simulants:** they use both functions, with a random charge level and a real charging delay. The host runs their stun.

## Steps

Branch `charge-dart` from `dev`, in this clone. Each step is committed and pushed once its scripted test passes.

| # | Step | Test (copies) |
|---|---|---|
| 0 | Branch; plan to `docs/plans/charge-dart.md`; CLAUDE.md section | Build |
| 1 | **Probe: the base.** The weapon on the FarSight's body, own functions, ammo and free numbers. The reload frame by frame: the orb's part, its path, where and when it is absorbed | `dart-base` (2), screenshots through the reload |
| 2 | **Probe: the charge.** Levels by hold time, release fires once, cells, cancelling | `dart-charge` (2) |
| 3 | **Probe: the stun.** All three modes, in the air too, immunity, death and respawn while stunned | `dart-stun` (2) |
| 4 | Level effects: poison, damage, kill, host rules | `dart-levels` (2) |
| 5 | Extras: short circuit, arc, death burst | `dart-extras` (2 + 2 MeatSims, for the arc) |
| 6 | Beams, sparks, sounds, charge glow and sound seen by others | `dart-look` (2), screenshots |
| 7 | Shock Coil: lock, ticks, shield, breaks, beam on every PC | `dart-coil` (2) |
| 8 | Model and texture, starting from the intake; then the reload's arcs, flash and coil glow | Blender renders with the orb at several points of its path, then `dart-model` (2): the orb must go into the intake without passing through the body |
| 9 | Simulants using it | `dart-sims` (2, MeatSims) |
| 10 | F8 rows; every setting changed on the host reaches the client | `dart-rules` (2) |
| 11 | `dart-handson`, run once by me first, then **your hands-on** | |
| 12 | Fixes; debug code to `tools/debug-bank/charge-dart.cpp`; docs and handoff; PR to `dev` | Build, then `dart-levels` and `dart-coil` again |

**If a probe fails:** for step 1 I use the SuperDragon's body (an ordinary magazine reload, so no intake), and for step 2 the Mauler's own charge (it has five steps too). If no way of stopping a player works in step 3, I stop and tell you.

**Debug code** (`TEMP_DART`): `pd_temp_dart_log` (charge, hits, stuns, ticks, messages), `pd_temp_dart_level` (every shot at a fixed level), `pd_temp_dart_self` (stun yourself), `pd_temp_dart_beam` (hold a beam still for screenshots).

## Working rules on this PC

- I build, start and close the copies myself, without asking, and leave everything that needs you to step 11.
- Before each run I check for `perfect_dark` processes and close only my own copies.
- **This PC has 6 GB of RAM**, with about 0.5 GB free when I looked. So I test with 2 copies, build with 3 jobs, and never build while copies run. I try one 3-copy run at the end (what a bystander sees). If it doesn't fit, I'll say so, and that check waits for the main PC.
- Scenarios are kept short, and each wait has a time limit.
- `perfect_dark_manifest.toml`, `docs/research/mods-platform.md` and the submodules stay out of my commits.
- The model files are not in git. To play this on the main PC, copy the new override files there or run `make_dart.py`.

## Verification

Example: `"tools\Build and Test.bat" -Copies 2 -MuteAll -Scenario dart-levels -ExtraArgs pd_file_override`

I read both PCs' logs: level, stun length, poison ticks, damage, shield gained, kill credit, and the same beams on both. Screenshots cover the beams and the model. The countdown and the F8 panel don't show in screenshots, so those are for you.

**Your hands-on** (`dart-handson`, 2 copies, 3 if they fit, no simulants):
1. Charging: are the times right, and can you tell the level from the gun alone?
2. Each level's hit: does it feel rewarding, and do the beams read well?
3. Being stunned, in all three modes: which one is fair, and is 3 s of immunity enough?
4. Level 5: worth 5 s and 6 cells? Is the death burst fun or annoying?
5. Shock Coil: does the lock feel right, can the victim escape, is the shield too generous?
6. The model: in hand, held by the other player, as a pickup. The reload: does the orb look absorbed by the intake, and is it satisfying to watch?
7. Sounds (my copies are muted).

## Findings

**Step 1 (2026-12-25, passed).** Numbers: model 0x1B8, ammo type 0x1A, texts 0x4CE9 (name), 0x4CEA/0x4CEB (functions), 0x4CEE (cells).
The orb is the first-person model's part 0x28 (its own small mesh, node 0x150 of file 0x4CE). In the reload script it is
shown at frame 1, the sound plays at frame 72, the round is loaded at 76 and the orb is hidden at 82 (animation 0x3EB).
The left hand comes up from below and pushes it into the gun's LEFT flank, near the front of the body, about 0.6 s after it shows:
the intake goes there.

## Findings (2026-12-25)

All steps are done: the scripted tests pass, both hands-on tests were OK, the debug code is in `tools/debug-bank/charge-dart.cpp`, and the PR is #48.

- **The walk hook** goes on the call itself, 0x820F4498: a hook runs before the instruction at its address, and 0x820F4494 still sets r3. Stick turning is at movedata +160/+164, not only +112.
- **A level's damage is dealt by the victim's PC.** The game doubles a hit in the body and a hit message can't carry a kill, so the shot itself only touches (0.03).
- **The Shock Coil pushed its target** about 270 units in 2 s: the victim's PC works a push out of every hit, from where the attacker stands. `PdDartNoPush` clears it at 0x821276EC while that attacker's coil is on this player.
- **Two rifles made a pair** (the DY357 underneath can be held in both hands), so simulants fired twice at once. The weapon's WEAPONFLAG_DUALWIELD is cleared.
- **Anything drawn on the held gun must come after it**: the gun renderer returns at 0x820FC7B4 (`PdHookRenderOnGun`). By then the gun's matrices (hand+912) are in the GPU's format, so `DartNoteGun` keeps a copy from the pass before.
- **The reload**: the cell is joint 47; it is in the intake at mesh (4.4, 16.3, 19).
- **Settings**: 73 rows in F8; the 58 host ones all reach a joined PC, in the lobby and during a match (`dart-rules`).
- **Not tested**: a third PC watching (this PC has too little memory for 3 copies), and the sounds (copies are muted). The shot still has the FarSight's sound; the other sounds are Gemini's.

### After the first hands-on (2026-12-25)

"It looks fantastic", with four things to refine:

- **The left hand held nothing.** In the FarSight's hold it grips the lower left fin, a line from about (5, 5.2, 22) to (14.6, -5.6, 19) in the mesh. The rifle now has a side handle on that line.
- **The beams looked like one while strafing.** The shot's start stayed where it was fired, and the beams were pinched together there. This PC's own shot now starts at the gun's current muzzle. Seen along their length, beams must be sized for the eye: their spread grows with the distance up to 600 units, and their points are closer together near the muzzle (`dart-strafe`).
- **Too rusty and worn.** Clean glossy paint, bright copper, steel, two glowing tubes, bus bars and lit strips. A strong mirror setting (`SHINE`) greys the copper and the lights in the game: they stay at 30 or less.
- **The Shock Coil had no sound.** It is a looping sound (the Laser's stream, 0x65) at the owner's place, started and stopped by `PdDartCoilSounds` on every PC, and a shock when it locks on.
- **Others saw it held in one hand** (second hands-on, everything else approved). The weapon had copied the DY357's flag 0x8, one-handed: 0x820FA278 picks the pose from it, and the simulants' firing poses do too. Cleared. In the two-handed pose the left hand is further back than in the first-person view, so the third-person mesh has its handle there (`TP_HANDLE`).
- **The charge's light floated beside the holder** in the others' view: it was drawn at a guess in front of the chest. `PdDartSeenGun` now notes where the held rifle's muzzle is, right after chr_tick_child has posed the gun (0x821088A0: r27 chr, r31 object, r28 model; matrix at model+12, as the camera sees it). The light, others' shots and the coil start there; the guess is left for someone out of view (`dart-third`).
