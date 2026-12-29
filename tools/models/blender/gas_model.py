# The gas weapon's gun, made from scratch in Blender (headless). make_gas.py runs this.
#
#   blender --background --factory-startup --python gas_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a Carrington Institute gun: painted metal on a dark steel frame, with deep blue accents. Its front is a
# launcher that shoots mines: an open slot, in which the next mine stands with its vent to the left, so that it looks
# up when the gun is held flat to launch. Under the slot (the gun's right) a drum holds the others. The gas is in a
# clear canister that lies across the gun, on top of a grip: the front hand holds that, and in the reload it takes
# both off. In front of the canister sits a valve; hoses go from there to the launcher and fill the mine. The Igniter's
# slim barrel runs above all that.
#
# How it is made: with gun_kit.py's steps. The SuperDragon's skeleton animates it:
#   joint 33           the gun's body
#   joint 40           the launcher's magazine: the grip with the canister. The left hand takes it off in its reload.
#   joint 41           the full one that the hand brings, SPARE_CAN further left. Outside a reload its joint is free,
#                      and moves the gas in the gun's own canister (make_gas.py, main.cpp GasPoseGun).
#   joint 39           the Igniter's magazine. The gun has only this one: when the hand brings a new one, the game
#                      code puts joint 39 where the new one's joint 42 is.
#   joint 42           so this one is free too, and moves the mine in the launcher.
# The right hand closes round the grip (z 24 to 32). The left one rests at z 65 to 72 in the game's animations: the game
# code (GasPoseGun) moves it back to the canister's grip, and a little forward while it changes the canister.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import gun_kit as gun
import shredder_model as sh
from dart_model import pipe, revolve
from gemini_model import modify
from gun_kit import grip_ring, lines, loft
from shredder_model import Gun, circle, rect, rings, screws

BARREL = 6.6                      # the Igniter's barrel, how high
MINE = (0.0, 1.2, 79.2)           # the middle of the mine in the launcher
MINE_WIDE = 2.9                   # its radius
BAR = 61.0                        # the canister's grip, and its axis: where along the gun (pd_gas.h kCanAxis)
CAN = 2.3                         # its axis lies across the gun, this high (pd_gas.h kCanAxis)
CAN_WIDE = 2.25                   # its glass, half as wide
CAN_LOW, CAN_HIGH = -5.0, 5.0     # the glass goes from here to here, right to left (pd_gas.h kCanLow, kCanHigh)
SPARE_CAN = 19.4

sh.LETTERS.update({
    'C': [[(4, 6), (1, 6), (0, 5), (0, 1), (1, 0), (4, 0), (4, 1), (1.4, 1), (1, 1.4), (1, 4.6), (1.4, 5), (4, 5)]],
    'I': [[(1.4, 0), (1.4, 6), (2.6, 6), (2.6, 0)]],
    '3': [[(0, 6), (4, 6), (4, 5), (0, 5)], [(1.2, 2.6), (1.2, 3.5), (4, 3.5), (4, 2.6)], [(0, 0), (0, 1), (4, 1), (4, 0)], [(3, 1.2), (3, 2.4), (4, 2.4), (4, 1.2)], [(3, 3.7), (3, 4.8), (4, 4.8), (4, 3.7)]],
    '9': [[(4, 6), (4, 0), (3, 0), (3, 6)], [(0, 3), (0, 6), (2.8, 6), (2.8, 5), (1, 5), (1, 3)], [(0, 2), (0, 2.9), (2.8, 2.9), (2.8, 2)], [(0.4, 0), (0.4, 0.9), (2.8, 0.9), (2.8, 0)]],
})


def box(x0, x1, y0, y1, z0, z1): return rings([[(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)] for z in (z0, z1)])


def recess(obj, face, outline, depth=0.42, slope=0.34):
    """Cuts a hollow with sloping walls into `obj`; `outline` is its edge on the surface."""
    cutter = rings([[face.point(u, v, h) for u, v in gun.grow(outline, h * slope / depth)] for h in (0.2, -depth)])
    modify(obj, 'BOOLEAN', object=cutter, operation='DIFFERENCE', solver='EXACT')
    bpy.data.objects.remove(cutter)
    obj.data.set_sharp_from_angle(angle=math.radians(20))
    return obj


def boss(face, outline, high=0.22, slope=0.2, low=-0.1):
    """A plate that stands out of a surface, with sloping sides."""
    return rings([[face.point(u, v, h) for u, v in o] for h, o in ((low, outline), (0.0, outline), (high, gun.grow(outline, -slope)))])


def fin(face, u, v0, v1, floor, top, wide=0.5):
    """A louvre in a recess, from its floor to its edge, leaning forward."""
    return rings([[face.point(*q) for q in ((u, v, floor), (u + wide, v, floor), (u + wide + 0.22, v, top), (u + wide - 0.1, v, top))] for v in (v0, v1)])


def canister(g, part, dx, caps):
    """The grip the hand holds, and across its top the gas: a clear tube between two steel caps, in a cage of four rods."""
    r = lambda h, l: h if g.high else l
    at = (dx, CAN, BAR)
    turned = lambda steps, sides: revolve(steps, sides, at, 'x', closed=False)
    grip = [(-3.2, BAR + 0.9, 2.5, 1.45), (-5.6, BAR + 0.7, 2.2, 1.45), (-8.8, BAR - 0.1, 2.15, 1.5), (-10.9, BAR - 0.7, 2.4, 1.6), (-11.6, BAR - 0.9, 2.0, 1.35)]
    g.add(caps, 'rubber', rings([[(x + dx, y_, z_) for x, y_, z_ in grip_ring(z, y, d, w, 0.15)] for y, z, d, w in grip][::-1]), 0.12)
    # The collar between them, and two clamps round the canister.
    g.add(caps, 'steel', rings([[(dx + a * w, y, BAR + 0.4 + b * d) for a, b in ((1, -0.7), (1, 0.7), (0.7, 1), (-0.7, 1), (-1, 0.7), (-1, -0.7), (-0.7, -1), (0.7, -1))] for y, w, d in ((-3.5, 1.7, 2.6), (-2.6, 1.9, 2.8), (-1.0, 2.0, 2.1), (0.6, 2.0, 1.9))]), 0.12)
    for x in (-1.6, 1.6):
        g.add(caps, 'gunmetal', turned([(x - 0.45, 2.2), (x - 0.45, 2.5), (x - 0.3, 2.62), (x + 0.3, 2.62), (x + 0.45, 2.5), (x + 0.45, 2.2)], r(64, 16)), 0)
    if not dx:
        for s in (1, -1): screws(g, caps, gun.on_side(s, 1.9), [(BAR - 0.9, -2.2), (BAR + 1.7, -2.2)], 0.22)
    # The caps: a wide ring, a neck, and a valve wheel in the middle of the left one.
    for s, end in ((1, CAN_HIGH), (-1, CAN_LOW)):
        steps = [(-0.1, 2.1), (0.0, 2.6), (0.55, 2.7), (0.75, 2.45), (0.95, 2.45), (1.15, 2.7), (1.45, 2.55), (1.75, 1.9), (1.75, 1.2), (1.45, 1.05), (1.45, 0.05)]
        if not g.high: steps = [(-0.1, 2.1), (0.0, 2.62), (1.45, 2.58), (1.75, 1.9), (1.45, 1.05), (1.45, 0.05)]
        steps = [(end + s * a, b) for a, b in steps]
        g.add(caps, 'white', turned(steps if s > 0 else steps[::-1], r(64, 16)), 0.05)
        g.detail(caps, 'blue', revolve, [(end + s * 0.76, 2.47), (end + s * 0.94, 2.47)], 64, at, 'x', False)
    g.add(part, 'tube', turned([(CAN_LOW - 0.1, CAN_WIDE - 0.4), (CAN_HIGH + 0.1, CAN_WIDE - 0.4)], r(64, 16)), 0)
    for k in range(4):
        a = math.radians(25 + 90 * k)
        rod = (dx, CAN + 2.42 * math.cos(a), BAR + 2.42 * math.sin(a))
        g.add(caps, 'steel', revolve([(CAN_LOW - 0.2, 0.22), (CAN_HIGH + 0.2, 0.22)], r(16, 5), rod, 'x', closed=False), 0)


def mine(g):
    """The next mine, on its edge: its foot to the right, its vent to the left (as pd_gas.h MineShape)."""
    r = lambda h, l: h if g.high else l
    k = MINE_WIDE / 12.0
    ring = lambda *steps: [(-1.1 + a * k, b * k) for a, b in steps]
    g.add('mine', 'white', revolve(ring((-1.0, 0.1), (-1.0, 11.0), (1.5, 12.0), (4.5, 12.0), (6.5, 9.0)), r(64, 18), MINE, 'x', closed=False), 0.03)
    g.add('mine', 'steel', revolve(ring((6.5, 9.0), (7.0, 8.6), (7.0, 6.4), (6.3, 6.0)), r(64, 18), MINE, 'x', closed=False), 0)
    g.add('mine', 'green', revolve(ring((6.4, 6.2), (8.0, 6.0), (9.5, 3.5), (9.8, 0.1)), r(64, 18), MINE, 'x', closed=False), 0)
    g.detail('mine', 'blue', revolve, ring((2.2, 12.15), (3.6, 12.15)), 64, MINE, 'x', False)


def magazine(g, part, dx=0.0):
    """The Igniter's: a slim white box, leaning forward as the SuperDragon's."""
    def cut(y, z, deep, wide):
        return [(dx + a, y, z + b) for a, b in ((wide, -deep + 0.6), (wide, deep - 0.6), (wide - 0.5, deep), (-wide + 0.5, deep), (-wide, deep - 0.6), (-wide, -deep + 0.6), (-wide + 0.5, -deep), (wide - 0.5, -deep))]
    g.add(part, 'white', rings([cut(-12.6, 47.0, 3.4, 1.35), cut(0.1, 44.7, 3.4, 1.35)]), 0.12)
    g.add(part, 'steel', rings([cut(-14.1, 47.2, 3.4, 1.35), cut(-13.6, 47.2, 3.75, 1.6), cut(-12.5, 47.0, 3.75, 1.6)]), 0.12)
    for s in (1, -1):
        f = gun.drawing((dx + s * 1.36, 0.1, 44.7), (0, 0, 1), (0, 1, -2.3 / 12.7), (s, 0, 0))
        # The rounds behind a window, and a line of blue.
        g.detail(part, 'gap', f.shapes, [rect(-2.0, 0.4, -11.4, -3.4)], 0.02)
        g.detail(part, 'brass', f.raised, [rect(-1.7, 0.1, -11.1 + k * 1.1, -10.35 + k * 1.1) for k in range(7)], 0.05)
        g.detail(part, 'blue', f.shapes, [rect(1.4, 2.0, -11.4, -3.4)], 0.02)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The steel frame that everything hangs on. Under the barrel it is the canister bay's roof.
    frame = [(13.0, 1.9, -1.6, 3.2, 0.7), (19.0, 2.4, -3.0, 3.4, 0.8), (36.0, 2.5, -3.4, 3.4, 0.8), (50.6, 2.5, -3.0, 3.4, 0.8), (52.0, 2.4, -1.6, 3.4, 0.8)]
    slots = [rect(24.0 + k * 1.6, 24.95 + k * 1.6, -1.9, 0.9) for k in range(5)]
    body = loft(*frame)
    for s in (1, -1):
        for slot in slots: recess(body, gun.flank(s, frame[1], frame[2]), slot, 0.40, 0.18)
    g.add('frame', 'steel', body, 0.08)
    for z in (22.0, 39.5): g.detail('frame', 'gap', gun.seam, frame, z)
    for s in (1, -1):
        f = gun.flank(s, frame[1], frame[2])
        lines(g, 'frame', f, [[(23.4, 1.9), (36.6, 1.9), (38.2, 0.3), (38.2, -1.6)]], 0.16)
        g.detail('frame', 'black', f.shapes, [gun.grow(slot, -0.17) for slot in slots], -0.38)
        screws(g, 'frame', f, [(20.6, 1.6), (20.6, -1.8), (34.2, -1.4)], 0.24)
        f = gun.flank(s, frame[2], frame[3])
        g.add('frame', 'white', boss(f, rect(41.4, 48.8, -1.9, 1.9), 0.10, 0.16), 0)
        g.detail('frame', 'blue', gun.on_side(s, 2.5 + 0.10).shapes, [rect(42.2, 48.0, -1.1, -0.6)], 0.02)
        screws(g, 'frame', gun.on_side(s, 2.5 + 0.10), [(42.4, 0.9), (47.8, 0.9)], 0.2)
    # The bridge from the housing to the launcher, round the barrel.
    g.add('frame', 'steel', loft((50.0, 1.35, 5.1, 8.2, 0.6), (73.0, 1.35, 5.1, 8.2, 0.6)), 0.12)
    for s in (1, -1):
        f = gun.on_side(s, 1.35)
        g.detail('frame', 'gap', f.shapes, [rect(52.0 + k * 3.4, 54.4 + k * 3.4, 6.2, 7.1) for k in range(6)], 0.02)
    # What holds the canister: a saddle over it, a stop behind it, and the valve in front, where the hoses begin.
    g.add('frame', 'gunmetal', loft((BAR - 3.4, 2.2, 5.05, 6.4, 0.4), (BAR + 3.6, 2.2, 5.05, 6.4, 0.4)), 0.12)
    g.add('frame', 'steel', loft((BAR - 5.0, 1.5, 1.6, 6.0, 0.5), (BAR - 4.3, 1.9, 1.0, 6.2, 0.5), (BAR - 3.0, 1.9, 1.0, 6.2, 0.5)), 0.12)
    g.add('frame', 'steel', loft((BAR + 3.0, 2.0, 0.4, 6.2, 0.5), (BAR + 4.8, 2.0, 0.4, 6.2, 0.5), (BAR + 5.6, 1.5, 1.0, 6.0, 0.5)), 0.12)
    for s in (1, -1):
        screws(g, 'frame', gun.on_side(s, 2.2), [(BAR - 1.6, 5.75), (BAR + 1.6, 5.75)], 0.2)
        g.detail('frame', 'blue', gun.on_side(s, 2.0).shapes, [rect(BAR + 3.3, BAR + 4.5, 4.7, 5.1)], 0.02)

    # The stock: a white shell, cut open in the middle, with a rubber end.
    stock = [(7.4, 1.9, -5.4, 9.2, 1.0), (9.0, 2.3, -5.2, 9.4, 1.1), (13.0, 2.3, -2.6, 8.0, 1.0), (19.5, 2.2, -1.8, 5.8, 0.9)]
    g.add('stock', 'white', loft(*stock), 0.18)
    g.detail('stock', 'gap', gun.seam, stock, 16.6, 0.13)
    g.add('stock', 'rubber', loft((5.9, 1.7, -5.4, 9.2, 1.0), (6.5, 2.2, -5.9, 9.7, 1.1), (7.8, 2.3, -5.8, 9.6, 1.1)), 0.14)
    g.detail('stock', 'gap', gun.seam, stock, 10.6, 0.14)
    for s in (1, -1):
        f = gun.flank(s, stock[1], stock[2])
        g.detail('stock', 'blue', f.shapes, [[(11.3, -2.6), (12.1, -2.2), (12.1, 7.0), (11.3, 7.4)]], 0.02)
        f = gun.flank(s, stock[2], stock[3])
        g.detail('stock', 'gap', f.shapes, [[(13.8, 0.5), (18.6, 0.5), (18.6, 3.4), (13.8, 4.6)]], 0.02)
        screws(g, 'stock', gun.flank(s, stock[1], stock[2]), [(9.6, 7.6), (9.6, -3.6)], 0.22)
        g.detail('stock', 'steel', f.raised, [rect(14.2 + k * 1.1, 14.75 + k * 1.1, 0.8, 3.1) for k in range(4)], 0.08)

    # The housing: painted plates screwed onto each other, a level top, a blue band along the side, vents behind.
    cover = [(18.0, 1.9, 2.6, 6.2, 0.9), (24.0, 2.8, 2.4, 10.4, 1.7), (28.0, 3.0, 2.4, 11.6, 1.9), (44.0, 3.0, 2.4, 11.6, 1.9), (49.0, 2.8, 2.6, 10.0, 1.7), (50.6, 2.4, 3.0, 9.2, 1.5)]
    # Its corners, which are what the player sees most of, have two hollows each with louvres in them; each side has a
    # hatch in a hollow, and the marking at the bottom of a shallow one.
    hollows = [[(u, 0.42), (u + 5.9, 0.42), (u + 6.6, 1.1), (u + 6.6, 2.28), (u, 2.28)] for u in (28.7, 36.7)]
    band = [(28.4, 3.4), (43.6, 3.4), (43.6, 4.9), (42.4, 6.1), (28.4, 6.1)]
    hatch = [(29.2, 6.9), (34.9, 6.9), (34.9, 8.5), (33.9, 9.5), (29.2, 9.5)]
    slits = [[(24.5 + k * 1.05, 4.0), (25.15 + k * 1.05, 4.0), (25.65 + k * 1.05, 7.4), (25.0 + k * 1.05, 7.4)] for k in range(2)]
    housing = loft(*cover)
    for s in (1, -1):
        for hollow in hollows: recess(housing, gun.corner(s, cover[2], cover[3]), hollow, 0.48, 0.30)
        recess(housing, gun.flank(s, cover[2], cover[3]), hatch, 0.32, 0.30)
        recess(housing, gun.flank(s, cover[2], cover[3]), band, 0.16, 0.16)
        for slit in slits: recess(housing, gun.flank(s, cover[1], cover[2]), slit, 0.36, 0.14)
    g.add('cover', 'white', housing, 0.09)
    for z in (27.2, 36.0, 44.6): g.detail('cover', 'gap', gun.seam, cover, z, 0.15)
    for s in (1, -1):
        f = gun.flank(s, cover[2], cover[3])
        g.detail('cover', 'blue', f.shapes, [gun.grow(band, -0.22)], -0.14)
        if high:
            letters = sh.lettering('CI-39', 0, 0, 1.35)
            wide = max(u for stroke in letters for u, _ in stroke)
            face = gun.on_side(s, 3.0 - 0.13)
            g.detail('cover', 'paint', face.shapes, [[((29.6 + u) if s < 0 else (29.6 + wide - u), 4.1 + v) for u, v in stroke] for stroke in letters], 0.02)
            g.detail('cover', 'paint', face.shapes, [[(36.2 + k * 0.8, 4.1), (36.6 + k * 0.8, 4.1), (37.2 + k * 0.8, 5.45), (36.8 + k * 0.8, 5.45)] for k in range(3)], 0.02)
        # The Institute's mark: a ring round an upright lens.
        g.detail('cover', 'blue', f.shapes, [[(41.4 + rad * math.cos(a), 8.0 + rad * math.sin(a)) for rad, a in ((1.05, a0), (1.05, a1), (0.8, a1), (0.8, a0))] for a0, a1 in ((math.tau * k / 24, math.tau * (k + 1) / 24) for k in range(24))], 0.02)
        g.detail('cover', 'blue', f.shapes, [[(41.4, 7.3), (41.75, 8.0), (41.4, 8.7), (41.05, 8.0)]], 0.02)
        screws(g, 'cover', f, [(28.5, 9.1), (37.0, 9.1), (43.5, 9.1), (43.5, 2.9), (28.5, 2.9)], 0.24)
        g.add('cover', 'white', boss(f, gun.grow(hatch, -0.62), -0.06, 0.2, -0.4), 0.05)
        screws(g, 'cover', gun.on_side(s, 3.0 - 0.06), [(30.35, 7.95), (30.35, 8.55), (33.7, 7.95)], 0.17)
        f = gun.flank(s, cover[1], cover[2])
        g.detail('cover', 'black', f.shapes, [gun.grow(slit, -0.13) for slit in slits], -0.34)
        f = gun.corner(s, cover[2], cover[3])
        for hollow in hollows:
            g.detail('cover', 'gunmetal', f.shapes, [gun.grow(hollow, -0.31)], -0.46)
            for k in range(6): g.add('cover', 'white', fin(f, hollow[0][0] + 0.55 + k * 0.92, 0.62, 2.08, -0.5, -0.06, 0.34), 0.04)
    # The top: a steel rail with teeth.
    g.add('cover', 'steel', loft((27.4, 0.7, 11.3, 11.7, 0.15), (28.2, 0.9, 11.3, 11.95, 0.2), (43.4, 0.9, 11.3, 11.95, 0.2), (44.2, 0.7, 11.3, 11.7, 0.15)), 0.05)
    for k in range(9):
        z = 28.9 + k * 1.62
        g.add('cover', 'steel', rings([[(x * w, y, z + b * d) for x, b in ((1, 0), (1, 1), (-1, 1), (-1, 0))] for y, w, d in ((11.8, 0.82, 0.95), (12.2, 0.82, 0.95), (12.42, 0.6, 0.95))]), 0.05)

    # The Igniter's barrel: slim, bare steel, a dark nozzle with a blue ring.
    axis = (0.0, BARREL, 0.0)
    g.add('barrel', 'steel', revolve([(62.0, 1.05), (80.4, 1.05)], r(48, 12), axis, closed=False), 0)
    g.add('barrel', 'gunmetal', revolve([(79.6, 1.1), (79.8, 1.55), (84.8, 1.55), (85.4, 1.3), (85.4, 0.7), (82.5, 0.55), (82.4, 0.03)], r(48, 14), axis, closed=False), 0.07)
    g.detail('barrel', 'blue', revolve, [(80.5, 1.57), (81.1, 1.57)], 48, axis, 'z', False)
    for k in range(3): g.detail('barrel', 'black', revolve, [(82.0 + k * 0.8, 1.57), (82.35 + k * 0.8, 1.57)], 48, axis, 'z', False)

    # The launcher. Behind the slot a block that takes the hoses; above and below the mine two jaws that hold its edge;
    # to the right a tray, and under it the drum with the other mines.
    y, z = MINE[1], MINE[2]
    block = [(71.0, 2.1, -1.9, 5.0, 0.5), (71.6, 2.4, -2.4, 8.6, 0.8), (74.6, 2.4, -2.4, 8.6, 0.8), (75.6, 2.0, -1.9, 8.2, 0.7)]
    g.add('launcher', 'white', loft(*block), 0.18)
    for s in (1, -1):
        f = gun.flank(s, block[1], block[2])
        screws(g, 'launcher', f, [(72.2, 7.4), (74.0, 7.4), (72.2, -1.5), (74.0, -1.5)], 0.22)
        g.detail('launcher', 'blue', f.shapes, [rect(71.9, 74.3, 5.3, 6.2)], 0.02)
    g.add('launcher', 'steel', revolve([(75.4, 0.7), (76.2, 0.7), (76.25, 0.3)], r(32, 10), (MINE[0], y, 0.0), closed=False), 0)
    for low, high_, side in ((y + MINE_WIDE + 0.1, y + MINE_WIDE + 0.9, 1), (y - MINE_WIDE - 0.9, y - MINE_WIDE - 0.1, -1)):
        def jaw(z, x, out): return [(-2.6, low if side > 0 else low - out, z), (x, low if side > 0 else low - out, z), (x, high_ + out if side > 0 else high_, z), (-2.6, high_ + out if side > 0 else high_, z)]
        g.add('launcher', 'white', rings([jaw(75.0, 1.6, 0.35), jaw(83.0, 1.6, 0.35), jaw(85.2, 0.6, 0.0)]), 0.12)
        f = gun.on_side(1, 1.6)
        middle = (low + high_) / 2 + 0.17 * side
        g.detail('launcher', 'blue', f.shapes, [rect(76.0, 82.4, middle - 0.18, middle + 0.18)], 0.02)
    g.add('launcher', 'steel', box(-2.4, -1.5, y - MINE_WIDE - 0.3, y + MINE_WIDE + 0.3, 75.0, 84.4), 0.10)
    drum = [(-6.3, 0.1), (-6.3, 2.2), (-5.9, 2.9), (-5.2, 3.1), (-2.3, 3.1)]
    g.add('launcher', 'gunmetal', revolve(drum, r(64, 18), (0.0, y, z), 'x', closed=False), 0.10)
    for a in (-4.9, -4.0, -3.1): g.detail('launcher', 'steel', revolve, [(a, 3.13), (a + 0.35, 3.13)], 64, (0.0, y, z), 'x', False)
    g.detail('launcher', 'blue', revolve, [(-6.32, 1.6), (-6.32, 1.3)], 48, (0.0, y, z), 'x', False)
    # The hoses: from the valve to the block the gas in a clear one, and a black one; another comes over the canister.
    for material, wide, points in (('green', 0.42, [(1.7, 3.4, 65.0), (3.3, 3.5, 65.6), (3.9, 3.1, 68.2), (3.4, 2.8, 70.6), (2.0, 2.7, 72.4)]),
                                   ('rubber', 0.48, [(1.7, 1.5, 65.0), (3.5, 1.2, 65.6), (4.3, 0.2, 68.2), (3.6, -0.6, 70.8), (2.0, -0.8, 72.6)]),
                                   ('rubber', 0.42, [(1.4, 6.9, 51.6), (2.7, 7.0, 53.5), (3.7, 6.3, 60.0), (3.6, 5.7, 67.5), (2.0, 5.0, 72.6)])):
        g.add('hoses', material, pipe(points, wide, r(20, 6), r(48, 12)), 0)
        for a, b in ((points[0], points[1]), (points[-1], points[-2])):
            way = [q - p for p, q in zip(a, b)]
            size = math.hypot(*way)
            g.add('hoses', 'steel', pipe([tuple(p + d / size * k for p, d in zip(a, way)) for k in (-0.3, 0.3, 0.9, 1.3)], wide + 0.22, r(20, 6), r(4, 1)), 0)

    # The magazine's well, and the grip with its guard.
    g.add('well', 'white', rings([[(a, y, z + b) for a, b in ((2.1, -d + 0.8), (2.1, d - 0.8), (1.5, d), (-1.5, d), (-2.1, d - 0.8), (-2.1, -d + 0.8), (-1.5, -d), (1.5, -d))] for y, z, d in ((-5.4, 45.7, 4.5), (-5.0, 45.6, 4.9), (-2.4, 45.2, 5.0))]), 0.14)
    grip = [(-2.4, 29.4, 3.0, 1.5), (-5.0, 29.0, 2.6, 1.5), (-9.0, 27.8, 2.4, 1.55), (-13.4, 26.3, 2.6, 1.6), (-14.6, 25.9, 2.8, 1.7), (-15.2, 25.7, 2.5, 1.5)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.22) for y, z, d, w in grip][::-1]), 0.12)
    g.add('grip', 'gunmetal', gun.bar([(37.4, -3.2, 1.0, 0.0), (37.2, -5.6, 1.0, 0.3), (35.8, -6.9, 0.4, 1.0), (32.6, -7.2, 0.0, 1.0), (30.6, -7.0, -0.2, 1.0)], 0.6, 0.3), 0.06)
    g.add('grip', 'steel', gun.bar([(33.6, -3.0, 1.0, 0.0), (33.9, -4.4, 1.0, 0.1), (34.5, -5.7, 0.9, 0.4)], 0.4, 0.35), 0.05)
    canister(g, 'can', 0.0, 'can_caps')
    canister(g, 'spare_can', SPARE_CAN, 'spare_can_caps')
    magazine(g, 'mag')
    mine(g)
    # The game's switches for the two magazines want something of their own: a crumb each, inside the stock.
    for part in ('crumb', 'spare_crumb'): g.add(part, 'gunmetal', box(-0.1, 0.1, 0.0, 0.2, 12.0, 12.2), 0)
    # The gas. The one in the hand is always full, and so is the one others see.
    for part, dx in (('gas', 0.0), ('spare_gas', SPARE_CAN)):
        g.add(part, 'green', revolve([(CAN_LOW, CAN_WIDE), (CAN_HIGH, CAN_WIDE)], r(64, 16), (dx, CAN, BAR), 'x', closed=False), 0)
        g.detail(part, 'pale', revolve, [(CAN_HIGH - 0.25, CAN_WIDE + 0.02), (CAN_HIGH, CAN_WIDE + 0.02)], 64, (dx, CAN, BAR), 'x', False)
    return g


SPARES = ('spare_gas', 'spare_can', 'spare_can_caps', 'spare_crumb')
GAS_JOINT, MINE_JOINT, MAG_JOINT = 38, 37, 39      # 38 and 37 are marks: make_gas.py puts these points on joints 41 and 42


def gas_bends(p):
    """The gas in the gun moves with its own joint, the rest of the canister with the magazine's."""
    away = math.hypot(p[1] - CAN, p[2] - BAR)
    return {GAS_JOINT: 1.0} if abs(away - CAN_WIDE) < 0.06 and CAN_LOW - 0.05 < p[0] < CAN_HIGH + 0.05 else {}


def body_bends(p):
    """The mine and the Igniter's magazine are drawn with the body, always, but move by themselves."""
    x, y, z = p
    if math.hypot(y - MINE[1], z - MINE[2]) < MINE_WIDE + 0.05 and -1.4 < x < 1.35: return {MINE_JOINT: 1.0}
    if (y < -12.0 and z > 40.0) or (-0.05 < y < 0.25 and 41.0 < z < 48.5 and abs(x) < 1.4): return {MAG_JOINT: 1.0}
    return {}


JOINTS = {'gas': 'g4_bone40', 'can': 'g4_bone40', 'can_caps': 'g4_bone40', 'spare_can': 'g2_bone41', 'spare_gas': 'g2_bone41', 'spare_can_caps': 'g2_bone41', 'crumb': 'g3_bone39', 'spare_crumb': 'g1_bone42'}
SHINE = {'frame': 40, 'cover': 28, 'stock': 28, 'well': 28, 'barrel': 40, 'launcher': 30, 'can': 24, 'can_caps': 34, 'spare_can': 24, 'spare_can_caps': 34, 'mag': 28, 'mine': 20}
DETAIL = {'frame': 0.95, 'stock': 0.7, 'cover': 1.35, 'barrel': 0.8, 'launcher': 1.0, 'well': 0.5, 'grip': 0.7, 'can': 0.4, 'can_caps': 0.9, 'hoses': 0.7,
          'spare_can': 0.4, 'spare_can_caps': 0.6, 'mag': 0.8, 'gas': 0.4, 'spare_gas': 0.6, 'mine': 1.0, 'crumb': 0.1, 'spare_crumb': 0.1}


def gas():
    """Glowing gas in a glass: soft clouds, from deep to pale green."""
    n = sh.Nodes('green')
    cloud = n('TexNoise', {'Vector': n('NewGeometry'), 'Scale': 0.45, 'Detail': 4.0, 'Roughness': 0.55})
    c = n.mix(n.ramp(cloud, 0.32, 0.55), (0.03, 0.16, 0.008), (0.16, 0.60, 0.035))
    c = n.mix(n.ramp(cloud, 0.55, 0.75), c, (0.50, 0.95, 0.20))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def materials():
    # The body: light metal, brushed, with bands of light over it. The frame: dark steel.
    white = gun.polished('white', (0.26, 0.28, 0.29), (0.52, 0.54, 0.54), (0.84, 0.86, 0.86), (1.0, 1.0, 1.0), glare=0.6, rough=0.28, soft=0.22)
    return {'white': white, 'steel': gun.clean('steel', (0.15, 0.16, 0.18), 0.24, (0.75, 0.78, 0.82)),
            'blue': gun.clean('blue', (0.010, 0.035, 0.20), 0.25, (0.10, 0.20, 0.55), metallic=0.0),
            'gunmetal': gun.clean('gunmetal', (0.02, 0.02, 0.023), 0.24, (0.2, 0.2, 0.22), metallic=0.0),
            'brass': gun.clean('brass', (0.55, 0.36, 0.10), 0.25, (0.95, 0.75, 0.35)),
            'tube': gun.clean('tube', (0.020, 0.040, 0.022), 0.10, (0.35, 0.50, 0.38), metallic=0.0),
            'green': gas(), 'pale': sh.flat('pale', (0.75, 1.0, 0.55)), 'paint': sh.flat('paint', (0.75, 0.78, 0.80)),
            'black': sh.flat('black', (0.008, 0.008, 0.010)), 'gap': sh.flat('gap', (0.004, 0.004, 0.005)), 'lip': sh.flat('lip', (0.12, 0.12, 0.125)), 'rubber': sh.rubber()}


gun.SHAPE_COLOURS.update({'white': (0.75, 0.76, 0.74), 'steel': (0.33, 0.35, 0.38), 'blue': (0.02, 0.06, 0.32), 'gunmetal': (0.03, 0.03, 0.035), 'tube': (0.05, 0.12, 0.05), 'green': (0.2, 0.75, 0.06), 'brass': (0.6, 0.4, 0.1)})

if __name__ == '__main__':
    # Third person: measured from the SuperDragon's two meshes.
    gun.make('gas', build, materials, 'tex_0D9D', JOINTS, SHINE, DETAIL, 0.0, 8.35, (350.6, -2.5, -31.7), 0.6, spare=SPARES, hidden=SPARES, fine=True,
             weights={'g4_bone40': (40, gas_bends), 'g0_bone33': (33, body_bends)})
