# CI Rogue: a gadget that turns the enemy's devices and guns against them

**Status:** finished, approved by the user in the game 2026-12-30 (started 2026-12-29, branch `hijack`). "Hijack" in the code; the name is the user's.

## Context
The user wants to capture what the opponent leaves behind (mines, Laptop sentries, drones) and the opponent's weapon.
Research: `docs/research/hijack.md`.

**Your decisions**
- 1st function: a shot turns a device to your side where it stands, and makes an enemy's gun faulty.
- 2nd function: hold a beam to pull a device or an enemy's gun into yours; pull the trigger again to launch it.
- Every turned mine becomes a proximity mine. It goes off for **anyone**, you included.
- Crossbow bolts can't be captured: too small.
- The victim loses a snatched gun for good. One catch at a time.
- A launched gun hovers and fires for you.
- Carrington Institute look, on the **Cyclone's** body (the AR34 is "too boring").
- No review in Blender for this weapon: you judge the model in the hands-on.

## How it plays
| | 1st function: Turn | 2nd function: Snatch |
|---|---|---|
| On a mine | It becomes your proximity mine | Pulled off its place, then launched: it sticks and is your proximity mine |
| On a Laptop sentry or a Drone | Yours after 1.5 s | Pulled in, then launched: yours |
| On a Pulsar orb, Arclight emitter, Toxious mine | Yours | Not in this version |
| On an Argos R1's spider | Yours: it goes to sleep, then wakes for whoever looks at it, its first owner too | Pulled in, then launched: yours, still a Watcher or a Hunter |
| On an enemy | Their gun is faulty for 30 s: about every 3 s it jams, or goes off by itself, for 1 s | One of the game's own guns jams while the beam holds, then leaves their hands. Launched, it hovers and fires at your enemies |
| Ammo | 1 cell | 1 cell a catch; launching is free |

**Rules**
- Teammates and their devices are never affected. Your own device can be snatched, to move it.
- Walls and glass stop both functions. A raised Warden barrier protects its holder's gun, not a device behind it.
- A pull takes 0.5 s for a device and 1 s for a gun. Losing sight of the target, going out of range, or the victim changing weapon starts it again.
- The game keeps one place a player for a Laptop sentry **or** a Drone. Launching either replaces the one you have out.
  A turned one stays in its first owner's place: when they put out another, the turned one goes.
- A hovering gun lasts until its clip is empty, 15 s have passed, or it is shot down. One a player.
- Fists and custom weapons can't be snatched (hovering, they could only fire plain bullets), but any gun can be made faulty. Custom devices that stand somewhere, as a Swap Mine or a Drone, can be snatched.
- The fault stays with the gun: another gun works. A second hit only makes it last longer. A simulant's faulty gun only jams. Mines and grenades in the victim's hand are launched, they don't hover.
- What you hold is lost when you die. Changing weapon keeps it.
- Kills go to the thief.
- A spider can be taken while it sleeps, wakes, burns or runs, not once it crouches to leap. After a turn nobody wakes it for as long as a turned sentry waits.
  It counts as one of the thief's (`pd_argos_most`, 2): over that, their oldest folds up.
- When a player leaves the match, everything they own from the custom weapons goes, turned devices too. What others turned from them stays.

**What the thief sees:** the gun's lights are blue in Turn and amber in Snatch. With Snatch ready, brackets and a name mark everything in reach and in sight that can be taken; a dim red cross marks a gun that can't.
**What people see:** a turned device gets a small blue light, so anyone can tell. The victim sees the beam and hears it. The thief sees on the gun what is caught.
**Counterplay:** break the line, change weapon, shoot the hovering gun.
**Alone against one enemy:** jam or snatch their gun, then launch it at them.

**Known weak spot:** a proximity mine already goes off for anyone, so turning one changes only its light and who gets the kill.

**Starting values:** `[host]` settings `pd_hijack_*`, also in F8 (full health = 8)

| Setting | Start | Setting | Start |
|---|---|---|---|
| Range, Turn / Snatch | 2500 / 1200 units | Hovering gun: time / health | 15 s / 4 |
| Pull, device / gun | 0.5 / 1.0 s | Hovering gun: damage | 60 % of the gun's |
| Faulty gun: lasts / glitch every / glitch lasts | 30 / 3 / 1 s | Hovering gun: range | 2000 units |
| Turned sentry waits | 1.5 s | Cells: clip / carried / pickup | 6 / 18 / 6 |
| Turned mine arms after | 1.5 s | Launch speed | 1500 units a second |

## The skeleton and the placeholder
The Cyclone's body (0x0B), with the DY357's rules underneath and a trigger of ours, as our last guns. No custom weapon uses this body.
Its own model is the placeholder. Its magazine and left hand are hidden outside the reload and shown from its first frame.
**Depends on the model:** where the beam starts, the picture of the catch, the lights.
**Fallback:** the Dragon's body.

## The model
Carrington Institute, kept darker and cleaner than the Toxious N5: brushed steel, a few off-white plates, one deep blue light.
Signature shape: an open claw of three prongs at the front that holds what was caught. The cell goes in from above, where the Cyclone takes its magazine.
It must not be mistaken for a Cyclone from the side.

## How it works
| Decided | By |
|---|---|
| What is aimed at | the thief's PC (the host for simulants) |
| Whether a device can still be taken | its owner's PC, once |
| Taking or jamming a gun | the victim's PC (the host for simulants) |
| The hovering gun | the thief's PC; the others draw it |

- **Turned mine:** on every PC the object gets the new owner, the proximity mine's number (33) and a new fuse. The game does the rest.
- **Launched mine or sentry:** the thief's PC calls the maker `sub_821709E8` and takes a new sync id; the others call the replay `sub_82170F28` with it.
- **Hovering gun:** a free weapon object (`sub_8221E980`) with the gun's own model, placed as the Drone. Its shots are ours.

**Files:** new `src/pd_hijack.h`, `tools/models/make_hijack.py`, `tools/models/blender/hijack_model.py`, scenarios `hijack-*`, `docs/plans/hijack-autopilot.md`; changed: the list in the skill's build checklist.
**Numbers:** weapon 0x3B, menu index 65, ammo type 0x20, channel 21, rules key "HIJK", the shared function bit. Files, model, textures and texts are picked in step 1.

## Steps
Each step is committed once its scripted test passes.

| # | Step | Scripted test (copies) |
|---|---|---|
| 1 | The weapon on the placeholder: draw, fire, reload, function change, pickup, crates | `hijack-base` (2) |
| 2 | Probe A: a hovering gun object, a vanilla and a custom one, with many dropped guns around | `hijack-hover` (2) |
| 3 | Probe B: a mine and a sentry launched by someone without them; the blast removes every copy | `hijack-launch` (3) |
| 4 | Turn: the three mines, the Swap Mine, sentry, Drone, orbs, emitters, gas mines; not an own or a teammate's | `hijack-turn` (3) |
| 5 | Misfire and jam, on a player and a simulant | `hijack-jam` (2 + 1 simulant) |
| 6 | Snatch and launch: devices, then guns; let go too soon, weapon change, both PCs at once | `hijack-snatch` (3), a simulant's gun in `hijack-jam` |
| 7 | The hovering gun fights, is shot down, ends | `hijack-gun` (3) |
| 8 | Effects, sounds, texts, lights | screenshots |
| 9 | Simulants use the 1st function | `hijack-sims` (2 + 2 simulants) |
| 10 | The host's rules on the others | in `hijack-turn` (a rule is changed during the match) |
| M | Model: shape, textures, into the game, in parallel | my renders, `hijack-base` (2) |
| 11 | `hijack-handson`, run by me, then **your hands-on** | |

**Main risks**
- The hovering object doesn't draw or is reused by the game (step 2). Fallback: one generic shape drawn by us.
- Copies of a launched mine don't match (step 3). Fallback: a point of ours that becomes the object where it lands.
- A Drone that changes owner has two brains or none (step 4). Fallback: Drones can only be snatched.

**Debug code:** removed, kept in `tools/debug-bank/hijack.cpp`; the scenarios of the steps are in `tools/debug-bank/hijack-scenarios/`.

## Your rounds
**2026-12-30, the first:** you like it; more an annoying gun than a killer, which is fun in itself. Shots, sounds and reload are fine.

| You asked | Done |
|---|---|
| The three prongs are too long | 40 % shorter, and the claw opens less wide |
| The back over the grip looks weird | It ended in a beak: now a full rounded heel with an end plate, vents and a ring of light |
| Accents that differ by function | Turn blue, Snatch amber: a second texture (0xF99), the beam, the catch and the hovering gun. In other players' hands the gun stays blue |
| An enemy's gun: longer, but less often; it jams or it shoots on its own | Faulty for 30 s, a glitch about every 3 s that lasts 1 s, either one at random. All three are in F8 |
| Show what can be snatched | Brackets and a name on every target, a cross on what can't be taken |
| No snatching of custom weapons | Only the game's own guns, from the Falcon 2 to the Remote Mine |

**2026-12-30, the second (first remarks):**

| You saw | Found |
|---|---|
| Picking up a Hijack also gives an ECM Mine | A bug: its ammo type is the ECM Mine's, and the game gives the weapon with that ammo. Fixed (`PdHookAmmoWithoutWeapon`), also for the Thunder Fence, which brought weapon 0x57. `hijack-base` checks both |
| The CMP150's flash is more orange than the Falcon's | So it is in the game itself: they have different pictures, and no mod replaces them |
| 30 fps while walking with Snatch | Not reproduced. Finding the marks takes at most 0.024 ms a frame on average, and the test ran at 60 fps with them on. In your session all three copies slowed at the same moment, just before the other session's Blender saved a bake |

Approved: the brackets, the claws and the back, the glitches (30 s, about every 3 s). The CMP150's flash is as in the original game (checked by the user). The frame rate looked good when the user checked it again. The name is theirs: CI Rogue.

## Verification
Main clone, monitor 1: `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario hijack-<name> -ExtraArgs pd_file_override`. Sounds and feel can't be judged by script.
Kept: `hijack-base` (the gun, its pickup), `hijack-rules` (Turn, Snatch and launch, without debug code), `hijack-handson`.
**Tested later** (branch `rogue-spiders`, 2026-12-30): spiders, teammates, the thief's death, the Warden, leavers, free play, stress. Results and what is still untested: `docs/plans/hijack-autopilot.md`.
**A turned spider's look** (its blue light) was only seen in pictures, not judged by the user yet.
