"""Thick Walls: a small test map for the custom maps toolkit (step 7c, R1/R2).

Not a map to play: it checks the new pieces in the game.
  west   a room with a 40-unit wall to the east room: a plain doorway through it,
         and a MANUAL sliding door further south (press the action button)
  east   the east room, open to the sky (sunset), with roof girders, pilasters
         and a lower wall band
  upper  a room above the west one, on a 40-unit floor slab, reached by stairs
         through a shaft in the slab
  shaft  a tall room west of the west room: in from the ground floor, a LADDER
         up its east wall to a doorway into the upper room
"""
from pdmap.geom import Map

W = 40          # wall / slab thickness
H = 400         # ground rooms' height

MAP = Map("Thick Walls")
MAP.sky = "sunset"

west = MAP.room("west", (-1200, 0, -800), (-W // 2, H, 800), floor=0x13E, wall=0x271, ceiling=0x90A,
                ambient=(80, 78, 76), wall_lower=(0x1F3, 110))
west.light((-600, 350, 0), (255, 235, 210), 1200)
east = MAP.room("east", (W // 2, 0, -800), (1200, 900, 800), floor=0x723, wall=0x24F, ceiling=None,
                ambient=(96, 86, 80), wall_lower=(0x271, 140))
east.light((600, 800, 0), (255, 200, 150), 1400)
upper = MAP.room("upper", (-1200, H + W, -800), (-W // 2, H + W + 360, 800), floor=0x926, wall=0x24F,
                 ceiling=0x90A, ambient=(76, 72, 70))
upper.light((-600, H + W + 300, 0), (255, 230, 200), 1100)

# A plain doorway through the 40-unit wall, and a manual sliding door.
MAP.door(west, east, 300, width=260)
MAP.door(west, east, -450, width=200, height=240, slider=True, auto=False)
# A window from the upper room over the east room (through the same wall's upper part).
MAP.door(upper, east, 0, width=500, height=150, bottom=H + W + 100)

# Stairs in the west room up through the slab into the upper room.
west.ramp((-1150, 0, 100), (-900, H + W, 750), up="+z", tex=0x271, stairs=True)
MAP.connect(west, upper, (-1150, H, 100), (-900, H + W, 750))

# The ladder shaft: in from the west room at ground level; the ladder (a few
# units off its east wall) climbs to a doorway into the upper room.
shaft = MAP.room("shaft", (-1600, 0, -400), (-1200 - W, 2 * H, 400), floor=0x13E, wall=0x271,
                 ceiling=0x90A, ambient=(80, 80, 84))
shaft.light((-1420, 700, 0), (220, 235, 255), 900)
MAP.door(shaft, west, -250, width=180)
MAP.door(shaft, upper, 0, width=120, height=220, bottom=H + W)
shaft.ladder((-1200 - W - 4, 0, -50), (-1200 - W - 4, H + W, 50), top=(-1100, H + W, 0))

# Volume: pilasters on the east room's walls, girders across its open roof,
# beams under the west room's ceiling.
for z in (-600, -200, 200, 600):
    east.block((1140, 0, z - 40), (1200, 900, z + 40), tex=0x271)
for x in (300, 700):
    east.block((x - 30, 820, -800), (x + 30, 880, 800), tex=0x271, collide=False)
for z in (-400, 0, 400):
    west.block((-1200, H - 40, z - 25), (-W // 2, H, z + 25), tex=0x271, collide=False)

# Crates of varied sizes.
east.block((300, 0, -500), (500, 200, -300), tex=0x186)
east.block((600, 0, 200), (720, 90, 320), tex=0x186)
east.block((800, 0, -100), (1100, 120, 50), tex=0x186)

# A flat glass pane (a skylight) over the east room's open roof.
MAP.flat_glass((400, 860, -400), (800, 860, 0))

MAP.spawn((-600, 0, -300), 90)
MAP.spawn((600, 0, 500), 270)
MAP.spawn((-600, H + W, -400), 90)
MAP.weapon((600, 0, 0))
