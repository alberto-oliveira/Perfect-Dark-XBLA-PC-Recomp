# The Shredder's model, made from scratch in Blender (headless). make_shredder.py runs this.
#
#   blender --background --factory-startup --python shredder_model.py -- <out dir> [--quick] [--no-render]
#
# The design: Turok 2's Shredder as a Perfect Dark gun. A dark barrel runs through a big framed
# housing with olive panels, a red marking and a recessed slot; a row of energy cells hangs
# below it. Behind it: a ribbed olive pump, an open receiver, a small rear block, a slanted grip.
#
# How it is made (the same way as Gemini, whose helpers it uses):
#   1. The gun is a list of PIECES (prisms, tubes, plates) in the game's gun coordinates:
#      x = left, y = up, z = forward, in XBLA mesh units. The Shotgun's skeleton animates it, so
#      the grip, the trigger and the pump sit where the Shotgun's are (joint 34 = the pump and
#      the bolt, 38 = the shell in the left hand).
#   2. LOW: the pieces as they are, the game's version. HIGH: the same pieces with rounded edges,
#      plus details that exist only as paint in the game: screws, gaps, vents, the marking.
#   3. Four procedural materials (olive paint, gunmetal, steel, rubber). The paint chips where
#      edges are, dirt gathers where little light comes. Cycles BAKES it all into LOW's texture,
#      with the highlights: the engine has no normal maps, so light has to be painted, as on
#      the game's own guns.
import math
import os
import random
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gemini_model as kit
from gemini_model import ARGS, OUT, QUICK, Nodes, fix_normals, join, modify, select, to_blender, triangles

TEX = 512 if QUICK else 1024
SAMPLES = 12 if QUICK else 40
SLOT = 'tex_0D28'
AXIS = 13.4  # the barrel's height


# ---- Pieces ------------------------------------------------------------------------------------
# Each piece: its object (made by the functions below), the gun part it belongs to, its material.
# A part is one object of the game's version. High-only pieces are the painted details.

class Gun:
    def __init__(self, high):
        self.high, self.pieces = high, []

    def add(self, part, material, obj, bevel=0.10):
        if self.high and bevel:
            modify(obj, 'BEVEL', width=bevel, segments=3, limit_method='ANGLE', angle_limit=math.radians(35), harden_normals=False)
        self.pieces.append((part, material, obj))

    def detail(self, part, material, make, *args):
        if self.high: self.pieces.append((part, material, make(*args)))


def make_object(verts, faces, smooth_below=40):
    mesh = bpy.data.meshes.new('piece')
    mesh.from_pydata([to_blender(v) for v in verts], [], faces)
    obj = bpy.data.objects.new('piece', mesh)
    bpy.context.scene.collection.objects.link(obj)
    fix_normals(obj)
    mesh.polygons.foreach_set('use_smooth', [True] * len(mesh.polygons))
    mesh.set_sharp_from_angle(angle=math.radians(smooth_below))
    return obj


def rings(sections, closed=True):
    """A body through sections [[(x, y, z), ...], ...], each with the same number of points."""
    n = len(sections[0])
    verts = [p for s in sections for p in s]
    faces = [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i)
             for r in range(len(sections) - 1) for i in range(n)]
    if closed: faces += [tuple(range(n)), tuple((len(sections) - 1) * n + i for i in range(n))]
    return make_object(verts, faces)


def tube(steps, sides, x=0.0, y=AXIS, closed=True):
    """Round, along the gun: steps = [(z, radius), ...]."""
    turn = math.pi / sides
    return rings([[(x + r * math.cos(turn + 2 * math.pi * i / sides), y + r * math.sin(turn + 2 * math.pi * i / sides), z)
                   for i in range(sides)] for z, r in steps], closed)


def shell(outline, steps, centre=(0.0, AXIS), closed=True):
    """An outline [(x, y), ...] along the gun: steps = [(z, scale), ...] about `centre`."""
    cx, cy = centre
    return rings([[(cx + (x - cx) * k, cy + (y - cy) * k, z) for x, y in outline] for z, k in steps], closed)


def slab(profile, half_width, chamfer=0.0, x=0.0):
    """A side view [(z, y), ...] made `half_width` thick to both sides, its edges cut by `chamfer`."""
    if not chamfer: return rings([[(x + s * half_width, y, z) for z, y in profile] for s in (-1, 1)])
    cz = sum(p[0] for p in profile) / len(profile)
    cy = sum(p[1] for p in profile) / len(profile)
    size = max(max(abs(z - cz), abs(y - cy)) for z, y in profile)
    k = 1 - chamfer / size
    small = [(cz + (z - cz) * k, cy + (y - cy) * k) for z, y in profile]
    return rings([[(x - half_width, y, z) for z, y in small], [(x - half_width + chamfer, y, z) for z, y in profile],
                  [(x + half_width - chamfer, y, z) for z, y in profile], [(x + half_width, y, z) for z, y in small]])


def box(x0, x1, y0, y1, z0, z1):
    return rings([[(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)] for z in (z0, z1)])


# ---- Painted details: flat shapes laid on a face ---------------------------------------------------

class Face:
    """A flat face of the gun to draw on: `at` its corner, `u` and `v` its directions. Points on
    it are (u, v) in mesh units."""
    def __init__(self, at, u, v):
        self.at, self.u, self.v = Vector(at), Vector(u).normalized(), Vector(v).normalized()
        self.n = self.u.cross(self.v).normalized()

    def point(self, u, v, lift): return tuple(self.at + self.u * u + self.v * v + self.n * lift)

    def shapes(self, polygons, lift=0.02):
        verts, faces = [], []
        for poly in polygons:
            area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(poly, poly[1:] + poly[:1]))
            if (area > 0) != (self.u.cross(self.v).dot(self.n) > 0): poly = poly[::-1]  # facing out, or it bakes black
            faces.append(tuple(range(len(verts), len(verts) + len(poly))))
            verts += [self.point(u, v, lift) for u, v in poly]
        mesh = bpy.data.meshes.new('decal')
        mesh.from_pydata([to_blender(p) for p in verts], [], faces)
        obj = bpy.data.objects.new('decal', mesh)
        bpy.context.scene.collection.objects.link(obj)
        return obj

    def frame(self, u0, u1, v0, v1, w):  # a rectangle's outline
        return [[(u0, v0), (u1, v0), (u1, v0 + w), (u0, v0 + w)], [(u0, v1 - w), (u1, v1 - w), (u1, v1), (u0, v1)],
                [(u0, v0 + w), (u0 + w, v0 + w), (u0 + w, v1 - w), (u0, v1 - w)],
                [(u1 - w, v0 + w), (u1, v0 + w), (u1, v1 - w), (u1 - w, v1 - w)]]

    def raised(self, polygons, height):  # plates that stand out, so light catches their edges
        verts, faces = [], []
        for poly in polygons:
            n, k = len(poly), len(verts)
            verts += [self.point(u, v, -0.05) for u, v in poly] + [self.point(u, v, height) for u, v in poly]
            faces += [tuple(range(k + n, k + 2 * n))] + [(k + i, k + (i + 1) % n, k + n + (i + 1) % n, k + n + i) for i in range(n)]
        obj = make_object(verts, faces)
        modify(obj, 'BEVEL', width=min(0.06, height * 0.6), segments=2, limit_method='ANGLE', angle_limit=math.radians(35))
        return obj


def rect(u0, u1, v0, v1): return [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]


def circle(u, v, r, n=12): return [(u + r * math.cos(2 * math.pi * i / n), v + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def screws(gun, part, face, places, r=0.17):
    gun.detail(part, 'gap', face.shapes, [circle(u, v, r * 1.35) for u, v in places], 0.012)
    gun.detail(part, 'steel', face.raised, [circle(u, v, r) for u, v in places], 0.05)
    slots = []
    for i, (u, v) in enumerate(places):  # each slot at its own angle
        a = 0.6 + i * 1.9
        c, s, l, w = math.cos(a), math.sin(a), r * 0.8, r * 0.18
        slots.append([(u + c * x - s * y, v + s * x + c * y) for x, y in ((-l, -w), (l, -w), (l, w), (-l, w))])
    gun.detail(part, 'gap', face.shapes, slots, 0.06)


# The marking's letters: strokes on a 4 x 6 grid with cut corners and stencil gaps, a Perfect
# Dark style (0x52 is the gun's number in the game).
LETTERS = {
    'S': [[(4, 6), (1, 6), (0, 5), (0, 3.6), (1, 3.6), (1, 5), (4, 5)], [(0, 3.4), (0.6, 2.7), (3, 2.7), (3, 1), (4, 1), (4, 2.7), (3.3, 3.4)],
          [(0, 0), (3, 0), (4, 0.8), (0, 0.8)]],
    '-': [[(0.6, 2.6), (3.4, 2.6), (3.4, 3.5), (0.6, 3.5)]],
    '5': [[(0, 6), (4, 6), (4, 5), (1, 5), (1, 3.6), (0, 3.6)], [(0, 3.4), (0, 2.6), (3, 2.6), (3, 1), (4, 1), (4, 2.7), (3.3, 3.4)],
          [(0, 0), (3, 0), (4, 0.8), (0, 0.8)]],
    '2': [[(0, 5), (0, 6), (3, 6), (4, 5), (4, 3.6), (3, 3.6), (3, 5)], [(4, 3.4), (3.4, 2.7), (1, 2.7), (1, 1), (0, 1), (0, 2.6), (0.7, 3.4)],
          [(0, 0), (4, 0), (4, 0.8), (0, 0.8)]],
}


def lettering(text, u, v, height):
    k = height / 6
    return [[(u + (i * 5.2 + x) * k, v + y * k) for x, y in stroke] for i, c in enumerate(text) for stroke in LETTERS[c]]


# ---- The gun -----------------------------------------------------------------------------------------

# The housing's outline, seen from the front: flat top, wide slopes (the marking's place), upright
# sides (the slot's), a narrower bottom that the cells hang under.
HOUSING = [(1.2, 17.5), (3.9, 14.7), (3.9, 11.2), (2.8, 9.9), (-2.8, 9.9), (-3.9, 11.2), (-3.9, 14.7), (-1.2, 17.5)]
PUMP = [(1.1, 15.7), (2.35, 14.6), (2.35, 12.2), (1.6, 10.6), (1.5, 8.4), (0.8, 7.7),
        (-0.8, 7.7), (-1.5, 8.4), (-1.6, 10.6), (-2.35, 12.2), (-2.35, 14.6), (-1.1, 15.7)]
RECEIVER = [(1.1, 15.9), (2.1, 14.8), (2.1, 10.6), (1.4, 9.5), (-1.4, 9.5), (-2.1, 10.6), (-2.1, 14.8), (-1.1, 15.9)]
REAR = [(1.3, 16.7), (2.45, 15.55), (2.45, 12.2), (1.7, 11.3), (-1.7, 11.3), (-2.45, 12.2), (-2.45, 15.55), (-1.3, 16.7)]
FRONT_END = 26.6


def slope(outline, i, z, side):  # the face between two outline points, to draw on; u runs so that text reads
    (x0, y0), (x1, y1) = outline[i], outline[i + 1]  # upper and lower edge, on the left (+x)
    if side > 0: return Face((x1, y1, z), (0, 0, -1), (x0 - x1, y0 - y1, 0))  # seen from the left, forward is to the left
    return Face((-x1, y1, z), (0, 0, 1), (x1 - x0, y0 - y1, 0))


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    random.seed(52)

    # The barrel: seen between the parts, and its end with a collar and a bore.
    g.add('barrel', 'metal', tube([(-18.5, 1.45), (12.5, 1.45)], r(48, 12), closed=False), 0)
    g.add('barrel', 'metal', tube([(26.0, 1.75), (28.6, 1.75), (28.8, 2.1), (30.4, 2.1), (30.8, 1.8), (30.8, 1.25), (28.9, 1.15)],
                                  r(48, 12)), 0.06)
    g.detail('barrel', 'glow', tube, [(28.95, 1.12), (28.96, 0.1)], 24)
    for z in (-6.6, -4.6):
        g.detail('barrel', 'steel', tube, [(z - 0.25, 1.46), (z - 0.2, 1.52), (z + 0.2, 1.52), (z + 0.25, 1.46)], 48)
    g.add('barrel', 'steel', tube([(-8, 0.85), (12.5, 0.85)], r(32, 8), y=10.1, closed=False), 0)

    # The housing: two bright frames, the olive body between them set a little deeper.
    g.add('housing', 'steel', shell(HOUSING, [(11.4, 0.80), (12.2, 1.0), (13.9, 1.0), (13.9, 0.93)]), 0.16)
    g.add('housing', 'olive', shell(HOUSING, [(13.8, 0.945), (24.3, 0.945)], closed=False), 0.08)
    g.add('housing', 'steel', shell(HOUSING, [(24.2, 0.93), (24.2, 1.0), (25.7, 1.0), (FRONT_END, 0.78)]), 0.16)
    inner = [(x * 0.945, AXIS + (y - AXIS) * 0.945) for x, y in HOUSING]
    for side in (1, -1):
        top, wall = slope(inner, 0, 24.2 if side > 0 else 13.9, side), slope(inner, 1, 24.2 if side > 0 else 13.9, side)
        # u: 0 to 10.3 along the panel, v: 0 to 3.75 up the slope, 0 to 3.3 up the wall
        g.detail('housing', 'gap', top.shapes, top.frame(0.35, 9.95, 0.3, 3.45, 0.09))
        g.detail('housing', 'red', top.shapes, lettering('S-52', 1.15, 1.1, 1.65), 0.022)
        g.detail('housing', 'red', top.shapes, [[(7.15 + k * 0.6, 1.1), (7.45 + k * 0.6, 1.1), (7.9 + k * 0.6, 2.75), (7.6 + k * 0.6, 2.75)]
                                               for k in range(3)], 0.022)
        screws(g, 'housing', top, [(0.75, 0.7), (0.75, 3.05), (9.55, 0.7), (9.55, 3.05)])
        # the recessed slot: a steel rim round a dark hollow with the shot's blue at its bottom
        g.detail('housing', 'steel', wall.raised, wall.frame(1.3, 9.0, 0.65, 2.65, 0.24), 0.14)
        g.detail('housing', 'gap', wall.shapes, [rect(1.5, 8.8, 0.85, 2.45)], 0.03)
        g.detail('housing', 'glow', wall.shapes, [rect(1.9 + k * 1.15, 2.65 + k * 1.15, 1.02, 1.32) for k in range(6)], 0.045)
        g.detail('housing', 'metal', wall.raised, [rect(1.75 + k * 1.15, 1.9 + k * 1.15, 0.9, 2.4) for k in range(7)], 0.11)
        screws(g, 'housing', wall, [(0.65, 1.65), (9.65, 1.65)])
        for z0, z1 in ((12.35, 13.75), (24.35, 25.6)):  # the frames' own screws and gaps
            f = slope(HOUSING, 0, z1 if side > 0 else z0, side)
            screws(g, 'housing', f, [((z1 - z0) / 2, 0.6), ((z1 - z0) / 2, 3.4)], 0.2)
            f = slope(HOUSING, 1, z1 if side > 0 else z0, side)
            screws(g, 'housing', f, [((z1 - z0) / 2, 1.75)], 0.2)
            g.detail('housing', 'gap', f.shapes, [rect(0.1, z1 - z0 - 0.1, 0.55, 0.65), rect(0.1, z1 - z0 - 0.1, 2.85, 2.95)])
    # The rail on top, with its teeth and a front sight.
    g.add('rail', 'metal', slab([(12.3, 17.3), (12.7, 18.05), (25.0, 18.05), (25.6, 17.3)], 0.72), 0.06)
    rail = Face((0.72, 18.05, 24.9), (0, 0, -1), (-1, 0, 0))
    g.detail('rail', 'gap', rail.shapes, [rect(0.5 + k * 0.75, 0.8 + k * 0.75, 0.05, 1.39) for k in range(15)])
    g.add('rail', 'steel', slab([(23.6, 18.0), (24.4, 19.0), (24.7, 19.0), (24.8, 18.0)], 0.16), 0.03)

    # The cells: a ribbed canister at each side, under the housing, with the blue between its ribs.
    for x in (1.85, -1.85):
        steps, z = [(12.6, 0.9), (13.0, 1.35)], 13.0
        for k in range(4):
            steps += [(z + 0.35, 1.72), (z + 2.0, 1.72), (z + 2.35, 1.30)]
            z += 2.9
            if k < 3: steps.append((z, 1.30))
        steps.append((25.2, 0.85))
        g.add('cells', 'metal', tube(steps, r(40, 8), x=x, y=9.0), 0.08)
        for k in range(3):
            g.detail('cells', 'glow', tube, [(13.0 + 2.9 * k + 2.52, 1.33), (13.0 + 2.9 * k + 2.72, 1.33)], 40, x, 9.0, False)

    # The pump: olive, with ribs, narrower below where the hand holds it. It moves (joint 34).
    steps, z = [(-1.6, 0.86), (-1.2, 0.97)], -1.2
    for k in range(5):
        steps += [(z + 0.5, 0.97), (z + 0.75, 1.06), (z + 1.75, 1.06), (z + 2.0, 0.97)]
        z += 2.0
    steps += [(z + 0.9, 0.97), (10.4, 0.86)]
    g.add('pump', 'olive', shell(PUMP, steps, (0.0, 12.2)), 0.07)
    for k in range(6):  # the grooves between the ribs are nearly black
        g.detail('pump', 'gap', shell, PUMP, [(-1.2 + 2.0 * k - 0.12, 0.978), (-1.2 + 2.0 * k + 0.5, 0.978)], (0.0, 12.2), False)
    for z0, k in ((-1.62, 1.0), (9.55, 1.0)):  # steel ends
        g.detail('pump', 'steel', shell, PUMP, [(z0, 0.88), (z0 + 0.1, k), (z0 + 0.7, k), (z0 + 0.8, 0.9)], (0.0, 12.2))
    # The bolt, moving with the pump over the receiver.
    g.add('bolt', 'steel', shell([(1.0, 16.35), (2.35, 15.0), (2.35, 13.4), (0.2, 13.4), (0.2, 16.35)], [(-14.4, 1.0), (-9.0, 1.0)], (1.3, 14.5)), 0.07)
    g.add('bolt', 'metal', tube([(-13.2, 0.34), (-12.2, 0.34)], r(16, 6), x=2.75, y=14.2), 0.05)
    bolt = slope([(1.0, 16.35), (2.35, 15.0)], 0, -9.0, 1)
    g.detail('bolt', 'gap', bolt.shapes, [rect(3.4 + k * 0.42, 3.55 + k * 0.42, 0.15, 1.75) for k in range(4)])

    # The receiver, with the bolt's track, and an olive cover low on its sides.
    g.add('receiver', 'metal', shell(RECEIVER, [(-19.5, 1.0), (-8.2, 1.0), (-7.6, 0.88)], (0.0, 12.6)), 0.10)
    track = slope(RECEIVER, 0, -8.4, 1)
    g.detail('receiver', 'gap', track.shapes, [rect(0.2, 9.0, 0.15, 1.45)])
    for side in (1, -1):
        wall = slope(RECEIVER, 1, -8.4 if side > 0 else -17.4, side)
        g.detail('receiver', 'olive', wall.raised, [[(0.4, 0.35), (8.4, 0.35), (8.4, 2.3), (7.6, 3.0), (1.2, 3.0), (0.4, 2.3)]], 0.10)
        g.detail('receiver', 'gap', wall.shapes, [[(2.2 + k * 0.7, 0.8), (2.5 + k * 0.7, 0.8), (3.1 + k * 0.7, 2.4), (2.8 + k * 0.7, 2.4)] for k in range(5)], 0.115)
        g.detail('receiver', 'steel', wall.shapes, [[(2.5 + k * 0.7, 0.8), (2.56 + k * 0.7, 0.8), (3.16 + k * 0.7, 2.4), (3.1 + k * 0.7, 2.4)] for k in range(5)], 0.116)
        screws(g, 'receiver', Face(wall.point(0, 0, 0.10), wall.u, wall.v), [(0.85, 1.3), (7.95, 1.3)])

    # The rear block: a small square housing that repeats the front's: frame, olive panel.
    g.add('rear', 'steel', shell(REAR, [(-28.3, 0.80), (-27.6, 1.0), (-26.0, 1.0), (-26.0, 0.93)], (0.0, 14.1)), 0.12)
    g.add('rear', 'olive', shell(REAR, [(-26.1, 0.94), (-19.4, 0.94)], (0.0, 14.1), False), 0.07)
    g.add('rear', 'steel', shell(REAR, [(-19.5, 0.93), (-19.5, 1.0), (-18.4, 1.0), (-17.8, 0.84)], (0.0, 14.1)), 0.12)
    small = [(x * 0.94, 14.1 + (y - 14.1) * 0.94) for x, y in REAR]
    for side in (1, -1):
        f = slope(small, 1, -19.6 if side > 0 else -25.9, side)
        g.detail('rear', 'steel', f.raised, f.frame(1.1, 5.2, 0.45, 2.65, 0.2), 0.10)
        g.detail('rear', 'dark_olive', f.shapes, [rect(1.3, 5.0, 0.65, 2.45)])
        screws(g, 'rear', f, [(0.6, 0.5), (0.6, 2.6), (5.7, 0.5), (5.7, 2.6)])
    lid = Face((1.41, 16.55, -19.6), (0, 0, -1), (-1, 0, 0))  # the top, right in the player's view
    g.detail('rear', 'gap', lid.shapes, lid.frame(0.4, 5.9, 0.35, 2.47, 0.08))
    g.detail('rear', 'gap', lid.shapes, [rect(1.0 + k * 0.5, 1.22 + k * 0.5, 0.75, 2.07) for k in range(5)])
    g.detail('rear', 'red', lid.shapes, [rect(4.3, 5.4, 0.75, 1.0), rect(4.3, 5.4, 1.82, 2.07)])
    back = Face((-1.4, 13.0, -28.3), (1, 0, 0), (0, 1, 0))  # the end plate: faces the player
    back.n = Vector((0, 0, -1))
    g.detail('rear', 'metal', back.raised, [rect(0.1, 2.7, 0.2, 2.6)], 0.08)
    g.detail('rear', 'gap', back.shapes, [rect(0.45, 2.35, 1.5, 2.2)], 0.09)
    g.detail('rear', 'glow', back.shapes, [rect(0.55 + k * 0.6, 1.0 + k * 0.6, 1.62, 2.08) for k in range(3)], 0.10)
    g.detail('rear', 'red', back.shapes, [rect(0.45, 2.35, 0.65, 0.85)], 0.09)

    # The grip, where the Shotgun's is: rubber on a steel spine, and an olive foot.
    def grip_ring(z, y, half_deep, half_wide, tilt):
        return [(sx * half_wide * a, y + half_deep * b * tilt, z + half_deep * b)
                for sx, a, b in ((1, 0.55, 1), (1, 1, 0.5), (1, 1, -0.5), (1, 0.55, -1), (-1, 0.55, -1), (-1, 1, -0.5), (-1, 1, 0.5), (-1, 0.55, 1))]
    path = [(-24.4, 11.8, 2.4, 1.35, 0.10), (-25.0, 9.2, 1.95, 1.25, 0.16), (-25.7, 6.4, 1.8, 1.25, 0.22), (-26.7, 3.4, 1.95, 1.25, 0.25)]
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in path]), 0.15)
    g.add('grip', 'steel', rings([grip_ring(-26.65, 3.5, 2.15, 1.45, 0.25), grip_ring(-27.0, 2.5, 2.25, 1.5, 0.25),
                                 grip_ring(-27.1, 2.0, 2.0, 1.3, 0.25)]), 0.08)
    for side in (1, -1):
        f = Face((side * 1.27, 3.9, -26.5 - side * 1.0), (0, 0, side), (0, 1, 0.33 * 1.0))
        f.n = Vector((side, 0, 0))
        g.detail('grip', 'gap', f.shapes, [rect(0.15, 1.85, 0.4 + k * 0.55, 0.55 + k * 0.55) for k in range(10)], 0.03)
    # The trigger's guard and the trigger.
    bar = lambda pts, w, t: rings([[(w, y + dy * t, z + dz * t), (-w, y + dy * t, z + dz * t), (-w, y - dy * t, z - dz * t), (w, y - dy * t, z - dz * t)]
                                   for z, y, dz, dy in pts])
    g.add('guard', 'metal', bar([(-16.6, 10.4, 1, 0), (-17.0, 8.4, 0.8, 0.6), (-18.2, 7.5, 0.2, 1), (-21.4, 7.5, 0, 1), (-23.6, 8.3, -0.3, 1)], 0.62, 0.24), 0.06)
    g.add('guard', 'metal', slab([(-15.8, 11.0), (-15.8, 10.2), (-23.5, 10.2), (-23.5, 11.6)], 1.2), 0.08)
    g.add('guard', 'steel', bar([(-20.2, 10.4, 1, 0), (-20.4, 9.3, 1, 0.1), (-19.9, 8.4, 1, 0.3)], 0.3, 0.25), 0.05)

    # The shell the left hand loads (joint 38): the Shotgun's place and size, a cell of its own look.
    g.add('spare', 'steel', tube([(13.1, 0.98), (13.3, 1.02), (14.1, 1.02), (14.15, 0.9)], r(32, 10), x=22.35, y=1.7), 0.03)
    g.add('spare', 'olive', tube([(14.1, 0.92), (16.7, 0.92), (17.3, 0.6)], r(32, 10), x=22.35, y=1.7), 0.05)
    g.detail('spare', 'glow', tube, [(15.0, 0.94), (15.5, 0.94)], 32, 22.35, 1.7, False)
    return g


JOINT = {'pump': 'g0_bone34', 'bolt': 'g0_bone34', 'spare': 'g1_bone38'}  # all other parts: g0_bone33
# How strongly each part mirrors the surroundings in the game (0-255; the Shotgun's: 40, 10, 0).
SHINE = {'barrel': 40, 'bolt': 40, 'cells': 25, 'rail': 10, 'guard': 10, 'receiver': 25, 'housing': 10, 'rear': 10, 'pump': 10,
         'grip': 0, 'spare': 25}
# How much texture each part gets for its size: more where the player looks.
DETAIL = {'housing': 1.25, 'rear': 1.35, 'rail': 1.1, 'bolt': 1.1, 'barrel': 0.8, 'grip': 0.75, 'spare': 0.9, 'guard': 0.8}


# ---- Materials ------------------------------------------------------------------------------------------

def wear(n, radius=0.30):
    """Two masks made from the shape: 1 on worn edges, 1 in dirty corners; and three noises."""
    pos = n('NewGeometry')
    normal = n('NewGeometry', out=1)
    round_normal = n('Bevel', {'Radius': radius}, samples=8)
    bend = n('VectorMath', {0: normal, 1: round_normal}, operation='DOT_PRODUCT', out=1)
    broad = n('TexNoise', {'Vector': pos, 'Scale': 0.45, 'Detail': 4.0})
    fine = n('TexNoise', {'Vector': pos, 'Scale': 3.2, 'Detail': 8.0, 'Roughness': 0.7})
    streaks = n('TexNoise', {'Vector': n('Mapping', {'Vector': pos, 'Scale': (6.0, 0.35, 6.0)}), 'Scale': 1.4, 'Detail': 5.0})
    amount = n.math('ADD', n.math('SUBTRACT', 1.0, bend), n.math('MULTIPLY', n.math('SUBTRACT', fine, 0.5), 0.22))
    edge = n.ramp(n.math('ADD', amount, n.math('MULTIPLY', n.math('SUBTRACT', broad, 0.5), 0.22)), 0.030, 0.075)
    dirt = n.ramp(n('AmbientOcclusion', {'Distance': 1.6}, out=1, samples=12), 0.85, 0.30)
    return pos, edge, dirt, broad, fine, streaks


def paint(name, colour, light, chips=1.0):
    """Worn paint: bare steel on the edges with a dark rim round each chip, faint scratches along
    the gun, sun-bleached patches, dirt in the corners."""
    n = Nodes(name)
    soft = n('Bevel', {'Radius': 0.75}, samples=8)  # light runs over the flat faces, as if painted
    pos, edge, dirt, broad, fine, streaks = wear(n)
    c = n.mix(n.ramp(broad, 0.35, 0.68), colour, light)
    c = n.mix(n.math('MULTIPLY', n.ramp(fine, 0.42, 0.62), 0.35), c, tuple(v * 0.62 for v in colour))
    scratch = n.math('MULTIPLY', n.ramp(streaks, 0.665, 0.70), 0.55 * chips)
    c = n.mix(scratch, c, tuple(min(1.0, v * 2.2 + 0.05) for v in light))
    # a rim: where the mask is only halfway, the primer shows
    c = n.mix(n.math('MULTIPLY', n.ramp(edge, 0.05, 0.35), chips), c, tuple(v * 0.35 for v in colour))
    bare = n.math('MULTIPLY', n.ramp(edge, 0.45, 0.70), chips)
    c = n.mix(bare, c, (0.62, 0.66, 0.56))
    c = n.mix(n.math('MULTIPLY', dirt, 0.92), c, (0.012, 0.013, 0.010))
    bump = n('Bump', {'Height': n.math('SUBTRACT', n.math('MULTIPLY', fine, 0.35), bare), 'Strength': 0.5, 'Distance': 0.08, 'Normal': soft})
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.50, 'Metallic': n.math('MULTIPLY', bare, 0.5), 'Normal': bump}))


def metal(name, colour, light, rough, edges):
    """Machined metal: brushed along the gun, bright where edges are rubbed."""
    n = Nodes(name)
    soft = n('Bevel', {'Radius': 0.9}, samples=8)
    pos, edge, dirt, broad, fine, streaks = wear(n)
    c = n.mix(n.ramp(streaks, 0.30, 0.70), colour, light)
    c = n.mix(n.math('MULTIPLY', n.ramp(broad, 0.45, 0.72), 0.35), c, tuple(v * 0.55 for v in colour))
    c = n.mix(n.math('MULTIPLY', edge, 0.9), c, edges)
    c = n.mix(n.math('MULTIPLY', n.ramp(streaks, 0.68, 0.71), 0.4), c, edges)
    c = n.mix(n.math('MULTIPLY', dirt, 0.9), c, (0.010, 0.010, 0.012))
    roughness = n.math('ADD', n.math('MULTIPLY', streaks, 0.18), rough)
    bump = n('Bump', {'Height': streaks, 'Strength': 0.25, 'Distance': 0.04, 'Normal': soft})
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': roughness, 'Metallic': 1.0, 'Normal': bump}))


def rubber():
    n = Nodes('rubber')
    pos, edge, dirt, broad, fine, streaks = wear(n)
    grain = n('TexVoronoi', {'Vector': pos, 'Scale': 5.0})
    c = n.mix(n.ramp(grain, 0.1, 0.6), (0.030, 0.030, 0.032), (0.014, 0.014, 0.015))
    c = n.mix(n.math('MULTIPLY', edge, 0.5), c, (0.10, 0.10, 0.10))
    c = n.mix(n.math('MULTIPLY', dirt, 0.7), c, (0.004, 0.004, 0.004))
    bump = n('Bump', {'Height': grain, 'Strength': 0.5, 'Distance': 0.06})
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.65, 'Normal': bump}))


def flat(name, colour):
    n = Nodes(name)
    return n.done(n('BsdfPrincipled', {'Base Color': (*colour, 1.0), 'Roughness': 0.8}))


def red_paint(under):
    """The markings: red, worn through to the olive here and there."""
    n = Nodes('red')
    pos = n('NewGeometry')
    fine = n('TexNoise', {'Vector': pos, 'Scale': 2.6, 'Detail': 8.0, 'Roughness': 0.75})
    c = n.mix(n.ramp(fine, 0.56, 0.62), (0.55, 0.010, 0.006), under)
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.55}))


def glow():
    n = Nodes('glow')
    facing = n('AmbientOcclusion', {'Distance': 0.5}, out=1, samples=8)
    c = n.mix(n.ramp(facing, 0.2, 0.9), (0.02, 0.22, 0.95), (0.35, 0.80, 1.0))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def materials():
    olive, light = (0.040, 0.054, 0.018), (0.072, 0.090, 0.034)
    return {'olive': paint('olive', olive, light), 'dark_olive': paint('dark_olive', tuple(v * 0.45 for v in olive), tuple(v * 0.55 for v in light), 0.5),
            'metal': metal('metal', (0.028, 0.030, 0.035), (0.058, 0.061, 0.068), 0.20, (0.50, 0.52, 0.56)),
            'steel': metal('steel', (0.095, 0.099, 0.107), (0.185, 0.190, 0.200), 0.18, (0.95, 0.96, 0.97)),
            'rubber': rubber(), 'gap': flat('gap', (0.006, 0.006, 0.007)), 'red': red_paint(olive), 'glow': glow()}


def studio():
    """The light that is painted on: a sky that is bright above, with a softbox to each side (the
    streaks on the tubes), and dark below. The bake looks at each point straight on, so what a
    surface mirrors depends only on where it faces: a highlight stays in its place, as in a
    painted texture."""
    world = bpy.data.worlds.new('studio')
    bpy.context.scene.world = world
    world.use_nodes = True
    tree = world.node_tree
    tree.nodes.clear()
    new = lambda kind, **k: (lambda node: [setattr(node, a, v) for a, v in k.items()] and node or node)(tree.nodes.new('ShaderNode' + kind))
    split = new('SeparateXYZ')
    tree.links.new(new('TexCoord').outputs['Generated'], split.inputs[0])
    ramp = new('ValToRGB')
    remap = new('MapRange')
    remap.inputs['From Min'].default_value = -1.0
    tree.links.new(split.outputs[2], remap.inputs['Value'])
    tree.links.new(remap.outputs[0], ramp.inputs[0])
    stops = [(0.0, 0.05), (0.40, 0.10), (0.52, 0.22), (0.60, 0.34), (0.66, 2.2), (0.74, 2.6), (0.79, 0.45), (0.90, 0.80), (1.0, 1.35)]
    while len(ramp.color_ramp.elements) < len(stops): ramp.color_ramp.elements.new(0.5)
    for e, (at, v) in zip(ramp.color_ramp.elements, stops): e.position, e.color = at, (v * 0.97, v, v * 1.02, 1.0)
    background, out = new('Background'), new('OutputWorld')
    background.inputs[1].default_value = 1.35
    tree.links.new(ramp.outputs[0], background.inputs[0])
    tree.links.new(background.outputs[0], out.inputs[0])


# ---- Texture space and the bake -----------------------------------------------------------------------------

def islands(mesh):
    """The faces of each island (faces joined through corners at the same texture position)."""
    uv = mesh.uv_layers.active.data
    parent = list(range(len(mesh.polygons)))
    def find(a):
        while parent[a] != a: parent[a] = parent[parent[a]]; a = parent[a]
        return a
    first = {}
    for p in mesh.polygons:
        for l in p.loop_indices:
            key = (mesh.loops[l].vertex_index, round(uv[l].uv[0], 5), round(uv[l].uv[1], 5))
            if key in first: parent[find(p.index)] = find(first[key])
            else: first[key] = p.index
    groups = {}
    for p in mesh.polygons: groups.setdefault(find(p.index), []).append(p)
    return groups.values()


CAGE = {}                      # how far outside a part's low shape its rays start, where 0.30 isn't right
RIGHT, MARGIN = 0.65, 0.005    # how large the right side of a gun is in the picture, and the space between islands


def unwrap(low):
    """Faces with the attribute 'mapped' keep the texture coordinates they were made with (hydra_model.py)."""
    select(list(low.values()))
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.object.mode_set(mode='OBJECT')
    for o in low.values():
        mapped = o.data.attributes.get('mapped')
        if mapped:
            for p in o.data.polygons: p.select = not mapped.data[p.index].value
    bpy.context.tool_settings.mesh_select_mode = (False, False, True)     # by face, or all of them end up selected
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(50), island_margin=0.005, area_weight=0.2, scale_to_bounds=False)
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode='OBJECT')
    for name, o in low.items():
        uv = o.data.uv_layers.active.data
        for faces in islands(o.data):
            area = sum(p.area for p in faces)
            n = sum((p.normal * p.area for p in faces), Vector()) / max(area, 1e-6)
            k = DETAIL.get(name, 1.0)  # Blender's axes: x left, -y forward, z up
            if n.z < -0.6: k *= 0.5      # the underside,
            elif n.x < -0.5: k *= RIGHT  # the right side
            elif n.y < -0.8 or (n.y > 0.8 and name not in ('rear', 'housing')): k *= 0.55  # the front, inner ends
            for p in faces:
                for l in p.loop_indices: uv[l].uv *= k
    select(list(low.values()))
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(margin=MARGIN, rotate=True, rotate_method='AXIS_ALIGNED')
    bpy.ops.object.mode_set(mode='OBJECT')


def bake(high, low, picture='shredder'):
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = SAMPLES
    scene.cycles.use_denoising = False
    image = bpy.data.images.new(picture, TEX, TEX, alpha=True)
    image.generated_color = (0, 0, 0, 0)
    target = bpy.data.materials.new('target')
    target.use_nodes = True
    node = target.node_tree.nodes.new('ShaderNodeTexImage')
    node.image = image
    target.node_tree.nodes.active = node
    bk = scene.render.bake
    bk.use_selected_to_active, bk.cage_extrusion, bk.max_ray_distance = True, 0.30, 0.9
    bk.margin = 0  # a part's margin would paint over the parts baked before it; fill_gaps does it at the end
    bk.view_from = 'ABOVE_SURFACE'
    bk.use_pass_direct = bk.use_pass_indirect = bk.use_pass_diffuse = bk.use_pass_emit = bk.use_pass_glossy = True
    bk.use_pass_transmission = False
    first = True
    for name, obj in low.items():
        obj.data.materials.clear()
        obj.data.materials.append(target)
        for n, h in high.items():  # the moving parts and the spare shell shade nothing but themselves
            h.hide_render = n != name and (n in JOINT or name in JOINT)
        for o in low.values(): o.hide_render = o is not obj
        select([high[name], obj], active=obj)
        bk.cage_extrusion = CAGE.get(name, 0.30)
        bk.use_clear = first
        first = False
        bpy.ops.object.bake(type='COMBINED')
    kit.TEX = TEX
    kit.fill_gaps(image)
    image.filepath_raw = os.path.join(OUT, f'{picture}.png')
    image.file_format = 'PNG'
    image.save()
    for o in low.values(): o.hide_render = False
    return image


def by_part(gun, mats=None):
    """The pieces of each part joined into one object (with their materials, for HIGH)."""
    parts = {}
    for part, material, obj in gun.pieces:
        if mats:
            obj.data.materials.clear()
            obj.data.materials.append(mats[material])
        parts.setdefault(part, []).append(obj)
    return {name: join(objs, name) for name, objs in parts.items()}


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    studio()
    high, low = by_part(build(True), materials()), by_part(build(False))
    print(f'[shredder] {triangles(low.values())} triangles:', {n: triangles([o]) for n, o in low.items()})
    unwrap(low)
    image = bake(high, low)
    for o in high.values(): bpy.data.objects.remove(o)
    for name, o in low.items():  # one material for each reflection strength, all with the one texture
        look = SLOT + (f'_e{SHINE[name]}_m0' if SHINE[name] else '')
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get(look) or kit.game_material(image, look))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'shredder.blend'))
    if '--no-render' not in ARGS: kit.pictures([o for n, o in low.items() if n != 'spare'], os.path.join(OUT, 'view'))

    # Third person and pickup: the same gun without the parts nobody sees, thinned out, as the
    # Shotgun's third-person model lies: muzzle along -x, up +z (the numbers fit its size).
    copies = []
    for name, o in low.items():
        if name == 'spare': continue
        c = o.copy()
        c.data = c.data.copy()
        bpy.context.scene.collection.objects.link(c)
        copies.append(c)
    tp = join(copies, 'g0_bone0')
    modify(tp, 'DECIMATE', ratio=0.7)
    for v in tp.data.vertices:
        x, y, z = v.co.x, v.co.z, -v.co.y
        v.co = to_blender((-z * TP_SCALE + TP_AT[0], -x * TP_SCALE + TP_AT[1], y * TP_SCALE + TP_AT[2]))
    tp.data.materials.clear()
    tp.data.materials.append(bpy.data.materials.get(SLOT) or kit.game_material(image, SLOT))
    fix_normals(tp)
    print(f'[shredder] third person: {triangles([tp])} triangles')
    kit.export([tp], os.path.join(OUT, 'shredder_tp.glb'))
    bpy.data.objects.remove(tp)

    by_joint = {}
    for name, o in low.items(): by_joint.setdefault(JOINT.get(name, 'g0_bone33'), []).append(o)
    kit.export([join(parts, joint) for joint, parts in by_joint.items()], os.path.join(OUT, 'shredder_fp.glb'))


TP_SCALE, TP_AT = 10.0, (-164.0, -5.5, -90.0)  # measured: puts it where the Shotgun's third-person model lies

if __name__ == '__main__': main()
