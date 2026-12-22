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
            1700 (W). Grid's elevator from the ground floor to the roof.
  ROOMS     on the ground floors: behind each end building's outer wall a
            corridor and two back rooms; a room off each end of the Middle.
  EAST      white and teal (a lab). Ramps 0 -> 300 -> 900 (along the galleries),
            900 -> 1400 (against the outer wall), a ladder onto the roof.

How it is written: the two end buildings share one layout (end_building), in
"outward" coordinates u = |x| (u grows away from the middle), placed with
side = -1 (West) or +1 (East).
Coordinates: 1 unit = 1 cm, +x = east, +z = north, y up; facing 0 = +z, 90 = +x.
"""
from pdmap.geom import Map, subtract
from pdmap.bake import Bake

T = 40                                          # wall and slab thickness
Z = 2000                                        # everything's half length (z)
ROOF = 2000                                     # the roofs' floor
CEIL = ROOF - T                                 # the atria's ceiling
TOP = 3400                                      # the chasms' and roofs' top (open sky)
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

MAP = Map("Spires", cell=360)                   # bigger lighting pieces: every room under the 64 KB of vertices
MAP.sky = "aurora"
# The bake (pdmap/bake.py): shadows from every light, corner occlusion, and the
# aurora's faint glow from high above, down into the chasms; lighter than the Atrium's,
# as Spires is a dark map already (a stronger glow tinted the roofs teal).
MAP.bake = Bake(sun=(0.15, 1.0, 0.1), sun_colour=(120, 230, 200), sun_strength=0.12, shadow_keep=0.4, ao=0.45,
                ambient_gain=1.5)

WARM, COLD, LAB = (255, 236, 205), (200, 225, 255), (225, 255, 240)
# coloured lamps: the dark rooms' only light, and accents here and there
RED, CYAN, GREEN, AMBER, VIOLET, TEAL = ((255, 60, 45), (60, 200, 255), (90, 255, 120), (255, 165, 60),
                                        (190, 90, 255), (60, 230, 200))
DARK = (14, 14, 18)                              # a dark room's ambient
AURORA = (120, 230, 200)


def xs(side, u0, u1):
    """Outward coordinates |x| = u0..u1 on a side -> (x0, x1), sorted."""
    return tuple(sorted((side * u0, side * u1)))


def slab(r, x0, x1, z0, z1, y, top, tex=None):
    """A floor slab (a gallery or a landing) whose top is at y."""
    r.block((x0, y - SLAB, z0), (x1, y, z1), tex=tex or TEX["steel"], top=top)


def hollow_tower(r, box, y0, y1, floors, holes, light, tex=None, top=None):
    """A hollow tower in room r, built from blocks: walls T thick round the
    footprint box = (x0, z0, x1, z1) from y0 up to y1, and slabs inside.
      floors: the heights of the slabs (their tops) inside the walls; the top
              one is usually y1 (the tower's roof, a perch you stand on).
              Each floor's ladder hatch is given in `holes`.
      holes:  {"-x" | "+x" | "-z" | "+z": [(a0, a1, b0, b1), ...]} openings in
              each wall: a = along the wall (z for the x walls, x for the z
              walls), b = height. Doorways go down to the floor; windows have
              a sill (no jump button: a sill 90 high keeps people in).
              Also {"floor <y>": [(x0, z0, x1, z1), ...]}: the hatches in the
              slab at y, where a ladder comes up through it.
      light:  (colour, radius) for a light at each floor, inside.
    The x walls cover the footprint's whole z; the z walls sit between them."""
    x0, z0, x1, z1 = box
    tex = tex or TEX["facade"]
    walls = {"-x": (0, x0, x0 + T, (z0, z1)), "+x": (0, x1 - T, x1, (z0, z1)),
             "-z": (2, z0, z0 + T, (x0 + T, x1 - T)), "+z": (2, z1 - T, z1, (x0 + T, x1 - T))}
    for name, (axis, c0, c1, (a0, a1)) in walls.items():
        for (u0, v0, u1, v1) in subtract((a0, y0, a1, y1), holes.get(name, [])):
            if axis == 0:
                r.block((c0, v0, u0), (c1, v1, u1), tex=tex, top=TEX["deck"])
            else:
                r.block((u0, v0, c0), (u1, v1, c1), tex=tex, top=TEX["deck"])
    ix0, iz0, ix1, iz1 = x0 + T, z0 + T, x1 - T, z1 - T
    for y in floors:
        for (u0, v0, u1, v1) in subtract((ix0, iz0, ix1, iz1), holes.get(f"floor {y}", [])):
            r.block((u0, y - SLAB, v0), (u1, y, v1), tex=TEX["steel"], top=TEX["deck"])
    colour, radius = light
    for y in [y0] + [f for f in floors if f < y1]:
        r.light(((x0 + x1) / 2, y + 200, (z0 + z1) / 2), colour, radius)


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
                 ceiling=None, ambient=(18, 24, 32), open_sides="ns")
    # dark between the buildings: a dim glow of the sky from above, a little
    # light on the low bridges; the towers' coloured lamps stand out
    for z in (-1300, 0, 1300):
        c.light((cx, ROOF + 200, z), (70, 130, 115) if z <= 0 else (75, 110, 150), 2200)
        c.light((cx, 600, z), (70, 90, 105), 1300)          # the low bridges
    d = MAP.room(f"chasm-{name}-depths", (x0, DEEP, -Z), (x1, BOTTOM, Z), floor=TEX["rock"], wall=TEX["rock"],
                 ceiling=None, ambient=(12, 16, 22), open_sides="ns", lit=0.8)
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
    hx0, hx1 = xs(side, UX - 140, UX)
    MAP.connect(a, roof, (hx0, CEIL, hz - 70), (hx1, ROOF, hz + 70))
    # The ladder is on a steel post under the hatch's inner edge, facing the outer
    # wall: the climber stands between the two, faces inwards, and at the top steps
    # forward off the ceiling slab's edge onto the roof, as on Warehouse's ladders.
    # (On the outer wall, which goes on up, he stopped in the hatch and had to turn
    # round to get off: the bots can't, and stayed at its foot.)
    px0, px1 = xs(side, UX - 160, UX - 140)
    a.block((px0, h3, hz - 60), (px1, CEIL, hz + 60), tex=TEX["steel"])
    lx = side * (UX - 136)
    a.ladder((lx, h3, hz - 50), (lx, ROOF, hz + 50), top=(side * (UX - 220), ROOF, hz),
             face="+x" if side > 0 else "-x")
    return a, roof


W, Wroof = end_building(-1, "W", dict(floor=TEX["w_floor"], wall=TEX["w_wall"], band=TEX["w_band"],
                                      ceiling=TEX["w_ceiling"]), WARM, HW)
E, Eroof = end_building(1, "E", dict(floor=TEX["e_floor"], wall=TEX["e_wall"], band=TEX["e_band"],
                                     ceiling=TEX["e_ceiling"]), LAB, HE)

# ---- the Middle building -------------------------------------------------------------
M = MAP.room("M-atrium", (-MX, 0, -Z), (MX, CEIL, Z), floor=TEX["m_floor"], wall=TEX["m_wall"],
             ceiling=TEX["m_ceiling"], wall_lower=(TEX["m_band"], 110), ambient=(72, 76, 86))
for y in (300, 1200):
    for z in (-1400, -600, 600, 1400):          # (none at z 0: the elevator's shaft)
        M.light((0, y, z), COLD, 1100)
M.light((0, 230, 420), VIOLET, 550)              # over the elevator's ground-floor doors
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
# the roof
Mroof = MAP.room("M-roof", (-MX, ROOF, -Z), (MX, TOP, Z), floor=TEX["m_floor"], wall=TEX["facade"],
                 ceiling=None, ambient=(60, 72, 84), open_sides="ns")
Mroof.light((0, ROOF + 400, -1000), AURORA, 2400)
Mroof.light((0, ROOF + 400, 1000), (130, 190, 255), 2400)
for c in (cW, cE):
    MAP.connect(c, Mroof, (-C1, ROOF, -Z), (C1, TOP, Z))
# Grid's enclosed elevator in the middle of the void, from the ground floor up to a
# hut on the roof; its doors face north at both stops. The zig-zag ramps cross the
# void clear of its shaft (z +-175). (A player who leans on a lift door blocks it:
# with both doorways on one side, whoever waits at the cab's back wall is clear of
# the doors at both ends. The ride takes ~10 s.)
MAP.elevator([M, Mroof], 0, 0, sides=["+", "+"], axis="z", tex=TEX["steel"])

# ---- rooms on the ground floors ------------------------------------------------------
# The atria stay open from the ground floor to the roof; the rooms are built on to
# them. Behind each end building's outer wall: a corridor along it, and two back
# rooms behind that, side by side, with a glass partition between them. Off the
# Middle's north and south walls: a room each, with two ways in. Area 52's
# automatic doors on some doorways.
ROOM_H, CORR_H = 360, 300


def annex(side, name, atrium, tex, light, dark, accent):
    """The corridor and back rooms behind an end building (u = |x| > UX).
    dark = (the back room to leave dark, "s" or "n", its one lamp's colour);
    accent = the colour of the corridor's middle lamp."""
    kw = dict(floor=tex["floor"], wall=tex["wall"], ceiling=tex["ceiling"], ambient=(72, 70, 68),
              wall_lower=(tex["band"], 90))
    cx0, cx1 = xs(side, UX + T, UX + T + 240)
    corr = MAP.room(f"{name}-corridor", (cx0, 0, -1800), (cx1, CORR_H, 1800), **kw)
    rx0, rx1 = xs(side, UX + 2 * T + 240, UX + 2 * T + 840)
    dark_kw = dict(kw, ambient=DARK)
    south = MAP.room(f"{name}-back-s", (rx0, 0, -1800), (rx1, ROOM_H, -20), **(dark_kw if dark[0] == "s" else kw))
    north = MAP.room(f"{name}-back-n", (rx0, 0, 20), (rx1, ROOM_H, 1800), **(dark_kw if dark[0] == "n" else kw))
    cu = side * (UX + T + 120)                  # the corridor's middle (x)
    for z in (-1200, 0, 1200):
        corr.light((cu, 240, z), accent if z == 0 else light, 700)
    ru = side * (UX + 2 * T + 540)              # the back rooms' middle (x)
    for r, zs, key in ((south, (-1300, -500), "s"), (north, (500, 1300), "n")):
        if key == dark[0]:
            # one coloured lamp at the far end; the rest is dark
            r.light((ru, 300, zs[0] if key == "s" else zs[1]), dark[1], 750)
        else:
            for z in zs:
                r.light((ru, 300, z), light, 800)
    # the atrium <-> the corridor: two Area 52 doors; the corridor <-> the rooms:
    # one open doorway, one Area 52 door
    MAP.door(atrium, corr, -1000, width=200, height=260, a52=True)
    MAP.door(atrium, corr, 1000, width=200, height=260, a52=True)
    MAP.door(corr, south, -1500, width=200, height=260)
    MAP.door(corr, north, 1500, width=200, height=260, a52=True)
    # between the back rooms: a glass partition, and an open doorway at the far end
    MAP.glass_window(south, north, side * (UX + 2 * T + 470), width=360, height=200, bottom=60)
    MAP.door(south, north, side * (UX + 2 * T + 760), width=140, height=260)
    # cover: crates in the south room, a low wall in the north one
    for (u, z) in ((UX + 300, -900), (UX + 500, -1150)):
        x0, x1 = xs(side, u, u + 110)
        south.block((x0, 0, z), (x1, 110, z + 110), tex=TEX["steel"])
    x0, x1 = xs(side, UX + 2 * T + 380, UX + 2 * T + 560)
    north.block((x0, 0, 800), (x1, 100, 860), tex=tex["band"])
    return corr, south, north


Wcorr, Wback_s, Wback_n = annex(-1, "W", W, dict(floor=TEX["w_floor"], wall=TEX["w_wall"], band=TEX["w_band"],
                                                ceiling=TEX["w_ceiling"]), WARM, ("s", RED), AMBER)
Ecorr, Eback_s, Eback_n = annex(1, "E", E, dict(floor=TEX["e_floor"], wall=TEX["e_wall"], band=TEX["e_band"],
                                               ceiling=TEX["e_ceiling"]), LAB, ("n", CYAN), TEAL)
# the Middle's rooms: in by an Area 52 door under the west galleries, or an open
# doorway under the east ones (the zig-zag ramps run between the two)
Mrooms = []
for sgn, name in ((1, "n"), (-1, "s")):
    z0, z1 = sorted((sgn * (Z + T), sgn * (Z + T + 800)))
    dark = name == "s"                          # the south room is dark, one green lamp
    r = MAP.room(f"M-room-{name}", (-MX, 0, z0), (MX, ROOM_H, z1), floor=TEX["m_floor"], wall=TEX["m_wall"],
                 ceiling=TEX["m_ceiling"], wall_lower=(TEX["m_band"], 90), ambient=DARK if dark else (70, 74, 84))
    if dark:
        r.light((450, 300, (z0 + z1) / 2), GREEN, 750)
    else:
        for x in (-450, 450):
            r.light((x, 300, (z0 + z1) / 2), COLD, 800)
    MAP.door(M, r, -625, width=200, height=260, a52=True)
    MAP.door(M, r, 625, width=200, height=250)
    zc = (z0 + z1) / 2
    r.block((-120, 0, zc - 120), (120, ROOM_H, zc + 120), tex=TEX["m_band"])      # a pillar
    r.block((300, 0, zc - 50), (500, 110, zc + 50), tex=TEX["steel"])             # a crate stack
    Mrooms.append(r)


# ---- the bridges -----------------------------------------------------------------------
# Thin (1.6 m), no railings. Over each chasm, some come in STACKS: a wide bridge
# (3.6 m) with a thin one above it, beside it in plan and overlapping it a little,
# so whoever steps off the upper one's edge lands on the lower one. (Walking off an
# edge carries you 0-2 m out: the run test.) A drop link lets the bots do it too.
# A doorway in each facade at each end, at the bridge's height.
BW, WIDE = 80, 180                              # a bridge's half width: thin, a stack's lower one
STACK = WIDE + BW - 40                          # the upper one's centre, from the lower one's
DOOR_W, DOOR_H = 200, 260


def bridge(c, x0, x1, y, z, hw=BW, glass=None, tex=None):
    """A deck from x0 to x1 at height y, centred on z: stone with a steel keel
    under it (drawn only). glass = (gx0, gx1): that stretch is a breakable glass
    pane instead (or "all")."""
    tex = tex or TEX["stone"]
    if glass == "all":
        glass = (x0, x1)
    if glass:
        gx0, gx1 = glass
        for a, b in ((x0, gx0), (gx1, x1)):
            if b > a:
                c.block((a, y - SLAB, z - hw), (b, y, z + hw), tex=tex, top=TEX["deck"])
        # the pane(s), at most ~8 m each, on two steel rails (drawn only)
        n = max(1, round((gx1 - gx0) / 800))
        for k in range(n):
            a, b = gx0 + (gx1 - gx0) * k / n, gx0 + (gx1 - gx0) * (k + 1) / n
            MAP.glass_pane((a, y, z - hw), (b, y, z + hw))
        for zz in (z - hw, z + hw - 20):
            c.block((gx0, y - 30, zz), (gx1, y - 2, zz + 20), tex=TEX["steel"], collide=False)
    else:
        c.block((x0, y - SLAB, z - hw), (x1, y, z + hw), tex=tex, top=TEX["deck"])
    for k in ((0,) if hw <= BW else (-hw / 2, hw / 2)):   # the keel(s)
        c.block((x0, y - SLAB - 50, z + k - 15), (x1, y - SLAB, z + k + 15), tex=TEX["steel"], collide=False)


def ends(c, near, far, y, z, width=DOOR_W, **door):
    """The doorways at both ends of a bridge over chasm c (near and far: the
    buildings' rooms), at height y and z."""
    for r in (near, far):
        if r is not None:
            MAP.door(r, c, z, width=width, height=DOOR_H, bottom=y, **door)


def stack(c, near, far, x0, x1, low, high, z, side, drop_x, low_glass=None, high_glass=None):
    """A stack: the wide bridge at height `low` centred on z, the thin one at
    `high` beside it on `side` (+1: north, -1: south), and a drop link at drop_x."""
    zh = z + side * STACK
    bridge(c, x0, x1, low, z, hw=WIDE, glass=low_glass)
    ends(c, near, far, low, z, width=2 * WIDE - 40)
    bridge(c, x0, x1, high, zh, glass=high_glass)
    ends(c, near, far, high, zh)
    edge = zh - side * BW
    MAP.drop((drop_x, high, edge + side * 15), (drop_x, low, edge - side * 80))
    return zh


# Chasm W (x -2400..-840): heights 0, 600, 1100, 1700.
#   north  the covered bridge (0, z 1000) with a roof of walkable glass; over its
#          north half the wide 600 bridge with a glass stretch, beside which the
#          all-glass 1700 bridge: a stair of drops down onto the glass roof (off
#          it only by shooting it out: you fall onto the deck)
#   south  a stack: the wide 600 bridge, the thin 1700 beside it to the south
#   z -875 1100, building to building THROUGH the chasm's tower
cwx0, cwx1 = -C1, -C0
# the covered bridge (G5's), 0 at z 1000: wider, posts, blast doors, and a roof of
# Grid's glass floor at 300 that people stand on (dropping from W 600). The only
# way down from it is to shoot it out and fall onto the deck. The bots keep off it.
COV_HW, COV_ROOF = 120, 300
bridge(cW, cwx0, cwx1, 0, 1000, hw=COV_HW)
for zz in (1000 - COV_HW, 1000 + COV_HW - 20):
    for x in (-2100, -1620, -1140):
        cW.block((x - 15, 0, zz), (x + 15, COV_ROOF, zz + 20), tex=TEX["steel"])
    # the roof's frame along each edge, under the glass (drawn only)
    cW.block((cwx0, COV_ROOF - 30, zz), (cwx1, COV_ROOF - 2, zz + 20), tex=TEX["steel"], collide=False)
for k in range(2):                              # two panes of ~7.8 m
    a = cwx0 + (cwx1 - cwx0) * k / 2
    b = cwx0 + (cwx1 - cwx0) * (k + 1) / 2
    # exactly as wide as the deck: lift C runs up right beside it
    MAP.glass_pane((a, COV_ROOF, 1000 - COV_HW), (b, COV_ROOF, 1000 + COV_HW), walkable=False)
ends(cW, W, M, 0, 1000, width=240, slider=True)
W600N = 1000 + COV_HW + WIDE - 40               # the wide 600 bridge overlaps the covered one's north edge
stack(cW, W, M, cwx0, cwx1, HW[0], HW[2], W600N, +1, -1200, low_glass=(-1800, -1440), high_glass="all")
stack(cW, W, M, cwx0, cwx1, HW[0], HW[2], -1400, -1, -1600)
# the chasm's tower: solid from the canyon floor up to 1100, then hollow (2.2 x 2.7 m
# inside) up to its top at 2600. W 1100 runs from building to building straight
# through its bottom level. Inside: a ladder up the north wall to a floor at 1850,
# a second one up the south wall through a hatch onto the top (a perch, also
# reached by teleport). Windows at both levels.
TWR_W = (-2050, -1050, -1750, -700)
W1100 = (TWR_W[1] + TWR_W[3]) / 2               # z -875
TW_MID = 1850
bridge(cW, cwx0, TWR_W[0], HW[1], W1100)
bridge(cW, TWR_W[2], cwx1, HW[1], W1100)
ends(cW, W, M, HW[1], W1100)
cW.block((TWR_W[0], BOTTOM, TWR_W[1]), (TWR_W[2], HW[1], TWR_W[3]), tex=TEX["facade"], top=TEX["deck"])
passage = (W1100 - 120, HW[1], W1100 + 120, HW[1] + DOOR_H)
win_lo, win_hi = (HW[1] + 90, HW[1] + 210), (TW_MID + 90, TW_MID + 210)
hollow_tower(cW, TWR_W, HW[1], 2600, [TW_MID, 2600], {
    "-x": [passage, (-940, win_hi[0], -810, win_hi[1])],
    "+x": [passage, (-940, win_hi[0], -810, win_hi[1])],
    "-z": [(-1960, win_lo[0], -1840, win_lo[1])],
    "+z": [(-1960, win_hi[0], -1840, win_hi[1])],
    f"floor {TW_MID}": [(-1970, -840, -1830, -740)],          # over the first ladder (100 deep)
    "floor 2600": [(-1910, -1010, -1790, -910)],              # over the second (the wall is its east side)
}, (VIOLET, 450))
cW.ladder((-1940, HW[1], -744), (-1860, TW_MID, -744), top=(-1900, TW_MID, -950), face="-z", bots="down")
cW.ladder((-1880, TW_MID, -1006), (-1800, 2600, -1006), top=(-1850, 2600, -800), face="+z", bots="down")
# A climber faces the wall: where an open top has no wall above the ladder he walks
# straight over its edge into the chasm. A parapet over each top hatch stops him
# there (as the end buildings' roof ladders, whose wall goes on up). The ladders are
# 80 wide in hatches 140 wide: a bot climbing at a ladder's edge hit the slab.
PARAPET = 120
cW.block((-1930, 2600, TWR_W[1]), (-1770, 2600 + PARAPET, TWR_W[1] + T), tex=TEX["facade"], top=TEX["deck"])
depths["W"].block((TWR_W[0], DEEP, TWR_W[1]), (TWR_W[2], BOTTOM, TWR_W[3]), tex=TEX["rock"])

# Chasm E (x 840..2400): heights 300, 900, 1400, 2000 (roof to roof).
#   north  a stack: the wide all-glass 300 bridge, the thin 900 beside it with a
#          RUSTY door at its East end
#   south  a stack: the wide 900 bridge, broken by a 5 m gap with a JUMP PAD on
#          each side; the thin roof-to-roof bridge (2000) beside it. And 300.
#   z 600  1400, across the chasm's tower (its top is part of the bridge)
cex0, cex1 = C0, C1
E900N = stack(cE, M, None, cex0, cex1, HE[0], HE[1], 1250, +1, 1600, low_glass="all")
MAP.door(E, cE, 1250, width=2 * WIDE - 40, height=DOOR_H, bottom=HE[0])
MAP.door(E, cE, E900N, width=DOOR_W, height=DOOR_H, bottom=HE[1], slider=True, rusty=True)
JG0, JG1 = 1350, 1850                         # the jump gap
E900S = -900
bridge(cE, cex0, JG0, HE[1], E900S, hw=WIDE)
bridge(cE, JG1, cex1, HE[1], E900S, hw=WIDE)
ends(cE, M, E, HE[1], E900S, width=2 * WIDE - 40)
cE.jump_pad((JG0 - 100, HE[1], E900S), (JG1 + 50, HE[1], E900S), apex=180)   # lands ~2 m past its target
cE.jump_pad((JG1 + 100, HE[1], E900S), (JG0 - 50, HE[1], E900S), apex=180)
E2000 = E900S - STACK                           # roof to roof (the roofs open onto the chasm)
bridge(cE, cex0, cex1, ROOF, E2000)
MAP.drop((1100, ROOF, E2000 + BW - 15), (1100, HE[1], E2000 + BW + 80))
bridge(cE, cex0, cex1, HE[0], -1650)
ends(cE, M, E, HE[0], -1650)
# chasm E's tower: solid up to 1400, then hollow up to a lookout at 1800. E 1400
# passes through it; a ladder on its north wall climbs through a hatch onto the
# lookout. A window on its south side.
TWR_E = (1450, 450, 1800, 750)
TE_TOP = 1800
cE.block((TWR_E[0], BOTTOM, TWR_E[1]), (TWR_E[2], HE[2], TWR_E[3]), tex=TEX["facade"], top=TEX["deck"])
depths["E"].block((TWR_E[0], DEEP, TWR_E[1]), (TWR_E[2], BOTTOM, TWR_E[3]), tex=TEX["rock"])
passage = (600 - 120, HE[2], 600 + 120, HE[2] + DOOR_H)
hollow_tower(cE, TWR_E, HE[2], TE_TOP, [TE_TOP], {
    "-x": [passage], "+x": [passage],
    "-z": [(1560, HE[2] + 90, 1690, HE[2] + 210)],
    f"floor {TE_TOP}": [(1555, 610, 1695, 710)],
}, (AMBER, 400))
cE.ladder((1585, HE[2], 706), (1665, TE_TOP, 706), top=(1625, TE_TOP, 520), face="-z", bots="down")
cE.block((1535, TE_TOP, TWR_E[3] - T), (1715, TE_TOP + PARAPET, TWR_E[3]), tex=TEX["facade"], top=TEX["deck"])
bridge(cE, cex0, TWR_E[0], HE[2], 600)
bridge(cE, TWR_E[2], cex1, HE[2], 600)
ends(cE, M, E, HE[2], 600)

# ---- outside lifts ------------------------------------------------------------------
# Small platforms (Base's lift, 2 x 2 m) running up a facade beside a bridge's end,
# from the bridge's height to a doorway into a gallery higher up (or onto the
# Middle's roof). Step on from the bridge, step off into the doorway. While the
# platform is down, that doorway opens onto a drop: mind the step.
LIFT_SIZE = 200


def outside_lift(c, room, x, z, low, high, low_wait, high_wait, doorway=True):
    """A platform centred (x, z) in chasm c, against the facade of `room`, from
    `low` up to `high`, with a doorway into `room` at `high` (unless it ends on a
    roof). low_wait/high_wait: where the bots wait at each stop, as (dx, dz)."""
    MAP.shuttle((x, low, z), (x, high, z), size=(LIFT_SIZE, LIFT_SIZE), waits=[low_wait, high_wait])
    if doorway:
        MAP.door(room, c, z, width=LIFT_SIZE - 40, height=DOOR_H, bottom=high)


# A: beside W 1100's West end, up to the West's 1700 gallery
outside_lift(cW, W, -C1 + LIFT_SIZE / 2, W1100 - BW - LIFT_SIZE / 2, HW[1], HW[2], (50, 180), (-250, 0))
# B: beside E 300 (south)'s East end, up to the East's 900 gallery
outside_lift(cE, E, C1 - LIFT_SIZE / 2, -1650 + BW + LIFT_SIZE / 2, HE[0], HE[1], (-50, -180), (250, 0))
# C: beside W 600 (south, wide)'s Middle end, up to the Middle's 1100 west gallery. (Not
# beside the covered bridge: whoever stepped out while the platform was down landed
# on its glass roof, and a bot can't get off that.)
outside_lift(cW, M, -C0 - LIFT_SIZE / 2, -1400 + WIDE + LIFT_SIZE / 2, HW[0], HW[1], (-50, -230), (250, 0))
# D: beside E 1400's Middle end, up onto the Middle's roof
outside_lift(cE, Mroof, C0 + LIFT_SIZE / 2, 600 - BW - LIFT_SIZE / 2, HE[2], ROOF, (50, 180), (-250, 0),
             doorway=False)

# ---- glass walls -----------------------------------------------------------------------
# Each facade: a row of breakable windows (450 wide, Grid's window glass, with
# pillars between them) along each gallery and the ground floor, wherever no
# bridge's doorway is near. Shoot one out to drop or jump onto a bridge.
def glass_wall(r, c, y, z0, z1, height, pane=450, gap=50):
    """Floor-to-head glass from z0 to z1 in the wall between rooms r and c, at
    floor height y: panes `pane` wide with `gap` of wall between them. A broken
    pane is a way out (a 240-high hole is passable; with a sill or at 200 high
    the player stayed inside)."""
    z = z0
    while z + pane <= z1:
        MAP.glass_window(r, c, z + pane / 2, width=pane, height=height, bottom=y)
        z += pane + gap


def free_spans(r, c, y, keep=350):
    """The stretches of the wall between r and c at height y that are clear of
    doorways (and `keep` units from them)."""
    busy = []
    for op in MAP.openings:
        if {op.a, op.b} == {r, c} and op.axis == 0:
            y0, z0, y1, z1 = op.rect               # (an opening in an x wall: (y, z) corners)
            if y0 < y + 300 and y1 > y:
                busy.append((z0 - keep, z1 + keep))
    spans, z = [], -Z + 150
    for b0, b1 in sorted(busy) + [(Z - 150, Z)]:
        if b0 > z:
            spans.append((z, b0))
        z = max(z, b1)
    return spans


# the laser window: the Middle's top west gallery, beside the all-glass bridge's
# doorway (shots and looks pass, people don't)
MAP.laser_gate(M, cW, 500, width=500, height=220, beams=5, bottom=HW[2])
for r, c, heights in ((W, cW, [0] + HW), (M, cW, [0] + HW), (M, cE, [0] + HE), (E, cE, [0] + HE)):
    for y, above in zip(heights, heights[1:] + [CEIL + SLAB]):
        height = min(240, above - SLAB - y - 10)
        for z0, z1 in free_spans(r, c, y):
            if z1 - z0 >= 450:
                glass_wall(r, c, y, z0, z1, height)
# ---- the roofs: a tower, jump pads, teleporters, ducts and vents --------------------------
# No parapets: the roofs' chasm edges are open (a fall), only the map's outer edges
# have invisible barriers. Low cover from ducts, AC units and vent housings,
# never along an edge.
# The Middle's roof tower: 3 x 3 m, 6 m up, hollow: a doorway on its north side at
# roof level, a ladder up its west wall through a hatch onto its top, windows at
# two heights.
TWR_M = (-150, -1650, 150, -1350)
hollow_tower(Mroof, TWR_M, ROOF, 2600, [2600], {
    "+z": [(-80, ROOF, 80, ROOF + 220)],
    "+x": [(-1560, ROOF + 100, -1440, ROOF + 220), (-1560, ROOF + 350, -1440, ROOF + 470)],
    "-z": [(-60, ROOF + 230, 60, ROOF + 350)],
    "floor 2600": [(-110, -1570, -10, -1430)],
}, (RED, 400))
Mroof.ladder((-106, ROOF, -1540), (-106, 2600, -1460), top=(60, 2600, -1500), face="+x", bots="down")
Mroof.block((TWR_M[0], 2600, -1590), (TWR_M[0] + T, 2600 + PARAPET, -1410), tex=TEX["facade"], top=TEX["deck"])
# Jump pads across each chasm, roof to roof, both ways. The sideways push tops out
# at ~11.7 units per 60th (measured: asking for 12.8 or 14 flew the same ~1890), so a
# long jump needs a long flight: pads near the edges (~19.5 m to fly) and a 11.5 m
# apex give ~3 s in the air at ~10.7 a 60th (a fall over 4 s kills, so not higher).
JA = 1150                                       # apex over the roofs (the sky is at TOP)
Wroof.jump_pad((-2550, ROOF, 1700), (-600, ROOF, 1700), apex=JA)
Mroof.jump_pad((-650, ROOF, -1100), (-2600, ROOF, -1100), apex=JA)
Mroof.jump_pad((650, ROOF, 1100), (2600, ROOF, 1100), apex=JA)
Eroof.jump_pad((2550, ROOF, -1700), (600, ROOF, -1700), apex=JA)
# Teleporters: the West roof <-> the top of chasm W's tower (a perch over the
# W 1100 bridge), the East roof -> the Middle's roof tower.
TW_TOP = ((TWR_W[0] + TWR_W[2]) / 2, 2600, (TWR_W[1] + TWR_W[3]) / 2)
Wroof.teleporter((-3100, ROOF, 0), (TW_TOP[0] + 40, 2600, TW_TOP[2] + 80), facing=90)
cW.teleporter((TWR_W[0] + 70, 2600, TWR_W[1] + 70), (-3000, ROOF, 300), facing=90)
Eroof.teleporter((3100, ROOF, 0), (60, 2600, -1590), facing=0)   # the tower top's far side: room to stop
# ...and from the end buildings' ground floors up into the Middle's top galleries
W.teleporter((-3200, 0, 1700), (-625, HW[2], 1700), facing=180)
E.teleporter((3200, 0, -1700), (625, HE[2], -1700), facing=0)
# ducts (long, waist high: cover), AC units, vent housings
for x0, x1 in ((-450, -330), (330, 450)):
    for z0, z1 in ((-900, -250), (250, 900)):
        Mroof.block((x0, ROOF, z0), (x1, ROOF + 100, z1), tex=TEX["steel"])
for r, side in ((Wroof, -1), (Eroof, 1)):
    for (u, z) in ((2950, -1100), (3050, 900), (2800, -250)):
        x0, x1 = xs(side, u - 90, u + 90)
        r.block((x0, ROOF, z - 70), (x1, ROOF + 120, z + 70), tex=TEX["steel"])       # AC units
    x0, x1 = xs(side, 3150, 3250)
    r.block((x0, ROOF, 1200), (x1, ROOF + 90, 1900), tex=TEX["steel"])                 # a duct
for (x, z) in ((-300, 1500), (180, -500), (-650, 300)):
    Mroof.block((x - 60, ROOF, z - 60), (x + 60, ROOF + 70, z + 60), tex=TEX["steel"])    # vent housings
def clear_runs(r, lo, hi, least=200):
    """The stretches along z of the box lo..hi that run into none of room r's
    solids (by their boxes), at least `least` long, as (z0, z1)."""
    cuts = []
    for kind, a in r.solids:
        if "lo" not in a or kind == "ladder":
            continue
        slo = [min(a["lo"][i], a["hi"][i]) for i in range(3)]
        shi = [max(a["lo"][i], a["hi"][i]) for i in range(3)]
        if all(slo[i] < hi[i] and shi[i] > lo[i] for i in range(3)):
            cuts.append((slo[2], shi[2]))
    runs, z = [], lo[2]
    for c0, c1 in sorted(cuts):
        if c0 > z:
            runs.append((z, c0))
        z = max(z, c1)
    if z < hi[2]:
        runs.append((z, hi[2]))
    return [(z0, z1) for z0, z1 in runs if z1 - z0 >= least]


# pipes along the atria's outer walls (drawn only, overhead)
for r, wall_x, side in ((W, -UX, 1), (E, UX, -1), (M, None, 0)):
    for y in (420, 1020, 1620):
        for k, d in enumerate((0, 50)):
            if wall_x is None:
                for z in (-Z, Z - 40):
                    r.block((-VX, y + d, z), (VX, y + d + 30, z + 40), tex=TEX["steel"], collide=False)
            else:
                # along the outer wall, in the stretches clear of the landings and
                # the ramp against that wall (a pipe running through a slab
                # flickers with its floor)
                x0, x1 = sorted((wall_x, wall_x + side * 40))
                for z0, z1 in clear_runs(r, (x0, y + d, -Z), (x1, y + d + 30, Z)):
                    r.block((x0, y + d, z0), (x1, y + d + 30, z1), tex=TEX["steel"], collide=False)

# ---- spawns and weapons ------------------------------------------------------------------
# Spawns: never on a bridge; ground floors and galleries, two per building level side.
MAP.spawn((-4000, 0, -1200), 0)               # the West's south back room
MAP.spawn((-2600, HW[1], -1300), 90)
MAP.spawn((-2600, HW[0], 1500), 180)
MAP.spawn((-2600, HW[2], -1500), 0)
MAP.spawn((-620, HW[0], -1000), 0)
MAP.spawn((620, HE[0], 1000), 180)
MAP.spawn((-620, HW[1], 0), 0)
MAP.spawn((620, HE[1], 0), 180)
MAP.spawn((4000, 0, 1200), 180)                # the East's north back room
MAP.spawn((2600, HE[1], 1300), 270)
MAP.spawn((2600, HE[0], 1500), 180)
MAP.spawn((2600, HE[2], -1500), 0)
# Weapons: the game deals the 16 spots over the weapon set's 6 slots in turn (spot k
# gets slot k mod 6, N64 mpGetMpWeaponByLocation), and the last slots hold the strong
# weapons. So spots 4, 5, 10 and 11 (slots 5 and 6) go out on the bridges and the
# towers, to pull the fights out there; the rest sit in the buildings and on the roofs.
for pos in (
    (-4100, 0, 1200),               # 0  slot 1: the West's north back room
    (0, 0, 1300),                   # 1  slot 2: the Middle ground floor
    (4100, 0, -1200),               # 2  slot 3: the East's south back room
    (-2600, HW[1], 0),              # 3  slot 4: the West 1100 gallery
    (-1100, HW[0], W600N),          # 4  slot 5: on W 600 (north, wide)
    (-2010, 2600, -780),            # 5  slot 6: the top of chasm W's tower (ladders, teleport)
    (2600, HE[1], 0),               # 6  slot 1: the East 900 gallery
    (-620, HW[2], 0),               # 7  slot 2: the Middle's 1700 west gallery
    (-2900, ROOF, -500),            # 8  slot 3: the West roof
    (2900, ROOF, 500),              # 9  slot 4: the East roof
    (1520, TE_TOP, 520),            # 10 slot 5: the lookout on chasm E's tower
    (-60, 2600, -1610),             # 11 slot 6: the roof tower's top (ladder)
    (620, HE[1], 0),                # 12 slot 1: the Middle's 900 east gallery
    (1600, HE[0], -1650),           # 13 slot 2: on E 300 (south)
    (1600, ROOF, E2000),            # 14 slot 3: on E 2000 (roof to roof)
    (-1820, HW[1], -980),           # 15 slot 4: on W 1100, in the tower's south-east corner
                                    #    (out of sight of the West's windows: bots that saw it
                                    #    walked into the glass; away from the ladder's foot: a
                                    #    bot fetching it walked into the ladder and up)
):
    MAP.weapon(pos)
