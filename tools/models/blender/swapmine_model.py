# The Swap Mine's model, made from scratch in Blender (headless). make_swapmine.py runs this.
#
#   blender --background --factory-startup --python swapmine_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: two locked halves. Two hooked halves of gunmetal, one darker than the other, curl into each other
# round a small pale core, like two arrows that chase each other: what the mine does, exchange two players.
# The metal carries it: cyan and magenta are only one thin line of light in each half (the user asked for
# restraint: at most about a tenth of the surface).
#
# The remote mine's skeleton animates it: joint 33 = the mine, joint 34 = the detonator in the left hand
# (detonator_model.py). The mine lies flat, its face up (+y).
import math
import os
import sys

from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import detonator_model as det
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import grow, hard, neon
from shredder_model import Gun, circle, rings, screws

MIDDLE = (-6.4, 5.25)           # x, z
BASE, FLOOR, FACE, TOP = -7.9, -5.7, -4.5, -3.35     # the plate below, its top, the halves' faces, the core's top


def polar(r, a, turn=0.0):
    """A point on the mine's face: (u, v) = (z, x) from its middle; angle in degrees."""
    a = math.radians(a + turn)
    return (r * math.cos(a), r * math.sin(a))


def arc(r, a0, a1, steps): return [(r, a0 + (a1 - a0) * k / steps) for k in range(steps + 1)]


def hook(steps):
    """One half's outline (radius, angle): a notched tail, a broad curved back, and an arrow's head whose point
    reaches into the other half's notch."""
    return [*arc(5.05, 14, 118, steps), (5.95, 121), *arc(6.12, 125, 133, 1), (5.35, 160), (3.95, 193), (2.60, 165), (1.95, 133), (1.95, 125), (2.75, 119),
            *arc(2.75, 112, 14, max(2, steps // 2)), (3.90, 23)]


def raised(outline, turn, low, top, cut):
    """The outline as a solid block, its upper edge cut."""
    flat = [polar(r, a, turn) for r, a in outline]
    small = grow(flat, -cut)
    at = lambda points, y: [(MIDDLE[0] + v, y, MIDDLE[1] + u) for u, v in points]
    return hard(rings([at(flat, low), at(flat, top - cut), at(small, top)]), 30)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    at = (MIDDLE[0], 0, MIDDLE[1])
    face = gun.drawing((MIDDLE[0], FACE, MIDDLE[1]), (0, 0, 1), (1, 0, 0), (0, 1, 0))
    floor = gun.drawing((MIDDLE[0], FLOOR, MIDDLE[1]), (0, 0, 1), (1, 0, 0), (0, 1, 0))

    # The plate below, and four short feet.
    g.add('base', 'gunmetal2', revolve([(BASE, 4.2), (BASE + 0.3, 4.9), (FLOOR - 0.3, 4.9), (FLOOR, 4.6), (FLOOR, 1.0)], r(64, 20), at, 'y'), 0.08)
    for k in range(24):
        a = k * 15
        g.detail('base', 'gap', floor.shapes, [[polar(rr, a + d) for rr, d in ((2.6, -2.2), (4.7, -1.2), (4.7, 1.2), (2.6, 2.2))]], 0.02)
    for k in range(4):
        a = 45 + 90 * k
        u, v = polar(4.0, a)
        g.add('base', 'steel', revolve([(-8.4, 0.55), (-8.15, 0.8), (BASE + 0.1, 0.8)], r(20, 6), (MIDDLE[0] + v, 0, MIDDLE[1] + u), 'y'), 0.05)

    # The two halves.
    for part, turn, metal, colour in (('half_a', 0, 'gunmetal', 'left'), ('half_b', 180, 'gunmetal2', 'right')):
        g.add(part, metal, raised(hook(r(36, 9)), turn, BASE + 0.5, FACE, 0.36), 0.10)
        # A second step on the back: a lower shelf along the outer edge, and the line of light on it.
        neon(g, part, face, [polar(rr, a, turn) for rr, a in (*arc(3.95, 42, 118, 24), (3.98, 138), (4.02, 160))], colour, 0.27, 1.0)
        lines = [[polar(rr, a, turn) for rr, a in arc(4.50, 24, 111, 24)], [polar(rr, a, turn) for rr, a in arc(3.32, 26, 108, 18)]]
        for path in lines: g.detail(part, 'gap', face.shapes, gun.ribbon(path, 0.13), 0.02)
        for path in lines: g.detail(part, 'lip', face.shapes, gun.ribbon([(u * 1.022, v * 1.022) for u, v in path], 0.06), 0.02)
        g.detail(part, 'gap', face.shapes, gun.ribbon([polar(rr, 117.5, turn) for rr in (2.8, 5.0)], 0.14), 0.02)      # where the head is joined on
        g.detail(part, 'alloy', face.raised, [[polar(rr, a, turn) for rr, a in ((5.10, 128), (5.55, 130), (4.95, 157), (4.65, 154))]], 0.08)
        g.detail(part, 'alloy', face.raised, [[polar(rr, a, turn) for rr, a in ((2.75, 128), (2.35, 130), (2.90, 160), (3.22, 157))]], 0.08)
        screws(g, part, face, [polar(rr, a, turn) for rr, a in ((4.45, 20), (3.35, 20), (3.15, 114), (4.6, 114.5))], 0.17)

    # The core: a steel collar, and a small pale lens in it.
    g.add('core', 'alloy', revolve([(FLOOR - 0.2, 1.68), (-4.75, 1.68), (-4.45, 1.45), (-4.45, 1.05)], r(48, 14), at, 'y'), 0.06)
    g.add('core', 'lens', revolve([(-4.6, 1.08), (-3.95, 0.95), (-3.55, 0.60), (TOP, 0.05)], r(48, 12), at, 'y'), 0)
    collar = gun.drawing((MIDDLE[0], -4.45, MIDDLE[1]), (0, 0, 1), (1, 0, 0), (0, 1, 0))
    g.detail('core', 'gap', collar.shapes, [[polar(rr, a + d) for rr, d in ((1.12, -7), (1.45, -5), (1.45, 5), (1.12, 7))] for a in range(0, 360, 45)], 0.015)

    det.detonator(g)
    return g


def lens():
    """The core: pale, almost white in its middle, grey-blue at the rim."""
    n = sh.Nodes('lens')
    up = n('SeparateXYZ', {'Vector': n('NewGeometry')}, out=2)
    c = n.mix(n.ramp(up, -4.2, -3.5), (0.05, 0.09, 0.12), (0.52, 0.66, 0.74))
    c = n.mix(n.ramp(up, -3.6, -3.38), c, (0.90, 0.96, 1.0))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def materials():
    cyan, magenta = det.SCHEMES['swapmine']
    m = det.materials(cyan, magenta)
    m['gunmetal2'] = gun.polished('gunmetal2', (0.0030, 0.0033, 0.0040), (0.0085, 0.0092, 0.0110), (0.034, 0.037, 0.043), (0.20, 0.21, 0.23), 0.7, 0.26)
    m['lens'] = lens()
    m['lip'] = sh.flat('lip', (0.13, 0.145, 0.16))
    return m


JOINTS = {'detonator': 'g1_bone34'}         # all other parts: g0_bone33
SHINE = {'half_a': 14, 'half_b': 14, 'core': 18, 'base': 8, 'detonator': 12}
DETAIL = {'half_a': 1.9, 'half_b': 1.9, 'core': 1.2, 'base': 0.5, 'detonator': 0.75}
gun.SHAPE_COLOURS.update({'lens': (0.8, 0.95, 1.0)})


def lie_flat(part, o):
    """The thrown mine lies with its face to +y: turned so that `make`'s axes for guns (muzzle to -x, up +z) give that."""
    gun.place(o, Matrix(((0, -1, 0), (1, 0, 0), (0, 0, 1))))


if __name__ == '__main__':
    # Third person: 15 times the first person's, measured from the remote mine's two meshes.
    gun.make('swapmine', build, materials, 'tex_0D0D', JOINTS, SHINE, DETAIL, 0.0, 15.0, (126.2, 83.5, 101.5), 0.7, spare=('detonator',), tp_pose=lie_flat, fine=True,
             eye=((17.0, 22.6, 3.9), 67, (-6.8, -5.8, -4.5), (0.39, 0.24, -0.89)), lamps={'left': ((0.05, 0.6, 1.0), 7.0), 'right': ((1.0, 0.05, 0.55), 7.0)})
