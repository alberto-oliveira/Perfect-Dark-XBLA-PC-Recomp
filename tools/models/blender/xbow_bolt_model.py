# The Demolition Bow's bolt (the Detonator Crossbow in the code), made from scratch in Blender (headless).
# make_crossbow.py runs this.
#
#   blender --background --factory-startup --python xbow_bolt_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a slim dart. A thin graphite shaft with a small red lamp at its tail (what still shows when the bolt is
# stuck in a wall) and three small dark fins with an orange edge; the charge is a short sleek canister of dark metal
# with one orange band, behind a steel needle.
# It lies along z, the tip forward, its tail at 0; the crossbow's own bolt is 21.5 mesh units long. crossbow_model.py
# holds the same bolt twice: in the channel and in the hand.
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

LENGTH = 15.0


class Put(dm.Placed):
    """Makes the pieces where a matrix puts them."""
    def __init__(self, g, part, matrix): self.g, self.part, self.high, self.matrix, self.scale = g, part, g.high, matrix, 1.0


def bolt(gun_, part, matrix=None):
    g = Put(gun_, part, matrix or Matrix.Identity(4))
    r = lambda h, l: h if g.high else l
    at = (0, 0, 0)
    # The shaft: a red lamp at its tail (the game draws its glow, main.cpp PdXbowRender) in a steel nock.
    g.add(part, 'red', revolve([(0.0, 0.02), (0.04, 0.11), (0.14, 0.15), (0.45, 0.15)], r(24, 7), at, 'z', False), 0)
    g.add(part, 'steel', revolve([(0.35, 0.16), (0.42, 0.24), (0.85, 0.24), (1.05, 0.17)], r(28, 8), at), 0.02)
    g.add(part, 'graphite', revolve([(0.95, 0.17), (9.5, 0.17)], r(24, 6), at, 'z', False), 0)
    # Three fins: one up, two to the sides, swept back, with an orange edge.
    for a in (0, 118, -118):
        c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
        cut = lambda y, z0, z1, t: [(x * c + y * s, -x * s + y * c, z) for x, z in ((t, z0), (t, z1), (-t, z1), (-t, z0))]
        g.add(part, 'graphite', hard(rings([cut(0.12, 1.5, 4.6, 0.05), cut(0.54, 1.15, 3.1, 0.035)]), 25), 0.012)
        g.add(part, 'orange', hard(rings([cut(0.53, 1.16, 3.14, 0.04), cut(0.68, 1.03, 2.5, 0.03)]), 25), 0.010)
    # The charge: a collar, the canister with its band, and the needle.
    g.add(part, 'steel', revolve([(9.2, 0.19), (9.6, 0.30), (9.9, 0.34)], r(32, 10), at), 0.02)
    g.add(part, 'case', revolve([(9.85, 0.36), (10.0, 0.43), (12.5, 0.43), (13.1, 0.27)], r(36, 12), at), 0.02)
    g.detail(part, 'orange', revolve, [(10.5, 0.437), (11.0, 0.437)], 36, at, 'z', False)
    for z in (11.35, 11.7, 12.05): g.detail(part, 'gap', revolve, [(z, 0.436), (z + 0.12, 0.436)], 36, at, 'z', False)
    g.add(part, 'steel', revolve([(13.0, 0.27), (13.3, 0.21), (14.2, 0.11), (LENGTH, 0.01)], r(32, 10), at, 'z', False), 0)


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
    m['case'] = gun.clean('case', (0.060, 0.066, 0.075), 0.26, (0.55, 0.58, 0.62))
    m['ember'] = gun.shine_of('ember', (0.80, 0.16, 0.01))
    m['red'] = lamp_red()
    return m


gun.SHAPE_COLOURS.update({'case': (0.16, 0.17, 0.19), 'graphite': (0.04, 0.043, 0.047), 'orange': (0.85, 0.28, 0.03), 'red': (0.9, 0.03, 0.02), 'ember': (0.9, 0.3, 0.02)})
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
