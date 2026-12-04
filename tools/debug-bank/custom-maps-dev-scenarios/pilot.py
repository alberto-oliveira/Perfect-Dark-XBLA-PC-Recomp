"""Proving Grounds: the pilot map (custom maps steps 3-6).

A 3 x 3 grid of 10 x 10 m rooms. The centre is a tall hall (7 m); the ring
of eight rooms around it is one loop (every ring room has two ring
neighbours), and the hall opens to the four side rooms. Along the east side
there is an upper floor (three rooms above the ring), reached by stairs in
the north-east corner through a hole in the ceiling, with a balcony window
over the hall.

Each side of the ring has its own look, so you always know where you are:
  north  wood and brown (warm light)
  east   blue panels (cool light)          + the upper floor: grey metal
  south  grey concrete (white light)
  west   yellow Felicity panels (amber light)
  hall   stone floor, beige walls

Steps 5 and 6 add the mechanics to it (lift, pit, laser door, glass,
teleporter, jump pad, zones).
"""
from pdmap.geom import Map

C = 1000            # cell size
H_RING = 350        # ring room height (also the upper floor's level)
H_HALL = 700

T = dict(
    hall_floor=0x723, hall_wall=0x24B, hall_ceiling=0x960,
    north_floor=0x63F, north_wall=0x1F3,
    east_floor=0x6D2, east_wall=0x11E,
    south_floor=0x13E, south_wall=0x271,
    west_floor=0x920, west_wall=0x16B,
    upper_floor=0x89E, upper_wall=0x736,
    ceiling=0x90A, crate=0x186, concrete=0x271,
)

MAP = Map("Proving Grounds")


def cell(i, j, y0=0, y1=H_RING):
    return (i * C - C // 2, y0, j * C - C // 2), (i * C + C // 2, y1, j * C + C // 2)


# Side looks: (floor, wall, light colour)
LOOK = {
    "north": (T["north_floor"], T["north_wall"], (255, 210, 160)),
    "east": (T["east_floor"], T["east_wall"], (170, 200, 255)),
    "south": (T["south_floor"], T["south_wall"], (235, 235, 240)),
    "west": (T["west_floor"], T["west_wall"], (255, 220, 140)),
}
# The ring cells (i, j) and their side (z = +1 is north).
RING = {(-1, 1): "north", (0, 1): "north", (1, 1): "east", (1, 0): "east", (1, -1): "east",
        (0, -1): "south", (-1, -1): "west", (-1, 0): "west"}

hall = MAP.room("hall", *cell(0, 0, 0, H_HALL), floor=T["hall_floor"], wall=T["hall_wall"],
                ceiling=T["hall_ceiling"], ambient=(80, 78, 74))
hall.light((0, 600, 0), (255, 245, 225), 1300)
hall.light((0, 150, 0), (120, 110, 100), 600)

ring = {}
for (i, j), side in RING.items():
    floor, wall, col = LOOK[side]
    r = MAP.room(f"{side}{i}{j}", *cell(i, j), floor=floor, wall=wall, ceiling=T["ceiling"],
                 ambient=(70, 70, 74))
    r.light((i * C, 300, j * C), col, 950)
    ring[(i, j)] = r

upper = {}
for j in (1, 0, -1):
    r = MAP.room(f"upper{j}", *cell(1, j, H_RING, H_HALL), floor=T["upper_floor"], wall=T["upper_wall"],
                 ceiling=T["ceiling"], ambient=(66, 70, 78))
    r.light((C, H_RING + 280, j * C), (200, 220, 255), 900)
    upper[j] = r

# Doors around the ring (the loop), and from the hall to the side rooms.
order = [(-1, 1), (0, 1), (1, 1), (1, 0), (1, -1), (0, -1), (-1, -1), (-1, 0)]
for k, a in enumerate(order):
    b = order[(k + 1) % len(order)]
    ra, rb = ring[a], ring[b]
    along = (a[1] * C) if a[0] != b[0] else (a[0] * C)   # the door's centre along the shared wall
    if {a, b} == {(0, -1), (1, -1)}:
        # A laser gate between the south and south-east rooms: see and shoot
        # through it, but it blocks the way and burns.
        MAP.laser_gate(ra, rb, along, width=260, height=230)
    else:
        MAP.door(ra, rb, along, width=260)
for (i, j) in ((1, 0), (0, -1), (-1, 0)):
    MAP.door(hall, ring[(i, j)], 0, width=300, height=280)
# Step 5 mechanics ---------------------------------------------------------------
# An automatic sliding door from the hall to the north room.
MAP.door(hall, ring[(0, 1)], 0, width=200, height=240, slider=True)

# Upper floor: its rooms joined; a balcony window over the hall from the middle one.
MAP.door(upper[1], upper[0], C, width=300)
MAP.door(upper[0], upper[-1], C, width=300)
# The balcony window over the hall: breakable glass above a waist-high sill.
MAP.glass_window(hall, upper[0], 0, width=600, height=210, bottom=H_RING + 110)

# A lift from the south-east room up to the upper floor above it.
MAP.lift(ring[(1, -1)], upper[-1], 1250, -1250, wait=(-220, 0))

# A deadly strip across the north room: a pit floor (red).
ring[(-1, 1)].pit((-1450, 0, 900), (-1250, 0, 1100), tex=0x952)

# Step 6 mechanics ---------------------------------------------------------------
# A teleporter in the west room to the upper floor's north room.
ring[(-1, 0)].teleporter((-1300, 0, 300), (800, H_RING, 1000), facing=270)
# A high platform in the hall's north-west corner, reached only by a jump pad;
# a weapon waits on top. The hall has low gravity: floaty jumps and falls.
hall.block((-500, 0, 250), (-250, 300, 500), tex=T["concrete"])
hall.jump_pad((0, 0, -200), (-375, 300, 375), apex=150)
MAP.zone("gravity", (-500, 0, -500), (500, H_HALL, 500), 0.45)
# A speed strip down the middle of the north room.
ring[(0, 1)].decal((-100, 0, 560), (100, 0, 1440), tex=0x276)
MAP.zone("speed", (-100, 0, 560), (100, H_RING, 1440), 1.6)

# The west side is darker: a dim corner.
ring[(-1, -1)].ambient = (34, 32, 30)


# North-east corner: stairs up through a hole in the ceiling to the upper floor.
ne = ring[(1, 1)]
ne.ramp((1150, 0, 650), (1400, H_RING, 1250), up="+z", tex=T["concrete"], stairs=True)
MAP.connect(ne, upper[1], (1150, H_RING, 650), (1400, H_RING, 1250))

# Cover in the hall and the rooms.
hall.block((-350, 0, -350), (-200, 120, -200), tex=T["crate"])
hall.block((200, 0, 200), (350, 120, 350), tex=T["crate"])
ring[(0, -1)].block((-150, 0, -1300), (150, 160, -1100), tex=T["concrete"])
ring[(-1, 0)].block((-1100, 0, -150), (-900, 120, 150), tex=T["crate"])

# Spawns (facing: 0 = +z, 90 = +x) and weapons.
for pos, facing in [((-1200, 0, 1200), 135), ((0, 0, 1300), 180), ((1250, 0, 0), 270), ((1250, 0, -850), 315),
                    ((0, 0, -1420), 0), ((-1250, 0, -1250), 45), ((-1300, 0, 0), 90), ((1250, H_RING, 0), 270),
                    ((300, 0, -300), 315), ((-300, 0, 300), 135)]:
    MAP.spawn(pos, facing)
for pos in [(0, 0, 0), (-1000, 0, 1000), (1000, 0, -1000), (0, 0, -1000), (-1000, 120, 0),
            (1000, H_RING, 1000), (1000, H_RING, -1000), (0, 0, 1000), (-375, 300, 375)]:
    MAP.weapon(pos)
