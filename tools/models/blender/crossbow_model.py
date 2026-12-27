# The Demolition Bow (the Detonator Crossbow in the code), made from scratch in Blender (headless). make_crossbow.py
# runs this.
#
#   blender --background --factory-startup --python crossbow_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a compound bow that throws explosives. A thick graphite body, slotted along its sides, with the bolt in an
# open channel on top; in front a heavy riser of orange paint, split for the bolt; two short swept limbs of two blades
# each, with a pulley at each tip; a rear block with a lamp. Two cuffs under it hold the forearm: it is worn on the
# wrist, as the crossbow it stands in for.
#
# The crossbow's skeleton animates it: joint 33 = the body (and in group 2 the handle), 34 = the left limb, 39 = the
# right one, 38 and 43 = the string's middle, 44 = the bolt in the channel, 45 = the bolt in the hand (group 1).
# The string is drawn over the rims of the channel at y 1.35, so nothing between the limbs and the rear block is higher.
import math
import os
import sys

from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import detonator_model as det
import gun_kit as gun
import shredder_model as sh
import xbow_bolt_model as bm
from dart_model import revolve
from gun_kit import hard, lines, loft, neon
from shredder_model import Gun, rect, rings, screws

AXIS = 1.25                 # the bolt's height in the channel
STRING = 1.35
ROOT, TIP = (4.4, 0.95, -2.8), (15.3, 0.95, -14.3)      # a limb's two ends (left)


def sideways(s, sections, bevel_cut=0.3):
    """A block along the gun beside its middle: sections = [(z, x inside, x outside, y low, y high), ...]."""
    c = bevel_cut
    return rings([[(s * x, y, z) for x, y in ((x0, y0 + c), (x0 + c, y0), (x1 - c, y0), (x1, y0 + c), (x1, y1 - c), (x1 - c, y1), (x0 + c, y1), (x0, y1 - c))] for z, x0, x1, y0, y1 in sections])


def limb(g, part, s):
    """Two thin blades, one above the other, from the riser to the pulley."""
    r = lambda h, l: h if g.high else l
    # Along the limb: (x, z, half its breadth, half its thickness, how far the blades are apart)
    path = [(4.0, -2.0, 1.25, 0.34, 0.62), (7.0, -3.0, 1.35, 0.34, 0.66), (10.6, -6.0, 1.15, 0.28, 0.62), (13.4, -10.0, 0.90, 0.24, 0.58), (15.0, -13.6, 0.72, 0.22, 0.55)]
    for up in (1, -1):
        cuts = []
        for i, (x, z, wide, thick, apart) in enumerate(path):
            a, b = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]
            dx, dz = b[0] - a[0], b[1] - a[1]
            size = math.hypot(dx, dz)
            nx, nz = -dz / size, dx / size           # across the limb, in the level plane
            y = 0.95 + up * apart
            cuts.append([(s * (x + nx * wide * u), y + thick * v, z + nz * wide * u) for u, v in ((1, 0.3), (0.7, 1), (-0.7, 1), (-1, 0.3), (-1, -0.3), (-0.7, -1), (0.7, -1), (1, -0.3))])
        g.add(part, 'graphite', hard(rings(cuts), 30), 0.06)
    # A clamp of steel at its root, a bridge halfway, and an orange stripe on the upper blade.
    def across(x, z, dx, dz, wide, long, y0, y1):
        size = math.hypot(dx, dz)
        ax, az, nx, nz = dx / size, dz / size, -dz / size, dx / size
        return hard(rings([[(s * (x + ax * long * a + nx * wide * b), y, z + az * long * a + nz * wide * b) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for y in (y0, y1)]), 25)
    g.add(part, 'steel', across(5.9, -2.6, 3.0, -1.0, 1.55, 0.7, -0.15, 2.05), 0.10)
    g.add(part, 'gunmetal', across(10.4, -5.8, 3.2, -3.4, 0.85, 0.55, 0.2, 1.7), 0.06)
    # The upper blade's top, to paint on: u along the limb, v across it.
    top = gun.drawing((s * 7.0, 0.95 + 0.66 + 0.34, -3.0), (s * 3.6, -0.10, -3.0), (s * 3.0, 0, 3.6), (0, 1, 0))
    g.detail(part, 'orange', top.shapes, [rect(1.0, 3.2, -0.75, 0.75)], 0.03)
    g.detail(part, 'black', top.shapes, [[(1.5 + k * 0.55, -0.75), (1.75 + k * 0.55, -0.75), (2.15 + k * 0.55, 0.75), (1.9 + k * 0.55, 0.75)] for k in range(2)], 0.045)
    # The pulley: a wheel with a groove for the string, on a steel axle between the blades.
    at = (s * 15.2, 0.95, -14.6)
    g.add(part, 'steel', revolve([(-0.40, 1.15), (-0.34, 1.55), (-0.10, 1.40), (0.10, 1.40), (0.34, 1.55), (0.40, 1.15)], r(36, 12), at, 'y'), 0.03)
    g.add(part, 'gunmetal', revolve([(-0.95, 0.42), (-0.9, 0.55), (0.9, 0.55), (0.95, 0.42)], r(24, 8), at, 'y'), 0.04)
    for ring in (0.62, 1.02): g.detail(part, 'gap', revolve, [(0.42, ring), (0.42, ring + 0.10)], 36, at, 'y', False)
    g.detail(part, 'ember', revolve, [(0.965, 0.0), (0.965, 0.20)], 18, at, 'y', False)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The keel: the floor of the channel, all along.
    keel = [(-24.0, 1.7, -0.9, 0.05, 0.3), (-21.0, 2.6, -1.5, 0.05, 0.5), (-6.0, 2.9, -1.7, 0.05, 0.6), (0.5, 2.2, -1.3, 0.05, 0.5), (2.6, 1.3, -0.8, 0.0, 0.3)]
    g.add('body', 'gunmetal', hard(loft(*keel), 25), 0.10)
    floor = gun.on_top(0.05)
    g.detail('body', 'black', floor.shapes, [rect(-23.0, 1.5, -1.0, 1.0)], 0.02)
    g.detail('body', 'gunmetal', floor.raised, [rect(-22.0 + k * 1.5, -21.4 + k * 1.5, min(s * 0.55, s * 0.95), max(s * 0.55, s * 0.95)) for k in range(15) for s in (1, -1)], 0.06)     # a slot in its middle: the bolts rise from it

    # The body: two long rails, one on each side of the channel, each with a row of open slots outside.
    for s, part in ((1, 'rail_left'), (-1, 'rail_right')):
        inner = [(-22.8, 1.15, 1.9, -0.6, 1.0), (-20.0, 1.15, 2.7, -0.9, 1.12), (-7.0, 1.15, 2.9, -0.9, 1.12)]
        g.add(part, 'graphite', hard(sideways(s, inner, 0.22), 25), 0.07)
        outer = [(-22.0, 2.7, 3.2, -1.0, 0.6), (-19.5, 3.4, 4.3, -1.5, 0.95), (-8.5, 3.9, 5.0, -1.6, 0.95), (-5.0, 3.0, 4.4, -1.4, 0.9)]
        g.add(part, 'graphite', hard(sideways(s, outer, 0.32), 25), 0.10)
        for z in (-20.6, -17.0, -13.4, -9.8, -6.4):          # the ribs between the two: the slots are open
            wide = 3.5 + (z + 20) * 0.045
            g.add(part, 'gunmetal', hard(rings([[(s * x, y, z + dz) for y, dz in ((-0.9, -0.55), (0.62, -0.40), (0.62, 0.40), (-0.9, 0.55))] for x in (2.4, wide + 0.4)]), 25), 0.06)
        # Outside: a steel strip and a thin line of orange light, sunk in the rail.
        side = gun.between((s * 4.3, 0, -19.5), (s * 5.0, 0, -8.5), (0, 1, 0), (s, 0, 0))
        g.detail(part, 'black', side.shapes, [[(-18.8, -0.95), (-9.2, -0.95), (-9.8, 0.42), (-18.2, 0.42)]], 0.02)
        g.detail(part, 'graphite', side.raised, [[(-18.0 + k * 1.35, -0.8), (-17.1 + k * 1.35, -0.8), (-17.5 + k * 1.35, 0.3), (-18.4 + k * 1.35, 0.3)] for k in range(6)], 0.09)
        # On top of it: what the player sees.
        top = gun.drawing((s * 3.9, 0.95, 0), (s * 0.055, 0, 1), (1, 0, 0), (0, 1, 0))
        lines(g, part, top, [[(-18.6, s * 0.75), (-9.4, s * 0.75)]], 0.12)
        screws(g, part, top, [(-19.0, s * 0.95), (-8.9, s * 1.0)], 0.17)
        rim = gun.on_top(1.12)
        g.detail(part, 'steel', rim.shapes, [rect(-19.8, -7.2, min(s * 1.25, s * 1.65), max(s * 1.25, s * 1.65))], 0.02)     # where the string slides
        g.detail(part, 'black', rim.shapes, [rect(-19.2 + k * 1.9, -18.0 + k * 1.9, min(s * 2.0, s * 2.35), max(s * 2.0, s * 2.35)) for k in range(6)], 0.02)

    # The riser: a heavy orange block on each side of the bolt, with a dark cheek towards it.
    for s, part in ((1, 'riser_left'), (-1, 'riser_right')):
        g.add(part, 'gunmetal', hard(sideways(s, [(-7.2, 1.25, 3.2, -1.7, 1.3), (-5.2, 1.25, 4.9, -2.0, 2.2), (-0.6, 1.25, 4.7, -1.9, 2.2), (2.6, 1.25, 2.6, -1.3, 1.2)], 0.35), 25), 0.10)
        # The armour on top: two facets that fall to the front and to the side.
        plate = [[(s * x, y, z) for x, y, z in p] for p in (
            ((1.45, 1.9, -5.6), (4.75, 1.7, -5.0), (4.55, 1.7, -0.9), (2.7, 1.1, 2.3), (1.45, 1.1, 2.3)),
            ((1.55, 3.0, -4.9), (3.7, 2.8, -4.5), (3.6, 2.75, -1.4), (2.35, 1.9, 1.5), (1.55, 1.9, 1.5)))]
        g.add(part, 'orange', hard(rings(plate), 20), 0.10)
        a, b, c, d = plate[1][0], plate[1][3], plate[1][1], plate[1][2]
        face = gun.drawing((s * 1.55, 2.97, -4.9), (0, -0.17, 1), (s, -0.09, 0), (0, 1, 0))      # u: to the front, v: outwards
        g.detail(part, 'gap', face.shapes, [[(0.5, 0.35), (3.3, 0.35), (3.3, 1.65), (0.5, 1.75)]], 0.05)
        g.detail(part, 'graphite', face.raised, [[(0.65 + k * 0.72, 0.5), (1.05 + k * 0.72, 0.5), (1.05 + k * 0.72, 1.55), (0.65 + k * 0.72, 1.55)] for k in range(4)], 0.10)
        slant = gun.between((s * 4.75, 1.7, -5.0), (s * 4.55, 1.7, -0.9), (-s * 1.0, 1.08, 0), (s, 1, 0))
        g.detail(part, 'black', slant.shapes, [[(-4.3 + k * 0.62, 0.25), (-4.0 + k * 0.62, 0.25), (-3.7 + k * 0.62, 1.15), (-4.0 + k * 0.62, 1.15)] for k in range(3)], 0.03)
        screws(g, part, slant, [(-1.8, 0.7)], 0.2)
        cheek = gun.on_side(s, 4.85)
        g.detail(part, 'black', cheek.shapes, [rect(-4.6, -1.2, -1.4, 0.0)], 0.02)
        g.detail(part, 'orange', cheek.raised, [rect(-4.2, -1.6, -1.1, -0.35)], 0.06)
        limb(g, 'limb_left' if s == 1 else 'limb_right', s)

    # The rear block: it closes the channel; the lamp tells that the charge is live.
    g.add('rear', 'gunmetal', hard(loft((-26.6, 1.2, -0.6, 1.4, 0.4), (-25.6, 2.2, -1.2, 2.3, 0.6), (-23.4, 2.4, -1.4, 2.3, 0.6), (-22.7, 1.9, -1.0, 1.2, 0.4)), 25), 0.10)
    g.add('rear', 'orange', hard(rings([[(sx * x, y, z) for sx, x, z in ((1, w, z0), (1, w, z1), (-1, w, z1), (-1, w, z0))] for y, w, z0, z1 in ((2.1, 1.75, -25.5, -23.5), (2.75, 1.3, -25.1, -23.9))]), 25), 0.08)
    top = gun.on_top(2.75)
    neon(g, 'rear', top, [(-24.5, -0.75), (-24.5, 0.75)], 'right', 0.42, 0.9)
    # A low sight on the riser's left half: an orange bead on a steel blade.
    g.add('riser_left', 'steel', rings([[(x, y, z) for x, z in ((2.35, a), (2.35, b), (2.15, b), (2.15, a))] for y, a, b in ((2.6, -3.0, -0.6), (3.9, -2.6, -1.7))]), 0.03)

    # The two cuffs for the forearm, open above where the keel is.
    for z, out in ((-10.2, 3.75), (-19.6, 3.95)):
        at = (0, -1.6)
        g.add('cuffs', 'graphite', gun.plate(72, 288, [(z - 1.1, out), (z - 0.9, out + 0.55), (z + 0.9, out + 0.55), (z + 1.1, out), (z + 0.9, out - 0.12), (z - 0.9, out - 0.12), (z - 1.1, out)], r(40, 12), at), 0)
        g.detail('cuffs', 'orange', gun.plate, 100, 128, [(z - 0.45, out + 0.565), (z + 0.45, out + 0.565)], 10, at)
        g.detail('cuffs', 'orange', gun.plate, 232, 260, [(z - 0.45, out + 0.565), (z + 0.45, out + 0.565)], 10, at)

    # The handle in front, in the hand (its own group in the crossbow's file, too).
    g.add('handle', 'rubber', rings([[(x, -5.55 + 0.72 * math.sin(a), 1.5 + 0.95 * math.cos(a)) for a in [math.radians(22.5 + 45 * k) for k in range(8)]] for x in (-2.9, 6.4)]), 0)
    for x0, x1 in ((-3.4, -2.7), (6.2, 6.9)):
        g.add('handle', 'gunmetal', hard(rings([[(x, y, z) for y, z in ((-6.4, 0.5), (-6.4, 2.5), (-4.7, 2.7), (-4.7, 0.3))] for x in (x0, x1)]), 25), 0.08)

    # The string, drawn a little; its middle hangs on the two joints that pull it.
    for s in (1, -1):
        line = lambda x, z: [(x, STRING + dy, z + dz) for dy, dz in ((0.10, 0), (0, 0.10), (-0.10, 0), (0, -0.10))]
        g.add('string', 'cord', rings([line(s * 16.3, -15.5), line(s * 0.05 - 0.5, -13.2)]), 0)

    # The bolts: in the channel (its nock on the string) and in the hand.
    bm.bolt(g, 'bolt', Matrix.Translation((0, AXIS, -13.7)))
    bm.bolt(g, 'hand_bolt', Matrix(((0, 0, -1, 33.5), (0, 1, 0, -5.0), (1, 0, 0, 5.35), (0, 0, 0, 1))))
    return g


def string_bends(p):
    if abs(p[0]) < 2: return {38: 0.5, 43: 0.5}
    return {34: 1.0} if p[0] > 0 else {39: 1.0}


JOINTS = {'limb_left': 'g0_bone34', 'limb_right': 'g0_bone39', 'string': 'g0_bone38', 'bolt': 'g0_bone44', 'hand_bolt': 'g1_bone45', 'handle': 'g2_bone33'}
SHINE = {'body': 12, 'rail_left': 14, 'rail_right': 14, 'riser_left': 12, 'riser_right': 12, 'rear': 12, 'limb_left': 14, 'limb_right': 14, 'bolt': 10, 'hand_bolt': 10, 'cuffs': 10}
DETAIL = {'body': 0.7, 'rail_left': 1.3, 'rail_right': 1.0, 'riser_left': 1.5, 'riser_right': 1.4, 'rear': 1.3, 'cuffs': 0.5, 'handle': 0.35, 'string': 0.9, 'bolt': 1.0, 'hand_bolt': 0.9}


def drawn(part, o):
    """The bolt and the string where they are when the weapon is ready."""
    if part == 'bolt': gun.tilt(o, (0, 0, 0), (0, 0, 0), (0, 0, -7.8))
    if part == 'string':
        for v in o.data.vertices:
            if abs(v.co.x) < 2: v.co.y += 7.8       # (Blender's y: the gun's -z)


def materials():
    m = bm.materials()
    m['cord'] = sh.flat('cord', (0.34, 0.35, 0.36))
    return m


if __name__ == '__main__':
    # Third person: ten times the first person's, measured from the crossbow's two meshes.
    gun.make('crossbow', build, materials, 'tex_0D95', JOINTS, SHINE, DETAIL, 0.0, 10.0, (-171, 5, 8), 0.6, spare=('hand_bolt',), hidden=('hand_bolt',), pose=drawn, tp_pose=drawn, fine=True,
             eye=((12.1, 12.5, -42.7), 67, (-0.28, -0.06, 10.0), (0, 1, 0)), lamps=bm.LAMPS, weights={'g0_bone38': (38, string_bends)})
