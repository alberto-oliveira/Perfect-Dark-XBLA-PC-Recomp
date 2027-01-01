"""Tower: the first Blender blockout, made from the user's sketch (Tower.drawio.svg).

Run with Blender (no UI needed):
    blender -b --factory-startup --python tools/maps/mockups/tower/make_tower_blend.py

It writes tower.blend next to this script, plus three preview images (top, side,
perspective) in previews/. After the first run the .blend is the design source: the
user refines it by hand, and this script is only kept to show how it started.

Conventions (tools/maps/BLENDER.md): 1 Blender m = 100 game units, north = +Y,
boxes not rotated, a room is its open space, object names are kind:label:flag:key=value.

The layout, bottom to top (heights are the floors, in m above the deadly abyss floor):
    0   death plane (the abyss floor)
    12  Hall 1 (32 x 32, Ruins stone)      + glass ring 1 around it, 4 glass bridges in
    18  Arena 1: Hall 1's roof, open to the sky at its edge, roofed by Hall 2 in the middle
    24  Hall 2 (24 x 24, bulletproof glass walls) + glass ring 2, 4 bridges
    30  Arena 2: Hall 2's roof
    35  Hall 3 (16 x 16, Skedar)            + glass ring 3, 4 bridges
    41  the Crown (Hall 3's roof, room "crown"), under the floating Skedar crystal
    46  the two towers' top perches
Four rock pillars stand from the abyss to the Roof; the elevator in the middle stops at
Hall 1, Hall 2, Hall 3 and the Roof (closed shaft through the arenas).
"""
import math
import os

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))

# ---------------------------------------------------------------- dimensions (m)
H1, H2, H3 = 16.0, 12.0, 8.0          # half widths of Hall 1, 2, 3
HALL1, ARENA1, HALL2, ARENA2, HALL3, ROOF, TOP = 12.0, 18.0, 24.0, 30.0, 35.0, 41.0, 46.0
RING_IN, RING_OUT = 20.0, 22.4        # the glass rings (2.4 m wide walkways)
BRIDGE = 2.4                          # bridge width
TW_IN, TW_OUT, TW_HALF = 22.4, 26.4, 2.0   # towers: x from TW_IN to TW_OUT, y +-TW_HALF
PILLAR, PILLAR_HALF = 7.0, 1.0        # rock pillars at (+-7, +-7), 2 x 2 m
DOOR_W, DOOR_H = 2.4, 2.6
SLAB = 0.4                            # wall / floor thickness used for doorway boxes

# ---------------------------------------------------------------- materials
# Material names say how a surface should look (the TEX table in the map script maps
# them to real textures later). The colours are only for the viewport.
MATS = {
    "ruins_stone":       (0.62, 0.52, 0.38, 0.30),   # Ruins arena: old stone walls (Hall 1, towers)
    "ruins_floor":       (0.50, 0.42, 0.30, 1.00),
    "skedar_floor":      (0.36, 0.30, 0.26, 0.30),   # Skedar arena: dark organic stone floors (arenas, roof)
    "skedar_wall":       (0.45, 0.20, 0.16, 0.30),   # Skedar arena: red-brown ribbed walls (Hall 3)
    "bulletproof_glass": (0.55, 0.80, 1.00, 0.25),   # Hall 2: see-through walls that stop shots
    "tower":             (0.66, 0.58, 0.46, 0.35),   # tower insides (Ruins)
    "tower_base":        (0.48, 0.40, 0.30, 1.00),
    "rock":              (0.94, 0.64, 0.04, 1.00),   # the rock pillars (orange in the sketch)
    "crate":             (0.35, 0.28, 0.22, 1.00),   # Skedar / Ruins cover blocks
    "glass_bridge":      (0.62, 0.62, 0.66, 0.55),   # the glass rings and bridges (grey in the sketch)
    "elevator":          (0.85, 0.00, 0.45, 1.00),   # pink in the sketch
    "door":              (0.20, 0.55, 0.25, 1.00),
    "ladder":            (0.10, 0.10, 0.10, 1.00),
    "mechanic":          (0.20, 0.90, 0.90, 1.00),   # teleporters, jump pads, lifts
    "marker_spawn":      (0.10, 0.40, 1.00, 1.00),
    "marker_weapon":     (1.00, 0.85, 0.10, 1.00),
    "light":             (1.00, 1.00, 0.70, 1.00),
    "crystal":           (0.62, 0.25, 0.95, 0.85),   # the floating Skedar crystal (decor)
    "death":             (1.00, 0.30, 0.30, 0.60),   # the death plane (sketch: pink band)
}

COLLECTIONS = ["Rooms", "Structure", "Glass bridges", "Doors", "Mechanics", "Markers", "Notes"]


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name in COLLECTIONS:
        c = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(c)
    for name, rgba in MATS.items():
        m = bpy.data.materials.new(name)
        m.diffuse_color = rgba                 # the viewport (Solid mode) colour
        if rgba[3] < 1.0:
            m.surface_render_method = "BLENDED"   # see-through in Material Preview too


def box(name, lo, hi, mat, coll, wire=False):
    """An axis-aligned box from corner lo to corner hi (x, y, z in m). The object's
    origin is the box's centre and its scale is 1, so it can be moved and resized
    in Blender with no transforms to apply."""
    c = [(a + b) / 2 for a, b in zip(lo, hi)]
    d = [(b - a) / 2 for a, b in zip(lo, hi)]
    verts = [(sx * d[0], sy * d[1], sz * d[2]) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    # vertex index = 4*ix + 2*iy + iz (i = 0 for -, 1 for +)
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    return mesh_object(name, verts, faces, c, mat, coll, wire)


def mesh_object(name, verts, faces, location, mat, coll, wire=False):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    me.materials.append(bpy.data.materials[mat])
    ob = bpy.data.objects.new(name, me)
    ob.location = location
    ob.show_wire = True                        # edges stay readable through see-through rooms
    if wire:
        ob.display_type = "WIRE"
    bpy.data.collections[coll].objects.link(ob)
    return ob


def marker(name, x, y, z, mat, coll="Markers", size=0.4):
    """A small cube standing on the floor at height z (markers are read by their foot)."""
    s = size / 2
    return box(name, (x - s, y - s, z), (x + s, y + s, z + size), mat, coll)


def pyramid(name, x, y, base_z, tip_z, half, mat, coll):
    """A square pyramid: base at base_z (half-width half), tip at tip_z (above or below)."""
    verts = [(-half, -half, 0), (half, -half, 0), (half, half, 0), (-half, half, 0), (0, 0, tip_z - base_z)]
    faces = [(0, 1, 2, 3), (0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)]
    return mesh_object(name, verts, faces, (x, y, base_z), mat, coll)


# ---------------------------------------------------------------- the map
def rooms():
    box("room:hall1", (-H1, -H1, HALL1), (H1, H1, ARENA1), "ruins_stone", "Rooms")
    box("room:arena1:sky", (-H1, -H1, ARENA1), (H1, H1, HALL2), "skedar_floor", "Rooms")
    box("room:hall2", (-H2, -H2, HALL2), (H2, H2, ARENA2), "bulletproof_glass", "Rooms")
    box("room:arena2:sky", (-H2, -H2, ARENA2), (H2, H2, HALL3), "skedar_floor", "Rooms")
    box("room:hall3", (-H3, -H3, HALL3), (H3, H3, ROOF), "skedar_wall", "Rooms")
    box("room:crown:sky", (-H3, -H3, ROOF), (H3, H3, TOP), "skedar_floor", "Rooms")

    # West tower: one room per storey (a ladder and a hatch between storeys), a door
    # onto every level. East tower: one shaft with a platform lift stopping at the
    # three rings and the top.
    stops = [HALL1, ARENA1, HALL2, ARENA2, HALL3, ROOF, TOP]
    for k in range(len(stops) - 1):
        box(f"room:towerW{k + 1}", (-TW_OUT, -TW_HALF, stops[k]), (-TW_IN, TW_HALF, stops[k + 1]), "tower", "Rooms")
    box("room:towerE", (TW_IN, -TW_HALF, HALL1), (TW_OUT, TW_HALF, TOP), "tower", "Rooms")
    for side, x0, x1 in (("W", -TW_OUT, -TW_IN), ("E", TW_IN, TW_OUT)):
        box(f"room:tower{side}_top:sky", (x0, -TW_HALF, TOP), (x1, TW_HALF, TOP + 2.5), "tower", "Rooms")


def structure():
    # the four rock pillars, from the abyss floor to the Roof (cover in every hall)
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * PILLAR, sy * PILLAR
            box("block:pillar", (x - PILLAR_HALF, y - PILLAR_HALF, 0), (x + PILLAR_HALF, y + PILLAR_HALF, ROOF), "rock", "Structure")
    # the towers' feet, down into the abyss
    for x0, x1 in ((-TW_OUT, -TW_IN), (TW_IN, TW_OUT)):
        box("block:tower_base", (x0, -TW_HALF, 0), (x1, TW_HALF, HALL1), "tower_base", "Structure")

    # Hall 1: Ruins rubble as cover
    for (x, y, w, d, h) in ((-11, -5, 3.0, 1.5, 1.4), (11, 5, 3.0, 1.5, 1.4), (5, -11, 1.5, 3.0, 1.4), (-5, 11, 1.5, 3.0, 1.4),
                            (-12.5, 12.5, 2.0, 2.0, 1.0), (12.5, -12.5, 2.0, 2.0, 1.0)):
        box("block:crate", (x - w / 2, y - d / 2, HALL1), (x + w / 2, y + d / 2, HALL1 + h), "crate", "Structure")
    # Hall 1 -> Arena 1: stairs along the north wall, rising east to a hatch
    box("ramp:up=e:stairs", (-8, 12.6, HALL1), (8, 15.0, ARENA1), "ruins_floor", "Structure")

    # Arena 1: crates under Hall 2, low walls in the open margin
    for (x, y) in ((-10, 3), (10, -3), (3, 10), (-3, -10)):
        box("block:crate", (x - 0.75, y - 0.75, ARENA1), (x + 0.75, y + 0.75, ARENA1 + 1.2), "crate", "Structure")
    for (x, y, w, d) in ((-14, -9, 1.0, 4.0), (14, 9, 1.0, 4.0), (9, -14, 4.0, 1.0), (-9, 14, 4.0, 1.0)):
        box("block:lowwall", (x - w / 2, y - d / 2, ARENA1), (x + w / 2, y + d / 2, ARENA1 + 1.1), "crate", "Structure")

    # Hall 2 -> Arena 2: stairs along the south wall, rising west to a hatch
    box("ramp:up=w:stairs", (-6, -11.4, HALL2), (6, -9.0, ARENA2), "skedar_floor", "Structure")
    for (x, y) in ((-3.5, 3.5), (3.5, 3.5)):
        box("block:crate", (x - 0.75, y - 0.75, HALL2), (x + 0.75, y + 0.75, HALL2 + 1.2), "crate", "Structure")

    # Arena 2: a few crates
    for (x, y) in ((-9.5, -3), (9.5, 3), (-3, 9.5)):
        box("block:crate", (x - 0.75, y - 0.75, ARENA2), (x + 0.75, y + 0.75, ARENA2 + 1.2), "crate", "Structure")

    # Roof: four low parapet stubs to fight around the crystal
    for (x, y, w, d) in ((-5, 0, 0.8, 3.0), (5, 0, 0.8, 3.0), (0, 5, 3.0, 0.8), (0, -5, 3.0, 0.8)):
        box("block:parapet", (x - w / 2, y - d / 2, ROOF), (x + w / 2, y + d / 2, ROOF + 1.1), "crate", "Structure")


def glass():
    t = 0.1                                    # glass floors: the box's TOP is the walkway
    for level in (HALL1, HALL2, HALL3):
        lo_z, hi_z = level - t, level
        # the ring: north and south strips run the full width, east and west between them
        box("glass:floor:ring", (-RING_OUT, RING_IN, lo_z), (RING_OUT, RING_OUT, hi_z), "glass_bridge", "Glass bridges")
        box("glass:floor:ring", (-RING_OUT, -RING_OUT, lo_z), (RING_OUT, -RING_IN, hi_z), "glass_bridge", "Glass bridges")
        box("glass:floor:ring", (RING_IN, -RING_IN, lo_z), (RING_OUT, RING_IN, hi_z), "glass_bridge", "Glass bridges")
        box("glass:floor:ring", (-RING_OUT, -RING_IN, lo_z), (-RING_IN, RING_IN, hi_z), "glass_bridge", "Glass bridges")
        # four bridges from the hall's doors out to the ring
        h = {HALL1: H1, HALL2: H2, HALL3: H3}[level]
        b = BRIDGE / 2
        box("glass:floor:bridge", (-b, h, lo_z), (b, RING_IN, hi_z), "glass_bridge", "Glass bridges")
        box("glass:floor:bridge", (-b, -RING_IN, lo_z), (b, -h, hi_z), "glass_bridge", "Glass bridges")
        box("glass:floor:bridge", (h, -b, lo_z), (RING_IN, b, hi_z), "glass_bridge", "Glass bridges")
        box("glass:floor:bridge", (-RING_IN, -b, lo_z), (-h, b, hi_z), "glass_bridge", "Glass bridges")
    # from the west tower to the arenas and the Roof (they pass over the ring below)
    for level, h in ((ARENA1, H1), (ARENA2, H2), (ROOF, H3)):
        box("glass:floor:bridge", (-TW_IN, -BRIDGE / 2, level - t), (-h, BRIDGE / 2, level), "glass_bridge", "Glass bridges")


def doors():
    def doorway(name, side, h, z):
        """A box in the wall on that side of a square room of half width h."""
        w, s = DOOR_W / 2, SLAB / 2
        if side == "n":
            lo, hi = (-w, h - s, z), (w, h + s, z + DOOR_H)
        elif side == "s":
            lo, hi = (-w, -h - s, z), (w, -h + s, z + DOOR_H)
        elif side == "e":
            lo, hi = (h - s, -w, z), (h + s, w, z + DOOR_H)
        else:
            lo, hi = (-h - s, -w, z), (-h + s, w, z + DOOR_H)
        box(name, lo, hi, "door", "Doors")

    # Hall 1 (Ruins): open doorways, the rusty Ruins door on the west
    doorway("door", "n", H1, HALL1)
    doorway("door", "s", H1, HALL1)
    doorway("door", "e", H1, HALL1)
    doorway("door:rusty", "w", H1, HALL1)
    # Hall 2 (glass): sliding doors
    for side in "nsew":
        doorway("door:auto", side, H2, HALL2)
    # Hall 3 (Skedar): sliding doors
    for side in "nsew":
        doorway("door:auto", side, H3, HALL3)
    # Arena 1 / 2 / Roof: no walls, the west bridge just arrives

    # hatches in the ceilings, above the stairs' tops and the Hall 3 ladder
    s = SLAB / 2
    box("door:hatch", (5.0, 12.6, ARENA1 - s), (8.0, 15.0, ARENA1 + s), "door", "Doors")
    box("door:hatch", (-6.0, -11.4, ARENA2 - s), (-3.0, -9.0, ARENA2 + s), "door", "Doors")
    box("door:hatch", (-1.0, 6.4, ROOF - s), (1.0, 8.0, ROOF + s), "door", "Doors")

    # West tower: a doorway on its east face at every level, a hatch above each storey
    stops = [HALL1, ARENA1, HALL2, ARENA2, HALL3, ROOF]
    for z in stops:
        box("door", (-TW_IN - s, -DOOR_W / 2, z), (-TW_IN + s, DOOR_W / 2, z + DOOR_H), "door", "Doors")
    for z in stops[1:] + [TOP]:
        box("door:hatch", (-TW_OUT, -0.8, z - s), (-TW_OUT + 1.2, 0.8, z + s), "door", "Doors")
    # East tower: doorways onto the three rings (the lift's stops)
    for z in (HALL1, HALL2, HALL3):
        box("door", (TW_IN - s, -DOOR_W / 2, z), (TW_IN + s, DOOR_W / 2, z + DOOR_H), "door", "Doors")
    box("door:hatch", (TW_IN + 0.5, -1.5, TOP - s), (TW_OUT - 0.5, 1.5, TOP + s), "door", "Doors")


def mechanics():
    # the elevator (Grid's enclosed one): Hall 1, Hall 2, Hall 3, Roof; doors north
    box("elevator:doors=n", (-1.5, -1.6, HALL1), (1.5, 1.6, ROOF + 2.6), "elevator", "Mechanics")

    # West tower ladders, one per storey, against the west wall
    stops = [HALL1, ARENA1, HALL2, ARENA2, HALL3, ROOF, TOP]
    for k in range(len(stops) - 1):
        box("ladder:face=e", (-TW_OUT, -0.6, stops[k]), (-TW_OUT + 0.15, 0.6, stops[k + 1]), "ladder", "Mechanics")
    # Hall 3 -> Roof ladder (north wall, under the hatch)
    box("ladder:face=s", (-0.6, 7.85, HALL3), (0.6, 8.0, ROOF), "ladder", "Mechanics")

    # East tower lift: platform at Hall 1's level, its stop marker at the top
    box("lift:TE", (TW_IN + 0.5, -1.5, HALL1 - 0.2), (TW_OUT - 0.5, 1.5, HALL1), "mechanic", "Mechanics")
    marker("lift:TE:stop", (TW_IN + TW_OUT) / 2, 0, TOP, "mechanic", "Mechanics")

    # Teleporters (one way): ring 1 north -> Arena 2 north; ring 2 south -> the Roof
    r = (RING_IN + RING_OUT) / 2
    marker("teleport:T1", -8, r, HALL1, "mechanic", "Mechanics", size=1.2)
    marker("teleport:T1:dest:face=s", 0, 10.0, ARENA2, "mechanic", "Mechanics", size=0.6)
    marker("teleport:T2", 8, -r, HALL2, "mechanic", "Mechanics", size=1.2)
    marker("teleport:T2:dest:face=n", 0, -6.5, ROOF, "mechanic", "Mechanics", size=0.6)

    # Jump pads on the east side of the rings, up onto the level above
    marker("jumppad:J1:apex=3", r, -8, HALL1, "mechanic", "Mechanics", size=1.2)
    marker("jumppad:J1:target", 13, -8, ARENA1, "mechanic", "Mechanics", size=0.6)
    marker("jumppad:J2:apex=3", r, 8, HALL2, "mechanic", "Mechanics", size=1.2)
    marker("jumppad:J2:target", 10, 8, ARENA2, "mechanic", "Mechanics", size=0.6)
    marker("jumppad:J3:apex=3", r, -6, HALL3, "mechanic", "Mechanics", size=1.2)
    marker("jumppad:J3:target", 6, -6, ROOF, "mechanic", "Mechanics", size=0.6)


def markers():
    tx = (TW_IN + TW_OUT) / 2
    spawns = [  # x, y, z, facing
        (-12, -12, HALL1, "n"), (12, 12, HALL1, "s"), (12, -9, HALL1, "w"),
        (-12, 6, ARENA1, "e"), (12, -6, ARENA1, "w"),
        (-9, 9, HALL2, "e"), (9, -9, HALL2, "w"),
        (9, -9, ARENA2, "n"),
        (-5, 5, HALL3, "s"),
        (0, -21.2, HALL1, "n"), (0, 21.2, HALL2, "s"),
        (tx, 0, HALL1, "w"),
    ]
    for x, y, z, f in spawns:
        marker(f"spawn:face={f}", x, y, z, "marker_spawn")

    weapons = [
        (0, -12, HALL1), (-12, 0, HALL1), (8, 12, HALL1), (14, -2, HALL1),
        (0, 12, ARENA1), (-12, -12, ARENA1), (12, 12, ARENA1),
        (-6, -6, HALL2), (6, 6, HALL2),
        (-9, 9, ARENA2), (9, -9, ARENA2),
        (4, 4, HALL3), (-4, -4, HALL3),
        (0, 3, ROOF),
        (-tx, 0, TOP), (tx, 0, TOP),
    ]
    for x, y, z in weapons:
        marker("weapon", x, y, z, "marker_weapon", size=0.3)

    lights = [
        ("light:amber:r=10", -9, -9, ARENA1 - 0.8), ("light:amber:r=10", 9, 9, ARENA1 - 0.8),
        ("light:cyan:r=10", 0, 0, ARENA2 - 0.8),
        ("light:violet:r=8", 0, 0, ROOF - 0.8),
        ("light:violet:r=14", 0, 0, ROOF + 4.0),     # the crystal's glow on the Roof
        ("light:red:r=4", -tx, 0, TOP + 2.0), ("light:red:r=4", tx, 0, TOP + 2.0),
    ]
    for name, x, y, z in lights:
        marker(name, x, y, z, "light", size=0.3)


def notes():
    # the abyss floor: falling here kills
    box("note:death_plane", (-30, -30, -0.2), (30, 30, 0), "death", "Notes")
    # the floating Skedar crystal over the Roof (the sketch's two triangles): decor,
    # made later from boxes or a model; its bottom tip hangs just over the elevator
    pyramid("note:crystal_low", 0, 0, 52.0, ROOF + 3.4, 3.0, "crystal", "Notes")
    pyramid("note:crystal_high", 0, 0, 52.0, 72.0, 3.0, "crystal", "Notes")

    text = bpy.data.texts.new("TOWER_NOTES")
    text.write(__doc__ + """
Look and feel (from the user's brief):
  - Walls, doors etc. in the style of the Skedar and Ruins arenas; sky = the Skedar arena's.
  - Pink = the elevator, orange = rock pillars, grey = glass bridges.
Open points for the build:
  - The air outside the halls (where the rings and bridges hang) still has to be made of
    open-sky rooms; the map script will generate them around the tower.
  - Players must be able to walk off the arenas' edges and the bridges and fall.
  - Hall 2's walls: bulletproof glass (see-through, unbreakable).
  - The elevator's shaft is closed where it passes Arena 1 and Arena 2.
  - The east tower's lift stops at 12, 24, 35 and 46 (the mockup only marks 12 and 46).
  - The towers' ladders and hatches follow Spires' hollow_tower().
""")


def viewport():
    """Solid mode coloured by material, a far clip end, and a view of the whole tower."""
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type != "VIEW_3D":
                continue
            for space in area.spaces:
                if space.type == "VIEW_3D":
                    space.shading.type = "SOLID"
                    space.shading.color_type = "MATERIAL"
                    space.clip_end = 2000
                    r3d = space.region_3d
                    r3d.view_location = (0, 0, 25)
                    r3d.view_distance = 110


def previews():
    """Three Workbench renders to check the blockout: top, side (from the south), 3/4."""
    scn = bpy.context.scene
    scn.render.engine = "BLENDER_WORKBENCH"
    scn.display.shading.color_type = "MATERIAL"
    scn.display.shading.show_object_outline = True
    scn.render.resolution_x, scn.render.resolution_y = 1400, 1050
    scn.render.film_transparent = False
    world = bpy.data.worlds.new("World")
    scn.world = world
    world.color = (0.08, 0.06, 0.10)
    out = os.path.join(HERE, "previews")
    os.makedirs(out, exist_ok=True)
    cam_data = bpy.data.cameras.new("cam")
    cam = bpy.data.objects.new("preview_cam", cam_data)
    scn.collection.objects.link(cam)
    scn.camera = cam
    shots = [
        ("top", "ORTHO", (0, 0, 120), (0, 0, 0), 62),
        ("side", "ORTHO", (0, -120, 36), (math.radians(90), 0, 0), 100),
        ("persp", "PERSP", (105, -125, 85), None, 0),
    ]
    for name, kind, loc, rot, ortho in shots:
        cam_data.type = kind
        if ortho:
            cam_data.ortho_scale = ortho
        cam_data.clip_end = 1000
        cam.location = loc
        if rot is None:   # aim at the tower's middle
            from mathutils import Vector
            rot = (Vector((0, 0, 30)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        cam.rotation_euler = rot
        scn.render.filepath = os.path.join(out, f"{name}.png")
        bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)


def main():
    reset()
    bpy.context.scene.unit_settings.system = "METRIC"
    rooms()
    structure()
    glass()
    doors()
    mechanics()
    markers()
    notes()
    viewport()
    previews()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "tower.blend"))


main()
