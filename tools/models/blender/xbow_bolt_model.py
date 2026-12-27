# The Demolition Bow's bolt (the Detonator Crossbow in the code), made from scratch in Blender (headless).
# make_crossbow.py runs this.
#
#   blender --background --factory-startup --python xbow_bolt_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a thin graphite shaft with three short fins and a red light at its tail (what still shows when the
# bolt is stuck in a wall), and a charge behind the steel tip: an orange canister with dark bands.
# It lies along z, the tip forward, a little shorter than the crossbow's own bolt (21.5 mesh units). crossbow_model.py holds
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

LENGTH = 18.0


class Put(dm.Placed):
    """Makes the pieces where a matrix puts them."""
    def __init__(self, g, part, matrix): self.g, self.part, self.high, self.matrix, self.scale = g, part, g.high, matrix, 1.0


def bolt(gun_, part, matrix=None):
    g = Put(gun_, part, matrix or Matrix.Identity(4))
    r = lambda h, l: h if g.high else l
    at = (0, 0, 0)
    # The shaft: a red light at its tail (the game draws its glow, main.cpp PdXbowRender) in a steel ring, graphite,
    # a steel collar where the charge begins.
    g.add(part, 'red', revolve([(0.0, 0.05), (0.05, 0.30), (0.5, 0.40), (1.5, 0.40)], r(32, 9), at, 'z', False), 0)
    g.add(part, 'steel', revolve([(1.4, 0.40), (1.5, 0.50), (2.1, 0.50), (2.3, 0.28)], r(32, 9), at), 0.03)
    g.add(part, 'graphite', revolve([(2.2, 0.26), (11.0, 0.26)], r(28, 7), at, 'z', False), 0)
    for z in (6.6, 7.1): g.detail(part, 'ember', revolve, [(z, 0.275), (z + 0.24, 0.275)], 28, at, 'z', False)
    # Three fins: one up, two to the sides, swept back.
    for a in (0, 118, -118):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        turned = lambda points: [(x * c + y * s, -x * s + y * c, z) for x, y, z in points]
        root = turned(((0.08, 0.20, 2.5), (0.08, 0.20, 5.8), (-0.08, 0.20, 5.8), (-0.08, 0.20, 2.5)))
        tip = turned(((0.04, 1.02, 2.1), (0.04, 1.02, 3.9), (-0.04, 1.02, 3.9), (-0.04, 1.02, 2.1)))
        g.add(part, 'orange', hard(rings([root, tip]), 25), 0.02)
    # The charge.
    g.add(part, 'steel', revolve([(10.6, 0.32), (11.0, 0.60), (11.5, 0.60)], r(36, 10), at), 0.03)
    g.add(part, 'orange', revolve([(11.4, 0.62), (11.6, 0.76), (15.0, 0.76), (15.2, 0.66)], r(36, 10), at), 0.03)
    for z in (12.2, 14.0): g.detail(part, 'black', revolve, [(z, 0.772), (z + 0.4, 0.772)], 36, at, 'z', False)
    g.add(part, 'graphite', revolve([(15.1, 0.66), (15.4, 0.68), (16.0, 0.54), (16.2, 0.42)], r(36, 10), at), 0.03)
    g.add(part, 'steel', revolve([(16.1, 0.42), (16.8, 0.36), (17.6, 0.18), (LENGTH, 0.02)], r(36, 10), at, 'z', False), 0)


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
