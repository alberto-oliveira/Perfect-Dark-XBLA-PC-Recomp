"""Spires: three towers in a row over a deep canyon, under the Attack Ship's sky.

Plan: docs/plans/spires.md. G5 Building-like: three buildings of three floors,
side by side along x, with a 10 m chasm between each pair. The chasms are open
to the sky above and at both ends (north and south), and drop 25 m below the
lowest floor to a deadly canyon floor. Bridges cross them at some levels only.

  x: -3400   -2000   -1000    1000    2000    3400
      | WEST  |chasm W| MIDDLE |chasm E| EAST  |     z: -1000..1000 (20 m)

  levels     bottom 0..400, middle 440..840, upper 880..1280 (floor..ceiling);
             walls and slabs 40 thick, as in the Atrium.
  WEST       warm stone and wood (offices). Per floor a facade hall along the
             chasm, rooms behind it. Its south back room on the bottom floor is
             a two-storey LOBBY; the lift rises from it straight to the upper
             floor (the "express"). Stairs bottom -> middle (north back room);
             a ladder hall (middle -> upper) between the back rooms.
  MIDDLE     steel and blue (the hub). Per floor: a core room round the 3-stop
             lift, a north and a south room, and a facade hall on each chasm.
             Stairs bottom -> middle (north room), middle -> upper (south room).
  EAST       white and teal (a lab). A ladder hall bottom -> middle with two
             ladders, a lift bottom -> middle (south back room), stairs middle ->
             upper (north back room); the upper floor's back is one big room.
  bridges    chasm W, bottom: solid and covered (deck, parapets, a roof you
               fall through), automatic BLAST DOORS at both ends.
             chasm W, y 640: the hidden CATWALK, narrow, no railings, hung under
               the glass bridge; a ladder up to it from a balcony at each end
               (middle floor, open doorways from both buildings).
             chasm W, upper: ALL GLASS (floor panes on a thin steel frame,
               glass railings). Shoot the floor out from under someone.
             chasm E, bottom: PARTLY GLASS (solid edges, a glass strip down the
               middle, glass railings).
             chasm E, middle: solid and open (low railings, pillars as cover),
               a RUSTY door (Ruins' sticky door) at its east end.
             chasm E, upper: no bridge.
  windows    open windows on every facade hall (jump out onto a bridge), and a
             wide LASER WINDOW from the Middle's upper west hall over the glass
             bridge: shoot through it, nobody gets through.
  balconies  at upper-floor level on the end buildings' facades: the west one
             beside the glass bridge, the east one over chasm E's middle bridge.
             Manual doors into the buildings; or drop off.
  teleports  West lobby -> East upper; East bottom -> West upper; the Middle's
             bottom south room -> each balcony.
  jump pad   a ledge off the Middle's upper east hall, across chasm E onto the
             east balcony (players only).
  roof nest  the Middle's whole roof, open to the sky, parapets and low cover,
             overlooking both chasms; a ladder through a hatch from the upper
             core is the only way up.

How it is written: the two end buildings share one layout, described in
"outward" coordinates u = |x| (u grows away from the middle) and placed with
side = -1 (West) or +1 (East); each adds its own vertical routes.
Coordinates: 1 unit = 1 cm, +x = east, +z = north, y up; facing 0 = +z, 90 = +x.
"""
from pdmap.geom import Map
from pdmap.objects import LIFT_HALF_X, LIFT_HALF_Z

T = 40                                          # wall and slab thickness
LV = [(0, 400), (440, 840), (880, 1280)]        # (floor, ceiling) per level
ROOF = 1320                                     # the Middle building's roof
TOP = 1700                                      # the chasms' and the roof nest's top (open sky)
Z = 1000                                        # the buildings' and chasms' half depth (z)
MX = 960                                        # the Middle building: x -960..960
C0, C1 = MX + T, 2000                           # a chasm: |x| from 1000 to 2000
U0 = C1 + T                                     # an end building's inner face (|x| = 2040)
UH = 2600                                       # its facade hall: |x| 2040..2600
UB = UH + T                                     # its back rooms: |x| 2640..3400
UX = 3400                                       # its outer wall
LZ = 160                                        # a ladder hall: z -160..160
DEEP = -2500                                    # the canyon's deadly floor
BRIDGE = 150                                    # a bridge's half width (z)

TEX = dict(
    # West: warm stone and wood
    w_floor=0x63F, w_wall=0x256, w_band=0x723, w_ceiling=0x90A,
    # Middle: steel and blue
    m_floor=0x89E, m_wall=0x11E, m_band=0x734, m_ceiling=0x719,
    # East: white and teal
    e_floor=0x2A8, e_wall=0x960, e_band=0x287, e_ceiling=0x90A,
    # outside: the facades, the canyon, the bridges
    facade=0x71B, rock=0x281, deck=0x13E, stone=0x271, steel=0x715,
)

MAP = Map("Spires")
MAP.sky = "aurora"

WARM, COLD, LAB = (255, 236, 205), (200, 225, 255), (225, 255, 240)
AURORA = (120, 230, 200)


def mid(r):
    """A room's centre (x, z)."""
    return (r.lo[0] + r.hi[0]) / 2, (r.lo[2] + r.hi[2]) / 2


def lift_rails(r, x, z, open_side):
    """Guard rails round a lift's hole in room r's floor (a stop above the
    bottom), on every side but open_side ("+x", "-x", "+z", "-z": where the bots
    wait for it). Without them, people (and bots) walk into the empty shaft
    while the platform is away; a bot was seen wedged on the hole's edge."""
    hx, hz = LIFT_HALF_X + 25, LIFT_HALF_Z + 25      # the hole (Map.lift)
    y, t, h = r.lo[1], 15, 100
    sides = {"-x": ((x - hx - t, y, z - hz - t), (x - hx, y + h, z + hz + t)),
             "+x": ((x + hx, y, z - hz - t), (x + hx + t, y + h, z + hz + t)),
             "-z": ((x - hx, y, z - hz - t), (x + hx, y + h, z - hz)),
             "+z": ((x - hx, y, z + hz), (x + hx, y + h, z + hz + t))}
    for side, (lo, hi) in sides.items():
        if side != open_side:
            r.block(lo, hi, tex=TEX["steel"])


def lamp(r, colour, radius=1100, *spots):
    """Ceiling lights: one in the middle of the room, or at the given (x, z)."""
    for x, z in spots or [mid(r)]:
        r.light((x, r.hi[1] - 50, z), colour, radius)


# ---- the chasms ------------------------------------------------------------------
# Each is two rooms stacked: the play space (from 4 m under the bottom floor up
# to 4 m over the Middle's roof, open to the sky above and at both ends) and the depths (a
# dark canyon down to the deadly floor), joined by the chasm's whole floor.
chasm, depths = {}, {}
for side, name in ((-1, "W"), (1, "E")):
    x0, x1 = sorted((side * C0, side * C1))
    # (its floor is all hole: floor= only textures the doorways' and windows' sills)
    c = MAP.room(f"chasm-{name}", (x0, -400, -Z), (x1, TOP, Z), floor=TEX["deck"], wall=TEX["facade"],
                 ceiling=None, ambient=(46, 62, 72), open_sides="ns")
    cx = (x0 + x1) / 2
    c.light((cx, ROOF, -500), AURORA, 2200)
    c.light((cx, ROOF, 500), (130, 190, 255), 2200)
    c.light((cx, 300, 0), (150, 190, 200), 1400)       # the bridges' level
    d = MAP.room(f"chasm-{name}-depths", (x0, DEEP, -Z), (x1, -400, Z), floor=TEX["rock"], wall=TEX["rock"],
                 ceiling=None, ambient=(26, 36, 44), open_sides="ns", lit=0.8)
    d.light((cx, -700, 0), (70, 120, 140), 1800)
    d.light((cx, DEEP + 200, 0), (40, 110, 90), 1600)   # a faint green glow at the bottom
    d.pit((x0, DEEP, -Z), (x1, DEEP, Z))
    MAP.connect(c, d, (x0, -400, -Z), (x1, -400, Z))
    chasm[name], depths[name] = c, d


# ---- the end buildings (West and East) ---------------------------------------------
def end_room(name, side, u0, u1, z0, z1, y0, y1, **kw):
    """A room of an end building, given in outward coordinates (u = |x|)."""
    xa, xb = sorted((side * u0, side * u1))
    return MAP.room(name, (xa, y0, z0), (xb, y1, z1), **kw)


def end_building(side, name, tex, light):
    """The rooms both end buildings share: per level the facade hall, the north
    and south back rooms (the West's bottom south room is its tall lobby, the
    East's upper back is one big room), and the ladder hall (West: middle ->
    upper, East: bottom -> middle). Returns the rooms by key (level, place)."""
    kw = dict(floor=tex["floor"], wall=tex["wall"], ceiling=tex["ceiling"], wall_lower=(tex["band"], 110),
              ambient=(80, 78, 74))
    R = {}
    for k, (y0, y1) in enumerate(LV):
        R[k, "hall"] = end_room(f"{name}{k}-hall", side, U0, UH, -Z, Z, y0, y1, **kw)
    west = side < 0
    # bottom: north back room (over the whole north half), the south one or the lobby
    R[0, "N"] = end_room(f"{name}0-N", side, UB, UX, -LZ if west else LZ + T, Z, *LV[0], **kw)
    if west:
        R[0, "S"] = end_room(f"{name}0-lobby", side, UB, UX, -Z, -LZ - T, LV[0][0], LV[1][1], **kw)
        R[1, "ladder"] = end_room(f"{name}-ladder", side, UB, UX, -LZ, LZ, LV[1][0], LV[2][1], **kw)
    else:
        R[0, "S"] = end_room(f"{name}0-S", side, UB, UX, -Z, -LZ - T, *LV[0], **kw)
        R[0, "ladder"] = end_room(f"{name}-ladder", side, UB, UX, -LZ, LZ, LV[0][0], LV[1][1], **kw)
    # middle: north and south (the West's south is the lobby's upper half)
    R[1, "N"] = end_room(f"{name}1-N", side, UB, UX, LZ + T, Z, *LV[1], **kw)
    if not west:
        R[1, "S"] = end_room(f"{name}1-S", side, UB, UX, -Z, -LZ - T, *LV[1], **kw)
    # upper: West north and south (the ladder hall's top between them), East one big room
    if west:
        R[2, "N"] = end_room(f"{name}2-N", side, UB, UX, LZ + T, Z, *LV[2], **kw)
        R[2, "S"] = end_room(f"{name}2-S", side, UB, UX, -Z, -LZ - T, *LV[2], **kw)
    else:
        R[2, "back"] = end_room(f"{name}2-back", side, UB, UX, -Z, Z, *LV[2], **kw)
    for key, r in R.items():
        x, z = mid(r)
        if key[1] == "hall":
            lamp(r, light, 1000, (x, -500), (x, 500))
        elif r.hi[2] - r.lo[2] > 1200:
            lamp(r, light, 1000, (x, -500), (x, 500))
        else:
            lamp(r, light, 1000)
    return R


def ux(side, u):
    return side * u


W = end_building(-1, "W", dict(floor=TEX["w_floor"], wall=TEX["w_wall"], band=TEX["w_band"],
                               ceiling=TEX["w_ceiling"]), WARM)
E = end_building(1, "E", dict(floor=TEX["e_floor"], wall=TEX["e_wall"], band=TEX["e_band"],
                              ceiling=TEX["e_ceiling"]), LAB)
# volume: pilasters on the facade halls' chasm walls, between the windows and doorways
for B, side in ((W, -1), (E, 1)):
    for k in range(3):
        y0, y1 = LV[k]
        for z in (-850, -300, 300, 850):
            xa, xb = sorted((side * U0, side * (U0 + 40)))
            B[k, "hall"].block((xa, y0, z - 30), (xb, y1, z + 30), tex=TEX["w_band"] if side < 0 else TEX["e_band"])

# West doorways
MAP.door(W[0, "hall"], W[0, "N"], 600, width=240)
MAP.door(W[0, "hall"], W[0, "N"], 0, width=200)
MAP.door(W[0, "hall"], W[0, "S"], -600, width=280, height=320)       # the lobby's wide entrance
MAP.door(W[0, "S"], W[0, "N"], -3000, width=220)                     # lobby <-> north room
MAP.door(W[1, "hall"], W[1, "N"], 600, width=240)
MAP.door(W[1, "hall"], W[1, "ladder"], 0, width=220)
MAP.door(W[1, "N"], W[1, "ladder"], -2800, width=200)
MAP.door(W[2, "hall"], W[2, "N"], 600, width=240)
MAP.door(W[2, "hall"], W[2, "S"], -600, width=240)
# from the ladder hall's middle floor, an open window down into the lobby
MAP.door(W[0, "S"], W[1, "ladder"], -3000, width=300, height=140, bottom=LV[1][0] + 90)
# the West's routes: stairs bottom -> middle along the outer wall (north room)
W[0, "N"].ramp((-UX, 0, 250), (-3150, LV[1][0], 890), up="+z", tex=TEX["stone"], top=TEX["w_floor"],
               stairs=True)
MAP.connect(W[0, "N"], W[1, "N"], (-UX, LV[0][1], 250), (-3150, LV[1][0], 890))
# the ladder: up the ladder hall's north wall to a doorway into the upper north room
MAP.door(W[2, "N"], W[1, "ladder"], -3200, width=120, height=220, bottom=LV[2][0])
W[1, "ladder"].ladder((-3250, LV[1][0], LZ - 4), (-3150, LV[2][0], LZ - 4), top=(-3200, LV[2][0], LZ + T + 120))
# the express lift: the lobby's floor straight up to the upper south room
MAP.lift([W[0, "S"], W[2, "S"]], -3150, -650, wait=(0, 250))
lift_rails(W[2, "S"], -3150, -650, "+z")

# East doorways
MAP.door(E[0, "hall"], E[0, "N"], 600, width=240)
MAP.door(E[0, "hall"], E[0, "S"], -600, width=240)
MAP.door(E[0, "hall"], E[0, "ladder"], 0, width=220)
MAP.door(E[1, "hall"], E[1, "N"], 600, width=240)
MAP.door(E[1, "hall"], E[1, "S"], -600, width=240)
MAP.door(E[2, "hall"], E[2, "back"], 600, width=240)
MAP.door(E[2, "hall"], E[2, "back"], -400, width=240)
# two ladders up the ladder hall, into the middle north and south rooms
MAP.door(E[1, "N"], E[0, "ladder"], 3200, width=120, height=220, bottom=LV[1][0])
E[0, "ladder"].ladder((3150, 0, LZ - 4), (3250, LV[1][0], LZ - 4), top=(3200, LV[1][0], LZ + T + 120))
MAP.door(E[1, "S"], E[0, "ladder"], 2950, width=120, height=220, bottom=LV[1][0])
E[0, "ladder"].ladder((2900, 0, -LZ + 4), (3000, LV[1][0], -LZ + 4), top=(2950, LV[1][0], -LZ - T - 120))
# a lift bottom -> middle (south back rooms)
MAP.lift([E[0, "S"], E[1, "S"]], 3150, -650, wait=(0, 250))
lift_rails(E[1, "S"], 3150, -650, "+z")
# stairs middle -> upper along the outer wall (north room), rising south: the run-up
# is at the north wall, and the upper back room's floor carries on past the top
E[1, "N"].ramp((3150, LV[1][0], 250), (UX, LV[2][0], 890), up="-z", tex=TEX["stone"], top=TEX["e_floor"],
               stairs=True)
MAP.connect(E[1, "N"], E[2, "back"], (3150, LV[1][1], 250), (UX, LV[2][0], 890))


# ---- the Middle building -------------------------------------------------------------
MKW = dict(floor=TEX["m_floor"], wall=TEX["m_wall"], ceiling=TEX["m_ceiling"], wall_lower=(TEX["m_band"], 110),
           ambient=(72, 76, 86))
HX = 520                    # the inner rooms: x -520..520 (the halls: |x| 560..960)
CZ = 200                    # the core: z -200..200 (north and south rooms: |z| 240..1000)
M = {}
for k, (y0, y1) in enumerate(LV):
    M[k, "hallW"] = MAP.room(f"M{k}-hallW", (-MX, y0, -Z), (-HX - T, y1, Z), **MKW)
    M[k, "hallE"] = MAP.room(f"M{k}-hallE", (HX + T, y0, -Z), (MX, y1, Z), **MKW)
    M[k, "N"] = MAP.room(f"M{k}-N", (-HX, y0, CZ + T), (HX, y1, Z), **MKW)
    M[k, "S"] = MAP.room(f"M{k}-S", (-HX, y0, -Z), (HX, y1, -CZ - T), **MKW)
    M[k, "core"] = MAP.room(f"M{k}-core", (-HX, y0, -CZ), (HX, y1, CZ), **MKW)
    for h in ("hallW", "hallE"):
        x, _ = mid(M[k, h])
        lamp(M[k, h], COLD, 1000, (x, -500), (x, 500))
    lamp(M[k, "N"], COLD, 1100)
    lamp(M[k, "S"], COLD, 1100)
    lamp(M[k, "core"], (170, 200, 255), 900, (-300, 0), (300, 0))
    # doorways: each hall into the north, core and south rooms; the core into both
    for h in ("hallW", "hallE"):
        MAP.door(M[k, h], M[k, "N"], 620, width=220)
        MAP.door(M[k, h], M[k, "S"], -620, width=220)
        if k != 1:
            MAP.door(M[k, h], M[k, "core"], 0, width=200)
    MAP.door(M[k, "core"], M[k, "N"], -300, width=220)
    MAP.door(M[k, "core"], M[k, "S"], 300, width=220)
# the 3-stop lift in the core
MAP.lift([M[0, "core"], M[1, "core"], M[2, "core"]], 0, 0, wait=(250, 0))
for k in (1, 2):
    lift_rails(M[k, "core"], 0, 0, "+x")
# stairs: bottom -> middle in the north room (rising east, against the north wall),
# middle -> upper in the south room (rising west, against the south wall)
M[0, "N"].ramp((-300, 0, 750), (340, LV[1][0], Z), up="+x", tex=TEX["steel"], top=TEX["m_floor"], stairs=True)
MAP.connect(M[0, "N"], M[1, "N"], (-300, LV[0][1], 750), (340, LV[1][0], Z))
M[1, "S"].ramp((-340, LV[1][0], -Z), (300, LV[2][0], -750), up="-x", tex=TEX["steel"], top=TEX["m_floor"],
               stairs=True)
MAP.connect(M[1, "S"], M[2, "S"], (-340, LV[1][1], -Z), (300, LV[2][0], -750))
# volume: pilasters on the halls' facade walls, between the windows and doorways
for k in range(3):
    y0, y1 = LV[k]
    for z in (-850, -300, 300, 850):
        M[k, "hallW"].block((-MX, y0, z - 30), (-MX + 40, y1, z + 30), tex=TEX["steel"])
        M[k, "hallE"].block((MX - 40, y0, z - 30), (MX, y1, z + 30), tex=TEX["steel"])

# ---- the bridges -----------------------------------------------------------------------
cW, cE = chasm["W"], chasm["E"]
# Chasm W, bottom: a covered bridge (G5's). Deck, parapets, posts and a roof.
cW.block((-C1, -60, -BRIDGE), (-C0, 0, BRIDGE), tex=TEX["stone"], top=TEX["deck"])
for z in (-BRIDGE, BRIDGE - 20):
    cW.block((-C1, 0, z), (-C0, 100, z + 20), tex=TEX["stone"])                    # parapets
    for x in (-1750, -1500, -1250):
        cW.block((x - 15, 100, z), (x + 15, 270, z + 20), tex=TEX["steel"])          # posts
# the roof: drawn only, so whoever falls through the glass bridge above drops
# through it onto the deck (instead of being stranded on top)
cW.block((-C1, 270, -BRIDGE - 20), (-C0, 300, BRIDGE + 20), tex=TEX["steel"], collide=False)
MAP.door(W[0, "hall"], cW, 0, width=240, height=260, slider=True)        # blast doors
MAP.door(M[0, "hallW"], cW, 0, width=240, height=260, slider=True)


def glass_bridge(c, y, x0, x1, strip):
    """Glass floor panes from x0 to x1 at height y, |z| < strip (two panes
    end to end), steel rails under their long edges, and glass railings
    (two panes a side, 110 high) along the bridge's edges."""
    xm = (x0 + x1) / 2
    for a, b in ((x0, xm), (xm, x1)):
        MAP.glass_pane((a, y, -strip), (b, y, strip))
        for z in (-BRIDGE, BRIDGE):
            MAP.glass_pane((a, y, z), (b, y + 110, z))
    for z in (-strip, strip):
        c.block((x0, y - 30, z - 10), (x1, y - 2, z + 10), tex=TEX["steel"], collide=False)


# Chasm W, upper: all glass.
glass_bridge(cW, LV[2][0], -C1, -C0, BRIDGE)
MAP.door(W[2, "hall"], cW, 0, width=240, height=260)
MAP.door(M[2, "hallW"], cW, 0, width=240, height=260)

# Chasm W, the catwalk (top at 640), under the glass bridge, and its balconies.
# Each balcony is a ledge at middle-floor level in front of a doorway; a post at
# its chasm edge holds up the catwalk's end, with a ladder on the post's face.
CW_Y = 640
y = LV[1][0]
for bx0, bx1, post, face, door_room in ((-C1, -1700, (-1740, -1700), "-x", W[1, "hall"]),
                                       (-1300, -C0, (-1300, -1260), "+x", M[1, "hallW"])):
    cW.block((bx0, y - 60, -300), (bx1, y, 300), tex=TEX["stone"], top=TEX["deck"])      # the balcony
    cW.block((post[0], y, -60), (post[1], CW_Y - 40, 60), tex=TEX["steel"])              # the post
    px = post[0] - 4 if face == "-x" else post[1] + 4
    top_x = post[0] + 60 if face == "-x" else post[1] - 60
    cW.ladder((px, y, -50), (px, CW_Y, 50), top=(top_x, CW_Y, 0), face=face)
    MAP.door(door_room, cW, 0, width=220, height=260)
cW.block((-1740, CW_Y - 40, -60), (-1260, CW_Y, 60), tex=TEX["steel"], top=TEX["deck"])   # the catwalk

# Chasm E, bottom: partly glass (solid edges, a glass strip, glass railings).
cE.block((C0, -60, -BRIDGE), (C1, 0, -60), tex=TEX["stone"], top=TEX["deck"])
cE.block((C0, -60, 60), (C1, 0, BRIDGE), tex=TEX["stone"], top=TEX["deck"])
glass_bridge(cE, 0, C0, C1, 60)
MAP.door(M[0, "hallE"], cE, 0, width=240, height=260)
MAP.door(E[0, "hall"], cE, 0, width=240, height=260)
# Chasm E, middle: an open bridge, low railings, two pillars for cover.
y = LV[1][0]
cE.block((C0, y - 60, -BRIDGE), (C1, y, BRIDGE), tex=TEX["stone"], top=TEX["deck"])
for z in (-BRIDGE, BRIDGE - 15):
    cE.block((C0, y, z), (C1, y + 90, z + 15), tex=TEX["steel"])                    # railings
cE.block((1330, y, -BRIDGE + 15), (1400, y + 200, -40), tex=TEX["stone"])           # pillars, staggered
cE.block((1600, y, 40), (1670, y + 200, BRIDGE - 15), tex=TEX["stone"])
MAP.door(M[1, "hallE"], cE, 0, width=240, height=260)
MAP.door(E[1, "hall"], cE, 0, width=220, height=260, slider=True, rusty=True)
# facade windows onto the chasms (open: the brave can jump out onto a bridge)
for k in range(3):
    for z in (-600, 600):
        if (k, z) != (2, -600):            # there: the laser window
            MAP.door(M[k, "hallW"], cW, z, width=300, height=150, bottom=LV[k][0] + 100)
        MAP.door(M[k, "hallE"], cE, z, width=300, height=150, bottom=LV[k][0] + 100)
        MAP.door(W[k, "hall"], cW, z, width=300, height=150, bottom=LV[k][0] + 100)
        MAP.door(E[k, "hall"], cE, z, width=300, height=150, bottom=LV[k][0] + 100)

# The laser window: the Middle's upper west hall over the glass bridge, floor to
# 2.2 m, 5 m wide. Shots and looks pass; people don't.
MAP.laser_gate(M[2, "hallW"], cW, -550, width=500, height=220, beams=5)

# ---- the balconies, the jump pad -------------------------------------------------
# Ledges at upper-floor level on the end buildings' facades, reached by the
# Middle's teleporters (below) and left by a MANUAL door into the building, or by
# dropping off.
#   west: beside the glass bridge (its railing between them: shoot it to step
#         across), over the catwalk's west balcony
#   east: over chasm E's middle bridge (drop onto it), and the jump pad's landing
y = LV[2][0]
cW.block((-C1, y - 60, -550), (-1650, y, -170), tex=TEX["stone"], top=TEX["deck"])
MAP.door(W[2, "hall"], cW, -330, width=200, height=240, slider=True, auto=False)
cE.block((1650, y - 60, -300), (C1, y, 300), tex=TEX["stone"], top=TEX["deck"])
MAP.door(E[2, "hall"], cE, 0, width=200, height=240, slider=True, auto=False)
# The jump pad: a ledge off the Middle's upper east hall, across chasm E onto
# the east balcony (players only; the balcony's door and wall catch overshoots).
cE.block((C0, y - 60, -250), (1250, y, 250), tex=TEX["stone"], top=TEX["deck"])
MAP.door(M[2, "hallE"], cE, 0, width=220, height=260)
cE.jump_pad((1150, y, 0), (1725, y, 0), apex=200)   # lands ~2 m past its target

# ---- teleporters -------------------------------------------------------------------
# End to end: the West's lobby -> the East's upper back room, the East's bottom
# north room -> the West's upper north room. The Middle's bottom south room ->
# each balcony. (Facing: map degrees, 0 = +z, 90 = +x.)
W[0, "S"].teleporter((-2800, 0, -880), (3000, LV[2][0], 700), facing=270)
E[0, "N"].teleporter((3150, 0, 850), (-3000, LV[2][0], 700), facing=90)
M[0, "S"].teleporter((-250, 0, -700), (-1825, LV[2][0], -360), facing=90)
M[0, "S"].teleporter((250, 0, -700), (1825, LV[2][0], 0), facing=270)

# ---- the roof nest -------------------------------------------------------------------
# A terrace across the Middle building's roof (10 m deep), open to the sky,
# behind a parapet. It opens onto both chasms (so they are drawn from up here:
# rooms show only through openings), and is reached only by a ladder through a
# hatch from the upper core (a deliberate one-way-in nook, for sniping down both
# chasms). Kept small so it stays a nook, not a fourth floor.
RZ = 500
roof = MAP.room("roof", (-MX, ROOF, -RZ), (MX, TOP, RZ), floor=TEX["m_floor"], wall=TEX["facade"],
                ceiling=None, ambient=(60, 72, 84), open_sides="ns")
roof.light((0, TOP, 0), AURORA, 2000)
for c in (cW, cE):
    MAP.connect(c, roof, (-C1, ROOF, -RZ), (C1, TOP, RZ))
for lo, hi in (((-MX, ROOF, -RZ), (MX, ROOF + 110, -RZ + 30)), ((-MX, ROOF, RZ - 30), (MX, ROOF + 110, RZ)),
               ((-MX, ROOF, -RZ + 30), (-MX + 30, ROOF + 110, RZ - 30)),
               ((MX - 30, ROOF, -RZ + 30), (MX, ROOF + 110, RZ - 30))):
    roof.block(lo, hi, tex=TEX["stone"])
for lo, hi in (((-300, ROOF, -380), (-160, ROOF + 90, -240)), ((560, ROOF, 200), (700, ROOF + 70, 340)),
               ((-660, ROOF, 180), (-560, ROOF + 120, 300))):
    roof.block(lo, hi, tex=TEX["steel"])                        # vents and housings: low cover
# the hatch: up the upper core's north wall, through the roof slab
MAP.connect(M[2, "core"], roof, (330, LV[2][1], 80), (470, ROOF, CZ))
M[2, "core"].ladder((350, LV[2][0], CZ - 4), (450, ROOF, CZ - 4), top=(400, ROOF, CZ + 160), face="-z")

# ---- spawns and weapons ---------------------------------------------------------------
# 12 spawns: every building and level, none on a pad or a route's run-up.
MAP.spawn((-3000, 0, 600), 90)                  # West bottom north room
MAP.spawn((-2300, 0, -600), 90)                 # West bottom hall
MAP.spawn((-2900, LV[1][0], 600), 90)           # West middle north room
MAP.spawn((-2900, LV[2][0], -400), 90)          # West upper south room
MAP.spawn((0, 0, -400), 0)                      # Middle bottom south room
MAP.spawn((-760, LV[1][0], -400), 0)            # Middle middle west hall
MAP.spawn((300, LV[1][0], 500), 180)            # Middle middle north room
MAP.spawn((0, LV[2][0], 600), 180)              # Middle upper north room
MAP.spawn((3000, 0, 500), 270)                  # East bottom north room
MAP.spawn((2900, LV[1][0], 600), 270)           # East middle north room
MAP.spawn((2300, LV[1][0], -600), 270)          # East middle hall
MAP.spawn((3000, LV[2][0], -500), 270)          # East upper back room
# Weapon spots (the slot order): the bridges, the balconies, the catwalk's ends,
# the roof nest (the sniper's spot), then one per building and level.
MAP.weapon((-1500, 0, 0))                       # the covered bridge
MAP.weapon((1500, LV[1][0], 0), crate=(0, 70))  # the open bridge
MAP.weapon((-1825, LV[2][0], -480))             # the west balcony
MAP.weapon((1825, LV[2][0], 200))               # the east balcony
MAP.weapon((-1850, LV[1][0], 200))              # the catwalk's west balcony
MAP.weapon((-1150, LV[1][0], -200))             # the catwalk's Middle balcony
MAP.weapon((0, ROOF, -300))                     # the roof nest
MAP.weapon((-2850, 0, -350))                    # West lobby
MAP.weapon((-3000, LV[1][0], 500))              # West middle north room
MAP.weapon((-2850, LV[2][0], -900))             # West upper south room
MAP.weapon((300, 0, 400))                       # Middle bottom north room
MAP.weapon((0, LV[1][0], 600))                  # Middle middle north room
MAP.weapon((-300, LV[2][0], -400))              # Middle upper south room
MAP.weapon((3000, 0, -900))                     # East bottom south room
MAP.weapon((3000, LV[1][0], -500))              # East middle south room
MAP.weapon((3000, LV[2][0], 400))               # East upper back room
