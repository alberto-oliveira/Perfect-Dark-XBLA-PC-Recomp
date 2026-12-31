# The Beetle: autopilot tests

**Status:** not run yet. **Weapon:** 0x3E, menu index 66, branch `beetle`. Plan and rules: [beetle.md](beetle.md).

## The weapon in short
- **Trigger held:** a beetle flies to the point under the crosshair. Let go, it hovers. **Aim button held:** it comes back along the line of sight and lands.
- It shoots by itself at the nearest enemy that it sees within 600 units.
- **Snapback (2nd function):** letting go of the trigger, or a tap, calls it home as a laser along right-angled corridors. The laser goes through doors, crates and glass, and hurts each enemy on it once.
- One beetle out a player. A pickup gives 2, 6 at most; none grow back. With none left, the gun is gone.

## How the autopilot should use it
| Action | Function | Aim at | Trigger and timing | Good distance |
|---|---|---|---|---|
| Send and hover | Hunt | an enemy, or a doorway | hold 0.5 to 2 s | 300 to 2000 |
| Bring it back | either | anywhere | aim button for 1 to 3 s | any |
| Laser | Snapback | past an enemy | hold 0.5 to 1.5 s, let go | 300 to 2000 |
| Tap to call | Snapback | anywhere, one is out | tap | any |

Awkward uses: changing function or weapon while it is out; pulling and pushing at once; calling it from the other side of a wall, from a roof, from a lift; dying while the laser runs; sending it straight into a wall or the floor.

## What to test
| # | Priority | Situation | Why it could fail | What counts as wrong |
|---|---|---|---|---|
| 1 | high | The owner dies, leaves or loses the gun with a beetle out, or while the laser runs | several ends at once, one message each | a beetle that stays on any PC; a count that isn't 0 after death |
| 2 | high | The gun itself after the last beetle is lost | our code takes it out of the inventory | a player who holds the gun with 0 beetles for longer than 2 s, or bare hands when they have another gun |
| 3 | high | Many pickups, at the most | the pickup test and the count are two hooks | more than 6 beetles; a pickup that vanishes and gives nothing |
| 4 | medium | Pulled back from behind corners, in every arena | it follows the way of the laser when it is stuck | a beetle that is pulled for longer than 10 s and doesn't arrive |
| 5 | medium | Lag and lost messages | its place is sent 10 times a second | places more than 300 units apart on two PCs for longer than 1 s |

## Stress tests
| # | Setup | Limit it pushes | What counts as wrong |
|---|---|---|---|
| 1 | 3 players, 8 simulants, all with the Beetle, Felicity, 10 minutes | quads a frame (about 550 for each beetle in view), 8 engine sounds, messages | crash; frames over 33 ms that come with the number of beetles |
| 2 | The same on Villa and Spires | the way home: up to 7 ms on Spires | the same |
| 3 | Shots a second 20, reach 3000 | streaks and sounds | crash |

## What to record
Each PC's beetles: owner, id, state (0 flies, 1 comes home, 2 laser), place, hits. The local player's count. Log lines: `[beetle]`.

## Known and accepted
- The laser goes through closed doors, and through walls when there is no way to walk (it hurts nobody behind them).
- Seen from outside, the gun in another player's hands always shows a beetle.
- Simulants don't shoot at beetles.
