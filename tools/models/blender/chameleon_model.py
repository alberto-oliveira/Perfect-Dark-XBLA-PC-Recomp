# The Chameleon's model, made from scratch in Blender (headless). make_chameleon.py runs this.
#
#   blender --background --factory-startup --python chameleon_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a Skedar pistol, the Mauler's small sister. Dark slate with long flat facets, a slide armoured
# with overlapping plates of dark green metal, two swept blades at its back (they are the rear sight), a
# hooked heel, and a long angular silencer. Whoever holds it sees in X-ray, where a gun is a
# transparent shape without its texture: the blades, the raised plates and the silencer tell it from a
# Falcon there.
#
# How it is made: with gun_kit.py's steps. The silenced Falcon's skeleton animates it:
#   joint 33   the frame, and the silencer (its own group, g7)     joint 38   the magazine (g3)
#   joint 37   the slide                                           joint 41   the one in the left hand (g4)
import os
import sys

from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import clean_metal, left, revolve, right
from gun_kit import bar, border, circuit, grip_ring, hard, inlay, lines, loft, place
from shredder_model import Face, Gun, make_object, rect, rings, screws, slab

BORE = -7.3            # the barrel's height
GUN_X = -1.61          # the middle of the Falcon, across
MUZZLE = 43.0          # make_chameleon.py moves the muzzle here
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

    # The slide: slim and dark, its flanks covered with rows of plates in two greens.
    slide = [(-3.0, 1.05, -8.6, -6.4, 0.4), (-1.6, 1.45, -9.0, -5.8, 0.6), (15.4, 1.45, -9.0, -5.8, 0.6), (18.2, 1.15, -9.6, -6.1, 0.5)]
    g.add('slide', 'metal', hard(loft(*slide)), 0.10)
    for s in (1, -1):
        for row, (y, count, start, tall) in enumerate(((-6.45, 7, 14.6, 1.45), (-7.45, 7, 13.4, 1.45), (-8.45, 7, 14.6, 1.45))):
            for k in range(count):
                g.add('scales', 'green2' if (k + row) % 3 == 0 else 'scale', scale(start - k * 2.35, y, 1.42, s, 3.0, tall, 0.50 + 0.03 * k), 0.05)
    # On top: a low ridge with a groove to sight along, and at the back the two blades, swept back.
    for s in (1, -1):
        g.add('fins', 'metal', rings([[(s * a, y, z) for a, y in ((0.42, -5.95), (1.15, -5.95), (0.95, h), (0.42, h))] for z, h in ((16.8, -5.7), (14.8, -5.15), (4.6, -5.0))]), 0.06)
        blade = [(5.6, -5.9), (4.2, -4.9), (-0.6, -3.95), (-4.6, -3.35), (-3.1, -4.7), (-2.6, -5.9)]
        g.add('fins', 'slate', rings([[(s * (x + 0.16 * (y + 5.9)), y, z) for z, y in blade] for x in (0.72, 1.28)]), 0.07)
        inlay(g, 'fins', gun.on_side(s, 1.62), [(3.2, -5.3), (2.4, -4.95), (-1.6, -4.4), (-1.2, -4.95)], 3, 0.08, 0.18, 0.06)
    top = gun.on_top(-5.8)
    for s in (1, -1): lines(g, 'slide', gun.flank(s, slide[2], slide[3]), [[(15.7, -8.4), (17.9, -8.7)], [(15.7, -7.6), (17.9, -7.8)], [(15.7, -6.8), (17.9, -6.95)]], 0.12)
    g.detail('slide', 'gap', top.shapes, [rect(-1.2, 15.0, -0.4, 0.4)], 0.02)
    g.detail('slide', 'lamp', top.shapes, [rect(0.6 + k * 5.0, 1.5 + k * 5.0, -0.2, 0.2) for k in range(3)], 0.04)
    # The hammer and the slide's end, which faces the player: two lamps.
    g.add('slide', 'metal', slab([(-2.6, -8.6), (-2.6, -6.9), (-3.6, -6.4), (-4.4, -6.9), (-3.4, -8.4)], 0.32), 0.05)
    f = gun.between((0, -6.9, -4.4), (0, -8.4, -3.4), (1, 0, 0), (0, -1, -1))       # ribs on the hammer
    lines(g, 'slide', f, [[(z, -0.2), (z, 0.2)] for z in (-4.2, -3.95, -3.7)], 0.1)
    f = Face((-1.0, -8.5, -3.0), (1, 0, 0), (0, 1, 0))
    f.n = -f.n
    g.detail('slide', 'lamp', f.shapes, [rect(0.15, 0.5, 1.2, 1.6), rect(1.5, 1.85, 1.2, 1.6)], 0.03)

    # The frame: a rail under the slide that ends in a point under the silencer, and an angular guard.
    frame = [(-4.4, 0.9, -10.4, -8.9, 0.3), (-2.8, 1.45, -11.2, -8.8, 0.5), (3.0, 1.5, -11.6, -8.8, 0.5), (6.4, 1.35, -10.9, -8.8, 0.45), (15.0, 1.25, -11.0, -8.9, 0.45), (20.6, 0.35, -9.9, -9.3, 0.15)]
    g.add('frame', 'slate', hard(loft(*frame)), 0.12)
    for s in (1, -1):
        f = gun.flank(s, frame[3], frame[4])
        inlay(g, 'frame', f, [(7.6, -10.35), (13.4, -10.35), (14.2, -9.55), (8.4, -9.55)], 5, 0.09, 0.2, 0.07)
        lines(g, 'frame', gun.flank(s, frame[4], frame[5]), [[(15.4, -10.1), (18.6, -9.75)], [(15.4, -9.7), (19.4, -9.5)]], 0.12)
        lines(g, 'frame', gun.flank(s, frame[2], frame[3]), [[(3.4, -10.2), (6.0, -10.0)], [(3.4, -9.7), (6.0, -9.55)]], 0.12)
        lines(g, 'frame', gun.flank(s, frame[1], frame[2]), [[(-2.3, -10.55), (0.6, -10.55), (1.0, -10.9), (2.7, -10.9)], [(-2.3, -9.45), (2.7, -9.45)]], 0.14)
        screws(g, 'frame', gun.on_side(s, 1.5), [(1.2, -10.0), (-1.6, -10.0)], 0.22)
        lines(g, 'frame', gun.flank(s, frame[0], frame[1]), [[(-4.1, -9.85), (-3.0, -9.95)], [(-4.1, -9.45), (-3.0, -9.45)]], 0.14)
    # Its back end is what the player sees best: chevrons on top, and a framed panel facing the player.
    for z in (-4.05, -3.65, -3.25): lines(g, 'frame', gun.crown(frame[0], frame[1]), [[(z, -0.5), (z + 0.25, 0.0)], [(z + 0.25, 0.0), (z, 0.5)]], 0.13)
    f = gun.drawing((0, 0, -4.4), (1, 0, 0), (0, 1, 0), (0, 0, -1))
    border(g, 'frame', f, [(-0.55, -10.4), (0.55, -10.4), (0.88, -10.1), (0.88, -9.2), (0.55, -8.92), (-0.55, -8.92), (-0.88, -9.2), (-0.88, -10.1)], 0.16, 0.1)
    inlay(g, 'frame', f, [(-0.5, -9.95), (0.5, -9.95), (0.5, -9.4), (-0.5, -9.4)], 3, 0.07, 0.16, 0.05)
    guard = [(1.8, -12.6, 0.4, 0.9), (4.6, -13.7, 0.1, 1), (9.4, -13.7, -0.1, 1), (12.4, -10.6, -0.9, 0.6)]
    g.add('guard', 'metal', bar(guard, 0.6, 0.28), 0.08)
    g.add('guard', 'steel', bar([(5.8, -10.2, 1, 0), (5.9, -11.6, 1, 0.1), (6.6, -12.9, 1, 0.35)], 0.27, 0.26), 0.05)

    # The grip: rubber between slate plates, with a hooked heel.
    path = [(1.0, -10.6, 3.2, 1.3, 0.0), (0.4, -13.0, 2.6, 1.25, 0.05), (-0.6, -16.4, 2.5, 1.3, 0.1), (-1.3, -19.4, 2.7, 1.35, 0.1)]
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in path]), 0.18)
    g.add('heel', 'slate', rings([[(sx * w, y, z) for sx, w, y, z in ((1, w, y0, z0), (1, w, y1, z1), (-1, w, y1, z1), (-1, w, y0, z0))]
                                  for w, y0, z0, y1, z1 in ((0.95, -12.0, -1.9, -11.4, -3.0), (1.05, -16.4, -2.9, -15.9, -4.0), (0.95, -18.9, -3.6, -18.3, -5.4), (0.3, -20.6, -5.7, -20.2, -6.6))]), 0.12)
    for s in (1, -1):
        panel = [(2.6, -12.2), (1.5, -18.4), (-2.6, -18.6), (-2.0, -14.0), (-0.6, -12.2)]
        g.add('heel', 'slate', gun.facet(s, panel, 1.1, 1.62, 0.78), 0.08)
        border(g, 'heel', gun.on_side(s, 1.62), gun.facet_face(panel, 0.78), 0.2, 0.12)
        inlay(g, 'heel', gun.on_side(s, 1.62), [(0.9, -14.0), (0.35, -17.0), (-1.3, -17.1), (-0.7, -14.5)], 4, 0.09, 0.22, 0.07)

    # The magazine, in the gun and in the left hand.
    for part in ('mag', 'spare'):
        before = len(g.pieces)
        g.add(part, 'metal', rings([[(sx * 0.6, y, z + dz) for sx, dz in ((1, 1.75), (1, -1.75), (-1, -1.75), (-1, 1.75))] for y, z in ((-8.6, 2.2), (-19.2, -1.2))]), 0.08)
        g.add(part, 'metal', rings([[(sx * 1.2, y, z + dz) for sx, dz in ((1, 2.6), (1, -2.7), (-1, -2.7), (-1, 2.6))] for y, z in ((-19.0, -1.2), (-20.5, -1.55))]), 0.12)
        for side in (left, right):
            f = side(0.6, -17.6, 0.6 if side is left else -1.6)
            g.detail(part, 'lamp', f.shapes, [rect(0.7, 1.4, 1.0 + k * 1.6, 1.8 + k * 1.6) for k in range(4)], 0.03)
        if part == 'spare':
            for _, _, o in g.pieces[before:]: place(o, SPARE, GUN_X)

    # The silencer: a plain long body with flat facets, thicker behind, its front cut slanting. The
    # barrel runs back into the slide: one sees it when the slide goes back.
    g.add('tube', 'steel', revolve([(8.0, 0.95), (20.0, 0.95)], r(32, 8), (0, BORE, 0), 'z', False), 0)
    can = lambda z, w, up, down, cut, lean=0.0: (z, w, BORE - down, BORE + up, cut, lean)
    body = [can(18.4, 1.25, 1.15, 1.25, 0.5), can(19.4, 1.95, 1.75, 2.0, 0.85), can(26.0, 1.95, 1.75, 2.0, 0.85), can(27.0, 1.70, 1.55, 1.75, 0.75), can(39.4, 1.55, 1.45, 1.6, 0.7, 0.8), can(41.4, 1.2, 1.15, 1.2, 0.55, 0.8)]
    g.add('silencer', 'slate', hard(loft(*body)), 0.12)
    for z in (20.3, 38.4): g.detail('silencer', 'gap', gun.seam, body, z, 0.2)
    for s in (1, -1):
        f = gun.flank(s, body[1], body[2])
        inlay(g, 'silencer', f, [(21.2, BORE - 0.62), (24.6, BORE - 0.62), (25.3, BORE + 0.48), (21.9, BORE + 0.48)], 4, 0.10, 0.22, 0.08)
        lines(g, 'silencer', f, [[(20.8, BORE - 1.0), (25.6, BORE - 1.0)], [(20.8, BORE + 0.78), (25.6, BORE + 0.78)]], 0.12)
        circuit(g, 'silencer', gun.flank(s, body[3], body[4]), 28.0, 37.2, BORE - 0.6, 0.46, 2, 1, 0.14, 0.17)
        # The slopes above, which the player sees: long lines that bend, and dark vents between them.
        lines(g, 'silencer', gun.corner(s, body[1], body[2]), [[(20.8, 0.35), (23.0, 0.35), (23.4, 0.75), (25.6, 0.75)], [(20.8, 0.75), (22.6, 0.75)]], 0.12)
        f = gun.corner(s, body[3], body[4])
        lines(g, 'silencer', f, [[(27.6, 0.2), (37.8, 0.2)], [(27.6, 0.86), (30.4, 0.86), (30.7, 0.62), (37.8, 0.62)]], 0.12)
    # Its top: two long plates like the slide's, each with a line round it.
    for z0, z1, y in ((25.6, 20.6, 1.75), (37.4, 28.8, 1.50)):
        cap = [(z1 - 0.8, 0.35, BORE + y - 0.3, BORE + y + 0.42, 0.15), (z1 + 0.6, 0.85, BORE + y - 0.3, BORE + y + 0.38, 0.25), (z0, 0.6, BORE + y - 0.3, BORE + y + 0.08, 0.1)]
        g.add('silencer', 'metal', hard(loft(*cap)), 0.07)
        f = gun.crown(cap[1], cap[2])
        if z0 < 30: inlay(g, 'silencer', f, [(z1 + 0.9, -0.38), (z0 - 0.5, -0.3), (z0 - 0.5, 0.3), (z1 + 0.9, 0.38)], 4, 0.09, 0.22, 0.07)
        else:
            for x in (0.3, -0.3): lines(g, 'silencer', f, [[(z1 + 0.8, x * 1.4), (z0 - 0.4, x)]], 0.12)
            g.detail('silencer', 'gap', f.shapes, [rect(z1 + 1.6 + k * 1.3, z1 + 2.4 + k * 1.3, -0.14, 0.14) for k in range(5)], 0.02)
    g.add('silencer', 'metal', revolve([(41.0, 1.05), (41.6, 1.2), (MUZZLE - 0.3, 1.1), (MUZZLE, 0.95), (MUZZLE, 0.62), (MUZZLE - 1.2, 0.55)], r(40, 10), (0, BORE + 0.0, 0)), 0.06)
    return g


# Groups: 0 the gun, 1 the magazine, 2 the one in the left hand, 3 the Falcon's scope (never shown for
# this gun), 4 the silencer.
JOINTS = {'slide': 'g0_bone37', 'scales': 'g0_bone37', 'fins': 'g0_bone37', 'mag': 'g1_bone38', 'spare': 'g2_bone41', 'tube': 'g4_bone33', 'silencer': 'g4_bone33'}
SHINE = {'slide': 18, 'scales': 20, 'fins': 18, 'frame': 18, 'guard': 20, 'heel': 18, 'mag': 14, 'spare': 14, 'tube': 28, 'silencer': 20}
DETAIL = {'slide': 0.9, 'scales': 1.15, 'fins': 1.4, 'frame': 1.5, 'guard': 0.7, 'grip': 0.8, 'heel': 1.0, 'mag': 0.9, 'spare': 1.1, 'tube': 0.5, 'silencer': 1.2}


def materials():
    m = gun.skedar_materials()
    m['scale'] = clean_metal('scale', (0.007, 0.030, 0.011), (0.018, 0.064, 0.022), 0.24, (0.22, 0.38, 0.22))
    m['green2'] = clean_metal('green2', (0.016, 0.038, 0.005), (0.036, 0.078, 0.011), 0.24, (0.28, 0.42, 0.15))
    return m


gun.SHAPE_COLOURS.update({'scale': (0.03, 0.16, 0.05), 'green2': (0.09, 0.19, 0.03)})
if __name__ == '__main__':
    gun.make('chameleon', build, materials, 'tex_0D0B', JOINTS, SHINE, DETAIL, GUN_X, 10.0, (82.0, -5.0, 102.0), 0.6, spare=('spare',), fine=True)
