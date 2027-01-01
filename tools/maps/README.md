# tools/maps: custom map tools

The custom maps mod (`docs/plans/custom-maps.md`). The file formats and design metrics are in `docs/research/stage-files.md`.

| File | What it does |
|---|---|
| `pdmap/` | Reads and writes PD stage files: `bg.py` (rooms, portals, display lists), `tiles.py` (collision), `pads.py` (pads, bot waypoints), `setup.py` (spawns), `rzip.py` (Rare's compression), `stages.py` (the arenas and the free stage slots), `binio.py` (big-endian helpers). |
| `check_vanilla.py [files dir]` | Round-trips the 16 vanilla arenas through `pdmap` and lists what their display lists use. It must say `FAILURES: 0` after any change to `pdmap`. |
| `metrics.py [files dir]` | Design metrics of the vanilla arenas (size, levels, floor per room, loops, routes between spawns, light), grouped by the arenas we like and dislike. `--map <folder>` measures one of our maps against the targets. |
| `view.py <map>` | **The viewer**: the map in the browser with its real light, and notes on it. See below. |
| `trenchbroom/install.py` | Installs or updates TrenchBroom's Perfect Dark profile (`pd.fgd`: every entity and its settings). See below. |
| `fit.py <map>` | Fits the textures of a `.map` to its walls at the sizes Rare used. See below. |
| `to_map.py <map>` | Turns a map script into its first `.map`, once. |
| `checks.py`, `texrules.py` | What `export.py` and the viewer check by themselves (flicker, holes, backs of walls, texture sizes, a room moved by accident); how large and where Rare used each texture (`data/texrules.json`). |
| `export.py <.map or map script> [out]` | Builds a map into a custom map folder (`game/DataFiles/custom_maps/<name>`: bg, tiles, pads, setup, map.txt, preview.png, report.txt). |
| `maps/` | The maps: `tower.map` is the Tower (`tower.py` was its script and isn't run any more; `tower_dress.py`, `tower_round1.py` and `tower_round2.py` are how it got its look by code). The map scripts: `atrium.py` and `spires.py` (the finished maps), `range.py` (the Sniper Range, the sniper's test map) and `hello.py` (the smallest example). Only the Atrium and Spires are installed in `game/DataFiles/custom_maps`; the Sniper Range and the Tower are parked in `game/DataFiles/custom_maps_off` (move a folder back to load it). Maps load in folder order after the Solo Missions, so test scenarios find a map's Arena row with `choosestage 825DDF58 <stage>` rather than a row number. The pilot, Proving Grounds, which uses every mechanic (lift, laser gate, pit, jump pad, gravity zone), is kept in `tools/debug-bank/custom-maps-dev-scenarios/pilot.py`. |
| `from_obj.py <mockup.obj>` | A starter map script from a Blender mockup exported as OBJ (`BLENDER.md`: how to model, name and export it; `examples/mockup.obj`). |
| `copy_arena.py`, `texture_sheet.py` | A vanilla arena as a custom map (loader tests); contact sheets of the textures vanilla rooms use. |

## Working on a map

A map is a TrenchBroom file, `maps/<name>.map`. The round, without the game:
1. `python tools\maps\view.py tower` opens the map in the browser. Walk through it, leave notes.
2. Change `maps/tower.map` in TrenchBroom (or by code) and save. The page rebuilds by itself: a quick version first, then the one with the finer light, the simulants' paths and the checks.
3. `python tools\maps\fit.py tower` fits the textures of whatever is new. In TrenchBroom: File > Reload.
4. `python tools\maps\export.py tools\maps\maps\tower.map` puts it in the game, for feel, combat and simulants.

### The viewer

`view.py` takes a map in `maps/` (its `.map` if there is one), any `.map` or script, or one of the game's own arenas by name (`felicity`), to compare. It runs on this PC only.
- **Move:** click the view and the mouse looks around as in the game, Esc frees it. WASD moves, Shift for faster, `Q`/`E` down and up. `F` switches between walking, with the map's collision, and flying. `H` hides the panels.
- **Modes** (`1`-`6`): textured, light only, collision, the simulants' paths, problems... Problems jump to their spot when clicked.
- **Notes:** while looking around, a click pins a note on what the ring in the middle is over; `P` draws over the view. A note keeps its place, camera, room, texture and picture, in `maps/<name>.notes/` (not in git: the pictures show the game's textures).
- Claude reads them with `view.py tower --notes` and answers with `view.py tower --answer 3 "text"`. The answer shows up on the page; "Mark OK" closes the note, a reply opens it again.
- Doors, glass and lifts are simple shapes, and the sky is a plain colour.

The textures come from `F:\Workspace\pd-unpack`: `png\` (made with `--opaque`) and, for the see-through ones, `png-alpha\` (the same without it):
```
python -I tools\models\textures.py game\DataFiles\Textures.raw F:\Workspace\pd-unpack\tex F:\Workspace\pd-unpack\png all --opaque
```

### TrenchBroom

Once: `python tools\maps\trenchbroom\install.py` with TrenchBroom closed, then Preferences > Games > Perfect Dark > Game Path = the folder it prints. Your maps there and your settings stay as they are. How a `.map` describes a stage:

| In TrenchBroom | In the game |
|---|---|
| Ordinary pieces, one **layer** per room | walls, floors, props: drawn and solid, at any angle |
| `pd_room`: one box, in the hidden, locked "Rooms" layer | the unit the game draws and lights. Pieces may run through several |
| Nothing: where two rooms touch (or stand up to 120 cm apart) with no piece between | the opening, found by itself |
| `pd_door`, `pd_glass`, `pd_laser` (a thin piece in an opening); `pd_glass` also free or as a floor, turned if you like | doors, glass, laser gates |
| `pd_lift`, `pd_ladder`, `pd_teleport`, `pd_jumppad`, `pd_zone`, `pd_drop` | the mechanics, and what the simulants need to know about them |
| `pd_detail` | drawn, not solid |
| `pd_deadly` | a floor inside it kills |
| texture `pd/barrier`, `pd/ramp`, `pd/skip` | an invisible wall; a smooth slope over stairs; a side nobody sees |
| `pd_light`, `pd_sun`, `pd_spawn`, `pd_weapon`, `pd_note` | as named. `pd_sun` turns on the finer light (shadows, dark corners), with or without a sun |

- 1 unit is 2.5 cm: grids of 8 and 16 are 20 and 40 cm. North is up in the top view.
- Where two pieces lie in the same place, the later one in the file is drawn.
- Put new pieces in their room's layer (right-click the layer > Make active). Dragging a whole layer by accident is easy: the checks say so.

### Textures that fit

What made our maps look wallpapered: pictures at sizes Rare never used, cut off anywhere. `fit.py` gives each surface a whole number of panels from edge to edge, as near as possible to the size Rare usually drew that texture. It leaves alone what you aligned by hand, and everything that touches it in one plane; "Reset" in the Face tab hands a side back to it. It remembers its own work in `maps/<name>.fitted.json`.
- Use textures where Rare did: the report says when a wall texture is on a floor. `data/texrules.json` has floor/wall/ceiling shares and sizes.
- Rooms need more than one texture a wall: a foot, a band, something above, and pilasters or frames where things meet. `maps/tower_dress.py` has the recipe of Ruins and Skedar.
- Boxes alone look like boxes: cut corners, sloped cornices, brackets and mouldings. `maps/tower_round1.py` has functions for them (`hull`, `moulding`, `cut_plane`, `railing`).
- Rails and posts are `pd_detail`. A piece thinner than 30 cm there casts no shadow. Rare hung some panels upside down (`02EA`, `02EF`).
- A room has 64 light colours at most; the exporter picks the best 64.

**Textures of our own:** `textures/make.py` draws them and packs them for the game (to `game/DataFiles/override`, which everybody in a match needs); `textures/own.json` lists them. The game takes no new textures, so each one replaces one that no match draws: check with `tools/models/slot_users.py`, and look for "new header" in the game's log. The map's `pd_glow` lists textures drawn at full brightness whatever the light, such as the Tower's pit and pads.

## Writing a map as a script (`pdmap/geom.py`)

The older way, still how the Atrium and Spires are made. `to_map.py` turns a script into a `.map` when a map should move on to the editor.

A map is rooms (boxes of open space) joined by openings. What a script can use:
- `Map.room(name, lo, hi, floor, wall, ceiling, wall_lower=(tex, height))`: `ceiling=None` leaves it open to `Map.sky` (one of `geom.SKIES`: `sunset`, `blue_day`, `night`...).
- Rooms can touch, or stand up to `MAX_WALL` apart: a doorway between them then runs through the wall, with jambs, lintel and sill. Use 40 for walls and floor slabs.
- Openings: `Map.door` (`slider=True` adds a sliding door; `auto=False` makes it one you open with Use; `rusty=True` Ruins' door that sticks; `a52=True` Area 52's split door), `Map.glass_window`, `Map.laser_gate`, `Map.connect` (holes, e.g. for stairs and hatches).
- Lifts: `Map.lift` (an open platform through floor holes, 2-4 stops), `Map.elevator` (Grid's enclosed cab with doors at each stop; it cycles by itself), `Map.shuttle` (a doorless platform between two points, also sideways; it doesn't wait at its stops).
- Solids in a room: `block` (crates, pilasters, beams with `collide=False`; faces against the room's walls are left out), `ramp` (`stairs=True`), `pit`, `decal`, `ladder` (`face=` on a post; `bots=False` or `"down"`), `teleporter`, `jump_pad`; `Map.zone` (gravity, speed); `Map.flat_glass` (a breakable skylight); `Map.glass_pane` (Grid's breakable glass floor or wall, `walkable=False` for a roof).
- `Map.spawn`, `Map.weapon`. Bots' waypoints are generated (ladders, lifts and teleporters get theirs); `Map.drop` adds a one-way link off an edge. The report warns about separate islands and says where the big ones are.
- **Triangles: the game draws at most 16,666 in a frame.** Keep an open map below about 15,500 in all; the report gives the number and warns. What helps: trims as `pd_detail` (a solid piece cuts up the walls behind it), nothing across the line between two rooms (it is drawn in two halves), `pd/skip` on sides nobody sees, `pd_cell` on the map and on single `pd_room`s (larger lighting pieces).
- A big map: `Map(name, cell=360)`. A room's vertices must stay under 5461 (64 KB): the report warns.
- The light bake: `Map.bake = Bake(...)` (`pdmap/bake.py`) lights the vertices with ray tests against the map's own faces: shadows from every light (`shadow_keep`, the share a shadowed vertex keeps), an optional sun (`sun` the direction toward it, `sun_colour`, `sun_strength`) that reaches only what sees the sky that way, and corner occlusion (`ao`, `ao_dist`). `ambient_gain` gives back what shadows take: the report's first line compares the average brightness with the plain bake's, aim for about the same. The Atrium and Spires have one; their builds from before it are kept in `custom_maps_off/atrium_classic` and `spires_classic`.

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
Then run the scripts with `python tools\maps\<script>.py F:\Workspace\pd-unpack\files`. They need numpy and Pillow (and no `-I`, which hides them when installed with `pip --user`).
