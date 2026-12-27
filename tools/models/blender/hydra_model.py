# The Hydra's model, made from scratch in Blender (headless). make_hydra.py runs this.
#
#   blender --background --factory-startup --python hydra_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a Maian gun that looks grown, not built: a coiled serpent with three heads. Dark plum flesh under a
# light carapace of overlapping plates, that runs from the necks over the back and winds up in a coil behind.
# Scrolls are cut into the plates. A band of magenta light shines from under each plate's edge. Three plates have
# a deep pit on the back, in the player's view: the game code lights one more with each step of the charge
# (src/main.cpp, "The Hydra"). In front, three necks bend round one mouth, where the shot comes out.
#
# How it is made: one path runs from the necks to the middle of the coil (PATH). The flesh is a tube along it; a
# plate is a skin at some height above it, and what is cut into a plate (the scrolls, its pit) is a change of that
# height. So the detailed version has real grooves, and the light that is painted on finds them by itself.
#
# The Callisto's skeleton animates it. In a reload its joints 35-39 make the shell and the belly squirm, so the gun
# hangs on them too (`joints`), and the orb that the hand presses into the belly on 40-42.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import gun_kit as gun
import numpy as np
import shredder_model as sh
from gemini_model import QUICK, join, modify, spline, to_blender
from gemini_model import loft
from mathutils import Vector
from shredder_model import Gun, make_object

def grown(name, points, rings_, sides, up=(0, 1, 0)):
    """gemini_model.py's tube along a curve, laid out flat on the texture as one strip."""
    obj = loft(name, points, rings_, sides, up)
    mesh = obj.data
    curve = [spline(points, i / 60) for i in range(61)]
    long = sum(math.dist(a[:3], b[:3]) for a, b in zip(curve, curve[1:]))
    round_ = math.pi * sum(p[3] + p[4] for p in curve) / len(curve)
    layer = mesh.uv_layers.new(name='UVMap').data
    tips = rings_ * sides
    for p in mesh.polygons:
        around_ = [mesh.loops[l].vertex_index % sides for l in p.loop_indices if mesh.loops[l].vertex_index < tips]
        wraps = max(around_) - min(around_) > sides // 2
        for l in p.loop_indices:
            v = mesh.loops[l].vertex_index
            if v < tips: r, s = v // sides, v % sides + (sides if wraps and v % sides < sides // 2 else 0)
            else: r, s = (v - tips) * (rings_ - 1), sum(a + (sides if wraps and a < sides // 2 else 0) for a in around_) / len(around_)
            layer[l].uv = (r / (rings_ - 1) * long * 0.01, s / sides * round_ * 0.01)
    mesh.attributes.new('mapped', 'BOOLEAN', 'FACE').data.foreach_set('value', [True] * len(mesh.polygons))
    return obj


# ---- The path ----------------------------------------------------------------------------------------------

COIL = (4.3, -13.6)       # the coil's middle: y, z


def path_points():
    """(y, z, half high, half wide) from the necks to the middle of the coil, which winds down and in."""
    out = [(4.5, 21.5, 2.9, 2.9), (4.9, 17.0, 3.8, 3.7), (5.3, 11.0, 4.4, 4.2), (5.9, 5.0, 4.4, 4.1), (6.7, -1.5, 3.8, 3.6), (7.4, -8.0, 3.2, 3.2)]
    for k in range(17):
        turn = math.radians(14 + 31 * k)
        t = k / 16
        r = 3.75 * (1 - t) ** 0.85 + 0.35
        out.append((COIL[0] + r * math.cos(turn), COIL[1] - r * math.sin(turn), 2.95 - 2.0 * t ** 0.8, 3.0 - 1.8 * t))
    return out


def sample():
    points = path_points()
    p = np.array([spline(points, i / 3000) for i in range(3001)])
    step = np.hypot(np.diff(p[:, 0]), np.diff(p[:, 1]))
    return np.concatenate([[0], np.cumsum(step)]), p


FAR, PATH = sample()                         # how far along the path, and the points there
WAY = np.gradient(PATH[:, :2], FAR, axis=0)  # which way it runs
WAY /= np.linalg.norm(WAY, axis=1)[:, None]


def far_at(z):
    """How far along the path its straight part passes z."""
    n = np.argmax(PATH[:, 1] < -9)
    return float(np.interp(-z, -PATH[:n, 1], FAR[:n]))


def skin(s, a, lift):
    """Points `lift` above the flesh, s along the path, at the angle a from the back (positive = left)."""
    y, z, high, wide = (np.interp(s, FAR, PATH[:, k]) for k in range(4))
    dy, dz = (np.interp(s, FAR, WAY[:, k]) for k in range(2))
    size = np.hypot(dy, dz)
    ny, nz = -dz / size, dy / size           # away from the coil's middle, up on the back
    c, w = np.cos(a) * (high + lift), np.sin(a) * (wide + lift)
    return np.stack([w, y + ny * c, z + nz * c], -1)


# ---- What is cut into the plates --------------------------------------------------------------------------------

def curl(z, v, size, start, turns, way=1, steps=44):
    """A scroll: from its outer end at angle `start` (degrees) round into its middle."""
    out = []
    for i in range(steps + 1):
        t = i / steps
        a, r = math.radians(start) + way * turns * 2 * math.pi * t, size * (1 - t) ** 0.8 + 0.10
        out.append((z + r * math.cos(a), v + r * math.sin(a)))
    return out


def bend(*points, steps=30):
    return [tuple(spline(points, i / steps)) for i in range(steps + 1)]


def carved(s, w, lines, wide):
    """How deep (0 to 1) the lines are cut at the points (s, w): round-bottomed grooves, thin at their ends."""
    deep = np.zeros(s.shape)
    for line in lines:
        p = np.array(line)
        n = len(p) - 1
        for i in range(n):
            t0 = (i + 0.5) / n
            r = wide * min(1.0, 0.35 + 3.0 * t0, 0.35 + 3.0 * (1 - t0))
            a, d = p[i], p[i + 1] - p[i]
            near = (np.abs(s - a[0]) < 1.5) & (np.abs(w - a[1]) < 1.5)
            if not near.any(): continue
            qs, qw = s[near] - a[0], w[near] - a[1]
            t = np.clip((qs * d[0] + qw * d[1]) / max(d @ d, 1e-9), 0, 1)
            away = np.hypot(qs - t * d[0], qw - t * d[1]) / r
            deep[near] = np.maximum(deep[near], np.clip(1 - away, 0, 1) ** 0.6 * (r / wide))
    return deep


# ---- The plates ------------------------------------------------------------------------------------------------------

class Plate:
    """From s0 to s1 along the path; `round_` = how far down its sides reach (degrees from the back); `flare` = how
    high its rear edge stands over the next one; pit = (where along it, how far down its
    side, how wide), one on each side, in the eye of a scroll."""
    def __init__(self, s0, s1, round_, flare, sweep, lines=(), pit=None, spots=0):
        self.s0, self.long, self.round, self.flare, self.sweep = s0, s1 - s0, math.radians(round_), flare, sweep
        self.lines, self.pit, self.spots = lines, pit, spots

    def place(self, t, u):
        """t from its front to its rear edge, u from its right to its left edge (-1 to 1) -> s and the angle."""
        side = np.abs(u)
        s = self.s0 + t * (self.long - self.sweep * side ** 2.4)
        return s, u * self.round * (1 - 0.10 * (1 - t) ** 2)

    def lift(self, t, u, cut=True):
        """The height over the flesh, and what the materials read: the groove's depth, the pit's, the lip's."""
        s, a = self.place(t, u)
        wide = np.interp(s, FAR, (PATH[:, 2] + PATH[:, 3]) / 2) + 0.6
        rear, low = (1 - t) * self.long, (1 - np.abs(u)) * self.round * wide
        edge = np.minimum(rear, low)
        high = 0.22 + self.flare * np.clip(t, 0, 1) ** 1.7 + 0.32 * np.abs(u) ** 5
        high = high - 0.22 * (1 - np.clip(edge / 0.45, 0, 1)) ** 2          # its edge is round
        groove, hole, berm = np.zeros(s.shape), np.zeros(s.shape), np.zeros(s.shape)
        if cut:
            along, across = s - self.s0 - self.long / 2, np.abs(a) * wide
            groove = carved(along, across, self.lines, 0.36)
            berm = np.clip(1.6 * carved(along, across, self.lines, 0.62), 0, 1) * (1 - np.clip(groove * 1.6, 0, 1))     # a raised lip along them
            groove = np.maximum(groove, 0.55 * np.clip(1 - np.abs(edge - 1.0) / 0.16, 0, 1) ** 0.6 * np.clip((t - 0.30) / 0.1, 0, 1))
        if self.pit:
            at, down, size = self.pit
            r = np.hypot(s - at, np.abs(a) * wide - down) / size
            groove, berm = (v * np.clip((r - 1.45) / 0.2, 0, 1) for v in (groove, berm))
            hole = np.clip(1 - r, 0, 1)
            hole = np.clip(hole / 0.62, 0, 1)
            hole = hole * hole * (3 - 2 * hole)
            high = high + 0.20 * np.exp(-((r - 1.12) / 0.20) ** 2) - PIT_DEEP * hole     # a swollen lip, then down
        return high - 0.34 * groove + 0.09 * berm, groove, hole, berm


PIT_DEEP = 1.45


def pit_point(plate, side, lift):
    """The middle of a pit (side 1 = left), `lift` above the flesh."""
    at, down, _ = plate.pit
    wide = np.interp(at, FAR, (PATH[:, 2] + PATH[:, 3]) / 2) + 0.6
    return Vector(skin(np.array(at), np.array(side * down / wide), lift).tolist())


def skin_object(points, faces, marks=None, flat=None):
    """An open skin of (n, 3) points in the gun's coordinates; `marks`: numbers for the materials, one a point;
    `flat`: where each point lies on the texture, in the gun's units (shredder_model.py unwrap keeps it)."""
    mesh = bpy.data.meshes.new('skin')
    p = points.reshape(-1, 3)
    mesh.from_pydata(np.stack([p[:, 0], -p[:, 2], p[:, 1]], -1).tolist(), [], faces.tolist())
    for name in ('groove', 'hole', 'berm', 'bright'):     # all of them on every skin: joined pieces keep only what the first one has
        values = (marks or {}).get(name, np.zeros(len(p)))
        mesh.attributes.new(name, 'FLOAT', 'POINT').data.foreach_set('value', np.asarray(values, np.float32).ravel())
    if flat is not None:
        corners = np.empty(len(mesh.loops), np.int32)
        mesh.loops.foreach_get('vertex_index', corners)
        mesh.uv_layers.new(name='UVMap').data.foreach_set('uv', (flat.reshape(-1, 2)[corners] * 0.01).astype(np.float32).ravel())
        mesh.attributes.new('mapped', 'BOOLEAN', 'FACE').data.foreach_set('value', [True] * len(mesh.polygons))
    mesh.polygons.foreach_set('use_smooth', [True] * len(mesh.polygons))
    obj = bpy.data.objects.new('skin', mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def grid_faces(n, m):
    """The quads of n rows of m points."""
    i, k = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing='ij')
    a = (i * m + k).ravel()
    return np.stack([a, a + 1, a + m + 1, a + m], -1)


def outward(obj, inside):
    """Turns the faces of an open skin away from the point inside(centre of a face)."""
    mesh = obj.data
    if sum((p.center - Vector(inside(p.center))).dot(p.normal) * p.area for p in mesh.polygons) < 0: mesh.flip_normals()
    return obj


def path_middle(c):
    """The nearest point of the path to a point in Blender's coordinates, in those too."""
    k = np.argmin((PATH[:, 0] - c.z) ** 2 + (PATH[:, 1] + c.y) ** 2)
    return (0.0, -PATH[k, 1], PATH[k, 0])


def plate_skin(plate, step, cut=True):
    n, m = max(4, int(plate.long / step)), max(6, int(2 * plate.round * 3.8 / step))
    t, u = np.meshgrid(np.linspace(0, 1, n), np.linspace(-1, 1, m), indexing='ij')
    high, groove, hole, berm = plate.lift(t, u, cut)
    s, a = plate.place(t, u)
    return outward(skin_object(skin(s, a, high), grid_faces(n, m), {'groove': groove, 'hole': hole, 'berm': berm},
                               np.stack([s, a * 4.4], -1)), path_middle)


def plate_edge(plate, count, rows):
    """Bands under the plate's edge, along its left side, round the rear and back on the right. rows = [(how far in,
    how far down, mark), ...]."""
    k = np.linspace(0, 1, count)
    bands = []
    for inside, down, _ in rows:
        dt, du = inside / plate.long, inside / (plate.round * 4.0)
        t = np.concatenate([k, np.ones(count), k[::-1]]) - dt * np.concatenate([np.zeros(count), np.ones(count), np.zeros(count)])
        u = np.concatenate([np.ones(count), 1 - 2 * k, -np.ones(count)]) * (1 - du)
        t = np.minimum(t, 1 - dt)
        edge_high = plate.lift(np.clip(t + dt, 0, 1), np.sign(u) * np.minimum(np.abs(u) + du, 1), False)[0]
        s, a = plate.place(t, u)
        bands.append(skin(s, a, np.maximum(edge_high - down, -0.25)))
    marks = {'bright': np.repeat([r[2] for r in rows], 3 * count)}
    p = np.stack(bands)
    along = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p[0], axis=0), axis=1))])
    flat = np.stack([np.broadcast_to(along, p.shape[:2]), np.broadcast_to(np.array([r[1] * 1.6 for r in rows])[:, None], p.shape[:2])], -1)
    obj = skin_object(p, grid_faces(len(rows), 3 * count), marks, flat)
    mesh, turn = obj.data, 0.0      # its outside: at the rear edge, the way the path runs (the game doesn't draw a back)
    for f in mesh.polygons:
        if count + 1 < f.vertices[0] % (3 * count) < 2 * count - 2:
            k_ = np.argmin((PATH[:, 0] - f.center.z) ** 2 + (PATH[:, 1] + f.center.y) ** 2)
            turn += f.normal.dot(Vector((0, -WAY[k_, 1], WAY[k_, 0]))) * f.area
    if turn < 0: mesh.flip_normals()
    return obj


def plates():
    """From the necks to the coil's middle. Each lies on the one behind it."""
    a, b, c = far_at(20.0), far_at(9.4), far_at(-1.0)
    end = FAR[-1]
    coil = far_at(-8.4)
    big = [curl(1.0, 4.5, 2.15, 200, 2.2), curl(-3.2, 3.9, 1.45, 30, 1.9, -1), curl(3.9, 5.9, 0.95, 160, 1.5, -1), curl(-2.4, 6.7, 0.85, 270, 1.4),
           bend((-1.75, 3.9), (-1.2, 2.3), (1.0, 1.9), (3.4, 2.5), (4.5, 3.6)), bend((-4.4, 5.4), (-3.4, 6.1), (-2.6, 5.9)), bend((0.2, 7.0), (2.0, 7.5), (3.6, 7.0)), bend((3.1, 4.2), (4.1, 4.1), (4.7, 4.7))]
    middle = [curl(-0.6, 4.4, 1.95, 20, 2.1, -1), curl(3.0, 4.0, 1.25, 180, 1.7), curl(-3.4, 5.9, 0.95, 300, 1.5), curl(1.9, 6.6, 0.8, 90, 1.3, -1),
              bend((1.3, 4.9), (0.9, 2.6), (-1.4, 2.0), (-3.4, 3.0), (-3.6, 4.8)), bend((-2.4, 6.9), (-0.4, 7.4), (1.2, 7.2)), bend((3.6, 5.4), (3.4, 6.4), (2.8, 7.0))]
    small = [curl(0.3, 3.7, 2.15, 200, 1.5), curl(-2.9, 4.9, 0.85, 30, 1.5, -1), bend((-3.0, 3.9), (-2.6, 2.4), (-1.7, 1.5)), bend((-1.7, 6.1), (0.2, 6.6), (2.0, 5.9))]
    out = [Plate(a, b + 1.4, 112, 0.70, 4.6, big), Plate(b, c + 1.3, 110, 0.70, 4.2, middle),
           Plate(c, coil + 1.1, 106, 0.62, 3.0, small, (c + (coil + 1.1 - c) / 2 + 0.3, 3.7, 0.95))]
    # The coil's: each shorter than the last.
    s, long, round_ = coil, 6.4, 104
    for k in range(6):
        e = min(s + long, end - 0.4)
        size = (1.95, 1.60)[k] if k < 2 else 0
        lines = [curl(-0.2, 3.5, size, 200, 1.4), bend((-1.4, 5.7), (0.2, 6.0), (1.4, 5.3))] if size else []
        if k == 0: lines.append(bend((-1.5, 1.6), (0.0, 0.75), (1.5, 1.0)))
        out.append(Plate(s, e, round_, 0.70 - 0.06 * k, 0.32 * long, lines, ((s + e) / 2 - 0.2, 3.5, size * 0.46) if size else None))
        s, long, round_ = e - 0.7, long * 0.74, round_ - 3
    return out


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


BELLY = [(0, 4.2, -5.0, 2.0, 2.0), (0, 1.2, 1.0, 2.9, 3.7), (0, -0.7, 9, 3.3, 4.6), (0, 0.1, 14.5, 3.0, 4.0), (0, 1.8, 20.0, 2.1, 2.6)]
GRIP = [(0, 3.0, 1.0, 1.7, 2.6), (0, -1.5, 0.0, 1.35, 2.3), (0, -5.0, -1.4, 1.2, 2.1), (0, -8.2, -3.2, 1.3, 2.2), (0, -10.2, -4.4, 1.1, 2.0), (0, -10.8, -4.8, 0.5, 1.0)]
POUCH = Vector((0.6, -4.6, 12.6))         # where the orb goes in, from below: a soft opening in the belly
POUCH_OUT = Vector((0.30, -1.0, 0.18)).normalized()


def trunk(step, sides):
    """The flesh along the path."""
    n = int(FAR[-1] / step)
    s, a = np.meshgrid(np.linspace(0, FAR[-1], n), np.linspace(0, 2 * np.pi, sides, endpoint=False), indexing='ij')
    p = skin(s, a, -0.02 - 0.12 * np.abs(np.sin(s * 1.6)))
    i, k = np.meshgrid(np.arange(n - 1), np.arange(sides), indexing='ij')
    i, k, k2 = i.ravel(), k.ravel(), (k.ravel() + 1) % sides
    faces = [tuple(f) for f in np.stack([i * sides + k, i * sides + k2, (i + 1) * sides + k2, (i + 1) * sides + k], -1).tolist()]
    faces += [tuple(range(sides)), tuple((n - 1) * sides + j for j in range(sides))]
    return make_object([tuple(v) for v in p.reshape(-1, 3).tolist()], faces)


def make_room(obj, all_plates):
    """Presses the flesh in under the pits."""
    for plate in all_plates:
        if not plate.pit: continue
        for side in (1, -1):
            top, below = (to_blender(pit_point(plate, side, h)) for h in (0.0, -1.0))
            inward = (below - top).normalized()
            for v in obj.data.vertices:
                d = v.co - top
                r = (d - inward * d.dot(inward)).length / (plate.pit[2] * 1.45)
                if r < 1 and abs(d.dot(inward)) < 2.0: v.co += inward * (2.1 * (1 - r * r))


# ---- The heads ------------------------------------------------------------------------------------------------------

AXIS_Y = 4.3                               # the mouth's height: the shot comes out here (part 50)
HEADS = ((0.0, 1.10), (108.0, 1.12), (-108.0, 1.12))    # where round the mouth (degrees from the top), and how far out


def around(angle, far):
    """(how far out, z, sideways) of a head -> the gun's coordinates."""
    a = math.radians(angle)
    out, across = Vector((math.sin(a), math.cos(a), 0)), Vector((math.cos(a), -math.sin(a), 0))
    return (lambda r, z, s=0.0: Vector((0, AXIS_Y, z)) + out * r * far + across * s), out, across


def head_curves(angle, far):
    at, out, _ = around(angle, far)
    curve = lambda pts: [(*at(r, z), a, b) for r, z, a, b in pts]
    return {'neck': curve([(1.6, 12.0, 2.3, 2.1), (3.9, 15.5, 2.3, 2.2), (6.0, 19.0, 2.1, 2.0), (6.9, 22.5, 1.85, 1.8), (6.5, 26.0, 1.7, 1.5), (5.6, 28.2, 1.3, 1.0)]),
            'head': curve([(6.6, 24.0, 1.1, 0.9), (6.5, 26.2, 1.95, 1.5), (5.9, 28.8, 1.85, 1.35), (5.1, 31.6, 1.25, 0.85), (4.4, 33.6, 0.35, 0.3)]),
            'jaw': curve([(5.5, 24.6, 1.3, 0.9), (4.3, 27.0, 1.8, 0.85), (2.9, 29.4, 1.35, 0.65), (2.1, 31.6, 0.6, 0.4), (1.9, 32.4, 0.1, 0.1)]),
            'hood': curve([(9.1, 20.8, 0.6, 0.25), (8.6, 22.4, 1.9, 0.85), (8.0, 24.8, 2.85, 1.45), (7.1, 27.6, 2.65, 1.65), (6.0, 30.8, 1.75, 1.3), (4.9, 33.6, 0.80, 0.75), (4.1, 35.2, 0.10, 0.12)]),
            'up': tuple(out)}


# ---- The gun -------------------------------------------------------------------------------------------------------------

def triangles_of(obj): return sum(len(p.vertices) - 2 for p in obj.data.polygons)


def thin_out(obj, triangles):
    """Fewer triangles, where the shape needs them least."""
    modify(obj, 'DECIMATE', ratio=min(1.0, triangles / max(1, triangles_of(obj))), use_symmetry=True, symmetry_axis='X')
    obj.data.polygons.foreach_set('use_smooth', [True] * len(obj.data.polygons))
    return obj


def fuse(pieces, name, voxel, smooth):
    obj = join(pieces, name)
    modify(obj, 'REMESH', mode='VOXEL', voxel_size=voxel)
    modify(obj, 'SMOOTH', factor=0.5, iterations=smooth)
    obj.data.polygons.foreach_set('use_smooth', [True] * len(obj.data.polygons))
    return obj


def bump(at, out, size, high=0.5, rings_=8, sides=20):
    """A round, low swelling on a surface: an eye."""
    out = Vector(out).normalized()
    a, b = Vector(at) - out * 0.25, Vector(at) + out * high
    pts = [(*(a + (b - a) * t), size * k, size * k) for t, k in ((0, 1.0), (0.45, 0.95), (0.75, 0.72), (0.93, 0.38), (1.0, 0.05))]
    up = (0, 1, 0) if abs(out.y) < 0.8 else (0, 0, 1)
    return grown('bump', pts, rings_, sides, up)


# How the edges of the plates are made: a round lip, then the light under it.
LIP = [(0.0, 0.0, 0.0), (0.01, 0.08, 0.0), (0.05, 0.16, 0.0), (0.12, 0.17, 0.0)]
GLOW = [(0.07, 0.15, 0.0), (0.07, 0.24, 0.8), (0.09, 0.38, 1.0), (0.12, 0.52, 0.7), (0.16, 0.66, 0.0)]
EDGE = [(0.0, 0.0, 0.0), (0.05, 0.16, 0.0), (0.14, 0.60, 0.0)]       # both, in the game's version
SKIN_TRIANGLES = (780, 760, 720, 560, 480, 240, 130, 80, 60)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    all_plates = plates()

    # The body: the trunk along the path, the ribbed belly and the grip in one skin.
    pieces = [trunk(0.25, 40), grown('p', ringed(BELLY, 7, 0.15, 1.0), 200, 40), grown('p', GRIP, 40, 24)]
    pieces.append(grown('p', [(-1.9, COIL[0], COIL[1], 0.6, 0.6), (-1.5, COIL[0], COIL[1], 2.6, 2.6), (1.5, COIL[0], COIL[1], 2.6, 2.6), (1.9, COIL[0], COIL[1], 0.6, 0.6)], 14, 28))    # the coil's middle
    a, b = POUCH - POUCH_OUT * 1.0, POUCH + POUCH_OUT * 1.0
    pieces.append(grown('p', [(*a, 2.0, 2.0), (*(POUCH + POUCH_OUT * 0.6), 2.3, 2.3), (*b, 1.7, 1.7), (*(b + POUCH_OUT * 0.05), 1.2, 1.2)], 16, 28))
    body = fuse(pieces, 'flesh', (0.22 if QUICK else 0.16) if high else 0.25, 4)
    make_room(body, all_plates)
    if not high: thin_out(body, 1150)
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

    # The plates.
    for k, plate in enumerate(all_plates):
        obj = plate_skin(plate, (0.10 if QUICK else 0.065) if high else 0.16, high or k < 3)     # (small plates: grooves on the texture only)
        g.add('shell', 'shell', obj if high else thin_out(obj, SKIN_TRIANGLES[k]), 0)
        if high:
            g.add('shell', 'shell', plate_edge(plate, 60, LIP), 0)
            g.add('shell', 'rim', plate_edge(plate, 60, GLOW), 0)
            for i in range(0, 180, 9):  # lamps, so that the light falls on what is beside it
                p = plate_edge_point(plate, i / 179)
                gun.light_at(g, p, 0.5 if k > 3 else 1.0)
        else:
            g.add('shell', 'rim', plate_edge(plate, (9, 9, 9, 9, 9, 7, 5, 4, 3)[k], EDGE), 0)
        if high and plate.pit:
            high_ = 0.22 + plate.flare * ((plate.pit[0] - plate.s0) / plate.long) ** 1.7
            top, floor = (pit_point(plate, 1, h) for h in (high_ + 0.15, high_ - PIT_DEEP))
            print(f'[hydra] a pit at {np.round(top, 2).tolist()}, its floor at {np.round(floor, 2).tolist()}, {plate.pit[2]:.2f} wide')    # src/pd_hydra.h kPits

    # The mouth: a throat of flesh with the light deep inside.
    throat = [(18.5, 2.6), (22.5, 2.7), (24.4, 2.4), (25.0, 1.9), (24.6, 1.5), (22.8, 1.2), (20.5, 1.0)]
    g.add('mouth', 'flesh', sh.tube(throat, r(48, 12), y=AXIS_Y, closed=False), 0)
    g.add('mouth', 'throat', sh.tube([(22.9, 1.35), (22.91, 0.02)], r(48, 12), y=AXIS_Y, closed=False), 0)

    # The heads: jaws open, a light carapace over each, that ends in two horns.
    for i, (angle, far) in enumerate(HEADS):
        c = head_curves(angle, far)
        at, out, across = around(angle, far)
        up = c['up']
        g.add('heads', 'flesh', grown('n', ringed(c['neck'], 7, 0.15, 1.0) if high else c['neck'], r(140, 7), r(32, 8), up), 0)
        g.add('heads', 'flesh', grown('h', c['head'], r(48, 6), r(32, 8), up), 0)
        g.add('heads', 'flesh', grown('j', c['jaw'], r(32, 5), r(24, 6), up), 0)
        g.add('heads', 'shell', grown('hood', c['hood'], r(70, 9), r(40, 9), up), 0)
        lit = grown('line', [(*(Vector(p[:3]) - out * 0.26), p[3] * 0.985, p[4] * 0.97) for p in c['hood']], r(70, 9), r(40, 9), up)   # the light under its edge, dark in the mouth
        sides = r(40, 9)
        lit.data.attributes.new('bright', 'FLOAT', 'POINT').data.foreach_set('value', [abs(math.cos(2 * math.pi * (v % sides) / sides)) ** 5 for v in range(len(lit.data.vertices))])
        g.add('lights', 'line', lit, 0)
        g.detail('heads', 'ember', bump, at(4.9, 27.6), tuple(Vector((0, 0, 1)) - out * 0.2), 0.75, 0.5)      # the light in its throat
        for s in (1, -1):
            horn = [(*at(7.7, 25.6, s * 1.7), 0.85, 0.7), (*at(8.6, 23.4, s * 2.5), 0.72, 0.58), (*at(9.2, 21.0, s * 2.9), 0.45, 0.38), (*at(9.3, 18.6, s * 2.7), 0.06, 0.06)]
            g.add('heads', 'shell', grown('horn', horn, r(40, 5), r(20, 5), up), 0)
            eye, look = at(5.9, 28.6, s * 2.2), across * s + out * 0.25 + Vector((0, 0, 0.5))
            g.detail('heads', 'lid', bump, eye - look.normalized() * 0.1, look, 0.80, 0.30, 8, 32)
            g.detail('heads', 'eye', bump, eye, look, 0.56, 0.32, 8, 32)
            if not high: g.add('heads', 'eye', bump(eye, look, 0.75, 0.25, 3, 6), 0)

    # The orb of a reload (joints 40-42), where the Callisto's is.
    g.add('spare', 'orb', grown('orb', [(0, -8.6, 16.6, 0.3, 0.3), (0, -10.4, 16.6, 1.25, 2.9), (0, -14.4, 16.6, 1.65, 4.6), (0, -19.0, 16.6, 1.5, 4.0), (0, -22.4, 16.6, 0.3, 0.6)], r(64, 10), r(48, 10), (0, 0, 1)), 0)
    if high:
        for k in range(46):     # blisters with the light in them
            v, turn = -9.6 - 11.8 * (k + 0.5) / 46, 2.399963 * k
            t = (v + 8.6) / -13.8
            p = spline([(0.3, 0.3), (1.25, 2.9), (1.65, 4.6), (1.5, 4.0), (0.3, 0.6)], t)
            out = Vector((math.cos(turn) / p[0], 0, math.sin(turn) / p[1])).normalized()
            at_ = Vector((math.cos(turn) * p[0], v, 16.6 + math.sin(turn) * p[1]))
            size = 0.30 + 0.26 * ((k * 0.37) % 1)
            g.detail('spare', 'lid', bump, at_ - out * 0.15, out, size * 1.45, 0.16)
            g.detail('spare', 'eye', bump, at_ - out * 0.08, out, size, 0.22)
    return g


def plate_edge_point(plate, k):
    """A point just outside the plate's edge, k from its front left corner round to the right one."""
    side = min(int(k * 3), 2)
    f = k * 3 - side
    t, u = ((f, 1.0), (1.0, 1 - 2 * f), (1 - f, -1.0))[side]
    s, a = plate.place(np.array(t), np.array(u))
    return tuple(skin(s + (0.35 if side == 1 else 0), a * (1 if side == 1 else 1.06), 0.55).tolist())


# ---- What moves with which joint ------------------------------------------------------------------------------------------

def joints(p):
    """How much of a point of the gun moves with which of the Callisto's joints: 35 and 36, the shell's sides (left,
    right); 37 and 38, the belly's; 39, the back; the rest with the gun itself (33). More than in the Callisto's own mesh, where they
    move only a part of the shell."""
    x, y, z = p
    step = lambda v, lo, hi: (lambda t: t * t * (3 - 2 * t))(min(max((v - lo) / (hi - lo), 0.0), 1.0))
    hump = lambda v, middle, wide: math.exp(-((v - middle) / wide) ** 2)
    left = step(x, -1.2, 1.2)
    # The heads writhe: the lower two with the belly, the upper one with the shell.
    head = step(z, 14.0, 24.0) * step(math.hypot(x, y - AXIS_Y), 2.6, 4.2)
    if head > 0.01:
        return {35: 0.40 * head, 36: 0.10 * head} if y > 6.5 else {37 if x > 0 else 38: 0.42 * head}
    belly = 0.90 * step(y, 3.0, -1.5) * step(z, 2.5, 7.0) * step(z, 24.0, 18.0)
    side = 0.70 * hump(z, 10.0, 7.5) * step(y, 1.0, 6.0) * (1 - belly)
    back = 0.90 * step(z, 5.0, -2.0) * step(y, 2.0, 4.5) if z > -7.5 else 0.90      # the coil too: only the gulp moves it (src/main.cpp HydraNoteGun)
    return {35: side * left, 36: side * (1 - left), 37: belly * left, 38: belly * (1 - left), 39: back * (1 - side)}


def orb_joints(p):
    y = p[1]
    if y > -15.4: return {41: min(1.0, (y + 15.4) / 4.2)}
    return {42: min(1.0, (-15.4 - y) / 4.2)}


# ---- Materials ---------------------------------------------------------------------------------------------------------------

DEEP, MAGENTA, HOT = (0.16, 0.002, 0.075), (1.0, 0.035, 0.42), (1.0, 0.62, 0.86)


def shell():
    """The carapace: lavender with soft, wide lights as if airbrushed, deeper in colour towards its lower edge and
    in the scrolls; the pits run down into dark flesh with an ember on the floor."""
    n = sh.Nodes('shell')
    pos = n('NewGeometry')
    mark = lambda name: n('Attribute', attribute_name=name, out=2)
    cloud = n('TexNoise', {'Vector': pos, 'Scale': 0.22, 'Detail': 2.0})
    grain = n('TexNoise', {'Vector': pos, 'Scale': 2.2, 'Detail': 4.0})
    groove, hole = mark('groove'), mark('hole')
    above = n('SeparateXYZ', {0: n('NewGeometry', out=1)}, out=2)
    tone = n.math('ADD', above, n.math('MULTIPLY', n.math('SUBTRACT', cloud, 0.5), 0.5))
    c = n.mix(n.ramp(tone, -0.70, 0.55), (0.022, 0.008, 0.100), (0.115, 0.070, 0.330))
    c = n.mix(n.math('MULTIPLY', n.ramp(tone, 0.40, 1.00), 0.92), c, (0.520, 0.450, 0.800))
    c = n.mix(n.math('MULTIPLY', n.ramp(grain, 0.45, 0.75), 0.20), c, (0.080, 0.045, 0.240))
    c = n.mix(n.math('MULTIPLY', mark('berm'), 0.45), c, (0.420, 0.350, 0.720))
    c = n.mix(n.math('MULTIPLY', groove, 0.72), c, (0.030, 0.010, 0.125))
    c = n.mix(n.ramp(hole, 0.04, 0.40), c, (0.012, 0.004, 0.018))
    body = n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.42, 'Specular IOR Level': 0.42})
    ember = n('Emission', {'Color': n.mix(n.ramp(hole, 0.90, 1.0), DEEP, (0.42, 0.010, 0.18)), 'Strength': 1.0})
    return n.done(n('MixShader', {0: n.ramp(hole, 0.78, 0.97), 1: body, 2: ember}))


def flesh():
    """Wet dark skin: plum on its swellings with a soft sheen, black in its folds, with fine pores."""
    n = sh.Nodes('flesh')
    pos = n('NewGeometry')
    cloud = n('TexNoise', {'Vector': pos, 'Scale': 0.7, 'Detail': 4.0})
    pores = n.ramp(n('TexVoronoi', {'Vector': pos, 'Scale': 1.5}), 0.17, 0.08)
    fold = n.ramp(n('AmbientOcclusion', {'Distance': 1.5}, out=1, samples=16), 0.92, 0.40)
    above = n('SeparateXYZ', {0: n('NewGeometry', out=1)}, out=2)
    tone = n.math('ADD', above, n.math('MULTIPLY', n.math('SUBTRACT', cloud, 0.5), 0.40))
    c = n.mix(n.ramp(tone, -0.6, 1.0), (0.0045, 0.0014, 0.0085), (0.036, 0.010, 0.056))
    c = n.mix(n.math('MULTIPLY', pores, 0.75), c, (0.002, 0.0008, 0.003))
    c = n.mix(n.math('MULTIPLY', fold, 0.95), c, (0.001, 0.0005, 0.0015))
    dent = n('Bump', {'Height': n.math('SUBTRACT', 0.0, pores), 'Strength': 0.5, 'Distance': 0.12})
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.36, 'Specular IOR Level': 0.45, 'Normal': dent}))


def rim():
    """The light under the plates' edges: almost white in the middle of the band."""
    n = sh.Nodes('rim')
    bright = n('Attribute', attribute_name='bright', out=2)
    c = n.mix(n.ramp(bright, 0.0, 0.55), (0.50, 0.010, 0.20), MAGENTA)
    c = n.mix(n.ramp(bright, 0.55, 1.0), c, (1.0, 0.55, 0.82))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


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


def line():
    n = sh.Nodes('line')
    bright = n('Attribute', attribute_name='bright', out=2)
    c = n.mix(n.ramp(bright, 0.05, 0.45), (0.030, 0.002, 0.020), MAGENTA)
    return n.done(n('Emission', {'Color': n.mix(n.ramp(bright, 0.55, 1.0), c, (1.0, 0.45, 0.76)), 'Strength': 1.0}))


def materials():
    skin_ = shell()
    return {'shell': skin_, 'flesh': flesh(), 'orb': skin_, 'deep': sh.flat('deep', (0.004, 0.001, 0.004)), 'lid': sh.flat('lid', (0.010, 0.003, 0.014)),
            'rim': rim(), 'line': line(), 'ember': light('ember', DEEP, (0.60, 0.015, 0.25), MAGENTA), 'eye': light('eye', DEEP, MAGENTA, HOT), 'throat': light('throat', DEEP, MAGENTA, HOT, 2.0)}


gun.SHAPE_COLOURS.update({'shell': (0.42, 0.34, 0.72), 'flesh': (0.05, 0.025, 0.06), 'rim': (0.95, 0.05, 0.45), 'line': (0.95, 0.05, 0.45), 'throat': (1, 0.3, 0.7), 'eye': (1, 0.3, 0.7), 'orb': (0.42, 0.34, 0.72)})
JOINTS = {'spare': 'g1_bone40'}
SHINE = {'shell': 8, 'heads': 8}
DETAIL = {'shell': 1.25, 'heads': 0.9, 'lights': 0.3, 'flesh': 0.7, 'mouth': 0.6, 'spare': 0.6}

if __name__ == '__main__':
    gun.make('hydra', build, materials, 'tex_0D94', JOINTS, SHINE, DETAIL, 0.0, 10.0, (89.0, -13.5, -23.0), 0.6, spare=('spare',), hidden=('spare',), fine=True, eye=(12, 20, -36, 60, 0),
             lamps=((1.0, 0.06, 0.45), 9.0), weights={'g0_bone33': (33, joints), 'g1_bone40': (40, orb_joints)})
