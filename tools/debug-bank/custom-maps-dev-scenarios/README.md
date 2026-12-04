# Custom maps: development scenarios (removed from tools/test-scripts in the cleanup)

Kept so the experiments can be repeated; nothing runs them. They expect their map
as the custom map at the Arena row they name (custom maps are listed in folder
order from row 27, and take the free stage slots in the same order: 0x3A, 0x3E,
0x3F...). Put the map's folder in `game/DataFiles/custom_maps/` and fix the row.

- `custom-room`: step 2's hello room (`tools/maps/maps/hello.py`): walking, ramp,
  stairs, platform, ledge. Parked map: `game/DataFiles/custom_maps_off/hello`.
- `custom-map`: step 1's loader test on a copy of Felicity
  (`python -I tools/maps/copy_arena.py Felicity game/DataFiles/custom_maps/felicity-copy`).
- `thick.py` + `custom-thick`: the 7c toolkit test map (thick walls, a doorway
  through a 40-unit wall, stairs through a slab, the manual door, a ladder shaft,
  beams, pilasters, wall bands, a flat glass pane under the sunset sky). Copy
  `thick.py` back to `tools/maps/maps/` to export it.
- `custom-door`: which button opens a manual door (Use = A; the door takes a few
  seconds), on the thick map.

- `pilot.py` (Proving Grounds, steps 3-6) and its scenarios: `custom-pilot` (rooms,
  portals, stairs), `custom-mech` (doors, laser gate, glass, lift, pit), `custom-mech6`
  (teleporter, jump pad, gravity and speed zones), `custom-bots` and `custom-mech6-bots`
  (simulants; the latter also quits from the client), `pilot-handson`. Removed from the
  game at your request after the Atrium was done; it is the only map using the lift,
  laser gate, pit, jump pad and gravity zone. Export it with
  `python -I tools/maps/export.py <this folder>/pilot.py`.

Removed in the custom maps cleanup (the commit that added this file).
