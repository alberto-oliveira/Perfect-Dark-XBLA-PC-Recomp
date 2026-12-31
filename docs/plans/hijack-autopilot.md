# CI Rogue ("Hijack" in the code): autopilot tests

**Status:** run 2026-12-30 with 3 copies on branch `rogue-spiders`; the results are right below. **Weapon:** 0x3B, menu index 65. The plan: [hijack.md](hijack.md).

## Results
**No crash of the game in 16 free-play matches** (the weapon was held for about 1700 s). Every catch and
every hovering gun was there on every PC in the match, and faulty guns differed by one at most. There were only 9 catches and 6
hovering guns, though: the autopilot turns well, but seldom holds the beam on a gun for a whole second. The scenarios cover Snatch better.

| Session | Matches | Folder in `out/freeplay/` |
|---|---|---|
| Everybody has it, plus a mine, a Laptop or an automatic gun | 5 | 20261230-203440 |
| The same with lag: 60 ms, 1% loss | 5 | 20261230-204519 |
| The same with 600 ms each way | 2 | 20261230-205825 |
| A hovering gun and a faulty gun both last 300 s, 8 simulants | 2 | 20261230-210240 |
| Stress: 8 simulants, Felicity, only this weapon, 5 minutes (after one with the CMP150, to compare) | 1 + 1 | 20261230-210831 |

| # | Situation | Result |
|---|---|---|
| 1 | Two thieves | passed when the weapon was built (`hijack-snatch`) |
| 2 | Someone leaves | **2 bugs fixed:** a leaver's turned sentry, hovering gun, spiders, orbs, gas mines and emitters stayed on the others. Now gone after 4 s (`hijack-leave`) |
| 3 | The match ends | nothing left over in the next one, also with 300 s |
| 4 | A new sentry after one was turned | passed: the turned one goes on every PC at once, the new one works for the victim and can be turned too (`hijack-rest`) |
| 5 | A mine on a door | passed (`hijack-race`) |
| 6 | The gun changes as it is taken | six tries: taken or kept, never both. **1 bug fixed:** the victim's next gun was blocked for 1.5 s |
| 7 | The Warden's barrier | nothing is snatched from whoever holds it, and raising it in the middle of a pull breaks the pull (`hijack-rest`). Stops Turn and the hovering gun's shots. **1 bug fixed:** it had to face the thief instead of the gun (`hijack-ends`) |
| 8 | Very late messages | owners of mines differed for up to 10 s, once; nothing stayed different |
| | The thief dies while pulling, or holding a catch | gone on every PC (`hijack-ends`) |
| | Teammates | their mines, guns and spiders can't be taken, a hovering gun leaves them alone (`hijack-teams`, `hijack-rest`) |
| | Spiders | turned, snatched, launched, over the limit (`hijack-spiders`) |

| Stress | Result |
|---|---|
| 1 | 60 fps on all three PCs, memory steady |
| 2 | Three hovering CMP150s for 15 s, three times: alike on every PC (`hijack-guns`). Whether each shot arrived was not counted |
| 3 | 12 of 20 mines were there when it began: one chain of explosions, no crash (`hijack-race`) |
| 4 | Nothing outlived its owner or the match |

**Worth knowing**
- Each new hit starts the 30 s again, and simulants use Turn too. With 8 of them that have only this weapon, guns stayed faulty for up to 300 s.
- A mine can have another owner on one PC: whoever shoots it owns it there. That is the original game's own rule (`obj_damage`), and only decides who gets the kill.
- Twice that day the graphics driver was reset by Windows and every open copy crashed at the same moment (`TODO.md`).

**Not tested:** a fourth player, ten minutes in a row.

## The weapon in short
- **Turn** (1st function, 1 cell): a shot at an enemy's device makes it the shooter's: Timed, Proximity, Remote and Swap Mines (all become a Proximity Mine that goes off for anyone), Laptop sentry, Drone, Pulsar orb, Thunder Fence emitter, gas mine. At an enemy, the gun in their hands is faulty for 30 seconds: about every 3 seconds it jams or fires by itself for 1 second.
- **Snatch** (2nd function, 1 cell for a catch): held on a mine, a sentry, a Drone or an enemy's gun, a beam pulls it in (of the guns only the game's own). The next pull of the trigger launches it: a device lands and works for the thief, a gun hovers for up to 15 seconds and shoots enemies.
- In the world: turned devices, hovering guns (one a player), beams, jams.

## How the autopilot should use it
| Action | Function | Aim at | Trigger and timing | Good distance |
|---|---|---|---|---|
| Turn a device | 1st | an enemy's mine or sentry | one pull | up to 2500 |
| Jam | 1st | an enemy with a gun | one pull, again after 30 s | up to 2500 |
| Snatch a gun | 2nd | an enemy with a gun | hold 1.2 s | up to 1200 |
| Launch | 2nd, holding a catch | anywhere open | one pull | 200 to 600 |
| Awkward | 2nd | an enemy | let go after half a second; change weapon while pulling; die with a catch | any |

## What to test
| # | Priority | Situation | Why it could fail | What counts as wrong |
|---|---|---|---|---|
| 1 | High | Two thieves pull the same gun, or the same mine, at once | the owner's PC answers both | two catches, or a gun lost with no catch |
| 2 | High | The owner of a turned device leaves the match, or its thief does | the game frees a leaver's things | a crash; a device that nobody owns and that still works on one PC |
| 3 | High | A match ends with guns hovering, catches held and jams running | leftovers | any of them in the next match; a hum that goes on |
| 4 | Medium | The victim deploys a Laptop or Drone after theirs was turned | the engine keeps one for each player, and the turned one still sits in the victim's place | a crash (that the turned one goes is accepted) |
| 5 | Medium | A mine on a door or a lift is turned or pulled | it hangs on the door | it stays on one PC |
| 6 | Medium | Weapon change, death or a pickup in the same moment as a gun is taken | the hands are changing | bare hands that can't pick anything up again; a gun in two places |
| 7 | Medium | The Warden's barrier against a jam, a pull and a hovering gun's shots | they go round the usual damage | they pass the barrier |
| 8 | Low | A very late message (lag over a second) | each message is used once | PCs that disagree about an owner for longer than two seconds |

## Stress tests
| # | Setup | Limit it pushes | What counts as wrong |
|---|---|---|---|
| 1 | 4 players, 8 simulants, Felicity, every slot the Hijack or mines, 10 minutes | objects, simulants that lose guns | a crash, a frame rate that sinks |
| 2 | 4 players, everybody with a hovering automatic gun | messages: one for each shot | guns that fire on one PC only, messages lost for other weapons |
| 3 | A room with 20 mines, turned one after the other with `pd_hijack_mine_arms` 0.1 | explosions (six at a time) | a crash |
| 4 | `pd_hijack_gun_time` and `pd_hijack_faulty` at their most | long states | a jam or a gun that outlives its owner's death |

## What to record
On every PC: the owner of each device, the hovering guns (owner, weapon, rounds), catches, jams. None may differ between PCs for longer than two seconds.

## Known and accepted
- A Laptop or Drone that is launched replaces the thief's own one: the engine has one place for each player.
- Crossbow bolts, rockets in the air and thrown knives can't be taken.
- A snatched gun is gone for good, also after it has hovered.
