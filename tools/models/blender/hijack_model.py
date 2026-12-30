# The Hijack's gun, made from scratch in Blender (headless). make_hijack.py runs this.
#
#   blender --background --factory-startup --python hijack_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a Carrington Institute tool that takes things: a smooth shell of brushed steel over a dark
# frame, a rounded heel over the grip, and in front of it a claw of three prongs round a blue lens. The claw is open on top, under the
# player's eye, so that what it has caught can be seen in it; the game code draws that, the beams and the
# claw's light (src/main.cpp, "The Hijack"), so nothing may stand between the eye and the claw's middle.
#
# How it is made: with gun_kit.py's steps. The Cyclone's skeleton animates it:
#   joint 33          the gun's body
#   joint 37          the bar of six cells that the left hand brings in a reload. It comes in from the left and
#                     slides on right through the body: z 38 to 46, y 3.4 to 6.3 must stay free, all the way
#                     across. It is shown only then, so CELLS tells where it lies in the file: far to the left.
# The right hand closes round z 35 to 43 below y 0.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import grip_ring, loft, rib
from mathutils import Vector
from shredder_model import Gun, circle, rect, rings, screws

AXIS = 4.8                      # the height of the lens and the claw's middle (pd_hijack.h kHoldAt)
CLAW = (62, 180, 298)           # where the prongs stand (0 = up, 90 = left)
CELLS = (16.6, 52.6)            # the bar of cells, across
MIDDLE = 42.05                  # the channel's middle, along the gun


def egg(z, wide, low, high, n, power=2.7, lean=0.0):
    """A rounded cross-section, between an ellipse and a box."""
    out = []
    for i in range(n):
        a = math.tau * (i + 0.5) / n
        x, y = math.sin(a), math.cos(a)
        k = (abs(x) ** power + abs(y) ** power) ** (-1 / power)
        out.append((x * k * wide, (low + high) / 2 + y * k * (high - low) / 2, z + lean * (0.5 + y * k / 2)))
    return out


def blend(path, z):
    """A path [(z, a, b, ...), ...] at z, on a smooth curve through its points."""
    k = max(0, min(len(path) - 2, sum(p[0] <= z for p in path) - 1))
    p = [path[max(k - 1, 0)], path[k], path[k + 1], path[min(k + 2, len(path) - 1)]]
    t = (z - p[1][0]) / (p[2][0] - p[1][0])
    out = []
    for i in range(1, len(path[0])):
        before = (p[2][i] - p[0][i]) / (p[2][0] - p[0][0]) if p[0] is not p[1] else (p[2][i] - p[1][i]) / (p[2][0] - p[1][0])
        after = (p[3][i] - p[1][i]) / (p[3][0] - p[1][0]) if p[3] is not p[2] else (p[2][i] - p[1][i]) / (p[2][0] - p[1][0])
        w = p[2][0] - p[1][0]
        out.append(p[1][i] * (2 * t ** 3 - 3 * t * t + 1) + before * w * (t ** 3 - 2 * t * t + t) + p[2][i] * (3 * t * t - 2 * t ** 3) + after * w * (t ** 3 - t * t))
    return out


def hull(path, z0, z1, steps, n, out=0.0, closed=True):
    """The skin through `path` from z0 to z1, `out` further out."""
    cuts = []
    for i in range(steps + 1):
        z = z0 + (z1 - z0) * i / steps
        w, low, high = blend(path, z)
        cuts.append(egg(z, w + out, low - out, high + out, n))
    return rings(cuts, closed)


# The shell: half its width, its lowest and highest point, along the gun.
SHELL = [(34.0, 3.7, 6.6, 10.2), (36.4, 3.95, 6.5, 10.5), (44.0, 4.5, 6.4, 10.9), (51.0, 4.7, 4.4, 10.5), (57.0, 4.75, 1.4, 9.8), (62.0, 4.6, 0.0, 9.3)]


# The heel: the gun's rear over the grip, as deep as the whole body, that rounds off to an end plate.
HEEL = [(27.9, 2.0, 2.5, 6.7), (28.3, 2.5, 1.9, 7.3), (29.4, 3.05, 1.1, 8.3), (31.5, 3.6, 0.3, 9.4), (34.0, 4.1, -0.35, 10.4), (36.9, 4.42, -0.65, 11.0)]


def arc(points, angle, turn=0.0):
    """Points (z, r, side) round the claw's axis at `angle` -> places."""
    a = math.radians(angle)
    s, c = math.sin(a), math.cos(a)
    return [(r * s + e * c, AXIS + r * c - e * s, z) for z, r, e in points]


LONG = [(62.4, 4.7, 1.7, 1.0), (65.6, 6.9, 1.75, 1.15), (70.6, 9.3, 1.6, 1.1), (77.0, 10.4, 1.35, 1.0), (83.0, 9.4, 1.05, 0.85), (87.6, 6.9, 0.7, 0.62), (89.8, 5.0, 0.28, 0.3)]


def short(path):
    """The claw was drawn long (LONG): the same thing with short prongs that open less wide. Things on a prong keep
    their distance from its middle."""
    out = []
    for z, r, w, h in path:
        middle = blend(LONG, min(max(z, LONG[0][0]), LONG[-1][0]))[0]
        out.append((62.4 + (z - 62.4) * 0.60, 4.7 + (middle - 4.7) * 0.74 + r - middle, w, h))
    return out


PRONG = short(LONG)


def moved(path, dr=0.0, dw=1.0, dh=1.0, a=0, b=None):
    return [(z, r + dr, w * dw, h * dh) for z, r, w, h in path[a:b]]


def prong(g, angle):
    at, r = (0, AXIS), lambda h, l: h if g.high else l
    g.add('claw', 'gunmetal', rib(PRONG, angle, at, r(40, 9)), 0.10)
    # A steel plate on its back, that ends short of the tip, and a paler one at its root.
    back = [(65.6, 7.9, 1.3, 0.45), (70.6, 10.25, 1.22, 0.5), (77.0, 11.25, 1.0, 0.45), (82.7, 10.25, 0.7, 0.35)]
    g.add('claw_steel', 'steel', rib(short(back), angle, at, r(28, 6)), 0.12)
    tip = [(86.0, 8.05, 0.95, 0.85), (88.2, 6.5, 0.72, 0.66), (90.4, 4.45, 0.22, 0.24)]
    g.add('claw_steel', 'steel', rib(short(tip), angle, at, r(12, 3)), 0.08)
    # The light along its inner side.
    inner = [(z, blend(PRONG, z)[0] - blend(PRONG, z)[2] - 0.03, w, 0.06) for z, w in ((65.5, 0.42), (68.2, 0.42), (71.2, 0.36), (74.5, 0.28), (76.1, 0.2))]
    g.detail('claw', 'gap', rib, [(z, r_ + 0.03, w * 1.9, h) for z, r_, w, h in inner], angle, at, 28)
    g.detail('claw', 'blue', rib, moved(inner, -0.03), angle, at, 28)
    g.detail('claw', 'core', rib, moved(inner, -0.06, 0.4), angle, at, 28)
    for z, r_, _, _ in inner: gun.light_at(g, arc([(z, r_ - 0.9, 0)], angle)[0], 0.5)
    # The hinge at its root: a pin across it.
    a = math.radians(angle)
    s, c = math.sin(a), math.cos(a)
    n, wide = r(28, 10), 2.3
    pin = [[((5.5 + q * math.cos(t)) * s + e * c, AXIS + (5.5 + q * math.cos(t)) * c - e * s, 64.2 + q * math.sin(t)) for t in (math.tau * k / n for k in range(n))]
           for e, q in ((-wide, 0.95), (-wide + 0.2, 1.15), (wide - 0.2, 1.15), (wide, 0.95))]
    g.add('claw_steel', 'steel', rings(pin), 0.06)
    for e in (1, -1):
        f = gun.drawing((5.5 * s + e * wide * c, AXIS + 5.5 * c - e * wide * s, 64.2), (0, 0, 1), (s, c, 0), (e * c, -e * s, 0))
        g.detail('claw_steel', 'gap', f.shapes, [circle(0, 0, 0.62, 6)], 0.02)
    # Cuts across it.
    for z in (66.0, 72.8):
        _, _, _ = blend(PRONG, z)
        k = [(z + e, blend(PRONG, z + e)[0], blend(PRONG, z + e)[1] + 0.03, blend(PRONG, z + e)[2] + 0.03) for e in (-0.09, 0.09)]
        g.detail('claw', 'gap', rib, k, angle, at, 1)


def cells(g):
    """The bar that the hand brings: two steel rails, and six cells between them."""
    x0, x1 = CELLS
    z, y0, y1 = MIDDLE, 3.55, 6.2
    n = lambda z0, z1, a, b, x: [(x, a, z0), (x, a, z1), (x, b, z1), (x, b, z0)]
    core = [(x0 + 0.4, 0.3), (x0 + 0.6, 0.0), (x1 - 0.6, 0.0), (x1 - 0.4, 0.3)]
    g.add('cells', 'gunmetal', rings([n(z - 3.0 + d, z + 3.0 - d, y0 + 0.25 + d, y1 - 0.25 - d, x) for x, d in core]), 0.08)
    for e in (1, -1):
        a, b = sorted((z + e * 2.5, z + e * 3.75))
        g.add('cells_steel', 'steel', rings([n(a + d, b - d, y0 + d, y1 - d, x) for x, d in ((x0, 0.25), (x0 + 0.3, 0.0), (x1 - 0.3, 0.0), (x1, 0.25))]), 0.14)
    for x in (x0 + 0.2, x1 - 2.6):
        g.add('cells_steel', 'steel', rings([n(z - 2.7 + d, z + 2.7 - d, y0 + d, y1 - d, q) for q, d in ((x, 0.2), (x + 0.2, 0.0), (x + 2.2, 0.0), (x + 2.4, 0.2))]), 0.12)
    step = (x1 - x0 - 5.6) / 6
    for up in (1, -1):
        f = gun.drawing((0, y1 - 0.25 if up > 0 else y0 + 0.25, 0), (1, 0, 0), (0, 0, 1), (0, up, 0))
        panes = []
        for k in range(6):
            a = x0 + 2.8 + k * step
            panes.append([(a + 0.75, z - 1.6), (a + step - 0.75, z - 1.6), (a + step - 0.35, z - 1.2), (a + step - 0.35, z + 1.2), (a + step - 0.75, z + 1.6), (a + 0.75, z + 1.6), (a + 0.35, z + 1.2), (a + 0.35, z - 1.2)])
        gun.lamp(g, 'cells', f, panes, 0.05, 0.22, 2.4)
        s = gun.drawing((0, y1 if up > 0 else y0, 0), (1, 0, 0), (0, 0, 1), (0, up, 0))
        for e in (1, -1): screws(g, 'cells_steel', s, [(x0 + 1.3, z + e * 3.1), (x1 - 1.3, z + e * 3.1), ((x0 + x1) / 2, z + e * 3.1)], 0.26)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    n = r(64, 16)

    # The shell, with a long shut line, and the rear cap let into it.
    g.add('shell', 'steel', hull(SHELL, 36.4, 62.0, r(40, 9), n), 0)
    for z in (49.2, 59.6): g.detail('shell', 'gap', hull, SHELL, z - 0.08, z + 0.08, 1, 64, 0.025, False)
    # The heel, which the player looks at: steel, with a rounded rim, a dark end plate in it and a ring of light.
    cuts = [27.9, 28.0, 28.15, 28.4, 28.8, 29.4, 30.4, 31.8, 33.6, 35.2, 36.7] if high else [27.9, 28.4, 29.4, 31.4, 34.0, 36.7]
    skin_of = lambda z, d: egg(z, blend(HEEL, z)[0] - d, blend(HEEL, z)[1] + d, blend(HEEL, z)[2] - d, n)
    g.add('heel', 'steel', rings([skin_of(z, 0.0) for z in cuts] + [skin_of(36.9, 0.12), skin_of(36.9, 1.2)]), 0)
    g.detail('heel', 'gap', hull, HEEL, 34.6, 34.76, 1, 64, 0.025, False)
    side = lambda z, i, s: egg(z, *[v + e * 0.03 for v, e in zip(blend(HEEL, z), (1, -1, 1))], 64)[i if s > 0 else 63 - i]
    for s in (1, -1):       # three slots down each side
        for k in range(3):
            strip = [[side(30.6 + k * 1.15 + e, i, s) for i in range(9, 18)] for e in (0.0, 0.5)]
            g.detail('heel', 'black', lambda strip=strip: sh.make_object([p for row in strip for p in row], [(i, i + 1, len(strip[0]) + i + 1, len(strip[0]) + i) for i in range(len(strip[0]) - 1)]))
    f = gun.drawing((0, 4.6, 27.9), (1, 0, 0), (0, 1, 0), (0, 0, -1))
    oval = lambda k: [(x * k, (y - 4.6) * k) for x, y, _ in egg(27.9, 2.0, 2.5, 6.7, 48)]
    g.detail('heel', 'gap', f.shapes, [oval(0.95)], 0.015)
    g.detail('heel', 'gunmetal', f.shapes, [oval(0.89)], 0.03)
    at = (0, 4.6, 0)
    g.add('heel_plate', 'gunmetal', revolve([(28.2, 1.45), (27.55, 1.4), (27.4, 1.28), (27.4, 0.95), (27.2, 0.9), (27.02, 0.6), (26.95, 0.05)], r(48, 14), at, closed=False), 0.05)
    g.detail('heel_plate', 'blue', revolve, [(27.38, 1.20), (27.38, 1.02)], 48, at, 'z', False)
    for k in range(6): gun.light_at(g, (1.25 * math.sin(k * math.tau / 6), 4.6 + 1.25 * math.cos(k * math.tau / 6), 27.0), 0.2)
    screws(g, 'heel', f, [(-1.2, 1.35), (1.2, 1.35), (-1.2, -1.35), (1.2, -1.35)], 0.17)
    # An engraved line along each side of it, and screws.
    for s in (1, -1):
        def on_skin(z, i, out): return egg(z, *[v + e * out for v, e in zip(blend(SHELL, z), (1, -1, 1))], 64)[i if s > 0 else 63 - i]
        zs = [37.6 + k * 0.72 for k in range(16)]
        for i, w, lift, colour in ((9, 1, 0.022, 'gap'),):
            rows = [[on_skin(z, j, lift) for z in zs] for j in (i, i + w)]
            mid = [[tuple(a[q] * (1 - t) + b[q] * t for q in range(3)) for a, b in zip(*rows)] for t in (0.32, 0.68)]
            g.detail('shell', colour, lambda mid=mid: sh.make_object([p for row in mid for p in row], [(j, j + 1, len(zs) + j + 1, len(zs) + j) for j in range(len(zs) - 1)]))
        for z in (38.0, 48.2, 60.6):
            p0, p1, p2 = Vector(on_skin(z, 8, 0.0)), Vector(on_skin(z + 0.3, 8, 0.0)), Vector(on_skin(z, 9, 0.0))
            u, v = (p1 - p0).normalized(), (p2 - p0).normalized()
            screws(g, 'shell', gun.drawing(p0, u, v, (s, 1, 0)), [(0, 0)], 0.26)
    # The spine on it: a dark flat rail, vents, and the lamp that the player looks at.
    spine = [(28.6, 0.6, 6.2, 7.95, 0.2), (30.2, 0.85, 7.6, 9.25, 0.25), (31.8, 1.1, 8.6, 10.15, 0.3), (33.4, 1.3, 9.4, 10.85, 0.35), (43.0, 1.4, 10.0, 11.5, 0.35), (51.0, 1.3, 9.8, 11.1, 0.35), (60.4, 1.05, 8.6, 9.95, 0.35)]
    g.add('spine', 'gunmetal', loft(*spine), 0.12)
    f = gun.crown(spine[3], spine[4])
    gun.lamp(g, 'spine', f, [rect(35.0 + k * 2.3, 36.8 + k * 2.3, -0.42, 0.42) for k in range(3)], 0.05, 0.16, 1.0)
    f = gun.crown(spine[4], spine[5])
    g.detail('spine', 'black', f.shapes, [rect(44.4 + k * 1.15, 45.0 + k * 1.15, -0.95, 0.95) for k in range(6)], 0.03)
    f = gun.crown(spine[5], spine[6])
    g.detail('spine', 'gap', f.shapes, [rect(53.0, 59.4, -0.12, 0.12)], 0.02)

    # The frame under it: the channel for the cells between its two halves.
    rear = [(34.0, 3.1, -0.7, 7.8, 1.0, 0.0), (37.2, 3.3, -0.9, 7.8, 1.0, 0.0), (37.7, 3.1, -0.7, 7.8, 1.0, 0.0)]
    front = [(46.4, 3.2, -0.7, 7.8, 1.0), (46.9, 3.4, -0.9, 7.8, 1.1), (54.0, 3.6, -1.5, 7.6, 1.3), (61.4, 3.6, -1.7, 7.0, 1.4)]
    g.add('frame', 'gunmetal', loft(*rear), 0.14)
    g.add('frame', 'gunmetal', loft(*front), 0.14)
    g.add('frame', 'gunmetal', loft((37.0, 3.1, -0.9, 2.75, 0.5), (47.0, 3.2, -0.9, 2.75, 0.5)), 0.10)
    g.add('frame', 'black', loft((37.0, 2.9, 6.8, 8.0, 0.3), (47.0, 2.9, 6.8, 8.0, 0.3)), 0.0)
    # The channel's mouth: a steel frame round it on each side, and contacts that shine inside.
    for s in (1, -1):
        def rim(z0, z1, y0, y1, x0, x1):
            return rings([[(s * x, y, z) for z, y in gun.grow(rect(z0, z1, y0, y1), d)] for x, d in ((x0, 0.0), (x1 - 0.15, 0.0), (x1, -0.12))])
        for box in ((36.9, 38.0, 2.1, 7.3), (46.1, 47.2, 2.1, 7.3), (38.0, 46.1, 2.1, 3.0), (38.0, 46.1, 6.6, 7.3)):
            g.add('mouth', 'steel', rim(*box, 2.6, 3.8), 0.07)
        f = gun.on_side(s, 3.8)
        screws(g, 'mouth', f, [(37.45, 2.6), (46.65, 2.6)], 0.26)
    f = gun.drawing((0, 2.76, 0), (1, 0, 0), (0, 0, 1), (0, 1, 0))
    gun.lamp(g, 'frame', f, [rect(-2.5, 2.5, 39.4, 40.2), rect(-2.5, 2.5, 43.9, 44.7)], 0.05, 0.2, 1.6)

    # A pale band round the shell in front, the only pale thing on the gun, with vents cut into its sides.
    ends = [(50.4, 0.0), (50.6, 0.26), (57.9, 0.26), (58.1, 0.0)]
    skin = lambda z, out, m: egg(z, blend(SHELL, z)[0] + out, blend(SHELL, z)[1] - out, blend(SHELL, z)[2] + out, m)
    steps = [ends[0], ends[1], *[(50.6 + 7.3 * k / r(20, 4), 0.26) for k in range(1, r(20, 4))], ends[2], ends[3]]
    g.add('band', 'pale', rings([skin(z, out, n) for z, out in steps], False), 0)
    for s in (1, -1):
        for k in range(4):      # each vent: a piece of the skin, a little out
            z, a0, a1 = 52.2 + k * 1.25, 7, 14
            strip = [[skin(z + e, 0.29, 64)[(i if s > 0 else 63 - i)] for i in range(a0, a1 + 1)] for e in (0.0, 0.55)]
            g.detail('band', 'black', lambda strip=strip: sh.make_object([p for row in strip for p in row], [(i, i + 1, len(strip[0]) + i + 1, len(strip[0]) + i) for i in range(len(strip[0]) - 1)]))
        f = gun.flank(s, front[1], front[2])
        screws(g, 'frame', f, [(48.4, 0.6), (48.4, 4.6)], 0.28)

    # The collar that carries the claw: polished steel, a dark band, a thin blue ring; the lens deep inside.
    at = (0, AXIS, 0)
    g.add('collar', 'gunmetal', revolve([(60.6, 3.6), (60.8, 4.5), (62.4, 4.65), (64.6, 4.5), (65.4, 4.1)], r(72, 18), at, closed=False), 0.06)
    g.add('collar_steel', 'steel', revolve([(61.0, 4.5), (61.1, 4.9), (61.4, 5.05), (62.3, 5.05), (62.6, 4.9), (62.7, 4.5)], r(72, 18), at, closed=False), 0.06)
    g.add('collar_steel', 'steel', revolve([(65.0, 4.3), (65.4, 4.45), (66.0, 4.25), (66.2, 3.8), (66.0, 3.5), (64.0, 3.3)], r(72, 18), at, closed=False), 0.06)
    g.detail('collar', 'gap', revolve, [(63.5, 4.66), (64.4, 4.56)], 72, at, 'z', False)
    g.detail('collar', 'blue', revolve, [(63.75, 4.68), (64.12, 4.64)], 72, at, 'z', False)
    g.add('lens', 'gunmetal', revolve([(65.8, 3.55), (63.8, 3.2), (63.0, 2.7), (63.0, 0.05)], r(64, 16), at, closed=False), 0)
    g.add('lens', 'glassy', revolve([(63.0, 2.6), (64.4, 2.35), (65.2, 1.8), (65.7, 1.0), (65.85, 0.05)], r(64, 14), at, closed=False), 0)
    for k in range(9):
        gun.light_at(g, (3.0 * math.sin(k * math.tau / 9), AXIS + 3.0 * math.cos(k * math.tau / 9), 66.2), 0.5)
        gun.light_at(g, (5.5 * math.sin(k * math.tau / 9), AXIS + 5.5 * math.cos(k * math.tau / 9), 64.8), 0.3)
    for angle in CLAW: prong(g, angle)

    # Below: the grip, its guard and the trigger, where the Cyclone's are; and a plain fore-end.
    grip = [(0.2, 39.4, 3.5, 1.9), (-1.6, 39.1, 2.9, 1.65), (-4.2, 38.4, 2.55, 1.6), (-7.2, 37.4, 2.6, 1.75), (-8.8, 36.9, 2.75, 1.85), (-9.5, 36.7, 2.4, 1.55)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.22) for y, z, d, w in grip][::-1]), 0.14)
    g.add('grip', 'gunmetal', gun.bar([(42.0, -0.9, 0.0, 1.0), (47.2, -1.2, 0.5, 0.8), (47.9, -2.8, 1.0, 0.0), (46.4, -4.3, 0.2, -1.0), (41.0, -4.6, -0.1, -1.0)], 0.6, 0.28), 0.06)
    g.add('grip', 'steel', gun.bar([(43.4, -0.7, 1.0, 0.0), (43.9, -2.3, 1.0, 0.1), (44.4, -3.4, 0.9, 0.4)], 0.4, 0.35), 0.05)
    fore = [(48.8, 2.1, -2.6, -0.4, 0.7), (50.4, 2.5, -3.7, -0.6, 1.0), (58.8, 2.4, -4.2, -1.0, 1.1), (61.0, 1.8, -3.4, -1.2, 0.8)]
    g.add('fore', 'rubber', loft(*fore), 0.16)
    for k in range(6): g.detail('fore', 'gap', gun.seam, fore, 51.4 + k * 1.35, 0.3)

    cells(g)
    return g


JOINTS = {'cells': 'g1_bone37', 'cells_steel': 'g1_bone37'}       # all other parts: g0_bone33
SHINE = {'shell': 26, 'heel': 26, 'heel_plate': 10, 'spine': 8, 'frame': 8, 'mouth': 26, 'band': 8, 'collar': 10, 'collar_steel': 34, 'lens': 14, 'claw': 10, 'claw_steel': 34, 'cells': 8, 'cells_steel': 30}
DETAIL = {'shell': 1.15, 'heel': 1.2, 'heel_plate': 1.0, 'spine': 1.1, 'frame': 0.7, 'mouth': 1.0, 'band': 1.0, 'collar': 0.7, 'collar_steel': 0.9, 'lens': 0.6, 'claw': 0.8, 'claw_steel': 0.9, 'grip': 0.45, 'fore': 0.5,
          'cells': 0.7, 'cells_steel': 0.6}
BLUE = (0.035, 0.16, 1.0)


def materials():
    return {'steel': gun.clean('steel', (0.165, 0.173, 0.188), 0.18, (0.80, 0.83, 0.88)),
            'gunmetal': gun.clean('gunmetal', (0.009, 0.0095, 0.011), 0.20, (0.12, 0.125, 0.14), metallic=0.0),
            'pale': gun.clean('pale', (0.36, 0.36, 0.345), 0.30, (0.78, 0.78, 0.76), metallic=0.0, shine=0.7),
            'black': sh.flat('black', (0.006, 0.006, 0.007)), 'gap': sh.flat('gap', (0.003, 0.003, 0.003)), 'lip': sh.flat('lip', (0.12, 0.12, 0.125)), 'rubber': sh.rubber(),
            'lit': gun.lit('lit', (0.01, 0.05, 0.45), BLUE, (0.55, 0.75, 1.0)),
            'blue': gun.shine_of('blue', BLUE), 'core': gun.shine_of('core', (0.50, 0.70, 1.0)),
            'glassy': gun.clean('glassy', (0.010, 0.045, 0.35), 0.10, (0.35, 0.55, 1.0), metallic=0.0)}


gun.SHAPE_COLOURS.update({'steel': (0.45, 0.46, 0.48), 'gunmetal': (0.03, 0.03, 0.035), 'pale': (0.75, 0.75, 0.72), 'lit': (0.1, 0.3, 1.0), 'blue': (0.1, 0.3, 1.0), 'core': (0.6, 0.8, 1.0), 'glassy': (0.03, 0.12, 0.8), 'black': (0.02, 0.02, 0.02)})

if __name__ == '__main__':
    # Third person and the eye: measured on the Cyclone's two meshes and a screenshot of it.
    gun.make('hijack', build, materials, 'tex_0F98', JOINTS, SHINE, DETAIL, 0.0, 9.64, (569.0, 14.9, -32.0), 0.6, spare=('cells', 'cells_steel'), hidden=('cells', 'cells_steel'), fine=True,
             eye=(17.2, 21.5, -1.0, 60.0, 0.0), lamps=(BLUE, 40.0))
