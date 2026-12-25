# The Phantom's model, made from scratch in Blender (headless). make_phantom.py runs this.
#
#   blender --background --factory-startup --python phantom_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design, "Soul cage": dark metal and pale, bone-like ceramic. A spine of vertebrae runs over the
# back; behind it an open chamber; from there long curved ribs form a cage that opens into a flared
# mouth of claws. The ammo is a capsule: a glowing soul in a small cage of its own. The light in the
# chamber and on the ribs is not painted: the game code draws it while the gun is loaded
# (pd_phantom.h, "The capsule"), so an empty Phantom is dark.
#
# How it is made: with gun_kit.py's steps. The Rocket Launcher's skeleton animates it:
#   joint 33       the gun's body
#   joints 34, 36  the chamber's two sides, left and right, which turn in the reload
#   joint 37       the capsule, as the left hand holds it (the launcher's rocket)
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import above, clean_metal, left, light, pipe, revolve, right
from gun_kit import bar, grip_ring, loft, plate, rib
from shredder_model import Face, Gun, rect, rings, screws, slab

AXIS = 3.25                    # the height of the barrel and of the capsule in the chamber
MID = (0.0, AXIS)
GUN_X = 8.7                    # the middle of the launcher's body, across
CHAMBER = (13.0, 32.6)         # from and to
CAPSULE = (29.4, AXIS, 23.1)   # its middle in the hand; pd_phantom.h kCapsuleMiddle is this + GUN_X

# The cage: a rib's way from the chamber to the mouth: z, radius, half width, half thickness.
UPPER = [(31.0, 4.0, 1.15, 0.60), (35.0, 5.2, 1.15, 0.65), (39.5, 6.0, 1.05, 0.65), (44.0, 6.0, 0.95, 0.60), (48.0, 5.9, 0.70, 0.55), (51.6, 6.9, 0.14, 0.18)]
LOWER = [(9.0, 4.6, 1.1, 0.6), (15.0, 5.9, 1.15, 0.65), (25.0, 6.0, 1.15, 0.65), (35.0, 6.1, 1.15, 0.65), (43.0, 6.1, 1.0, 0.6), (48.0, 5.9, 0.7, 0.55), (52.0, 6.9, 0.14, 0.18)]
UPPER_AT, LOWER_AT = (28, 76, 284, 332), (124, 160, 200, 236)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The back: a dark body, narrow at the shoulder, with ceramic shells on its flanks.
    back = [(-7.0, 1.9, -1.4, 4.2, 0.9), (-6.0, 2.7, -2.4, 5.4, 1.3), (-3.6, 3.7, -4.0, 7.4, 1.7), (2.0, 4.3, -4.8, 8.6, 1.9), (8.0, 4.6, -4.6, 8.4, 1.9), (13.0, 4.7, -3.6, 7.4, 1.6)]
    g.add('back', 'metal', loft(*back), 0.18)
    for z in (-2.6, 11.4): g.detail('back', 'gap', gun.seam, back, z)
    # Three shells a side, like shoulder blades: each lies over the next, its raised edge to the player.
    for s in (1, -1):
        for k, (za, zb, big, low, high_y) in enumerate(((-5.4, 1.0, 0.0, -1.6, 5.6), (-0.6, 6.4, 0.62, -2.3, 6.4), (4.8, 12.6, 0.78, -1.8, 5.8))):
            ring = lambda z, out, lift, cut: [(s * (3.55 + big + out + lift), high_y - cut, z + 0.8), (s * (4.25 + big + out + lift), 2.6, z - (0.9 if cut == 0 else 0)),
                                              (s * (3.75 + big + out + lift), low + cut, z + 0.6), (s * (2.9 + big), low + cut + 0.4, z + 0.6), (s * (2.9 + big), high_y - cut - 0.4, z + 0.8)]
            g.add('shells', 'bone', rings([ring(za, 0.0, 0.55, 0.0), ring(za + 0.7, 0.0, 0.62, 0.0), ring((za + zb) / 2, 0.1, 0.42, 0.25), ring(zb, -0.05, -0.25, 1.2)]), 0.13)
        f = (left if s > 0 else right)(5.4, 0.6, 11.4 if s > 0 else 6.8)
        g.detail('shells', 'gap', f.shapes, [rect(0.6 + k * 0.95, 0.95 + k * 0.95, 0.3 + 0.12 * k, 3.4 - 0.12 * k) for k in range(4)], 0.35)
    # The spine: vertebrae, each a pale arch with a crest that leans back, smaller to the shoulder.
    for k in range(6):
        z, high_y, w = -3.4 + k * 2.7, 7.5 + 1.5 * math.sin((k + 0.6) * 0.52), 1.25 + 0.17 * k
        g.add('spine', 'bone', rings([[(sx * w * a, high_y + dy, z + dz) for sx, a, dy in ((1, 1.45, -1.2), (1, 1.0, 0.2), (1, 0.35, 0.75), (-1, 0.35, 0.75), (-1, 1.0, 0.2), (-1, 1.45, -1.2))]
                                      for dz in (-0.80, 0.95)]), 0.16)
        g.add('spine', 'bone', rings([[(sx * 0.34, high_y + 0.5, z + dz) for sx, dz in ((1, -0.7), (1, 0.9), (-1, 0.9), (-1, -0.7))],
                                      [(sx * 0.12, high_y + 2.0, z + dz) for sx, dz in ((1, -1.5), (1, -0.8), (-1, -0.8), (-1, -1.5))]]), 0.08)
        g.detail('spine', 'gap', loft, (z + 1.0, w * 1.2, high_y - 1.0, high_y + 0.25, 0.4), (z + 1.75, w * 1.2, high_y - 1.0, high_y + 0.25, 0.4))
    # The shoulder's end plate, which the player sees: two dark hollows, like a skull's back.
    f = Face((-2.4, -1.8, -7.0), (1, 0, 0), (0, 1, 0))
    f.n = -f.n
    g.detail('back', 'steel', f.raised, f.frame(0.8, 4.0, 0.7, 5.6, 0.25), 0.10)
    g.detail('back', 'gap', f.shapes, [[(1.0, 3.2), (2.1, 2.7), (2.1, 4.6), (1.3, 5.0)], [(3.8, 3.2), (2.7, 2.7), (2.7, 4.6), (3.5, 5.0)]], 0.05)
    g.detail('back', 'dim', f.shapes, [rect(1.2, 3.6, 1.3, 1.6)], 0.05)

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
        g.add(part, 'bone', plate(*turn(121, 135), [(z0 + 0.4, 4.4), (z1 - 0.4, 4.4), (z1 - 0.4, 5.2), (z0 + 0.4, 5.2)], r(8, 2), MID), 0.14)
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

    # The cage: two hoops of steel, four ribs above and four longer ones below, all a little twisted.
    g.add('hoops', 'steel', plate(0, 360, [(32.6, 3.7), (34.2, 3.9), (34.2, 4.7), (32.6, 4.6)], r(64, 14), MID), 0.10)
    g.add('hoops', 'metal', plate(0, 360, [(45.4, 4.7), (46.8, 4.6), (46.8, 5.35), (45.4, 5.4)], r(64, 14), MID), 0.10)
    g.detail('hoops', 'steel', plate, 0, 360, [(45.9, 5.3), (46.3, 5.3), (46.3, 5.52), (45.9, 5.52)], 64, MID)
    for a in UPPER_AT: g.add('cage', 'bone', rib(UPPER, a, MID, r(40, 7), 16), 0.10)
    for a in LOWER_AT: g.add('cage', 'bone', rib(LOWER, a, MID, r(48, 9), 16), 0.10)
    # What the soul leaves through: a throat of dark metal with two rings, thin enough to see past.
    g.add('throat', 'metal', revolve([(32.8, 2.3), (36.0, 1.5), (37.0, 0.9), (36.8, 0.5), (33.0, 1.6)], r(40, 10), (0, AXIS, 0)), 0.08)
    for a in (90, 210, 330):
        s, c = math.sin(math.radians(a)), math.cos(math.radians(a))
        g.add('throat', 'steel', rings([[(s * q + c * w, AXIS + c * q - s * w, z + h) for w, h in ((-0.18, -0.3), (0.18, -0.3), (0.18, 0.3), (-0.18, 0.3))] for q, z in ((1.6, 34.5), (4.8, 41.0))]), 0.05)

    # The keel under the cage, where the other hand could hold it, and two cables.
    keel = [(14.0, 1.6, -5.0, -1.6, 0.6), (24.0, 2.3, -6.4, -1.4, 0.9), (34.0, 2.6, -7.6, -1.8, 1.0), (41.0, 2.0, -7.0, -2.4, 0.9), (44.0, 1.1, -5.2, -3.0, 0.5)]
    g.add('keel', 'metal', loft(*keel), 0.16)
    for z in (27.0, 38.4): g.detail('keel', 'gap', gun.seam, keel, z)
    for side in (left, right):
        f = side(2.5, -6.2, 37.0 if side is left else 28.5)
        g.detail('keel', 'steel', f.raised, f.frame(0.4, 7.9, 0.4, 3.3, 0.28), 0.12)
        g.detail('keel', 'gap', f.shapes, [rect(1.0 + k * 1.1, 1.6 + k * 1.1, 0.9, 2.8) for k in range(6)], 0.06)
        screws(g, 'keel', f, [(0.0, 1.8), (8.4, 1.8)], 0.3)
    for s in (1, -1):
        g.add('cables', 'rubber', pipe([(s * 4.4, 6.0, 6.0), (s * 6.0, 3.4, 9.0), (s * 6.0, -1.0, 14.0), (s * 5.0, -3.0, 21.0), (s * 2.6, -4.2, 27.5)], 0.42, r(16, 5), r(40, 9)), 0)

    # The grip, where the launcher's is, with a pale backbone, and the bar the reload's left hand
    # steadies it by; the trigger and its guard.
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in ((14.9, -3.6, 2.9, 1.5, 0.0), (14.4, -6.6, 2.0, 1.25, 0.0), (14.4, -11.0, 1.85, 1.25, 0.0), (14.5, -16.6, 2.05, 1.3, 0.0))]), 0.2)
    g.add('grip', 'bone', rings([grip_ring(*p) for p in ((14.5, -16.5, 2.4, 1.55, 0.0), (14.7, -18.2, 2.7, 1.7, 0.0), (14.7, -19.2, 2.3, 1.4, 0.0))]), 0.16)
    for k in range(5):
        g.add('grip', 'bone', rings([[(sx * w, y + dy, z) for sx, z in ((1, 13.0), (1, 12.1), (-1, 12.1), (-1, 13.0))] for y, w, dy in ((-6.6 - k * 2.0, 0.75, 0.0), (-8.1 - k * 2.0, 0.55, 0.0))]), 0.1)
    g.add('grip', 'metal', bar([(17.0, -4.0, 0.2, 1), (20.6, -5.6, 0.9, 0.5), (20.8, -8.2, 1, -0.2), (18.6, -9.8, 0.2, -1), (16.0, -9.9, 0, -1)], 0.6, 0.3), 0.08)
    g.add('grip', 'steel', bar([(18.2, -4.4, 1, 0), (18.4, -6.4, 1, 0.1), (17.8, -8.0, 1, 0.3)], 0.32, 0.32), 0.05)
    g.add('handle', 'metal', revolve([(4.4, 0.75), (10.6, 0.75)], r(24, 7), (0, -0.4, 14.2), 'x'), 0)
    g.add('handle', 'rubber', revolve([(9.8, 0.9), (10.4, 1.25), (20.0, 1.25), (20.6, 1.0)], r(24, 8), (0, -0.4, 14.2), 'x'), 0.12)
    for k in range(6): g.detail('handle', 'gap', revolve, [(11.2 + k * 1.5, 1.27), (11.6 + k * 1.5, 1.27)], 24, (0, -0.4, 14.2), 'x', False)
    g.add('handle', 'bone', revolve([(20.3, 1.0), (20.6, 1.5), (21.4, 1.5), (21.9, 0.9)], r(24, 8), (0, -0.4, 14.2), 'x'), 0.1)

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
SHINE = {'back': 12, 'shells': 14, 'spine': 14, 'bed': 28, 'jaw_left': 14, 'jaw_right': 14, 'hoops': 30, 'cage': 14, 'throat': 30, 'keel': 12, 'capsule': 22}
DETAIL = {'back': 0.9, 'shells': 1.1, 'spine': 1.7, 'jaw_left': 1.3, 'jaw_right': 1.2, 'cage': 1.0, 'hoops': 0.9, 'keel': 0.6, 'cables': 0.6, 'grip': 0.6, 'handle': 0.5, 'bed': 0.7, 'throat': 0.7,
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


def materials():
    return {'bone': bone(), 'soul': soul(), 'dim': light('dim', (0.01, 0.10, 0.13)), 'gap': sh.flat('gap', (0.007, 0.008, 0.010)), 'rubber': sh.rubber(),
            'metal': clean_metal('metal', (0.014, 0.018, 0.024), (0.032, 0.038, 0.048), 0.26, (0.26, 0.31, 0.36)),
            'steel': clean_metal('steel', (0.15, 0.17, 0.19), (0.27, 0.30, 0.33), 0.22, (0.85, 0.92, 0.96))}


def pose(part, o):
    if part in ('jaw_left', 'jaw_right'): gun.tilt(o, (0, AXIS, 0), (0, 0, 45 if part == 'jaw_left' else -45))
    if part in ('capsule', 'soul'): gun.tilt(o, (0, 0, 0), (0, 0, 0), (-CAPSULE[0], 0, 0))


if __name__ == '__main__':
    gun.make('phantom', build, materials, 'tex_0D13', JOINTS, SHINE, DETAIL, GUN_X, 10.0, (197.0, 0.0, 72.0), 0.55, spare=('capsule', 'soul'), pose=pose)
