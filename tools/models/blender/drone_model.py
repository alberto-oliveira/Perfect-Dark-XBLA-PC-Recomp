# The Drone's models, made from scratch in Blender (headless). make_drone.py runs this.
#
#   blender --background --factory-startup --python drone_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# This file makes the drone that flies, the "Hunter": a narrow armoured body in light steel, one big red-orange
# eye in front, two short swept wings with a glowing thruster each, a small gun under the chin. It looks along
# +z, as the CamSpy it stands in for (model 0x1A0), and is as large (19 x 9 x 14 mesh units), so it is as hard
# to hit as before. drone_launcher_model.py holds the same drone, folded.
import math
import os
import sys

from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import detonator_model as det
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import drawing, hard, loft, neon
from shredder_model import Gun, circle, rect, rings, screws

HINGE = 2.3                     # where the wings turn when they fold, from the middle
FOLD = 58                       # how far back, degrees


class Placed:
    """Makes the pieces `scale` times as large and `move`d, for a drone that is part of another model; `turn`ed
    about its left wing's hinge first."""
    def __init__(self, g, part, scale=1.0, move=(0, 0, 0), turn=0.0):
        self.g, self.part, self.high = g, part, g.high
        about = Matrix.Translation((HINGE, 0, 0))
        self.matrix = Matrix.Translation(move) @ Matrix.Scale(scale, 4) @ about @ Matrix.Rotation(math.radians(turn), 4, 'Y') @ about.inverted()
        self.scale = scale

    def put(self, obj): return gun.place(obj, self.matrix)
    def add(self, part, material, obj, bevel): self.g.add(part and self.part, material, self.put(obj), bevel * self.scale)
    def detail(self, part, material, shape, *args): self.g.detail(self.part, material, lambda *a: self.put(shape(*a)), *args)

    def done(self):
        for colour, lights in self.__dict__.get('neons', {}).items():       # (neon's lights for the bake)
            for p, strength in lights: self.g.__dict__.setdefault('neons', {}).setdefault(colour, []).append((tuple(self.matrix @ Vector(p)), strength))


def mirror(obj):
    """The same piece on the other side."""
    for v in obj.data.vertices: v.co.x = -v.co.x
    obj.data.flip_normals()
    return obj


class Mirrored:
    """Pieces made for the left side, put on the right."""
    def __init__(self, g): self.g, self.high = g, g.high
    def add(self, part, material, obj, bevel): self.g.add(part, material, mirror(obj), bevel)
    def detail(self, part, material, shape, *args): self.g.detail(part, material, lambda *a: mirror(shape(*a)), *args)

    def done(self):
        for colour, lights in self.__dict__.get('neons', {}).items():
            for (x, y, z), strength in lights: self.g.__dict__.setdefault('neons', {}).setdefault(colour, []).append(((-x, y, z), strength))


def body(g, part):
    r = lambda h, l: h if g.high else l
    hull = [(-6.2, 1.0, -0.8, 1.5, 0.4), (-4.4, 2.1, -1.9, 2.6, 0.8), (1.4, 2.75, -2.5, 3.1, 1.1), (4.4, 2.5, -2.4, 2.5, 1.0), (5.3, 2.2, -2.1, 2.1, 0.9)]
    g.add(part, 'armour', hard(loft(*hull), 25), 0.12)
    for z in (-1.9, 3.3): g.detail(part, 'gap', gun.seam, hull, z, 0.16)
    # The eye in its dark socket.
    g.add(part, 'gunmetal', revolve([(4.9, 2.35), (5.9, 2.35), (6.35, 2.05), (6.35, 1.70), (5.7, 1.62)], r(48, 14), (0, 0, 0)), 0.07)
    g.add(part, 'eye', revolve([(5.6, 1.68), (6.2, 1.56), (6.75, 1.15), (7.05, 0.55), (7.1, 0.05)], r(48, 14), (0, 0, 0)), 0)
    # The brow: a plate over the eye, a hunter's frown.
    brow = [(-1.0, 1.0, 2.7, 3.5, 0.2), (3.0, 2.0, 2.3, 3.75, 0.4), (5.4, 2.3, 1.7, 3.05, 0.4), (7.0, 1.4, 1.45, 1.95, 0.15)]
    g.add(part, 'armour', hard(loft(*brow), 25), 0.10)
    f = gun.crown(brow[0], brow[1])
    g.detail(part, 'gap', f.shapes, [[(-0.2 + k * 0.7, -0.55), (0.1 + k * 0.7, -0.55), (0.1 + k * 0.7, 0.55), (-0.2 + k * 0.7, 0.55)] for k in range(4)], 0.02)
    neon(g, part, gun.crown(brow[1], brow[2]), [(3.6, 0), (4.9, 0)], 'left', 0.3, 0.5)
    # The spine, down to a short fin at the back.
    g.add(part, 'gunmetal', hard(loft((-6.8, 0.30, 0.6, 3.4, 0.1, -1.2), (-3.4, 0.55, 1.6, 3.4, 0.2, -1.0), (-0.6, 0.55, 2.4, 3.3, 0.2)), 25), 0.06)
    for s in (1, -1):
        f = gun.flank(s, hull[1], hull[2])
        g.detail(part, 'black', f.shapes, [[(-1.2, -1.0), (1.0, -1.2), (1.0, 1.5), (-1.2, 1.4)]], 0.02)
        g.detail(part, 'gunmetal', f.raised, [rect(-0.95 + k * 0.62, -0.60 + k * 0.62, -0.8, 1.2) for k in range(3)], 0.08)
        f = gun.flank(s, hull[2], hull[3])
        neon(g, part, f, [(2.0, -0.9), (2.9, -0.9)], 'left', 0.24, 0.4)
        screws(g, part, f, [(1.8, 1.3), (3.9, 1.0), (3.9, -1.0)], 0.16)
        f = gun.corner(s, hull[2], hull[3])
        g.detail(part, 'gap', f.shapes, [rect(1.8, 3.0, 0.5, 0.62)], 0.02)
    # The gun under the chin: a dark block and two short barrels.
    chin = [(-2.2, 0.8, -3.1, -1.6, 0.3), (-0.8, 1.15, -3.7, -1.8, 0.4), (2.6, 1.05, -3.6, -1.8, 0.4), (3.2, 0.8, -3.3, -1.9, 0.3)]
    g.add(part, 'gunmetal', hard(loft(*chin), 25), 0.07)
    for x in (0.45, -0.45):
        g.add(part, 'steel', revolve([(3.0, 0.27), (5.4, 0.27), (5.5, 0.36), (6.3, 0.36), (6.3, 0.05)], r(20, 6), (x, -2.85, 0)), 0.03)


def wing(g, part):
    """The left one: a swept blade with its thruster under it."""
    r = lambda h, l: h if g.high else l
    cut = lambda x, y, front, back, thick: [(x, y + a * thick, front + (back - front) * t) for t, a in ((0, 0), (0.16, 1), (0.80, 0.8), (1, 0), (0.80, -0.8), (0.16, -1))]
    g.add(part, 'gunmetal', hard(rings([cut(1.6, 0.5, 2.0, -3.2, 0.75), cut(3.3, 0.45, 1.7, -3.4, 0.6)]), 25), 0.06)
    g.add(part, 'armour', hard(rings([cut(3.2, 0.45, 2.4, -3.6, 0.50), cut(6.2, 0.1, 0.4, -4.9, 0.38), cut(9.6, -0.75, -3.4, -6.9, 0.10)]), 20), 0.05)
    # Its top: a darker panel, a line of light along the front edge. (u = z, v = x)
    top = gun.between((3.3, 0.45 + 0.42, 0), (3.3, 0.45 + 0.42, 1), (3.0, -0.42, 0), (0, 1, 0))
    g.detail(part, 'gap', top.shapes, [[(-2.4, 0.5), (0.3, 0.5), (-0.9, 2.5), (-3.3, 2.5)]], 0.05)
    g.detail(part, 'gunmetal', top.raised, [[(-2.2, 0.65), (0.1, 0.65), (-0.95, 2.35), (-3.0, 2.35)]], 0.12)
    # The thruster.
    at = (5.7, -0.35, 0)
    g.add(part, 'gunmetal', revolve([(-5.6, 1.00), (-4.9, 1.18), (-1.2, 1.18), (0.4, 0.85), (1.3, 0.3)], r(40, 10), at), 0.06)
    g.add(part, 'steel', revolve([(-5.9, 0.82), (-6.3, 0.90), (-6.3, 1.08), (-5.5, 1.12), (-5.2, 0.9)], r(40, 10), at), 0.04)
    g.add(part, 'jet', revolve([(-5.95, 0.82), (-6.02, 0.05)], r(40, 10), at), 0)
    g.detail(part, 'gap', revolve, [(-3.6, 1.20), (-3.45, 1.20)], 40, at, 'z', False)
    for k in range(8):
        a = math.radians(k * 45)
        p = (at[0] + 1.18 * math.sin(a), at[1] + 1.18 * math.cos(a), 0)
        f = drawing(p, (0, 0, 1), (math.cos(a), -math.sin(a), 0), (math.sin(a), math.cos(a), 0))
        g.detail(part, 'gap', f.shapes, [rect(-3.0, -1.7, -0.12, 0.12)], 0.03)


def drone(g, part='drone', scale=1.0, move=(0, 0, 0), fold=0.0):
    """Every piece of it: on a part of its own, or in another model."""
    main = Placed(g, part, scale, move)
    body(main, part)
    main.done()
    left = Placed(g, part, scale, move, fold)
    wing(left, part)
    left.done()
    # The right wing: made as the left one at the middle, then mirrored to its side.
    other = Mirrored(g)
    side = Placed(other, part, scale, (-move[0], move[1], move[2]), fold)
    wing(side, part)
    side.done()
    other.done()


def eye(name='eye', middle=(0.0, 0.0), front=7.1, size=1.0):
    """The big lens: deep red at its rim, red-orange, a hot small middle (`middle`, `front`, `size`: where the drone is)."""
    n = sh.Nodes(name)
    pos = n('NewGeometry')
    away = n('VectorMath', {0: n('Mapping', {'Vector': pos, 'Scale': (1, 0, 1), 'Location': (-middle[0], 0, -middle[1])})}, operation='LENGTH', out=1)
    t = n.math('DIVIDE', away, 1.65 * size)
    c = n.mix(n.ramp(t, 1.0, 0.62), (0.055, 0.004, 0.001), (0.80, 0.075, 0.006))
    c = n.mix(n.ramp(t, 0.62, 0.60), c, (0.16, 0.012, 0.002))        # a ring in the glass
    c = n.mix(n.ramp(t, 0.55, 0.52), c, (1.0, 0.13, 0.012))
    c = n.mix(n.ramp(t, 0.34, 0.10), c, (1.0, 0.72, 0.38))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


ORANGE = (0.78, 0.085, 0.010)       # the drone's beam, 0xFF5A1E, a little deeper


def materials():
    m = det.materials(ORANGE, ORANGE)
    m['armour'] = gun.polished('armour', (0.085, 0.094, 0.106), (0.190, 0.207, 0.226), (0.34, 0.36, 0.385), (0.72, 0.76, 0.80), 0.6, 0.30)
    m['eye'] = eye()
    m['jet'] = gun.shine_of('jet', (1.0, 0.24, 0.045))
    return m


gun.SHAPE_COLOURS.update({'armour': (0.45, 0.48, 0.52), 'eye': (1.0, 0.2, 0.03), 'jet': (1.0, 0.4, 0.1)})
LAMPS = {'left': ((1.0, 0.22, 0.04), 5.0), 'right': ((1.0, 0.22, 0.04), 5.0)}

if __name__ == '__main__':
    def build(high):
        g = Gun(high)
        drone(g)
        return g
    # (Its "third person" is not used: make_drone.py takes drone_fp.glb, whose mesh has no skeleton.)
    gun.make('drone', build, materials, 'tex_0D18', {'drone': 'g0_bone0'}, {'drone': 14}, {}, 0.0, 10.0, (0, 0, 0), fine=True, eye=((3, 1.0, 30), 40, (-0.1, 0, -1), (0, 1, 0)), lamps=LAMPS)
