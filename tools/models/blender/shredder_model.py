# The Shredder's model, made from scratch in Blender (headless). make_shredder.py runs this.
#
#   blender --background --factory-startup --python shredder_model.py -- <out dir> [--quick] [--no-render]
#
# The design: Turok 2's Shredder as a Perfect Dark gun. At the front an eight-sided framed housing with olive
# panels, vents, a red marking and a recessed slot, and a short thick muzzle. Under it the pump: a row of
# ribbed dark cells, which the left hand holds. Behind it a bare dark barrel and the big round drum with
# its ten chambers; a dark bar runs over the drum to the small rear block with the slanted grip.
#
# How it is made (the same way as Gemini, whose helpers it uses):
#   1. The gun is a list of PIECES (prisms, tubes, plates) in the game's gun coordinates:
#      x = left, y = up, z = forward, in XBLA mesh units. The Shotgun's skeleton animates it, so
#      the grip and the trigger sit where the Shotgun's are. Joint 34 = the pump, 38 = the shell in
#      the left hand, 35 = the drum, 36 = the front (barrel, housing, top bar), which a shot throws
#      back: our code moves those two (src/main.cpp ShredPoseGun), and holds the left hand lower.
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

# Outlines seen from the front, left side first, from the top down. The housing is a regular octagon round
# the barrel, a flat side up: on each side a slope with the marking and the vents, an upright wall with the
# slot, and a slope below.
HOUSING_R = 3.85  # from the barrel's middle to a flat side
HOUSING = [(x, AXIS + y) for x, y in ((math.sin(a) * HOUSING_R / math.cos(math.pi / 8), math.cos(a) * HOUSING_R / math.cos(math.pi / 8))
                                      for a in (math.pi / 8 * k for k in (1, 3, 5, 7, 9, 11, 13, 15)))]
# The pump: as wide as the Shotgun's where the hand closes round it, but 3 lower (pd_shredder.h kArmDown).
PUMP = [(1.8, 10.2), (2.35, 9.4), (2.25, 8.6), (1.5, 7.7), (1.35, 6.0), (0.75, 5.3), (-0.75, 5.3), (-1.35, 6.0), (-1.5, 7.7), (-2.25, 8.6), (-2.35, 9.4), (-1.8, 10.2)]
PUMP_MID = (0.0, 8.0)
BREECH = [(0.95, 14.85), (1.85, 13.9), (1.85, 10.7), (1.2, 9.95), (-1.2, 9.95), (-1.85, 10.7), (-1.85, 13.9), (-0.95, 14.85)]
REAR = [(1.15, 16.3), (2.15, 15.3), (2.15, 12.2), (1.5, 11.4), (-1.5, 11.4), (-2.15, 12.2), (-2.15, 15.3), (-1.15, 16.3)]
HOUSING_BACK, PANEL_BACK, PANEL_FRONT, FRONT_END = 1.1, 4.1, 17.2, 20.5
# The muzzle stands out this far so that the player sees it: the eye is above and to the left, and looks past
# the housing's front edge (from about 27 on, the neck; the muzzle's end wholly).
MUZZLE_END = 34.0

# The drum turns one chamber a shell, so its ten sides must look alike wherever they stand: the game's
# version is ONE slice, baked as the side that faces up and left, and repeated ten times (gun_kit.py `repeat`).
CHAMBERS, DRUM_Y, DRUM_R, SLICE = 10, 12.4, 4.2, 54   # its axis's height = pd_shredder.h kDrumAxis
DRUM_BACK, DRUM_FRONT = -15.6, -4.6


def slope(outline, i, z, side):  # the face between two outline points, to draw on; u runs so that text reads
    (x0, y0), (x1, y1) = outline[i], outline[i + 1]  # upper and lower edge, on the left (+x)
    if side > 0: return Face((x1, y1, z), (0, 0, -1), (x0 - x1, y0 - y1, 0))  # seen from the left, forward is to the left
    return Face((-x1, y1, z), (0, 0, 1), (x1 - x0, y0 - y1, 0))


def facets(outline, steps, **k):
    """A `shell` whose sides stay flat, however small the angle between them."""
    o = shell(outline, steps, **k)
    o.data.set_sharp_from_angle(angle=math.radians(16))
    return o


def drum_ring(steps):
    """A ten-sided body round the drum's axis, one flat side up: steps = [(z, radius to a corner), ...]."""
    angles = [2 * math.pi * i / CHAMBERS for i in range(CHAMBERS)]
    o = rings([[(r * math.cos(a), DRUM_Y + r * math.sin(a), z) for a in angles] for z, r in steps], closed=False)
    o.data.set_sharp_from_angle(angle=math.radians(16))
    return o


def one_slice(obj):
    """Only the side of a drum_ring that faces up and left."""
    import bmesh
    b = bmesh.new()
    b.from_mesh(obj.data)
    def away(f):
        c = f.calc_center_median()  # Blender's axes: x left, z up
        return abs((math.degrees(math.atan2(c.z - DRUM_Y, c.x)) - SLICE + 180) % 360 - 180) > 10
    bmesh.ops.delete(b, geom=[f for f in b.faces if away(f)], context='FACES')
    b.to_mesh(obj.data)
    b.free()
    return obj


def build_drum(g):
    def add(part, material, steps, bevel): g.add(part, material, drum_ring(steps) if g.high else one_slice(drum_ring(steps)), bevel)
    k = math.cos(math.pi / CHAMBERS)        # from a corner's radius to a side's
    back, front, r = DRUM_BACK, DRUM_FRONT, DRUM_R
    add('drum', 'steel', [(back + 0.35, r * 0.80), (back, r * 0.83), (back, r * 0.92), (back + 0.6, r), (back + 1.7, r), (back + 1.7, r * 0.95)], 0.10)
    add('drum', 'metal', [(back + 1.7, r * 0.945), (front - 1.5, r * 0.945)], 0.05)
    add('drum', 'steel', [(front - 1.5, r * 0.95), (front - 1.5, r), (front - 0.6, r), (front, r * 0.92), (front, r * 0.83), (front - 0.35, r * 0.80)], 0.10)
    add('drum_face', 'metal', [(back + 0.35, r * 0.80), (back + 0.35, 1.2)], 0)
    add('drum_front', 'metal', [(front - 0.35, 1.0), (front - 0.35, r * 0.80)], 0)   # (the barrel covers its middle)
    if not g.high: return
    a0, a1 = back + 1.7, front - 1.5
    long, half = a1 - a0, r * 0.945 * math.sin(math.pi / CHAMBERS)
    mid = long / 2
    for i in range(CHAMBERS):
        a = math.radians(90 + 36 * i)
        c, s = math.cos(a), math.sin(a)
        out = r * 0.945 * k
        side = Face((c * out, DRUM_Y + s * out, a1), (0, 0, -1), (-s, c, 0))   # u: 0 to `long`, backwards; v: about the middle
        # Two olive plates in a dark frame, and a bright band between them with the chamber's light.
        for u0, u1 in ((0.30, mid - 0.75), (mid + 0.75, long - 0.30)):
            w, cut = half - 0.22, 0.28
            plate = [(u0 + cut, -w), (u1 - cut, -w), (u1, -w + cut), (u1, w - cut), (u1 - cut, w), (u0 + cut, w), (u0, w - cut), (u0, -w + cut)]
            g.detail('drum', 'olive', side.raised, [plate], 0.16)
            seat = Face(side.point(0, 0, 0.16), side.u, side.v)
            g.detail('drum', 'gap', seat.shapes, [rect(u0 + 0.70, u1 - 0.70, v - 0.06, v + 0.06) for v in (-0.45, 0.45)], 0.012)
        g.detail('drum', 'steel', side.raised, [rect(mid - 0.52, mid + 0.52, -half + 0.05, half - 0.05)], 0.22)
        band = Face(side.point(0, 0, 0.22), side.u, side.v)
        g.detail('drum', 'gap', band.shapes, [rect(mid - 0.27, mid + 0.27, -0.72, 0.72)], 0.012)
        g.detail('drum', 'glow', band.shapes, [rect(mid - 0.13, mid + 0.13, -0.60, 0.60)], 0.022)
        g.detail('drum_front', 'gap', Face((0, DRUM_Y, front - 0.35), (s, -c, 0), (c, s, 0)).shapes, [rect(-0.75, 0.75, 2.85, 2.95)], 0.015)
        # The back, which faces the player: a framed port for each chamber.
        face = Face((0, DRUM_Y, back + 0.35), (-s, c, 0), (c, s, 0))           # u: across the port, v: out from the axis
        face.n = Vector((0, 0, -1))
        g.detail('drum_face', 'steel', face.raised, [[(-0.62, 2.42), (0.62, 2.42), (0.76, 2.58), (0.84, 3.10), (0.72, 3.24), (-0.72, 3.24), (-0.84, 3.10), (-0.76, 2.58)]], 0.14)
        port = Face(face.point(0, 0, 0.14), face.u, face.v)
        port.n = Vector((0, 0, -1))
        g.detail('drum_face', 'gap', port.shapes, [rect(-0.60, 0.60, 2.60, 3.07)], 0.012)
        g.detail('drum_face', 'olive', port.shapes, [rect(-0.50, 0.50, 2.68, 2.99)], 0.02)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    random.seed(52)

    # The barrel: thick and dark between the drum and the housing, then the muzzle: a heavy collar with a bore.
    g.add('barrel', 'metal', tube([(-4.8, 1.95), (3.1, 1.95)], r(64, 14), closed=False), 0)
    g.add('barrel', 'steel', tube([(-1.5, 1.95), (-1.4, 2.15), (-0.3, 2.15), (-0.2, 1.95)], r(64, 14), closed=False), 0.04)
    g.detail('barrel', 'gap', tube, [(-1.95, 1.965), (-1.75, 1.965)], 64, 0.0, AXIS, False)
    g.add('barrel', 'metal', tube([(19.0, 2.2), (28.6, 2.2)], r(48, 14), closed=False), 0)
    g.add('barrel', 'steel', tube([(28.3, 2.2), (28.5, 2.9), (29.4, 2.9), (29.4, 2.75)], r(48, 14), closed=False), 0.06)
    g.add('barrel', 'metal', tube([(29.4, 2.76), (MUZZLE_END - 1.1, 2.76)], r(48, 14), closed=False), 0)
    for z in (30.1, 31.3): g.detail('barrel', 'gap', tube, [(z, 2.775), (z + 0.45, 2.775)], 48, 0.0, AXIS, False)
    g.add('barrel', 'steel', tube([(MUZZLE_END - 1.1, 2.75), (MUZZLE_END - 1.1, 2.9), (MUZZLE_END - 0.4, 2.9), (MUZZLE_END, 2.5), (MUZZLE_END, 1.75), (MUZZLE_END - 2.3, 1.6)], r(48, 14)), 0.06)
    g.detail('barrel', 'glow', Face((0, AXIS, MUZZLE_END - 2.3), (1, 0, 0), (0, 1, 0)).shapes, [circle(0, 0, 1.55, 24)], 0.05)

    # The housing: two heavy bright frames, the olive body between them set a little deeper. Its back is a
    # dark hollow that the barrel comes out of.
    g.add('housing', 'steel', facets(HOUSING, [(HOUSING_BACK + 2.2, 0.62), (HOUSING_BACK, 0.80), (HOUSING_BACK, 0.90), (HOUSING_BACK + 0.9, 1.04), (PANEL_BACK, 1.04), (PANEL_BACK, 0.93)]), 0.18)
    g.detail('housing', 'metal', shell, HOUSING, [(HOUSING_BACK + 2.12, 0.64), (HOUSING_BACK + 0.15, 0.80)], (0.0, AXIS), False)
    g.add('housing', 'olive', facets(HOUSING, [(PANEL_BACK - 0.1, 0.945), (PANEL_FRONT + 0.1, 0.945)], closed=False), 0.08)
    g.add('housing', 'steel', facets(HOUSING, [(PANEL_FRONT, 0.93), (PANEL_FRONT, 1.04), (PANEL_FRONT + 1.4, 1.04), (FRONT_END, 0.70)]), 0.18)
    inner = [(x * 0.945, AXIS + (y - AXIS) * 0.945) for x, y in HOUSING]
    outer = [(x * 1.04, AXIS + (y - AXIS) * 1.04) for x, y in HOUSING]
    long = PANEL_FRONT - PANEL_BACK          # 13.1
    for side in (1, -1):
        start = PANEL_FRONT if side > 0 else PANEL_BACK
        top, wall, low = (slope(inner, i, start, side) for i in range(3))
        # u: 0 to 13.1 along the panels; v: 0 to 3.0 up each side. The vents are at the front, the marking behind them.
        at, text = (1.4, 6.35) if side > 0 else (7.5, 1.45)
        g.detail('housing', 'gap', top.shapes, top.frame(0.4, long - 0.4, 0.20, 2.80, 0.09))
        g.detail('housing', 'metal', top.raised, [rect(at, at + 4.1, 0.50, 2.50)], 0.10)
        seat = Face(top.point(0, 0, 0.10), top.u, top.v)
        g.detail('housing', 'void', seat.shapes, [rect(at + 0.25 + k * 1.3, at + 1.25 + k * 1.3, 0.70, 2.30) for k in range(3)], 0.012)
        g.detail('housing', 'steel', seat.raised, [rect(at + 1.29 + k * 1.3, at + 1.51 + k * 1.3, 0.62, 2.38) for k in range(2)], 0.14)
        g.detail('housing', 'red', top.shapes, lettering('S-52', text, 0.70, 1.60), 0.022)
        screws(g, 'housing', top, [(0.95, 0.65), (0.95, 2.35), (long - 0.95, 0.65), (long - 0.95, 2.35)], 0.18)
        g.detail('housing', 'gap', low.shapes, low.frame(0.4, long - 0.4, 0.20, 2.80, 0.09))
        g.detail('housing', 'red', low.shapes, [[(at + 2.0 + k * 0.85, 0.70), (at + 2.42 + k * 0.85, 0.70), (at + 2.95 + k * 0.85, 2.30), (at + 2.53 + k * 0.85, 2.30)]
                                               for k in range(3)], 0.022)
        # the recessed slot: a steel rim round a dark hollow with the shot's blue at its bottom
        g.detail('housing', 'steel', wall.raised, wall.frame(2.0, 11.1, 0.45, 2.55, 0.26), 0.16)
        g.detail('housing', 'gap', wall.shapes, [rect(2.2, 10.9, 0.65, 2.35)], 0.03)
        g.detail('housing', 'glow', wall.shapes, [rect(2.45 + k * 1.45, 3.45 + k * 1.45, 0.86, 1.18) for k in range(6)], 0.045)
        g.detail('housing', 'metal', wall.raised, [rect(3.59 + k * 1.45, 3.77 + k * 1.45, 0.72, 2.28) for k in range(5)], 0.12)
        screws(g, 'housing', wall, [(1.0, 1.5), (long - 1.0, 1.5)], 0.2)
        for z0, z1 in ((HOUSING_BACK + 0.9, PANEL_BACK), (PANEL_FRONT, PANEL_FRONT + 1.4)):  # the frames' own screws and gaps
            at, w = z1 if side > 0 else z0, z1 - z0
            f = slope(outer, 1, at, side)
            screws(g, 'housing', f, [(w / 2, 0.55), (w / 2, 2.65)], 0.22)
            f = slope(outer, 2, at, side)
            screws(g, 'housing', f, [(w / 2, 1.66)], 0.22)
            g.detail('housing', 'gap', f.shapes, [rect(0.1, w - 0.1, 0.48, 0.58), rect(0.1, w - 0.1, 2.75, 2.85)])

    # The bar on top: from the front sight over the housing and the drum to the rear block, where it slides
    # in a bracket when the front is thrown back. Bright ribs at its ends, smooth in the middle.
    low_y, high_y, w = 17.2, 18.1, 0.55
    g.add('bar', 'metal', slab([(-19.0, low_y), (-19.0, high_y - 0.35), (-18.6, high_y), (18.2, high_y), (19.1, high_y - 0.8), (19.1, low_y)], w, 0.18), 0.06)
    for side in (1, -1):
        for first, last in ((-18.0, -11.5), (-4.5, 2.0)):
            f = Face((side * w, low_y, last if side > 0 else first), (0, 0, -side), (0, 1, 0))
            n = int((last - first) / 1.05)
            g.detail('bar', 'steel', f.raised, [rect(0.3 + k * 1.05, 0.72 + k * 1.05, 0.10, 0.74) for k in range(n)], 0.09)
    lid = Face((w, high_y, 17.9), (0, 0, -1), (-1, 0, 0))
    g.detail('bar', 'gap', lid.shapes, [rect(0.4 + k * 0.8, 0.72 + k * 0.8, 0.25, 2 * w - 0.25) for k in range(14)])
    g.detail('bar', 'gap', lid.shapes, [rect(22.5, 22.9, 0.25, 2 * w - 0.25), rect(30.1, 30.5, 0.25, 2 * w - 0.25)])
    g.add('bar', 'steel', slab([(16.8, high_y - 0.05), (17.6, 18.9), (17.9, 18.9), (18.0, high_y - 0.05)], 0.14), 0.03)

    # The pump: ribbed dark cells under the housing, with the shot's blue between the front ones, which the
    # hand leaves free. It moves (joint 34).
    steps, z = [(1.0, 0.84)], 1.0
    for k in range(7):
        steps += [(z + 0.15, 0.90), (z + 0.55, 1.05), (z + 2.05, 1.05), (z + 2.42, 0.90)]
        z += 2.6
    steps += [(z + 0.1, 0.86), (z + 0.9, 0.70)]
    g.add('pump', 'metal', shell(PUMP, steps, PUMP_MID), 0.10)
    for k in range(6):
        z = 1.0 + 2.6 * (k + 1)
        g.detail('pump', 'glow' if k >= 3 else 'gap', shell, PUMP, [(z - 0.17, 0.912), (z + 0.12, 0.912)], PUMP_MID, False)
    for k in range(7):  # a worn bright line along each rib
        z = 1.0 + 2.6 * k
        g.detail('pump', 'steel', shell, PUMP, [(z + 1.22, 1.052), (z + 1.48, 1.052)], PUMP_MID, False)
    # The rod the pump slides on, from the drum's housing forward.
    g.add('receiver', 'steel', tube([(-4.8, 0.6), (4.0, 0.6)], r(32, 8), y=9.9, closed=False), 0)

    build_drum(g)

    # The breech, between the drum and the rear block; and the bracket the top bar slides in.
    g.add('receiver', 'metal', shell(BREECH, [(-19.6, 1.0), (-15.9, 1.0), (-15.2, 0.86)], (0.0, 12.4)), 0.10)
    for side in (1, -1):
        wall = slope(BREECH, 1, -16.0 if side > 0 else -18.3, side)
        g.detail('receiver', 'gap', wall.shapes, [[(0.3 + k * 0.62, 0.7), (0.58 + k * 0.62, 0.7), (0.98 + k * 0.62, 3.0), (0.7 + k * 0.62, 3.0)] for k in range(3)])
    g.add('bracket', 'steel', slab([(-21.0, 15.8), (-20.4, 17.2), (-18.0, 17.2), (-17.4, 16.6), (-17.4, 14.4), (-18.0, 14.4)], 0.85, 0.13), 0.08)
    for x in (0.69, -0.69): g.add('bracket', 'steel', box(x - 0.11, x + 0.11, 17.1, 17.65, -20.2, -18.3), 0.05)

    # The rear block: a small square housing that repeats the front's: frame, olive panel.
    g.add('rear', 'steel', shell(REAR, [(-28.3, 0.80), (-27.6, 1.0), (-26.0, 1.0), (-26.0, 0.93)], (0.0, 14.1)), 0.12)
    g.add('rear', 'olive', shell(REAR, [(-26.1, 0.94), (-19.4, 0.94)], (0.0, 14.1), False), 0.07)
    g.add('rear', 'steel', shell(REAR, [(-19.5, 0.93), (-19.5, 1.0), (-18.4, 1.0), (-17.8, 0.84)], (0.0, 14.1)), 0.12)
    small = [(x * 0.94, 14.1 + (y - 14.1) * 0.94) for x, y in REAR]
    for side in (1, -1):
        f = slope(small, 1, -19.6 if side > 0 else -25.9, side)
        g.detail('rear', 'steel', f.raised, f.frame(1.1, 5.2, 0.42, 2.48, 0.2), 0.10)
        g.detail('rear', 'dark_olive', f.shapes, [rect(1.3, 5.0, 0.62, 2.28)])
        screws(g, 'rear', f, [(0.6, 0.45), (0.6, 2.45), (5.7, 0.45), (5.7, 2.45)])
    lid = Face((1.41, 16.18, -19.6), (0, 0, -1), (-1, 0, 0))  # the top, right in the player's view
    g.detail('rear', 'gap', lid.shapes, lid.frame(0.4, 5.9, 0.50, 2.32, 0.08))
    g.detail('rear', 'gap', lid.shapes, [rect(1.0 + k * 0.5, 1.22 + k * 0.5, 0.75, 2.07) for k in range(5)])
    g.detail('rear', 'red', lid.shapes, [rect(4.3, 5.4, 0.75, 1.0), rect(4.3, 5.4, 1.82, 2.07)])
    back = Face((-1.4, 13.0, -28.3), (1, 0, 0), (0, 1, 0))  # the end plate: faces the player
    back.n = Vector((0, 0, -1))
    g.detail('rear', 'metal', back.raised, [rect(0.15, 2.65, 0.1, 2.35)], 0.08)
    g.detail('rear', 'gap', back.shapes, [rect(0.45, 2.35, 1.35, 2.05)], 0.09)
    g.detail('rear', 'glow', back.shapes, [rect(0.55 + k * 0.6, 1.0 + k * 0.6, 1.47, 1.93) for k in range(3)], 0.10)
    g.detail('rear', 'red', back.shapes, [rect(0.45, 2.35, 0.5, 0.7)], 0.09)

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


FRONT = 'g0_bone36'
JOINT = {'pump': 'g0_bone34', 'spare': 'g1_bone38', 'drum': 'g0_bone35', 'drum_face': 'g0_bone35', 'drum_front': 'g0_bone35',
         'barrel': FRONT, 'housing': FRONT, 'bar': FRONT}  # all other parts: g0_bone33
# How strongly each part mirrors the surroundings in the game (0-255; the Shotgun's: 40, 10, 0).
SHINE = {'barrel': 40, 'bar': 10, 'guard': 10, 'receiver': 25, 'bracket': 25, 'housing': 10, 'rear': 10, 'pump': 25,
         'drum': 10, 'drum_face': 10, 'drum_front': 10, 'grip': 0, 'spare': 25}
# How much texture each part gets for its size: more where the player looks. (The drum's is one slice of ten,
# and `unwrap` takes what faces back for unseen.)
DETAIL = {'housing': 1.05, 'rear': 1.3, 'bar': 1.0, 'barrel': 1.0, 'grip': 0.7, 'spare': 0.8, 'guard': 0.7, 'pump': 0.9, 'drum': 1.8, 'drum_face': 3.3}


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


def void():
    """An opening: dark whatever the sky above it, which `gap` would mirror a little."""
    n = Nodes('void')
    return n.done(n('Emission', {'Color': (0.006, 0.006, 0.007, 1.0), 'Strength': 1.0}))


def materials():
    olive, light = (0.040, 0.054, 0.018), (0.072, 0.090, 0.034)
    return {'olive': paint('olive', olive, light), 'dark_olive': paint('dark_olive', tuple(v * 0.45 for v in olive), tuple(v * 0.55 for v in light), 0.5),
            'metal': metal('metal', (0.028, 0.030, 0.035), (0.058, 0.061, 0.068), 0.20, (0.50, 0.52, 0.56)),
            'steel': metal('steel', (0.095, 0.099, 0.107), (0.185, 0.190, 0.200), 0.18, (0.95, 0.96, 0.97)),
            'rubber': rubber(), 'gap': flat('gap', (0.006, 0.006, 0.007)), 'red': red_paint(olive), 'glow': glow(),
            'void': void()}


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
    import gun_kit  # (here: it borrows this file's helpers itself)
    gun_kit.make('shredder', build, materials, SLOT, JOINT, SHINE, DETAIL, 0.0, TP_SCALE, TP_AT, tp_ratio=0.7, spare=('spare',),
                 eye=(10.0, 27.0, -40.1, 55, 2.0), repeat={part: (CHAMBERS, (0.0, DRUM_Y)) for part in ('drum', 'drum_face', 'drum_front')})


TP_SCALE, TP_AT = 10.0, (-164.0, -5.5, -90.0)  # measured: puts it where the Shotgun's third-person model lies

if __name__ == '__main__': main()
