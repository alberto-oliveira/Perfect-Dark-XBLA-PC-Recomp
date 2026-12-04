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
