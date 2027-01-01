# The Hunter ("Beetle" in the code): autopilot tests

**Status:** run 2026-12-31 (results at the end): three bugs found, all fixed. **Weapon:** 0x3E, menu index 66. Plan and rules: [beetle.md](beetle.md).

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

## Results (2026-12-31)

Three copies on one PC, and once four. The sessions are in `out/freeplay/20261231-*` (not in git). 20 ordinary matches (every player has a
Hunter beside another weapon, 0 to 8 simulants), 10 of them with 60 ms, 15 ms jitter and 1% loss, and the stress matches below, in which
everybody has the Hunter and every pickup is one.

No crash came from the game. One run ended in the title menu when Windows reset the graphics driver; it was played again.

| What to test | Result |
|---|---|
| 1. The owner dies, leaves, loses the gun | pass: no beetle without a living owner for over 2 s |
| 2. The gun after the last beetle | pass: nobody held it with none left |
| 3. Many pickups | pass: never more than 6 |
| 4. Wound back, in every arena | pass: each arrived. In a few cases one cut a wall's corner |
| 5. Lag and lost messages | bug 3. After the fix, with 3% loss: one beetle in two places for 1 s, one hit not shown on one PC |
| 6. The view, in every arena | pass: no view without its beetle, and everybody could walk afterwards. What it looks like can't be told from the recordings |

| Stress (8 simulants) | Frames a second, worst PC: median, slowest 5% | Most beetles at once | Fullest drawing buffer | Result |
|---|---|---|---|---|
| CMP150, to compare, 2 min | 60, 60 | 0 | 73 KB | |
| 1. Felicity, 15 min | 60, 60 | 11 | 137 KB | bug 1 |
| 1. The same with 4 players, so 12 characters, 3 min | 60, 60 | 12 | 154 KB | pass, nothing to report |
| 2. Villa, 10 min | 60, 60 | 11 | 134 KB | pass |
| 2. Spires, 10 min | 58, 40 | 10 | 153 KB | as with the CMP150 there: 59, 41 |
| 3. Only Beetle Eyes, cooldown 0, 7 min | 60, 60 | 11 | 136 KB | pass: 187 views |
| 4. Three matches in a row | 60, 60 | 11 | 135 KB | pass: nothing left over |
| 5. 20 shots a second, reach 3000, shots on the way back, 12 min | 60, 60 | 10 | 129 KB | pass |
| Felicity, 3% loss, 7 min | 60, 60 | 11 | 136 KB | pass |

Simulants do use it: 779 launches in the 15 minutes, against 213 of the three players. Every message reached every PC, but for a single shot in three of the matches.
The two longest matches on Felicity, with the three players, ran before the fixes below; all the others after bugs 1 and 2 were fixed.

### Bugs

1. **Beetles flew through walls and ceilings, and out of the level: fixed.** High walls and most ceilings are only in the geometry one sees,
   and a room has that only while it is loaded, which the game does when this PC's player sees it. Where they don't look, the beetle met
   nothing. `RicoNeedsRoom` (`src/main.cpp`) now loads the rooms that a beetle's wall test needs (0.15 ms a room, 0.65 at worst, 8 a frame at most).
   Two more rules for where there is no wall at all: it stays over the last floor at the edge of the level, and under the open sky goes no
   higher than 1500 above the floor. Measured with about 200 random flights of 5 to 15 s in each arena (`pd_temp_beetle_fuzz`):

   | Flights that got out | Felicity | Villa | Atrium |
   |---|---|---|---|
   | before | 67 of 201 | 48 of 202 | 48 of 407 |
   | with the rooms loaded | 2 of 201 | 13 of 202 | 0 of 203 |
   | with the two rules too | 0 of 201 | 0 of 203 | 0 of 203 |

   (The first two rows also count flights far up into the open sky, which only Villa has of these.) With everything, G5, Spires, Chicago and the
   Carrington Institute had 1 each, of up to 200. Area 51's far corners, where nobody can walk, still have no floor to hold it.
2. **After about 25 minutes of a full match, messages would have been thrown away: fixed.** Each message has a number, to notice one that comes twice.
   It starts over after 65535, and every number was remembered for the whole match. Sped up 16 times, 164 messages were lost in 3.5 minutes
   before the fix, and none after (`netmsg::Seen` in `src/pd_net_msg.h`).
3. **With lag, a beetle that was home could stay in the air on one PC: fixed.** "It is home" can overtake "it has left"; that PC then drew a
   beetle that nobody flew, until its owner's next one. Seen once, for 5.7 s, in the 10 matches with lag. With "it has left" held back by 4 s on purpose: 42
   such beetles in a minute before, counting each PC, and none after (`g_ended` in `src/pd_beetle.h`).

### Left as it is

- A beetle on its own way home sometimes crosses a wall: mostly simulants' on Spires (36 times in 10 minutes), a few times elsewhere. It doesn't shoot then. Accepted by the user on 2027-01-01: a minor visual oddity, not to be fixed.
- Over the roofs it can still see the whole arena in Beetle Eyes, up to 1500 above the floor.
