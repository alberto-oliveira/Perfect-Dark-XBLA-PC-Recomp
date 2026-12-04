"""Spike (TEMP, Spires step 1): a test map for the toolkit's new pieces.

Not a map to play: each piece Spires needs, once, so a scenario can check it.

  chasm      10 m wide, open to the sky above and on its north and south
             sides (open_sides="ns": invisible barriers), over a 21 m deep
             canyon (`depths`) with a deadly floor
  bridges    bottom level: a solid deck, a RUSTY door (Ruins' sticky door) at
             its west end; upper level: a glass floor (Grid's glass floor
             object) with glass railings
  west       three rooms stacked (bottom, middle, upper) with a 3-stop lift
  east       a bottom and an upper room, each opening onto its bridge

Coordinates: +x = east, +z = north, 1 unit = 1 cm.
"""
from pdmap.geom import Map

T = 40                       # walls and slabs
LEVELS = [(0, 400), (440, 840), (880, 1280)]   # (floor, ceiling) per level
CX = 500                     # the chasm: x -500..500
DEEP = -2500                 # the depths' deadly floor
BRIDGE = 150                 # the bridges' half width (z)

TEX = dict(floor=0x723, wall=0x24F, stone=0x271, ceiling=0x90A, deck=0x13E, dark=0x271)

MAP = Map("Spike")
MAP.sky = "aurora"

# ---- the chasm -----------------------------------------------------------------
chasm = MAP.room("chasm", (-CX, -400, -1000), (CX, 1320, 1000), floor=TEX["stone"], wall=TEX["stone"],
                 ceiling=None, ambient=(40, 60, 70), open_sides="ns")
chasm.light((0, 1300, 0), (120, 230, 200), 2600)
depths = MAP.room("depths", (-CX, DEEP, -1000), (CX, -400, 1000), floor=TEX["dark"], wall=TEX["dark"],
                  ceiling=None, ambient=(20, 26, 32), open_sides="ns", lit=0.5)
depths.light((0, -500, 0), (60, 90, 110), 1600)
depths.pit((-CX, DEEP, -1000), (CX, DEEP, 1000))
MAP.connect(chasm, depths, (-CX, -400, -1000), (CX, -400, 1000))   # the chasm's whole floor

# The bottom bridge: a solid deck (its top is the bottom level's floor).
chasm.block((-CX, -60, -BRIDGE), (CX, 0, BRIDGE), tex=TEX["stone"], top=TEX["deck"])

# A ledge out to the open north side: walk into its invisible barrier.
chasm.block((-CX, -60, 600), (CX, 0, 1000), tex=TEX["stone"], top=TEX["deck"])

# The upper bridge: glass floor panes over a thin steel frame, glass railings.
GY = LEVELS[2][0]
# two 5 m panes: wider than the model's own 3.33 m (XTOPADBOUNDS stretches it)
for x0 in (-CX, 0):
    MAP.glass_pane((x0, GY, -BRIDGE), (x0 + CX, GY, BRIDGE))
for z in (-BRIDGE, BRIDGE):
    MAP.glass_pane((-CX, GY, z), (CX, GY + 110, z))
    # the frame's side rails, under the panes' edges (not walkable: under the glass)
    chasm.block((-CX, GY - 30, z - 10), (CX, GY - 2, z + 10), tex=TEX["wall"], collide=False)

# ---- the west building: three rooms stacked, a 3-stop lift ------------------------
WX0, WX1 = -1700, -CX - T
west = []
for k, (y0, y1) in enumerate(LEVELS):
    r = MAP.room(f"west{k}", (WX0, y0, -600), (WX1, y1, 600), floor=TEX["floor"], wall=TEX["wall"],
                 ceiling=TEX["ceiling"])
    r.light(((WX0 + WX1) / 2, y1 - 40, 0), (255, 240, 220), 1300)
    west.append(r)
MAP.lift(west, -1300, -300, wait=(0, 220))
# into the chasm: the rusty door on the bottom bridge, a plain doorway on the glass bridge
MAP.door(west[0], chasm, 0, width=220, slider=True, rusty=True)
MAP.door(west[2], chasm, 0, width=220)

# ---- the east building: bottom and upper rooms -------------------------------------
EX0, EX1 = CX + T, 1700
east = {}
for k in (0, 2):
    y0, y1 = LEVELS[k]
    r = MAP.room(f"east{k}", (EX0, y0, -600), (EX1, y1, 600), floor=TEX["floor"], wall=TEX["wall"],
                 ceiling=TEX["ceiling"])
    r.light(((EX0 + EX1) / 2, y1 - 40, 0), (220, 255, 230), 1300)
    east[k] = r
    MAP.door(r, chasm, 0, width=220)

# ---- spawns, a weapon --------------------------------------------------------------
MAP.spawn((-1100, 0, 300), 90)
MAP.spawn((1100, 0, 300), 270)
MAP.spawn((-1100, 880, 300), 90)
MAP.spawn((1100, 880, 300), 270)
MAP.weapon((-900, 0, -400))
