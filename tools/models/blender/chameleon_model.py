# The Chameleon's model, made from scratch in Blender (headless). make_chameleon.py runs this.
#
#   blender --background --factory-startup --python chameleon_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design, a skeleton stealth pistol: whoever holds it sees in X-ray, where a gun is a transparent
# shape without its texture. So the shape has to tell it from a Falcon: the silencer is an open
# six-sided cage round a thin tube, a tall split rail stands on the slide, a gap down its middle, and the
# slide is covered with scales that stand up, their free edges towards the player.
#
# How it is made: with gun_kit.py's steps. The silenced Falcon's skeleton animates it:
#   joint 33   the frame, and the silencer (its own group, g7)     joint 38   the magazine (g3)
#   joint 37   the slide                                           joint 41   the one in the left hand (g4)
import math
import os
import sys

from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import above, clean_metal, left, light, revolve, right
from gun_kit import bar, grip_ring, loft, place, plate, rib
from shredder_model import Face, Gun, make_object, rect, rings, screws, slab

BORE = -7.3            # the barrel's height
GUN_X = -1.61          # the middle of the Falcon, across
MUZZLE = 43.0          # make_chameleon.py moves the muzzle here
CAGE = (19.6, 41.6)    # the silencer's cage, from and to
# How the Falcon's magazine lies in the left hand, from how it lies in the gun (measured: the
# Falcon's mesh has the same magazine twice, joints 38 and 41).
SPARE = Matrix(((-0.26021, 0.8752, -0.40781, 33.98305), (0.62511, 0.4746, 0.61968, -11.28929), (0.73589, -0.09368, -0.67059, 29.91383), (0, 0, 0, 1)))


def scale(z, y, x, side, long, tall, lift):
    """One scale on the slide's side: a shield whose point, towards the player, stands off by `lift`."""
    s = side
    edge = [(z, y + tall * 0.42), (z - long * 0.55, y + tall * 0.5), (z - long, y), (z - long * 0.55, y - tall * 0.5), (z, y - tall * 0.42)]
    out = [(s * (x + lift * (z - pz) / long), py, pz) for pz, py in edge]
    n = len(out)
    verts = out + [(s * (x - 0.35), py, pz) for pz, py in edge] + [(s * (x + lift * 0.62 + 0.16), y, z - long * 0.55)]
    faces = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [(i, (i + 1) % n, 2 * n) for i in range(n)]
    return make_object(verts, faces, 25)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The slide: slim and dark, its flanks covered with rows of scales.
    slide = [(-3.0, 1.05, -8.6, -6.4, 0.4), (-1.6, 1.45, -9.0, -5.9, 0.5), (15.4, 1.45, -9.0, -5.9, 0.5), (18.2, 1.15, -9.6, -6.1, 0.4)]
    g.add('slide', 'metal', loft(*slide), 0.10)
    for s in (1, -1):
        for row, (y, count, start, tall) in enumerate(((-6.45, 7, 14.6, 1.45), (-7.45, 7, 13.4, 1.45), (-8.45, 7, 14.6, 1.45))):
            for k in range(count):
                colour = 'orange' if (k * 5 + row * 3 + (s < 0)) % 9 == 0 else ('scale', 'teal', 'lime')[(k + row) % 3]
                g.add('scales', colour, scale(start - k * 2.35, y, 1.42, s, 3.0, tall, 0.62 + 0.05 * k), 0.04)
    # The split rail: two low fins with a gap between them to sight through, stepped like a crest.
    fin = [(17.0, -6.2), (16.2, -5.3), (12.0, -4.9), (11.6, -5.2), (11.0, -5.2), (10.4, -4.7), (6.2, -4.3), (5.8, -4.6), (5.2, -4.6), (4.6, -4.05), (-0.6, -3.55), (-2.4, -4.6), (-2.6, -6.2)]
    for s in (1, -1):
        g.add('fins', 'metal', rings([[(s * (0.92 + e * 0.24 + 0.12 * (y + 6.2)), y, z) for z, y in fin] for e in (-1, 1)]), 0.06)
        for za, zb, ya, yb in ((15.8, 12.4, -5.45, -5.1), (10.2, 6.6, -4.9, -4.55), (4.3, -0.4, -4.3, -3.85)):      # its edges, in skin
            g.add('fins', 'scale' if za != 10.2 else 'teal', rings([[(s * (0.92 + dx + 0.12 * (y + dy + 6.2)), y + dy, z) for dx, dy in ((-0.34, -0.55), (0.40, -0.55), (0.40, 0.10), (-0.34, 0.10))] for z, y in ((za, ya), (zb, yb))]), 0.05)
    g.detail('slide', 'gap', loft, (-1.4, 0.62, -5.95, -5.86, 0.02), (15.2, 0.62, -5.95, -5.86, 0.02))
    for k in range(3): g.detail('slide', 'teal', above(0.3, -5.85, 0.6 + k * 5.0).shapes, [rect(0.0, 0.9, 0.05, 0.55)], 0.03)
    # The hammer and the slide's end, which faces the player: two lamps.
    g.add('slide', 'steel', slab([(-2.6, -8.6), (-2.6, -6.9), (-3.6, -6.4), (-4.4, -6.9), (-3.4, -8.4)], 0.32), 0.05)
    f = Face((-1.0, -8.5, -3.0), (1, 0, 0), (0, 1, 0))
    f.n = -f.n
    g.detail('slide', 'orange', f.shapes, [rect(0.15, 0.5, 1.2, 1.6), rect(1.5, 1.85, 1.2, 1.6)], 0.03)

    # The frame: thin rails under the slide, a guard that curls up at its front like a tail.
    frame = [(-4.4, 0.9, -10.4, -8.9, 0.3), (-2.8, 1.45, -11.2, -8.8, 0.4), (3.0, 1.45, -11.6, -8.8, 0.4), (6.0, 1.25, -10.4, -8.8, 0.35), (17.6, 1.05, -10.3, -8.9, 0.35)]
    g.add('frame', 'metal', loft(*frame), 0.12)
    for side in (left, right):
        f = side(1.12, -10.1, 16.8 if side is left else 7.2)
        g.detail('frame', 'gap', f.shapes, [[(0.4 + k * 1.9, 0.2), (1.5 + k * 1.9, 0.2), (1.9 + k * 1.9, 0.95), (0.8 + k * 1.9, 0.95)] for k in range(5)], 0.12)
        screws(g, 'frame', side(1.45, -10.9, 2.0 if side is left else -2.0), [(0.8, 0.8), (3.4, 0.8)], 0.22)
    curl = [(1.8, -12.6, 0.4, 0.9), (4.6, -13.6, 0.1, 1), (8.2, -13.9, 0, 1), (11.0, -13.2, -0.4, 0.9), (12.5, -11.6, -1, 0.3), (12.3, -10.2, -1, -0.2), (12.0, -9.6, -1, -0.2)]
    g.add('guard', 'steel', bar(curl, 0.55, 0.26), 0.07)
    tail = [(11.6, -13.0, -0.4, 0.9), (13.8, -13.6, 0.2, 1), (15.4, -12.8, 0.9, 0.5), (15.3, -11.6, 0.9, -0.5), (14.3, -11.3, 0.1, -1), (13.8, -12.0, -1, 0)]
    g.add('guard', 'teal', bar(tail, 0.42, 0.22), 0.06)
    g.add('guard', 'steel', bar([(5.8, -10.2, 1, 0), (5.9, -11.6, 1, 0.1), (6.6, -12.9, 1, 0.35)], 0.27, 0.26), 0.05)

    # The grip: rubber, with two open slots through which the magazine shows, scales on its back.
    path = [(1.0, -10.6, 3.2, 1.3, 0.0), (0.4, -13.0, 2.6, 1.25, 0.05), (-0.6, -16.4, 2.5, 1.3, 0.1), (-1.3, -19.4, 2.7, 1.35, 0.1)]
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in path]), 0.18)
    for k in range(5):
        z, y = -2.35 - k * 0.42, -12.2 - k * 1.45
        g.add('grip', ('scale', 'teal')[k % 2], rings([[(sx * w, y + dy, z + dz) for sx, w in ((1, 0.8), (-1, 0.8))] + [(sx * 0.45, y + dy - 1.5, z + dz * 0.2 - 0.32) for sx in (-1, 1)] for dy, dz in ((0.0, 0.5), (0.0, -0.05))]), 0.05)
    for side in (left, right):
        f = side(1.32, -18.4, 1.8 if side is left else -2.2)
        lean = -1 if side is right else 1
        g.detail('grip', 'gap', f.shapes, [[(1.4 + k * 1.3, 0.6), (2.1 + k * 1.3, 0.6), (2.1 + k * 1.3 - lean * 1.5, 6.0), (1.4 + k * 1.3 - lean * 1.5, 6.0)] for k in range(2)], 0.05)

    # The magazine, in the gun and in the left hand.
    for part in ('mag', 'spare'):
        before = len(g.pieces)
        g.add(part, 'metal', rings([[(sx * 0.6, y, z + dz) for sx, dz in ((1, 1.75), (1, -1.75), (-1, -1.75), (-1, 1.75))] for y, z in ((-8.6, 2.2), (-19.2, -1.2))]), 0.08)
        g.add(part, 'metal', rings([[(sx * 1.2, y, z + dz) for sx, dz in ((1, 2.6), (1, -2.7), (-1, -2.7), (-1, 2.6))] for y, z in ((-19.0, -1.2), (-20.5, -1.55))]), 0.12)
        for side in (left, right):
            f = side(0.6, -17.6, 0.6 if side is left else -1.6)
            g.detail(part, 'orange', f.shapes, [rect(0.7, 1.4, 1.0 + k * 1.6, 1.8 + k * 1.6) for k in range(4)], 0.03)
        if part == 'spare':
            for _, _, o in g.pieces[before:]: place(o, SPARE, GUN_X)

    # The silencer: a collar, six bars at the corners of a hexagon held by four rims, and the thin
    # tube inside. The tube runs back into the slide: it is the barrel one sees when the slide goes back.
    mid = (0, BORE)
    z0, z1 = CAGE
    g.add('tube', 'steel', revolve([(8.0, 0.95), (MUZZLE - 0.6, 0.95)], r(32, 8), (0, BORE, 0), 'z', False), 0)
    g.add('tube', 'metal', revolve([(17.8, 1.0), (18.2, 1.55), (19.6, 1.55), (20.0, 1.0)], r(36, 6), (0, BORE, 0)), 0.07)
    # The tube wears the skin in bands, with dark slots between them.
    for k in range(6):
        z = 20.7 + k * 3.45
        g.add('tube', ('teal', 'scale', 'lime')[k % 3] if k != 4 else 'orange', revolve([(z, 1.0), (z + 0.25, 1.22), (z + 2.1, 1.22), (z + 2.35, 1.0)], r(32, 6), (0, BORE, 0), 'z', False), 0.05)
        g.detail('tube', 'gap', revolve, [(z + 2.55, 0.97), (z + 3.2, 0.97)], 32, (0, BORE, 0), 'z', False)
    hexagon = lambda rad, z: [(rad * math.sin(math.radians(60 * k + 30)), BORE + rad * math.cos(math.radians(60 * k + 30)), z) for k in range(6)]
    for k in range(4):
        z = z0 + (z1 - z0) * k / 3
        big = 2.45 + 0.12 * math.sin(k)
        for i in range(6):     # a rim, side by side, so its middle stays open
            a, b = hexagon(big, z)[i], hexagon(big, z)[(i + 1) % 6]
            c, d = hexagon(big - 0.5, z)[i], hexagon(big - 0.5, z)[(i + 1) % 6]
            g.add('cage', 'metal', rings([[(p[0], p[1], z + e) for p in (a, b, d, c)] for e in (-0.42, 0.42)]), 0.05)
    for i in range(6):
        a = 60 * i + 30
        g.add('cage', 'steel', rib([(z0 - 0.4, 2.35, 0.26, 0.24), ((z0 + z1) / 2, 2.4, 0.24, 0.24), (z1 + 0.4, 2.35, 0.26, 0.24)], a, mid, 2, 0), 0.04)
    g.add('cage', 'metal', plate(0, 360, [(z1 + 0.2, 1.0), (z1 + 0.2, 2.2), (MUZZLE - 0.2, 1.75), (MUZZLE, 1.45), (MUZZLE, 1.0)], r(6, 6), mid), 0.07)
    # Struts from the tube to the rims, so nothing floats.
    for k in range(4):
        z = z0 + (z1 - z0) * k / 3
        for a in (30, 150, 270):
            s, c = math.sin(math.radians(a)), math.cos(math.radians(a))
            g.add('cage', 'steel', rings([[(s * q + c * w, BORE + c * q - s * w, z + h) for w, h in ((-0.15, -0.2), (0.15, -0.2), (0.15, 0.2), (-0.15, 0.2))] for q in (0.85, 2.1)]), 0)
    return g


# Groups: 0 the gun, 1 the magazine, 2 the one in the left hand, 3 the Falcon's scope (never shown for
# this gun), 4 the silencer.
JOINTS = {'slide': 'g0_bone37', 'scales': 'g0_bone37', 'fins': 'g0_bone37', 'mag': 'g1_bone38', 'spare': 'g2_bone41', 'tube': 'g4_bone33', 'cage': 'g4_bone33'}
SHINE = {'slide': 14, 'scales': 16, 'fins': 16, 'frame': 14, 'guard': 22, 'mag': 14, 'spare': 14, 'tube': 28, 'cage': 18}
DETAIL = {'slide': 0.9, 'scales': 1.3, 'fins': 1.4, 'frame': 0.9, 'guard': 0.8, 'grip': 0.9, 'mag': 1.0, 'spare': 1.2, 'tube': 0.6, 'cage': 0.8}


def skin(name, colour, bright):
    """A chameleon's skin: small round grains, bright on their tops, dark between them; paler on the
    scale's raised edge."""
    n = sh.Nodes(name)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.18)
    grains = n('TexVoronoi', {'Vector': pos, 'Scale': 3.4})
    c = n.mix(n.ramp(grains, 0.55, 0.10), tuple(v * 0.40 for v in colour), colour)
    c = n.mix(n.math('MULTIPLY', n.ramp(broad, 0.40, 0.65), 0.7), c, bright)
    c = n.mix(n.math('MULTIPLY', edge, 0.75), c, tuple(min(1.0, v * 1.5 + 0.10) for v in bright))
    c = n.mix(n.math('MULTIPLY', dirt, 0.80), c, tuple(v * 0.10 for v in colour))
    bump = n('Bump', {'Height': n.ramp(grains, 0.6, 0.1), 'Strength': 0.45, 'Distance': 0.05})
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.38, 'Normal': bump}))


def materials():
    return {'scale': skin('scale', (0.03, 0.26, 0.05), (0.08, 0.46, 0.09)), 'teal': skin('teal', (0.01, 0.22, 0.20), (0.03, 0.42, 0.36)),
            'lime': skin('lime', (0.14, 0.32, 0.02), (0.30, 0.56, 0.05)), 'orange': skin('orange', (0.55, 0.13, 0.01), (0.85, 0.27, 0.03)),
            'gap': sh.flat('gap', (0.006, 0.008, 0.008)), 'rubber': sh.rubber(),
            'metal': clean_metal('metal', (0.016, 0.021, 0.021), (0.034, 0.042, 0.041), 0.26, (0.28, 0.33, 0.32)),
            'steel': clean_metal('steel', (0.15, 0.175, 0.17), (0.27, 0.30, 0.29), 0.24, (0.82, 0.90, 0.88))}


gun.SHAPE_COLOURS.update({'scale': (0.05, 0.4, 0.08), 'teal': (0.02, 0.35, 0.3), 'lime': (0.25, 0.5, 0.04), 'orange': (0.8, 0.22, 0.02)})
if __name__ == '__main__':
    gun.make('chameleon', build, materials, 'tex_0D0B', JOINTS, SHINE, DETAIL, GUN_X, 10.0, (82.0, -5.0, 102.0), 0.6, spare=('spare',))
