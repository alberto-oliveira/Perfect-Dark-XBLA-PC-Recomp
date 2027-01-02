# The Hunter ("Beetle" in the code): a gun whose beetle you fly with your view

**Status:** 2026-12-31, branch `beetle`: done, after five rounds of changes ("Round 1" to "Round 5" and "The end", below). The name is Hunter, in line with the Skedar's Mauler, Reaper and Slayer. "Beetle" was the working name and stays in the code, as "Hunt" does for the 1st function, now called Prowl; the older parts below still use both. Everything the user has seen is approved. Research: `docs/research/beetle.md`.

## Context
You like steering the Scorpion's Guided Salvo with the mouse, and want that as a weapon of its own: a flying beetle that you move, and that shoots at enemies by itself. None of our weapons lets you choose where a gun hovers. The Drone picks its own place, and the Scorpion's missiles end where they land.

**Your decisions**
- Hold the trigger: it flies out, steered by your view. Hold the aim button: it comes back.
- The 2nd function lets you look through its eyes: you turn, but don't move it, and shoot lasers (round 3). Until then it was Snapback, which brought the beetle home as a laser.
- Since round 1 it comes back along the way it came. Since round 2 it flies as the Guided Salvo does (round 1 tried right-angle turns).
- Changing weapon brings it home without the laser.
- Skedar look, palette left to me. Modelled as the Shrike was: version 1 goes into the game without a review first.
- **Supply like mines or grenades:** you carry a number of beetles, and picking up the weapon again gives more. No ammo crates, and none grow back.

## How it plays
| | 1st function: Prowl | 2nd function: Beetle Eyes |
|---|---|---|
| Trigger held | It flies ahead and turns towards your crosshair, as a Guided Salvo | The same |
| Trigger let go | It hovers there and shoots by itself | It hovers there, and you look through its eyes |
| A quick tap | Sends it out a short way; it hovers | The same, and you look through its eyes |
| Best at | Holding a corner while you fight on | Hitting someone round a corner, with aim |

**In both functions**
- **Steering:** as a missile of the Scorpion's Guided Salvo. It always flies ahead and turns towards the point under your crosshair, 200 degrees a second. That point is never nearer than the beetle itself, so a near wall doesn't pull it back: it slides along walls, swings round pillars and corners, and stays on your line of sight. However far you turn, it keeps its distance; only the aim button brings it nearer.
- **The aim button** winds it back along exactly the way it came. Let go and it hovers there. Wind it all the way and it lands on the gun; if you have moved on, it follows you home from there.
- With no beetle out, the aim button aims as usual.
- It shoots by itself at the nearest enemy that it can see and that is close to it, unless you look through it. On its way back it holds its fire; a setting lets it shoot there too.

**Beetle Eyes**
1. Let go of the trigger, and your view goes into the beetle. The picture is the Slayer's, with violet lines and a sight of its own, and you see the beetle's head and jaws in front of you.
2. The mouse looks around, in every direction. The beetle doesn't move.
3. The trigger shoots lasers from both eyes, at the sight. The first thing in their way stops them.
4. Your body stands still where it was, and can be hurt. You can see it from the beetle.
5. **Out again:** the aim button sends the beetle home. The function button (back to Prowl) leaves it hovering, and it shoots by itself again. Another gun in hand, your death or the beetle's end it too. You then look where you looked before.
6. **Cooldown:** the next view has to wait 3 s after the last one ended, with a new beetle too. A beetle that hovers before that shoots by itself, and a ring closes in on your crosshair. When it has closed, the view goes in.

**Rules**
- One beetle out a player. It is never loose: when you die, leave or lose the gun, it dies.
- **The supply:** a pickup gives 2, and you carry 6 at most, the one that is out included. A full player leaves the pickup on the floor. The gun shows how many you have.
- One that comes home is yours again. One that is destroyed is gone. With none left, the gun is gone too, until you pick up another. While your last one is out, the gun stays in your hands.
- When you die or are disarmed, all your beetles are lost. The dropped gun is a normal pickup of 2.
- Neither its shots nor its lasers hurt you or your teammates. It doesn't see cloaked players.
- Walls, closed doors and glass stop the beetle: it slides along them.
- Three hits destroy it, and so does any explosion. A Warden's barrier stops its shots and its lasers.
- Kills are yours. The CI Rogue can't take the beetle in this version.

**What people see:** a buzzing beetle with violet lights and short violet shots. Its eyes glow in an orchid tint, and flare when they shoot. When someone looks through it, it turns with their view, and two lasers come from its eyes at once.
**Counterplay:** shoot it down, or go for its owner, who stands still and sees nothing of what is around them.
**Alone against one enemy:** it peeks and shoots round corners for you.

**Starting values:** all `[host]` settings `pd_beetle_*`, also in F8 (full health = 8)
| Setting | Start | Setting | Start |
|---|---|---|---|
| Speed out / back | 900 / 1100 units a second | Eyes: laser damage | 1 |
| Farthest from you | 4000 units | Eyes: lasers a second | 2 |
| Turns | 200 degrees a second | Eyes: lines in the view (your own setting) | on |
| Shot damage / shots a second | 0.45 / 1.5 | Wait before the next launch | 0.8 s |
| Shots that hit | 75% | Beetles in a pickup | 2 |
| It shoots within | 600 units | Most you can carry | 6 |
| Hits to destroy it | 3 | Eyes: cooldown | 3 s |
| Shoots on the way back | off | | |

## The skeleton and the placeholder
**The Mauler's body** on the DY357's rules, as in our last guns. It is Skedar, held in one hand, and none of our weapons use it. Three of its joints are free for our code to move. The Mauler's own model is the placeholder in the hand; the flying beetle starts as a plain box.
**Depends on the model:** where the beetle leaves and lands, its wing cases, the lights on the gun.
**Fallback:** the Callisto's body with its eight free joints, proven by the Shrike.

## The model
- **The gun is a perch, not a gun with a barrel.** A short Skedar claw-grip ends in a cradle of two hooked claws, with the beetle sitting between them in full view.
- **Its state shows:** the beetle opens its wing cases and leaves; the cradle stays empty while it is out. If it is lost, the next one climbs out of the grip into the cradle and folds its wings.
- **Colours:** dark, polished Skedar slate. The beetle's shell has a scarab's sheen, running from violet to green-gold. The lights and the laser are violet, a redder one than the PSG's. No bone, no rust, no flat colour panels.
- **The flying beetle** is a mesh that our code draws, as the Argos' spider: open wing cases, blurred wings, tucked legs, two lights for eyes.
- **The way of working, as with the Shrike:** shape judged from my own renders, then the textures, straight into the game, and the review file opened in Blender with the hands-on. I use the Shrike's clean metal (`sleek()` on its branch).

## How it works
| Who decides | What |
|---|---|
| The owner's PC (the host for simulants) | Flies the beetle, so steering has no delay. Picks targets, works out the way home, decides the lasers' hits, counts the beetle's health |
| Every PC | Draws it, gliding between the places it is sent 10 times a second. Draws its shots and its lasers |
| The PC of whoever is hit | Deals the damage |

| For | Reused code (`src/main.cpp` unless named) |
|---|---|
| Trigger, orders, messages, rules | `src/pd_psg.h` as the pattern |
| The point under the crosshair | `ScorpAimPoint` |
| Keeping out of walls, sight, choosing a target | `PdDroneKeepClear`, `PdDroneWallDist`, `PdDroneSees`, `PdDroneFindTarget` as the pattern |
| The way home | `Graph::Route` in `src/pd_autopilot.h`, `PdSwapLineClear` with the walls' flag only |
| Hits, damage, the Warden | `PsgAway`, `PdRiposteHurt`, `PdRiposteStopsMessage` |
| Being shot, and explosions | `PdPulsarNoteShot`, `PdPulsarNoteBotShot`, the Argos' `PdArgosNoteBoom` |
| Drawing | `DartBeams`, `ShredDrawQuads`, `DrawRoomFor`; `ArgosPoseGun` for the joints |
| The count of beetles | our own, shown as the clip: the Shrike's `InstallAmmo` (branch `shrike`), `PdHookShredShells` |
| More from a pickup | the hook at 0x8221D020 (`PdHookGasPickup`) |
| The gun goes when none are left | the CI Rogue's way of taking a gun: `sub_8217FED0`, for simulants `sub_820CAF98` |

**Two new hooks**
- 0x820F34A0, in the player's input step, where the game has just worked out whether you aim. While a beetle is out, our code takes the button and the game doesn't see it.
- 0x8221D498, in the pickup test: a player who carries the most leaves the weapon on the floor.

**New files:** `src/pd_beetle.h` (rules, flight, messages), `src/pd_cityblock.h` (the squared path, usable by other weapons), `src/pd_beetle_mesh.h` (made by the model script), `tools/models/make_beetle.py`, `tools/models/blender/beetle_model.py`, scenarios.
**Changed:** `src/main.cpp`, `src/perfect_dark_hooks.cpp`, `perfect_dark_config.toml`, `src/pd_custom_weapons.h`, `src/pd_weapon_settings.h`, `src/pd_net_msg.h`, `src/perfect_dark_app.h`, `packaging/`, the docs.
**Numbers:** weapon 0x3E, menu index 66, files 0x324-0x327, textures 0xF9F (gun) and 0xFA0 (beetle), texts 0x4C3C-0x4C3E, channel 23, rules key "BEET", the shared function bit, a third-person model number to be picked in step 1.

**The Shrike** keeps its branch and its own numbers. Both weapons want menu index 66, so whichever is merged second moves up by one. Both also use the main clone's build folder: once I build the Beetle, playing the Shrike means switching to its branch and building again.

## Proven and new
| Piece | State |
|---|---|
| Following the crosshair; a thing of ours in the same place on every PC; targets, damage, being shot down | tested by earlier weapons |
| Finding a way through an arena | tested by the autopilot |
| A gun without an ammo type, its number shown as the clip | tested on the Shrike's branch |
| Taking a gun away without dropping it | tested by the CI Rogue |
| Taking the aim button; picking the gun up again for more beetles | read in the code |
| Squaring the way; sliding along walls; the Mauler's joints moved by code | new |

## Steps
**Mechanics, on the placeholder.** Each step is committed once its test passes.
| # | Step | Scripted test (copies) |
|---|---|---|
| 0 | Plan into `docs/plans/beetle.md`; the research corrected; the numbers checked | build |
| 1 | The weapon: draw, both functions, the count: first pickup, a second one, the most, none left, a dropped gun | `beetle-base` (2) |
| 2 | **Probe:** ways home between many places on Felicity, G5, Villa, Atrium and Spires | `beetle-ways` (1): found or not, corners, walls crossed, time taken |
| 3 | **Probe:** the aim button taken with a beetle out, normal without; hold and toggle settings | `beetle-aim` (2) |
| 4 | Flight: out, back, hover, landing, walls, doors, coming back from behind a corner | `beetle-fly` (3): the same place on every PC |
| 5 | Its shots; being shot down; the next one, and the last one lost | `beetle-rules` (3) |
| 6 | The laser: warning, corners, one hit each, doors and glass, a teammate, the Warden | `beetle-laser` (3) |
| 7 | The ends: death, weapon change, disarm, leaving | `beetle-ends` (3) |
| 8 | Simulants, using it and hit by it | `beetle-sims` (2, plus 2 simulants, needed here) |
| 9 | Sounds, effects, texts; the host's settings on the joined PCs | `beetle-rules` |

**Model, in parallel**
| # | Step | Checked by |
|---|---|---|
| A | Gun and beetle: shape, then textures, version 1 | my renders, beside the Mauler and the Slayer |
| B | Into the game: joints, wing cases, the next beetle climbing in, where it lands | `beetle-look` (2): in hand, in others' hands, on the floor, flying |
| C | The review file, and the hands-on | you, in the game and in Blender |

**Both done:** your hands-on, your changes, cleanup and docs, PR to `dev`.

**Main risks**
| Risk | Settled in | Fallback |
|---|---|---|
| The squared way looks messy on stairs or slanted corridors | step 2 | square it only on level ground, and follow the ramp on stairs |
| Working out the way costs frame time | step 2 | spread it over several frames |
| The beetle catches on door frames and corners | step 4 | it follows the way home's points round the corner |
| The Mauler's joints don't move what hangs on them | step B | the Callisto's body |

**Debug code (`TEMP_BEETLE`):** a log of each state, place and message on every PC, the ways drawn in the world, and a beetle that stays put for pictures.

## Verification
Scripted runs, muted, which I start and close myself: `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario beetle-eyes -ExtraArgs pd_file_override`. They can't judge feel, sounds or on-screen texts.

**Your hands-on, at the end:** `"tools\Build and Test.bat" -Copies 3 -Mute -Scenario beetle-handson -ExtraArgs pd_file_override`, on Felicity's main corridor. You can do it alone, with the other two copies as targets. Every custom slot is the Beetle, with a Falcon 2 and a CMP150, no shields and no simulants. The model is open in Blender.
1. The model: in your hand, in another player's, on the floor, and the beetle in flight.
2. Its animations: leaving, landing, the next one climbing in.
3. Before reading anything: is it clear what both functions do?
4. Does steering with trigger and aim feel right? Are the speeds?
5. Beetle Eyes: is it clear how to get in and out? Do you see enough? Is it fair to whoever is shot?
6. Shot damage, laser damage, 2 beetles a pickup and 6 at most: which F8 values feel right?
7. The sounds, and the name. Ideas: Beetle, Khepri, Scarab, Harrower.

**Left for the autopilot:** `docs/plans/beetle-autopilot.md`, written while building.

## How it was built (2026-12-31)
**Every rule has its script** (`beetle-*`: `beetle-aim` and `beetle-handson` in `tools/test-scripts/`, the others in `tools/debug-bank/beetle-scenarios/`), and all pass, on every PC of the match.

| Changed from the plan | Why |
|---|---|
| (Until round 1) A beetle that is pulled back and can't see its owner takes the laser's way, through doors too | Flying there on its own, it stuck to a corner of the wall |
| The laser's line stays until the beam has gone all along it | It vanished when the beam left, just when a victim needs it |
| (Until round 1) A teammate in the sight doesn't count as the place to fly to | One who walked by would pull the beetle back to them |
| `beetle-ways` and `beetle-aim` need 2 copies | A match needs two players |
| One hook more: 0x821808E0 (`PdHookCustomGunStays`) | The game takes weapons 0x3D-0x3F out of the inventory when their ammo type is empty |

**Measured:** the way home takes 0.2 to 1.2 ms to work out, 7 ms at worst (Spires). A way to walk was found for all places on Felicity and for 9 of 10 or more in the other arenas.

**Not tested by script:** how steering feels, the sounds, the texts on the screen, two beetles shooting each other's owners for minutes on end (the autopilot's part: `beetle-autopilot.md`).

## Round 1 (2026-12-31)
| You asked for | How it was done |
|---|---|
| The gun: less rounded, more Skedar details, such as the signs on the Slayer's sides | The same gun, cut in flat facets: the talons are straight pieces with hard edges. New on it: rows of signs like the Slayer's (one row glows), drilled discs, traces, and panes of violet glass on the talons |
| The beetle: angular, of stone, a diamond-shaped shell perhaps in two layers, larger jaws; the size is fine | Dark chipped stone. The shell is a cut diamond in two layers, with the light coming out between them. The jaws are as long as its head and shield together. Body and shell are as large as before |
| It should go round the corner, not come back, when the view turns | The direction of the view steers it, not the point under the crosshair. It turns by right angles, at the next opening |
| The line should attach to the front of the gun | It ends between the tips of the two claws, and follows them when you turn. The beetle leaves from there too |
| The line gets in front of the view; perhaps the same way back that it came | The laser runs back along the way it came. That starts at the gun, below the eye. When you have moved a little, the piece that joins it to the gun goes up or down first. Farther than 300 units it stays unconnected |
| A more grid-like movement in both functions | Yes, for flying, winding back and the laser. A switch in F8 ("Turns by right angles") makes it follow the view smoothly, to compare |

**Also changed:** simulants' beetles fly the squared way to their target, and their laser runs back along it. A beetle that comes home because its owner changed weapon still takes the shortest way, squared.

## Round 2 (2026-12-31)
| You said | What was done |
|---|---|
| The model is perfect | Version 2 is final |
| The movement feels off, not like the Scorpion's missiles | The grid is gone. The beetle uses the Guided Salvo's steering: the same turning speed, always flying, towards the point under the crosshair. One difference: that point is never nearer than the beetle |
| Snapback doesn't feel good and needs a new idea | Replaced in round 3 (its code: commit `a7ff3ff`) |

## Round 3 (2026-12-31)
| You said | What was done |
|---|---|
| The flight is perfect | Settled: Guided Salvo steering, 900 / 1100 units a second, 200 degrees a second |
| 2nd function, idea 1: it attaches to the nearest player, and explodes in lasers (no flames) when another enemy comes near, hurting both | Kept as an idea, if idea 2 doesn't work out |
| 2nd function, idea 2: you see through its eyes, turn without moving, and shoot lasers | Built as Beetle Eyes, your choice (below) |
| Dark places hardly darken the guns any more | Not the Beetle: "Stage looks" was on (Enhanced) on the main clone's host. A bug of that option, fixed in PR #82 |

**How Beetle Eyes works.** The camera, the player's own body in the picture and the hidden gun come from the shelved Remote Turret (branch `remote-turret`), the picture from the Slayer's (as the Phantom's ghost has it).
- **Hooks, new here:** 0x821005E0 (the camera's place), 0x821761F8 (no gun in that view), 0x820FD6C4 (one's own body is drawn). Shared: 0x820F4498 (the walk's input is empty), 0x8218BA40 and 0x82156A60 (the picture and its colours).
- **For others** the beetle has a third state, and its message says where its owner looks instead of how fast it flies.
- **Simulants** only use Hunt. Their beetle flies home after a while.
- **Tested by script** (`beetle-eyes`, 3 copies): in and out in every way above, the body that stays, hits round a corner, a teammate, a Warden, the beetle shot down, death.
- **If it isn't kept for the Beetle,** all of it can serve another weapon: a view from anywhere in the arena, with a gun there.

## Round 4 (2026-12-31)
| You said | What was done |
|---|---|
| Beetle Eyes: "the realization of the turret weapon that I wanted, and a much better and more interesting at that" | It stays |
| The lasers come out of nothing; two small shines instead of the big one, only when it shoots; eyes in another tint, the lasers from them | The big shine is gone. The lasers start at the two eyes and stay on them while the beetle moves and turns. The eyes glow a little in an orchid tint, and flare with a white heart for as long as the laser stands. Hunt's shots come from the eyes too, in turns |
| See its jaws in the 1st person view, and the lasers from the eyes there | The head and the jaws of the same model are drawn before the camera. They jolt with each shot |
| A small cooldown before the 1st person view | Misread as a wait before the view; round 5 replaced it |
| Slower fire in both modes | Half as fast: Hunt 1.5 a second (was 3), Beetle Eyes 2 (was 4). The damage of a shot is the same |

## Round 5 (2026-12-31)
| You said | What was done |
|---|---|
| The cooldown is meant for using Beetle Eyes again, so that it can't be spammed | 3 s from the end of a view to the next (F8: "Eyes: cooldown"), however the view ended. A ring that closes in on the crosshair shows it. The 0.6 s wait of round 4 is gone: the first view goes in at once |
| An option for the beetle's shots on its way back (aim button) | "Shoots on the way back" in F8, a setting of the host. On, as it was. Off, it also holds its fire when another gun in hand calls it home. Let go of the aim button and it hovers and shoots again |

## The end (2026-12-31)
| You said | What was done |
|---|---|
| The cooldown, the rate of fire, the jaws, the lasers from the eyes and the sounds are good | Final |
| No shooting on the way back by default | "Shoots on the way back" is off. On, it is as before |
| The name: Hunter, in line with the other Skedar weapons | Its 1st function was "Hunt", so that is now "Prowl" |
| The stress test: full matches, simulants and players all with beetles | First in the list of `beetle-autopilot.md` |

**After the cleanup** (debug code out, `dev` merged in): `beetle-aim`, `beetle-handson`, and `beetle-eyes`, `beetle-base`, `beetle-sims` without their debug lines, read from pictures. The full set ran just before it, on the same `dev`.

**The autopilot's tests** (2026-12-31): long and full matches, lag, a fourth player. Three bugs, fixed: [beetle-autopilot.md](beetle-autopilot.md), "Results".

**In others' hands** (2027-01-01): the grip hung behind the wrist, as the third-person model had been placed with the Hydra's numbers. Now the middle of the grip is where the Mauler's is (`blender/beetle_model.py`). Pictures: `beetle-held` in `tools/debug-bank/beetle-scenarios/`.

**Never tested:** a match in teams with Prowl's own shots; how Beetle Eyes looks in arenas other than Felicity.
