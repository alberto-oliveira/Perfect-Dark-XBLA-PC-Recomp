# The Charge Dart Rifle's model, made from scratch in Blender (headless). make_dart.py runs this.
#
#   blender --background --factory-startup --python dart_model.py -- <out dir> [--quick] [--no-render]
#
# The design: industrial, but well kept. Glossy ochre plates over dark metal and polished copper: a square block at the back with five
# lamps (the charge's levels), an open middle where three copper coils sit between two rails, a
# heavy angular housing in front, four prongs at the muzzle. On the left flank is the INTAKE: an
# open socket, ringed by copper contacts and ceramic insulators, where the reload pushes the
# energy cell in.
#
# How it is made: as the Shredder is, with its tools (shredder_model.py explains them). The gun is
# a list of pieces in the game's gun coordinates: x = left, y = up, z = forward. The FarSight's
# skeleton animates it, so what moves sits where the FarSight's parts are:
#   joint 33     the gun's body
#   joints 35-42 the four prongs: a base and a tip each (top, bottom, left, right)
#   joints 43-44 the intake's contact ring and its insulators: once the cell is in, the reload
#                moves them out of the gun by 4 and 5 units and back (the FarSight's gills), as if
#                the socket gripped the cell and drew it in
#   joint 47     the cell in the left hand (the FarSight's orb)
import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gemini_model as kit
import shredder_model as sh
from gemini_model import ARGS, OUT, Nodes, fix_normals, join, modify, to_blender, triangles
from shredder_model import Face, Gun, box, circle, make_object, rect, rings, screws, shell, slab

SLOT = 'tex_0D87'
AXIS = 13.7                 # the barrel's height
PORT = (16.3, 19.0)         # the intake's middle: y, z (measured: where the reload takes the orb)
CELL = (22.13, -3.51, 19.8)  # the cell's middle, where the FarSight's orb is

sh.LETTERS.update({
    'C': [[(4, 6), (1, 6), (0, 5), (0, 3.4), (1, 3.4), (1, 5), (4, 5)], [(0, 2.8), (0, 0.8), (1, 0), (4, 0), (4, 1), (1, 1), (1, 2.8)]],
    'D': [[(0, 6), (3, 6), (4, 5), (4, 3.4), (3, 3.4), (3, 5), (0, 5)], [(4, 2.8), (4, 1), (3, 0), (0, 0), (0, 1), (3, 1), (3, 2.8)],
          [(0, 1.3), (1, 1.3), (1, 4.7), (0, 4.7)]],
    '4': [[(0, 6), (1, 6), (1, 3), (4, 3), (4, 2), (0, 2)], [(2.6, 4.6), (3.6, 4.6), (3.6, 3.2), (2.6, 3.2)], [(2.6, 1.8), (3.6, 1.8), (3.6, 0), (2.6, 0)]],
    '8': [[(1, 6), (3, 6), (4, 5), (4, 3.4), (3, 3.4), (3, 5), (1, 5), (1, 3.4), (0, 3.4), (0, 5)],
          [(0, 2.8), (0, 1), (1, 0), (3, 0), (4, 1), (4, 2.8), (3, 2.8), (3, 1), (1, 1), (1, 2.8)],
          [(1, 2.6), (3, 2.6), (3, 3.6), (1, 3.6)]],
})


# ---- More ways to make a piece -----------------------------------------------------------------

def revolve(steps, sides, at, axis='z', closed=True):
    """Round about an axis through `at`: steps = [(how far along it, radius), ...]."""
    turn = math.pi / sides
    def place(a, r, i):
        c, s = r * math.cos(turn + 2 * math.pi * i / sides), r * math.sin(turn + 2 * math.pi * i / sides)
        x, y, z = {'x': (a, s, c), 'y': (c, a, s), 'z': (c, s, a)}[axis]
        return (at[0] + x, at[1] + y, at[2] + z)
    return rings([[place(a, r, i) for i in range(sides)] for a, r in steps], closed)


def hoop(radius, thick, sides, at, axis, section=4):
    """A ring of wire about an axis."""
    steps = [(thick * math.sin(math.pi / section + 2 * math.pi * k / section),
              radius + thick * math.cos(math.pi / section + 2 * math.pi * k / section)) for k in range(section + 1)]
    return revolve(steps, sides, at, axis, closed=False)


def pipe(points, radius, sides, steps):
    """A cable through `points`."""
    path = [Vector(kit.spline(points, k / steps)) for k in range(steps + 1)]
    sections = []
    for k, p in enumerate(path):
        along = (path[min(k + 1, steps)] - path[max(k - 1, 0)]).normalized()
        u = along.cross(Vector((1, 0, 0.01))).normalized()
        v = along.cross(u)
        sections.append([tuple(p + (u * math.cos(2 * math.pi * i / sides) + v * math.sin(2 * math.pi * i / sides)) * radius) for i in range(sides)])
    return rings(sections)


def turned(shape, k, count, at):
    """A box (x0, x1, y0, y1, z0, z1) about the x axis through `at`, turned to place k of count."""
    x0, x1, y0, y1, z0, z1 = shape
    a = 2 * math.pi * k / count
    c, s = math.cos(a), math.sin(a)
    corner = lambda x, y, z: (at[0] + x, at[1] + y * c - z * s, at[2] + y * s + z * c)
    return rings([[corner(x, y0, z0), corner(x, y1, z0), corner(x, y1, z1), corner(x, y0, z1)] for x in (x0, x1)])


# ---- The gun --------------------------------------------------------------------------------------

# Outlines, seen from the front; the left half is mirrored.
def mirrored(half): return half + [(-x, y) for x, y in reversed(half)]


REAR = mirrored([(2.2, 20.9), (4.3, 18.9), (4.3, 9.2), (3.3, 7.9)])
CORE = mirrored([(1.7, 18.2), (2.6, 17.2), (2.6, 10.6), (1.9, 9.8)])
FRONT = mirrored([(1.9, 22.2), (4.9, 19.9), (6.3, 15.0), (5.4, 8.6), (3.0, 5.8)])
CAP = [(-2.0, 22.4), (2.0, 22.4), (4.6, 21.1), (4.6, 20.5), (-4.6, 20.5), (-4.6, 21.1)]      # the armour over the intake
SOLE = [(-4.6, 11.6), (4.6, 11.6), (4.6, 10.6), (2.8, 8.4), (-2.8, 8.4), (-4.6, 10.6)]       # and under it
BLOCK = (11.0, 31.0)     # the intake's part of the gun, from and to
COILS = (35.0, 41.5, 48.0)
HOUSE = (52.0, 71.5)     # the front housing
SHELF = 73.4             # where the prongs start


def left(x, y, z): return Face((x, y, z), (0, 0, -1), (0, 1, 0))    # to draw on the left side; u runs backwards
def right(x, y, z): return Face((-x, y, z), (0, 0, 1), (0, 1, 0))
def above(x, y, z): return Face((x, y, z), (0, 0, -1), (-1, 0, 0))  # u backwards, v from left to right


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The square block at the back: ochre between two steel frames.
    middle = (0.0, 14.3)
    g.add('rear', 'steel', shell(REAR, [(-18.4, 0.86), (-17.6, 1.0), (-15.6, 1.0), (-15.6, 0.94)], middle), 0.16)
    g.add('rear', 'ochre', shell(REAR, [(-15.7, 0.95), (-6.6, 0.95)], middle, False), 0.10)
    g.add('rear', 'steel', shell(REAR, [(-6.7, 0.94), (-6.7, 1.0), (-5.0, 1.0), (-4.2, 0.86)], middle), 0.16)
    top = above(2.05, 14.3 + (20.9 - 14.3) * 0.95, -6.9)   # right under the player's eyes
    g.detail('rear', 'gap', top.shapes, top.frame(0.3, 8.4, 0.15, 3.95, 0.09))
    for k, lamp in enumerate(('lamp1', 'lamp2', 'lamp3', 'lamp4', 'lamp5')):  # the five levels
        g.detail('rear', 'steel', top.raised, top.frame(6.95 - k * 1.35, 7.95 - k * 1.35, 1.15, 2.95, 0.2), 0.10)
        g.detail('rear', lamp, top.shapes, [rect(7.13 - k * 1.35, 7.77 - k * 1.35, 1.33, 2.77)], 0.03)
    for side in (left, right):
        f = side(4.3 * 0.95, 10.2, -6.9 if side is left else -15.4)     # 8.5 long, 7.3 high
        g.detail('rear', 'gap', f.shapes, f.frame(0.3, 8.2, 0.3, 6.9, 0.09))
        g.detail('rear', 'steel', f.raised, f.frame(1.0, 5.4, 1.0, 5.6, 0.22), 0.14)   # the vent
        g.detail('rear', 'gap', f.shapes, [rect(1.2, 5.2, 1.2, 5.4)], 0.02)
        g.detail('rear', 'metal', f.raised, [rect(1.2, 5.2, 1.45 + k * 0.78, 1.85 + k * 0.78) for k in range(5)], 0.10)
        # the warning: a black triangle with a bolt
        g.detail('rear', 'black', f.shapes, [[(5.9, 3.6), (7.9, 3.6), (6.9, 5.5)]], 0.022)
        g.detail('rear', 'ochre', f.shapes, [[(6.98, 5.0), (6.6, 4.3), (6.86, 4.3), (6.72, 3.8), (7.2, 4.45), (6.94, 4.45)]], 0.034)
        g.detail('rear', 'black', f.shapes, [rect(5.95, 7.85, 2.75, 2.95), rect(5.95, 7.3, 2.3, 2.5), rect(5.95, 7.6, 1.85, 2.05)], 0.022)
        screws(g, 'rear', f, [(0.75, 0.75), (0.75, 6.4), (7.75, 0.75), (7.75, 6.4)], 0.2)
        for z0, z1 in ((-17.4, -15.7), (-6.6, -5.1)):
            f = side(4.3, 10.2, z1 if side is left else z0)
            screws(g, 'rear', f, [((z1 - z0) / 2, 1.0), ((z1 - z0) / 2, 6.6)], 0.24)
            g.detail('rear', 'gap', f.shapes, [rect(0.1, z1 - z0 - 0.1, 3.6, 3.72), rect(0.1, z1 - z0 - 0.1, 4.0, 4.12)])
    # the end plate: rubber, for the shoulder
    g.add('rear', 'rubber', rings([[(sx * 2.6, y, z) for sx, y in ((-1.15, 9.4), (1.15, 9.4), (1.15, 19.2), (-1.15, 19.2))] for z in (-19.5, -18.2)]), 0.25)

    # The core the rest hangs on: dark, seen between the parts.
    g.add('core', 'metal', shell(CORE, [(-5.0, 1.0), (BLOCK[0] + 0.5, 1.0)], (0.0, 14.0)), 0.12)
    for side in (left, right):
        f = side(2.6, 10.8, 10.6 if side is left else -4.0)
        g.detail('core', 'ochre', f.raised, [[(2.0, 0.5), (12.6, 0.5), (13.4, 1.3), (13.4, 5.2), (12.6, 6.0), (4.0, 6.0), (2.0, 4.0)]] if side is left else
                 [[(1.2, 1.3), (2.0, 0.5), (12.6, 0.5), (12.6, 4.0), (10.6, 6.0), (2.0, 6.0), (1.2, 5.2)]], 0.16)
        face = Face(f.point(0, 0, 0.16), f.u, f.v)
        g.detail('core', 'black', face.shapes, sh.lettering('CD-48', 4.3, 2.6, 1.7), 0.02)
        g.detail('core', 'gap', face.shapes, [rect(4.3, 11.6, 1.6, 1.72)], 0.02)
        screws(g, 'core', face, [(2.8, 1.3), (12.3, 1.3), (12.3, 5.1)], 0.2)

    # Two copper bars carry the current along the top of the core, on ceramic feet.
    for x in (-0.85, 0.85):
        g.add('bars', 'copper', box(x - 0.36, x + 0.36, 18.75, 19.45, -4.6, BLOCK[0] + 0.6), 0.10)
    for z in (-2.6, 2.6, 7.8): g.add('bars', 'ceramic', box(-1.55, 1.55, 17.9, 18.95, z - 0.55, z + 0.55), 0.12)

    # The intake's part: armour above and below, frames before and behind, and between them the
    # dark flank with the socket (left) or a ribbed plate (right).
    z0, z1 = BLOCK
    y, z = PORT
    g.add('block', 'metal', box(-2.7, 1.0, 10.4, 21.2, z0 + 0.4, z1 - 0.4), 0)
    for ya, yb, za, zb in ((10.4, y - 3.1, z0 + 0.4, z1 - 0.4), (y + 3.1, 21.2, z0 + 0.4, z1 - 0.4),     # the left wall,
                           (y - 3.1, y + 3.1, z0 + 0.4, z - 3.1), (y - 3.1, y + 3.1, z + 3.1, z1 - 0.4)):  # round the socket's hole
        g.add('block', 'metal', box(0.9, 2.7, ya, yb, za, zb), 0)
    g.add('block', 'ochre', shell(CAP, [(z0, 0.9), (z0 + 0.8, 1.0), (z1 - 0.8, 1.0), (z1, 0.9)], (0.0, 20.8)), 0.14)
    g.add('block', 'ochre', shell(SOLE, [(z0, 0.9), (z0 + 0.8, 1.0), (z1 - 0.8, 1.0), (z1, 0.9)], (0.0, 10.8)), 0.14)
    for a, b in ((z0 + 0.3, z0 + 2.9), (z1 - 2.9, z1 - 0.3)):
        g.add('block', 'steel', box(-4.2, 4.2, 11.2, 20.8, a, b), 0.18)
        for side in (left, right):
            f = side(4.2, 11.6, b if side is left else a)
            screws(g, 'block', f, [(1.3, 0.9), (1.3, 7.9)], 0.28)
            g.detail('block', 'gap', f.shapes, [rect(0.3, 2.3, 3.9 + k * 0.5, 4.05 + k * 0.5) for k in range(3)])
    lid = above(2.0, 22.4, z1 - 1.0)     # 18 long, 4 wide
    g.detail('block', 'gap', lid.shapes, lid.frame(0.8, 17.2, 0.4, 3.6, 0.09))
    g.detail('block', 'steel', lid.raised, lid.frame(1.5, 13.9, 1.15, 2.85, 0.26), 0.14)     # a window on the energy running through
    g.detail('block', 'lamp0', lid.shapes, [rect(1.85 + k * 1.52, 3.05 + k * 1.52, 1.5, 2.5) for k in range(8)], 0.03)
    screws(g, 'block', lid, [(15.0, 0.95), (15.0, 3.05), (16.5, 0.95), (16.5, 3.05)], 0.24)
    for side in (left, right):
        f = side(4.6, 10.65, z1 - 1.0 if side is left else z0 + 1.0)
        g.detail('block', 'gap', f.shapes, [rect(0.2, 17.8, 0.42, 0.5)])
    f = right(2.7, 11.8, z0 + 3.0)
    g.detail('block', 'ochre', f.raised, [rect(0.5, 13.5, 0.6, 8.2)], 0.5)
    f = Face(f.point(0, 0, 0.5), f.u, f.v)
    g.detail('block', 'gap', f.shapes, [rect(1.6 + k * 1.3, 2.2 + k * 1.3, 1.4, 7.4) for k in range(9)], 0.02)

    # The socket: a dark hollow with a blue light at its bottom, a copper ring round it with six
    # contacts (joint 43), and six ceramic insulators between them (joint 44).
    at = (0.0, *PORT)
    g.add('port', 'metal', revolve([(2.6, 4.75), (3.2, 4.75), (3.5, 4.45), (3.5, 3.8)], r(48, 14), at, 'x', False), 0.08)
    g.add('port', 'socket', revolve([(1.3, 3.05), (1.32, 0.05)], r(48, 14), at, 'x', False), 0)
    g.add('ring', 'copper', revolve([(0.2, 3.7), (4.5, 3.8), (5.0, 3.45), (5.0, 3.1), (4.6, 2.95), (0.2, 2.9)], r(48, 14), at, 'x', False), 0.06)
    for x in (1.9, 2.6, 3.3, 4.0): g.detail('ring', 'gap', revolve, [(x, 2.88), (x + 0.28, 2.88)], 48, at, 'x', False)
    for k in range(6):
        g.add('ring', 'copper', turned((4.4, 5.9, 2.6, 4.2, -0.36, 0.36), k, 6, at), 0.08)
        g.add('studs', 'ceramic', turned((2.6, 5.5, 3.85, 4.6, -0.75, 0.75), k + 0.5, 6, at), 0.12)
        g.detail('studs', 'gap', turned, (4.7, 5.0, 3.8, 4.66, -0.8, 0.8), k + 0.5, 6, at)
    # Beside it, a slit where the cell's charge shows, and a conduit to the coils.
    f = left(2.7, 12.4, z1 - 3.0)
    g.detail('block', 'steel', f.raised, f.frame(0.7, 2.5, 0.6, 7.4, 0.3), 0.18)
    g.detail('block', 'lamp0', f.shapes, [rect(1.05, 2.15, 0.95 + k * 0.92, 1.6 + k * 0.92) for k in range(7)], 0.03)

    # Two rails hold the open middle; the coils sit on a ceramic rod between them.
    g.add('rails', 'metal', slab([(z1 - 1, 19.3), (z1 - 1, 20.8), (HOUSE[0] + 1, 20.2), (HOUSE[0] + 1, 18.9)], 1.0), 0.10)
    g.add('rails', 'metal', slab([(z1 - 1, 9.6), (z1 - 1, 8.2), (HOUSE[0] + 1, 7.8), (HOUSE[0] + 1, 9.2)], 1.3), 0.10)
    g.add('coils', 'ceramic', revolve([(z1 - 1, 1.5), (HOUSE[0] + 1, 1.5)], r(32, 8), (0, AXIS, 0), closed=False), 0)
    for z in COILS:
        turns = []       # in the high version each turn of the wire shows
        for k in range(6): turns += [(z - 2.1 + k * 0.7, 3.0), (z - 1.93 + k * 0.7, 3.42), (z - 1.57 + k * 0.7, 3.42), (z - 1.4 + k * 0.7, 3.0)]
        g.add('coils', 'copper', revolve(turns if high else [(z - 2.1, 3.0), (z - 1.7, 3.4), (z + 1.7, 3.4), (z + 2.1, 3.0)], r(64, 12), (0, AXIS, 0)), 0)
        for end in (-1, 1):
            g.add('coils', 'ceramic', revolve([(z + end * 2.1, 1.6), (z + end * 2.15, 3.8), (z + end * 2.65, 3.8), (z + end * 2.7, 1.6)], r(64, 12), (0, AXIS, 0)), 0.08)
        g.add('coils', 'steel', box(-0.9, 0.9, AXIS + 3.2, 19.8, z - 0.7, z + 0.7), 0.10)         # its clamp
    # Beside the upper rail, two glass tubes in steel caps that glow.
    for x in (-2.7, 2.7):
        g.add('tubes', 'tube', revolve([(z1 + 1.5, 0.78), (HOUSE[0] - 1.6, 0.78)], r(32, 8), (x, 19.4, 0), closed=False), 0)
        for za, zb in ((z1 - 0.6, z1 + 2.2), (HOUSE[0] - 2.4, HOUSE[0] + 0.6)):
            g.add('tubes', 'steel', revolve([(za, 0.7), (za, 1.05), (zb, 1.05), (zb, 0.7)], r(32, 8), (x, 19.4, 0)), 0.08)
        g.add('tubes', 'copper', revolve([(COILS[1] - 0.5, 0.8), (COILS[1] - 0.4, 1.0), (COILS[1] + 0.4, 1.0), (COILS[1] + 0.5, 0.8)], r(32, 8), (x, 19.4, 0)), 0.05)
    # A cable on the left, from the block to the front housing.
    g.add('cable', 'rubber', pipe([(3.4, 10.2, z1 - 1.2), (4.4, 9.0, z1 + 3), (3.6, 7.0, 40), (3.7, 7.4, 47), (4.0, 9.6, HOUSE[0] + 0.6)], 0.62, r(20, 6), r(40, 8)), 0)
    for p in ((3.75, 9.9, z1 - 0.6), (3.95, 9.2, HOUSE[0] - 0.3)):
        g.detail('cable', 'copper', revolve, [(-0.5, 0.8), (-0.4, 0.95), (0.4, 0.95), (0.5, 0.8)], 24, p, 'z')

    # The front housing: heavy and angular, ochre between a heat-stained frame and a steel nose.
    middle = (0.0, AXIS)
    z0, z1 = HOUSE
    g.add('front', 'blued', shell(FRONT, [(z0, 0.74), (z0 + 0.9, 1.0), (z0 + 2.8, 1.0), (z0 + 2.8, 0.93)], middle), 0.18)
    g.add('front', 'ochre', shell(FRONT, [(z0 + 2.7, 0.95), (z1 - 4.0, 0.95)], middle, False), 0.12)
    g.add('front', 'lamp0', shell(FRONT, [(z1 - 4.05, 0.935), (z1 - 3.45, 0.935)], middle, False), 0)     # a lit ring
    g.add('front', 'steel', shell(FRONT, [(z1 - 3.5, 0.90), (z1 - 3.5, 1.0), (z1 - 1.6, 0.90), (z1, 0.55)], middle), 0.18)
    long = z1 - 4.0 - (z0 + 2.8)    # the ochre part's length: 12.7
    for side in (1, -1):
        inner = [(x * 0.95, AXIS + (y - AXIS) * 0.95) for x, y in FRONT[:5]]
        at_z = z1 - 4.1 if side > 0 else z0 + 2.8
        cheek, wall, chin = (sh.slope(inner, k, at_z, side) for k in (0, 1, 2))     # 3 plates, from the top down
        g.detail('front', 'gap', cheek.shapes, cheek.frame(0.4, long - 0.4, 0.3, 2.7, 0.09))
        g.detail('front', 'black', cheek.shapes, [[(1.0 + k * 1.0, 0.55), (1.5 + k * 1.0, 0.55), (2.1 + k * 1.0, 2.45), (1.6 + k * 1.0, 2.45)] for k in range(5)], 0.022)
        g.detail('front', 'steel', wall.raised, wall.frame(1.4, long - 1.4, 0.9, 3.9, 0.24), 0.16)
        g.detail('front', 'gap', wall.shapes, [rect(1.6, long - 1.6, 1.1, 3.7)], 0.03)
        g.detail('front', 'copper', wall.raised, [rect(1.9 + k * 1.15, 2.5 + k * 1.15, 1.15, 3.65) for k in range(8)], 0.12)
        screws(g, 'front', wall, [(0.75, 0.7), (0.75, 4.1), (long - 0.75, 0.7), (long - 0.75, 4.1)], 0.24)
        g.detail('front', 'gap', chin.shapes, chin.frame(0.4, long - 0.4, 0.3, 5.7, 0.09))
        g.detail('front', 'gap', chin.shapes, [rect(2.0 + k * 0.9, 2.45 + k * 0.9, 1.4, 4.6) for k in range(6)])
        screws(g, 'front', chin, [(0.9, 0.9), (0.9, 5.1), (long - 0.9, 0.9), (long - 0.9, 5.1)], 0.24)
        outer = sh.slope(FRONT, 1, z0 + 2.7 if side > 0 else z0 + 1.0, side)
        screws(g, 'front', outer, [(0.9, 0.9), (0.9, 3.3)], 0.26)
    ridge = above(1.4, AXIS + (22.2 - AXIS) * 0.95, z1 - 4.2)
    g.add('front', 'metal', slab([(z0 + 3.4, 21.4), (z0 + 4.2, 23.0), (z1 - 6.0, 23.0), (z1 - 4.6, 21.4)], 0.7), 0.10)

    # The muzzle: a collar, a ceramic seat, the electrode, and the four prongs round it.
    g.add('muzzle', 'metal', revolve([(z1 - 1.0, 4.0), (z1 + 0.8, 4.0), (SHELF, 3.4), (SHELF, 2.4)], r(48, 12), (0, AXIS, 0)), 0.10)
    g.add('muzzle', 'ceramic', revolve([(SHELF - 0.2, 2.5), (SHELF + 1.6, 2.1), (SHELF + 1.7, 1.2)], r(48, 10), (0, AXIS, 0)), 0.08)
    g.add('muzzle', 'copper', revolve([(SHELF + 1.5, 1.05), (SHELF + 5.5, 0.95), (SHELF + 7.8, 0.12)], r(32, 8), (0, AXIS, 0)), 0.05)
    # Each prong: a side view (z, how far out), as wide as the FarSight's petals.
    base = [(SHELF - 0.4, 2.2), (SHELF - 0.4, 4.2), (SHELF + 3.4, 5.6), (SHELF + 6.0, 5.4), (SHELF + 6.0, 4.1), (SHELF + 3.0, 3.7)]
    tip = [(SHELF + 5.4, 4.0), (SHELF + 5.4, 5.5), (SHELF + 11.6, 3.1), (SHELF + 14.4, 1.7), (SHELF + 11.0, 2.3)]
    for name, (ux, uy) in (('top', (0, 1)), ('bottom', (0, -1)), ('left', (1, 0)), ('right', (-1, 0))):
        def prong(profile, w0, w1):
            wide = lambda z: w0 + (w1 - w0) * (z - profile[0][0]) / (max(p[0] for p in profile) - profile[0][0])
            return rings([[(ux * out + uy * s * wide(z), AXIS + uy * out + ux * s * wide(z), z) for z, out in profile] for s in (-1, 1)])
        g.add('base_' + name, 'metal', prong(base, 1.15, 0.95), 0.14)
        g.add('tip_' + name, 'steel', prong(tip, 0.85, 0.3), 0.10)

    # The grip, where the FarSight's is, the trigger and its guard.
    def grip_ring(z, y, deep, wide, tilt):
        return [(sx * wide * a, y + deep * b * tilt, z + deep * b)
                for sx, a, b in ((1, 0.55, 1), (1, 1, 0.5), (1, 1, -0.5), (1, 0.55, -1), (-1, 0.55, -1), (-1, 1, -0.5), (-1, 1, 0.5), (-1, 0.55, 1))]
    g.add('grip', 'rubber', rings([grip_ring(1.6, 10.4, 2.6, 1.5, 0.12), grip_ring(1.0, 7.6, 2.1, 1.35, 0.18), grip_ring(-0.2, 4.4, 1.95, 1.35, 0.24),
                                   grip_ring(-1.6, 1.4, 2.1, 1.4, 0.28)]), 0.16)
    g.add('grip', 'ochre', rings([grip_ring(-1.6, 1.5, 2.35, 1.6, 0.28), grip_ring(-2.0, 0.5, 2.4, 1.65, 0.28), grip_ring(-2.2, -0.1, 2.1, 1.4, 0.28)]), 0.10)
    bar = lambda pts, w, t: rings([[(w, y + dy * t, z + dz * t), (-w, y + dy * t, z + dz * t), (-w, y - dy * t, z - dz * t), (w, y - dy * t, z - dz * t)]
                                   for z, y, dz, dy in pts])
    g.add('guard', 'metal', bar([(10.6, 10.0, 1, 0), (10.2, 7.6, 0.8, 0.6), (8.8, 6.6, 0.2, 1), (5.2, 6.5, 0, 1), (2.6, 7.0, -0.3, 1)], 0.75, 0.3), 0.07)
    g.add('guard', 'steel', bar([(6.6, 10.2, 1, 0), (6.2, 8.8, 1, 0.1), (6.8, 7.7, 1, 0.3)], 0.36, 0.32), 0.05)

    # The side handle, for the left hand: the FarSight's lower left fin, which it holds, ran along
    # this line. Rubber with ribs, on a steel bracket under the intake.
    a, b = Vector((5.0, 5.2, 22.1)), Vector((14.6, -5.6, 18.7))
    along = (b - a).normalized()
    across = Vector((0, 0, 1)).cross(along).normalized()
    deep = along.cross(across).normalized()         # along the gun, about
    def oval(t, w, d, sides):       # a ring round the handle's line: t = 0 at its top, 1 at its end
        c = a + (b - a) * t
        return [tuple(c + across * (w * math.cos(2 * math.pi * k / sides)) + deep * (d * math.sin(2 * math.pi * k / sides))) for k in range(sides)]
    n = r(32, 10)
    ribs = []
    for k in range(9): ribs += [oval(0.13 + k * 0.085, 1.22 - 0.01 * k, 2.55 - 0.08 * k, n), oval(0.175 + k * 0.085, 1.42 - 0.01 * k, 2.8 - 0.08 * k, n)]
    g.add('handle', 'rubber', rings(ribs if high else [oval(0.13, 1.35, 2.7, n), oval(0.5, 1.33, 2.45, n), oval(0.9, 1.28, 2.1, n)]), 0)
    g.add('handle', 'steel', rings([oval(-0.24, 1.9, 3.3, n), oval(-0.02, 1.75, 3.1, n), oval(0.10, 1.65, 3.0, n), oval(0.14, 1.35, 2.7, n)]), 0.10)
    g.add('handle', 'copper', rings([oval(0.115, 1.3, 2.6, n), oval(0.12, 1.55, 2.9, n), oval(0.155, 1.55, 2.9, n), oval(0.16, 1.3, 2.6, n)]), 0.03)
    g.add('handle', 'steel', rings([oval(0.88, 1.3, 2.1, n), oval(0.90, 1.6, 2.4, n), oval(0.98, 1.55, 2.3, n), oval(1.02, 1.0, 1.6, n)]), 0.08)
    g.add('handle', 'metal', box(0.6, 5.4, 7.0, 9.4, 18.2, 25.8), 0.25)       # the bracket's foot, under the gun

    # The energy cell the left hand brings: a glowing ball in a copper cage.
    g.add('cell', 'plasma', revolve([(-2.72, 0.3), (-2.0, 1.9), (0.0, 2.75), (2.0, 1.9), (2.72, 0.3)], r(40, 10), CELL, 'y'), 0)
    for axis in ('x', 'y', 'z'): g.add('cell', 'copper', hoop(3.0, 0.34, r(48, 12), CELL, axis), 0.04)
    for end in (-1, 1): g.add('cell', 'steel', revolve([(end * 2.5, 1.5), (end * 3.4, 1.3), (end * 3.55, 0.6)], r(32, 8), CELL, 'y'), 0.06)
    return g


PRONGS = {'base_top': 35, 'tip_top': 36, 'base_bottom': 37, 'tip_bottom': 38, 'base_left': 39, 'tip_left': 40, 'base_right': 41, 'tip_right': 42}
JOINT = {**{part: f'g0_bone{n}' for part, n in PRONGS.items()},
         'ring': 'g0_bone43', 'studs': 'g0_bone44', 'cell': 'g1_bone47'}  # all other parts: g0_bone33
# How much of the room each part mirrors. More than this greys the copper and the tubes' light.
SHINE = {'coils': 30, 'port': 15, 'ring': 30, 'muzzle': 45, 'rails': 40, 'core': 25, 'guard': 25, 'front': 25, 'rear': 22, 'block': 25, 'cell': 40, 'bars': 28,
         'tubes': 15, 'handle': 15,
         **{part: 35 for part in PRONGS}}
DETAIL = {'rear': 1.45, 'block': 1.25, 'port': 1.3, 'ring': 1.5, 'studs': 1.3, 'coils': 1.0, 'front': 0.95, 'muzzle': 0.7, 'grip': 0.7, 'guard': 0.7, 'cable': 0.7, 'bars': 1.1, 'tubes': 0.9, 'handle': 0.9,
          **{part: 0.7 for part in PRONGS}}


# ---- Materials ---------------------------------------------------------------------------------------

LAMPS = ((0.52, 0.10, 0.01), (0.55, 0.36, 0.02), (0.50, 0.015, 0.012), (0.02, 0.09, 0.55), (0.24, 0.03, 0.55))  # the five levels


def light(name, colour, dark=0.35):
    """Something lit from inside: brighter in the middle."""
    n = Nodes(name)
    open_sky = n('AmbientOcclusion', {'Distance': 0.5}, out=1, samples=8)
    c = n.mix(n.ramp(open_sky, 0.2, 0.9), tuple(v * dark for v in colour), colour)
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def plasma():
    """The cell: pale blue, with white lightning running through it."""
    n = Nodes('plasma')
    pos = n('NewGeometry')
    veins = n('TexVoronoi', {'Vector': pos, 'Scale': 0.62}, feature='DISTANCE_TO_EDGE')
    clouds = n('TexNoise', {'Vector': pos, 'Scale': 0.7, 'Detail': 4.0})
    c = n.mix(n.ramp(clouds, 0.35, 0.7), (0.03, 0.18, 0.62), (0.16, 0.55, 1.0))
    c = n.mix(n.ramp(veins, 0.10, 0.02), c, (0.92, 0.98, 1.0))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def socket():
    """The bottom of the intake: dark, with a faint blue light in its middle."""
    n = Nodes('socket')
    pos = n('NewGeometry')
    y, z = n('SeparateXYZ', {'Vector': pos}, out=2), n('SeparateXYZ', {'Vector': pos}, out=1)   # Blender's axes: z up, -y forward
    away = n.math('SQRT', n.math('ADD', n.math('POWER', n.math('SUBTRACT', y, PORT[0]), 2.0), n.math('POWER', n.math('ADD', z, PORT[1]), 2.0)))
    c = n.mix(n.ramp(away, 2.3, 0.3), (0.004, 0.006, 0.012), (0.10, 0.42, 0.90))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def clean_paint(name, colour, light):
    """Paint that is looked after: glossy and even, a little lighter where the sun gets, with thin
    bright lines where the edges are touched, and hardly any dirt."""
    n = Nodes(name)
    soft = n('Bevel', {'Radius': 0.75}, samples=8)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.22)
    c = n.mix(n.ramp(broad, 0.30, 0.72), colour, light)
    c = n.mix(n.math('MULTIPLY', n.ramp(fine, 0.45, 0.65), 0.10), c, tuple(v * 0.7 for v in colour))
    c = n.mix(n.math('MULTIPLY', n.ramp(edge, 0.45, 0.80), 0.55), c, tuple(min(1.0, v * 1.5 + 0.10) for v in light))
    c = n.mix(n.math('MULTIPLY', dirt, 0.60), c, tuple(v * 0.14 for v in colour))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.30, 'Coat Weight': 0.5, 'Normal': soft}))


def clean_metal(name, colour, light, rough, edges):
    """Machined metal, wiped clean: finely brushed, with bright edges."""
    n = Nodes(name)
    soft = n('Bevel', {'Radius': 0.9}, samples=8)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.25)
    c = n.mix(n.ramp(streaks, 0.25, 0.75), colour, light)
    c = n.mix(n.math('MULTIPLY', edge, 0.75), c, edges)
    c = n.mix(n.math('MULTIPLY', dirt, 0.65), c, tuple(v * 0.12 for v in colour))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': rough, 'Metallic': 1.0, 'Normal': soft}))


def materials():
    ochre, light_ochre = (0.50, 0.235, 0.014), (0.66, 0.345, 0.030)
    return {'ochre': clean_paint('ochre', ochre, light_ochre), 'black': sh.flat('black', (0.012, 0.011, 0.010)),
            'metal': clean_metal('metal', (0.040, 0.042, 0.047), (0.070, 0.073, 0.080), 0.30, (0.42, 0.44, 0.47)),
            'steel': clean_metal('steel', (0.30, 0.31, 0.33), (0.45, 0.46, 0.48), 0.24, (0.95, 0.96, 0.98)),
            'blued': clean_metal('blued', (0.035, 0.050, 0.085), (0.065, 0.090, 0.145), 0.22, (0.50, 0.58, 0.70)),
            'copper': clean_metal('copper', (0.80, 0.235, 0.050), (1.0, 0.390, 0.110), 0.16, (1.0, 0.74, 0.42)),
            'ceramic': clean_paint('ceramic', (0.26, 0.26, 0.25), (0.36, 0.36, 0.35)), 'tube': light('tube', (0.30, 0.85, 1.0), 0.75),
            'rubber': sh.rubber(), 'gap': sh.flat('gap', (0.006, 0.006, 0.007)), 'plasma': plasma(), 'socket': socket(),
            'lamp0': light('lamp0', (0.10, 0.45, 1.0)), **{f'lamp{k + 1}': light(f'lamp{k + 1}', c) for k, c in enumerate(LAMPS)}}


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sh.studio()
    sh.JOINT, sh.DETAIL = JOINT, DETAIL   # the Shredder's unwrap and bake look them up
    high, low = sh.by_part(build(True), materials()), sh.by_part(build(False))
    print(f'[dart] {triangles(low.values())} triangles:', {n: triangles([o]) for n, o in low.items()})
    sh.unwrap(low)
    image = sh.bake(high, low, 'dart')
    for o in high.values(): bpy.data.objects.remove(o)
    for name, o in low.items():  # one material for each reflection strength, all with the one texture
        look = SLOT + (f'_e{SHINE[name]}_m0' if SHINE.get(name) else '')
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get(look) or kit.game_material(image, look))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'dart.blend'))
    if '--no-render' not in ARGS: pictures(low)

    # Third person and pickup: without the cell, thinned out, as the FarSight's third-person model
    # lies: muzzle along -x, up +z.
    copies = []
    for name, o in low.items():
        if name == 'cell': continue
        c = o.copy()
        c.data = c.data.copy()
        bpy.context.scene.collection.objects.link(c)
        if name == 'handle':
            for v in c.data.vertices: v.co += to_blender(TP_HANDLE)
        copies.append(c)
    tp = join(copies, 'g0_bone0')
    modify(tp, 'DECIMATE', ratio=0.6)
    for v in tp.data.vertices:
        x, y, z = v.co.x, v.co.z, -v.co.y
        v.co = to_blender((-z * TP_SCALE + TP_AT[0], -x * TP_SCALE + TP_AT[1], y * TP_SCALE + TP_AT[2]))
    tp.data.materials.clear()
    tp.data.materials.append(bpy.data.materials.get(SLOT) or kit.game_material(image, SLOT))
    fix_normals(tp)
    print(f'[dart] third person: {triangles([tp])} triangles')
    kit.export([tp], os.path.join(OUT, 'dart_tp.glb'))
    bpy.data.objects.remove(tp)

    by_joint = {}
    for name, o in low.items(): by_joint.setdefault(JOINT.get(name, 'g0_bone33'), []).append(o)
    kit.export([join(parts, joint) for joint, parts in by_joint.items()], os.path.join(OUT, 'dart_fp.glb'))


def pictures(low):
    """The gun from all sides, then the cell on its own."""
    kit.pictures([o for n, o in low.items() if n != 'cell'], os.path.join(OUT, 'view'))
    kit.pictures([low['cell']], os.path.join(OUT, 'cell'))


# Measured from the FarSight's two meshes: its ends and its barrel's axis fall together.
TP_SCALE, TP_AT = 9.12, (113.5, -13.0, -149.0)
# The left hand of the game's two-handed pose is further back, and closer to the gun, than the
# first-person one: there the handle moves to it.
TP_HANDLE = (-3.0, 0.0, -11.0)

if __name__ == '__main__': main()
