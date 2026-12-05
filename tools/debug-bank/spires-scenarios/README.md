# Spires: the step-1 test map and its scenarios

`spike.py` is the throwaway test map from Spires step 1 (docs/plans/spires.md): one of
each new toolkit piece (open chasm sides with invisible barriers, Grid's glass floor
as `Map.glass_pane`, Ruins' sticky "rusty" door, the 3-stop lift), so each could be
checked alone before Spires was built. Findings: docs/research/stage-files.md, "Open
sides, glass floors, sticky doors, 3-stop lifts".

- `spires-spike/`: views, the open side's barrier, the glass bridge (stand, walk,
  railings, break, fall), the rusty door (6 tries, seen from both PCs), the lift.
- `spires-spike-bots/`: simulants on the 3-stop lift and the glass bridge.

To use them again: `python -I tools\maps\export.py tools\debug-bank\spires-scenarios\spike.py`
(it writes `game\DataFiles\custom_maps\spike`; its built folder is also parked in
`game\DataFiles\custom_maps_off\spike`), copy the two scenario folders back into
`tools\test-scripts\`, and check their Arena row: maps load in folder order, so
with both `spike` and `spires` installed the spike is row 28 and Spires row 29.
Removed from the game in the commit after 804d9f6 (2026-12-04).

## The shuttle test (Spires refinement R1, 2026-12-04)

`zz-shuttle.py` is the throwaway test map for moving platforms and drop links: a
west deck with a ledge (whose only way down is a `Map.drop` link), a 5 m gap, and two
east decks (y 60 and 150), each lane with a `Map.shuttle`. Its history is in its
docstring: sideways platforms first (they carry bots but not players), then lifts in
the gap (they work). Findings: docs/research/stage-files.md, "Moving platforms, drop
links".

- `zz-shuttle/`: 4 simulants; the host walks onto each lane's platform 5 times (the
  gap's floor is safe, with a ladder), then both players wait on the east decks while
  the bots come down from the ledge and cross. Logged every 1.5 s.
- `zz-shuttle-look/`: no simulants; screenshots of a platform every 0.5 s.

To use them again: `python -I tools\maps\export.py tools\debug-bank\spires-scenarios\zz-shuttle.py`
(its built folder is also parked in `game\DataFiles\custom_maps_off\zz-shuttle`), copy
the scenario folders back into `tools\test-scripts\`. The folder name sorts after
"spires", so it is Arena row 29 (stage 63) and Spires keeps row 28.

## Refinement 2 (R7-R12, 2026-12-05)

Moved here in the cleanup commit after 5c4e1ce. Each uses the Spires map as it
stands (Arena row 28, stage 62) unless noted; the host runs the steps, the client waits.

- `zz-elevator/` + `zz-elevator.py`: R7's elevator spike, a test map with Grid's
  elevator and an Area 52 door (Arena row 29, stage 63; its built folder is parked
  in `game\DataFiles\custom_maps_off\zz-elevator`). `zz-grid-lift/`: the control, the
  same steps on Grid's own elevator (row 6). `grid-handson/`: Grid, played by hand.
  What they found: a player touching a lift door blocks it; stand back, Use, walk in.
- `spires-r8/` .. `spires-r11/`: each refinement step's own checks (R8 the covered
  bridge's glass roof and W 1100 through the tower, R9 the hollow towers and their
  ladders, R10 the rooms, Area 52 doors and the elevator, R11 the four platform
  lifts). `custom-spires` covers all of them now.
- `zz-ladders/`: the end buildings' roof ladders, climbed in bursts (`until y > 2120`).
- `zz-ramp/`: walk sideways under the West's first ramp (the invisible wall that a
  slanted ramp side made, fixed by cutting it into pieces).
- `spires-look/`: screenshots from the hunt for the stretched-triangle glitch (a
  room over 64 KB of vertices).
