"""Atrium: the finished custom map (custom maps step 7), Felicity/G5-like.

An open courtyard under a glass roof, ringed by two floors of offices, with a
service corridor wrapped around the north and east sides.

  courtyard   16 x 16 m, 9.5 m tall, flagstones, a fountain in the middle and
              four planters for cover. Each ground-floor side room opens onto
              it by two doorways.
  offices     a ring of eight rooms on each floor (corners 9 x 9 m, sides
              16 x 9 m); each ring is a loop. Each wing has its own look:
                north  wood (warm light)        south  concrete (white light)
                east   blue panels (cool light) west   yellow panels (amber)
              The upper floor is terracotta, lit by the same colours.
  balconies   the upper north and south rooms look onto the courtyard through
              floor-level glass: break it and you can drop into the courtyard.
              The upper east and west rooms have open windows (waist-high sill).
  up / down   stairs in the north-east and south-west corners; teleporters in
              the other two ground corners take you up to the OPPOSITE upper
              corner (NW -> SE, SE -> NW).
  corridor    3 m wide, low, blue metal, from the north-west corner round to
              the south-east one: a speed strip (x1.6), the fast flank.

Coordinates: 1 unit = 1 cm, +z = north, +x = east; facing 0 = +z, 90 = +x.
"""
from pdmap.geom import Map

A = 800             # courtyard half width
B = 1700            # outer wall of the office ring
K = 2000            # outer wall of the service corridor
H1 = 400            # upper floor level (= the ground offices' height)
H2 = 800            # upper offices' ceiling
HC = 950            # the courtyard's glass roof
HK = 320            # the corridor's (low) ceiling

T = dict(
    court_floor=0x723, court_wall=0x24F, glass_roof=0x71F, stone=0x271, water=0x90F,
    north_floor=0x63F, north_wall=0x1F3,
    east_floor=0x6D2, east_wall=0x11E,
    south_floor=0x13E, south_wall=0x271,
    west_floor=0x920, west_wall=0x16B,
    upper_floor=0x926, upper_wall=0x24F,
    ceiling=0x90A, desk=0x1EC, crate=0x186,
    corr_floor=0x89E, corr_wall=0x734, speed=0x276,
)

MAP = Map("Atrium")

SPAN = {-1: (-B, -A), 0: (-A, A), 1: (A, B)}


def mid(k):
    lo, hi = SPAN[k]
    return (lo + hi) // 2


def cell(i, j, y0, y1):
    return (SPAN[i][0], y0, SPAN[j][0]), (SPAN[i][1], y1, SPAN[j][1])


# Each wing's look: (floor, wall, light colour). Corners take the look of the
# wing listed first for them, as in the pilot.
LOOK = {
    "north": (T["north_floor"], T["north_wall"], (255, 210, 160)),
    "east": (T["east_floor"], T["east_wall"], (170, 200, 255)),
    "south": (T["south_floor"], T["south_wall"], (235, 235, 240)),
    "west": (T["west_floor"], T["west_wall"], (255, 220, 140)),
}
RING = {(-1, 1): "north", (0, 1): "north", (1, 1): "east", (1, 0): "east", (1, -1): "south",
        (0, -1): "south", (-1, -1): "west", (-1, 0): "west"}
ORDER = [(-1, 1), (0, 1), (1, 1), (1, 0), (1, -1), (0, -1), (-1, -1), (-1, 0)]

# ---- Rooms ----------------------------------------------------------------------
court = MAP.room("court", (-A, 0, -A), (A, HC, A), floor=T["court_floor"], wall=T["court_wall"],
                 ceiling=T["glass_roof"], ambient=(92, 90, 84))
for x, z in ((-400, -400), (400, -400), (-400, 400), (400, 400)):
    court.light((x, 880, z), (255, 250, 232), 1000)
court.light((0, 250, 0), (150, 170, 185), 700)        # a cool glow off the fountain

ground, upper = {}, {}
for (i, j), side in RING.items():
    floor, wall, col = LOOK[side]
    g = MAP.room(f"{side}{i}{j}", *cell(i, j, 0, H1), floor=floor, wall=wall, ceiling=T["ceiling"],
                 ambient=(72, 72, 76))
    g.light((mid(i), H1 - 60, mid(j)), col, 1000)
    ground[(i, j)] = g
    u = MAP.room(f"up-{side}{i}{j}", *cell(i, j, H1, H2), floor=T["upper_floor"], wall=T["upper_wall"],
                 ceiling=T["ceiling"], ambient=(70, 68, 66))
    u.light((mid(i), H2 - 60, mid(j)), col, 950)
    upper[(i, j)] = u

corr_n = MAP.room("corr-n", (-B, 0, B), (B, HK, K), floor=T["corr_floor"], wall=T["corr_wall"],
                  ceiling=T["ceiling"], ambient=(60, 70, 80))
corr_ne = MAP.room("corr-ne", (B, 0, B), (K, HK, K), floor=T["corr_floor"], wall=T["corr_wall"],
                   ceiling=T["ceiling"], ambient=(60, 70, 80))
corr_e = MAP.room("corr-e", (B, 0, -B), (K, HK, B), floor=T["corr_floor"], wall=T["corr_wall"],
                  ceiling=T["ceiling"], ambient=(60, 70, 80))
for x in (-1100, 0, 1100):
    corr_n.light((x, HK - 40, (B + K) // 2), (140, 230, 255), 700)
for z in (-1100, 0, 1100):
    corr_e.light(((B + K) // 2, HK - 40, z), (140, 230, 255), 700)
corr_ne.light(((B + K) // 2, HK - 40, (B + K) // 2), (140, 230, 255), 500)

# ---- Doors ----------------------------------------------------------------------
# Around each ring: every room has its two ring neighbours (a loop per floor).
for rooms in (ground, upper):
    for k, a in enumerate(ORDER):
        b = ORDER[(k + 1) % len(ORDER)]
        at = mid(a[1]) if a[0] != b[0] else mid(a[0])   # the door's centre along the shared wall
        MAP.door(rooms[a], rooms[b], at, width=260)

# The courtyard: two wide doorways into each ground-floor side room.
for side in ((0, 1), (1, 0), (0, -1), (-1, 0)):
    for at in (-420, 420):
        MAP.door(court, ground[side], at, width=300, height=290)

# Balconies over the courtyard. North and south: floor-level glass, break it and
# drop. East and west: open windows above a waist-high sill.
for side in ((0, 1), (0, -1)):
    MAP.glass_window(court, upper[side], 0, width=800, height=240, bottom=H1)
for side in ((1, 0), (-1, 0)):
    MAP.door(court, upper[side], 0, width=700, height=150, bottom=H1 + 110)

# The service corridor: in at the north-west corner and the north wing, round the
# north-east bend, out at the south-east corner.
MAP.door(ground[(-1, 1)], corr_n, mid(-1), width=240)
MAP.door(ground[(0, 1)], corr_n, 0, width=240)
MAP.door(corr_n, corr_ne, (B + K) // 2, width=240)
MAP.door(corr_ne, corr_e, (B + K) // 2, width=240)
MAP.door(corr_e, ground[(1, -1)], mid(-1), width=240)

# ---- Up and down ----------------------------------------------------------------
# Stairs in the north-east corner (rising north) and the south-west one (rising
# south), each through a hole in the upper floor.
ne, sw = ground[(1, 1)], ground[(-1, -1)]
ne.ramp((1400, 0, 900), (1650, H1, 1600), up="+z", tex=T["stone"], stairs=True)
MAP.connect(ne, upper[(1, 1)], (1400, H1, 900), (1650, H1, 1600))
sw.ramp((-1650, 0, -1600), (-1400, H1, -900), up="-z", tex=T["stone"], stairs=True)
MAP.connect(sw, upper[(-1, -1)], (-1650, H1, -1600), (-1400, H1, -900))

# Teleporters: each ground corner without stairs sends you up to the opposite
# upper corner, facing that room's doorway into the next wing (south / north).
ground[(-1, 1)].teleporter((-1520, 0, 1520), (mid(1), H1, mid(-1)), facing=270)
ground[(1, -1)].teleporter((1520, 0, -1520), (mid(-1), H1, mid(1)), facing=90)

# The corridor's speed strip.
corr_n.decal((-B, 0, 1790), (B, 0, 1910), tex=T["speed"])
corr_ne.decal((B, 0, 1790), (1910, 0, 1910), tex=T["speed"])
corr_e.decal((1790, 0, -B), (1910, 0, B), tex=T["speed"])
MAP.zone("speed", (-B, 0, B), (K, HK, K), 1.6)
MAP.zone("speed", (B, 0, -B), (K, HK, B), 1.6)

# ---- Cover ----------------------------------------------------------------------
# The fountain (the landmark) and four planters.
court.block((-260, 0, -260), (260, 40, 260), tex=T["stone"])   # 40: low enough to step onto
court.decal((-220, 40, -220), (220, 40, 220), tex=T["water"])
for x, z in ((-480, -480), (480, -480), (-480, 480), (480, 480)):
    court.block((x - 110, 0, z - 110), (x + 110, 110, z + 110), tex=T["stone"])
# Office desks: waist-high, in the side rooms of both floors.
for (i, j), rooms, y in (((0, 1), ground, 0), ((0, -1), ground, 0), ((1, 0), ground, 0), ((-1, 0), ground, 0),
                         ((0, 1), upper, H1), ((0, -1), upper, H1), ((1, 0), upper, H1), ((-1, 0), upper, H1)):
    cx, cz = mid(i), mid(j)
    for d in (-450, 450):
        # desks run along the room's long side, clear of the doorways
        if i == 0:
            rooms[(i, j)].block((cx + d - 150, y, cz - 50), (cx + d + 150, y + 85, cz + 50), tex=T["desk"])
        else:
            rooms[(i, j)].block((cx - 50, y, cz + d - 150), (cx + 50, y + 85, cz + d + 150), tex=T["desk"])
# Crates in the ground corners without stairs.
ground[(-1, 1)].block((-1150, 0, 1150), (-1000, 120, 1300), tex=T["crate"])
ground[(1, -1)].block((1000, 0, -1300), (1150, 120, -1150), tex=T["crate"])

# ---- Spawns and weapons ---------------------------------------------------------
for pos, facing in [
        ((0, 0, 1450), 180), ((0, 0, -1450), 0), ((1450, 0, 0), 270), ((-1450, 0, 0), 90),   # ground wings
        ((1050, 0, 1450), 180), ((-1050, 0, -1450), 0),                                     # stair corners
        ((650, 0, 0), 270),                                                                  # courtyard
        ((-400, H1, 1450), 180), ((400, H1, -1450), 0), ((1450, H1, 400), 270), ((-1450, H1, -400), 90),
        ((0, 0, 1850), 90)]:                                                                 # corridor
    MAP.spawn(pos, facing)
for pos in [(0, 40, 0),                                       # on the fountain
            (0, 0, 1050), (0, 0, -1050), (1050, 0, 0), (-1050, 0, 0),
            (-1250, H1, 1250), (1250, H1, -1250),             # the teleporters' arrivals
            (0, H1, 1250), (0, H1, -1250),                    # the glass balconies
            (1850, 0, 1850)]:                                 # the corridor's bend
    MAP.weapon(pos)
