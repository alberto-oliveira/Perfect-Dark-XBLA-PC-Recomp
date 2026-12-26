# The PSG's model, made from scratch in Blender (headless). make_psg.py runs this.
#
#   blender --background --factory-startup --python psg_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a dataDyne prototype in black metal and white ceramic. A yoke holds a gyroscope: three
# rings, one inside the other, each turning on its own axis round an empty centre, where the orb forms.
# On top, under the player's eyes, lies the canister: an open cage with three bays, a tiny black hole
# in each. The orb and the holes are not painted: the game code draws them (src/main.cpp, "The PSG's
# gun"), one hole for each cell in the clip.
#
# How it is made: with gun_kit.py's steps. The Reaper's skeleton animates it:
#   joint 33          the gun's body, held by its two side handles
#   joints 35, 38, 41 the rings, from the outermost in (the Reaper's barrels). Our own code turns
#                     them (PsgTurnRings): here they all lie in one plane, about RINGS
#   joint 44          the canister in the gun
#   joint 47          the one the left hand brings in a reload: the same, SPARE further left
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import clean_metal, clean_paint, light, revolve
from gun_kit import bar, facet, grip_ring, lines, loft, plate
from shredder_model import Face, Gun, circle, rect, rings, screws

RINGS = (0.0, 3.0, 23.5)       # their common centre: pd_psg.h kRingsAt
CELL_Y = 0.6                   # the canister's axis, and its three bays: pd_psg.h kBays
BAYS = (-5.0, -1.5, 2.0)
SPARE = 35.3                   # how much further left the canister in the hand is

sh.LETTERS.update({
    'P': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1.3, 6), (3, 6), (4, 5), (4, 3.3), (3, 2.3), (1.3, 2.3), (1.3, 3.2), (3, 3.2), (3, 5), (1.3, 5)]],
    'G': [[(4, 5), (3.2, 6), (1, 6), (0, 5), (0, 1), (1, 0), (3.2, 0), (4, 1), (4, 3), (2.2, 3), (2.2, 2.2), (3, 2.2), (3, 1), (1, 1), (1, 5)]],
})


def oval(z, x, y, wide, high, cut=0.45):
    """An eight-sided cut across an arm that runs forward: its middle, half its width and height."""
    return [(x + a * wide, y + b * high, z) for a, b in ((1, cut), (cut, 1), (-cut, 1), (-1, cut), (-1, -cut), (-cut, -1), (cut, -1), (1, -cut))]


def blade(z, x, y, wide, high, s):
    """The same for the yoke's arms: a sharp edge above and below, flat outside, a ridge inside."""
    return [(s * (x + a * wide), y + b * high, z) for a, b in ((0.95, 0.42), (0.1, 1), (-0.75, 0.35), (-1, -0.15), (-0.2, -1), (0.95, -0.42))]


def yoke_seam(path, z, wide, s):
    """A dark joint round one of the yoke's arms, at z."""
    for a, b in zip(path, path[1:]):
        if a[0] <= z <= b[0]:
            cut = []
            for e in (-wide / 2, wide / 2):
                t = (z + e - a[0]) / (b[0] - a[0])
                _, x, y, w, h = (a[k] + (b[k] - a[k]) * t for k in range(5))
                cut.append(blade(z + e, x, y, w + 0.03, h + 0.03, s))
            return rings(cut, closed=False)


def arc(g, part, material, a0, a1, r0, r1, half, sides, bevel=0.09):
    """A piece of a ring round RINGS, from angle a0 to a1 (0 = up, 90 = left)."""
    z, cut = RINGS[2], min(half, r1 - r0) * 0.35
    g.add(part, material, plate(a0, a1, [(z - half + cut, r0), (z - half, r0 + cut), (z - half, r1 - cut), (z - half + cut, r1), (z + half - cut, r1), (z + half, r1 - cut),
                                         (z + half, r0 + cut), (z + half - cut, r0)], sides, RINGS[:2]), bevel)


def ticks(g, part, material, angles, r0, r1, half, wide):
    """Graduations on both flat sides of a ring."""
    if not g.high: return
    for side in (-1, 1):
        f = gun.drawing((RINGS[0], RINGS[1], RINGS[2] + side * half), (1, 0, 0), (0, 1, 0), (0, 0, side))
        marks = []
        for a, long in angles:
            s, c, w = math.sin(math.radians(a)), math.cos(math.radians(a)), wide * (1.6 if long else 1.0) / 2
            r = r1 if long else r0 + (r1 - r0) * 0.6
            marks.append([(r0 * s - w * c, r0 * c + w * s), (r0 * s + w * c, r0 * c - w * s), (r * s + w * c, r * c - w * s), (r * s - w * c, r * c + w * s)])
        g.detail(part, material, f.shapes, marks, 0.02)


def pivot(g, part, axis, at, r0, r1, thick):
    """The two pins a ring turns on, from radius r0 to r1 out of the centre."""
    n = 24 if g.high else 7
    for s in (1, -1):
        along = [(s * r0, thick * 0.7), (s * (r0 + 0.25), thick), (s * (r1 - 0.25), thick), (s * r1, thick * 0.7)]
        g.add(part, 'steel', revolve(along if s > 0 else along[::-1], n, at, axis), 0.05)


def canister(g, part, dx):
    r = lambda h, l: h if g.high else l
    at = (dx, CELL_Y, 0)
    # A cap at each end: white ceramic, a black band, a steel needle that reaches in.
    for z, s in ((-9.4, 1), (6.4, -1)):
        along = lambda *steps: [(z + s * a, b) for a, b in steps][::s]
        g.add(part, 'ceramic', revolve(along((0.0, 2.2), (0.5, 3.0), (2.0, 3.0), (2.4, 2.6)), r(48, 12), at), 0.10)
        g.add(part, 'metal', revolve(along((2.2, 2.75), (2.9, 2.75), (3.1, 1.2)), r(48, 12), at), 0.06)
        g.detail(part, 'violet', revolve, along((1.05, 3.02), (1.45, 3.02)), 48, at, 'z', False)
        g.detail(part, 'gap', revolve, along((0.85, 3.01), (1.65, 3.01)), 48, at, 'z', False)
        f = gun.drawing((dx, CELL_Y, z), (1, 0, 0), (0, 1, 0), (0, 0, -s))
        g.detail(part, 'gap', f.shapes, [circle(0, 0, 1.7, 32)], 0.02)
        g.detail(part, 'violet', f.shapes, [circle(0, 0, 1.2, 32)], 0.04)
        g.detail(part, 'metal', f.shapes, [circle(0, 0, 0.8, 32)], 0.06)
    # Four steel rods, none on top, and two thin hoops between the bays.
    for a in (52, 128, 232, 308):
        x, y = dx + 2.45 * math.sin(math.radians(a)), CELL_Y + 2.45 * math.cos(math.radians(a))
        g.add(part, 'steel', revolve([(-6.9, 0.24), (3.9, 0.24)], r(16, 5), (x, y, 0), closed=False), 0)
    for z in (-3.25, 0.25):
        g.add(part, 'metal', plate(0, 360, [(z - 0.22, 2.15), (z - 0.22, 2.75), (z + 0.22, 2.75), (z + 0.22, 2.15)], r(48, 12), (dx, CELL_Y)), 0.05)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    cx, cy, cz = RINGS

    # The body: a low keel of black metal under the canister, with white shells on its flanks.
    keel = [(-14.5, 1.6, -5.4, -1.6, 0.6), (-11.5, 2.9, -7.4, -0.6, 1.0), (-2.0, 3.4, -8.2, -2.4, 1.2), (6.0, 3.3, -7.6, -2.4, 1.2), (10.6, 2.0, -5.4, -1.8, 0.8)]
    g.add('keel', 'metal', loft(*keel), 0.14)
    for z in (-9.6, 4.6): g.detail('keel', 'gap', gun.seam, keel, z)
    # The cradle the canister lies in: a trough with ceramic lips, and a light along its bed.
    g.add('cradle', 'metal', plate(100, 260, [(-9.8, 3.2), (6.8, 3.2), (6.8, 3.9), (-9.8, 3.9)], r(32, 6), (0, CELL_Y)), 0.08)
    for k in range(3): g.detail('cradle', 'violet', plate, 150, 210, [(BAYS[k] - 0.9, 3.17), (BAYS[k] + 0.9, 3.17), (BAYS[k] + 0.9, 3.18), (BAYS[k] - 0.9, 3.18)], 12, (0, CELL_Y))
    for s in (1, -1):
        g.add('cradle', 'ceramic', rings([[(s * x, y, z) for x, y in ((3.2, -0.3), (4.3, -0.5), (4.4, -1.9), (3.3, -1.7))] for z in (-10.0, 7.0)]), 0.12)
        for z in (-7.4, 3.8): g.add('cradle', 'steel', rings([[(s * x, y, z + dz) for dz in (-0.55, 0.55)] + [(s * x2, y2, z + dz) for dz in (0.55, -0.55)] for x, y, x2, y2 in
                                                            ((3.9, -0.6, 4.6, -0.8), (3.3, 1.3, 3.9, 1.5), (2.75, 1.5, 2.95, 2.0))]), 0.05)     # its clamps
    flank = [(-13.6, -2.4), (-11.0, -1.3), (6.4, -1.9), (10.8, -3.4), (6.0, -6.6), (-3.0, -7.4), (-11.4, -6.0)]
    for s in (1, -1):
        g.add('shells', 'ceramic', facet(s, flank, 3.0, 4.9, 0.84), 0.16)
        f = gun.on_side(s, 4.9)
        inner = gun.facet_face(flank, 0.84)
        lines(g, 'shells', f, [[(-9.8, -2.6), (-3.8, -2.6), (-3.0, -3.3), (6.8, -3.3)]], 0.17)
        g.detail('shells', 'violet', f.shapes, [[(-9.6, -5.3), (-6.6, -5.9), (-6.6, -5.45), (-9.6, -4.85)]], 0.03)
        word = sh.lettering('PSG', 0, 0, 1.9)
        g.detail('shells', 'black', f.shapes, [[((3.2 - u) if s > 0 else (-2.0 + u), -5.9 + v) for u, v in stroke] for stroke in word], 0.03)
        g.detail('shells', 'gap', f.shapes, [[(-6.0 + k * 0.7, -4.6), (-5.7 + k * 0.7, -4.6), (-5.3 + k * 0.7, -3.4), (-5.6 + k * 0.7, -3.4)] for k in range(4)], 0.03)
        screws(g, 'shells', f, [(-10.2, -3.7), (7.2, -4.2)], 0.24)
    # The tail: a ceramic cap that closes the back, with a lamp.
    g.add('tail', 'ceramic', loft((-16.4, 1.0, -4.4, -1.0, 0.4), (-15.4, 1.9, -5.4, 0.2, 0.7), (-12.6, 2.9, -6.4, 1.0, 1.1), (-10.6, 3.0, -6.6, 0.3, 1.0)), 0.14)
    f = gun.drawing((0, -4.4, -16.4), (1, 0, 0), (0, 1, 0), (0, 0, -1))
    g.detail('tail', 'violet', f.shapes, [rect(-0.5, 0.5, 0.9, 2.4)], 0.03)

    # The nose: a black emitter behind the rings. Its dish throws the orb.
    at = (0, 2.2, 0)
    g.add('nose', 'metal', loft((5.6, 2.6, -5.0, 2.6, 0.9), (8.6, 2.3, -4.0, 3.4, 0.9)), 0.12)
    g.add('nose', 'metal', revolve([(6.8, 1.6), (7.2, 2.5), (8.6, 2.7), (9.4, 2.7), (10.4, 2.3)], r(48, 12), at), 0.08)
    g.add('nose', 'steel', revolve([(10.2, 2.0), (10.3, 2.4), (10.7, 2.2), (10.7, 1.7), (9.6, 0.5)], r(48, 12), at), 0.05)
    g.detail('nose', 'violet', revolve, [(10.45, 1.58), (9.75, 0.7)], 48, at, 'z', False)
    for z in (7.7, 8.5): g.detail('nose', 'gap', revolve, [(z, 2.78), (z + 0.35, 2.78)], 48, at, 'z', False)

    # The yoke: two arms that sweep out from the keel and hold the outer ring at its sides.
    for s in (1, -1):
        path = [(3.0, 3.2, -5.0, 1.3, 2.0), (8.0, 6.4, -6.2, 1.7, 2.3), (12.5, 11.0, -5.2, 1.6, 2.4), (17.0, 14.3, -2.2, 1.25, 2.6), (21.0, 15.5, 1.2, 1.05, 2.7), (24.4, 15.7, 3.4, 0.95, 2.6),
                (27.6, 15.5, 5.2, 0.7, 1.8), (30.6, 15.0, 6.8, 0.12, 0.3)]
        g.add('yoke', 'ceramic', gun.hard(rings([blade(z, x, y, w, h, s) for z, x, y, w, h in path]), 30), 0.14)
        # Its light: a line along the flat outside, in a dark groove.
        for material, high_part, lift in (('gap', 0.17, 0.02), ('violet', 0.08, 0.04)):
            if high: g.detail('yoke', material, rings, [[(s * (x + 0.95 * w + lift), y + b * high_part * h, z) for b in (-1, 1)] + [(s * (x + 0.95 * w - 0.05), y + b * high_part * h, z) for b in (1, -1)]
                                                        for z, x, y, w, h in path[2:6]])
        for at, wide in ((6.2, 0.16), (9.8, 0.16), (10.4, 0.16), (18.2, 0.16), (26.2, 0.5), (27.0, 0.12)):     # its joints
            g.detail('yoke', 'gap', yoke_seam, path, at, wide, s)
        under = [(5.0, 3.4, -6.4, 0.9, 1.0), (10.0, 8.0, -7.4, 0.95, 0.9), (14.5, 12.4, -5.6, 0.8, 0.9), (18.6, 14.7, -2.2, 0.6, 0.9), (21.6, 15.0, 0.6, 0.5, 0.8)]
        g.add('yoke', 'metal', rings([oval(z, s * x, y, w, h) for z, x, y, w, h in under]), 0.08)
        g.add('yoke', 'metal', revolve([(s * a, b) for a, b in ((14.0, 1.5), (14.3, 2.0), (16.9, 2.0), (17.3, 1.5))][::s], r(40, 10), (0, cy, cz), 'x'), 0.08)     # the bearing
        f = gun.drawing((s * 17.3, cy, cz), (0, 0, 1), (0, 1, 0), (s, 0, 0))
        g.detail('yoke', 'steel', f.shapes, [circle(0, 0, 1.15, 32)], 0.02)
        g.detail('yoke', 'gap', f.shapes, [circle(0, 0, 0.85, 32)], 0.04)
        g.detail('yoke', 'violet', f.shapes, [circle(0, 0, 0.6, 32)], 0.06)

    # The handles, where the Reaper's are: arms from the keel, a rubber post under each.
    for s in (1, -1):
        g.add('arms', 'metal', rings([[(s * x, y + dy, z + dz) for dy, dz in ((0.7, -w), (0.7, w), (-0.7, w), (-0.7, -w))]
                                      for x, y, z, w in ((2.6, -2.4, -5.6, 2.6), (6.5, 0.4, -4.6, 1.9), (11.0, 4.0, -3.4, 1.7), (13.6, 4.9, -3.0, 1.9))]), 0.12)
        g.add('arms', 'ceramic', rings([[(s * x, y + dy, z + dz) for dy, dz in ((0.55, -w), (0.55, w), (-0.2, w), (-0.2, -w))]
                                        for x, y, z, w in ((5.4, 0.55, -4.9, 1.3), (8.0, 2.5, -4.2, 1.6), (11.2, 4.9, -3.4, 1.8))]), 0.12)
        f = gun.drawing((s * 8.0, 3.05, -4.2), (s * 3.2, 2.4, 0.8), (0, 0, 1), (0, 1, 0))     # on the plate's top: 4 long, 3.2 wide
        lines(g, 'arms', f, [[(-0.4, -1.2), (3.6, -1.35)], [(-0.4, 1.2), (3.6, 1.35)], [(3.0, -1.35), (3.0, 1.35)]], 0.15)
        g.detail('arms', 'black', f.shapes, [[(0.3, -0.75), (2.4, -0.8), (2.4, 0.8), (0.9, 0.75)]], 0.02)
        g.detail('arms', 'violet', f.shapes, [[(0.9 + k * 0.5, -0.5), (1.15 + k * 0.5, -0.5), (1.35 + k * 0.5, 0.5), (1.1 + k * 0.5, 0.5)] for k in range(2)], 0.04)
        f = gun.drawing((s * 5.4, 1.1, -4.9), (s * 2.6, 1.95, 0.7), (0, 0, 1), (0, 1, 0))
        lines(g, 'arms', f, [[(0.9, -1.15), (3.0, -1.2)], [(0.9, 1.15), (3.0, 1.2)]], 0.15)
        g.detail('arms', 'gap', f.shapes, [rect(1.2 + k * 0.5, 1.45 + k * 0.5, -0.7, 0.7) for k in range(3)], 0.02)
        g.add('arms', 'ceramic', rings([[(s * (13.7 + a * w), y, -3.0 + b * d) for a, b in ((1, .5), (.55, 1), (-.55, 1), (-1, .5), (-1, -.5), (-.55, -1), (.55, -1), (1, -.5))]
                                        for y, w, d in ((3.8, 2.0, 2.4), (5.4, 2.1, 2.6), (6.1, 1.6, 2.0))]), 0.12)
        f = gun.drawing((s * 13.7, 6.1, -3.0), (1, 0, 0), (0, 0, 1), (0, 1, 0))
        g.detail('arms', 'gap', f.shapes, [circle(0, 0.3, 1.05, 32)], 0.02)
        g.detail('arms', 'violet', f.shapes, [circle(0, 0.3, 0.75, 32)], 0.04)
        g.detail('arms', 'metal', f.shapes, [circle(0, 0.3, 0.5, 32)], 0.06)
        g.add('grips', 'rubber', revolve([(-8.4, 1.45), (-6.0, 1.7), (-2.0, 1.55), (1.8, 1.7), (4.0, 1.5)], r(32, 8), (s * 13.7, 0, -2.8), 'y'), 0)
        for k in range(9): g.detail('grips', 'gap', revolve, [(-7.4 + k * 1.15, 1.72), (-7.1 + k * 1.15, 1.72)], 32, (s * 13.7, 0, -2.8), 'y', False)
        g.add('grips', 'ceramic', revolve([(-9.9, 1.3), (-9.5, 1.95), (-8.3, 1.95), (-8.0, 1.5)], r(32, 8), (s * 13.7, 0, -2.8), 'y'), 0.10)

    # The rings. Each: a thin steel hoop, and plates on it with gaps where it turns on its pins.
    # The outermost turns about a level axis across the gun (in the yoke), the middle one about an
    # upright one, the innermost about a level one again.
    arc(g, 'ring1', 'steel', 0, 360, 11.75, 12.65, 0.45, r(96, 30), 0.06)
    for a0 in (0, 180):
        arc(g, 'ring1', 'ceramic', a0 + 10, a0 + 80, 11.45, 13.0, 1.0, r(32, 8))
        arc(g, 'ring1', 'ceramic', a0 + 100, a0 + 170, 11.45, 13.0, 1.0, r(32, 8))
    ticks(g, 'ring1', 'black', [(a0 + 14 + k * 6.2, k % 5 == 0) for a0 in (0, 90, 180, 270) for k in range(11)], 11.75, 12.7, 1.0, 0.17)
    pivot(g, 'ring1', 'x', (0, cy, cz), 12.4, 14.4, 0.75)
    arc(g, 'ring2', 'steel', 0, 360, 9.35, 10.15, 0.4, r(88, 26), 0.06)
    for a0 in (10, 100, 190, 280):
        arc(g, 'ring2', 'metal', a0, a0 + 70, 9.1, 10.45, 0.85, r(32, 7))
    if g.high:
        for side in (-1, 1):
            for a0 in (14, 104, 194, 284): g.detail('ring2', 'violet', plate, a0, a0 + 62, [(cz + side * 0.86, 9.65), (cz + side * 0.86, 9.95), (cz + side * 0.87, 9.95), (cz + side * 0.87, 9.65)], 32, (cx, cy))
    pivot(g, 'ring2', 'y', (cx, 3.0, cz), 10.0, 11.95, 0.65)
    arc(g, 'ring3', 'steel', 0, 360, 7.1, 7.75, 0.35, r(80, 24), 0.05)
    for a0 in (12, 102, 192, 282):
        arc(g, 'ring3', 'ceramic', a0, a0 + 66, 6.9, 8.05, 0.7, r(32, 6), 0.07)
        # The claws: four small points that hold the centre.
        a = math.radians(a0 + 33)
        s, c = math.sin(a), math.cos(a)
        g.add('ring3', 'metal', rings([[(cx + rad * s + u * w * c, cy + rad * c - u * w * s, cz + v * w) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for rad, w in ((7.1, 0.62), (6.2, 0.42), (5.0, 0.08))]), 0.04)
    ticks(g, 'ring3', 'black', [(a0 + 16 + k * 9.7, k == 3) for a0 in (0, 90, 180, 270) for k in range(7)], 7.15, 7.85, 0.7, 0.16)
    pivot(g, 'ring3', 'x', (0, cy, cz), 7.7, 9.5, 0.55)

    canister(g, 'canister', 0.0)
    canister(g, 'spare', SPARE)
    return g


JOINTS = {'ring1': 'g0_bone35', 'ring2': 'g0_bone38', 'ring3': 'g0_bone41', 'canister': 'g1_bone44', 'spare': 'g2_bone47'}  # all other parts: g0_bone33
SHINE = {'keel': 26, 'cradle': 26, 'shells': 14, 'tail': 14, 'nose': 30, 'yoke': 14, 'arms': 16, 'ring1': 24, 'ring2': 30, 'ring3': 24, 'canister': 26, 'spare': 26}
DETAIL = {'keel': 0.6, 'cradle': 1.0, 'shells': 1.0, 'tail': 0.9, 'nose': 1.0, 'yoke': 0.95, 'arms': 1.1, 'grips': 0.6, 'ring1': 1.15, 'ring2': 1.1, 'ring3': 1.2, 'canister': 1.3, 'spare': 1.1}


def materials():
    return {'ceramic': ceramic(), 'black': sh.flat('black', (0.016, 0.016, 0.020)),
            'gap': sh.flat('gap', (0.006, 0.006, 0.008)), 'lip': sh.flat('lip', (0.80, 0.81, 0.83)), 'rubber': sh.rubber(),
            'metal': clean_metal('metal', (0.022, 0.023, 0.028), (0.045, 0.047, 0.055), 0.26, (0.36, 0.37, 0.42)),
            'steel': clean_metal('steel', (0.30, 0.31, 0.33), (0.45, 0.46, 0.48), 0.24, (0.95, 0.96, 0.98)),
            'violet': light('violet', (0.42, 0.16, 1.0), 0.5)}


def ceramic():
    """Glazed ceramic: an even, cool white, hardly clouded, bright on its edges, dark in its joints."""
    n = sh.Nodes('ceramic')
    soft = n('Bevel', {'Radius': 0.5}, samples=8)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.20)
    c = n.mix(n.ramp(broad, 0.35, 0.70), (0.36, 0.375, 0.41), (0.43, 0.445, 0.48))
    c = n.mix(n.math('MULTIPLY', n.ramp(streaks, 0.66, 0.74), 0.18), c, (0.22, 0.23, 0.26))
    c = n.mix(n.math('MULTIPLY', n.ramp(edge, 0.45, 0.80), 0.75), c, (0.86, 0.88, 0.92))
    c = n.mix(n.math('MULTIPLY', dirt, 0.80), c, (0.05, 0.052, 0.065))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.28, 'Coat Weight': 0.6, 'Normal': soft}))


def turn_rings(part, o):
    """The rings at rest (pictures and the third person's model): as the game code has them when idle."""
    turns = {'ring1': (28, 0, 0), 'ring2': (28, 40, 0), 'ring3': (62, 40, 0)}
    if part in turns: gun.tilt(o, RINGS, turns[part])


gun.SHAPE_COLOURS.update({'ceramic': (0.62, 0.63, 0.65), 'violet': (0.42, 0.16, 1.0), 'black': (0.02, 0.02, 0.02)})

if __name__ == '__main__':
    # Third person: measured from the Reaper's two meshes.
    gun.make('psg', build, materials, 'tex_0D8F', JOINTS, SHINE, DETAIL, 0.0, 9.95, (29.0, -125.5, -12.0), 0.6, spare=('spare',), pose=turn_rings, fine=True,
             tp_pose=turn_rings, eye=(0.0, 21.2, -30.5))
