"""Tower: three halls stacked over an abyss, open arenas on their roofs, glass rings round them.

Plan: docs/plans/tower.md (mockup: tools/maps/mockups/tower/make_tower_v3_blend.py).
Looking from the side (the halls shrink upwards; each hall's roof is an open arena):

  y (cm)
  4100  the Crown     +-800 (open to the sky)  ........ the towers' tops (perches) at 4600
  3500  Hall 3        +-800 (Skedar)           ring 3 (a diamond), bridges
  3000  Arena 2       +-1200 (open edge)
  2400  Hall 2        +-1200 (steel and glass) ring 2 (a diamond), bridges
  1800  Arena 1       +-1600 (open edge)
  1200  Hall 1        +-1600 (Ruins)           ring 1 (a square), bridges
     0  the abyss (a deadly floor), the map's edge at +-3200

How it is built: the six central rooms stand on top of each other, touching (no slab
between them: a hall's ceiling and the arena's floor are the same plane). Around each
of them, out to the map's edge, the OUTSIDE AIR: four boxes per level (N and S the
full width, E and W between them). The air boxes, the arenas, the Crown and the abyss
are joined by openings over every face they share (Map.join_open): whoever walks off
an arena's edge or a bridge falls through the air onto whatever is below, or into the
abyss. The halls are closed boxes with 40-thick walls; the air boxes beside them start
40 out, so the halls' doors and windows run through that wall.

Coordinates: 1 unit = 1 cm, +x = east, +z = north, y up; facing 0 = +z, 90 = +x.
"""
import math

from pdmap.geom import Map, subtract

T = 40                                          # wall thickness
EDGE = 3200                                     # the map's edge (invisible barriers)
SKY = 7400                                      # the top of the Crown and the air (the crystal hangs up to 7200)

# the levels: (name, floor y, ceiling y, half width, a hall?)
Y_H1, Y_A1, Y_H2, Y_A2, Y_H3, Y_CR = 1200, 1800, 2400, 3000, 3500, 4100
LEVELS = [
    ("hall1", Y_H1, Y_A1, 1600, True),
    ("arena1", Y_A1, Y_H2, 1600, False),
    ("hall2", Y_H2, Y_A2, 1200, True),
    ("arena2", Y_A2, Y_H3, 1200, False),
    ("hall3", Y_H3, Y_CR, 800, True),
    ("crown", Y_CR, SKY, 800, False),
]
DOOR_W, DOOR_H = 240, 260

TEX = dict(
    # Ruins: Hall 1, the towers
    r_wall=0x2E7, r_wall2=0x2E9, r_floor=0xA5, r_band=0x2EF, r_ceiling=0x28A,
    # Skedar: the arenas, Hall 3, the Crown
    s_floor=0x28E, s_floor2=0x290, s_floor3=0x28F, s_wall=0x28D, s_wall2=0x28B,
    # Hall 2: steel round its glass
    steel=0x715, steel_wall=0x11E, steel_band=0x734, steel_floor=0x89E, steel_ceiling=0x719,
    rock=0x28C,
)

MAP = Map("Tower", cell=360)                    # big rooms: bigger lighting pieces (the 64 KB vertex limit)
MAP.sky = "sunny"                               # the Skedar arena's sky

SUN = (255, 244, 220)
WARM, COLD, VIOLET, AMBER, RED = (255, 225, 180), (200, 225, 255), (190, 110, 255), (255, 170, 70), (255, 70, 50)
OUTSIDE = (96, 94, 92)                          # the air's ambient: daylight

# ---- the central rooms ------------------------------------------------------------------
central = {}
for name, y0, y1, h, hall in LEVELS:
    if name == "hall1":
        kw = dict(floor=TEX["r_floor"], wall=TEX["r_wall"], ceiling=TEX["r_ceiling"],
                  wall_lower=(TEX["r_band"], 110), ambient=(78, 70, 60))
    elif name == "hall2":
        kw = dict(floor=TEX["steel_floor"], wall=TEX["steel_wall"], ceiling=TEX["steel_ceiling"],
                  wall_lower=(TEX["steel_band"], 100), ambient=(80, 84, 92))
    elif name == "hall3":
        kw = dict(floor=TEX["s_floor2"], wall=TEX["s_wall"], ceiling=TEX["s_wall2"],
                  wall_lower=(TEX["s_wall2"], 110), ambient=(60, 48, 56))
    else:
        # an arena's "ceiling" is the underside of the hall above it, where it covers it;
        # the Crown has none (the sky)
        kw = dict(floor=TEX["s_floor"] if name != "crown" else TEX["s_floor3"], wall=TEX["s_wall"],
                  ceiling=None if name == "crown" else TEX["s_wall2"], ambient=OUTSIDE)
    central[name] = MAP.room(name, (-h, y0, -h), (h, y1, h), **kw)
hall1, arena1, hall2, arena2, hall3, crown = (central[n] for n, *_ in LEVELS)

# lights inside
for x, z in ((-900, -900), (900, -900), (-900, 900), (900, 900)):
    hall1.light((x, Y_H1 + 480, z), WARM, 1200)
hall1.light((0, Y_H1 + 480, 0), AMBER, 900)
for x, z in ((-600, -600), (600, 600), (600, -600), (-600, 600)):
    hall2.light((x, Y_H2 + 480, z), COLD, 1000)
for x, z in ((-400, -400), (400, 400)):
    hall3.light((x, Y_H3 + 480, z), VIOLET, 900)
hall3.light((0, Y_H3 + 480, 0), RED, 700)
# the arenas: daylight, and lamps under the hall above
for r, y, h in ((arena1, Y_A1, 1600), (arena2, Y_A2, 1200), (crown, Y_CR, 800)):
    r.light((0, y + 400, 0), SUN, 2 * h)
    for x, z in ((-h * 0.6, -h * 0.6), (h * 0.6, h * 0.6)):
        r.light((x, y + 400, z), AMBER if r is arena1 else COLD, h)

# ---- the abyss and the outside air ------------------------------------------------------
abyss = MAP.room("abyss", (-EDGE, 0, -EDGE), (EDGE, Y_H1, EDGE), floor=TEX["rock"], wall=TEX["rock"],
                 ceiling=TEX["r_ceiling"], ambient=(40, 38, 44), open_sides="nsew", lit=0.8)
abyss.pit((-EDGE, 0, -EDGE), (EDGE, 0, EDGE))
for x, z in ((-1600, -1600), (1600, 1600), (1600, -1600), (-1600, 1600)):
    abyss.light((x, 600, z), (120, 100, 90), 1800)


def air_level(name, y0, y1, inner, facade):
    """The outside air of one level: four boxes from `inner` (the central room's
    edge, or its facade 40 out) to the map's edge. N and S run the full width,
    E and W fit between them. Their outer sides are open (invisible barriers);
    the top level has no ceiling. facade: the texture of the walls they leave
    (a hall's outer wall)."""
    kw = dict(floor=TEX["s_floor"], wall=facade, ceiling=None, ambient=OUTSIDE)
    boxes = [
        MAP.room(f"{name}-air-n", (-EDGE, y0, inner), (EDGE, y1, EDGE), open_sides="new", **kw),
        MAP.room(f"{name}-air-s", (-EDGE, y0, -EDGE), (EDGE, y1, -inner), open_sides="sew", **kw),
        MAP.room(f"{name}-air-e", (inner, y0, -inner), (EDGE, y1, inner), open_sides="e", **kw),
        MAP.room(f"{name}-air-w", (-EDGE, y0, -inner), (-inner, y1, inner), open_sides="w", **kw),
    ]
    for r in boxes:
        cx, cz = (r.lo[0] + r.hi[0]) / 2, (r.lo[2] + r.hi[2]) / 2
        r.light((cx, min(y1, y0 + 500), cz), SUN, 2200)
    return boxes


FACADE = {"hall1": TEX["r_wall"], "hall2": TEX["steel"], "hall3": TEX["s_wall"]}
air = {}
for name, y0, y1, h, hall in LEVELS:
    air[name] = air_level(name, y0, y1, h + T if hall else h, FACADE.get(name, TEX["s_wall"]))
all_air = [r for boxes in air.values() for r in boxes]

# Every face the abyss, the air, the arenas and the Crown share is open. (The halls are
# left out: their floors and ceilings touch the arenas, and must stay solid.)
MAP.join_open([abyss] + all_air + [arena1, arena2, crown])

# ---- the halls' walls: doors and windows ------------------------------------------------
# Each hall has a doorway in the middle of each wall, towards a tower (the bridges come
# in step 3). Hall 1's are open (Ruins), the west one a rusty Ruins door; Hall 2's and
# Hall 3's slide open.
def side_air(level, side):
    n, s, e, w = air[level]
    return {"n": n, "s": s, "e": e, "w": w}[side]


for side in "nsew":
    MAP.door(hall1, side_air("hall1", side), 0, width=DOOR_W, height=DOOR_H, rusty=side == "w", slider=side == "w")
    MAP.door(hall2, side_air("hall2", side), 0, width=DOOR_W, height=DOOR_H, slider=True)
    MAP.door(hall3, side_air("hall3", side), 0, width=DOOR_W, height=DOOR_H, slider=True)

# Hall 1: two breakable windows per wall either side of the door (none behind the
# stairs: the north wall's west half). Their sills are 120 high: a broken window lets
# shots and looks through, not people.
for side in "nsew":
    for at in (-900, 900):
        if side == "n" and at < 0:
            continue
        MAP.glass_window(hall1, side_air("hall1", side), at, width=300, height=160, bottom=Y_H1 + 120)
# Hall 3: one window per wall, on alternating sides.
for side, at in (("n", 450), ("e", 450), ("s", -450), ("w", -450)):
    MAP.glass_window(hall3, side_air("hall3", side), at, width=240, height=140, bottom=Y_H3 + 120)
# Hall 2: glass all round above a waist-high steel band (its wall_lower), in panes
# 450 wide either side of the door, but none behind the stairs (the south wall's west
# half: from a stair, a broken pane would be a way out). (Bulletproof glass doesn't work
# in the engine: OBJFLAG_INVINCIBLE glass loses its collision when shot, docs/plans/tower.md
# step 1.)
for side in "nsew":
    for at in (-925, -425, 425, 925):
        if side == "s" and at < 0:
            continue
        MAP.glass_window(hall2, side_air("hall2", side), at, width=450, height=300, bottom=Y_H2 + 100)

# ---- the rock pillars ---------------------------------------------------------------------
# Four, from the abyss's floor up to the Crown's: cover in every hall and arena.
for sx in (-1, 1):
    for sz in (-1, 1):
        x, z = sx * 700, sz * 700
        MAP.place_block((x - 100, 0, z - 100), (x + 100, Y_CR, z + 100), tex=TEX["rock"])

# ---- stairs and hatches -----------------------------------------------------------------
# Hall 1 -> Arena 1: along the north wall's west half, rising east (the north door at
# x 0 stays clear), through a hatch the size of the stairs. Hall 2 -> Arena 2: the same
# along the south wall's west half (Arena 2's floor at the top is under Hall 3: 5 m
# of headroom).
hall1.ramp((-1500, Y_H1, 1260), (-300, Y_A1, 1500), up="+x", tex=TEX["r_wall2"], top=TEX["r_floor"], stairs=True)
MAP.connect(hall1, arena1, (-1500, Y_A1, 1260), (-300, Y_A1, 1500))
hall2.ramp((-1160, Y_H2, -1140), (-200, Y_A2, -900), up="+x", tex=TEX["steel"], top=TEX["steel_floor"], stairs=True)
MAP.connect(hall2, arena2, (-1160, Y_A2, -1140), (-200, Y_A2, -900))

# ---- the towers -----------------------------------------------------------------------------
# Four, one off each side, 22.4..26.4 m out, 4 m wide, walls 40 thick: hollow, built of
# blocks standing in the outside air (Map.place_block cuts them at the air rooms'
# boundaries), on a solid foot down into the abyss. Each is written in its own frame:
# a = the distance out from the middle, s = across it (`out` turned 90 degrees).
TW_IN, TW_OUT, TW_HALF = 2240, 2640, 200
TW_MID = (TW_IN + TW_OUT) // 2                  # 2440
TW_TOP = 4600                                   # the perch on top
# Every floor out in the air (the towers' storeys, balconies, bridges, rings) stands UP
# over its level: at the level itself it would lie on the boundary between two air
# rooms, and the game, which counts a player whose feet are there now in one, now in
# the other, let players fall through glass and slabs there (docs/plans/tower.md,
# step 3). UP over it, the floor is inside the room the player stands in; the halls'
# doorways and the arenas' edges are a 20 step down from it.
UP = 20
LADDER_LEVELS = [y + UP for y in (Y_H1, Y_A1, Y_H2, Y_A2, Y_H3, Y_CR)] + [TW_TOP]   # a ladder tower's storeys
LIFT_STOPS = [Y_H1 + UP, Y_H2 + UP, Y_H3 + UP, TW_TOP]
BAL_DEPTH = 300                                 # the balconies: 3 m out from a side wall
SLAB = 40
TOWERS = {"w": ((-1, 0), "ladder"), "s": ((0, -1), "ladder"), "e": ((1, 0), "lift"), "n": ((0, 1), "lift")}


def tpoint(out, a, s):
    """(x, z) of the point a out along `out` and s across it."""
    ox, oz = out
    return (ox * a - oz * s, oz * a + ox * s)


def trect(out, a0, a1, s0, s1):
    """The box (x0, z0, x1, z1) of a tower-frame rect."""
    pts = [tpoint(out, a, s) for a in (a0, a1) for s in (s0, s1)]
    xs, zs = [p[0] for p in pts], [p[1] for p in pts]
    return min(xs), min(zs), max(xs), max(zs)


def tblock(out, a0, a1, s0, s1, y0, y1, **kw):
    """A block in the tower frame, anywhere in the air (cut at room boundaries)."""
    x0, z0, x1, z1 = trect(out, a0, a1, s0, s1)
    MAP.place_block((x0, y0, z0), (x1, y1, z1), **kw)


def room_at(x, y, z):
    """The room that holds the point (on a floor: the room above it)."""
    for r in MAP.rooms:
        if r.lo[0] <= x <= r.hi[0] and r.lo[1] <= y < r.hi[1] and r.lo[2] <= z <= r.hi[2]:
            return r
    raise ValueError(f"no room at {x, y, z}")


def tower(key):
    out, kind = TOWERS[key]
    wall = dict(tex=TEX["r_wall2"], top=TEX["r_floor"])
    # the foot: solid from the abyss's floor to Hall 1's level
    tblock(out, TW_IN, TW_OUT, -TW_HALF, TW_HALF, 0, Y_H1 + UP, tex=TEX["rock"], top=TEX["r_floor"])
    # the walls, from Hall 1's level to the perch, with their doorways:
    #   towards the middle, at every level the tower serves
    #   on both sides at 24 and 35 m onto the balconies (and the E tower's south side at 12)
    served = LADDER_LEVELS[:-1] if kind == "ladder" else LIFT_STOPS[:-1]
    inner_holes = [(-DOOR_W / 2, y, DOOR_W / 2, y + DOOR_H) for y in served]
    side_holes = {+1: [], -1: []}
    for y in (Y_H2 + UP, Y_H3 + UP):
        for sd in (1, -1):
            side_holes[sd].append((TW_MID - DOOR_W / 2, y, TW_MID + DOOR_W / 2, y + DOOR_H))
    if key == "e":
        side_holes[-1].append((TW_MID - DOOR_W / 2, Y_H1 + UP, TW_MID + DOOR_W / 2, Y_H1 + UP + DOOR_H))
    for (u0, v0, u1, v1) in subtract((-TW_HALF, Y_H1 + UP, TW_HALF, TW_TOP), inner_holes):
        tblock(out, TW_IN, TW_IN + T, u0, u1, v0, v1, **wall)
    tblock(out, TW_OUT - T, TW_OUT, -TW_HALF, TW_HALF, Y_H1 + UP, TW_TOP, **wall)
    for sd in (1, -1):
        s0, s1 = sorted((sd * (TW_HALF - T), sd * TW_HALF))
        for (u0, v0, u1, v1) in subtract((TW_IN + T, Y_H1 + UP, TW_OUT - T, TW_TOP), side_holes[sd]):
            tblock(out, u0, u1, s0, s1, v0, v1, **wall)
    ia0, ia1, ih = TW_IN + T, TW_OUT - T, TW_HALF - T            # the inside: a 2280..2600, s +-160
    if kind == "ladder":
        # A floor at each storey, a ladder up to each from the one below. The ladder is
        # on a post under its hatch's inner edge, and the climber stands between the post
        # and the back wall, facing the middle: at the top he steps forward off the hatch
        # onto the floor (Spires' roof ladders; the bots climb these). The storeys'
        # ladders take turns on the two halves of the back wall (sd = +1, -1), so each
        # ladder's foot stands on floor, beside the hatch the one below comes up through.
        face = {(-1, 0): "-x", (1, 0): "+x", (0, -1): "-z", (0, 1): "+z"}[out]
        pa = TW_OUT - T - 140                                     # the hatch: 140 deep from the back wall
        for k, (y0, y1) in enumerate(zip(LADDER_LEVELS, LADDER_LEVELS[1:])):
            sd = 1 if k % 2 == 0 else -1
            s_lo, s_hi = sorted((sd * 10, sd * 150))
            hatch = (pa, s_lo, TW_OUT - T, s_hi)                  # (a0, s0, a1, s1)
            for (u0, v0, u1, v1) in subtract((ia0, -ih, ia1, ih), [hatch]):
                tblock(out, u0, u1, v0, v1, y1 - SLAB, y1, tex=TEX["r_wall2"], top=TEX["r_floor"])
            # the post: 20 thick, 120 wide, under the hatch's inner edge
            tblock(out, pa - 20, pa, sd * 80 - 60, sd * 80 + 60, y0, y1 - SLAB, tex=TEX["r_band"])
            l0, l1 = tpoint(out, pa + 4, sd * 80 - 40), tpoint(out, pa + 4, sd * 80 + 40)
            top = tpoint(out, pa - 80, sd * 80)
            mx, mz = tpoint(out, TW_MID, 0)
            storey = room_at(mx, y0 + 1, mz)                      # the air room this storey is in
            storey.ladder((l0[0], y0, l0[1]), (l1[0], y1, l1[1]), top=(top[0], y1, top[1]), face=face)
            storey.light((mx, y0 + 380, mz), AMBER, 450)
        # a parapet on the back wall over the top hatch: nobody walks off the back
        tblock(out, TW_OUT - T, TW_OUT, -TW_HALF, TW_HALF, TW_TOP, TW_TOP + 120, **wall)
    else:
        # one shaft and a platform lift (Base's, 2.1 m square) stopping at 12, 24, 35 m
        # and the perch; a lift without doors doesn't wait at its stops: step on and off
        # as it passes. The top: a slab round the lift's hole.
        hole = (TW_MID - 115, -115, TW_MID + 115, 115)
        for (u0, v0, u1, v1) in subtract((ia0, -ih, ia1, ih), [hole]):
            tblock(out, u0, u1, v0, v1, TW_TOP - SLAB, TW_TOP, tex=TEX["r_wall2"], top=TEX["r_floor"])
        cx, cz = tpoint(out, TW_MID, 0)
        waits = [tpoint(out, -400, 0)] * 3 + [tpoint(out, 0, 140)]   # by the doors' bridges; on the perch
        MAP.lift_at(cx, cz, LIFT_STOPS, wait=waits, half=(105, 105))
        for y in LIFT_STOPS[:-1]:
            room_at(cx, y + 1, cz).light((cx, y + 380, cz), AMBER, 450)
    # the balconies, where the diamond rings land: both sides at 24 and 35 m (the E
    # tower's south side at 12 m too, for its jump pad)
    for y in (Y_H2 + UP, Y_H3 + UP):
        for sd in (1, -1):
            s0, s1 = sorted((sd * TW_HALF, sd * (TW_HALF + BAL_DEPTH)))
            tblock(out, TW_IN, TW_OUT, s0, s1, y - SLAB, y, tex=TEX["r_wall2"], top=TEX["r_floor"])
    if key == "e":
        tblock(out, TW_IN, TW_OUT, -(TW_HALF + BAL_DEPTH), -TW_HALF, Y_H1 + UP - SLAB, Y_H1 + UP, tex=TEX["r_wall2"],
               top=TEX["r_floor"])


for key in TOWERS:
    tower(key)

# ---- the bridges --------------------------------------------------------------------------
# Glass, 2.4 m wide, without railings: from each hall's doors out to ring 1 (Hall 1) or
# the tower (Halls 2 and 3), and from the ladder towers to Arena 1, Arena 2 and the
# Crown. Each starts at the hall's wall (or the wall's top, beside an arena), 40 out.
BRIDGE = 120                                    # half width
for key, (out, kind) in TOWERS.items():
    spans = [(Y_H1, 1600 + T, 2000), (Y_H2, 1200 + T, TW_IN), (Y_H3, 800 + T, TW_IN)]
    if kind == "ladder":
        spans += [(Y_A1, 1600 + T, TW_IN), (Y_A2, 1200 + T, TW_IN), (Y_CR, 800 + T, TW_IN)]
    for y, a0, a1 in spans:
        x0, z0, x1, z1 = trect(out, a0, a1, -BRIDGE, BRIDGE)
        MAP.glass_pane((x0, y + UP, z0), (x1, y + UP, z1))

# ---- the rings ------------------------------------------------------------------------------
# Each ring has 8 pieces. Each piece is breakable glass (G), stone (S) or steel grating
# (B: meant as bulletproof glass, which the engine doesn't do), picked by hand to look
# random (docs/plans/tower.md).
RING_KINDS = {"ring1": "GSGBGGSG", "ring2": "BGGSGBGG", "ring3": "GSBGSGGB"}
PIECE_TEX = {"S": dict(tex=TEX["r_wall2"], top=TEX["r_floor"]), "B": dict(tex=TEX["steel"], top=TEX["steel_floor"])}

# Ring 1 (12 m): a square walkway 2.4 m wide whose outer edge is the towers' inner
# faces; N and S sides run the full width, E and W between them; each side is split
# at its tower. In order: N-w, N-e, E-n, E-s, S-e, S-w, W-s, W-n.
R0, R1 = 2000, 2240
RING1 = [((-R1, R0), (0, R1)), ((0, R0), (R1, R1)), ((R0, 0), (R1, R0)), ((R0, -R0), (R1, 0)),
         ((0, -R1), (R1, -R0)), ((-R1, -R1), (0, -R0)), ((-R1, -R0), (-R0, 0)), ((-R1, 0), (-R0, R0))]
for ((x0, z0), (x1, z1)), kind in zip(RING1, RING_KINDS["ring1"]):
    if kind == "G":
        MAP.glass_pane((x0, Y_H1 + UP, z0), (x1, Y_H1 + UP, z1))
    else:
        MAP.place_block((x0, Y_H1 + UP - SLAB, z0), (x1, Y_H1 + UP, z1), **PIECE_TEX[kind])

# Rings 2 and 3 (24, 35 m): diamonds |x| + |z| in [2500, 2840], from balcony to
# balcony: each side a strip 2.4 m wide along a diagonal whose square ends land on the
# towers' balconies, in two pieces (14.1 m each). Sides in order NE, NW, SW, SE, the
# E/W end's piece first. Every piece lies 2 over the balconies its ends overlap: a
# glass piece so the two don't flicker, a slab piece so the two floors aren't in one
# plane (two floor faces there made the game's ground search pick the wrong one).
D_IN, D_OUT = 2500, 2840
WIDTH = (D_OUT - D_IN) / 2 ** 0.5               # 240
C = (D_IN + D_OUT) / 4                          # a side's centre: (C, C) for NE
LENGTH = (2250 - (D_IN - 2250)) * 2 ** 0.5      # 2828: inner corners at (2250, 250)
for y, ring in ((Y_H2 + UP, "ring2"), (Y_H3 + UP, "ring3")):
    kinds = iter(RING_KINDS[ring])
    for qx, qz in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        d = (-qx / 2 ** 0.5, qz / 2 ** 0.5)       # from its E/W end towards its N/S end
        angle = math.degrees(math.atan2(d[0], d[1]))
        for k in (-1, 1):
            centre = (qx * C + d[0] * k * LENGTH / 4, qz * C + d[1] * k * LENGTH / 4)
            kind = next(kinds)
            if kind == "G":
                MAP.glass_strip(centre, y + 2, LENGTH / 2, WIDTH, angle)
            else:
                MAP.place_slab(Map.strip_corners(centre, LENGTH / 2, WIDTH, d), y + 2, SLAB + 2, **PIECE_TEX[kind])

# ---- spawns and weapons (for now: the central rooms; the towers come in step 4) ----------
for (x, y, z, f) in ((-1200, Y_H1, -1200, 0), (1200, Y_H1, 1200, 180), (1200, Y_H1, -900, 270),
                     (-1200, Y_A1, 600, 90), (1200, Y_A1, -600, 270), (-900, Y_H2, 900, 90),
                     (900, Y_H2, -900, 270), (-1000, Y_A2, -700, 0), (-500, Y_H3, 500, 180)):
    MAP.spawn((x, y, z), f)
for pos in ((0, Y_H1, -1200), (-1200, Y_H1, 0), (0, Y_A1, 1200), (-600, Y_H2, -600), (900, Y_A2, -900),
            (400, Y_H3, 400), (0, Y_CR, 300)):
    MAP.weapon(pos)
