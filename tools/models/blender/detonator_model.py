# The detonator the left hand holds beside the Swap Mine, the Drone's launcher and the Demolition Bow: one shape,
# in the colours of each (their scripts give the materials 'left' and 'right': the two lines of light).
#
#   blender --background --factory-startup --python detonator_model.py -- <out dir> [scheme] [tex_XXXX] [--quick] [--shape]
#
# It stands where the remote mine's detonator does: the grip in the hand, the head above it, the button at the
# back of the head, under the thumb. The player sees its back and its right side.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import clean_metal, revolve
from gun_kit import drawing, hard, neon
from shredder_model import Gun, circle, rect, rings, screws

X = 22.95                       # the grip's middle, across


def level(y, wide, back, front, cut, lean=0.0):
    """A level cut with cut corners, `wide` to each side, from z = back to front; `lean`: how much higher its front is."""
    ring = [(wide, back + cut), (wide, front - cut), (wide - cut, front), (-wide + cut, front), (-wide, front - cut), (-wide, back + cut), (-wide + cut, back), (wide - cut, back)]
    return [(X + x, y + lean * (z - back) / (front - back), z) for x, z in ring]


def detonator(g, part='detonator'):
    r = lambda h, l: h if g.high else l
    # The grip: rubber with a waist, between a steel collar and a gunmetal foot.
    g.add(part, 'rubber', rings([level(*p) for p in ((-10.9, 1.45, -0.7, 3.3, 0.8), (-9.0, 1.60, -0.8, 3.3, 0.9), (-7.2, 1.42, -0.6, 3.0, 0.8), (-5.4, 1.55, -0.8, 3.4, 0.8))]), 0.2)
    g.add(part, 'gunmetal', hard(rings([level(*p) for p in ((-11.8, 1.35, -0.6, 3.2, 0.7), (-11.4, 1.72, -1.0, 3.6, 0.8), (-10.7, 1.72, -1.0, 3.6, 0.8))]), 25), 0.10)
    g.add(part, 'steel', hard(rings([level(*p) for p in ((-5.6, 1.75, -1.0, 3.7, 0.8), (-5.0, 1.75, -1.0, 3.9, 0.8))]), 25), 0.08)
    for s in (1, -1):
        f = drawing((X + s * 1.55, 0, 0), (0, 0, 1), (0, 1, 0), (s, 0, 0))
        g.detail(part, 'gap', f.shapes, [rect(0.2, 2.4, -10.3 + k * 0.62, -10.05 + k * 0.62) for k in range(7)], 0.08)
    # The head: a wedge of gunmetal, its back cut at a slant for the button.
    head = [(-5.1, 1.55, -0.9, 3.9, 0.7), (-3.4, 2.05, -1.0, 5.4, 0.8), (-0.6, 2.25, -0.9, 6.1, 0.8, 0.5), (1.9, 1.75, 1.5, 6.0, 0.7, 0.8)]
    g.add(part, 'gunmetal', hard(rings([level(*p) for p in head]), 25), 0.14)
    for s in (1, -1):       # a plate of brushed steel on each side, with its line of light
        out = [(-4.2, 0.2), (-3.6, -0.3), (-1.2, -0.3), (0.9, 1.9), (0.9, 4.9), (-1.0, 5.3), (-3.0, 4.6), (-4.2, 3.4)]
        g.add(part, 'alloy', hard(rings([[(X + s * x, y, 2.4 + (z - 2.4) * k) for y, z in out] for x, k in ((1.6, 1.0), (2.42, 0.94))]), 25), 0.12)
        f = drawing((X + s * 2.42, 0, 0), (0, 0, 1), (0, 1, 0), (s, 0, 0))
        g.detail(part, 'black', f.shapes, [[(0.4, -1.5), (1.6, -0.2), (4.4, -0.2), (4.7, -1.1), (4.2, -1.5)]], 0.02)
        neon(g, part, f, [(0.4, -2.35), (3.2, -2.35), (4.0, -1.95), (4.7, -1.95)], 'left' if s > 0 else 'right', 0.26, 1.0)
        g.detail(part, 'gap', f.shapes, [rect(0.7 + k * 0.62, 1.0 + k * 0.62, -3.6, -2.95) for k in range(4)], 0.02)
        screws(g, part, f, [(0.1, -3.4), (4.3, 0.35)], 0.17)
    # The slanted back: from (y -0.6, z -0.9) up to (y 1.9, z 1.5). A round button in a steel ring, two short lights below.
    up = (0, 2.5, 2.4)
    f = drawing((X, -0.6, -0.9), (1, 0, 0), up, (0, 1, -1))
    middle = f.point(0, 1.75, 0)
    turn = (-43.8, 0, 0)
    for steps, material in (([(-0.4, 1.20), (0.30, 1.20), (0.42, 1.05), (0.42, 0.80)], 'steel'), ([(0.0, 0.82), (0.62, 0.82), (0.80, 0.62), (0.80, 0.05)], 'button')):
        g.add(part, material, gun.tilt(revolve(steps, r(40, 10), middle, 'y'), middle, turn), 0.05)
    back = drawing((X, 0, -0.95), (1, 0, 0), (0, 1, 0), (0, 0, -1))
    for side, colour in ((0.62, 'left'), (-0.62, 'right')): neon(g, part, back, [(side, -3.3), (side, -1.5)], colour, 0.34, 0.8, 0.06)
    # A short blade of an aerial in front, a light in its tip.
    g.add(part, 'gunmetal', hard(rings([[(X + sx * w, y, z) for sx, z in ((1, a), (1, b), (-1, b), (-1, a))] for y, w, a, b in ((1.6, 0.55, 3.6, 5.8), (3.4, 0.45, 4.1, 5.6), (5.6, 0.26, 4.7, 5.4))]), 25), 0.07)
    for s, colour in ((1, 'left'), (-1, 'right')):
        f = drawing((X + s * 0.36, 0, 0), (0, 0, 1), (0, 1, 0), (s, 0, 0))
        neon(g, part, f, [(5.0, 3.9), (5.1, 5.2)], colour, 0.20, 0, 0.09)


def materials(left, right, power=6.0):
    """What every model of these four has: gunmetal, brushed steel, and the detonator's two colours."""
    pale = lambda c: tuple(v + (1.0 - v) * 0.55 for v in c)
    return {'gunmetal': gun.polished('gunmetal', (0.006, 0.0065, 0.0075), (0.021, 0.023, 0.026), (0.080, 0.087, 0.096), (0.34, 0.36, 0.39), 0.7, 0.24),
            'alloy': gun.polished('alloy', (0.030, 0.034, 0.037), (0.078, 0.086, 0.092), (0.25, 0.27, 0.28), (0.80, 0.84, 0.86), 0.65),
            'steel': clean_metal('steel', (0.26, 0.28, 0.29), (0.40, 0.42, 0.43), 0.20, (0.92, 0.95, 0.96)), 'rubber': sh.rubber(),
            'black': sh.flat('black', (0.010, 0.011, 0.012)), 'gap': sh.flat('gap', (0.005, 0.005, 0.006)), 'lip': sh.flat('lip', (0.36, 0.40, 0.40)),
            'white': sh.flat('white', (0.66, 0.70, 0.72)), 'button': clean_metal('button', tuple(v * 0.35 for v in right), tuple(v * 0.6 for v in right), 0.3, pale(right)),
            **{name + end: gun.shine_of(name + end, c) for name, base in (('left', left), ('right', right)) for end, c in (('', base), ('_core', pale(base)))}}


gun.SHAPE_COLOURS.update({'gunmetal': (0.055, 0.060, 0.066), 'gunmetal2': (0.03, 0.033, 0.037), 'alloy': (0.30, 0.32, 0.33), 'black': (0.02, 0.02, 0.02), 'button': (0.8, 0.2, 0.1), 'white': (0.8, 0.8, 0.8)})


SCHEMES = {'swapmine': ((0.008, 0.30, 0.46), (0.40, 0.008, 0.21)), 'drone': ((0.78, 0.085, 0.010),) * 2, 'xbow': ((0.80, 0.20, 0.008), (0.62, 0.012, 0.006))}

if __name__ == '__main__':
    # On its own, for the weapons whose left hand has its own file: -- <out dir> <scheme> <texture slot>
    def build(high):
        g = Gun(high)
        detonator(g)
        return g
    left, right = next((c for name, c in SCHEMES.items() if name in sys.argv), SCHEMES['swapmine'])
    slot = next((a for a in sys.argv if a.startswith('tex_')), 'tex_0D96')
    bright = lambda c: tuple(v / max(c) for v in c)
    gun.make('detonator', build, lambda: materials(left, right), slot, {'detonator': 'g1_bone34'}, {'detonator': 12}, {}, 0.0, 1.0, (0, 0, 0), fine=True,
             eye=((14, 8, -20), 40, (9, -9, 23), (0, 1, 0)), lamps={'left': (bright(left), 6.0), 'right': (bright(right), 6.0)})
