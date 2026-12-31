# The beetle: code research (branch `beetle`, 2026-12-31)

A gun that sends out a flying beetle. You steer it with your view, it shoots at enemies near it, and it comes home as a laser.
Working name: Beetle. Reading only: nothing here was run for this weapon.

**The design it has to serve** (the user's decisions)
- **Steering:** hold the trigger and it flies to where you look. Hold the aim button and it comes back along your line of sight, still steered by the mouse. Let go of either: it hovers.
- **1st function:** let go of the trigger and it stays, shooting at enemies near it.
- **2nd function:** let go of the trigger and it goes home as a laser. A tap calls back one that is already out. Letting go of the aim button never sets off the laser.
- **The laser's path:** the shortest way someone could walk, squared into right-angle turns. Through doors, crates and glass, not through walls. It hurts every enemy on the way, once.
- **Changing weapon** brings the beetle home, without the laser.
- With no beetle out, the aim button aims as usual.
- One beetle out a player. Skedar look. Modelled as the Shrike was: version 1 goes into the game without a review.

**How sure:** **[tested]** by an earlier mod, **[code]** read in the code, **[guess]** not checked.

## The questions, the riskiest first

| # | Question | Answer | |
|---|---|---|---|
| 1 | Can we find a walkable way home and square it? | Yes: the arena's waypoints and the autopilot's A*, then corners tested against the walls | parts [tested], squaring [guess] |
| 2 | Can the aim button be ours while a beetle is out? | Yes, one new hook at 0x820F34A0 | [code] |
| 3 | Can it be steered without delay, and be in the same place for everyone? | Yes: its owner's PC flies it and sends its place 10 times a second, as the Drone's | [tested] parts |
| 4 | Does it stay out of walls? | The Drone's push out of walls, plus sliding along them | [tested], sliding [guess] |
| 5 | Shooting at enemies near it, being shot down | The Drone's and the Pulsar's code | [tested] |
| 6 | Its supply | No ammo type is free, so our code counts the beetles and shows the number as the clip. More come from picking the weapon up again | clip [tested] on branch `shrike`, pickup [code] |
| 7 | Which body? | The Mauler's | [code] |
| 8 | Simulants | The host flies theirs | [guess], as the PSG's orb |
| 9 | Free numbers | Enough | [code] |

## 1. The way home

**The net.** `pd::autopilot::Graph` (`src/pd_autopilot.h`) reads the points the simulants walk along, and `Route` finds the shortest way (A*). It has walked every arena in the free play matches
[tested]. Only `PdAutopilotTick` is limited to the test pipe, the reader isn't. It doesn't depend on simulants being in the match.

**From points to a city block**
1. The nearest point to the beetle and to its owner that they can see: as `Pilot::NodeNear`.
2. Each point is lifted to chest height.
3. Shortcuts: from where the path is, try the farthest point that one corner can reach. A corner has two forms, along x first or along z first; the one that keeps the last direction is tried first.
4. "Can reach" tests walls only (`PdSwapLineClear`, flags 0x20): doors (0x02) and objects (0x01) have flags of their own, so the laser goes through them by itself. Both ways round, because the game's line test misses walls from one side.
5. No corner fits (stairs, slanted corridors): the piece is halved and tried again, which gives small steps. After three halvings: a straight slanted piece.

**The cost:** some tens of line tests. Worked out at most four times a second while the 2nd function is chosen, never every frame. To be measured.

**No way found** (Villa's roofs have no points, a lift lies between): three straight legs, walls or not. The laser then hurts nobody behind a wall: each hit asks for a clear line from the path to the victim.

**Probe A:** routes between many places on Felicity, G5, Villa and the two custom maps: found or not, corners, longest line inside a wall, time taken.

## 2. The aim button

The player's input step `sub_820F2988` works out aim mode, and every path meets at **0x820F34A0**, where the game reads it back from `player+296` (1 = aiming). No hook is there.
- With a beetle out: note the value, then store 0. The game goes on as if the button were up: no zoom, no slow mouse, no crosshair that moves by itself.
- `pd_aim_sens.h` reads the same field, so the mouse keeps its normal speed.
- The game's "toggle" setting for aiming flips that field at each press (0x820F344C). Cleared every frame, it is 1 for one frame a press. So with that setting our code flips a switch of its own.
- Simulants press no buttons.

## 3. Flying

**One rule for both buttons:** the beetle flies to a point on the line of sight. With the trigger the point runs away from the eye, up to the surface under the crosshair (`ScorpAimPoint` [tested]). With the aim button it runs back, down to
about 150 units in front of the eye. So turning the view swings the beetle, and it never needs a look at the floor.

- Its speed and its turning are limited, so it curves instead of jumping.
- **Walls:** the way ahead is tested (`PdDroneWallDist`). The part of the step that goes into the wall is taken out, so it slides along it. `PdDroneKeepClear` pushes its sides out [tested].
- **Called back from behind a corner:** a straight line to the owner would press it against the wall. After half a second without getting nearer it follows the way of section 1 until it is in sight.
- Closed doors and glass stop it. The laser goes through both.
- **Online:** the owner's PC flies it, so steering has no delay. The others get its place 10 times a second and glide, as with the Drone [tested].

## 4. Shooting, and being shot

| Part | From |
|---|---|
| The nearest enemy in reach and in sight of the beetle, teammates and the cloaked left out | `PdDroneFindTarget`, `PdDroneSees` |
| Shots drawn as short streaks | the Drone's pulses |
| Damage, shield first, kill to the owner | `PdRiposteHurt` |
| A Warden's barrier | `PdRiposteStopsMessage` |
| Shots that hit it | `PdPulsarNoteShot`, `PdPulsarNoteBotShot` |
| Blasts that hit it | 0x8214A0A0, as the Argos' spiders |
| Its buzz, which follows it | `sub_82242028`, the looping sound of the Charge Dart Rifle's coil |

## 5. The laser

- The path is sent whole, in one message: up to about 14 corners fit (12 bytes each, 200 bytes are proven). A longer way is cut into two messages.
- Every PC draws it: first the thin warning line, then the head that runs along the path with the beam behind it (`DartBeams` [tested]). The corners must not look broken: `DartStrip` was made for soft curves [guess].
- The owner's PC decides who is hit, as the head passes: each enemy once (`PsgAway` measures the distance to a piece of the path [tested]).
- The path ends where the owner stood when it was called. If they walked on, the beetle flies the rest without hurting.

## 6. The supply: like mines, without an ammo type

All 33 ammo types are taken (the CI Rogue got the last free one). The Shrike solved this on its branch [tested there]: type 0 in the ammo definition, the flag "no reserve", and a clip that our code writes. The HUD shows only the clip.

The user wants it as with mines and grenades: carry a number, pick the weapon up again for more, no crates, none grow back. Read in the pickup code [code]:

| Question | Answer |
|---|---|
| Can it be picked up again while you carry it? | Yes, always. The test (`obj_test_for_pickup`, `sub_8221D290`) asks for the ammo type at 0x8221D494, and with type 0 it jumps straight to "yes" (0x8221D838) |
| Where do we add to the count? | In the pickup handler `sub_8221CAD8`. With type 0 it skips the game's own ammo part and lands at 0x8221D020, where `PdHookGasPickup` already is (r25 = the weapon object) |
| How does a full player leave it there? | A new hook at 0x8221D498: past the test, to 0x8221DAFC ("no") |
| The gun goes when none are left | `bgun_disarm` with r4 = 1, as the CI Rogue takes a gun [tested]; for a simulant `sub_820CAF98` |
| A trap | The Tracer Bug's number is refused when the object's timer (+98) isn't negative, as for a placed mine. The Shrike's number has the same test, and its pickups work. A dropped gun is to be tested |

**The alternative**, ammo types given out per match (`next-weapons.md`, section 7, step B), would change ten weapons for this one.

## 7. The body: the Mauler's

| Body | Joints that move or can be moved | Fits? |
|---|---|---|
| **Mauler** (6) | 33 the body, 34, 37 and 38 (two for magazines, which this gun has none of) | **Best.** Skedar, held in one hand, unused by our weapons. Three free joints: the beetle and its two wing cases |
| Laptop Gun (14) | 33, 34, 38 unfold when drawn; 35, 36, 42-45 | Many joints, but both hands sit close together |
| Dragon (15) | 33, 39, 40 | Two free joints only |
| Callisto (12) | 33, 35-42 | The fallback: eight free joints [tested], but the Hydra and the Shrike have it already |

- Files: first person 0x4CB (mesh 0xA2E), third person model 0xF7 = file 0x34A. Rules underneath: the DY357's, as in our last guns, with the Mauler's flags, minus 0x1000 (pairs).
- The magazines hang under switches that hide them. The new model goes into group 0 as a whole, with its parts on joints 34, 37 and 38 [guess: a joint whose own part is hidden still moves what hangs on it].
- `ArgosPoseGun` places joints by hand every frame [tested].

**Probe B:** the three joints moved by code on the Mauler's body.

## 8. Numbers

| What | Number |
|---|---|
| Weapon | 0x3E (the Tracer Bug's, solo only). The code that compares with it: aiming sway and pickups treat it as the Shrike's 0x3D, and the player's tick `sub_821807A0` takes weapons 0x3D-0x3F out of the inventory while no ammo is held for them [tested; hook 0x821808E0 `PdHookCustomGunStays`; the Shrike needs it too], and `sub_82172C20` ("needed for the mission", with the timed and remote mine), read here as harmless |
| Menu index | 66; the Shrike has 66 on its own branch, so whichever is merged second moves up by one |
| Files | 0x324-0x327 (character animation files of the first mission's scenes; the Shrike's 0x320-0x323 are of the same kind) |
| Textures | 0xF9F (gun), 0xFA0 (beetle): free by `slot_users.py` |
| Texts | 0x4C3C-0x4C3E (CamSpy, DrugSpy, BombSpy: solo only) |
| Third-person model | 0x1A6 (a "sensitive info" prop of one solo mission that is no arena of ours). 0x1A5, 0x1A9 and 0x1AA are props of arenas |
| Message channel | 23 |
| Rules key | "BEET" |
| Explosion row, ammo type | none |
| Function bit | the shared one |

## 9. Simulants

- **As users:** the host flies theirs: launched at the target, it hovers near them, and after a few seconds the simulant calls it home with the laser. The way is worked out for one simulant a frame.
- **As targets:** as for the Drone. They don't shoot at the beetle, as they don't at drones.

## What the design should take from this

1. No ammo type and no crates: a number of beetles, counted by our code, and more from picking the weapon up again.
2. The way home needs its own test in every arena before anything is built on it (probe A).
3. Glass and closed doors stop the beetle but not the laser. That is a rule players will notice, and a good one.
4. The CI Rogue can't take the beetle in the first version.
