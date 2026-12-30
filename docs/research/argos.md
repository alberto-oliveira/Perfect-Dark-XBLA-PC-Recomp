# Argos R1: code research (branch `argos`, 2026-12-29)

A launcher that deploys a spider which attacks whoever looks at it. First thoughts: `next-weapons.md`, section 5.
Reading only: nothing here was run for this weapon. What was built, and where it differs: `docs/plans/argos.md`. (The launcher's
body became the Tranquilizer's, not the AR34's of section 7, and `PulsarExplosion` is now `ExplodeAt`.)

**The design it has to serve** (the user's decisions)
- A gun that launches the spider, not something thrown by hand. dataDyne. 2 spiders a player, a setting.
- 1st function: the spider burns whoever looks at it with a continuous laser.
- 2nd function: it runs at whoever looks at it, swerves when the crosshair gets near, stops about 1 s after they look away, and pounces when close. The blast hurts everyone near and poisons.
- Only enemies wake it. Whoever doesn't look can walk past it.

**How sure:** **[tested]** by an earlier mod, **[code]** read in the code, **[guess]** not checked.

## The questions, the riskiest first

| # | Question | Answer | |
|---|---|---|---|
| 1 | Can something of ours run over floors, slopes and stairs? | Yes, probably: step by step with `TestFindGround` | [guess], the parts are [tested] |
| 2 | Which PC moves it, so that it is in the same place for everyone? | The PC of whoever it chases | [guess], the parts are [tested] |
| 3 | Can the spider be drawn with moving legs? | Yes, as quads of ours; one drawing mode to try | [code] |
| 4 | How do we know who is looking? | Each PC knows its own player's view | [code] |
| 5 | Laser, blast, poison, shooting it | All exist | [tested] |
| 6 | Simulants | They can wake it, be hurt, and use the gun | [code] |
| 7 | Which body for the launcher? | The AR34's | [code] |
| 8 | Free numbers | Enough, without new tricks | [code] |

## 1. Running

**The design removes the hardest part.** The spider runs only while it is seen, so there is no wall between it and its target: it needs no way round corners. The simulants' waypoints aren't needed.

One step, 60 times a second, on one PC:
1. A point ahead, in the direction it runs.
2. The floor there: `TestFindGround` (`src/main.cpp`), asked from a little above the spider. It searches the rooms at the point, so it goes from one room to the next. Up to about 45 units higher is a step or a slope; much lower is a ledge, and it drops.
3. A clear line at body height from here to there, following the slope: `PulsarWall` (walls, doors, objects, glass). Not clear: it slides along, or turns.
4. No floor (a pit, the edge of a map): it doesn't go there.

Known limits:
- `TestFindGround` uses a radius of 30 and collision floors. On stairs the collision may be a ramp while steps are drawn, so the feet can sink in or float a little. [guess]
- Crates and railings can be seen over: it slides along them, and gives up after a moment without getting nearer.
- Someone looking from a balcony can't be reached. It runs until it is below them and waits.
- Lifts: not looked at.

**Probe A:** a point that runs after the host over Felicity's corridors, G5's stairs and Villa's slopes. Logged: height above the floor, times stuck, time per frame.

## 2. Who decides what

| What | Which PC | Why |
|---|---|---|
| Where it lands, when the oldest goes, its health | its owner's | as the Pulsar's orbs and the Toxious' mines [tested] |
| "I am looking at it" | the looker's (the host for a simulant) | only it knows the view exactly |
| Whom it attacks | its owner's: the first who looks | one answer when two look at once |
| The laser's damage | the victim's | looking away works at once, whatever the ping |
| Running, swerving, the pounce | **the PC of whoever it chases** | the swerve answers the crosshair, and that crosshair is exact only there. What they shoot at is where it really is |
| The explosion | its owner's, at the place it is told | the kill is the owner's [tested] |

- The owner's PC hands the spider over ("you run it, it is here") and gets it back when the chase ends. The runner's PC sends 10 places a second, as the Drone's owner does [tested], and the others glide between them.
- If whoever runs it dies or leaves, the owner's PC takes it back where it last was.
- To everyone but the one it chases, it is up to 0.1 s + ping behind. Shots at it count on the shooter's PC, as for the orbs.

**Probe B:** three copies; the three positions compared during a chase, and through a death and a player who leaves.

## 3. The spider's look

- `ShredDrawQuads` draws any textured quads in the world. The Pulsar's orb is about 130 of them, and several at once are no problem [tested]. So the spider is a small mesh of about 200 quads, made and textured in Blender, exported as a table. Each leg part gets its own turn, worked out in code: standing, walking, crouching, folded.
- Today's quads are drawn in the N64's see-through mode (`0x4049D8/0x1049D8`): they are hidden by the world but don't hide each other. Eight legs over a body would need sorting. The game's code also uses the solid mode (`0x442078/0x112078`, `sub_8224FEB8`), which should settle it. [code]
- The quads aren't lit by the room. In a dark room the spider would shine, so its colour has to follow the room's light. How bright a room is: not looked at.
- Further away: fewer quads. `DrawRoomFor` drops what doesn't fit instead of crashing [tested].

**Probe C:** two crossed boxes drawn in the solid mode. If it fails: parts sorted from back to front, as the orb's plates are [tested].

## 4. Looking

- Player: eye `player+7128`, view `player+7140`, on their own PC. Simulant: `aibot+176`, sideways only, on the host.
- Looking = within the angle of the middle of the view, in range, nothing between (`PdDroneSees`, tested both ways, glass included).
- **Zoom:** 15 degrees is a small part of the normal view, but far more than a scope shows. The angle must shrink with the zoom.
- Glass: one sees through it, the beam doesn't go through it. The same test for both means that glass protects.

## 5. The parts that exist [tested]

| Part | From |
|---|---|
| Launch, flight, sticking to floor, wall and ceiling | Toxious N5's mine (`pd_gas.h`), Pulsar |
| The beam and its buzz | the Charge Dart Rifle's coil (`DartStrip`, `PdDartCoilSounds`) |
| Damage, shield first, kill to the owner | `PdRiposteHurt` |
| A Warden's barrier | `PdRiposteStopsMessage` |
| A shot hits it | `PdPulsarNoteShot`, `PdPulsarNoteBotShot` |
| A blast hits it | hook 0x8214A0A0 (`PdHookDroneExplosion`) |
| The explosion | `PulsarExplosion`, with a row of our own |
| Poison, one tick a second, ends with death | the Charge Dart Rifle's `g_poisons` |
| Enemy or teammate | `SimsEnemies` |

The explosion hurts each player on their own PC. The poison is added there too, for those within its reach with a clear line.

## 6. Simulants

- **As victims:** they look where they aim, so a spider beside their target burns them, and they can't choose to look away. They wake a runner in the same way.
- **As users:** a launch towards where they aim, as with the Pulsar (`PdPulsarBotShot`).
- They won't shoot at spiders. Vanilla simulants ignore mines too.

## 7. The launcher's body

Rules underneath: the DY357's, as in our last guns [tested]. The body gives the hands and the reload. Read in the N64 source; the frames are to be confirmed on XBLA:

| Body | Reload | Fits? |
|---|---|---|
| **AR34** (0x11) | the old magazine is gone at frame 21, the new one is in the hand at 50, seated at 72 | **Best.** Two hands; a long gap in which the hand can bring a folded spider. None of our guns uses it |
| Dragon (0x0F) | the hand takes the magazine at 17 and it is back at 41 | Good, the fallback. Unused too |
| Laptop Gun (0x0E) | two magazines swapped between 40 and 85 | It has a deploying gun's body, but the hands sit close together |
| Devastator, Slayer, Rocket Launcher | | Taken by the Arclight, the Drone, the Scorpion and the Phantom |

## 8. Numbers

| What | Number |
|---|---|
| Weapon | 0x3A (AutoSurgeon, solo only): the next of the "best five" |
| Ammo type | 0x16 (only the Psychosis Gun uses it, solo) |
| Message channel | 20 |
| Rules key | "ARGO" |
| Function bit | the shared one |
| Files, model, textures, texts, explosion row | chosen in the plan's first step, textures with `slot_users.py` |

Unmerged branches: only `remote-turret` and `tower`; neither takes these.

## What the design should take from this

1. The runner's rule stays as it is: "only while seen" is also what makes it possible.
2. The laser's angle must follow the zoom, or a sniper is burned by a spider outside the scope.
3. A spider launched at a wall with the 2nd function drops to the floor first.
4. Simulants can't learn not to look. A setting for the laser's damage to them keeps that fair.
