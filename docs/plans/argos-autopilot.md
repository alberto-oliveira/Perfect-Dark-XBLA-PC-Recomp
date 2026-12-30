# Argos R1: autopilot tests

**Status:** not run yet. **Weapon:** 0x3A, menu index 64. The final numbers: end of [argos.md](argos.md).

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
- Log lines `[argos]` from `pd_temp_argos_log`: no longer in the code, put them back from `tools/debug-bank/argos.cpp`.

## Known and accepted

- A Hunter that can't reach its target waits near it and tries again.
- A Hunter leaves the ground only for its leap: it doesn't climb ladders and doesn't use lifts.
- A spider through glass is not "seen", though one can see it.
- A Hunter's 8 lasers are in the Shredder's list (`g_bolts`, 256 at most) with the Pulsar's and the Shredder's own: with many of them at once, some lasers are left out.
- The laser can be burning one player while another looks at the spider unharmed: one target at a time.
