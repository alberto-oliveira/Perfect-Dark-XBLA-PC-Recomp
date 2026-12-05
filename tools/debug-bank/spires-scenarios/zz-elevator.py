"""Elevator and Area 52 door test (TEMP, Spires refinement 2, step R7).

Not a map to play. It checks, before Spires uses them:
  elevator  Grid's enclosed elevator (Map.elevator): a cab in a shaft between
            two stacked halls, its only link. The lower stop's doorway faces
            north (+z), the upper one's south (-z), as Grid's. The doors must open
            only while the cab is at that stop; the bots must ride it.
  a52 door  Area 52's automatic double door (Map.door(a52=True)) between the
            lower hall and a side room east of it.
The folder name sorts after "spires": Spires keeps Arena row 28, this is row 29
(stage 63).

Coordinates: +x = east, +z = north, 1 unit = 1 cm.
"""
from pdmap.geom import Map

TEX = dict(floor=0x723, wall=0x24F, stone=0x271, deck=0x13E, steel=0x715, dark=0x281)

MAP = Map("Elevator Test")

low = MAP.room("low", (-1000, 0, -1000), (1000, 400, 1000), floor=TEX["floor"], wall=TEX["wall"],
               ceiling=TEX["steel"], ambient=(80, 80, 88))
high = MAP.room("high", (-1000, 440, -1000), (1000, 1000, 1000), floor=TEX["deck"], wall=TEX["stone"],
                ceiling=TEX["steel"], ambient=(80, 84, 92))
side = MAP.room("side", (1040, 0, -500), (1840, 400, 500), floor=TEX["dark"], wall=TEX["wall"],
                ceiling=TEX["steel"], ambient=(70, 70, 80))
for r, y in ((low, 300), (high, 800), (side, 300)):
    r.light(((r.lo[0] + r.hi[0]) / 2, y, 0), (255, 240, 220), 1600)

MAP.elevator([low, high], 0, 0, sides=["+", "-"], axis="z", tex=TEX["steel"])
MAP.door(low, side, 0, width=300, height=300, a52=True)

for x in (-700, 700):
    for z in (-600, 600):
        MAP.spawn((x, 0, z), 0)
        MAP.spawn((x, 440, z), 180)
MAP.spawn((1400, 0, -300), 270)
MAP.spawn((1400, 0, 300), 270)
MAP.spawn((-500, 0, 0), 90)
MAP.spawn((-500, 440, 0), 90)
MAP.weapon((-600, 0, -300))
MAP.weapon((600, 440, 300))
MAP.weapon((1500, 0, 0))
MAP.weapon((-600, 440, -300))
