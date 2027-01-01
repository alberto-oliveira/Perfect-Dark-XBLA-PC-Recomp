# Plasma Rifle: autopilot tests

**Status:** not run yet. **Weapon:** 0x3F, menu index 67, branch `plasma-rifle`.

## The weapon in short
[The plan](plasma-rifle.md) has all rules and numbers.
- **Plasma Blast (1st):** a light green bolt that explodes. Every enemy it reaches is coated for 5 s (Afterglow).
- **Plasma Sniper (2nd):** always scoped. A fast dark green ball; a direct hit hurts. It leaves a residue for 8 s, on a wall or on a person, 3 a player at most.
- A blast that reaches a residue makes it burst, and that one others near it.
- In the scope, coated enemies are seen through walls.

## How the autopilot should use it
| Action | Function | Aim at | Trigger and timing | Good distance |
|---|---|---|---|---|
| Blast | 1st | Chest or feet | Held: one shot every 1.1 s | 250-1200 |
| Snipe | 2nd | Head or chest, ahead of a runner | Tap, 0.9 s between | 600 and more |
| Snipe, then blast | 2nd, then 1st | The same enemy | A ball, change function, a blast within 8 s | 250-1200 |
| Zoom | 2nd | - | The aim button, 1-4 times | any |
| Awkward | both | A wall close by; the floor | Change function right after a shot, reload in the scope, drop or swap the gun in the scope, die in it | under 150 |

## What to test
| # | Priority | Situation | Why it could fail | What counts as wrong |
|---|---|---|---|---|
| 1 | High | Every PC's list of residues, every few seconds | Each PC ages them by itself; a lost message leaves one behind | A residue on one PC that no other has, for more than 1 s |
| 2 | High | The player dies, is disarmed or changes weapon in the scope | The game is told each frame that the player aims | Still zoomed, slow, without a sight or without a gun afterwards |
| 3 | High | The Swap Mine or the CI Rogue takes the gun from a scoped player | As 2 | As 2 |
| 4 | High | The shooter leaves the match with shots, residues and coats about | They are kept by name | Any of them left after 1 s |
| 5 | Medium | A blast into 3 or more residues on people who run | Many messages and damage in a few frames | A burst that counts twice, or a kill for the wrong player |
| 6 | Medium | The Warden's barrier against both shots and bursts | Each PC asks by itself whether the barrier covers | Coated, or hurt in full, behind a raised barrier |
| 7 | Medium | Coated people who cloak, teleport, or become the Phantom's ghost | The glow is placed from their body | A glow where nobody is |
| 8 | Low | Residues on doors and lifts | The wall behind it moves away | A residue in the air for more than 1 s |

## Stress tests
| # | Setup | Limit it pushes | What counts as wrong |
|---|---|---|---|
| 1 | 3 players, 8 simulants, Felicity, only this gun, 10 min | The game has room for six explosions | A blast without an explosion; a crash |
| 2 | The same, `pd_plasma_wait` 0.1, `pd_plasma_most` 12, `pd_plasma_residue` 60 | Messages, and quads drawn in a frame | A crash, frames under 30 a second, messages that stop |
| 3 | 3 matches in a row that end while somebody is scoped | Leftovers | A zoom, a residue or a glow in the next match |

## What to record
Counts of shots, residues, coats and fuses on every PC; the scope's state, whether the gun is in hand, and the view's angle. Log lines: `[plasma]`.

## Known and accepted
- Simulants use only the blast, and don't react to being coated.
- The bolt passes through teammates.
- A residue vanishes with the life of whoever carries it.
