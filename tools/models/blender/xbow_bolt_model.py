# The Demolition Bow's bolt (the Detonator Crossbow in the code), made from scratch in Blender (headless).
# make_crossbow.py runs this.
#
#   blender --background --factory-startup --python xbow_bolt_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a graphite shaft with three short fins, and a fat charge behind the tip: an orange canister with
# dark bands, a red light round its back (what still shows when the bolt is stuck in a wall) and a red lamp as its tip.
# It lies along z, the tip forward, as long as the crossbow's own bolt (21.5 mesh units). crossbow_model.py holds
# the same bolt twice: in the channel and in the hand.
import math
import os
import sys

from mathutils import Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import detonator_model as det
import drone_model as dm
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import hard
from shredder_model import Gun, rings

LENGTH = 21.5


class Put(dm.Placed):
    """Makes the pieces where a matrix puts them."""
    def __init__(self, g, part, matrix): self.g, self.part, self.high, self.matrix, self.scale = g, part, g.high, matrix, 1.0


def bolt(gun_, part, matrix=None):
    g = Put(gun_, part, matrix or Matrix.Identity(4))
    r = lambda h, l: h if g.high else l
    at = (0, 0, 0)
    # The shaft: a steel nock, graphite, a steel collar where the charge begins.
    g.add(part, 'steel', revolve([(0.0, 0.30), (0.2, 0.46), (1.3, 0.46), (1.5, 0.34)], r(28, 7), at), 0.03)
    g.add(part, 'graphite', revolve([(1.4, 0.34), (12.8, 0.34)], r(28, 7), at, 'z', False), 0)
    for z in (6.4, 7.0): g.detail(part, 'ember', revolve, [(z, 0.355), (z + 0.28, 0.355)], 28, at, 'z', False)
    # Three fins: one up, two to the sides, swept back.
    for a in (0, 118, -118):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        blade = [[(x * c + y * s, -x * s + y * c, z) for x, y, z in ((0.10, 0.25, z0), (0.10, 0.25, z1), (-0.10, 0.25, z1), (-0.10, 0.25, z0))] for z0, z1 in ((1.5, 5.6),)][0]
        tip = [(x * c + y * s, -x * s + y * c, z) for x, y, z in ((0.05, 1.35, 1.0), (0.05, 1.35, 3.3), (-0.05, 1.35, 3.3), (-0.05, 1.35, 1.0))]
        g.add(part, 'orange', hard(rings([blade, tip]), 25), 0.02)
    # The charge.
    g.add(part, 'steel', revolve([(12.2, 0.42), (12.6, 0.80), (13.3, 0.80)], r(36, 10), at), 0.04)
    g.add(part, 'red', revolve([(13.2, 0.88), (13.75, 0.88)], r(36, 10), at, 'z', False), 0)
    g.add(part, 'orange', revolve([(13.7, 0.86), (13.9, 1.04), (18.1, 1.04), (18.3, 0.90)], r(36, 10), at), 0.04)
    for z in (14.7, 17.0): g.detail(part, 'black', revolve, [(z, 1.055), (z + 0.5, 1.055)], 36, at, 'z', False)
    g.add(part, 'graphite', revolve([(18.2, 0.90), (18.5, 0.92), (19.2, 0.74), (19.4, 0.60)], r(36, 10), at), 0.04)
    g.add(part, 'red', revolve([(19.3, 0.60), (20.0, 0.56), (20.9, 0.36), (21.4, 0.12), (LENGTH, 0.02)], r(36, 10), at, 'z', False), 0)


def lamp_red():
    """The lamp: deep red with a hot heart towards its tip and in the middle of what is seen."""
    n = sh.Nodes('red')
    facing = n('LayerWeight', {'Blend': 0.35}, out=1)
    c = n.mix(n.ramp(facing, 0.0, 0.75), (1.0, 0.10, 0.045), (0.36, 0.006, 0.004))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


ORANGE, RED = det.SCHEMES['xbow']


def materials():
    m = det.materials(ORANGE, RED)
    m['graphite'] = gun.polished('graphite', (0.0040, 0.0045, 0.0050), (0.0130, 0.0140, 0.0155), (0.050, 0.054, 0.060), (0.24, 0.25, 0.27), 0.7, 0.28)
    # Painted metal: the paint's own colour, chipped to a paler orange on the edges.
    m['orange'] = gun.polished('orange', (0.16, 0.030, 0.002), (0.46, 0.100, 0.005), (0.74, 0.21, 0.020), (0.95, 0.48, 0.16), 0.55, 0.34)
    m['ember'] = gun.shine_of('ember', (0.80, 0.16, 0.01))
    m['red'] = lamp_red()
    return m


gun.SHAPE_COLOURS.update({'graphite': (0.04, 0.043, 0.047), 'orange': (0.85, 0.28, 0.03), 'red': (0.9, 0.03, 0.02), 'ember': (0.9, 0.3, 0.02)})
LAMPS = {'left': ((1.0, 0.35, 0.03), 5.0), 'right': ((1.0, 0.05, 0.03), 5.0)}

if __name__ == '__main__':
    def build(high):
        g = Gun(high)
        bolt(g, 'bolt')
        return g
    # The game's bolt model is ten times as large as the bolt in the gun, and its mesh has no skeleton, as a gun's third
    # person: `make` does that. `along` undoes its turn for guns (muzzle to -x, up +z), so the tip stays forward.
    def along(part, o): gun.place(o, Matrix(((0, -1, 0), (0, 0, 1), (-1, 0, 0))))
    gun.make('xbow_bolt', build, materials, 'tex_0D97', {'bolt': 'g0_bone0'}, {'bolt': 12}, {}, 0.0, 10.0, (0, 0, 0), 1.0, tp_pose=along, eye=((14, 8, 22), 40, (-10, -6, -8), (0, 1, 0)), lamps=LAMPS)
