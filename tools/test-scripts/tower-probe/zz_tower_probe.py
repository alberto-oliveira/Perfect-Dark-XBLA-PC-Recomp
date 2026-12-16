"""Tower probe (docs/plans/tower.md, step 1): a small test map for the pieces the
Tower needs that no map has used yet. Not shipped: exported to
game/DataFiles/custom_maps/zz_tower_probe for the scenario tower-probe, then removed.

    python -I tools/maps/export.py tools/test-scripts/tower-probe/zz_tower_probe.py

Two open-air rooms side by side (A west, B east, joined over their whole common
face at x 0), a deadly floor 8 m down, a ledge along each outer side (top y 0):
  a  a glass floor pane turned 45 degrees (Map.glass_strip), ledge to ledge, one
     pane 45 m long across both rooms
  b  unbreakable glass (OBJFLAG_INVINCIBLE): a floor pane and an upright pane on
     the east side, each beside a breakable one to compare
  c  a stone slab turned 45 degrees (Map.place_slab), cut at x 0 into A and B
  d  Grid's elevator through a doorless room (Map.elevator with a None side), in a
     column of 4 rooms north of A; a 4-stop platform lift in open air (Map.lift_at)
     beside a perch on the east ledge
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps"))
from pdmap.geom import Map  # noqa: E402

FLOOR, WALL, LEDGE, SLAB, ROCK = 0xA5, 0x2E7, 0x2E9, 0x28E, 0x28C
MAP = Map("Tower Probe", cell=360)
MAP.sky = "sunny"

A = MAP.room("A", (-2000, -800, -2000), (0, 800, 2000), floor=ROCK, wall=WALL, ceiling=None, open_sides="sw")
B = MAP.room("B", (0, -800, -2000), (2000, 800, 2000), floor=ROCK, wall=WALL, ceiling=None, open_sides="nse")
MAP.join_open([A, B])
for r, x in ((A, -1000), (B, 1000)):
    r.pit((r.lo[0], -800, -2000), (r.hi[0], -800, 2000))
    for z in (-1200, 0, 1200):
        r.light((x, 500, z), (255, 240, 220), 1800)
# the ledges (top y 0)
A.block((-2000, -800, -2000), (-1500, 0, 2000), tex=LEDGE, top=FLOOR)
B.block((1500, -800, -2000), (2000, 0, 2000), tex=LEDGE, top=FLOOR)

# a: the turned glass pane, from the west ledge to the east one at 45 degrees (2 units
# over the ledges' tops where it overlaps them, so the two don't flicker)
MAP.glass_strip((0, 0), 2, 3200 * 2 ** 0.5, 240, 45)

# c: a stone slab at 45 degrees, z = x + 800, from (-1300, -500) out to (800, 1600)
# (a free end over the void), cut at x 0
pts = Map.strip_corners((-250, 550), 2100 * 2 ** 0.5, 240, (2 ** -0.5, 2 ** -0.5))
MAP.place_slab(pts, 0, 40, tex=LEDGE, top=SLAB)

# b: unbreakable glass beside breakable glass, on the east side
MAP.glass_pane((1000, 0, -1900), (1500, 0, -1300), unbreakable=True)     # floor, bulletproof
B.block((1000, -800, -1900), (1500, -300, -1300), tex=LEDGE, top=FLOOR)  # a safety floor 3 m under it
MAP.glass_pane((1000, 0, -1200), (1500, 0, -600))                       # floor, breakable
MAP.glass_pane((1700, 0, -400), (1700, 250, 100), unbreakable=True)     # upright, bulletproof
MAP.glass_pane((1850, 0, 300), (1850, 250, 800))                        # upright, breakable

# d: the elevator column north of A (4 rooms; the second has no doors), and a 4-stop
# lift beside a perch on the east ledge
col = []
for k in range(4):
    col.append(MAP.room(f"E{k + 1}", (-2000, 400 * k, 2040), (-1200, 400 * (k + 1), 2840), floor=FLOOR, wall=WALL,
                        ceiling=0x28A))
    col[-1].light((-1300, 400 * k + 300, 2440), (255, 240, 220), 700)
# (stacked and touching: the elevator cuts its shaft through their floors)
MAP.door(A, col[0], -1800, width=200, height=260, bottom=0)
MAP.elevator(col, -1600, 2440, sides=["-", None, "-", "-"], axis="z")
B.block((1500, 0, 1700), (2000, 600, 2000), tex=LEDGE, top=FLOOR)           # the perch
MAP.lift_at(1750, 1580, [0, 200, 400, 600], wait=[(0, -250), (0, -250), (0, -250), (0, 250)])

# spawns, weapons
MAP.spawn((-1750, 0, -1000), 90)
MAP.spawn((-1750, 0, 1000), 90)
MAP.spawn((1750, 0, -1000), 270)
MAP.spawn((1750, 0, 600), 270)
for pos in ((-1750, 0, 0), (1750, 0, 1100), (600, 0, 1400), (0, 2, 0)):
    MAP.weapon(pos)
