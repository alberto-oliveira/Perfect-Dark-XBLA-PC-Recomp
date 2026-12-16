"""Tower v3: the user's hand-edited v2 (tower_v2.obj), squared up and completed.

Run with Blender (no UI needed):
    blender -b --factory-startup --python tools/maps/mockups/tower/make_tower_v3_blend.py

It writes tower_v3.blend and tower_v3.obj next to this script, plus three preview
images (previews/v3_top.png, v3_side.png, v3_persp.png).

What v2 changed from v1 (make_tower_blend.py), and what v3 keeps of it:
  - Four towers instead of two: W and S are ladder towers (a room per storey, a door
    onto every level), E and N are lift towers (one shaft, a platform lift).
  - The glass rings turned 45 degrees (a diamond). v3: ring 1 (level 12) stays a square
    (a diamond would cut through Hall 1's corners); rings 2 and 3 are diamonds whose
    corners run into the towers' sides, onto stone balconies by side doors.
  - The hall bridges reach the towers.
What v3 adds or fixes:
  - Everything snapped back to symmetry (towers at 22.4..26.4 m out, 4 m wide).
  - The S tower gets bridges to Arena 1, Arena 2 and the Crown, like the W tower.
  - Teleporters and jump pads stand on solid floor (they are decals on a room's floor,
    glass is an object): jump pads on the E tower's south balconies, teleporters in
    Halls 1 and 2.
  - Stairs that blocked Hall 1's north door and Hall 2's south door moved along their
    walls; the Hall 3 -> Crown ladder moved off the north door; an Arena 2 spawn that
    stood on a weapon moved.

Conventions (tools/maps/BLENDER.md): 1 Blender m = 100 game units, north = +Y,
object names are kind:label:flag:key=value. One exception to "boxes, not rotated":
the diamond rings' panes are boxes turned 45 degrees about Z (named glass:floor:ring2 /
ring3, the rotation kept on the object so they can be edited along their length).
from_obj.py reads only bounding boxes, so these need the map script's diagonal glass.
"""
import math
import os

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))

# ---------------------------------------------------------------- dimensions (m)
H1, H2, H3 = 16.0, 12.0, 8.0          # half widths of Hall 1, 2, 3
HALL1, ARENA1, HALL2, ARENA2, HALL3, CROWN, TOP = 12.0, 18.0, 24.0, 30.0, 35.0, 41.0, 46.0
HALF = {HALL1: H1, ARENA1: H1, HALL2: H2, ARENA2: H2, HALL3: H3, CROWN: H3}
RING1_IN, RING1_OUT = 20.0, 22.4      # ring 1: a square walkway, 2.4 m wide, touching the towers
# rings 2 and 3: diamonds |x| + |y| in [D_IN, D_OUT] (2.4 m wide across). D_IN clears Hall 2's
# corner wall (12.4 + 12.4 = 24.8); D_OUT reaches the towers' back corners (26.4 + 2.0 = 28.4).
D_IN, D_OUT = 25.0, 28.4
BRIDGE = 2.4                          # bridge width
TW_IN, TW_OUT, TW_HALF = 22.4, 26.4, 2.0   # towers: from 22.4 to 26.4 m out, 4 m wide
TW_MID = (TW_IN + TW_OUT) / 2         # 24.4
BAL_DEPTH, WALL = 3.0, 0.4            # balconies: 3 m out from a tower's side wall (0.4 m)
PILLAR, PILLAR_HALF = 7.0, 1.0        # rock pillars at (+-7, +-7), 2 x 2 m
DOOR_W, DOOR_H = 2.4, 2.6
SLAB = 0.4                            # wall / floor thickness used for doorway boxes

# The four towers. "out" is the unit vector from the middle to the tower, "side" the one
# along its side faces (out turned +90 degrees). A tower is a box from TW_IN to TW_OUT along
# out, +-TW_HALF along side.
TOWERS = {
    # name: (out, ladder tower?)
    "W": ((-1, 0), True),
    "S": ((0, -1), True),
    "E": ((1, 0), False),
    "N": ((0, 1), False),
}

# ---------------------------------------------------------------- materials
MATS = {
    "ruins_stone":       (0.62, 0.52, 0.38, 0.30),   # Ruins arena: old stone walls (Hall 1, towers)
    "ruins_floor":       (0.50, 0.42, 0.30, 1.00),
    "skedar_floor":      (0.36, 0.30, 0.26, 0.30),   # Skedar arena: dark organic stone floors (arenas, crown)
    "skedar_wall":       (0.45, 0.20, 0.16, 0.30),   # Skedar arena: red-brown ribbed walls (Hall 3)
    "bulletproof_glass": (0.55, 0.80, 1.00, 0.25),   # Hall 2: see-through walls that stop shots
    "tower":             (0.66, 0.58, 0.46, 0.35),   # tower insides (Ruins)
    "tower_base":        (0.48, 0.40, 0.30, 1.00),
    "balcony":           (0.55, 0.47, 0.35, 1.00),   # the towers' stone balconies (ring corners)
    "ring_stone":        (0.58, 0.50, 0.40, 1.00),   # unbreakable ring pieces in stone (Ruins)
    "window":            (0.70, 0.90, 1.00, 0.45),   # the halls' breakable windows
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
    "death":             (1.00, 0.30, 0.30, 0.60),   # the death plane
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
    """An axis-aligned box from corner lo to corner hi (x, y, z in m), origin at its
    centre, scale 1 (no transforms to apply)."""
    lo, hi = [min(a, b) for a, b in zip(lo, hi)], [max(a, b) for a, b in zip(lo, hi)]
    c = [(a + b) / 2 for a, b in zip(lo, hi)]
    d = [(b - a) / 2 for a, b in zip(lo, hi)]
    return box_at(name, c, d, mat, coll, wire)


def box_at(name, centre, half, mat, coll, wire=False, angle=0.0):
    """A box with its centre and half sizes, turned `angle` degrees about Z (kept as the
    object's rotation, so it stays easy to resize along its own axes)."""
    d = half
    verts = [(sx * d[0], sy * d[1], sz * d[2]) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    # vertex index = 4*ix + 2*iy + iz (i = 0 for -, 1 for +)
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    me.materials.append(bpy.data.materials[mat])
    ob = bpy.data.objects.new(name, me)
    ob.location = centre
    ob.rotation_euler = (0, 0, math.radians(angle))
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
    verts = [(-half, -half, 0), (half, -half, 0), (half, half, 0), (-half, half, 0), (0, 0, tip_z - base_z)]
    faces = [(0, 1, 2, 3), (0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)]
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    me.materials.append(bpy.data.materials[mat])
    ob = bpy.data.objects.new(name, me)
    ob.location = (x, y, base_z)
    ob.show_wire = True
    bpy.data.collections[coll].objects.link(ob)
    return ob


# ---------------------------------------------------------------- tower helpers
def tower_rect(out, a, b, s0, s1):
    """The box (lo, hi) in x, y for a tower-relative rect: from a to b metres out along
    `out`, from s0 to s1 along the tower's side axis."""
    ox, oy = out
    sx, sy = -oy, ox                           # the side axis: out turned +90 degrees
    pts = [(ox * r + sx * s, oy * r + sy * s) for r in (a, b) for s in (s0, s1)]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    return (min(xs), min(ys)), (max(xs), max(ys))


def tbox(name, out, a, b, s0, s1, z0, z1, mat, coll):
    (x0, y0), (x1, y1) = tower_rect(out, a, b, s0, s1)
    return box(name, (x0, y0, z0), (x1, y1, z1), mat, coll)


def compass(out):
    return {(-1, 0): "w", (1, 0): "e", (0, -1): "s", (0, 1): "n"}[out]


def inward(out):
    """The compass letter facing from a tower back to the middle."""
    return {(-1, 0): "e", (1, 0): "w", (0, -1): "n", (0, 1): "s"}[out]


# ---------------------------------------------------------------- the map
def rooms():
    box("room:hall1", (-H1, -H1, HALL1), (H1, H1, ARENA1), "ruins_stone", "Rooms")
    box("room:arena1:sky", (-H1, -H1, ARENA1), (H1, H1, HALL2), "skedar_floor", "Rooms")
    box("room:hall2", (-H2, -H2, HALL2), (H2, H2, ARENA2), "bulletproof_glass", "Rooms")
    box("room:arena2:sky", (-H2, -H2, ARENA2), (H2, H2, HALL3), "skedar_floor", "Rooms")
    box("room:hall3", (-H3, -H3, HALL3), (H3, H3, CROWN), "skedar_wall", "Rooms")
    box("room:crown:sky", (-H3, -H3, CROWN), (H3, H3, TOP), "skedar_floor", "Rooms")

    # Ladder towers (W, S): one room per storey, a ladder and a hatch between storeys.
    # Lift towers (E, N): one shaft with a platform lift stopping at 12, 24, 35 and 46.
    stops = [HALL1, ARENA1, HALL2, ARENA2, HALL3, CROWN, TOP]
    for t, (out, ladders) in TOWERS.items():
        if ladders:
            for k in range(len(stops) - 1):
                tbox(f"room:tower{t}{k + 1}", out, TW_IN, TW_OUT, -TW_HALF, TW_HALF, stops[k], stops[k + 1], "tower", "Rooms")
        else:
            tbox(f"room:tower{t}", out, TW_IN, TW_OUT, -TW_HALF, TW_HALF, HALL1, TOP, "tower", "Rooms")
        tbox(f"room:tower{t}_top:sky", out, TW_IN, TW_OUT, -TW_HALF, TW_HALF, TOP, TOP + 2.5, "tower", "Rooms")


def structure():
    # the four rock pillars, from the abyss floor to the Crown (cover in every hall)
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = sx * PILLAR, sy * PILLAR
            box("block:pillar", (x - PILLAR_HALF, y - PILLAR_HALF, 0), (x + PILLAR_HALF, y + PILLAR_HALF, CROWN), "rock", "Structure")
    # the towers' feet, down into the abyss
    for t, (out, _) in TOWERS.items():
        tbox("block:tower_base", out, TW_IN, TW_OUT, -TW_HALF, TW_HALF, 0, HALL1, "tower_base", "Structure")

    # Balconies: the diamond rings' corners. On both side faces of every tower at levels
    # 24 and 35, outside the side wall (0.4 m), 3 m deep, as wide as the tower. The E tower
    # also has one on its south side at level 12 (on ring 1), for jump pad J1.
    for level in (HALL2, HALL3):
        for t, (out, _) in TOWERS.items():
            for side in (-1, 1):
                s0 = side * (TW_HALF + WALL)
                s1 = side * (TW_HALF + WALL + BAL_DEPTH)
                tbox("block:balcony", out, TW_IN, TW_OUT, s0, s1, level - SLAB, level, "balcony", "Structure")
    tbox("block:balcony", (1, 0), TW_IN, TW_OUT, -(TW_HALF + WALL), -(TW_HALF + WALL + BAL_DEPTH),
         HALL1 - SLAB, HALL1, "balcony", "Structure")

    # Hall 1: Ruins rubble as cover (v1's NW corner crate made room for teleporter T1)
    for (x, y, w, d, h) in ((-11, -5, 3.0, 1.5, 1.4), (11, 5, 3.0, 1.5, 1.4), (5, -11, 1.5, 3.0, 1.4), (-5, 11, 1.5, 3.0, 1.4),
                            (12.5, -12.5, 2.0, 2.0, 1.0)):
        box("block:crate", (x - w / 2, y - d / 2, HALL1), (x + w / 2, y + d / 2, HALL1 + h), "crate", "Structure")
    # Hall 1 -> Arena 1: stairs along the north wall's west half, rising east to a hatch
    # (they no longer cross the north door, at x +-1.2)
    box("ramp:up=e:stairs", (-15.0, 12.6, HALL1), (-3.0, 15.0, ARENA1), "ruins_floor", "Structure")

    # Arena 1: crates under Hall 2, low walls in the open margin
    for (x, y) in ((-10, 3), (10, -3), (3, 10), (-3, -10)):
        box("block:crate", (x - 0.75, y - 0.75, ARENA1), (x + 0.75, y + 0.75, ARENA1 + 1.2), "crate", "Structure")
    for (x, y, w, d) in ((-14, -9, 1.0, 4.0), (14, 9, 1.0, 4.0), (9, -14, 4.0, 1.0), (-9, 14, 4.0, 1.0)):
        box("block:lowwall", (x - w / 2, y - d / 2, ARENA1), (x + w / 2, y + d / 2, ARENA1 + 1.1), "crate", "Structure")

    # Hall 2 -> Arena 2: stairs along the south wall's west half, rising west to a hatch in
    # Arena 2's open margin (outside Hall 3's footprint); the south door stays clear
    box("ramp:up=w:stairs", (-11.6, -11.4, HALL2), (-2.0, -9.0, ARENA2), "skedar_floor", "Structure")
    for (x, y) in ((-3.5, 3.5), (3.5, 3.5)):
        box("block:crate", (x - 0.75, y - 0.75, HALL2), (x + 0.75, y + 0.75, HALL2 + 1.2), "crate", "Structure")

    # Arena 2: a few crates
    for (x, y) in ((-9.5, -3), (9.5, 3), (-3, 9.5)):
        box("block:crate", (x - 0.75, y - 0.75, ARENA2), (x + 0.75, y + 0.75, ARENA2 + 1.2), "crate", "Structure")

    # Crown: four low parapet stubs to fight around the crystal
    for (x, y, w, d) in ((-5, 0, 0.8, 3.0), (5, 0, 0.8, 3.0), (0, 5, 3.0, 0.8), (0, -5, 3.0, 0.8)):
        box("block:parapet", (x - w / 2, y - d / 2, CROWN), (x + w / 2, y + d / 2, CROWN + 1.1), "crate", "Structure")


def glass():
    t = 0.1                                    # glass floors: the box's TOP is the walkway
    b = BRIDGE / 2

    # Ring 1 (level 12): a square, its outer edge on the towers' inner faces, in 8 pieces
    # (each side split at its tower). The north and south sides run the full width, the
    # east and west ones between them. Listed going round: N-w, N-e, E-n, E-s, S-e, S-w, W-s, W-n.
    lo_z, hi_z = HALL1 - t, HALL1
    R0, R1 = RING1_IN, RING1_OUT
    ring1 = [
        ((-R1, R0), (0, R1)), ((0, R0), (R1, R1)),          # N
        ((R0, 0), (R1, R0)), ((R0, -R0), (R1, 0)),          # E
        ((0, -R1), (R1, -R0)), ((-R1, -R1), (0, -R0)),      # S
        ((-R1, -R0), (-R0, 0)), ((-R1, 0), (-R0, R0)),      # W
    ]
    for (x0, y0), (x1, y1), kind in zip(*zip(*ring1), RING_KINDS["ring1"]):
        cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
        ring_piece("ring1", kind, (cx, cy), ((x1 - x0) / 2, (y1 - y0) / 2), HALL1, 0.0)
    # Hall 1's four bridges out to ring 1
    for out in TOWERS_OUTS():
        tbox("glass:floor:bridge", out, H1, RING1_IN, -b, b, lo_z, hi_z, "glass_bridge", "Glass bridges")

    # Rings 2 and 3 (levels 24, 35): diamonds from balcony to balcony. Each side of the
    # diamond is a strip 2.4 m wide along a diagonal; its ends are square to the strip, so
    # they land on the balconies (inner corner at (22.5, 2.5), outer at (24.2, 4.2) for the
    # NE side; the other sides by symmetry). Two panes per side (14.1 m each).
    width = (D_OUT - D_IN) / math.sqrt(2)      # 2.40 m
    c = (D_IN + D_OUT) / 4                     # the strip's centre: (c, c) for the NE side
    inner_end = 22.5                           # x of the inner corner at the E end
    length = (inner_end - (D_IN - inner_end)) * math.sqrt(2)   # 28.28 m
    for level, ring in ((HALL2, "ring2"), (HALL3, "ring3")):
        kinds = iter(RING_KINDS[ring])
        for qx, qy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            # the side's direction: from its E/W end towards its N/S end
            dx, dy = -qx / math.sqrt(2), qy / math.sqrt(2)
            angle = math.degrees(math.atan2(dy, dx))
            for k in (-1, 1):
                cx = qx * c + dx * k * length / 4
                cy = qy * c + dy * k * length / 4
                ring_piece(ring, next(kinds), (cx, cy), (length / 4, width / 2), level, angle)

    # Hall 2 and Hall 3: four bridges each, from the hall's doors to the towers
    for level, h in ((HALL2, H2), (HALL3, H3)):
        for out in TOWERS_OUTS():
            tbox("glass:floor:bridge", out, h, TW_IN, -b, b, level - t, level, "glass_bridge", "Glass bridges")
    # the ladder towers (W, S) to Arena 1, Arena 2 and the Crown (over the rings below)
    for t_name, (out, ladders) in TOWERS.items():
        if ladders:
            for level, h in ((ARENA1, H1), (ARENA2, H2), (CROWN, H3)):
                tbox("glass:floor:bridge", out, h, TW_IN, -b, b, level - t, level, "glass_bridge", "Glass bridges")


# What each ring piece is made of, picked by hand to look random (every ring keeps some
# breakable glass): G = Grid's breakable glass floor, S = stone, B = bulletproof glass
# (looks like glass, can't be broken). Ring 1 in the order of `ring1` in glass(); the
# diamonds side by side NE, NW, SW, SE, two panes each (E/W end first, then N/S end).
RING_KINDS = {
    "ring1": "GSGBGGSG",
    "ring2": "BGGSGBGG",
    "ring3": "GSBGSGGB",
}


def ring_piece(ring, kind, centre, half_xy, level, angle):
    """One piece of a ring, its top at `level`: breakable glass (0.1 m, a glass:floor
    object), or an unbreakable slab, stone (0.4 m) or bulletproof glass (0.1 m), that the
    map script builds as solid floor in the outside air rooms."""
    hx, hy = half_xy
    if kind == "G":
        name, mat, thick = f"glass:floor:{ring}", "glass_bridge", 0.1
    elif kind == "S":
        name, mat, thick = f"block:{ring}_stone", "ring_stone", 0.4
    else:
        name, mat, thick = f"block:{ring}_bulletproof", "bulletproof_glass", 0.1
    box_at(name, (centre[0], centre[1], level - thick / 2), (hx, hy, thick / 2), mat, "Glass bridges", angle=angle)


def TOWERS_OUTS():
    return [out for out, _ in TOWERS.values()]


def doors():
    s = SLAB / 2

    def hall_door(name, out, h, z):
        """A doorway box in the wall of a square room of half width h, on the side `out`."""
        tbox(name, out, h - s, h + s, -DOOR_W / 2, DOOR_W / 2, z, z + DOOR_H, "door", "Doors")

    for out in TOWERS_OUTS():
        # Hall 1 (Ruins): open doorways, the rusty Ruins door on the west
        hall_door("door:rusty" if out == (-1, 0) else "door", out, H1, HALL1)
        # Hall 2 (glass) and Hall 3 (Skedar): sliding doors
        hall_door("door:auto", out, H2, HALL2)
        hall_door("door:auto", out, H3, HALL3)
    # Arena 1 / 2 / Crown: no walls, the bridges just arrive

    # Breakable windows (Hall 2's walls are bulletproof glass already). A window box sits
    # in the wall like a doorway: along the wall (`at` = offset from the wall's middle),
    # from the sill up. Hall 1: two per wall either side of the door, but not behind the
    # stairs (north wall, west half); Hall 3: one per wall, on alternating sides, away
    # from the ladder (north wall, x -4).
    def window(out, h, at, z0, w, height):
        tbox("window:glass", out, h - s, h + s, at - w / 2, at + w / 2, z0, z0 + height, "window", "Doors")

    for out in TOWERS_OUTS():
        for at in (-9.0, 9.0):
            # the side axis of out (0, 1) runs along -x, so +9 there is the west half
            if out == (0, 1) and at > 0:
                continue
            window(out, H1, at, HALL1 + 1.2, 3.0, 1.6)
    for out, at in (((0, 1), -4.5), ((1, 0), 4.5), ((0, -1), -4.5), ((-1, 0), 4.5)):
        window(out, H3, at, HALL3 + 1.2, 2.4, 1.4)

    # hatches in the ceilings, above the stairs' tops and the Hall 3 ladder
    box("door:hatch", (-6.0, 12.6, ARENA1 - s), (-3.0, 15.0, ARENA1 + s), "door", "Doors")
    box("door:hatch", (-11.6, -11.4, ARENA2 - s), (-8.6, -9.0, ARENA2 + s), "door", "Doors")
    box("door:hatch", (-5.0, 6.4, CROWN - s), (-3.0, 8.0, CROWN + s), "door", "Doors")

    for t, (out, ladders) in TOWERS.items():
        # the face towards the middle: a doorway at every level it serves
        levels = [HALL1, ARENA1, HALL2, ARENA2, HALL3, CROWN] if ladders else [HALL1, HALL2, HALL3]
        for z in levels:
            tbox("door", out, TW_IN - s, TW_IN + s, -DOOR_W / 2, DOOR_W / 2, z, z + DOOR_H, "door", "Doors")
        # side doors onto the balconies (the diamond rings' corners) at 24 and 35
        for z in (HALL2, HALL3):
            for side in (-1, 1):
                tbox("door", out, TW_MID - DOOR_W / 2, TW_MID + DOOR_W / 2, side * (TW_HALF - s), side * (TW_HALF + s),
                     z, z + DOOR_H, "door", "Doors")
        if ladders:
            # a hatch above each storey, over the ladder against the back wall
            for z in [ARENA1, HALL2, ARENA2, HALL3, CROWN, TOP]:
                tbox("door:hatch", out, TW_OUT - 1.2, TW_OUT, -0.8, 0.8, z - s, z + s, "door", "Doors")
        else:
            # the lift's hole in the top
            tbox("door:hatch", out, TW_IN + 0.5, TW_OUT - 0.5, -1.5, 1.5, TOP - s, TOP + s, "door", "Doors")
    # the E tower's south door onto its level-12 balcony (jump pad J1)
    tbox("door", (1, 0), TW_MID - DOOR_W / 2, TW_MID + DOOR_W / 2, -(TW_HALF + s), -(TW_HALF - s),
         HALL1, HALL1 + DOOR_H, "door", "Doors")


def mechanics():
    # the elevator (Grid's enclosed one): Hall 1, Hall 2, Hall 3, Crown; doors north
    box("elevator:doors=n", (-1.5, -1.6, HALL1), (1.5, 1.6, CROWN + 2.6), "elevator", "Mechanics")

    stops = [HALL1, ARENA1, HALL2, ARENA2, HALL3, CROWN, TOP]
    for t, (out, ladders) in TOWERS.items():
        if ladders:
            # one ladder per storey against the back wall, facing the middle
            for k in range(len(stops) - 1):
                tbox(f"ladder:face={inward(out)}", out, TW_OUT - 0.15, TW_OUT, -0.6, 0.6, stops[k], stops[k + 1],
                     "ladder", "Mechanics")
        else:
            # the platform lift: platform at Hall 1's level, its stop marker at the top
            # (it also stops at 24 and 35: the map script gives it 4 stops)
            tbox(f"lift:T{t}", out, TW_IN + 0.5, TW_OUT - 0.5, -1.5, 1.5, HALL1 - 0.2, HALL1, "mechanic", "Mechanics")
            (x0, y0), (x1, y1) = tower_rect(out, TW_MID, TW_MID, 0, 0)
            marker(f"lift:T{t}:stop", x0, y0, TOP, "mechanic", "Mechanics")
    # Hall 3 -> Crown ladder (north wall, west of the north door, under the hatch)
    box("ladder:face=s", (-4.6, 7.85, HALL3), (-3.4, 8.0, CROWN), "ladder", "Mechanics")

    # Teleporters (one way): Hall 1's NW corner -> Arena 2 north; Hall 2's east side -> Crown
    marker("teleport:T1", -12.5, 9.5, HALL1, "mechanic", "Mechanics", size=1.2)
    marker("teleport:T1:dest:face=s", 0, 10.0, ARENA2, "mechanic", "Mechanics", size=0.6)
    marker("teleport:T2", 9.5, -4.0, HALL2, "mechanic", "Mechanics", size=1.2)
    marker("teleport:T2:dest:face=n", -3.0, -5.5, CROWN, "mechanic", "Mechanics", size=0.6)

    # Jump pads on the E tower's south balconies, up onto the level above
    px, py = TW_OUT - 1.0, -(TW_HALF + WALL + BAL_DEPTH - 1.0)   # (25.4, -4.4): the balcony's outer corner
    marker("jumppad:J1:apex=3", px, py, HALL1, "mechanic", "Mechanics", size=1.2)
    marker("jumppad:J1:target", 13, -8, ARENA1, "mechanic", "Mechanics", size=0.6)
    marker("jumppad:J2:apex=3", px, py, HALL2, "mechanic", "Mechanics", size=1.2)
    marker("jumppad:J2:target", 10, -5, ARENA2, "mechanic", "Mechanics", size=0.6)
    marker("jumppad:J3:apex=3", px, py, HALL3, "mechanic", "Mechanics", size=1.2)
    marker("jumppad:J3:target", 5, -5.5, CROWN, "mechanic", "Mechanics", size=0.6)


def markers():
    spawns = [  # x, y, z, facing
        (-12, -12, HALL1, "n"), (12, 12, HALL1, "s"), (12, -9, HALL1, "w"),
        (-12, 6, ARENA1, "e"), (12, -6, ARENA1, "w"),
        (-9, 9, HALL2, "e"), (9, -9, HALL2, "w"),
        (-10, -7, ARENA2, "n"),
        (-5, 5, HALL3, "s"),
        (-4, -21.2, HALL1, "n"), (0, 21.2, HALL2, "s"),
        (TW_MID, 0, HALL1, "w"), (0, TW_MID, HALL1, "s"),
    ]
    for x, y, z, f in spawns:
        marker(f"spawn:face={f}", x, y, z, "marker_spawn")

    weapons = [
        (0, -12, HALL1), (-12, 0, HALL1), (8, 12, HALL1), (14, -2, HALL1),
        (0, 12, ARENA1), (-12, -12, ARENA1), (12, 12, ARENA1),
        (-6, -6, HALL2), (6, 6, HALL2),
        (-9, 9, ARENA2), (9, -9, ARENA2),
        (4, 4, HALL3), (-4, -4, HALL3),
        (0, 3, CROWN),
    ]
    for out in TOWERS_OUTS():   # one on each tower's top perch
        weapons.append((out[0] * TW_MID, out[1] * TW_MID, TOP))
    for x, y, z in weapons:
        marker("weapon", x, y, z, "marker_weapon", size=0.3)

    lights = [
        ("light:amber:r=10", -9, -9, ARENA1 - 0.8), ("light:amber:r=10", 9, 9, ARENA1 - 0.8),
        ("light:cyan:r=10", 0, 0, ARENA2 - 0.8),
        ("light:violet:r=8", 0, 0, CROWN - 0.8),
        ("light:violet:r=14", 0, 0, CROWN + 4.0),     # the crystal's glow on the Crown
    ]
    for out in TOWERS_OUTS():   # a red beacon on each tower's top
        lights.append(("light:red:r=4", out[0] * TW_MID, out[1] * TW_MID, TOP + 2.0))
    for name, x, y, z in lights:
        marker(name, x, y, z, "light", size=0.3)


def notes():
    box("note:death_plane", (-32, -32, -0.2), (32, 32, 0), "death", "Notes")
    pyramid("note:crystal_low", 0, 0, 52.0, CROWN + 3.4, 3.0, "crystal", "Notes")
    pyramid("note:crystal_high", 0, 0, 52.0, 72.0, 3.0, "crystal", "Notes")

    text = bpy.data.texts.new("TOWER_NOTES")
    text.write(__doc__ + """
Look and feel (from the user's brief):
  - Walls, doors etc. in the style of the Skedar and Ruins arenas; sky = the Skedar arena's.
  - Pink = the elevator, orange = rock pillars, grey = glass bridges.
Open points for the build:
  - Ring pieces: breakable glass (glass:floor), stone or bulletproof glass (block:ringN_*,
    solid floor; the diamonds' ones are turned 45 degrees, so the toolkit needs turned
    slabs as well as turned glass).
  - The diamond rings need diagonal glass panes (Grid's glass floor object turned 45
    degrees): a new toolkit feature, and the bots' waypoints have to follow them.
  - The air outside the halls (rings, bridges, balconies) has to be made of open-sky
    rooms; the map script generates them around the tower.
  - Players must be able to walk off the arenas' edges and the bridges and fall.
  - The elevator's shaft is closed where it passes Arena 1 and Arena 2.
  - The lift towers' lifts stop at 12, 24, 35 and 46 (the mockup marks only 12 and 46).
""")


def viewport():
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
    """Workbench renders to check the blockout: top, side (from the south), 3/4, and a
    top view of each ring level (everything above it hidden)."""
    scn = bpy.context.scene
    scn.render.engine = "BLENDER_WORKBENCH"
    scn.display.shading.color_type = "MATERIAL"
    scn.display.shading.show_object_outline = True
    scn.render.resolution_x, scn.render.resolution_y = 1400, 1050
    world = bpy.data.worlds.new("World")
    scn.world = world
    world.color = (0.08, 0.06, 0.10)
    out = os.path.join(HERE, "previews")
    os.makedirs(out, exist_ok=True)
    cam_data = bpy.data.cameras.new("cam")
    cam = bpy.data.objects.new("preview_cam", cam_data)
    scn.collection.objects.link(cam)
    scn.camera = cam
    from mathutils import Vector
    shots = [
        ("v3_top", "ORTHO", (0, 0, 120), (0, 0, 0), 66, None),
        ("v3_side", "ORTHO", (0, -120, 36), (math.radians(90), 0, 0), 100, None),
        ("v3_persp", "PERSP", (105, -125, 85), None, 0, None),
        ("v3_level12", "ORTHO", (0, 0, 120), (0, 0, 0), 66, HALL1 + 0.5),
        ("v3_level24", "ORTHO", (0, 0, 120), (0, 0, 0), 66, HALL2 + 0.5),
        ("v3_level35", "ORTHO", (0, 0, 120), (0, 0, 0), 66, HALL3 + 0.5),
    ]
    for name, kind, loc, rot, ortho, cut in shots:
        for ob in bpy.data.objects:
            if ob is cam:
                continue
            zs = [(ob.matrix_world @ Vector(v)).z for v in ob.bound_box]
            # a level view keeps only what stands on that level (not the floors below)
            hide = cut is not None and (min(zs) > cut or max(zs) < cut - 1.0
                                        or ob.name.startswith("room:") or ob.name.startswith("note:"))
            ob.hide_render = hide
        cam_data.type = kind
        if ortho:
            cam_data.ortho_scale = ortho
        cam_data.clip_end = 1000
        cam.location = loc
        if rot is None:
            rot = (Vector((0, 0, 30)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        cam.rotation_euler = rot
        scn.render.filepath = os.path.join(out, f"{name}.png")
        bpy.ops.render.render(write_still=True)
    for ob in bpy.data.objects:
        ob.hide_render = False
    bpy.data.objects.remove(cam)


def export_obj():
    bpy.ops.wm.obj_export(filepath=os.path.join(HERE, "tower_v3.obj"), export_selected_objects=False,
                          forward_axis="NEGATIVE_Z", up_axis="Y", export_normals=False, export_uv=False,
                          export_materials=True, apply_modifiers=True)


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
    export_obj()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "tower_v3.blend"))


main()
