"""Spires: three buildings over a deep canyon, bridges at many heights (G5-like).

Plan: docs/plans/spires.md ("Refinement"). Three buildings in a row along x,
each 40 m long (z), with a 16 m chasm between each pair. The chasms are open to
the sky and at both ends (north and south), and drop 21 m below the ground
floor to a deadly canyon floor. Thin bridges without railings cross them at
four heights per chasm, some stacked over each other so you can drop from one
onto the one below. The buildings are open atria: galleries along the facades
at the bridges' heights, and long ramps hanging in the void between them.

  x: -3400  -2440 -2400      -840 -800      800 840      2400 2440   3400
       | WEST  |   | chasm W  |   | MIDDLE |   | chasm E  |   | EAST  |
  z: -2000..2000 everywhere (40 m)

  heights   chasm W's bridges: 0, 600, 1100, 1700; chasm E's: 300, 900, 1400 and
            2000 (roof to roof). Each building has a gallery on its facade at
            each height of the chasm it faces (the Middle: west galleries at the
            W heights, east galleries at the E heights) and a ground floor (0).
            Roofs at 2000, open to the sky.
  WEST      warm stone and wood. Ramps along the void: 0 -> 600 -> 1100 (along
            the galleries), 1100 -> 1700 (against the outer wall), a ladder from
            the top landing through a hatch onto the roof.
  MIDDLE    steel and blue (the hub). Ramps zig-zag across the void from side
            to side: 0 -> 300 (E) -> 600 (W) -> 900 (E) -> 1100 (W) -> 1400 (E) ->
            1700 (W). A lift straight from the ground floor to the roof.
  EAST      white and teal (a lab). Ramps 0 -> 300 -> 900 (along the galleries),
            900 -> 1400 (against the outer wall), a ladder onto the roof.

How it is written: the two end buildings share one layout (end_building), in
"outward" coordinates u = |x| (u grows away from the middle), placed with
side = -1 (West) or +1 (East).
Coordinates: 1 unit = 1 cm, +x = east, +z = north, y up; facing 0 = +z, 90 = +x.
"""
from pdmap.geom import Map
from pdmap.objects import LIFT_HALF_X, LIFT_HALF_Z

T = 40                                          # wall and slab thickness
Z = 2000                                        # everything's half length (z)
ROOF = 2000                                     # the roofs' floor
CEIL = ROOF - T                                 # the atria's ceiling
TOP = 2900                                      # the chasms' and roofs' top (open sky)
DEEP = -2500                                    # the canyon's deadly floor
BOTTOM = -400                                   # where a chasm's play space meets its depths
MX = 800                                        # the Middle: x -800..800
C0, C1 = MX + T, 2400                           # a chasm: |x| 840..2400
U0, UX = C1 + T, 3400                           # an end building: |x| 2440..3400
GD = 350                                        # a gallery's depth (from the facade)
SLAB = 40                                       # a gallery's or landing's thickness
RAMP = 300                                      # a ramp's width
HW = [600, 1100, 1700]                          # chasm W's gallery heights (over the ground floor)
HE = [300, 900, 1400]                           # chasm E's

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


def lift_rails(r, x, z, y, open_side):
    """Guard rails round a lift's hole in a floor at height y, on every side
    but open_side ("+x", "-x", "+z", "-z": where the bots wait for it). Without
    them people (and bots) walk into the empty shaft while the platform is away."""
    hx, hz = LIFT_HALF_X + 25, LIFT_HALF_Z + 25      # the hole (Map.lift)
    t, h = 15, 100
    sides = {"-x": ((x - hx - t, y, z - hz - t), (x - hx, y + h, z + hz + t)),
             "+x": ((x + hx, y, z - hz - t), (x + hx + t, y + h, z + hz + t)),
             "-z": ((x - hx, y, z - hz - t), (x + hx, y + h, z - hz)),
             "+z": ((x - hx, y, z + hz), (x + hx, y + h, z + hz + t))}
    for side, (lo, hi) in sides.items():
        if side != open_side:
            r.block(lo, hi, tex=TEX["steel"])


def xs(side, u0, u1):
    """Outward coordinates |x| = u0..u1 on a side -> (x0, x1), sorted."""
    return tuple(sorted((side * u0, side * u1)))


def slab(r, x0, x1, z0, z1, y, top, tex=None):
    """A floor slab (a gallery or a landing) whose top is at y."""
    r.block((x0, y - SLAB, z0), (x1, y, z1), tex=tex or TEX["steel"], top=top)


# ---- the chasms ------------------------------------------------------------------
# Each is two rooms stacked: the play space (from 4 m under the ground floor up to
# 9 m over the roofs, open to the sky above and at both ends) and the depths (a
# dark canyon down to the deadly floor), joined by the chasm's whole floor.
chasm, depths = {}, {}
for side, name in ((-1, "W"), (1, "E")):
    x0, x1 = xs(side, C0, C1)
    cx = (x0 + x1) / 2
    # (its floor is all hole: floor= only textures the doorways' and windows' sills)
    c = MAP.room(f"chasm-{name}", (x0, BOTTOM, -Z), (x1, TOP, Z), floor=TEX["deck"], wall=TEX["facade"],
                 ceiling=None, ambient=(46, 62, 72), open_sides="ns")
    for z in (-1300, 0, 1300):
        c.light((cx, ROOF + 200, z), AURORA if z <= 0 else (130, 190, 255), 2400)
        c.light((cx, 600, z), (150, 190, 200), 1600)        # the low bridges
    d = MAP.room(f"chasm-{name}-depths", (x0, DEEP, -Z), (x1, BOTTOM, Z), floor=TEX["rock"], wall=TEX["rock"],
                 ceiling=None, ambient=(26, 36, 44), open_sides="ns", lit=0.8)
    for z in (-1200, 1200):
        d.light((cx, -900, z), (70, 120, 140), 1800)
        d.light((cx, DEEP + 200, z), (40, 110, 90), 1600)   # a faint green glow at the bottom
    d.pit((x0, DEEP, -Z), (x1, DEEP, Z))
    MAP.connect(c, d, (x0, BOTTOM, -Z), (x1, BOTTOM, Z))
    chasm[name], depths[name] = c, d
cW, cE = chasm["W"], chasm["E"]


# ---- the end buildings (West and East) ---------------------------------------------
def end_building(side, name, tex, light, heights):
    """An end building: one atrium (ground floor to the roof slab), galleries
    along its facade at the three heights, ramps and landings in the void
    behind them, a ladder through a hatch onto its roof, and the roof.
    Returns (atrium, roof)."""
    kw = dict(floor=tex["floor"], wall=tex["wall"], wall_lower=(tex["band"], 110), ambient=(80, 78, 74))
    ax0, ax1 = xs(side, U0, UX)
    a = MAP.room(f"{name}-atrium", (ax0, 0, -Z), (ax1, CEIL, Z), ceiling=tex["ceiling"], **kw)
    for y in (300, 1200):
        for z in (-1400, 0, 1400):
            a.light((side * 2900, y, z), light, 1300)
    # the galleries: full length along the facade
    gx0, gx1 = xs(side, U0, U0 + GD)
    for h in heights:
        slab(a, gx0, gx1, -Z, Z, h, tex["floor"])
    # the ramps (u: the lane next to the galleries, and the lane at the outer wall)
    inner = xs(side, U0 + GD, U0 + GD + RAMP)
    outer = xs(side, UX - RAMP, UX)
    h1, h2, h3 = heights
    # ground -> h1 along the galleries, rising north; a landing; h1 -> h2 rising north
    r1 = (h1 * 2, -1700)                         # (run, start z): runs of 2 units per unit of rise
    z1 = r1[1] + r1[0]
    a.ramp((inner[0], 0, r1[1]), (inner[1], h1, z1), up="+z", top=tex["floor"], tex=TEX["steel"], thick=SLAB)
    slab(a, inner[0], inner[1], z1, z1 + 300, h1, tex["floor"])
    z2 = z1 + 300 + (h2 - h1) * 2
    a.ramp((inner[0], h1, z1 + 300), (inner[1], h2, z2), up="+z", top=tex["floor"], tex=TEX["steel"], thick=SLAB)
    # the landing across the void at h2 (on to the north wall: a floor, not a ledge to
    # walk off), then h2 -> h3 against the outer wall, rising south
    slab(a, min(inner[0], outer[0]), max(inner[1], outer[1]), z2, Z, h2, tex["floor"])
    z3 = z2 - (h3 - h2) * 2
    a.ramp((outer[0], h2, z3), (outer[1], h3, z2), up="-z", top=tex["floor"], tex=TEX["steel"], thick=SLAB)
    # the top landing across the void at h3 (on to the south wall; it joins the
    # galleries), and the roof ladder on the outer wall
    slab(a, min(inner[0], outer[0]), max(inner[1], outer[1]), -Z, z3, h3, tex["floor"])
    roof = MAP.room(f"{name}-roof", (ax0, ROOF, -Z), (ax1, TOP, Z), floor=TEX["deck"], wall=TEX["facade"],
                    ceiling=None, ambient=(60, 72, 84), open_sides="ns" + ("w" if side < 0 else "e"))
    roof.light((side * 2900, ROOF + 400, 0), AURORA, 2400)
    MAP.connect(roof, chasm["W" if side < 0 else "E"], (min(ax0, -C1), ROOF, -Z), (max(ax1, C1), TOP, Z))
    hz = z3 - 150                                # the ladder's z
    wall_x = side * UX
    hx0, hx1 = xs(side, UX - 140, UX)
    MAP.connect(a, roof, (hx0, CEIL, hz - 70), (hx1, ROOF, hz + 70))
    lx = wall_x - side * 4
    a.ladder((lx, h3, hz - 50), (lx, ROOF, hz + 50), top=(side * (UX - 220), ROOF, hz),
             face="-x" if side > 0 else "+x")
    return a, roof


W, Wroof = end_building(-1, "W", dict(floor=TEX["w_floor"], wall=TEX["w_wall"], band=TEX["w_band"],
                                      ceiling=TEX["w_ceiling"]), WARM, HW)
E, Eroof = end_building(1, "E", dict(floor=TEX["e_floor"], wall=TEX["e_wall"], band=TEX["e_band"],
                                     ceiling=TEX["e_ceiling"]), LAB, HE)

# ---- the Middle building -------------------------------------------------------------
M = MAP.room("M-atrium", (-MX, 0, -Z), (MX, CEIL, Z), floor=TEX["m_floor"], wall=TEX["m_wall"],
             ceiling=TEX["m_ceiling"], wall_lower=(TEX["m_band"], 110), ambient=(72, 76, 86))
for y in (300, 1200):
    for z in (-1400, 0, 1400):
        M.light((0, y, z), COLD, 1300)
VX = MX - GD                                    # the void between the galleries: x -450..450
for h in HW:
    slab(M, -MX, -VX, -Z, Z, h, TEX["m_floor"])
for h in HE:
    slab(M, VX, MX, -Z, Z, h, TEX["m_floor"])
# the zig-zag: each ramp crosses the void from one side's gallery to the other's
for (y0, y1, z) in ((0, 300, 1700), (300, 600, -1900), (600, 900, 1100), (900, 1100, -1300),
                    (1100, 1400, 400), (1400, 1700, -600)):
    up = "+x" if y1 in HE else "-x"
    M.ramp((-VX, y0, z), (VX, y1, z + 200), up=up, top=TEX["m_floor"], tex=TEX["steel"], thick=SLAB)
# the express lift: the ground floor straight up to the roof
Mroof = MAP.room("M-roof", (-MX, ROOF, -Z), (MX, TOP, Z), floor=TEX["m_floor"], wall=TEX["facade"],
                 ceiling=None, ambient=(60, 72, 84), open_sides="ns")
Mroof.light((0, ROOF + 400, -1000), AURORA, 2400)
Mroof.light((0, ROOF + 400, 1000), (130, 190, 255), 2400)
for c in (cW, cE):
    MAP.connect(c, Mroof, (-C1, ROOF, -Z), (C1, TOP, Z))
MAP.lift([M, Mroof], 0, 0, wait=(250, 0))
lift_rails(Mroof, 0, 0, ROOF, "+x")

# ---- the ground floors' doorways onto the chasms (more in the next step) ----------
MAP.door(W, cW, 1000, width=220, height=260)
MAP.door(M, cW, 1000, width=220, height=260)

# ---- spawns and weapons (provisional) ---------------------------------------------------
MAP.spawn((-3000, 0, 1200), 90)
MAP.spawn((-3000, 0, -1200), 90)
MAP.spawn((-2600, HW[0], 1500), 180)
MAP.spawn((-2600, HW[2], -1500), 0)
MAP.spawn((0, 0, -1000), 0)
MAP.spawn((0, 0, 1000), 180)
MAP.spawn((-620, HW[1], 0), 0)
MAP.spawn((620, HE[1], 0), 180)
MAP.spawn((3000, 0, 1200), 270)
MAP.spawn((3000, 0, -1200), 270)
MAP.spawn((2600, HE[0], 1500), 180)
MAP.spawn((2600, HE[2], -1500), 0)
MAP.weapon((-3000, 0, 0))
MAP.weapon((0, 0, 600))
MAP.weapon((3000, 0, 0))
MAP.weapon((0, ROOF, 1000))
