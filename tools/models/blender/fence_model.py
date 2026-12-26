# The Thunder Fence's gun, made from scratch in Blender (headless). make_fence.py runs this.
#
#   blender --background --factory-startup --python fence_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a Tesla launcher, half power station, half gun. Its barrel is two stacks of dark red
# ceramic insulators between brass collars; at its end a two-pronged fork, between whose balls an arc
# jumps. A copper coil and a voltmeter lie under the player's eyes. On its left, a brass carousel with
# eight nodes standing in it: each shot takes one, and the carousel turns the next one to the gun.
# The arcs and the nodes' light are not painted: the game code draws them (src/main.cpp, "The Thunder
# Fence's gun").
#
# How it is made: with gun_kit.py's steps. The Devastator's skeleton animates it:
#   joint 33           the gun's body
#   joint 35           its front end: the fork (the Devastator's barrel)
#   joint 37           the carousel in the gun, joint 38: its eight nodes, each one a part of its own that
#                      the game hides when it is spent (the last one first)
#   joint 39           the full carousel that the left hand brings in a reload, SPARE further left
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import clean_metal, light, revolve
from gun_kit import grip_ring, lines, loft, plate
from mathutils import Vector
from shredder_model import Gun, circle, rect, rings, screws

AXIS = 3.0                     # the barrel's height
DRUM = (10.3, 0.0, -2.6)       # the carousel's middle: pd_fence.h kDrumAt
NODES_AT = 4.9                 # how far from it its nodes stand
SPARE = 24.3                   # how much further left the one in the hand is
FORK = [(1.6, 27.6, 1.1, 1.5), (4.2, 29.2, 1.0, 1.4), (6.6, 32.0, 0.85, 1.2), (7.3, 35.6, 0.75, 1.0), (6.4, 39.2, 0.6, 0.8), (4.7, 41.6, 0.45, 0.55)]
TIP = (4.2, 42.4)              # the balls at its ends (x, z; y = rise(z)): pd_fence.h kForkTip


def rise(z): return AXIS + 3.2 * max(0.0, (z - 28.0) / 14.4) ** 1.4      # the prongs curve upwards, clear of the barrel


def ribbon(path, s):
    """A prong: a six-sided bar along path = [(x, z, half width, half height), ...] (rise() lifts it)."""
    out = []
    for i, (x, z, w, h) in enumerate(path):
        a, b = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]
        size = math.hypot(b[0] - a[0], b[1] - a[1])
        nx, nz = (b[1] - a[1]) / size, -(b[0] - a[0]) / size      # outwards across the path
        out.append([(s * (x + nx * u * w), rise(z) + v * h, z + nz * u * w) for u, v in ((1, 0.4), (0.35, 1), (-0.6, 1), (-1, 0), (-0.6, -1), (0.35, -1), (1, -0.4))])
    return rings(out)


def tube(path, radius, n):
    """A cable through points."""
    out = []
    for i, p in enumerate(path):
        t = (Vector(path[min(i + 1, len(path) - 1)]) - Vector(path[max(i - 1, 0)])).normalized()
        u = t.cross(Vector((0.3, 0.2, 1.0))).normalized()
        v = t.cross(u)
        out.append([tuple(Vector(p) + (u * math.cos(k * math.tau / n) + v * math.sin(k * math.tau / n)) * radius) for k in range(n)])
    return rings(out)


def bend(points, steps):
    """A smooth line through points."""
    out = []
    for k in range(steps + 1):
        t = k / steps * (len(points) - 1)
        i = min(int(t), len(points) - 2)
        f = t - i
        p = [points[max(i - 1, 0)], points[i], points[i + 1], points[min(i + 2, len(points) - 1)]]
        out.append(tuple(0.5 * (2 * p[1][n] + (p[2][n] - p[0][n]) * f + (2 * p[0][n] - 5 * p[1][n] + 4 * p[2][n] - p[3][n]) * f * f +
                                (3 * p[1][n] - p[0][n] - 3 * p[2][n] + p[3][n]) * f ** 3) for n in range(3)))
    return out


def shed(z, big, core):
    """One insulator disc: a bell whose skirt points forward, as on a power line."""
    return [(z, core), (z + 0.25, core + (big - core) * 0.45), (z + 0.9, big * 0.93), (z + 1.5, big), (z + 1.95, big * 0.97), (z + 1.75, big * 0.80), (z + 1.6, core)]


def ball(at, radius, n, m, part='', squash=1.0):
    return revolve([(-radius * squash * math.cos(math.pi * k / m), max(radius * math.sin(math.pi * k / m), 0.02)) for k in range(m + 1)], n, at)


def node(g, part, dx, k):
    """A node: a steel spike (below), two small insulators and a glowing tip."""
    r = lambda h, l: h if g.high else l
    a = math.radians(k * 45.0)
    at = (DRUM[0] + dx + NODES_AT * math.cos(a), DRUM[1], DRUM[2] + NODES_AT * math.sin(a))
    g.add(part, 'steel', revolve([(-2.7, 0.08), (-1.2, 0.50), (0.2, 0.62)], r(24, 6), at, 'y'), 0)
    g.add(part, 'red', revolve([(0.1, 0.7), (0.45, 1.35), (0.85, 1.42), (1.2, 0.85), (1.45, 0.85), (1.75, 1.18), (2.1, 1.22), (2.5, 0.7)], r(32, 8), at, 'y'), 0)
    g.add(part, 'brass', revolve([(2.4, 0.80), (2.9, 0.80), (3.1, 0.62)], r(24, 7), at, 'y'), 0.05)
    g.add(part, 'arc', revolve([(3.0, 0.55), (3.55, 0.66), (4.1, 0.45), (4.35, 0.08)], r(24, 7), at, 'y'), 0)


def carousel(g, part, dx):
    r = lambda h, l: h if g.high else l
    at = (DRUM[0] + dx, DRUM[1], DRUM[2])
    # The dish: brass, with a dark bed in which the nodes stand, and an insulated hub with a handle.
    g.add(part, 'metal', revolve([(-2.3, 3.2), (-2.0, 6.2), (-1.1, 6.9)], r(64, 20), at, 'y'), 0.10)
    g.add(part, 'brass', revolve([(-1.3, 6.6), (-1.2, 7.35), (-0.2, 7.4), (0.1, 7.1), (0.0, 6.6), (-0.5, 6.5)], r(64, 20), at, 'y'), 0.08)
    f = gun.drawing((at[0], at[1] - 0.45, at[2]), (1, 0, 0), (0, 0, 1), (0, 1, 0))
    g.add(part, 'metal', revolve([(-0.75, 6.6), (-0.45, 6.55), (-0.45, 2.0)], r(64, 20), at, 'y'), 0.0)
    for k in range(8):
        a = math.radians(k * 45.0)
        u, v = NODES_AT * math.cos(a), NODES_AT * math.sin(a)
        g.detail(part, 'brass', f.shapes, [circle(u, v, 1.25, 32)], 0.03)
        g.detail(part, 'gap', f.shapes, [circle(u, v, 0.85, 32)], 0.05)
        b = a + math.radians(22.5)
        g.detail(part, 'gap', f.shapes, [circle(6.0 * math.cos(b), 6.0 * math.sin(b), 0.24, 16)], 0.03)
    if g.high:      # knurls on the rim
        for k in range(48):
            a = math.radians(k * 7.5)
            c, s = math.cos(a), math.sin(a)
            g.detail(part, 'gap', rings, [[(at[0] + rad * c - w * s, at[1] + y, at[2] + rad * s + w * c) for w, rad in ((-0.13, 7.42), (0.13, 7.42), (0.13, 7.2), (-0.13, 7.2))] for y in (-1.1, -0.35)])
    g.add(part, 'red', revolve([(-0.5, 2.0), (0.0, 2.6), (0.5, 2.65), (0.85, 1.6), (1.15, 1.6), (1.5, 2.2), (1.95, 2.25), (2.35, 1.3)], r(48, 12), at, 'y'), 0)
    g.add(part, 'brass', revolve([(2.2, 1.45), (2.8, 1.5), (3.3, 1.2), (3.5, 0.5)], r(40, 10), at, 'y'), 0.08)
    f = gun.drawing((at[0], at[1] + 3.42, at[2]), (1, 0, 0), (0, 0, 1), (0, 1, 0))
    g.detail(part, 'gap', f.shapes, [rect(-0.75, 0.75, -0.14, 0.14)], 0.10)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The receiver: a dark steel frame that carries everything, brass strips along its edges.
    frame = [(-25.0, 2.2, -2.6, 2.6, 0.8), (-22.5, 3.3, -4.4, 3.6, 1.1), (-10.0, 3.6, -4.8, 3.6, 1.2), (1.0, 3.6, -4.8, 3.8, 1.2), (4.2, 3.0, -4.0, 5.4, 1.2)]
    g.add('frame', 'metal', loft(*frame), 0.16)
    for z in (-20.6, -9.0, 0.2): g.detail('frame', 'gap', gun.seam, frame, z)
    for s in (1, -1):
        f = gun.on_side(s, 3.6)
        g.detail('frame', 'brass', f.shapes, [rect(-19.6, -10.2, 1.7, 2.15)], 0.05)
        g.detail('frame', 'cream', f.shapes, [rect(-18.8, -12.0, -2.3, 0.6)], 0.03)           # a warning label
        g.detail('frame', 'black', f.shapes, [[(-18.4 + a, -2.0 + b) for a, b in ((0.9, 0), (1.5, 1.35), (1.0, 1.35), (1.4, 2.4), (0.3, 1.0), (0.85, 1.0))]], 0.05)
        g.detail('frame', 'black', f.shapes, [rect(-16.4, -12.5, v, v + 0.25) for v in (-1.9, -1.35, -0.8)] + [rect(-16.4, -13.6, -0.2, 0.25)], 0.05)
        g.detail('frame', 'gap', f.shapes, [rect(-8.0 + k * 1.15, -7.4 + k * 1.15, -3.0, 1.6) for k in range(7)], 0.03)      # the transformer's cooling slots
        screws(g, 'frame', f, [(-19.4, -3.2), (-11.0, -3.2), (-19.4, 1.0)], 0.28)

    # The end cap: brass, with two terminals from which the cable starts.
    at = (0, 0.2, 0)
    g.add('cap', 'brass', loft((-27.4, 1.7, -2.4, 2.4, 0.9), (-26.6, 2.5, -3.3, 3.2, 1.1), (-24.4, 2.9, -3.7, 3.7, 1.1), (-23.6, 2.7, -3.5, 3.5, 1.0)), 0.14)
    for x in (-1.4, 1.4):
        g.add('cap', 'red', revolve([(3.4, 0.75), (3.9, 1.05), (4.3, 1.05), (4.6, 0.7), (4.9, 0.95), (5.3, 0.95), (5.6, 0.5)], r(32, 8), (x, 0, -24.6), 'y'), 0)
        g.add('cap', 'brass', revolve([(5.5, 0.55), (6.1, 0.55), (6.4, 0.3)], r(24, 6), (x, 0, -24.6), 'y'), 0.05)

    # The voltmeter: it leans back towards the player's eye.
    mid, out = Vector((-0.2, 5.6, -18.6)), Vector((0.26, 0.66, -0.70)).normalized()
    side = Vector((0, 1, 0)).cross(out).normalized()      # to the right on the dial, as the player sees it
    up = out.cross(side) * (1.0 if out.cross(side).y > 0 else -1.0)
    def turned(steps, n):       # a revolved shape whose axis points along `out`
        ring = [[tuple(mid + out * z + (side * math.cos(k * math.tau / n) + up * math.sin(k * math.tau / n)) * rad) for k in range(n)] for z, rad in steps]
        return rings(ring)
    g.add('meter', 'metal', turned([(-4.0, 1.8), (-2.4, 2.7), (-0.4, 2.95)], r(56, 16)), 0.10)
    g.add('meter', 'brass', turned([(-0.7, 2.9), (-0.5, 3.3), (0.35, 3.3), (0.6, 3.05), (0.55, 2.75), (-0.15, 2.65)], r(56, 16)), 0.08)
    f = gun.drawing(tuple(mid + out * 0.12), tuple(side), tuple(up), tuple(out))
    g.add('meter', 'cream', turned([(0.0, 2.7), (0.10, 2.69)], r(56, 16)), 0)
    marks = []
    for k in range(11):
        a, r0 = math.radians(140 - k * 10), 1.85 if k % 5 == 0 else 2.15
        c, s, w = math.cos(a), math.sin(a), 0.09 if k % 5 == 0 else 0.055
        marks.append([(r0 * c - w * s, r0 * s + w * c - 0.7), (r0 * c + w * s, r0 * s - w * c - 0.7), (2.6 * c + w * s, 2.6 * s - w * c - 0.7), (2.6 * c - w * s, 2.6 * s + w * c - 0.7)])
    g.detail('meter', 'black', f.shapes, marks, 0.03)
    a0, a1 = math.radians(40), math.radians(70)                  # its red end of the scale
    band = [(2.75 * math.cos(a0 + (a1 - a0) * k / 8), 2.75 * math.sin(a0 + (a1 - a0) * k / 8) - 0.7) for k in range(9)]
    g.detail('meter', 'warn', f.shapes, [[band[k], band[k + 1], tuple(v * 0.93 - (0.05 if n else 0) for n, v in enumerate(band[k + 1])), tuple(v * 0.93 - (0.05 if n else 0) for n, v in enumerate(band[k]))] for k in range(8)], 0.03)
    a = math.radians(62)                                          # the needle: high voltage
    c, s = math.cos(a), math.sin(a)
    g.detail('meter', 'warn', f.shapes, [[(-0.12 * s, 0.12 * c - 0.9), (0.12 * s, -0.12 * c - 0.9), (2.5 * c, 2.5 * s - 0.9)]], 0.06)
    g.detail('meter', 'black', f.shapes, [circle(0, -0.95, 0.42, 24)], 0.08)
    g.detail('meter', 'black', f.shapes, [[(-0.45, 0.35), (-0.28, 0.35), (0.0, -0.2), (0.28, 0.35), (0.45, 0.35), (0.1, -0.42), (-0.1, -0.42)]], 0.03)

    # The coil: copper windings between two red flanges, on top of the frame.
    at = (0, 4.4, 0)
    g.add('coil', 'copper', revolve([(-12.4, 2.1), (-3.4, 2.1)], r(64, 16), at, closed=False), 0)
    if high:
        for k in range(18): g.detail('coil', 'copper', revolve, [(-12.4 + k * 0.5, 2.07), (-12.27 + k * 0.5, 2.3), (-12.03 + k * 0.5, 2.3), (-11.9 + k * 0.5, 2.07)], 64, at, 'z', False)
    for z in (-13.4, -3.6):
        g.add('coil', 'red', revolve([(z, 1.4), (z + 0.1, 2.65), (z + 0.4, 2.85), (z + 0.8, 2.85), (z + 1.1, 2.65), (z + 1.2, 1.4)], r(64, 16), at), 0)
    g.add('coil', 'brass', revolve([(-14.2, 0.9), (-13.9, 1.5), (-13.3, 1.5)], r(40, 10), at), 0.06)
    # The bus bar from the coil down into the barrel.
    g.add('coil', 'brass', gun.bar([(-2.8, 4.6, 0.0, 1.0), (0.6, 4.6, 0.0, 1.0), (4.0, 4.6, 0.0, 1.0)], 1.0, 0.55), 0.08)

    # The barrel: collar, four insulators, collar, four smaller ones, collar.
    at = (0, AXIS, 0)
    g.add('barrel', 'brass', revolve([(3.6, 3.0), (3.9, 3.7), (5.6, 3.7), (6.1, 3.2), (6.6, 2.4)], r(64, 16), at), 0.12)
    for k in range(4): g.add('barrel', 'red', revolve(shed(6.3 + k * 2.05, 4.9 - k * 0.18, 2.0), r(72, 18), at), 0)
    g.add('barrel', 'brass', revolve([(14.3, 2.2), (14.6, 3.0), (15.8, 3.0), (16.2, 2.5), (16.6, 1.9)], r(64, 16), at), 0.10)
    for k in range(4): g.add('barrel', 'red', revolve(shed(16.5 + k * 1.95, 4.0 - k * 0.2, 1.6), r(64, 16), at), 0)
    for z in (4.3, 4.9): g.detail('barrel', 'gap', revolve, [(z, 3.73), (z + 0.2, 3.73)], 64, at, 'z', False)
    g.detail('barrel', 'gap', revolve, [(15.1, 3.03), (15.3, 3.03)], 64, at, 'z', False)

    # The front end: a brass socket, the two prongs with steel balls, a dark muzzle between them.
    g.add('fork', 'brass', revolve([(24.2, 1.7), (24.5, 2.6), (27.0, 2.8), (28.2, 2.4), (28.4, 1.5), (27.6, 1.2)], r(64, 16), at), 0.12)
    g.detail('fork', 'gap', revolve, [(28.38, 1.45), (27.7, 1.2)], 48, at, 'z', False)
    for z in (25.2, 25.7, 26.2): g.detail('fork', 'gap', revolve, [(z, 2.8), (z + 0.2, 2.82)], 64, at, 'z', False)
    for s in (1, -1):
        g.add('fork', 'brass', ribbon(FORK, s), 0.12)
        g.add('fork', 'red', revolve([(38.2, 0.9), (38.5, 1.25), (39.0, 1.25), (39.3, 0.8)], r(32, 9), (s * 6.2, rise(38.8), 0)), 0)
        g.add('fork', 'steel', ball((s * TIP[0], rise(TIP[1]), TIP[1]), 1.05, r(40, 10), r(20, 6)), 0)

    # The carousel's throat on the left: an arm that carries it, with a claw that takes the nodes.
    g.add('throat', 'metal', rings([[(x, y, DRUM[2] + d) for y, d in ((yb, -w), (yt, -w), (yt, w), (yb, w))] for x, yb, yt, w in ((3.0, -4.2, -1.2, 5.0), (6.0, -4.0, -2.5, 4.2), (10.3, -3.6, -2.5, 2.2), (12.0, -3.3, -2.6, 1.0))]), 0.12)
    g.add('throat', 'brass', revolve([(-3.9, 1.0), (-3.7, 1.5), (-2.4, 1.5)], r(32, 9), DRUM, 'y'), 0.08)
    g.add('throat', 'brass', rings([[(x, y, DRUM[2] + d) for y, d in ((yb, -w), (yt, -w), (yt, w), (yb, w))] for x, yb, yt, w in ((3.2, -0.2, 3.0, 2.8), (4.3, 0.6, 3.0, 2.5), (4.6, 1.2, 2.7, 2.2))]), 0.10)
    f = gun.drawing((3.9, 3.0, DRUM[2]), (1, 0, 0), (0, 0, 1), (0, 1, 0))
    screws(g, 'throat', f, [(0.0, -1.8), (0.0, 1.8)], 0.24)

    # The cable: from a terminal along the left side to the collar.
    way = bend([(2.4, 0.6, -24.4), (4.2, 0.9, -23.0), (4.5, 3.0, -18.5), (4.4, 3.4, -13.0), (4.2, 4.2, -8.0), (4.4, 5.6, -2.0), (4.3, 6.2, 2.0), (2.6, 5.2, 5.0)], r(168, 16))
    g.add('cable', 'rubber', tube(way, 0.55, r(20, 6)), 0)
    if high:
        for k in range(0, len(way) - 3, 4): g.detail('cable', 'copper', tube, way[k:k + 2], 0.575, 20)
    for k in (r(63, 6), r(116, 11)): g.add('cable', 'brass', tube(way[k:k + r(12, 2)], 0.85, r(20, 6)), 0)

    # Below: the fore-end, a dark ribbed block with a red-brown handguard, and the grip with its guard.
    fore = [(2.0, 2.4, -6.2, -2.0, 0.9), (5.0, 2.9, -7.4, -3.6, 1.1), (17.0, 2.5, -6.6, -3.6, 1.0), (20.0, 1.5, -5.4, -3.8, 0.6)]
    g.add('fore', 'rubber', loft(*fore), 0.14)
    for k in range(9): g.detail('fore', 'gap', gun.seam, fore, 5.6 + k * 1.3, 0.35)
    g.add('fore', 'metal', gun.bar([(14.4, -4.0, 0.9, 0.0), (15.2, -1.0, 0.9, 0.0), (15.2, 2.0, 0.9, 0.0)], 1.0, 1.0), 0.10)
    grip = [(-3.6, -14.6, 3.4, 1.9), (-6.0, -14.9, 3.0, 1.8), (-9.0, -15.9, 2.9, 1.9), (-12.6, -17.2, 3.0, 2.0), (-14.4, -17.8, 3.2, 2.1), (-15.0, -18.0, 2.9, 1.8)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.22) for y, z, d, w in grip][::-1]), 0.12)
    g.add('grip', 'metal', gun.bar([(-12.0, -4.6, 0.0, 1.0), (-7.2, -5.2, 0.5, 0.8), (-6.4, -7.4, 1.0, 0.0), (-8.4, -8.8, 0.2, -1.0), (-12.6, -8.4, -0.1, -1.0)], 0.7, 0.32), 0.06)
    g.add('grip', 'steel', gun.bar([(-10.6, -4.6, 1.0, 0.0), (-10.0, -6.2, 1.0, 0.1), (-9.6, -7.4, 0.9, 0.4)], 0.45, 0.4), 0.05)

    carousel(g, 'drum', 0.0)
    carousel(g, 'spare', SPARE)
    for k in range(8):
        node(g, f'node{k}', 0.0, k)
        node(g, 'spare', SPARE, k)
    return g


JOINTS = {'fork': 'g0_bone35', 'drum': 'g2_bone37', 'spare': 'g1_bone39', **{f'node{k}': f'g{3 + k}_bone38' for k in range(8)}}  # all other parts: g0_bone33
SHINE = {'frame': 24, 'cap': 34, 'meter': 26, 'coil': 20, 'barrel': 14, 'fork': 30, 'throat': 30, 'drum': 22, 'spare': 22, **{f'node{k}': 14 for k in range(8)}}
DETAIL = {'frame': 0.75, 'cap': 0.9, 'meter': 2.2, 'coil': 1.0, 'barrel': 0.95, 'fork': 1.1, 'throat': 0.8, 'cable': 0.8, 'fore': 0.5, 'grip': 0.5, 'drum': 1.15, 'spare': 0.7, **{f'node{k}': 0.9 for k in range(8)}}


def materials():
    return {'red': glaze('red', (0.150, 0.0045, 0.0030), (0.215, 0.0075, 0.0045), (0.52, 0.055, 0.030)),
            'cream': sh.flat('cream', (0.62, 0.55, 0.40)), 'warn': sh.flat('warn', (0.55, 0.03, 0.015)), 'black': sh.flat('black', (0.012, 0.011, 0.010)),
            'gap': sh.flat('gap', (0.008, 0.006, 0.005)), 'lip': sh.flat('lip', (0.40, 0.30, 0.16)), 'rubber': sh.rubber(),
            'metal': clean_metal('metal', (0.030, 0.027, 0.026), (0.060, 0.054, 0.050), 0.28, (0.42, 0.37, 0.32)),
            'steel': clean_metal('steel', (0.30, 0.30, 0.31), (0.45, 0.45, 0.46), 0.24, (0.95, 0.95, 0.96)),
            'brass': clean_metal('brass', (0.40, 0.235, 0.070), (0.56, 0.345, 0.115), 0.24, (1.0, 0.78, 0.42)),
            'copper': clean_metal('copper', (0.38, 0.135, 0.055), (0.52, 0.20, 0.085), 0.26, (0.95, 0.55, 0.34)),
            'arc': light('arc', (0.31, 0.66, 1.0), 0.8)}


def glaze(name, colour, lighter, edges):
    """Glazed ceramic, as insulators are: deep, even and wet, paler where the glaze runs thin on an edge."""
    n = sh.Nodes(name)
    soft = n('Bevel', {'Radius': 0.35}, samples=8)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.18)
    c = n.mix(n.ramp(broad, 0.35, 0.70), colour, lighter)
    c = n.mix(n.math('MULTIPLY', n.ramp(edge, 0.45, 0.85), 0.60), c, edges)
    c = n.mix(n.math('MULTIPLY', dirt, 0.80), c, tuple(v * 0.15 for v in colour))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.34, 'Specular IOR Level': 0.30, 'Coat Weight': 0.35, 'Coat Roughness': 0.10, 'Normal': soft}))


gun.SHAPE_COLOURS.update({'red': (0.20, 0.025, 0.018), 'brass': (0.62, 0.40, 0.13), 'copper': (0.60, 0.25, 0.11), 'cream': (0.75, 0.68, 0.52), 'arc': (0.35, 0.7, 1.0), 'warn': (0.6, 0.04, 0.02), 'black': (0.02, 0.02, 0.02)})

if __name__ == '__main__':
    # Third person: measured from the Devastator's two meshes.
    gun.make('fence', build, materials, 'tex_0D90', JOINTS, SHINE, DETAIL, 0.0, 9.98, (-52.6, 2.6, 14.2), 0.6, spare=('spare',), hidden=('spare',), fine=True, eye=(17.5, 18.2, -50.0, 60.0, 0.0))
