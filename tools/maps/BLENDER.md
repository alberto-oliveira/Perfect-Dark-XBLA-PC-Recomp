# A map mockup in Blender

How to block out a custom map in Blender so it can be turned into a map script. The
result is a starting point that builds and loads; textures, lights and details are
refined in the script afterwards (`README.md`, "Writing a map").

```
python -I tools\maps\from_obj.py mymap.obj [tools\maps\maps\mymap.py] [--name "My Map"]
python -I tools\maps\export.py tools\maps\maps\mymap.py
```

`from_obj.py` prints what it couldn't place (`TODO:` lines, also at the end of the
script). `examples/mockup.obj` is a small mockup using most of the kinds below.

## Modelling

- **Scale: 1 m in Blender = 100 game units.** A player is about 2 m tall, a doorway
  2.6 m, a corridor 2.4 m wide, a stair step 0.25 m. Spires' chasms are 16 m across.
- **North is Blender's +Y**, as seen in the top view (numpad 7). In the game the map
  looks the same as in that view (not mirrored). Compass letters in names (`n`, `e`,
  `s`, `w`) mean the directions of that view.
- **Boxes, not rotated.** The map toolkit builds from axis-aligned boxes: model with
  cubes, scaled but not rotated. Only each object's bounding box is read, so a wedge for
  a ramp is fine (its box is the ramp's).
- **A room is its space, not its walls**: one box for the air players move through.
  Walls, floor and ceiling are made around it. Two rooms share a doorway or window when
  they touch or stand up to 1.2 m apart (a wall's thickness: 0.4 m is usual).
- Rooms can't overlap. A tall hall with a gallery is one room with a slab (`block`)
  inside it; a room above another sits on top of it (its floor = the other's ceiling).
- **Markers are small cubes** (OBJ doesn't export Empties): a spawn, a weapon, a lift's
  stop, a teleporter's destination. Their bottom is the floor they stand on.
- Apply all transforms (Ctrl+A > All Transforms) and modifiers before exporting.

## Names

The object's name says what it is and how it's set up: `kind:label:flag:key=value`,
in any order after the kind. Blender's `.001` suffixes are ignored.

| Name | What it becomes |
|---|---|
| `room:hall` | a room called "hall" |
| `room:yard:sky` | a room open to the sky (no ceiling) |
| `room:roof:sky:open=ns` | ...and with its north and south sides open (an invisible barrier, the view goes on) |
| `block`, `block:crate` | a solid box (crates, pillars, slabs, galleries, platforms) |
| `block:nocollide` | drawn only (beams and pipes overhead) |
| `ramp:up=w`, `ramp:up=n:stairs` | a ramp rising towards that side; stairs |
| `door` | a doorway with no door (a box in the wall between two rooms, as big as the hole) |
| `door:auto`, `door:manual` | a sliding door, automatic or opened with Use |
| `door:a52`, `door:rusty` | Area 52's split door; Ruins' door that sticks |
| `window:glass` | a breakable window (a box in the wall, as big as the glass) |
| `laser` | a laser gate in a doorway |
| `glass:floor`, `glass:roof` | Grid's breakable glass floor (its box's top); a glass roof the bots keep off |
| `glass:wall` | an upright breakable pane (a thin box) |
| `ladder:face=w` | a ladder (a thin box against a wall or post); `face` = the side the climber stands on. He steps off forwards over the top, so the wall behind it must end there |
| `lift:A` + `lift:A:stop` | a platform lift: the box is the platform at one stop, the marker stands at the other |
| `elevator:doors=n` | Grid's enclosed elevator: a box through the 2-4 rooms it serves, doors on that side |
| `teleport:T1` + `teleport:T1:dest:face=e` | a teleporter pad and where it sends you, facing that way |
| `jumppad:J1:apex=3` + `jumppad:J1:target` | a jump pad, its landing spot, how high it throws (m) |
| `spawn:face=n` | a player spawn, facing that way |
| `weapon` | a weapon spot |
| `light:red:r=6`, `light:255,200,120` | a lamp (white, warm, cold, red, green, blue, cyan, amber, violet, teal, or r,g,b), radius in m |
| `note:anything` | left out: for your own reference |

Each room also gets one white lamp near its ceiling; add `light` objects for the rest.

## Materials

Name materials for how things should **look**, by area: `W_floor`, `W_wall`, `facade`,
`steel`, `rock`... The script gives each material a placeholder texture in a `TEX`
table at its top, to be replaced with real ones (`texture_sheet.py` makes contact
sheets of the vanilla textures; or name a vanilla stage's look, "Area 52's floor",
and pick from there). Glass, doors and lasers need no material: their kind says it.

A room's box takes one material, used for its floor, walls and ceiling; refine them in
the script (the band along the walls' bottom, the ceiling).

## Exporting

File > Export > Wavefront (.obj):
- Include: **Selection Only** (if you have reference objects), **Objects as OBJ Objects**.
- Transform: Scale 1, Forward **-Z**, Up **Y** (the defaults).
- Geometry: **no normals, no UV coordinates** (not used; the file stays small). Apply Modifiers.
- Materials: **Export** on (the names are what's read).

Along with the OBJ, a top and a side view (screenshots or sketches) help: they show
what the boxes don't, such as which routes are meant to connect and what is hidden from
where.
