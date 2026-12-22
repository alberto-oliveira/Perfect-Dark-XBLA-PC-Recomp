# tools/maps: custom map tools

The custom maps mod (`docs/plans/custom-maps.md`). The file formats and design metrics are in `docs/research/stage-files.md`.

| File | What it does |
|---|---|
| `pdmap/` | Reads and writes PD stage files: `bg.py` (rooms, portals, display lists), `tiles.py` (collision), `pads.py` (pads, bot waypoints), `setup.py` (spawns), `rzip.py` (Rare's compression), `stages.py` (the arenas and the free stage slots), `binio.py` (big-endian helpers). |
| `check_vanilla.py [files dir]` | Round-trips the 16 vanilla arenas through `pdmap` and lists what their display lists use. It must say `FAILURES: 0` after any change to `pdmap`. |
| `metrics.py [files dir]` | Design metrics of the vanilla arenas (size, levels, floor per room, loops, routes between spawns, light), grouped by the arenas we like and dislike. `--map <folder>` measures one of our maps against the targets. |
| `export.py <map script> [out]` | Builds a map script into a custom map folder (`game/DataFiles/custom_maps/<name>`: bg, tiles, pads, setup, map.txt, preview.png, report.txt). |
| `maps/` | The map scripts: `atrium.py` and `spires.py` (the finished maps), `range.py` (the Sniper Range, the sniper's test map) and `hello.py` (the smallest example). Only the Atrium and Spires are installed in `game/DataFiles/custom_maps`; the Sniper Range and the Tower are parked in `game/DataFiles/custom_maps_off` (move a folder back to load it). Maps load in folder order after the Solo Missions, so test scenarios find a map's Arena row with `choosestage 825DDF58 <stage>` rather than a row number. The pilot, Proving Grounds, which uses every mechanic (lift, laser gate, pit, jump pad, gravity zone), is kept in `tools/debug-bank/custom-maps-dev-scenarios/pilot.py`. |
| `from_obj.py <mockup.obj>` | A starter map script from a Blender mockup exported as OBJ (`BLENDER.md`: how to model, name and export it; `examples/mockup.obj`). |
| `copy_arena.py`, `texture_sheet.py` | A vanilla arena as a custom map (loader tests); contact sheets of the textures vanilla rooms use. |

## Writing a map (`pdmap/geom.py`)

A map is rooms (boxes of open space) joined by openings. What a script can use:
- `Map.room(name, lo, hi, floor, wall, ceiling, wall_lower=(tex, height))`: `ceiling=None` leaves it open to `Map.sky` (one of `geom.SKIES`: `sunset`, `blue_day`, `night`...).
- Rooms can touch, or stand up to `MAX_WALL` apart: a doorway between them then runs through the wall, with jambs, lintel and sill. Use 40 for walls and floor slabs.
- Openings: `Map.door` (`slider=True` adds a sliding door; `auto=False` makes it one you open with Use; `rusty=True` Ruins' door that sticks; `a52=True` Area 52's split door), `Map.glass_window`, `Map.laser_gate`, `Map.connect` (holes, e.g. for stairs and hatches).
- Lifts: `Map.lift` (an open platform through floor holes, 2-4 stops), `Map.elevator` (Grid's enclosed cab with doors at each stop; it cycles by itself), `Map.shuttle` (a doorless platform between two points, also sideways; it doesn't wait at its stops).
- Solids in a room: `block` (crates, pilasters, beams with `collide=False`; faces against the room's walls are left out), `ramp` (`stairs=True`), `pit`, `decal`, `ladder` (`face=` on a post; `bots=False` or `"down"`), `teleporter`, `jump_pad`; `Map.zone` (gravity, speed); `Map.flat_glass` (a breakable skylight); `Map.glass_pane` (Grid's breakable glass floor or wall, `walkable=False` for a roof).
- `Map.spawn`, `Map.weapon`. Bots' waypoints are generated (ladders, lifts and teleporters get theirs); `Map.drop` adds a one-way link off an edge. The report warns about separate islands and says where the big ones are.
- A big map: `Map(name, cell=360)`. A room's vertices must stay under 5461 (64 KB): the report warns.
- The light bake: `Map.bake = Bake(...)` (`pdmap/bake.py`) lights the vertices with ray tests against the map's own faces: shadows from every light (`shadow_keep`, the share a shadowed vertex keeps), an optional sun (`sun` the direction toward it, `sun_colour`, `sun_strength`) that reaches only what sees the sky that way, and corner occlusion (`ao`, `ao_dist`). `ambient_gain` gives back what shadows take: the report's first line compares the average brightness with the plain bake's, aim for about the same. It needs numpy, so a map with a bake is exported without `-I` (`python tools\maps\export.py ...`). The Atrium and Spires have one; their builds from before it are kept in `custom_maps_off/atrium_classic` and `spires_classic`.

Lessons from the Atrium:
- Stairs need a run-up at the bottom and a landing at the top (about 110 units).
- Keep crates off the doorways' approaches.
- Some floor textures look nothing like their contact-sheet tile in the game; check a screenshot.

Lessons from Spires:
- A ladder whose wall stops at the top is stepped off forwards (Warehouse's). One against a wall that goes on up (through a hatch) stops the climber in the hatch: he has to turn round to get off, and the bots can't. Put such a ladder on a post facing the wall, or give it `bots="down"`; and put a parapet over a hatch on an open top, or the climber walks straight over the edge.
- Bots get stuck where a lift or a doorway lets them off onto something that only goes down (a glass roof): check the bots run (`custom-spires-bots`) for still stretches.
- Weapons draw the bots: keep them off ladder feet and out of sight through glass the bots can't get past.
- A teleporter's arrival keeps the player's momentum: leave 2 m before an edge.

Setup, once:
```
tools\models\pdunpack\pdunpack.exe pack game\DataFiles\PackedSegFile all F:\Workspace\pd-unpack\files
```
Then run the scripts with `python -I tools\maps\<script>.py F:\Workspace\pd-unpack\files`.
