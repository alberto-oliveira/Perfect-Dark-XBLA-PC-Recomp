"""Hello Room: the exporter's first test (custom maps step 2).

One room, 16 x 16 m and 4 m high, with a crate in the middle, a low
platform reached by a ramp, and stairs up to a ledge along the north wall.
It tests textures, lighting, collision (walls, crate, ramp, stairs, ledge)
and spawning.
"""
from pdmap.geom import Map

FLOOR = 0x723     # stone tiles
WALL = 0x24F      # beige panels
CEILING = 0x960   # white
CRATE = 0x186     # crate with an X
LEDGE = 0x271     # grey concrete

MAP = Map("Hello Room")
hall = MAP.room("hall", (-800, 0, -800), (800, 400, 800), floor=FLOOR, wall=WALL, ceiling=CEILING,
                ambient=(80, 80, 88))
hall.light((0, 360, 0), (255, 240, 220), 1300)
hall.light((-500, 300, 500), (170, 200, 255), 700)
hall.light((500, 300, -500), (255, 190, 150), 700)

hall.block((-100, 0, -100), (100, 140, 100), tex=CRATE)               # crate
hall.block((300, 0, 300), (700, 60, 700), tex=LEDGE)                    # low platform
hall.ramp((150, 0, 400), (300, 60, 600), up="+x", tex=LEDGE)            # ramp onto it
hall.block((-800, 0, -800), (800, 140, -600), tex=LEDGE)                # ledge along the north wall
hall.ramp((-700, 0, -600), (-450, 140, -450), up="-z", tex=LEDGE, stairs=True)  # stairs up to it

MAP.spawn((-600, 0, 600), 135)
MAP.spawn((600, 0, -400), 315)
MAP.spawn((-300, 0, 0), 90)
MAP.spawn((0, 140, -700), 180)
MAP.weapon((0, 0, 500))
MAP.weapon((500, 60, 500))
