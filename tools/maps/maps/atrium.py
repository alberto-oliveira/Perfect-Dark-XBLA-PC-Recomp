"""Atrium: the finished custom map (custom maps step 7, reworked in 7c), Felicity/G5-like.

An open courtyard under a sunset sky, ringed by two floors of offices, with two
L-shaped service tunnels wrapped round the outside.

  courtyard  20 x 20 m under a glass roof (the sunset sky shows through; shot
             panes break and open it) on a lattice of girders, with crates of
             varied sizes. Two bridges at upper-floor level cross it
             (north-south and east-west), meeting over its centre; their
             columns are cover below.
  ground     side halls (12 x 8.6 m) and corner rooms (8.6 x 8.6 m) joined by
             SHORT CORRIDORS (a loop round the courtyard). Each hall has two
             doorways into the courtyard, one with an automatic sliding door.
             One floor and two wall textures for the whole floor.
  upper      the same ring, its rooms joined directly. The side rooms are
             balconies over the courtyard: breakable floor-level glass on both
             sides of the bridge's opening (break it and drop).
  up / down  stairs in the NE and SW corners; teleporters in the NW and SE
             ground corners up to the opposite upper corner; LADDERS in the
             tunnels' tall sections, up into the upper side rooms.
  tunnels    north + east (blue, a speed strip x1.6) and south + west (plain);
             their entrances in the NW and SE ground corners have MANUAL doors
             (press Use).

Walls are 40 units thick, and so is the slab between the floors: every
doorway, window and stair hole is a short tunnel through the wall.

How it is written: each repeated piece (a side hall, a corner, a corridor, a
tunnel leg) is described once, in the frame of the NORTH side (+z outwards,
x along it), and placed four times by rotating that frame 90 degrees at a time
(rot below). Coordinates: 1 unit = 1 cm, +z = north, +x = east; facing
0 = +z, 90 = +x.
"""
from pdmap.geom import Map
from pdmap.bake import Bake

T = 40              # wall and slab thickness
C = 1000            # the courtyard's half width
R0, R1 = C + T, 1900  # the office ring: inner and outer faces
S = 600             # a ground-floor side hall's half length
G = 400             # ground floor height (its ceiling)
U0, U1 = G + T, 800  # the upper floor: floor and ceiling
HC = 1100           # the courtyard's walls (open above)
HK = 320            # the corridors' and tunnels' (low) ceiling
K0, K1 = R1 + T, R1 + T + 300  # a tunnel's inner and outer faces

TEX = dict(
    court_floor=0x723, court_wall=0x24F, stone=0x271, crate=0x186,
    g_floor=0x13E, g_wall=0x24F, g_band=0x271,          # the ground floor: three textures in all
    u_floor=0x926, u_wall=0x24F,                        # the upper floor (as before)
    ceiling=0x90A, beam=0x271,
    tun_ne_floor=0x89E, tun_ne_wall=0x734, speed=0x276,  # the north-east tunnel: blue metal
    tun_sw_floor=0x13E, tun_sw_wall=0x271,               # the south-west tunnel: plain
)

MAP = Map("Atrium")
MAP.sky = "sunset"
# The bake (pdmap/bake.py): shadows from every light, corner occlusion, and the low
# sunset sun from the west through the open roof.
MAP.bake = Bake(sun=(-0.7, 0.5, -0.25), sun_colour=(255, 196, 140), sun_strength=0.45, ambient_gain=1.4)


# ---- rotating the north frame ------------------------------------------------------
def rot(k, x, z):
    """(x, z) in the north frame -> the frame of side k (0 N, 1 E, 2 S, 3 W)."""
    return [(x, z), (z, -x), (-x, -z), (-z, x)][k % 4]


def box(k, x0, x1, z0, z1, y0, y1):
    """A box given in the north frame, placed on side k: (lo, hi)."""
    (ax, az), (bx, bz) = rot(k, x0, z0), rot(k, x1, z1)
    return (min(ax, bx), y0, min(az, bz)), (max(ax, bx), y1, max(az, bz))


def pt(k, x, y, z):
    px, pz = rot(k, x, z)
    return (px, y, pz)


def face(k, f):
    """A facing (map degrees) in the north frame, on side k."""
    return (f + 90 * k) % 360


def door_at(a, b, x, z):
    """door()'s `at` for the doorway between a and b centred at (x, z): its
    position along the wall they share."""
    across_x = 0 <= b.lo[0] - a.hi[0] <= T or 0 <= a.lo[0] - b.hi[0] <= T
    return z if across_x else x


def door(k, a, b, x, z, **kw):
    """A doorway between a and b centred, in the north frame, at (x, z)."""
    px, pz = rot(k, x, z)
    return MAP.door(a, b, door_at(a, b, px, pz), **kw)


def room(name, k, x0, x1, z0, z1, y0, y1, **kw):
    lo, hi = box(k, x0, x1, z0, z1, y0, y1)
    return MAP.room(name, lo, hi, **kw)


SIDES = "NESW"
SUNSET = (255, 196, 140)

# ---- the courtyard ------------------------------------------------------------------
court = MAP.room("court", (-C, 0, -C), (C, HC, C), floor=TEX["court_floor"], wall=TEX["court_wall"],
                 ceiling=None, ambient=(104, 90, 80), wall_lower=(TEX["stone"], 120))
for x, z in ((-500, -500), (500, -500), (-500, 500), (500, 500)):
    court.light((x, 1000, z), SUNSET, 1100)
court.light((0, 300, 0), (200, 170, 150), 900)    # fill light under the bridges

# ---- the ground floor ------------------------------------------------------------------
gkw = dict(floor=TEX["g_floor"], wall=TEX["g_wall"], ceiling=TEX["ceiling"], ambient=(78, 76, 74),
           wall_lower=(TEX["g_band"], 120))
hall, corner = {}, {}
for k in range(4):
    hall[k] = room(f"hall-{SIDES[k]}", k, -S, S, R0, R1, 0, G, **gkw)
    corner[k] = room(f"corner-{SIDES[k]}{SIDES[(k + 1) % 4]}", k, R0, R1, R0, R1, 0, G, **gkw)
    hall[k].light(pt(k, 0, G - 60, (R0 + R1) // 2), (255, 236, 210), 1100)
    corner[k].light(pt(k, (R0 + R1) // 2, G - 60, (R0 + R1) // 2), (255, 236, 210), 900)
# The short corridors: hall k -> corner k (along x), corner k -> hall k+1 (along z).
for k in range(4):
    a = room(f"corr-{SIDES[k]}a", k, S + T, C, 1320, 1620, 0, HK, **gkw)
    b = room(f"corr-{SIDES[k]}b", k, 1320, 1620, S + T, C, 0, HK, **gkw)
    for c in (a, b):
        c.light(((c.lo[0] + c.hi[0]) / 2, HK - 40, (c.lo[2] + c.hi[2]) / 2), (255, 230, 200), 500)
    door(k, hall[k], a, S + T // 2, 1470, width=240, height=260)
    door(k, a, corner[k], C + T // 2, 1470, width=240, height=260)
    door(k, corner[k], b, 1470, C + T // 2, width=240, height=260)
    door(k, b, hall[(k + 1) % 4], 1470, S + T // 2, width=240, height=260)
# Two doorways from each hall into the courtyard: one plain, one automatic door.
for k in range(4):
    door(k, court, hall[k], -350, C + T // 2, width=260, height=290)
    door(k, court, hall[k], 350, C + T // 2, width=240, height=250, slider=True)

# ---- the upper floor ---------------------------------------------------------------------
ukw = dict(floor=TEX["u_floor"], wall=TEX["u_wall"], ceiling=TEX["ceiling"], ambient=(76, 72, 70))
uside, ucorner = {}, {}
for k in range(4):
    uside[k] = room(f"up-{SIDES[k]}", k, -C, C, R0, R1, U0, U1, **ukw)
    ucorner[k] = room(f"up-{SIDES[k]}{SIDES[(k + 1) % 4]}", k, R0, R1, R0, R1, U0, U1, **ukw)
    uside[k].light(pt(k, -450, U1 - 60, (R0 + R1) // 2), (255, 226, 196), 1000)
    uside[k].light(pt(k, 450, U1 - 60, (R0 + R1) // 2), (255, 226, 196), 1000)
    ucorner[k].light(pt(k, (R0 + R1) // 2, U1 - 60, (R0 + R1) // 2), (255, 226, 196), 900)
for k in range(4):
    door(k, uside[k], ucorner[k], C + T // 2, 1470, width=260)
    door(k, ucorner[k], uside[(k + 1) % 4], 1350, C + T // 2, width=260)
# The balconies: floor-level glass on both sides of the bridge's opening.
for k in range(4):
    door(k, court, uside[k], 0, C + T // 2, width=300, height=240, bottom=U0)
    for x in (-475, 475):
        px, pz = rot(k, x, C + T // 2)
        MAP.glass_window(court, uside[k], door_at(court, uside[k], px, pz), width=450, height=240, bottom=U0)

# ---- the bridges ---------------------------------------------------------------------------
# Decks at upper-floor level (their top is the floor at U0), north-south whole and
# east-west in two halves (so no two decks overlap), with railings and columns.
deck = dict(tex=TEX["stone"], top=TEX["u_floor"])
court.block((-150, G, -C), (150, U0, C), **deck)
court.block((-C, G, -150), (-150, U0, 150), **deck)
court.block((150, G, -150), (C, U0, 150), **deck)
for k in range(4):
    for x in (-150, 130):                       # railings along the bridge, both sides
        lo, hi = box(k, x, x + 20, 150, C, U0, U0 + 100)
        court.block(lo, hi, tex=TEX["stone"])
    lo, hi = box(k, -30, 30, 520, 580, 0, G)     # a column under each arm
    court.block(lo, hi, tex=TEX["stone"])
court.block((-70, 0, -70), (70, G, 70), tex=TEX["stone"])   # the big column under the crossing

# ---- stairs, teleporters ------------------------------------------------------------------
# Stairs in the NE (k=0) and SW (k=2) corners, rising outwards along the corner's
# outer edge, through the slab into the upper corner.
# Room to step on at the bottom (110 from the wall) and a landing at the top.
for k in (0, 2):
    lo, hi = box(k, 1600, 1850, 1150, 1790, 0, U0)
    corner[k].ramp(lo, hi, up="+z" if k == 0 else "-z", tex=TEX["stone"], stairs=True)
    hlo, hhi = box(k, 1600, 1850, 1150, 1790, G, U0)
    MAP.connect(corner[k], ucorner[k], hlo, hhi)
# Teleporters in the NW and SE ground corners, up to the opposite upper corner,
# facing that room's doorway into its side room.
corner[3].teleporter((-1750, 0, 1750), (1470, U0, -1470), facing=270)
corner[1].teleporter((1750, 0, -1750), (-1470, U0, 1470), facing=90)


# ---- the tunnels -----------------------------------------------------------------------------
def tunnel(k, name, floor, wall, light):
    """One L, in the north frame: along the north side (west part, a tall section
    with the ladder, east part), the bend, then down the east side (north part,
    tall section, south part). k=0 places it as the north-east tunnel, k=2 as
    the south-west one."""
    kw = dict(floor=floor, wall=wall, ceiling=TEX["ceiling"], ambient=(62, 64, 70))
    legs = [room(f"{name}-1", k, -R1, -200 - T, K0, K1, 0, HK, **kw),
            room(f"{name}-tall1", k, -200, 200, K0, K1, 0, U1, **kw),
            room(f"{name}-2", k, 200 + T, R1, K0, K1, 0, HK, **kw),
            room(f"{name}-bend", k, R1 + T, K1, K0, K1, 0, HK, **kw),
            room(f"{name}-3", k, K0, K1, 200 + T, R1, 0, HK, **kw),
            room(f"{name}-tall2", k, K0, K1, -200, 200, 0, U1, **kw),
            room(f"{name}-4", k, K0, K1, -R1, -200 - T, 0, HK, **kw)]
    for r in legs:
        r.light(((r.lo[0] + r.hi[0]) / 2, r.hi[1] - 40, (r.lo[2] + r.hi[2]) / 2), light, 900)
    mid = (K0 + K1) // 2
    # bulkhead doorways between the legs
    for (a, b), (x, z) in zip(zip(legs, legs[1:]), [(-200 - T // 2, mid), (200 + T // 2, mid), (R1 + T // 2, mid),
                                                    (mid, R1 + T // 2), (mid, 200 + T // 2), (mid, -200 - T // 2)]):
        door(k, a, b, x, z, width=240, height=260)
    # the ladders: up the inner wall of each tall section, into the upper side room
    tall1, tall2 = legs[1], legs[5]
    for tall, side, (x, z), ladder_lo, ladder_hi, top in (
            (tall1, uside[k], (0, R1 + T // 2), (-50, 0, K0 + 4), (50, U0, K0 + 4), (0, U0, R1 - 120)),
            (tall2, uside[(k + 1) % 4], (R1 + T // 2, 0), (K0 + 4, 0, -50), (K0 + 4, U0, 50), (R1 - 120, U0, 0))):
        door(k, side, tall, x, z, width=120, height=220, bottom=U0)
        tall.ladder(pt(k, *ladder_lo), pt(k, *ladder_hi), top=pt(k, *top))
    # the entrances, from the corners at both ends: manual doors
    door(k, corner[(k + 3) % 4], legs[0], -1470, R1 + T // 2, width=200, height=240, slider=True, auto=False)
    door(k, corner[(k + 1) % 4], legs[6], R1 + T // 2, -1470, width=200, height=240, slider=True, auto=False)
    return legs


tun_ne = tunnel(0, "tun-ne", TEX["tun_ne_floor"], TEX["tun_ne_wall"], (140, 220, 255))
tun_sw = tunnel(2, "tun-sw", TEX["tun_sw_floor"], TEX["tun_sw_wall"], (255, 210, 160))
# The north-east tunnel's speed strip (x1.6), down its middle (not under the ladders).
mid = (K0 + K1) // 2
for r in tun_ne:
    if "tall" in r.name:
        continue
    if "bend" in r.name:
        r.decal((mid - 60, 0, mid - 60), (mid + 60, 0, mid + 60), tex=TEX["speed"])
    elif r.hi[0] - r.lo[0] > r.hi[2] - r.lo[2]:      # runs along x
        r.decal((r.lo[0], 0, mid - 60), (r.hi[0], 0, mid + 60), tex=TEX["speed"])
    else:
        r.decal((mid - 60, 0, r.lo[2]), (mid + 60, 0, r.hi[2]), tex=TEX["speed"])
MAP.zone("speed", (-R1, 0, K0), (K1, HK, K1), 1.6)
MAP.zone("speed", (K0, 0, -R1), (K1, HK, K0), 1.6)

# ---- volume: pilasters, beams, girders, cornice ------------------------------------------
for k in range(4):
    # the courtyard: pilasters between the doorways and windows, full height
    for x in (-850, 850):
        lo, hi = box(k, x - 35, x + 35, C - 40, C, 0, HC)
        court.block(lo, hi, tex=TEX["stone"])
    lo, hi = box(k, -C, C, C - 30, C, HC - 60, HC)          # the cornice round the top
    court.block(lo, hi, tex=TEX["stone"], collide=False)
    # beams under the halls' and the upper side rooms' ceilings, and pilasters on
    # the halls' outer walls
    for x in (-300, 0, 300):
        lo, hi = box(k, x - 25, x + 25, R0, R1, G - 40, G)
        hall[k].block(lo, hi, tex=TEX["beam"], collide=False)
    for x in (-600, 0, 600):
        lo, hi = box(k, x - 25, x + 25, R0, R1, U1 - 40, U1)
        uside[k].block(lo, hi, tex=TEX["beam"], collide=False)
    for x in (-300, 300):
        lo, hi = box(k, x - 30, x + 30, R1 - 40, R1, 0, G)
        hall[k].block(lo, hi, tex=TEX["beam"])
# Roof girders over the courtyard: a lattice in two layers (so none overlap)...
for z in (-500, 0, 500):
    court.block((-C, 980, z - 30), (C, 1030, z + 30), tex=TEX["stone"], collide=False)
for x in (-500, 0, 500):
    court.block((x - 30, 1030, -C), (x + 30, 1080, C), tex=TEX["stone"], collide=False)
# ...glazed: a flat glass pane over each of its 16 cells, just above the girders
# (the cornice hides the edges). The sky shows through; shoot a pane and it
# breaks, opening the roof there.
# Between the top girders (along z) the panes stop at the girder; across the
# lower ones (along x, below them) they meet edge to edge, so no sky shows
# unglazed.
for x0, x1 in [(-C, -530), (-470, -30), (30, 470), (530, C)]:
    for z0, z1 in [(-C, -500), (-500, 0), (0, 500), (500, C)]:
        MAP.flat_glass((x0, 1085, z0), (x1, 1085, z1))

# ---- crates in the courtyard: varied sizes ---------------------------------------------
# Kept off the doorways' approaches (each wall's doorways sit at +-350 along it)
# and from under the bridges: big ones in the quadrants' outer corners, small
# cover nearer the middle.
cr = TEX["crate"]
court.block((520, 0, 520), (740, 200, 740), tex=cr)                  # big, too tall to climb
court.block((250, 0, 250), (340, 80, 340), tex=cr)                   # small
court.block((-740, 0, 560), (-560, 120, 740), tex=cr)                # a stack: low...
court.block((-710, 120, 590), (-590, 220, 710), tex=cr)              # ...and on top
court.block((-330, 0, 250), (-250, 60, 330), tex=cr)                 # a step
court.block((-700, 0, -700), (-520, 150, -520), tex=cr)              # medium
court.block((-330, 0, -330), (-250, 110, -250), tex=cr)
court.block((520, 0, -760), (760, 90, -560), tex=cr)                 # long and low
court.block((250, 0, -330), (330, 60, -250), tex=cr)                 # a step

# ---- spawns and weapons -------------------------------------------------------------------
for k in range(4):
    MAP.spawn(pt(k, 0, 0, 1700), face(k, 180))           # each hall, facing the courtyard
    MAP.spawn(pt(k, -500, U0, 1700), face(k, 180))       # each upper side room
MAP.spawn((-800, 0, -800), 45)                           # courtyard corners
MAP.spawn((800, 0, 800), 225)
MAP.spawn(pt(0, 1000, 0, (K0 + K1) // 2), face(0, 270))  # in each tunnel
MAP.spawn(pt(2, 1000, 0, (K0 + K1) // 2), face(2, 270))
MAP.weapon((0, U0, 0))                                   # the bridges' crossing
MAP.weapon((-450, 0, -450))
MAP.weapon((450, 0, 450))
for k in range(4):
    MAP.weapon(pt(k, 1250, 0, 1250))                     # ground corners
    MAP.weapon(pt(k, 1250, U0, 1250))                    # upper corners
MAP.weapon(pt(0, 0, 0, (K0 + K1) // 2 + 60))              # at the ladders' feet
MAP.weapon(pt(2, 0, 0, (K0 + K1) // 2 + 60))
