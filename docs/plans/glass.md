# Glass stops the custom weapons

Branch `glass-stops-weapons`, on top of `gemini-rework` (PR #69). Asked for on 2026-12-29, after the Scorpion's missiles were
found to fly through glass and a test showed which other weapons do.

## What it does

- **What flies always stops at glass:** the PSG's orb, the Pulsar's orbs and shards (they bounce off it), the Arclight's
  emitters (they fizzle, as on a door), the Drone and its shots, the Shredder's ricochets and shards, the Scorpion's missiles.
- **The Toxious N5** came in with the merge of `dev`: its mines stick to glass, and its gas and fire stay on their side.
- **Arcs and pulls stop at it too, but each weapon has a switch** (F8, the host's counts for everybody, on by default):

| Setting | What glass stops |
|---|---|
| `pd_dart_glass` | Charge Dart Rifle: the arcs, the death burst, the Shock Coil |
| `pd_psg_glass` | PSG: the pull and the burst |
| `pd_fence_glass` | Arclight MKII: fences, lightning, blasts |
| `pd_hydra_glass` | Hydra: the chains |

- A broken pane stops nothing until it grows back (20 s).
- Felicity's panes can't be broken: the game marks them so (flag 0x20000 at the object's +8).
- **Not changed:** the Scorpion's lock-on sees through glass, the Stalker shoots through walls, and the PSG's orb comes back
  through walls; all three are meant.

## Why it has a glass test of its own

The game's line tests can't be used for this: see the top of `src/pd_glass.h`. It lists the panes once a frame and tests lines
against their exact shapes. `GlassBetween` in `src/main.cpp` is the one entry to it.

## Results (3 PCs, by script)

| Test | Result |
|---|---|
| Felicity's standing panes: PSG orb, Arclight emitter, Pulsar (both functions), Drone | Stopped |
| Shredder and Pulsar shards: 231 paths checked against the panes | None went through |
| Shock Coil, on and off, fired by the host and by a joined player | Blocked, then hurts |
| Hydra's hop, on and off | Blocked, then hurts |
| PSG's burst, on and off | Blocked, then hurts |
| Arclight's fence, on and off, the same on the 3 PCs | Not joined, then joined |
| Grid's glass floor: PSG, Arclight, Pulsar, Drone, Scorpion, Shock Coil | Stopped |
| Atrium: a joined player breaks a pane; the host fires through it, and again once it grew back | Through, then stopped |
| Atrium's glass roof: Arclight emitter | Stopped |
| Toxious N5 at Felicity's pane (after the merge) | The gas and the fire hurt who is on its side, not who is behind the pane |
| Free play on Felicity, Grid and Atrium with these weapons, 5 simulants, lag and 1% loss | 60 fps, no crash, 0 findings |

The user's hands-on (2026-12-29, `glass-handson`, 2 players on Felicity): everything works, nothing to change.

Not tested by script, and two older bugs found on the way: `TODO.md`. The debug code is in `tools/debug-bank/glass.cpp`.
