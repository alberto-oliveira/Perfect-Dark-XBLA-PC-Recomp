# The Hunter ("Beetle" in the code): autopilot tests

**Status:** not run yet. **Weapon:** 0x3E, menu index 66. Everybody's beetle needs `src/pd_autopilot_weapons.h` and `tools/freeplay` to know the weapon first; they don't yet. Plan and rules: [beetle.md](beetle.md).

## The weapon in short
- **Trigger held:** a beetle flies ahead and turns towards the crosshair, 200 degrees a second, but never comes nearer. Let go, it hovers. **Aim button held (Prowl):** it winds back along the way it came and lands.
- It shoots by itself at the nearest enemy that it sees within 600 units, but not on its way back (`pd_beetle_back_shoots`, off).
- **Beetle Eyes (2nd function):** letting go of the trigger puts the view into the beetle, 3 s after the last view ended at the earliest (until then it hovers and shoots by itself). The trigger then shoots lasers (1 damage, 2 a second), the aim button sends the beetle home, and the body stands still.
- One beetle out a player. A pickup gives 2, 6 at most; none grow back. With none left, the gun is gone.

## How the autopilot should use it
| Action | Function | Aim at | Trigger and timing | Good distance |
|---|---|---|---|---|
| Send and hover | Prowl | an enemy, or a doorway; turn the view by 30 to 90 degrees on the way | hold 0.5 to 3 s | 300 to 2000 |
| Bring it back | either | anywhere | aim button for 1 to 3 s | any |
| Look and shoot | Beetle Eyes | past a corner, then from the beetle at an enemy | hold 0.5 to 1.5 s, let go; hold again to shoot | 300 to 2000 |
| Leave the view | Beetle Eyes | anywhere | aim button, function button, or another gun | any |

Awkward uses: changing function or weapon while it is out; pulling and pushing at once; walking away before calling it; flying it in circles, up a staircase, down a shaft, over an edge; dying, or the match ending, while looking through it; changing the function quickly, again and again; sending it straight into a wall or the floor.

## What to test
| # | Priority | Situation | Why it could fail | What counts as wrong |
|---|---|---|---|---|
| 1 | high | The owner dies, leaves or loses the gun with a beetle out, or while they look through it | several ends at once, one message each | a beetle that stays on any PC; a count that isn't 0 after death |
| 2 | high | The gun itself after the last beetle is lost | our code takes it out of the inventory | a player who holds the gun with 0 beetles for longer than 2 s, or bare hands when they have another gun |
| 3 | high | Many pickups, at the most | the pickup test and the count are two hooks | more than 6 beetles; a pickup that vanishes and gives nothing |
| 4 | medium | Wound back from behind corners, in every arena | the way it came is kept as corners, and simplified | a beetle that is wound back for longer than 10 s and doesn't arrive, or that passes through a wall |
| 5 | medium | Lag and lost messages | its place is sent 10 times a second | places more than 300 units apart on two PCs for longer than 1 s |
| 6 | high | The view, in every arena | the camera's rooms are worked out from the beetle's place | a view that stays after the beetle is gone; walls missing in it; a player who can't walk afterwards |

## Stress tests
| # | Setup | Limit it pushes | What counts as wrong |
|---|---|---|---|
| 1 | **The user's wish, and the most important one:** a full match in which everybody has the Hunter and nothing else. 8 simulants and every player (3 copies on this PC; 4 if one more can be set up, which makes the most characters the game takes, 12). Felicity, 10 minutes, one beetle each in the air as often as possible | quads a frame (about 550 for each beetle in view), 8 engine sounds, messages of up to 12 beetles | crash; frames over 33 ms that come with the number of beetles; a beetle that is not on every PC |
| 2 | The same on Villa and Spires | the way home: up to 7 ms on Spires, for several simulants' beetles at once | the same |
| 3 | The same as 1, with all players in Beetle Eyes most of the time, among the simulants' beetles; cooldown 0 | the view goes in and out all the time, close to other beetles, while the bodies die | the same; a view that stays; a player who can't walk |
| 4 | Three such matches in a row, each ending with beetles out and players in the view | what is left for the next match | a beetle, a view or a count from the last match |
| 5 | As 1, with shots a second 20, reach 3000, shots on the way back on | streaks, sounds and hits | crash |

## What to record
Each PC's beetles: owner, id, state (0 flies, 1 comes home, 2 looked through), place, hits. The local player's count. Log lines: `[beetle]`.

## Known and accepted
- A beetle that is wound back goes through doors that have closed since.
- Name tags of enemies show in the view by the body's line of sight, not the beetle's.
- Simulants don't use Beetle Eyes.
- Seen from outside, the gun in another player's hands always shows a beetle.
- Simulants don't shoot at beetles.
