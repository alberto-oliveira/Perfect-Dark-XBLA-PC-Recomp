# The Phantom's model, made from scratch in Blender (headless). make_phantom.py runs this.
#
#   blender --background --factory-startup --python phantom_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a Skedar launcher that holds a soul. Dark slate armour with long flat facets, green panels let
# into it, and a mouth of four metal blades, like the Reaper's claws. Bone is only where the soul is:
# the ribs that close over the open chamber, and the small cage of its capsule. The light in the
# chamber and in the mouth is not painted: the game code draws it while the gun is loaded
# (pd_phantom.h, "The capsule"), so an empty Phantom is dark.
#
# How it is made: with gun_kit.py's steps. The Rocket Launcher's skeleton animates it:
#   joint 33       the gun's body
#   joints 34, 36  the chamber's two sides, left and right, which turn in the reload
#   joint 37       the capsule, as the left hand holds it (the launcher's rocket)
import math
import os
import sys

from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import bar, border, circuit, facet, grip_ring, hard, inlay, lines, loft, plate, rib
from shredder_model import Face, Gun, rings

AXIS = 3.25                    # the height of the barrel and of the capsule in the chamber
MID = (0.0, AXIS)
GUN_X = 8.7                    # the middle of the launcher's body, across
CHAMBER = (13.0, 32.6)         # from and to
CAPSULE = (29.4, AXIS, 23.1)   # its middle in the hand; pd_phantom.h kCapsuleMiddle is this + GUN_X

def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The back: a slate body, narrow at the shoulder, with two armour plates on each flank.
    back = [(-7.0, 1.8, -0.8, 4.6, 0.8), (-5.0, 3.3, -2.8, 6.8, 1.7), (1.5, 4.3, -4.8, 8.6, 2.5), (8.0, 4.6, -4.6, 8.4, 2.5), (13.0, 4.6, -3.6, 7.4, 2.1)]
    g.add('back', 'metal', hard(loft(*back)), 0.18)
    g.detail('back', 'gap', gun.seam, back, 11.8)
    upper, lower = [(-8.0, 4.0), (-3.0, 6.5), (12.6, 6.2), (14.6, 3.2), (-2.0, 2.6)], [(-5.0, 1.0), (-0.5, 2.3), (15.6, 2.5), (13.0, -3.0), (4.0, -4.0)]
    for s in (1, -1):
        g.add('plates', 'slate', facet(s, upper, 3.0, 5.2, 0.82, (0.3, 0.0)), 0.14)
        g.add('plates', 'slate', facet(s, lower, 3.2, 5.4, 0.82), 0.14)
        f = gun.on_side(s, 5.2)
        border(g, 'plates', f, gun.facet_face(upper, 0.82, (0.3, 0.0)), 0.28)
        inlay(g, 'plates', f, [(-2.0, 3.9), (-0.2, 5.3), (5.4, 5.3), (4.2, 3.9)], 4)
        circuit(g, 'plates', f, 6.4, 11.4, 3.95, 0.62, 2, 1, dots=0.2)
        f = gun.on_side(s, 5.4)
        border(g, 'plates', f, gun.facet_face(lower, 0.82), 0.28)
        inlay(g, 'plates', f, [(6.2, 0.9), (12.6, 0.9), (11.0, -1.8), (7.4, -2.0)], 4)
        circuit(g, 'plates', f, -1.2, 4.8, -0.8, 0.62, 3, 1, dots=0.2)
        # The slopes between these plates and the ridge, under the player's eyes.
        circuit(g, 'back', gun.corner(s, back[2], back[3]), 1.8, 7.2, 0.5, 0.62, 3, 1, dots=0.2)
        lines(g, 'back', gun.corner(s, back[1], back[2]), [[(-4.4, 0.6 + k * 0.62), (-1.6 - k * 0.6, 0.6 + k * 0.62), (-1.0 - k * 0.6, 1.2 + k * 0.62), (1.2, 1.2 + k * 0.62)] for k in range(2)])
    # The ridge on top: three low plates, each over the next, with chevrons of green (the first: lamps).
    for k, (za, zb) in enumerate(((-5.6, 1.4), (0.2, 7.4), (6.2, 13.4))):
        base, w = (6.3, 8.1, 7.6)[k], (1.7, 2.1, 2.2)[k]
        crest = [(za - 1.4, 0.3, base - 0.6, base + 0.7, 0.12), (za + 1.2, w, base - 0.8, base + 1.25, 0.7), (zb, w * 0.8, base - 0.8, base + (1.7, 0.6, 0.5)[k], 0.5)]
        g.add('ridge', 'slate', hard(loft(*crest)), 0.12)
        f = gun.crown(crest[1], crest[2])
        for s in (1, -1):
            if k == 0: g.detail('ridge', 'lamp', f.shapes, [[(za + 2.4, s * 0.22), (za + 4.2, s * 0.22), (za + 3.8, s * 0.55), (za + 2.8, s * 0.55)]], 0.04)
            else:
                for m in range(3): inlay(g, 'ridge', f, [(za + 2.6 + m * 1.35, s * 0.22), (za + 3.3 + m * 1.35, s * 0.22), (za + 2.9 + m * 1.35, s * 1.0), (za + 2.2 + m * 1.35, s * 1.0)], 1, 0.09, high=0.07)
            f2 = gun.corner(s, crest[1], crest[2])
            lines(g, 'ridge', f2, [[(za + 1.5, 0.4), (zb - 0.9, 0.35)]], 0.16)
    # The shoulder's end plate, which the player sees: a dark hollow with two lamps.
    f = Face((-1.6, -0.6, -7.0), (1, 0, 0), (0, 1, 0))
    f.n = -f.n
    g.detail('back', 'gap', f.shapes, [[(0.5, 0.6), (2.7, 0.6), (3.0, 3.4), (1.6, 4.6), (0.2, 3.4)]], 0.05)
    g.detail('back', 'lamp', f.shapes, [[(0.8, 2.2), (1.3, 1.9), (1.3, 3.1), (0.8, 3.3)], [(2.4, 2.2), (1.9, 1.9), (1.9, 3.1), (2.4, 3.3)]], 0.08)

    # The chamber's bed: an open trough of dark metal with steel ends, open above.
    z0, z1 = CHAMBER
    g.add('bed', 'metal', plate(96, 264, [(z0 - 0.4, 3.55), (z1 + 0.4, 3.55), (z1 + 0.4, 4.15), (z0 - 0.4, 4.15)], r(32, 7), MID), 0.10)
    for z in (z0 - 0.8, z1 - 0.2):
        g.add('bed', 'steel', plate(82, 278, [(z, 3.2), (z + 1.2, 3.2), (z + 1.2, 4.75), (z, 4.75)], r(40, 9), MID), 0.10)
    for k in range(9): g.detail('bed', 'gap', plate, 100, 260, [(z0 + 1.6 + k * 2.05, 3.53), (z0 + 2.3 + k * 2.05, 3.53), (z0 + 2.3 + k * 2.05, 3.56), (z0 + 1.6 + k * 2.05, 3.56)], 24, MID)
    # Its two sides: a ribcage over the capsule. Each turns about the capsule's axis (in the game's
    # hands: 45 degrees up from here when shut, so the ribs' tips meet on top, and 45 down when open),
    # so it is modelled round that axis, from 45 to 135 degrees, outside the bed.
    for part, s in (('jaw_left', 1), ('jaw_right', -1)):
        turn = lambda a, b: (a, b) if s > 0 else (360 - b, 360 - a)
        g.add(part, 'slate', plate(*turn(121, 135), [(z0 + 0.4, 4.4), (z1 - 0.4, 4.4), (z1 - 0.4, 5.2), (z0 + 0.4, 5.2)], r(8, 2), MID), 0.14)
        for z in (z0 + 0.4, z1 - 1.5): g.add(part, 'steel', plate(*turn(60, 126), [(z, 4.4), (z + 1.1, 4.4), (z + 1.1, 5.0), (z, 5.0)], r(24, 5), MID), 0.08)
        for k in range(5):      # the ribs: they thin out to their tips and lean forward
            z, out = z0 + 3.6 + k * 2.75, []
            for i in range(r(24, 6) + 1):
                t = i / r(24, 6)
                a = math.radians((126 - 84 * t) * s)
                w, h, lean = 0.62 * (1 - 0.72 * t), 0.34 * (1 - 0.5 * t), 1.5 * t * t
                rad = 4.72 + 0.35 * math.sin(math.pi * t) - 0.25 * t
                out.append([((rad + dr) * math.sin(a), AXIS + (rad + dr) * math.cos(a), z + lean + dz) for dr, dz in ((-h, -w * 0.6), (-h, w * 0.6), (0, w), (h, w * 0.6), (h, -w * 0.6), (0, -w))])
            g.add(part, 'bone', rings(out), 0.07)

    # The mouth: a steel hoop, a barrel with a plain bore, and four blades round it that reach past
    # its end and bend in: one above, one below (it runs back under the chamber), one on each side.
    g.add('hoops', 'steel', plate(0, 360, [(32.4, 3.7), (34.0, 3.9), (34.0, 4.8), (32.4, 4.7)], r(64, 14), MID), 0.10)
    g.add('barrel', 'metal', plate(0, 360, [(33.8, 2.6), (33.8, 3.9), (43.6, 3.5), (44.6, 3.1), (44.6, 2.4), (36.0, 2.2)], 8, MID), 0.12)
    for z in (37.2, 40.6): g.detail('barrel', 'gap', plate, 0, 360, [(z, 3.5), (z, 3.84 - (z - 33.8) * 0.02), (z + 0.5, 3.84 - (z - 33.8) * 0.02), (z + 0.5, 3.5)], 8, MID)
    top = [(31.4, 2.6, 6.9, 8.4, 0.7), (35.0, 3.4, 6.7, 9.3, 1.2), (42.0, 3.0, 6.4, 8.9, 1.1), (48.0, 1.5, 5.9, 7.4, 0.6), (52.4, 0.22, 5.0, 5.4, 0.1)]
    g.add('blades', 'slate', hard(loft(*top)), 0.13)
    f = gun.crown(top[1], top[2])
    border(g, 'blades', f, [(35.2, -2.1), (35.2, 2.1), (41.8, 1.85), (41.8, -1.85)], 0.22)
    for s in (1, -1):       # under the player's eyes: green like the Slayer's, wide behind and narrow in front
        inlay(g, 'blades', f, [(36.1, s * 0.22), (40.9, s * 0.22), (39.8, s * 0.95), (36.1, s * 1.55)], 3, 0.12)
        circuit(g, 'blades', gun.corner(s, top[1], top[2]), 35.6, 41.0, 0.35, 0.55, 2, 1, dots=0.18)
        lines(g, 'blades', gun.corner(s, top[2], top[3]), [[(42.4, 0.4), (47.0, 0.3)], [(42.4, 0.9), (45.4, 0.7)]])
        lines(g, 'blades', gun.crown(top[2], top[3]), [[(42.3, s * 1.2), (47.2, s * 0.35)]])
    low = [(12.0, 1.6, -5.0, -1.6, 0.6), (22.0, 2.4, -6.6, -1.4, 1.0), (33.0, 3.4, -6.4, -1.0, 1.5), (41.0, 3.0, -4.6, -0.6, 1.2), (47.5, 1.5, -1.9, 0.0, 0.6), (52.4, 0.22, 0.6, 1.0, 0.1)]
    g.add('blades', 'slate', hard(loft(*low)), 0.15)
    cheek = [(30.6, 1.0), (32.4, 5.6), (40.0, 5.9), (47.0, 4.5), (52.4, 2.6), (45.0, 1.4), (38.0, 0.6)]
    for s in (1, -1):
        claw = facet(s, cheek, 4.1, 5.6, 0.72, (-1.4, 0.0))
        for v in claw.data.vertices:    # its point bends in, towards the axis
            z = -v.co.y
            if z > 41.0: v.co.x -= s * 0.022 * (z - 41.0) ** 2 * 0.8
        g.add('blades', 'slate', claw, 0.13)
        f = gun.on_side(s, 5.6)
        inlay(g, 'blades', f, [(33.4, 2.5), (34.3, 4.5), (39.4, 4.6), (38.6, 2.5)], 4)
        lines(g, 'blades', f, [[(33.0, 2.0), (37.2, 2.0), (37.6, 1.75), (39.6, 1.75)], [(33.4, 4.95), (39.8, 5.05)]])
        # The lower blade: its flank widens to the front.
        f = gun.flank(s, low[1], low[2])
        inlay(g, 'blades', f, [(23.6, -4.6), (31.0, -4.6), (32.0, -3.0), (24.8, -3.0)], 5)
        lines(g, 'blades', f, [[(22.6, -2.55), (32.6, -2.62)], [(23.4, -5.1), (31.6, -4.98)]])
        circuit(g, 'blades', gun.flank(s, low[2], low[3]), 33.8, 40.0, -3.7, 0.62, 2, 1, dots=0.2)
        circuit(g, 'blades', gun.flank(s, low[0], low[1]), 13.6, 21.0, -3.8, 0.62, 2, 1, dots=0.2)

    # The grip, where the launcher's is, ending in a hook, and the bar the reload's left hand
    # steadies it by; the trigger and its guard.
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in ((14.9, -3.6, 2.9, 1.5, 0.0), (14.4, -6.6, 2.0, 1.25, 0.0), (14.4, -11.0, 1.85, 1.25, 0.0), (14.5, -16.6, 2.05, 1.3, 0.0))]), 0.2)
    g.add('grip', 'slate', rings([[(sx * w, y, z) for sx, z in ((1, z0), (1, z1), (-1, z1), (-1, z0))]
                                  for w, y, z0, z1 in ((1.45, -15.6, 12.1, 16.9), (1.6, -17.6, 11.8, 17.6), (1.1, -19.0, 12.4, 18.6), (0.25, -20.0, 17.2, 19.8))]), 0.14)
    g.add('grip', 'slate', rings([[(sx * w, y, z) for sx, z in ((1, 13.2), (1, z), (-1, z), (-1, 13.2))] for y, w, z in ((-5.0, 1.0, 11.4), (-9.6, 0.95, 12.0), (-15.8, 1.05, 11.8))]), 0.12)
    g.add('grip', 'metal', bar([(17.0, -4.0, 0.2, 1), (20.6, -5.6, 0.9, 0.5), (20.8, -8.2, 1, -0.2), (18.6, -9.8, 0.2, -1), (16.0, -9.9, 0, -1)], 0.6, 0.3), 0.08)
    g.add('grip', 'steel', bar([(18.2, -4.4, 1, 0), (18.4, -6.4, 1, 0.1), (17.8, -8.0, 1, 0.3)], 0.32, 0.32), 0.05)
    g.add('handle', 'metal', revolve([(4.4, 0.75), (10.6, 0.75)], r(24, 7), (0, -0.4, 14.2), 'x'), 0)
    g.add('handle', 'rubber', revolve([(9.8, 0.9), (10.4, 1.25), (20.0, 1.25), (20.6, 1.0)], r(24, 8), (0, -0.4, 14.2), 'x'), 0.12)
    for k in range(6): g.detail('handle', 'gap', revolve, [(11.2 + k * 1.5, 1.27), (11.6 + k * 1.5, 1.27)], 24, (0, -0.4, 14.2), 'x', False)
    g.add('handle', 'slate', revolve([(20.3, 1.0), (20.6, 1.5), (21.4, 1.5), (21.9, 0.9)], r(24, 8), (0, -0.4, 14.2), 'x'), 0.1)

    # The capsule: a soul between two caps, held by five small ribs.
    cx, cy, cz = CAPSULE
    at = (cx, cy, 0)
    for s in (1, -1):
        g.add('capsule', 'metal', revolve([(cz + s * a, b) for a, b in ((5.6, 1.5), (6.0, 2.75), (7.6, 2.75), (8.6, 2.0), (8.9, 1.0))], r(40, 10), at), 0.08)
        g.detail('capsule', 'steel', revolve, [(cz + s * 6.5, 2.76), (cz + s * 6.55, 2.9), (cz + s * 7.1, 2.9), (cz + s * 7.15, 2.76)], 40, at)
    soul = [(-6.0, 0.7), (-4.4, 1.35), (-2.0, 1.95), (0.6, 2.05), (3.0, 1.6), (5.0, 0.9), (6.0, 0.6)]
    g.add('soul', 'soul', revolve([(cz + a, b) for a, b in soul], r(40, 10), at, 'z', False), 0)
    for k in range(5):
        g.add('capsule', 'bone', rib([(cz - 6.6, 2.5, 0.34, 0.22), (cz - 3.0, 2.85, 0.30, 0.22), (cz + 3.0, 2.85, 0.30, 0.22), (cz + 6.6, 2.5, 0.34, 0.22)], 36 + k * 72, (cx, cy), r(20, 4), 40), 0.05)
    return g


JOINTS = {'jaw_left': 'g0_bone34', 'jaw_right': 'g0_bone36', 'capsule': 'g1_bone37', 'soul': 'g1_bone37'}  # all other parts: g0_bone33
SHINE = {'back': 16, 'plates': 18, 'ridge': 18, 'bed': 28, 'jaw_left': 14, 'jaw_right': 14, 'hoops': 30, 'barrel': 24, 'blades': 18, 'capsule': 22}
DETAIL = {'back': 1.0, 'plates': 1.3, 'ridge': 1.6, 'jaw_left': 1.3, 'jaw_right': 1.2, 'blades': 1.15, 'barrel': 0.6, 'hoops': 0.9, 'grip': 0.6, 'handle': 0.5, 'bed': 0.7,
          'capsule': 1.0, 'soul': 1.2}


def bone():
    """Old ivory: pale, with fine cracks and grain along it, brown in the hollows and pores."""
    n = sh.Nodes('bone')
    soft = n('Bevel', {'Radius': 0.8}, samples=8)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n)
    c = n.mix(n.ramp(broad, 0.30, 0.72), (0.46, 0.405, 0.30), (0.66, 0.61, 0.49))
    c = n.mix(n.math('MULTIPLY', n.ramp(streaks, 0.54, 0.74), 0.30), c, (0.33, 0.26, 0.17))
    cracks = n('TexVoronoi', {'Vector': n('Mapping', {'Vector': pos, 'Scale': (1.0, 0.45, 1.0)}), 'Scale': 0.5}, feature='DISTANCE_TO_EDGE')
    crack = n.math('MULTIPLY', n.ramp(cracks, 0.022, 0.004), n.ramp(fine, 0.48, 0.60))
    c = n.mix(n.math('MULTIPLY', crack, 0.8), c, (0.09, 0.07, 0.05))
    c = n.mix(n.math('MULTIPLY', edge, 0.55), c, (0.84, 0.80, 0.69))
    c = n.mix(n.math('MULTIPLY', dirt, 0.95), c, (0.040, 0.026, 0.016))
    bump = n('Bump', {'Height': n.math('SUBTRACT', n.math('MULTIPLY', streaks, 0.15), crack), 'Strength': 0.35, 'Distance': 0.06, 'Normal': soft})
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.34, 'Normal': bump}))


def soul():
    """What glows in the capsule: white-hot streaks that swirl in cyan."""
    n = sh.Nodes('soul')
    pos = n('NewGeometry')
    swirl = n('TexNoise', {'Vector': n('Mapping', {'Vector': pos, 'Scale': (1.0, 0.35, 1.0), 'Rotation': (0.5, 0.0, 0.7)}), 'Scale': 0.9, 'Detail': 3.0, 'Distortion': 2.2})
    c = n.mix(n.ramp(swirl, 0.38, 0.62), (0.06, 0.52, 0.74), (0.86, 1.0, 1.0))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def materials(): return {**gun.skedar_materials(), 'bone': bone(), 'soul': soul()}


def pose(part, o):
    if part in ('jaw_left', 'jaw_right'): gun.tilt(o, (0, AXIS, 0), (0, 0, 45 if part == 'jaw_left' else -45))
    if part in ('capsule', 'soul'): gun.tilt(o, (0, 0, 0), (0, 0, 0), (-CAPSULE[0], 0, 0))


if __name__ == '__main__':
    gun.make('phantom', build, materials, 'tex_0D13', JOINTS, SHINE, DETAIL, GUN_X, 10.0, (197.0, 0.0, 72.0), 0.55, spare=('capsule', 'soul'), pose=pose, fine=True)
