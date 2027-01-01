# Argos R1: autopilot tests

**Status:** run 2026-12-30 (results at the end); five bugs found, none fixed yet. **Weapon:** 0x3A, menu index 64. The final numbers: end of [argos.md](argos.md).

## The weapon in short

A launcher whose spiders attack whoever looks at them. Plan and rules: [argos.md](argos.md).

- **Watcher** (1st function, red): sticks to any surface and burns whoever looks at it, more the longer they stare.
- **Hunter** (2nd function, green): lands on the floor, runs at whoever looks at it, crouches, leaps, explodes and poisons.
- Each player has at most 2 spiders in the world. They stay until destroyed, also after their owner dies.

## How the autopilot should use it

For the playbook in `src/pd_autopilot_weapons.h`.

| Action | Function | Aim at | Trigger and timing | Good distance |
|---|---|---|---|---|
| Watcher at them | 1st | an enemy | one press, then wait 1.5 to 3 s | 200 to 1500 |
| Watcher anywhere | 1st | a wall, a ceiling, the floor | one press, then walk on | any |
| Hunter at them | 2nd | an enemy | one press, then keep the distance for 3 s | 500 to 1400 |
| Three in a row | either | anywhere | three presses, a second apart, with a reload: the oldest folds up | any |
| Change function | either | anywhere | fire, change, fire | any |

Awkward uses: launch at a wall one is touching, at a player right in front, into a pit; die right after launching; change the function during the reload.

## What to test

| # | Priority | Situation | Why it could fail | What counts as wrong |
|---|---|---|---|---|
| 1 | High | The chased player dies, leaves or is teleported in the middle of a run or a leap | their PC runs the Hunter, and the owner's PC has to take it back after 1.5 s of silence | a Hunter that stands awake, runs on the spot, or is in different places on two PCs for more than 2 s |
| 2 | High | The owner leaves with spiders in the world | the owner's PC decides landing, health and targets | spiders that stay on some PCs |
| 3 | High | Hunters on stairs, slopes, ledges and beside pits | the floor is searched step by step | a Hunter in the air, under the floor, or falling out of the world |
| 4 | Medium | Watchers on doors, lifts and other things that move | the surface goes away under them | one that hangs in the air for more than a second |
| 5 | Medium | Two players look at the same Hunter, one after the other | the target is only the first | it is shown jumping between them |
| 6 | Medium | A Warden's barrier against the laser and the leap | the victim's PC judges both | the laser hurts through a raised barrier that faces the spider |
| 7 | Low | A Phantom's ghost, a Chameleon or a cloaked player looks at one | nobody decided it: it wakes for them like for anyone | a crash or a stuck state |

## Stress tests

| # | Setup (players, simulants, arena, how long) | Limit it pushes | What counts as wrong |
|---|---|---|---|
| 1 | 3 players, 8 simulants, everyone with an Argos, Felicity, 20 min | up to 22 spiders: draw time, messages, sounds (6 lasers heard at once) | frame time over 1.2, lost messages, spiders missing on a PC |
| 2 | The same with `pd_argos_most` at its largest | the same, further | the same |
| 3 | 3 players, 8 simulants, blast damage 0.5, Villa, 20 min | the game's six explosions at once | a Hunter that vanishes without its blast on some PC |
| 4 | Six matches in a row, 3 min each | what the last match left over | a spider, a sound or poison from the match before |

## What to record

- The number of spiders on every PC, each with owner, number, function, state and place, once a second.
- States and how long each may last: noticing 0.4 s, crouching 0.35 s, leaping at most 1 s. A running one without news for 1.5 s must go back to sleep.
- All of this is in the flight recorder since 2026-12-30 (`spiders` in each snapshot, `argos` events), and `tools/freeplay/analyze.py` checks it.

## Known and accepted

- A Hunter that can't reach its target waits near it and tries again.
- A Hunter leaves the ground only for its leap: it doesn't climb ladders and doesn't use lifts.
- A spider through glass is not "seen", though one can see it.
- A Hunter's 8 lasers are in the Shredder's list (`g_bolts`, 256 at most) with the Pulsar's and the Shredder's own: with many of them at once, some lasers are left out.
- The laser can be burning one player while another looks at the spider unharmed: one target at a time.

## Results (2026-12-30)

Three copies on one PC. Sessions are in `out/freeplay/20261230-*` (not in git). 23 ordinary matches (every player has an Argos,
0 to 8 simulants, 14 arenas, some with 60 ms, 15 ms jitter and 1% loss), and the stress matches below.

One chain of six was cut short in its third match by the PC's graphics driver, which stopped responding (Windows' event 4101;
the other checkout's game crashed in the same second). It was played again to the end. No crash came from the game.

| What to test | Result |
|---|---|
| 1. The chased one dies, leaves, is teleported | pass: no Hunter kept after a dead or missing player |
| 2. The owner leaves | pass: no spider without its owner for over 2 s (two matches in which a player left and came back) |
| 3. Stairs, slopes, ledges | pass on the ground: no Hunter ran above or under the floor for over 1.5 s. Bug 3 below is about spiders in the air |
| 4. Watchers on things that move | mostly: bug 4 |
| 5. Two lookers, one after the other | pass: no Hunter in two places while it ran |
| 6. Warden's barrier against the laser | it stopped 50 bites. Whether it also stops the blast wasn't looked at |
| 7. Ghost, Chameleon, cloaked looker | no crash and no stuck state |
| Teammates (`argos-team`, 3 copies) | pass: one who stares wakes neither kind, an enemy beside them does; only the enemy is poisoned, the blast hurts both |

| Stress | Frame rate (worst PC), slowest 5% | Most spiders | Fullest drawing buffer | Result |
|---|---|---|---|---|
| CMP150, to compare, 3 min | 60, 60 | 0 | 61 KB | |
| 1. Felicity, 8 simulants, 20 min | 39, 31 | 23 | 819 KB (our limit) | bugs 1 and 3 |
| 2. The same, 8 spiders each, 4 min | 9, 8 | 86 | 851 KB | bug 1, and spiders missing on a PC for up to 71 s |
| 3. Villa, blast damage 0.5, 20 min | 38, 29 | 25 | 819 KB | bugs 1 and 3; every burst was seen by all |
| 4. Six matches in a row, 3 min each | 60, 55 | 9 | 604 KB | pass: nothing left over |

### Bugs

1. **Many spiders slowed the game down, and past about 18 some were not drawn: fixed 2026-12-31** (branch `spider-drawing`). A spider takes
   13 KB of the drawing buffer, but took three times that: the game runs the player's render once a frame for every player in the match, and what
   we drew in the others' turns was never seen. That was so for the effects of nearly every custom weapon; `ShredDrawQuads` now draws in this PC's own
   turn only. Spiders out of view are skipped, and of more than 24 in view the farthest are only lights (`kDrawWhole`). They look the same as before.
   From about 500 KB on the game slows down badly, and one of its own checks fails thousands of times a second (`tw/td trap hit` in the log;
   traced 2027-01-01: more than 16,666 triangles in a frame, `sub_8226BA00`, see `docs/research/re-findings.md`). Now it stays below that. Felicity, 8 simulants, only the Argos (median of all PCs, fullest buffer):

   | Spiders in the arena | Before | After |
   |---|---|---|
   | 10 to 29, 2 each (the default) | about 40 to 55 fps, 819 KB (our limit) | 60 fps, 296 KB |
   | 40 to 60, 8 each | 9 fps, 851 KB | 51 to 53 fps, 434 KB |
2. **With packet loss, a spider can be missing on one PC.** "It has landed" can arrive before "it was launched" (2 of 240, counting
   each PC, at 1% loss) and is then thrown away: on that PC the spider hangs where it landed for 5 s and disappears, while the others keep it.
   "It wakes" before "it has landed" is lost the same way: that PC doesn't show the chase. (`PdArgosHandle`)
3. **A few spiders fall through the floor** (22 of 5233 in the two long stress matches, 5 of 224 in the chain of six). After 5 s they are cleared away, so
   only the shot is lost. About half had landed before, and fell after something moved them.
4. **A Watcher hangs in the air while it is looked at.** When the lift or door under it leaves, it only falls once it sleeps: 3 s in one case.
5. Not the Argos's, but found here: a player's height that runs away (fixed), and two small ones. See `docs/research/free-play-findings.md`, 15 to 17.

### Do Hunters reach simulants?

| | Chases | Ended in a blast | The blast hurt the target | Poisoned it |
|---|---|---|---|---|
| Players, ordinary matches | 50 | 35 (70%) | 24 (48%) | 24 |
| Simulants, ordinary matches | 86 | 45 (52%) | 21 (24%) | 21 |
| Players, stress 1 and 3, and the cut chain | 392 | 202 (52%) | 140 (36%) | 124 |
| Simulants, stress 1 and 3, and the cut chain | 1678 | 658 (39%) | 296 (18%) | 224 |

So they do reach them, about half as often as players. Most of the other chases end because the simulant looks away.
