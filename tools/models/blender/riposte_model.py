# The Riposte's model, made from scratch in Blender (headless). make_riposte.py runs this.
#
#   blender --background --factory-startup --python riposte_model.py -- <out dir> [--quick] [--no-render]
#
# The design: a Carrington Institute carbine. Shells of pale brushed metal over a gunmetal frame, and
# round the muzzle an open crown of four short emitter blades, which throw the barrier: a line of
# light runs from each to one of its corners (src/main.cpp, RiposteDrawLines). In the middle of the
# gun the shells part, and the capacitor shows: six glass cells between copper plates, from teal
# (empty) to amber (full), the barrier's own colours. It is a bullpup, as the K7 Avenger is: the
# power cell goes in behind the grip.
#
# How it is made: as the Shredder and the Charge Dart Rifle are, with their tools
# (shredder_model.py explains them). The gun is a list of pieces in the game's gun coordinates:
# x = left, y = up, z = forward, about x = 0; at the end everything moves by GUN_X, where the K7's
# body is. The K7's skeleton animates it:
#   joint 33   the gun's body
#   joint 39   the power cell in the gun (the K7's magazine)
#   joint 40   the one the left hand brings in a reload: the same shape, moved there by SPARE
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gemini_model as kit
import shredder_model as sh
from dart_model import above, clean_metal, clean_paint, left, light, revolve, right
from gemini_model import ARGS, OUT, fix_normals, join, modify, to_blender, triangles
from shredder_model import Face, Gun, box, rect, rings, screws, slab

SLOT = 'tex_0D89'
AXIS = 0.5            # the barrel's height
GUN_X = 24.0          # the middle of the K7's body, across
# How the K7's magazine lies in the left hand, from how it lies in the gun: a turn, and in the last
# column a move. Measured: the K7's mesh has the same magazine twice (joints 39 and 40), and this is
# the best fit of one to the other (within 0.0002).
SPARE = Matrix(((0.49235, -0.52867, 0.69144, 20.08173),
                (0.86637, 0.22130, -0.44770, -36.46948),
                (0.08367, 0.81947, 0.56698, 55.46436),
                (0, 0, 0, 1)))

sh.LETTERS.update({
    'R': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1.3, 6), (3, 6), (4, 5), (4, 3.6), (3, 2.7), (1.3, 2.7), (1.3, 3.6), (3, 3.6), (3, 5), (1.3, 5)], [(2, 2.4), (3.1, 2.4), (4, 0), (3, 0)]],
    '4': [[(0, 6), (1, 6), (1, 3), (4, 3), (4, 2), (0, 2)], [(2.6, 4.6), (3.6, 4.6), (3.6, 3.2), (2.6, 3.2)], [(2.6, 1.8), (3.6, 1.8), (3.6, 0), (2.6, 0)]],
    '9': [[(4, 0), (4, 5), (3, 6), (1, 6), (0, 5), (0, 3.3), (1, 2.5), (2.7, 2.5), (2.7, 3.4), (1, 3.4), (1, 5), (3, 5), (3, 0)]],
})


# ---- More ways to make a piece -----------------------------------------------------------------

def section(z, wide, low, high, cut, lean=0.0):
    """A cross-section with cut corners: half as wide as `wide`, from `low` to `high`. `lean`: how
    much further forward its top is."""
    points = [(wide, low + cut), (wide, high - cut), (wide - cut, high), (-wide + cut, high), (-wide, high - cut), (-wide, low + cut),
              (-wide + cut, low), (wide - cut, low)]
    return [(x, y, z + lean * (y - low) / (high - low)) for x, y in points]


def loft(*sections, closed=True): return rings([section(*s) for s in sections], closed)


def seam(sections, z, wide=0.13):
    """A dark joint round a loft of `sections`, at z along its middle."""
    for a, b in zip(sections, sections[1:]):
        if a[0] <= z <= b[0]:
            t = (z - a[0]) / (b[0] - a[0])
            w, low, high, cut, lean = (a[k] + (b[k] - a[k]) * t for k in range(1, 6))
            return loft(*[(z + e * wide / 2, w + 0.025, low - 0.025, high + 0.025, cut, lean) for e in (-1, 1)], closed=False)


def blade(a0, a1, steps, sides, centre=(0.0, AXIS)):
    """A piece of a ring round the barrel, from angle a0 to a1 (degrees, 0 = up, 90 = left):
    steps = its outline [(z, radius), ...]."""
    out = []
    for i in range(sides + 1):
        a = math.radians(a0 + (a1 - a0) * i / sides)
        out.append([(centre[0] + r * math.sin(a), centre[1] + r * math.cos(a), z) for z, r in steps])
    return rings(out)


# ---- The gun --------------------------------------------------------------------------------------

BLADES = [(38, 84), (98, 144), (216, 262), (276, 322)]    # the crown, one for each corner of the barrier: open at the top, for the sight
WINDOW = (-10.2, 1.2)       # where the shells part, from and to
CELLS = [(0.02, 0.50, 0.46), (0.05, 0.52, 0.36), (0.22, 0.52, 0.20), (0.50, 0.44, 0.07), (0.72, 0.33, 0.03), (0.85, 0.22, 0.02)]


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The frame everything hangs on: dark metal, seen between the shells.
    g.add('frame', 'metal', loft((-30.5, 1.9, -5.2, 2.4, 0.7), (-24, 2.2, -5.6, 2.8, 0.8), (-11.5, 2.2, -5.5, 2.8, 0.8)), 0.12)
    g.add('frame', 'metal', loft((-12.0, 1.7, -5.4, -2.5, 0.5), (3.0, 1.7, -5.2, -2.5, 0.5)), 0.10)      # under the window
    g.add('frame', 'metal', loft((2.4, 2.1, -4.6, 2.7, 0.8), (17.5, 1.75, -3.4, 2.2, 0.7)), 0.12)

    # The rear shell: pale metal, from the shoulder to the window; swept, wider in its middle.
    rear = [(-39.2, 1.75, -8.2, 2.0, 0.6, 0.0), (-36.5, 2.15, -8.6, 2.9, 0.8, 0.0), (-31.0, 2.35, -7.6, 3.5, 0.9, 1.0), (-26.5, 2.75, -4.2, 3.9, 1.0, 1.4),
            (-17.0, 2.95, -3.5, 4.0, 1.1, 1.8), (WINDOW[0] - 1.0, 2.8, -3.1, 3.8, 1.0, 1.8)]
    g.add('rear', 'pale', loft(*rear), 0.16)
    g.add('rear', 'steel', loft((WINDOW[0] - 1.2, 2.55, -2.9, 3.5, 0.9, 1.8), (WINDOW[0] - 0.4, 2.75, -3.1, 3.7, 1.0, 1.8), (WINDOW[0], 2.55, -2.9, 3.5, 0.9, 1.8)), 0.10)
    g.add('rear', 'rubber', loft((-40.1, 1.5, -8.0, 1.8, 0.6), (-39.0, 1.75, -8.3, 2.1, 0.7)), 0.18)
    for z in (-35.0, -27.6, -15.6): g.detail('rear', 'gap', seam, rear, z)
    # The spine: dark, down the middle of the shell to the shoulder, with a gauge under the player's
    # eyes: five lamps from teal to amber, as the capacitor's cells.
    g.add('spine', 'metal', slab([(-38.6, 1.6), (-38.6, 2.75), (-36.2, 3.25), (-31.0, 3.85), (-25.6, 4.3), (-24.4, 4.2), (-24.4, 3.2), (-31.0, 2.6)], 0.95), 0.12)
    slope = Vector((0, 4.3 - 3.85, -25.6 + 31.0)).normalized()
    f = Face((0.95, 4.3, -25.9), -slope, (-1, 0, 0))          # u runs back to the player: 0 to 5
    g.detail('spine', 'steel', f.raised, f.frame(0.3, 4.9, 0.3, 1.6, 0.16), 0.07)
    for k, lamp in enumerate(('cell0', 'cell2', 'cell3', 'cell4', 'cell5')):
        g.detail('spine', lamp, f.shapes, [rect(4.05 - k * 0.85, 4.65 - k * 0.85, 0.52, 1.38)], 0.03)
    f = Face((0.95, 3.85, -31.3), -Vector((0, 3.85 - 3.25, 36.2 - 31.0)).normalized(), (-1, 0, 0))
    g.detail('spine', 'gap', f.shapes, [rect(0.4 + k * 0.6, 0.7 + k * 0.6, 0.35, 1.55) for k in range(7)], 0.02)
    for side in (left, right):
        f = side(2.86, -3.0, -13.6 if side is left else -25.0)      # 11.4 long, 6 high; the shell bulges a little
        g.detail('rear', 'gap', f.shapes, [[(0.2, 1.15), (10.9, 0.9), (10.9, 1.0), (0.2, 1.25)]], 0.12)
        g.detail('rear', 'blue', f.shapes, [[(0.4, 1.7), (10.4, 1.4), (10.4, 1.95), (0.4, 2.25)]], 0.12)
        g.detail('rear', 'black', f.shapes, sh.lettering('R-49', 0.9 if side is left else 6.0, 2.9, 1.6), 0.14)
        g.detail('rear', 'gap', f.shapes, [[(7.0 - 6.2 * (side is right) + k * 0.8, 2.9), (7.4 - 6.2 * (side is right) + k * 0.8, 2.9), (8.0 - 6.2 * (side is right) + k * 0.8, 4.6),
                                            (7.6 - 6.2 * (side is right) + k * 0.8, 4.6)] for k in range(4)], 0.14)
        f = side(2.2, -7.4, -31.8 if side is left else -38.4)       # the stock: 6.6 long, 9 high
        g.detail('rear', 'steel', f.raised, [[(0.8, 4.8), (5.8, 4.8), (5.8, 8.4), (2.0, 8.4), (0.8, 7.2)] if side is left else [(0.8, 4.8), (5.8, 4.8), (5.8, 7.2), (4.6, 8.4), (0.8, 8.4)]], 0.12)
        g.detail('rear', 'gap', f.shapes, [rect(1.5, 5.1, 5.4 + k * 0.62, 5.7 + k * 0.62) for k in range(4)], 0.15)
        g.detail('rear', 'gap', f.shapes, [rect(0.2, 6.4, 3.4, 3.5)], 0.06)
        screws(g, 'rear', Face(f.point(0, 0, 0.03), f.u, f.v), [(0.9, 1.0), (5.7, 1.0)], 0.24)

    # The window: six glowing cells between copper plates, held by two steel bars.
    z0, z1 = WINDOW
    pitch = (z1 - z0) / 6
    for k in range(6):
        z = z0 + pitch * k
        g.add('cells', f'cell{k}', loft((z + 0.35, 2.15, -2.3, 3.0, 0.8, 1.6), (z + pitch - 0.05, 2.15, -2.3, 3.0, 0.8, 1.6), closed=False), 0)
        g.add('cells', 'copper', loft((z - 0.05, 2.45, -2.6, 3.3, 0.9, 1.7), (z + 0.45, 2.45, -2.6, 3.3, 0.9, 1.7)), 0.08)
    for x in (2.2, -2.2):
        g.add('cells', 'steel', rings([[(x + sx * 0.32, y + sy * 0.3, z + 0.9) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for z, y in ((z0 - 0.8, 0.5), (z1 + 0.8, 0.5))]), 0.08)

    # The front shell: pale metal, tapering to the barrel, with a collar of steel.
    front = [(WINDOW[1] + 0.6, 2.75, -2.9, 3.7, 1.0, 1.8), (7.0, 2.65, -2.6, 3.5, 1.0, 1.6), (13.0, 2.25, -1.9, 2.9, 0.9, 1.0), (16.8, 1.85, -1.4, 2.4, 0.8, 0.3)]
    g.add('front', 'pale', loft(*front), 0.16)
    g.add('front', 'steel', loft((WINDOW[1] - 0.2, 2.55, -2.8, 3.5, 0.9, 1.8), (WINDOW[1] + 0.2, 2.75, -3.0, 3.7, 1.0, 1.8), (WINDOW[1] + 0.9, 2.6, -2.8, 3.5, 0.9, 1.8)), 0.10)
    for side in (left, right):
        f = side(2.66, -2.2, 12.0 if side is left else 3.4)
        run = (lambda u: u) if side is left else (lambda u: 8.6 - u)      # u = 0 is the front end, on both sides
        put = lambda pts: [(run(u), v) for u, v in pts]
        g.detail('front', 'blue', f.shapes, [put([(1.6, 1.15), (8.4, 0.95), (8.4, 1.5), (1.6, 1.7)])], 0.13)
        g.detail('front', 'gap', f.shapes, [put([(2.6 + k * 0.9, 2.5), (3.0 + k * 0.9, 2.5), (3.6 + k * 0.9, 4.0), (3.2 + k * 0.9, 4.0)]) for k in range(5)], 0.10)

    g.detail('front', 'gap', seam, front, 9.6)
    # The handguard the left hand holds: rubber with ribs on a metal keel, a pale lip in front.
    ribs = [(-4.0, 1.7, -6.0, -2.6, 0.7), (-3.2, 2.2, -6.6, -2.4, 0.8)]
    for k in range(8): ribs += [(-2.6 + k * 2.2, 2.2, -6.6, -2.2, 0.8), (-2.2 + k * 2.2, 2.42, -6.95, -2.2, 0.9), (-1.0 + k * 2.2, 2.42, -6.95, -2.2, 0.9), (-0.6 + k * 2.2, 2.2, -6.6, -2.2, 0.8)]
    ribs += [(15.6, 2.1, -6.2, -2.0, 0.8), (16.2, 1.8, -5.6, -1.8, 0.7)]
    g.add('hold', 'rubber', loft(*ribs) if high else loft(ribs[0], (-2.6, 2.4, -6.9, -2.2, 0.9), (15.0, 2.4, -6.9, -2.2, 0.9), ribs[-1]), 0.05)
    g.add('hold', 'pale', loft((15.4, 2.3, -6.6, -1.6, 0.9, 1.0), (17.4, 2.2, -6.2, -1.4, 0.9, 1.4), (19.6, 1.3, -4.2, -1.4, 0.6, 1.0)), 0.14)
    g.add('hold', 'metal', loft((-9.6, 1.6, -5.2, -2.2, 0.5), (-8.4, 2.0, -6.4, -2.2, 0.7), (-3.4, 2.0, -6.6, -2.2, 0.7)), 0.12)
    for side in (left, right):
        f = side(2.0, -5.8, -3.8 if side is left else -8.2)
        g.detail('hold', 'steel', f.raised, f.frame(0.4, 4.0, 0.3, 3.0, 0.24), 0.10)
        screws(g, 'hold', f, [(2.2, 1.65)], 0.36)

    # The barrel, and the crown: a collar with four arms, a blade on each. Their insides glow.
    n = r(48, 12)
    g.add('barrel', 'metal', revolve([(15.5, 1.15), (25.6, 1.15)], n, (0, AXIS, 0), closed=False), 0)
    g.add('barrel', 'steel', revolve([(25.4, 1.1), (25.6, 1.55), (28.6, 1.55), (29.2, 1.2), (29.2, 0.75), (26.6, 0.65)], n, (0, AXIS, 0)), 0.08)
    g.detail('barrel', 'teal', revolve, [(26.7, 0.66), (26.75, 0.02)], 24, (0, AXIS, 0), 'z', False)
    for k in range(4): g.detail('barrel', 'copper', revolve, [(20.9 + k * 1.1, 1.16), (21.0 + k * 1.1, 1.36), (21.5 + k * 1.1, 1.36), (21.6 + k * 1.1, 1.16)], 48, (0, AXIS, 0), 'z', False)
    g.add('crown', 'metal', revolve([(16.6, 1.6), (17.0, 2.5), (19.4, 2.7), (20.0, 2.3), (20.0, 1.2)], n, (0, AXIS, 0)), 0.14)
    for a0, a1 in BLADES:
        m = (a0 + a1) / 2
        sides = r(24, 3)
        g.add('crown', 'steel', blade(m - 7, m + 7, [(18.0, 2.3), (19.6, 2.3), (22.6, 3.9), (22.6, 4.7), (20.8, 4.4)], r(8, 1)), 0.08)       # the arm
        g.add('blades', 'pale', blade(a0, a1, [(21.4, 4.25), (21.8, 4.95), (25.3, 5.40), (26.8, 5.10), (26.4, 4.75)], sides), 0.12)
        g.add('blades', 'metal', blade(a0 + 1, a1 - 1, [(21.4, 3.95), (21.6, 4.4), (25.9, 4.90), (26.2, 4.50)], sides), 0.06)
        g.add('blades', 'teal', blade(a0 + 5, a1 - 5, [(22.2, 3.88), (22.2, 4.15), (25.5, 4.50), (25.5, 4.20)], sides), 0)     # the light, inside
        g.detail('blades', 'teal', blade, a0 + 8, a1 - 8, [(22.7, 4.90), (22.7, 5.10), (23.2, 5.17), (23.2, 4.95)], 24)       # and a line of it outside
        g.detail('blades', 'blue', blade, a0 + 0.5, a1 - 0.5, [(24.3, 5.10), (24.3, 5.31), (24.9, 5.39), (24.9, 5.15)], 24)

    # The rail and the sight on top: two posts and a pane that glows faintly.
    g.add('rail', 'metal', slab([(-25.0, 3.6), (-24.0, 4.75), (6.0, 4.45), (7.6, 3.1)], 0.85), 0.10)
    top = above(0.85, 4.76, -11.0)
    g.detail('rail', 'gap', top.shapes, [rect(0.6 + k * 1.0, 1.0 + k * 1.0, 0.1, 1.6) for k in range(12)], 0.012)
    top = above(0.55, 4.62, 5.0)
    g.detail('rail', 'steel', top.raised, [rect(0.2, 5.4, 0.1, 1.0)], 0.10)
    for x in (1, -1): g.add('sight', 'metal', rings([[(x * 0.85, 4.3, -13.5), (x * 1.2, 4.3, -13.5), (x * 1.2, 4.3, -9.5), (x * 0.85, 4.3, -9.5)],
                                                    [(x * 0.95, 6.0, -12.6), (x * 1.25, 6.0, -12.6), (x * 1.25, 6.0, -10.8), (x * 0.95, 6.0, -10.8)]]), 0.08)
    g.add('sight', 'steel', slab([(4.4, 4.2), (5.0, 5.7), (5.5, 5.7), (6.3, 4.2)], 0.22), 0.04)
    g.detail('sight', 'teal', box, -0.10, 0.10, 5.2, 5.5, 4.55, 4.62)

    # The grip, where the K7's is, its guard and the trigger.
    def grip_ring(z, y, deep, wide, tilt):
        return [(sx * wide * a, y + deep * b * tilt, z + deep * b)
                for sx, a, b in ((1, 0.55, 1), (1, 1, 0.5), (1, 1, -0.5), (1, 0.55, -1), (-1, 0.55, -1), (-1, 1, -0.5), (-1, 1, 0.5), (-1, 0.55, 1))]
    g.add('grip', 'rubber', rings([grip_ring(-18.4, -4.6, 2.6, 1.55, 0.10), grip_ring(-19.0, -7.6, 2.1, 1.35, 0.15), grip_ring(-20.2, -11.4, 1.95, 1.35, 0.2),
                                   grip_ring(-21.2, -14.6, 2.1, 1.4, 0.22)]), 0.18)
    g.add('grip', 'pale', rings([grip_ring(-21.2, -14.5, 2.35, 1.6, 0.22), grip_ring(-21.5, -15.6, 2.4, 1.6, 0.22), grip_ring(-21.7, -16.3, 2.0, 1.3, 0.22)]), 0.12)
    bar = lambda pts, w, t: rings([[(w, y + dy * t, z + dz * t), (-w, y + dy * t, z + dz * t), (-w, y - dy * t, z - dz * t), (w, y - dy * t, z - dz * t)]
                                   for z, y, dz, dy in pts])
    g.add('guard', 'metal', bar([(-9.0, -5.6, 1, 0), (-9.6, -7.6, 0.8, 0.6), (-11.0, -8.6, 0.2, 1), (-14.6, -8.6, 0, 1), (-17.2, -8.0, -0.3, 1)], 0.7, 0.3), 0.07)
    g.add('guard', 'steel', bar([(-13.4, -5.2, 1, 0), (-13.8, -6.5, 1, 0.1), (-13.2, -7.6, 1, 0.3)], 0.34, 0.32), 0.05)

    # The power cell, in the gun and in the left hand: a pale block with a glowing slit.
    for part in ('mag', 'spare'):
        before = len(g.pieces)
        g.add(part, 'metal', loft((-38.2, 0.85, -12.0, -6.6, 0.25), (-31.4, 0.85, -12.0, -6.6, 0.25)), 0.08)
        g.add(part, 'pale', rings([[(sx * w, y, z) for sx, z in ((1, -31.2 - lean), (1, -38.4 - lean), (-1, -38.4 - lean), (-1, -31.2 - lean))] for y, w, lean in ((-11.2, 1.15, 0.0), (-17.4, 1.15, 0.5))]), 0.16)
        g.add(part, 'rubber', rings([[(sx * 1.25, y, z) for sx, z in ((1, -31.4), (1, -39.2), (-1, -39.2), (-1, -31.4))] for y in (-18.6, -17.2)]), 0.2)
        for side in (left, right):
            f = side(1.15, -16.8, -32.2 if side is left else -38.0)       # 5.8 long, 5.4 high
            g.detail(part, 'steel', f.raised, f.frame(0.9, 4.7, 0.5, 5.0, 0.3), 0.08)
            g.detail(part, 'gap', f.shapes, [rect(1.2, 4.4, 0.8, 4.7)], 0.02)
            g.detail(part, 'teal', f.shapes, [rect(1.5, 4.1, 1.05 + k * 0.74, 1.55 + k * 0.74) for k in range(5)], 0.03)
        if part == 'spare':     # to the left hand
            for _, _, o in g.pieces[before:]: place(o, SPARE)
    for _, _, o in g.pieces:    # to where the K7's body is
        for v in o.data.vertices: v.co.x += GUN_X
    return g


def place(o, matrix):
    """Moves a piece as `matrix` moves the K7's magazine (game coordinates, about the gun's middle)."""
    for v in o.data.vertices:
        p = matrix @ Vector((v.co.x + GUN_X, v.co.z, -v.co.y))
        v.co = to_blender((p.x - GUN_X, p.y, p.z))


JOINT = {'mag': 'g1_bone39', 'spare': 'g2_bone40'}  # all other parts: g0_bone33
SHINE = {'frame': 28, 'spine': 24, 'rear': 42, 'cells': 16, 'front': 42, 'barrel': 34, 'crown': 34, 'blades': 42, 'rail': 24, 'sight': 22, 'guard': 28, 'mag': 36, 'spare': 36}
DETAIL = {'rear': 1.3, 'spine': 1.7, 'cells': 1.4, 'front': 1.15, 'hold': 0.8, 'barrel': 0.7, 'crown': 0.8, 'blades': 1.1, 'rail': 1.1, 'sight': 0.9, 'grip': 0.7, 'guard': 0.7,
          'frame': 0.6, 'mag': 0.8, 'spare': 0.8}


def pale_metal(name, colour, light, edges):
    """The shells: pale metal, brushed along the gun, with a few thin scratches and bright edges (as
    gun_kit.py's skedar_metal, but clean)."""
    n = sh.Nodes(name)
    soft = n('Bevel', {'Radius': 0.6}, samples=8)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.22)
    c = n.mix(n.ramp(streaks, 0.28, 0.72), colour, light)
    c = n.mix(n.math('MULTIPLY', n.ramp(broad, 0.42, 0.68), 0.30), c, tuple(v * 0.60 for v in colour))
    thin = n('TexNoise', {'Vector': n('Mapping', {'Vector': pos, 'Rotation': (0.25, 0.0, 0.5), 'Scale': (7.0, 0.30, 7.0)}), 'Scale': 1.3, 'Detail': 3.0})
    c = n.mix(n.math('MULTIPLY', n.ramp(thin, 0.665, 0.69), 0.35), c, edges)
    c = n.mix(n.math('MULTIPLY', edge, 0.85), c, edges)
    c = n.mix(n.math('MULTIPLY', dirt, 0.75), c, tuple(v * 0.12 for v in colour))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.26, 'Metallic': 1.0, 'Normal': soft}))


def materials():
    return {'pale': pale_metal('pale', (0.42, 0.435, 0.44), (0.62, 0.635, 0.64), (0.98, 0.99, 1.0)), 'blue': clean_paint('blue', (0.012, 0.055, 0.20), (0.02, 0.085, 0.28)),
            'black': sh.flat('black', (0.020, 0.022, 0.026)), 'gap': sh.flat('gap', (0.008, 0.008, 0.009)), 'rubber': sh.rubber(),
            'metal': clean_metal('metal', (0.045, 0.050, 0.058), (0.080, 0.086, 0.096), 0.30, (0.42, 0.45, 0.49)),
            'steel': clean_metal('steel', (0.28, 0.30, 0.32), (0.42, 0.44, 0.46), 0.24, (0.92, 0.95, 0.97)),
            'copper': clean_metal('copper', (0.62, 0.25, 0.085), (0.85, 0.40, 0.16), 0.20, (1.0, 0.76, 0.46)),
            'teal': light('teal', (0.05, 0.78, 0.68), 0.45), **{f'cell{k}': light(f'cell{k}', c, 0.40) for k, c in enumerate(CELLS)}}


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sh.studio()
    sh.JOINT, sh.DETAIL = JOINT, DETAIL   # the Shredder's unwrap and bake look them up
    high, low = sh.by_part(build(True), materials()), sh.by_part(build(False))
    print(f'[riposte] {triangles(low.values())} triangles:', {n: triangles([o]) for n, o in low.items()})
    sh.unwrap(low)
    image = sh.bake(high, low, 'riposte')
    for o in high.values(): bpy.data.objects.remove(o)
    for name, o in low.items():  # one material for each reflection strength, all with the one texture
        look = SLOT + (f'_e{SHINE[name]}_m0' if SHINE.get(name) else '')
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get(look) or kit.game_material(image, look))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'riposte.blend'))
    if '--no-render' not in ARGS: kit.pictures([o for n, o in low.items() if n != 'spare'], os.path.join(OUT, 'view'))

    # Third person and pickup: without the spare cell, thinned out, as the K7's third-person model
    # lies: muzzle along -x, up +z.
    copies = []
    for name, o in low.items():
        if name == 'spare': continue
        c = o.copy()
        c.data = c.data.copy()
        bpy.context.scene.collection.objects.link(c)
        copies.append(c)
    tp = join(copies, 'g0_bone0')
    modify(tp, 'DECIMATE', ratio=0.6)
    for v in tp.data.vertices:
        x, y, z = v.co.x - GUN_X, v.co.z, -v.co.y
        v.co = to_blender((-z * TP_SCALE + TP_AT[0], -x * TP_SCALE + TP_AT[1], y * TP_SCALE + TP_AT[2]))
    tp.data.materials.clear()
    tp.data.materials.append(bpy.data.materials.get(SLOT) or kit.game_material(image, SLOT))
    fix_normals(tp)
    print(f'[riposte] third person: {triangles([tp])} triangles')
    kit.export([tp], os.path.join(OUT, 'riposte_tp.glb'))
    bpy.data.objects.remove(tp)

    by_joint = {}
    for name, o in low.items(): by_joint.setdefault(JOINT.get(name, 'g0_bone33'), []).append(o)
    kit.export([join(parts, joint) for joint, parts in by_joint.items()], os.path.join(OUT, 'riposte_fp.glb'))


# Measured from the K7's two meshes: first person z -39.6..31.7 and y -19.7..7.3 fall on the third
# person's x 305..-365 and z -162..92.
TP_SCALE, TP_AT = 9.40, (-67.5, -2.5, 23.3)

if __name__ == '__main__': main()
