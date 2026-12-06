"""Sniper Range: the sniper mod's glass test map (snipe-glass, step 4).

One hall (two rooms open to each other), 30 m long (x) and 6 m wide, with three panes of breakable window
glass across it at x = -700, -300 and 400, wall to wall and floor to ceiling.
A shot down the hall's length has to go through all three.

Export (the folder name starts with zz_ so it takes the last free stage slot
and the Atrium and Spires keep theirs):
  python -I tools/maps/export.py tools/test-scripts/snipe-glass/range.py game/DataFiles/custom_maps/zz_range
"""
from pdmap.geom import Map

FLOOR = 0x723     # stone tiles
WALL = 0x24F      # beige panels
CEILING = 0x960   # white

MAP = Map("Sniper Range")
# Two rooms that touch at x = 0, open to each other across the whole hall: the map needs
# a portal, or a broken pane (whose setup looks for a portal near it) points at portal 0
# of an empty table and the game crashes when the pane ticks.
west = MAP.room("west", (-1500, 0, -300), (0, 400, 300), floor=FLOOR, wall=WALL, ceiling=CEILING,
                ambient=(90, 90, 96))
east = MAP.room("east", (0, 0, -300), (1500, 400, 300), floor=FLOOR, wall=WALL, ceiling=CEILING,
                ambient=(90, 90, 96))
MAP.connect(west, east, (0, 0, -300), (0, 400, 300))
for room, xs in ((west, (-1100, -500)), (east, (500, 1100))):
    for x in xs:
        room.light((x, 360, 0), (255, 245, 230), 700)

for x in (-700, -300, 400):
    MAP.glass_pane((x, 0, -300), (x, 400, 300))   # upright, across the hall

MAP.spawn((-1300, 0, -150), 270)
MAP.spawn((-1300, 0, 150), 270)
MAP.spawn((1300, 0, -150), 90)
MAP.spawn((1300, 0, 150), 90)
MAP.weapon((-1200, 0, 0))
MAP.weapon((1200, 0, 0))
