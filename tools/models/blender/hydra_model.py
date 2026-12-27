# The Hydra's model, made from scratch in Blender (headless). make_hydra.py runs this.
#
#   blender --background --factory-startup --python hydra_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a Maian gun that looks grown, not built, and dark. Ribbed flesh, almost black, under a shell of
# black glass that is split down the back like a beetle's. Behind, the split opens: three pores lie in it, in
# the player's view, and the game code lights one more with each step of the charge (src/main.cpp, "The
# Hydra"). In front, three necks bend round one mouth, where the shot comes out. Magenta only in eyes, pores
# and the thin line under the shell.
#
# How it is made: gun_kit.py's steps, with gemini_model.py's grown shapes (tubes along curves, fused). The
# Callisto's skeleton animates it: joint 33 is the gun, joint 40 the orb that the left hand presses into the
# belly in a reload.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import gun_kit as gun
import shredder_model as sh
from gemini_model import QUICK, join, modify, spline, to_blender
from gemini_model import loft as grown
from mathutils import Vector
from shredder_model import Gun, make_object, rings

# ---- The shell ---------------------------------------------------------------------------------------------

# Its cross-section along the gun: z, top, half width, the height where it is widest, bottom.
PROFILE = [(-16, 10.0, 2.6, 6.0, 2.0), (-8, 12.2, 3.5, 6.2, 0.4), (0, 13.0, 4.0, 5.8, -1.2), (8, 12.7, 4.1, 5.3, -1.9), (16, 11.4, 3.7, 4.8, -0.9), (24, 9.2, 2.6, 4.6, 1.2)]
ROUND = 12.0      # about how long the way is from the split over the side to the lower edge


def profile(z):
    return spline(PROFILE, (z + 16) / 40)[1:]


def shell_point(side, z, v, lift=0.0):
    """A point on the shell: side 1 = left, `v` = how far down from the split (0 to ROUND)."""
    def flat(z, v):
        top, wide, mid, low = profile(z)
        a = math.radians(142) * v / ROUND
        s, c = math.sin(a), math.cos(a)
        return Vector((side * wide * abs(s) ** 0.85 * (1 if s >= 0 else -1), mid + (top - mid if c > 0 else mid - low) * c, z))
    p = flat(z, v)
    if lift:
        n = (flat(z + 0.1, v) - flat(z - 0.1, v)).cross(flat(z, v + 0.1) - flat(z, v - 0.1)).normalized()
        if n.dot(p - Vector((0, profile(z)[2], z))) < 0: n = -n
        p = p + n * lift
    return p


def split(t):  # half as wide as the split is, from the back (0) to the front (1): it opens behind
    return 0.22 + 2.7 * max(0.0, 1 - t / 0.55) ** 1.7


def wing_place(t, a):
    """Where on the shell a wing's point is: t from its back edge to its front edge, a from the split down."""
    behind, front = -15.0 + 1.6 * (1 - min(a / 0.18, 1)) ** 2 + 12.5 * a ** 2.2, 21.5 - 3.5 * a * a
    v = split(t) + (ROUND - split(t)) * a
    return behind + (front - behind) * t, v


def wing(side, along, down, thick=0.55):
    """Half of the shell: its outside, and the rim down to its underside."""
    grid = [[wing_place(i / along, k / down) for k in range(down + 1)] for i in range(along + 1)]
    out = [[tuple(shell_point(side, z, v, 0.35)) for z, v in row] for row in grid]
    verts = [p for row in out for p in row]
    n = down + 1
    faces = [(i * n + k, i * n + k + 1, (i + 1) * n + k + 1, (i + 1) * n + k) for i in range(along) for k in range(down)]
    edge = [(i, 0) for i in range(along + 1)] + [(along, k) for k in range(1, n)] + [(i, down) for i in range(along - 1, -1, -1)] + [(0, k) for k in range(down - 1, 0, -1)]
    return verts, faces, edge, grid, n


def wing_glass(side, along, down):
    verts, faces, edge, grid, n = wing(side, along, down)
    # The edge turns in a little, so it catches the light as a thick piece of glass does.
    k0 = len(verts)
    for i, k in edge: verts.append(tuple(shell_point(side, *grid[i][k], 0.08)))
    m = len(edge)
    for e in range(m):
        (i0, a0), (i1, a1) = edge[e], edge[(e + 1) % m]
        faces.append((i0 * n + a0, i1 * n + a1, k0 + (e + 1) % m, k0 + e))
    return open_object(verts, faces, Vector((0, 5, 4)))


def wing_rim(side, along, down, top=0.08, bottom=-0.45):
    """The band under the shell's edge, all round, down into the flesh."""
    _, _, edge, grid, _ = wing(side, along, down)
    verts, faces, m = [], [], len(edge)
    for lift in (top, bottom):
        verts += [tuple(shell_point(side, *grid[i][k], lift)) for i, k in edge]
    for e in range(m): faces.append((e, (e + 1) % m, m + (e + 1) % m, m + e))
    return open_object(verts, faces, Vector((0, 5, 4)))


def open_object(verts, faces, inside):
    """An open skin, facing away from the gun's middle."""
    obj = make_object(verts, faces, 50)
    mesh = obj.data
    middle = lambda p: to_blender((0, inside.y, min(max(-p.center.y, -12), 20)))
    if sum(p.normal.dot(p.center - middle(p)) * p.area for p in mesh.polygons) < 0: mesh.flip_normals()
    return obj


# ---- What is engraved on the shell ---------------------------------------------------------------------------

def stroke(side, path, wide, lift, taper=True):
    """A line on the shell through (z, v) points, thin at its ends."""
    verts, faces = [], []
    n = len(path)
    for i, (z, v) in enumerate(path):
        (z0, v0), (z1, v1) = path[max(i - 1, 0)], path[min(i + 1, n - 1)]
        size = max(math.hypot(z1 - z0, v1 - v0), 1e-6)
        w = wide / 2 * (min(1.0, 4 * (i + 0.6) / n, 4 * (n - i - 0.4) / n) if taper else 1)
        for e in (-w, w): verts.append(tuple(shell_point(side, z - (v1 - v0) / size * e, v + (z1 - z0) / size * e, 0.35 + lift)))
    for i in range(n - 1): faces.append((2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2))
    return open_object(verts, faces, Vector((0, 5, 4)))


def curl(z, v, size, start, turns, way=1, steps=44):
    """A scroll: from its outer end at angle `start` (degrees) round into its middle."""
    out = []
    for i in range(steps + 1):
        t = i / steps
        a, r = math.radians(start) + way * turns * 2 * math.pi * t, size * (1 - t) ** 0.8 + 0.12
        out.append((z + r * math.cos(a), v + r * math.sin(a)))
    return out


def bend(points, steps=30):
    return [tuple(spline(points, i / steps)) for i in range(steps + 1)]


SCROLLS = [curl(0.0, 5.6, 2.7, 160, 2.1), curl(8.2, 4.6, 2.2, 20, 2.0, -1), curl(14.6, 5.6, 1.5, 200, 1.7), curl(6.2, 9.0, 1.3, 90, 1.6, -1), curl(-6.6, 3.9, 1.2, 0, 1.6, -1),
           bend([(-10.5, 3.9), (-7.0, 6.0), (-2.6, 4.7)]), bend([(2.4, 7.0), (4.6, 7.2), (6.6, 6.6), (10.3, 5.3)]), bend([(10.4, 5.4), (12.0, 7.4), (13.2, 5.1)]),
           bend([(-1.0, 8.6), (3.0, 9.9), (6.2, 10.4)]), bend([(8.0, 10.2), (12.0, 9.4), (16.0, 8.2)]), bend([(-3.6, 1.7), (2.0, 1.9), (8.0, 1.5), (15.0, 1.9)])]


# ---- The flesh ---------------------------------------------------------------------------------------------------

def ringed(points, count, deep, power=1.6, steps=200):
    """A tube's curve with `count` swollen rings along it, each full behind and tight in front."""
    out = []
    for i in range(steps + 1):
        t = i / steps
        p = spline(points, t)
        f = (t * count) % 1.0
        k = 1 - deep * (1 - (1 - f) ** power) if f > 0.12 else 1 - deep * (1 - f / 0.12)
        out.append((p[0], p[1], p[2], p[3] * k, p[4] * k))
    return out


TAIL = [(0, 4.5, -31.6, 0.15, 0.15), (0, 4.9, -28, 1.0, 1.1), (0, 5.4, -23, 1.9, 2.4), (0, 5.8, -18, 2.6, 3.4), (0, 6.0, -12, 3.0, 4.2), (0, 6.0, -6, 3.0, 4.6)]
TRUNK = [(0, 6.0, -13, 2.5, 3.6), (0, 6.1, -7, 3.1, 5.1), (0, 5.8, 1, 3.5, 5.9), (0, 5.2, 9, 3.6, 6.0), (0, 5.0, 16, 3.2, 5.2), (0, 4.7, 22, 2.7, 3.6), (0, 4.5, 24.5, 2.0, 2.2)]
BELLY = [(0, 0.5, 0.0, 1.8, 1.8), (0, -1.3, 3.5, 2.7, 3.2), (0, -1.9, 9, 3.0, 3.7), (0, -1.0, 14.5, 2.6, 3.0), (0, 0.8, 19, 1.7, 1.9)]
GRIP = [(0, 2.0, 1.2, 1.7, 2.6), (0, -1.5, 0.0, 1.35, 2.3), (0, -5.0, -1.4, 1.2, 2.1), (0, -8.2, -3.2, 1.3, 2.2), (0, -10.2, -4.4, 1.1, 2.0), (0, -10.8, -4.8, 0.5, 1.0)]
POUCH = Vector((0.6, -4.6, 12.6))         # where the orb goes in, from below: a soft opening in the belly
POUCH_OUT = Vector((0.30, -1.0, 0.18)).normalized()


# ---- The heads ------------------------------------------------------------------------------------------------------

AXIS_Y = 4.3                               # the mouth's height: the shot comes out here (part 50)
HEADS = ((0.0, 1.12), (112.0, 1.0), (-112.0, 1.0))    # where round the mouth (degrees from the top), and how far out


def around(angle, far):
    """(how far out, z, sideways) of a head -> the gun's coordinates."""
    a = math.radians(angle)
    out, across = Vector((math.sin(a), math.cos(a), 0)), Vector((math.cos(a), -math.sin(a), 0))
    return (lambda r, z, s=0.0: Vector((0, AXIS_Y, z)) + out * r * far + across * s), out, across


def head_curves(angle, far):
    at, out, _ = around(angle, far)
    curve = lambda pts: [(*at(r, z), a, b) for r, z, a, b in pts]
    return {'neck': curve([(1.8, 13.5, 1.8, 1.6), (4.0, 17.5, 1.9, 1.7), (5.6, 21.5, 1.55, 1.45), (5.9, 25.0, 1.5, 1.35), (5.2, 27.5, 1.3, 1.1)]),
            'head': curve([(6.0, 22.6, 1.3, 1.0), (6.2, 25.0, 2.35, 1.9), (5.6, 27.6, 2.2, 1.85), (4.3, 30.2, 1.35, 1.2), (3.0, 32.2, 0.55, 0.5), (2.6, 32.8, 0.1, 0.1)]),
            'jaw': curve([(4.6, 24.0, 1.2, 0.8), (3.9, 26.6, 1.6, 0.85), (2.8, 29.0, 1.0, 0.6), (1.9, 30.4, 0.15, 0.15)]),
            'hood': curve([(8.9, 18.6, 0.08, 0.08), (8.4, 20.8, 0.95, 0.55), (7.6, 23.2, 2.1, 1.15), (6.9, 25.9, 2.6, 1.75), (5.9, 28.8, 1.95, 1.6), (4.4, 31.6, 0.95, 1.0), (2.7, 34.0, 0.10, 0.12)]),
            'up': tuple(out)}


# ---- The gun -------------------------------------------------------------------------------------------------------------

def fuse(pieces, name, voxel, smooth, triangles=None):
    obj = join(pieces, name)
    modify(obj, 'REMESH', mode='VOXEL', voxel_size=voxel)
    modify(obj, 'SMOOTH', factor=0.5, iterations=smooth)
    if triangles:
        modify(obj, 'DECIMATE', ratio=triangles / max(1, sum(len(p.vertices) - 2 for p in obj.data.polygons)), use_symmetry=True, symmetry_axis='X')
    obj.data.polygons.foreach_set('use_smooth', [True] * len(obj.data.polygons))
    return obj


def bump(at, out, size, high=0.5, rings_=8, sides=20):
    """A round, low swelling on a surface: an eye or a pore."""
    out = Vector(out).normalized()
    a, b = Vector(at) - out * 0.25, Vector(at) + out * high
    pts = [(*(a + (b - a) * t), size * k, size * k) for t, k in ((0, 1.0), (0.45, 0.95), (0.75, 0.72), (0.93, 0.38), (1.0, 0.05))]
    up = (0, 1, 0) if abs(out.y) < 0.8 else (0, 0, 1)
    return grown('bump', pts, rings_, sides, up)


def top_of_flesh(body, z):
    """How high the skin is above the gun's middle at z."""
    hit, at, _, _ = body.ray_cast(to_blender((0, 40, z)), (0, 0, -1))
    return at.z if hit else 0.0


PORES = ((-13.0, 0.95), (-10.1, 0.85), (-7.4, 0.72))      # in the split, from the back: they show the charge


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The body: tail, trunk, ribbed belly and grip in one skin.
    fine = 0.16 if not QUICK else 0.22
    tail = grown('p', ringed(TAIL, 7, 0.17), 200, 40)
    belly = grown('p', ringed(BELLY, 7, 0.13, 1.0), 200, 40)
    pieces = [tail, grown('p', TRUNK, 50, 28), belly, grown('p', GRIP, 40, 24)]
    a, b = POUCH - POUCH_OUT * 1.0, POUCH + POUCH_OUT * 1.0
    pieces.append(grown('p', [(*a, 2.0, 2.0), (*(POUCH + POUCH_OUT * 0.6), 2.3, 2.3), (*b, 1.7, 1.7), (*(b + POUCH_OUT * 0.05), 1.2, 1.2)], 16, 28))
    body = fuse(pieces, 'flesh', fine if high else 0.25, 4, None if high else 1250)
    g.add('flesh', 'flesh', body, 0)
    g.detail('flesh', 'deep', bump, POUCH + POUCH_OUT * 0.95, POUCH_OUT, 1.35, 0.2)
    g.detail('flesh', 'ember', bump, POUCH + POUCH_OUT * 1.05, POUCH_OUT, 0.55, 0.2)
    if high:
        for k in range(9):      # the folds that close the opening
            turn = 2 * math.pi * k / 9
            side = POUCH_OUT.cross(Vector((0, 0, 1))).normalized()
            up = POUCH_OUT.cross(side)
            d = side * math.cos(turn) + up * math.sin(turn)
            p = [POUCH + POUCH_OUT * h + d * q for h, q in ((0.6, 2.2), (1.15, 1.6), (1.25, 0.9), (1.15, 0.5))]
            g.add('flesh', 'flesh', grown('fold', [(*p[0], 0.3, 0.2), (*p[1], 0.42, 0.3), (*p[2], 0.3, 0.22), (*p[3], 0.05, 0.05)], 16, 12, tuple(POUCH_OUT)), 0)
    for z, size in PORES:
        y = top_of_flesh(body, z)
        if high: print(f'[hydra] a pore at {y:.2f} {z:.2f}')    # src/pd_hydra.h kPores
        g.detail('flesh', 'lid', bump, (0, y - 0.05, z), (0, 1, 0), size * 1.35, 0.14, 8, 32)
        g.detail('flesh', 'pore', bump, (0, y, z), (0, 1, 0), size, 0.22, 8, 32)
    if high:                # a row of small pores down each side of the tail, one on each ring
        for k in range(5):
            t = (k + 1.42) / 7
            p = spline(TAIL, t)
            for side in (1, -1):
                for turn, size in ((52, 0.40), (100, 0.30)):
                    a = math.radians(turn)
                    out = Vector((side * math.sin(a), math.cos(a), 0))
                    at = Vector((side * math.sin(a) * p[3], p[1] + math.cos(a) * p[4], p[2]))
                    s = size * (0.55 + 0.7 * t)
                    g.detail('flesh', 'lid', bump, at - out * 0.1, out, s * 1.5, 0.16)
                    g.detail('flesh', 'ember', bump, at, out, s, 0.16)

    # The shell.
    for side in (1, -1):
        g.add('shell', 'glass', wing_glass(side, r(80, 11), r(40, 7)), 0)
        if high:    # a thin line of light right under the glass, the rest in its shade
            g.add('shell', 'rim', wing_rim(side, 80, 40, 0.08, -0.10), 0)
            g.add('shell', 'under', wing_rim(side, 80, 40, -0.10, -0.45), 0)
        else:
            g.add('shell', 'rim', wing_rim(side, 11, 7), 0)
        for path in SCROLLS:
            g.detail('shell', 'scroll', stroke, side, path, 0.42, 0.012)
            g.detail('shell', 'groove', stroke, side, path, 0.20, 0.020)
        g.detail('shell', 'groove', stroke, side, [wing_place(0.03 + 0.94 * i / 60, 0.94) for i in range(61)], 0.12, 0.014)

    # The mouth: a throat of flesh with the light deep inside.
    throat = [(20.5, 2.6), (24.5, 2.9), (26.4, 2.6), (27.0, 2.1), (26.6, 1.65), (24.8, 1.3), (22.5, 1.1)]
    g.add('mouth', 'flesh', sh.tube(throat, r(48, 12), y=AXIS_Y, closed=False), 0)
    g.add('mouth', 'throat', sh.tube([(24.9, 1.45), (24.91, 0.02)], r(48, 12), y=AXIS_Y, closed=False), 0)

    # The heads.
    for i, (angle, far) in enumerate(HEADS):
        c = head_curves(angle, far)
        at, out, across = around(angle, far)
        up = c['up']
        neck = grown('n', ringed(c['neck'], 6, 0.13, 1.0) if high else c['neck'], r(120, 6), r(32, 8), up)
        g.add('heads', 'flesh', neck, 0)
        g.add('heads', 'flesh', grown('h', c['head'], r(48, 6), r(32, 8), up), 0)
        g.add('heads', 'flesh', grown('j', c['jaw'], r(32, 4), r(24, 6), up), 0)
        g.add('heads', 'glass', grown('hood', c['hood'], r(60, 9), r(36, 8), up), 0)
        for s in (1, -1):
            eye, look = at(5.0, 28.0, s * 1.95), across * s + out * 0.20 + Vector((0, 0, 0.45))
            g.detail('heads', 'lid', bump, eye - look.normalized() * 0.1, look, 0.85, 0.20, 8, 32)
            g.detail('heads', 'eye', bump, eye, look, 0.60, 0.20, 8, 32)

    # The orb of a reload (joint 40), where the Callisto's is.
    g.add('spare', 'orb', grown('orb', [(0, -8.6, 16.6, 0.3, 0.3), (0, -10.4, 16.6, 1.25, 2.9), (0, -14.4, 16.6, 1.65, 4.6), (0, -19.0, 16.6, 1.5, 4.0), (0, -22.4, 16.6, 0.3, 0.6)], r(48, 9), r(40, 10), (0, 0, 1)), 0)
    return g


# ---- Materials ---------------------------------------------------------------------------------------------------------------

DEEP, MAGENTA, HOT = (0.16, 0.002, 0.075), (1.0, 0.035, 0.42), (1.0, 0.62, 0.86)


def glass():
    """Black glass. Almost all of it is black: it mirrors only a thin, sharp streak of light where it turns to
    the side, and has a violet sheen beside that streak and on its edges."""
    n = sh.Nodes('glass')
    pos = n('NewGeometry')
    cloud = n('TexNoise', {'Vector': n('Mapping', {'Vector': pos, 'Scale': (1.0, 0.45, 1.0)}), 'Scale': 0.30, 'Detail': 3.0})
    bend_ = n('VectorMath', {0: n('NewGeometry', out=1), 1: n('Bevel', {'Radius': 0.35}, samples=12)}, operation='DOT_PRODUCT', out=1)
    edge = n.ramp(n.math('SUBTRACT', 1.0, bend_), 0.004, 0.07)
    above = n('SeparateXYZ', {0: n('NewGeometry', out=1)}, out=2)     # how far it looks up
    tone = n.math('ADD', above, n.math('MULTIPLY', n.math('SUBTRACT', cloud, 0.5), 0.55))
    around_ = lambda at, wide: n.math('MULTIPLY', n.ramp(tone, at - wide, at), n.ramp(tone, at + wide, at))
    c = n.mix(n.math('MULTIPLY', around_(0.55, 0.42), 0.9), (0.0030, 0.0020, 0.0050), (0.034, 0.010, 0.075))
    c = n.mix(n.math('MULTIPLY', around_(-0.25, 0.30), 0.55), c, (0.030, 0.006, 0.040))
    c = n.mix(n.math('MULTIPLY', edge, 0.9), c, (0.20, 0.06, 0.36))
    streak = n.math('ADD', around_(0.74, 0.085), n.math('MULTIPLY', around_(0.36, 0.05), 0.30))
    body = n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.16, 'Specular IOR Level': 0.16})
    shine = n('Emission', {'Color': (0.62, 0.50, 0.85, 1.0), 'Strength': 1.0})
    return n.done(n('MixShader', {0: n.math('MULTIPLY', streak, 0.62), 1: body, 2: shine}))


def flesh():
    """Wet dark skin: plum on its swellings with small sharp lights, black in its folds, with fine pores."""
    n = sh.Nodes('flesh')
    pos = n('NewGeometry')
    cloud = n('TexNoise', {'Vector': pos, 'Scale': 0.7, 'Detail': 4.0})
    pores = n.ramp(n('TexVoronoi', {'Vector': pos, 'Scale': 1.5}), 0.17, 0.08)
    fold = n.ramp(n('AmbientOcclusion', {'Distance': 1.5}, out=1, samples=16), 0.92, 0.40)
    above = n('SeparateXYZ', {0: n('NewGeometry', out=1)}, out=2)
    tone = n.math('ADD', above, n.math('MULTIPLY', n.math('SUBTRACT', cloud, 0.5), 0.28))
    c = n.mix(n.ramp(tone, -0.5, 0.95), (0.0045, 0.0020, 0.0065), (0.024, 0.009, 0.034))
    wet = n.math('MULTIPLY', n.ramp(tone, 0.68, 0.80), n.ramp(tone, 0.93, 0.81))
    c = n.mix(n.math('MULTIPLY', wet, 0.75), c, (0.200, 0.125, 0.290))
    c = n.mix(n.math('MULTIPLY', pores, 0.85), c, (0.001, 0.0005, 0.0015))
    c = n.mix(n.math('MULTIPLY', fold, 0.95), c, (0.001, 0.0005, 0.0015))
    dent = n('Bump', {'Height': n.math('SUBTRACT', 0.0, pores), 'Strength': 0.5, 'Distance': 0.12})
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.22, 'Specular IOR Level': 0.30, 'Normal': dent}))


def light(name, dark, colour, core, spread=1.0):
    """A light under a skin: `core` in its middle (what faces out), `dark` at its edge."""
    n = sh.Nodes(name)
    pos = n('NewGeometry')
    cloud = n('TexNoise', {'Vector': pos, 'Scale': 1.6, 'Detail': 4.0})
    open_ = n('AmbientOcclusion', {'Distance': 0.7 * spread}, out=1, samples=12)
    t = n.math('ADD', open_, n.math('MULTIPLY', n.math('SUBTRACT', cloud, 0.5), 0.5))
    c = n.mix(n.ramp(t, 0.45, 0.85), dark, colour)
    c = n.mix(n.ramp(t, 0.88, 1.15), c, core)
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def orb():
    """The orb: a dark skin with the light showing through between its veins."""
    n = sh.Nodes('orb')
    pos = n('NewGeometry')
    warp = n('TexNoise', {'Vector': pos, 'Scale': 0.5, 'Detail': 3.0}, out=1)
    at = n('VectorMath', {0: pos, 1: n('VectorMath', {0: warp, 'Scale': 1.6}, operation='SCALE')}, operation='ADD')
    veins = n.ramp(n('TexVoronoi', {'Vector': at, 'Scale': 0.42}, feature='DISTANCE_TO_EDGE'), 0.05, 0.24)
    c = n.mix(n.math('MULTIPLY', veins, 0.75), DEEP, MAGENTA)
    c = n.mix(n.ramp(veins, 0.85, 1.0), c, (1.0, 0.25, 0.62))
    above = n('SeparateXYZ', {0: n('NewGeometry', out=1)}, out=2)
    c = n.mix(n.ramp(above, 0.5, -1.0), c, DEEP)       # it is round: darker below
    glow, skin = n('Emission', {'Color': c, 'Strength': 0.9}), n('BsdfPrincipled', {'Base Color': (0.02, 0.004, 0.02, 1), 'Roughness': 0.2})
    return n.done(n('MixShader', {0: n.math('ADD', 0.25, n.math('MULTIPLY', veins, 0.7)), 1: skin, 2: glow}))


def materials():
    return {'glass': glass(), 'flesh': flesh(), 'orb': orb(), 'deep': sh.flat('deep', (0.004, 0.001, 0.004)), 'under': sh.flat('under', (0.030, 0.002, 0.016)), 'lid': sh.flat('lid', (0.006, 0.002, 0.007)),
            'groove': sh.flat('groove', (0.0015, 0.001, 0.002)), 'scroll': sh.flat('scroll', (0.050, 0.016, 0.090)),
            'rim': light('rim', DEEP, (0.55, 0.012, 0.23), MAGENTA), 'pore': light('pore', DEEP, (0.42, 0.010, 0.18), (0.75, 0.05, 0.36)), 'ember': light('ember', DEEP, (0.60, 0.015, 0.25), MAGENTA),
            'eye': light('eye', DEEP, MAGENTA, HOT), 'throat': light('throat', DEEP, MAGENTA, HOT, 2.0)}


gun.SHAPE_COLOURS.update({'glass': (0.10, 0.07, 0.15), 'flesh': (0.22, 0.15, 0.22), 'rim': (0.9, 0.05, 0.4), 'throat': (1, 0.3, 0.7), 'orb': (0.9, 0.05, 0.4)})
JOINTS = {'spare': 'g1_bone40'}
SHINE = {'shell': 12, 'heads': 10}
DETAIL = {'shell': 1.15, 'heads': 1.0, 'flesh': 0.95, 'mouth': 0.8, 'spare': 0.6}

if __name__ == '__main__':
    gun.make('hydra', build, materials, 'tex_0D94', JOINTS, SHINE, DETAIL, 0.0, 10.0, (89.0, -13.5, -23.0), 0.6, spare=('spare',), hidden=('spare',), fine=True, eye=(12, 20, -36, 60, 0))
