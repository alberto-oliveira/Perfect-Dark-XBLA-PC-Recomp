# The PSG's model, made from scratch in Blender (headless). make_psg.py runs this.
#
#   blender --background --factory-startup --python psg_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a dataDyne prototype in polished metal, with white ceramic where it is insulated. Two
# prongs reach forward from a hub and hold a black hole between their tips: from the emitter in each
# one a violet beam pins it in place, and the pair turns round it. On top, under the player's eyes, lies the canister: an open cage with three
# bays, a tiny black hole in each. The holes and the beams are not painted: the game code draws them
# (src/main.cpp, "The PSG's gun"), one hole for each cell in the clip.
#
# How it is made: with gun_kit.py's steps. The Reaper's skeleton animates it:
#   joint 33          the gun's body, held by its two side handles
#   joint 35          the hub with the prongs (one of the Reaper's barrels). Our own code turns it
#                     (pd_psg.h, kRotorJoint)
#   joints 38, 41     the other barrels: nothing hangs on them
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

HOLE = (0.0, 3.0, 24.5)        # where the black hole is held: pd_psg.h kHoleAt
TIP = 5.0                      # how far to each side of it the emitters end: pd_psg.h kTipOut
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
    """The same for the prongs: a sharp edge above and below, flat outside, a ridge inside."""
    return [(s * (x + a * wide), y + b * high, z) for a, b in ((0.95, 0.42), (0.1, 1), (-0.75, 0.35), (-1, -0.15), (-0.2, -1), (0.95, -0.42))]


def prong_seam(path, z, wide, s):
    """A dark joint round one of the prongs, at z."""
    for a, b in zip(path, path[1:]):
        if a[0] <= z <= b[0]:
            cut = []
            for e in (-wide / 2, wide / 2):
                t = (z + e - a[0]) / (b[0] - a[0])
                _, x, y, w, h = (a[k] + (b[k] - a[k]) * t for k in range(5))
                cut.append(blade(z + e, x, y, w + 0.03, h + 0.03, s))
            return rings(cut, closed=False)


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
    cx, cy, cz = HOLE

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
        g.add('shells', 'alloy', facet(s, flank, 3.0, 4.9, 0.84), 0.16)
        f = gun.on_side(s, 4.9)
        inner = gun.facet_face(flank, 0.84)
        lines(g, 'shells', f, [[(-9.8, -2.6), (-3.8, -2.6), (-3.0, -3.3), (6.8, -3.3)]], 0.17)
        gun.lamp(g, 'shells', f, [[(-9.6 + k * 1.1, -5.35 - k * 0.2), (-8.75 + k * 1.1, -5.5 - k * 0.2), (-8.75 + k * 1.1, -4.85 - k * 0.2), (-9.6 + k * 1.1, -4.7 - k * 0.2)] for k in range(3)])
        word = sh.lettering('PSG', 0, 0, 1.9)
        g.detail('shells', 'lip', f.shapes, [[((3.2 - u) if s > 0 else (-2.0 + u), -5.9 + v) for u, v in stroke] for stroke in word], 0.03)
        g.detail('shells', 'gap', f.shapes, [[(-6.0 + k * 0.7, -4.6), (-5.7 + k * 0.7, -4.6), (-5.3 + k * 0.7, -3.4), (-5.6 + k * 0.7, -3.4)] for k in range(4)], 0.03)
        screws(g, 'shells', f, [(-10.2, -3.7), (7.2, -4.2)], 0.24)
    # The tail: a ceramic cap that closes the back, with a lamp.
    g.add('tail', 'alloy', loft((-16.4, 1.0, -4.4, -1.0, 0.4), (-15.4, 1.9, -5.4, 0.2, 0.7), (-12.6, 2.9, -6.4, 1.0, 1.1), (-10.6, 3.0, -6.6, 0.3, 1.0)), 0.14)
    f = gun.drawing((0, -4.4, -16.4), (1, 0, 0), (0, 1, 0), (0, 0, -1))
    gun.lamp(g, 'tail', f, [rect(-0.5, 0.5, 0.9, 2.4)])

    # The nose: a black emitter that the prongs' hub turns on. Its dish throws the orb.
    at = (0, cy, 0)
    g.add('nose', 'metal', loft((5.6, 2.6, -5.0, 2.6, 0.9), (8.6, 2.3, -4.0, 3.4, 0.9)), 0.12)
    g.add('nose', 'metal', revolve([(6.8, 1.6), (7.2, 2.5), (8.6, 2.7), (9.4, 2.7), (10.4, 2.3)], r(48, 12), at), 0.08)
    g.add('nose', 'steel', revolve([(10.2, 2.0), (10.3, 2.4), (10.7, 2.2), (10.7, 1.7), (9.6, 0.5)], r(48, 12), at), 0.05)
    g.detail('nose', 'violet', revolve, [(10.45, 1.58), (9.75, 0.7)], 48, at, 'z', False)
    for z in (7.7, 8.5): g.detail('nose', 'gap', revolve, [(z, 2.78), (z + 0.35, 2.78)], 48, at, 'z', False)

    # The prongs, like a tuning fork's: they sweep out from a hub and close in again round the hole. The
    # hub turns on the line through the hole, so everything here is even round that line.
    g.add('rotor', 'metal', revolve([(10.9, 1.7), (11.1, 2.9), (13.3, 2.9), (14.0, 2.3), (14.0, 1.6), (12.6, 0.6)], r(48, 14), at), 0.08)
    g.detail('rotor', 'gap', revolve, [(11.45, 2.92), (12.25, 2.92)], 48, at, 'z', False)
    g.detail('rotor', 'violet', revolve, [(11.65, 2.94), (12.05, 2.94)], 48, at, 'z', False)
    for s in (1, -1):
        path = [(11.4, 2.4, cy, 1.5, 1.7), (14.4, 5.8, cy, 2.0, 2.3), (17.6, 9.2, cy, 1.8, 2.6), (20.8, 11.0, cy, 1.45, 2.7), (24.5, 11.4, cy, 1.3, 2.8), (28.0, 10.6, cy, 1.15, 2.4),
                (31.6, 8.8, cy, 0.8, 1.6), (35.0, 6.4, cy, 0.12, 0.3)]
        g.add('rotor', 'alloy', gun.hard(rings([blade(z, x, y, w, h, s) for z, x, y, w, h in path]), 30), 0.14)
        # Its light: a line along the flat outside, in a dark groove, white-hot in its middle.
        if high:
            for material, half, lift in (('gap', 0.20, 0.02), ('violet', 0.11, 0.04), ('core', 0.045, 0.055)):
                g.detail('rotor', material, rings, [[(s * (x + 0.95 * w + lift), y + b * half * h, z) for b in (-1, 1)] + [(s * (x + 0.95 * w - 0.05), y + b * half * h, z) for b in (1, -1)] for z, x, y, w, h in path[1:4]])
            for a, b in zip(path[1:3], path[2:4]):
                for t in (0.1, 0.35, 0.6, 0.85): gun.light_at(g, (s * (a[1] + (b[1] - a[1]) * t + 0.95 * a[3] + 0.6), a[2] + (b[2] - a[2]) * t, a[0] + (b[0] - a[0]) * t))
        for z, wide in ((13.4, 0.16), (17.0, 0.16), (17.6, 0.16), (21.8, 0.16), (29.4, 0.5), (30.2, 0.12)):     # its joints
            g.detail('rotor', 'gap', prong_seam, path, z, wide, s)
        # A darker rail on the inside, from the hub to the emitter: it carries the current.
        inside = [(13.0, 2.2, cy, 0.8, 0.8), (16.4, 5.4, cy, 0.95, 0.85), (19.6, 8.2, cy, 0.85, 0.85), (23.6, 9.8, cy, 0.7, 0.85)]
        g.add('rotor', 'metal', rings([oval(z, s * x, y, w, h) for z, x, y, w, h in inside]), 0.08)
        # The emitter in its tip: a dark collar, two ceramic discs, a steel needle that points at the hole.
        inward = lambda *steps: revolve([(s * a, b) for a, b in steps][::-s], r(40, 10), (0, cy, cz), 'x')
        g.add('rotor', 'metal', inward((13.4, 1.3), (13.1, 1.9), (9.6, 1.9), (9.2, 1.5), (9.0, 0.8)), 0.08)
        g.add('rotor', 'ceramic', inward((9.3, 1.0), (9.1, 1.65), (8.7, 1.65), (8.5, 0.9)), 0.05)
        g.add('rotor', 'ceramic', inward((8.4, 0.9), (8.2, 1.35), (7.8, 1.35), (7.6, 0.8)), 0.05)
        g.add('rotor', 'steel', inward((8.8, 0.62), (7.2, 0.58), (TIP + 0.4, 0.22), (TIP, 0.03)), 0)
        f = gun.drawing((s * 13.4, cy, cz), (0, 0, 1), (0, 1, 0), (s, 0, 0))
        g.detail('rotor', 'steel', f.shapes, [circle(0, 0, 1.25, 32)], 0.02)
        gun.lamp(g, 'rotor', f, [circle(0, 0, 0.75, 24)], 0.05, 0.2)

    # The handles, where the Reaper's are: arms from the keel, a rubber post under each.
    for s in (1, -1):
        g.add('arms', 'metal', rings([[(s * x, y + dy, z + dz) for dy, dz in ((0.7, -w), (0.7, w), (-0.7, w), (-0.7, -w))]
                                      for x, y, z, w in ((2.6, -2.4, -5.6, 2.6), (6.5, 0.4, -4.6, 1.9), (11.0, 4.0, -3.4, 1.7), (13.6, 4.9, -3.0, 1.9))]), 0.12)
        g.add('arms', 'alloy', rings([[(s * x, y + dy, z + dz) for dy, dz in ((0.55, -w), (0.55, w), (-0.2, w), (-0.2, -w))]
                                        for x, y, z, w in ((5.4, 0.55, -4.9, 1.3), (8.0, 2.5, -4.2, 1.6), (11.2, 4.9, -3.4, 1.8))]), 0.12)
        f = gun.drawing((s * 8.0, 3.05, -4.2), (s * 3.2, 2.4, 0.8), (0, 0, 1), (0, 1, 0))     # on the plate's top: 4 long, 3.2 wide
        lines(g, 'arms', f, [[(-0.4, -1.2), (3.6, -1.35)], [(-0.4, 1.2), (3.6, 1.35)], [(3.0, -1.35), (3.0, 1.35)]], 0.15)
        g.detail('arms', 'black', f.shapes, [[(0.3, -0.75), (2.4, -0.8), (2.4, 0.8), (0.9, 0.75)]], 0.02)
        gun.lamp(g, 'arms', f, [[(0.45 + k * 0.75, -0.62), (0.98 + k * 0.75, -0.62), (1.18 + k * 0.75, 0.62), (0.65 + k * 0.75, 0.62)] for k in range(2)], 0.05, 0.07)
        f = gun.drawing((s * 5.4, 1.1, -4.9), (s * 2.6, 1.95, 0.7), (0, 0, 1), (0, 1, 0))
        lines(g, 'arms', f, [[(0.9, -1.15), (3.0, -1.2)], [(0.9, 1.15), (3.0, 1.2)]], 0.15)
        g.detail('arms', 'gap', f.shapes, [rect(1.2 + k * 0.5, 1.45 + k * 0.5, -0.7, 0.7) for k in range(3)], 0.02)
        g.add('arms', 'ceramic', rings([[(s * (13.7 + a * w), y, -3.0 + b * d) for a, b in ((1, .5), (.55, 1), (-.55, 1), (-1, .5), (-1, -.5), (-.55, -1), (.55, -1), (1, -.5))]
                                        for y, w, d in ((3.8, 2.0, 2.4), (5.4, 2.1, 2.6), (6.1, 1.6, 2.0))]), 0.12)
        f = gun.drawing((s * 13.7, 6.1, -3.0), (1, 0, 0), (0, 0, 1), (0, 1, 0))
        g.detail('arms', 'gap', f.shapes, [circle(0, 0.3, 1.05, 32)], 0.02)
        gun.lamp(g, 'arms', f, [circle(0, 0.3, 0.75, 24)], 0.05, 0.1)
        g.add('grips', 'rubber', revolve([(-8.4, 1.45), (-6.0, 1.7), (-2.0, 1.55), (1.8, 1.7), (4.0, 1.5)], r(32, 8), (s * 13.7, 0, -2.8), 'y'), 0)
        for k in range(9): g.detail('grips', 'gap', revolve, [(-7.4 + k * 1.15, 1.72), (-7.1 + k * 1.15, 1.72)], 32, (s * 13.7, 0, -2.8), 'y', False)
        g.add('grips', 'ceramic', revolve([(-9.9, 1.3), (-9.5, 1.95), (-8.3, 1.95), (-8.0, 1.5)], r(32, 8), (s * 13.7, 0, -2.8), 'y'), 0.10)

    canister(g, 'canister', 0.0)
    canister(g, 'spare', SPARE)
    return g


JOINTS = {'rotor': 'g0_bone35', 'canister': 'g1_bone44', 'spare': 'g2_bone47'}  # all other parts: g0_bone33
SHINE = {'keel': 15, 'cradle': 15, 'shells': 20, 'tail': 20, 'nose': 16, 'rotor': 20, 'arms': 17, 'canister': 14, 'spare': 14}
DETAIL = {'keel': 0.6, 'cradle': 1.0, 'shells': 1.1, 'tail': 1.0, 'nose': 1.0, 'rotor': 1.3, 'arms': 1.2, 'grips': 0.7, 'canister': 1.3, 'spare': 1.1}


def materials():
    return {'alloy': gun.polished('alloy', (0.022, 0.023, 0.030), (0.078, 0.080, 0.098), (0.50, 0.51, 0.58), (0.98, 0.98, 1.0), 0.80, 0.16, (0.22, 0.50, 0.34)),
            'lit': gun.lit('lit', (0.10, 0.02, 0.36), (0.42, 0.13, 1.0), (0.84, 0.68, 1.0)), 'core': sh_light('core', (0.86, 0.72, 1.0)),
            'ceramic': ceramic(), 'black': sh.flat('black', (0.016, 0.016, 0.020)),
            'gap': sh.flat('gap', (0.006, 0.006, 0.008)), 'lip': sh.flat('lip', (0.80, 0.81, 0.83)), 'rubber': sh.rubber(),
            'metal': clean_metal('metal', (0.022, 0.023, 0.028), (0.045, 0.047, 0.055), 0.26, (0.36, 0.37, 0.42)),
            'steel': clean_metal('steel', (0.30, 0.31, 0.33), (0.45, 0.46, 0.48), 0.24, (0.95, 0.96, 0.98)),
            'violet': light('violet', (0.42, 0.16, 1.0), 0.5)}


def sh_light(name, colour): return light(name, colour, 1.0)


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


gun.SHAPE_COLOURS.update({'alloy': (0.40, 0.41, 0.45), 'lit': (0.42, 0.16, 1.0), 'core': (0.9, 0.8, 1.0), 'ceramic': (0.62, 0.63, 0.65), 'violet': (0.42, 0.16, 1.0), 'black': (0.02, 0.02, 0.02)})

if __name__ == '__main__':
    # Third person: measured from the Reaper's two meshes.
    gun.make('psg', build, materials, 'tex_0D8F', JOINTS, SHINE, DETAIL, 0.0, 9.95, (29.0, -125.5, -12.0), 0.6, spare=('spare',), hidden=('spare',), fine=True,
             eye=(0.0, 21.2, -30.5), lamps=((0.45, 0.18, 1.0), 90.0))
