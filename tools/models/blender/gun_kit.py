# Shared tools for guns made from scratch in Blender: more shapes, and the steps every gun goes
# through. The Phantom's, Chronos's and the Chameleon's models use it. The basics (pieces, painted
# details, materials, the bake) are the Shredder's: shredder_model.py explains them.
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gemini_model as kit
import shredder_model as sh
from gemini_model import ARGS, OUT, fix_normals, join, modify, to_blender, triangles
from shredder_model import rings


# ---- Shapes. A gun is made about x = 0 in the game's gun coordinates: x = left, y = up, z = forward -----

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
            a, b = tuple(a) + (0.0,) * (6 - len(a)), tuple(b) + (0.0,) * (6 - len(b))
            w, low, high, cut, lean = (a[k] + (b[k] - a[k]) * t for k in range(1, 6))
            return loft(*[(z + e * wide / 2, w + 0.025, low - 0.025, high + 0.025, cut, lean) for e in (-1, 1)], closed=False)


def plate(a0, a1, steps, sides, centre):
    """A piece of a ring round an axis along the gun, from angle a0 to a1 (degrees, 0 = up,
    90 = left): steps = its outline [(z, radius), ...]."""
    out = []
    for i in range(sides + 1):
        a = math.radians(a0 + (a1 - a0) * i / sides)
        out.append([(centre[0] + r * math.sin(a), centre[1] + r * math.cos(a), z) for z, r in steps])
    return rings(out)


def rib(path, angle, centre, steps, twist=0.0):
    """A curved bone round an axis along the gun: path = [(z, radius, half width, half thickness), ...]
    at `angle` (as plate), turned `twist` degrees further by its front end."""
    out = []
    for i in range(steps + 1):
        t = i / steps
        k = min(int(t * (len(path) - 1)), len(path) - 2)
        f = t * (len(path) - 1) - k
        p = [path[max(k - 1, 0)], path[k], path[k + 1], path[min(k + 2, len(path) - 1)]]
        # A smooth curve through the points (Catmull-Rom).
        z, r, w, h = (0.5 * (2 * p[1][n] + (p[2][n] - p[0][n]) * f + (2 * p[0][n] - 5 * p[1][n] + 4 * p[2][n] - p[3][n]) * f * f +
                             (3 * p[1][n] - p[0][n] - 3 * p[2][n] + p[3][n]) * f ** 3) for n in range(4))
        a = math.radians(angle + twist * t)
        s, c = math.sin(a), math.cos(a)
        out.append([(centre[0] + (r + dr * h) * s + dw * w * c, centre[1] + (r + dr * h) * c - dw * w * s, z)
                    for dw, dr in ((-0.55, 1), (0.55, 1), (1, 0), (0.55, -1), (-0.55, -1), (-1, 0))])
    return rings(out)


def bar(points, half_wide, thick, x=0.0):
    """A flat strap along a side view: points = [(z, y, dz, dy), ...], (dz, dy) across it."""
    w, t = half_wide, thick
    return rings([[(x + w, y + dy * t, z + dz * t), (x - w, y + dy * t, z + dz * t), (x - w, y - dy * t, z - dz * t), (x + w, y - dy * t, z - dz * t)]
                  for z, y, dz, dy in points])


def grip_ring(z, y, deep, wide, tilt):
    """A level cut through a grip: rounded in front and behind."""
    return [(sx * wide * a, y + deep * b * tilt, z + deep * b)
            for sx, a, b in ((1, 0.55, 1), (1, 1, 0.5), (1, 1, -0.5), (1, 0.55, -1), (-1, 0.55, -1), (-1, 1, -0.5), (-1, 1, 0.5), (-1, 0.55, 1))]


def tilt(obj, about, turns, move=(0.0, 0.0, 0.0)):
    """Turns a piece about its point `about` by `turns` (degrees about x, y, z), then moves it."""
    from mathutils import Euler
    m = Euler([math.radians(a) for a in turns]).to_matrix()
    about, move = Vector(about), Vector(move)
    for v in obj.data.vertices:
        v.co = to_blender(m @ (Vector((v.co.x, v.co.z, -v.co.y)) - about) + about + move)
    return obj


def place(obj, matrix, gun_x=0.0):
    """Moves a piece as `matrix` moves the game gun's own part (`gun_x`: where the game gun's middle is)."""
    for v in obj.data.vertices:
        p = matrix @ Vector((v.co.x + gun_x, v.co.z, -v.co.y))
        v.co = to_blender((p.x - gun_x, p.y, p.z))
    return obj


# ---- The Skedar style (the Mauler, the Slayer, the Reaper): plates of dark slate with flat facets, few
# and long, that end in points; green panels let into them -------------------------------------------

def hard(obj, angle=16):
    """Flat facets: every edge sharper than `angle` shows (the other shapes' limit is 40)."""
    obj.data.set_sharp_from_angle(angle=math.radians(angle))
    return obj


def facet(side, outline, x0, x1, shrink=0.7, slide=(0.0, 0.0)):
    """An armour plate on the gun's side (1 = left, -1 = right): the outline [(z, y), ...] at x0, and
    smaller (`shrink`) and moved by `slide` at x1, its outer face."""
    return hard(rings([[(side * x, y, z) for z, y in o] for x, o in ((x0, outline), (x1, facet_face(outline, shrink, slide)))]))


def facet_face(outline, shrink=0.7, slide=(0.0, 0.0)):
    n = len(outline)
    cz, cy = sum(p[0] for p in outline) / n, sum(p[1] for p in outline) / n
    return [(cz + (z - cz) * shrink + slide[0], cy + (y - cy) * shrink + slide[1]) for z, y in outline]


def on_side(side, x):
    """The face at x on a side, to draw on with the gun's own (z, y)."""
    return drawing((side * x, 0, 0), (0, 0, 1), (0, 1, 0), (side, 0, 0))


def on_top(y):
    """The level face at y, to draw on with the gun's own (z, x)."""
    return drawing((0, y, 0), (0, 0, 1), (1, 0, 0), (0, 1, 0))


def drawing(at, u, v, out):
    """A Face whose outside is towards `out`."""
    f = sh.Face(at, u, v)
    if f.n.dot(Vector(out)) < 0: f.n = -f.n
    return f


def between(a, b, v, out):
    """The face from point a to point b (both on its lower edge), to draw on with (z, up along v)."""
    a, b = Vector(a), Vector(b)
    along = (b - a) / (b.z - a.z)
    return drawing(a - along * a.z, along, v, out)


# Faces of a loft between two of its sections (as `section` takes them): its side, the cut corner
# above that, its top. On the side the second coordinate is y, on the corner it starts at its lower
# edge, on the top it is x.
def flank(side, a, b): return between((side * a[1], 0, a[0]), (side * b[1], 0, b[0]), (0, 1, 0), (side, 0, 0))
def corner(side, a, b): return between((side * a[1], a[3] - a[4], a[0]), (side * b[1], b[3] - b[4], b[0]), (-side, 1, 0), (side, 1, 0))
def crown(a, b): return between((0, a[3], a[0]), (0, b[3], b[0]), (1, 0, 0), (0, 1, 0))


def grow(outline, by):
    """A convex outline with every edge moved out by `by` (in, if negative)."""
    n = len(outline)
    turn = 1 if sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(outline, outline[1:] + outline[:1])) > 0 else -1
    lines = []
    for a, b in zip(outline, outline[1:] + outline[:1]):
        du, dv = b[0] - a[0], b[1] - a[1]
        size = math.hypot(du, dv)
        lines.append((a[0] + turn * dv / size * by, a[1] - turn * du / size * by, du / size, dv / size))
    out = []
    for i in range(n):      # where each moved edge meets the one before it
        (x0, y0, a0, b0), (x1, y1, a1, b1) = lines[i - 1], lines[i]
        t = ((x1 - x0) * b1 - (y1 - y0) * a1) / (a0 * b1 - b0 * a1)
        out.append((x0 + a0 * t, y0 + b0 * t))
    return out


def glass(face, cells, lift):
    """The panes of a green panel: each is dark at its edge, and all together brighter to one end.
    The material reads both from the vertex colour `glass`."""
    lo, hi = min(p[0] for c in cells for p in c), max(p[0] for c in cells for p in c)
    verts, faces, shade = [], [], []
    for cell in cells:
        n, k = len(cell), len(verts)
        area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(cell, cell[1:] + cell[:1]))
        if (area > 0) != (face.u.cross(face.v).dot(face.n) > 0): cell = cell[::-1]
        cu, cv = sum(p[0] for p in cell) / n, sum(p[1] for p in cell) / n
        for size, depth in ((1.0, 0.0), (0.72, 0.6), (0.38, 0.95)):
            for u, v in cell:
                u, v = cu + (u - cu) * size, cv + (v - cv) * size
                verts.append(face.point(u, v, lift))
                shade.append((depth, (u - lo) / max(hi - lo, 1e-6), 0.0, 1.0))
        for r in range(2):
            faces += [(k + r * n + i, k + r * n + (i + 1) % n, k + (r + 1) * n + (i + 1) % n, k + (r + 1) * n + i) for i in range(n)]
        faces.append(tuple(k + 2 * n + i for i in range(n)))
    mesh = bpy.data.meshes.new('glass')
    mesh.from_pydata([to_blender(p) for p in verts], [], faces)
    colours = mesh.color_attributes.new('glass', 'FLOAT_COLOR', 'POINT')
    for i, c in enumerate(shade): colours.data[i].color = c
    obj = bpy.data.objects.new('glass', mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def inlay(g, part, face, outline, cells=1, rim=0.14, bar=0.26, high=0.10):
    """A green panel: glass let into the metal behind a raised rim. An outline of four points can be
    cut into `cells` panes along its length, with bars of metal between them."""
    panes = [outline]
    if len(outline) == 4 and cells > 1:
        a, b, c, d = outline
        if math.dist(a, b) < math.dist(b, c): a, b, c, d = b, c, d, a   # a-b and d-c: its long edges
        at = lambda p, q, t: (p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t)
        half = bar / 2 / math.dist(a, b)
        panes = []
        for k in range(cells):
            t0, t1 = k / cells + (half if k else 0), (k + 1) / cells - (half if k < cells - 1 else 0)
            panes.append([at(a, b, t0), at(a, b, t1), at(d, c, t1), at(d, c, t0)])
    g.detail(part, 'gap', face.shapes, [grow(outline, rim * 1.7)], 0.015)
    g.detail(part, 'green', glass, face, panes, 0.03)
    strips = []
    for pane in panes:
        out = grow(pane, rim if len(panes) == 1 else min(rim, bar / 2))
        strips += [[out[i], out[(i + 1) % len(out)], pane[(i + 1) % len(out)], pane[i]] for i in range(len(out))]
    g.detail(part, 'slate', face.raised, strips, high)


def lines(g, part, face, paths, wide=0.22):
    """Engraved lines along paths of points: a dark groove with a lit lip on its upper side."""
    dark, lit = [], []
    for path in paths:
        for a, b in zip(path, path[1:]):
            size = math.dist(a, b)
            du, dv = (b[0] - a[0]) / size, (b[1] - a[1]) / size
            nu, nv = (-dv, du) if du > 0 or (du == 0 and dv < 0) else (dv, -du)
            strip = lambda e0, e1: [(p[0] + du * t + nu * e, p[1] + dv * t + nv * e) for p, t, e in ((a, -wide * 0.4, e0), (b, wide * 0.4, e0), (b, wide * 0.4, e1), (a, -wide * 0.4, e1))]
            dark.append(strip(-wide / 2, wide / 2))
            lit.append(strip(wide / 2, wide * 1.0))
    g.detail(part, 'lip', face.shapes, lit, 0.018)
    g.detail(part, 'gap', face.shapes, dark, 0.024)


def border(g, part, face, outline, inside, wide=0.22):
    """A line that follows an outline, `inside` it."""
    path = grow(outline, -inside)
    lines(g, part, face, [path + path[:1]], wide)


def circuit(g, part, face, u0, u1, v0, step, rows, jog=1, wide=0.22, dots=0.3):
    """Traces side by side, `step` apart, which all bend up (jog 1) or down (-1) by one step and end
    in small round lights."""
    paths, ends = [], []
    for k in range(rows):
        v = v0 + k * step
        start, turn = u0 + (0.5 * step if k % 2 else 0), u0 + (u1 - u0) * 0.42 - jog * k * step * 0.42
        end = u1 - (k * 1.7 % rows) / rows * (u1 - u0) * 0.30
        paths.append([(start, v), (turn, v), (turn + step, v + jog * step), (end, v + jog * step)])
        ends.append((end + dots * 0.8, v + jog * step))
    lines(g, part, face, paths, wide)
    if dots:
        for ring, material, lift in ((1.45, 'lip', 0.026), (1.2, 'gap', 0.030)): g.detail(part, material, face.shapes, [sh.circle(u, v, dots * ring, 10) for u, v in ends], lift)
        g.detail(part, 'green', glass, face, [sh.circle(u, v, dots, 10) for u, v in ends], 0.036)


def skedar_metal(name, colour, light, edges):
    """Dark blue-grey metal: brushed, cloudy, scratched in two directions, bright on its edges."""
    n = sh.Nodes(name)
    soft = n('Bevel', {'Radius': 0.45}, samples=8)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.20)
    c = n.mix(n.ramp(streaks, 0.30, 0.70), colour, light)
    c = n.mix(n.math('MULTIPLY', n.ramp(broad, 0.42, 0.66), 0.55), c, tuple(v * 0.45 for v in colour))
    for turn, seed in (((0.25, 0.0, 0.5), 1.0), ((-0.5, 0.3, -0.9), 7.0)):
        thin = n('TexNoise', {'Vector': n('Mapping', {'Vector': pos, 'Rotation': turn, 'Location': (seed, seed, seed), 'Scale': (7.0, 0.30, 7.0)}), 'Scale': 1.3, 'Detail': 3.0})
        c = n.mix(n.math('MULTIPLY', n.ramp(thin, 0.665, 0.69), 0.45), c, edges)
    c = n.mix(n.math('MULTIPLY', edge, 0.85), c, edges)
    c = n.mix(n.math('MULTIPLY', dirt, 0.85), c, tuple(v * 0.10 for v in colour))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.24, 'Metallic': 1.0, 'Normal': soft}))


def skedar_green():
    """The panes: deep green at the rim, lime where the light gathers, clouded and scratched."""
    n = sh.Nodes('green')
    parts = n.tree.nodes.new('ShaderNodeSeparateColor')
    n.tree.links.new(n('Attribute', attribute_name='glass'), parts.inputs[0])
    depth, along = parts.outputs[0], parts.outputs[1]
    pos = n('NewGeometry')
    cloud = n('TexNoise', {'Vector': pos, 'Scale': 0.9, 'Detail': 5.0, 'Roughness': 0.65})
    thin = n('TexNoise', {'Vector': n('Mapping', {'Vector': pos, 'Rotation': (0.4, 0.0, 0.6), 'Scale': (6.0, 0.4, 6.0)}), 'Scale': 1.5, 'Detail': 3.0})
    gather = n.math('ADD', n.math('MULTIPLY', along, 0.75), n.math('MULTIPLY', n.math('SUBTRACT', cloud, 0.5), 0.9))
    t = n.math('MULTIPLY', depth, n.math('ADD', gather, 0.30), clamp=True)
    c = n.mix(n.ramp(t, 0.0, 0.45), (0.003, 0.010, 0.001), (0.040, 0.105, 0.004))
    c = n.mix(n.ramp(t, 0.40, 1.0), c, (0.200, 0.400, 0.014))
    c = n.mix(n.math('MULTIPLY', n.ramp(thin, 0.66, 0.70), 0.35), c, (0.30, 0.48, 0.08))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def skedar_materials():
    from dart_model import clean_metal, light
    return {'gap': sh.flat('gap', (0.004, 0.006, 0.007)), 'lip': sh.flat('lip', (0.075, 0.105, 0.118)), 'rubber': sh.rubber(),
            'metal': skedar_metal('metal', (0.0060, 0.0100, 0.0125), (0.017, 0.026, 0.031), (0.12, 0.16, 0.18)),
            'slate': skedar_metal('slate', (0.0082, 0.0140, 0.0172), (0.024, 0.037, 0.045), (0.17, 0.225, 0.25)),
            'steel': clean_metal('steel', (0.075, 0.09, 0.10), (0.15, 0.175, 0.19), 0.22, (0.62, 0.70, 0.74)),
            'green': skedar_green(), 'lamp': light('lamp', (0.34, 0.85, 0.04), 0.4)}


# ---- Polished metal and lights that glow ---------------------------------------------------------------

def polished(name, dark, colour, bright, edges, glare=0.75, rough=0.20, slope=None, soft=0.7):
    """Polished metal as the game's own guns have it: brushed along the gun, with bands of light that
    slant over even its flat faces (a flat face mirrors one spot only, and would bake as one tone).
    `slope`: how the bands lie (across, along, up), the same on both sides, for a gun that is held in the middle."""
    n = sh.Nodes(name)
    soft = n('Bevel', {'Radius': soft}, samples=8)     # how round its edges look
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.20)
    place = n('VectorMath', {0: pos}, operation='ABSOLUTE') if slope else pos
    if slope:     # only across: along and up as they are
        place = n('CombineXYZ', {'X': n('SeparateXYZ', {'Vector': place}), 'Y': n('SeparateXYZ', {'Vector': pos}, out=1), 'Z': n('SeparateXYZ', {'Vector': pos}, out=2)})
    slant = n('VectorMath', {0: place, 1: slope or (0.18, 0.24, 0.50)}, operation='DOT_PRODUCT', out=1)
    slant = n.math('ADD', slant, n.math('MULTIPLY', broad, 0.5))
    wave, thin = n.math('SINE', slant), n.math('SINE', n.math('ADD', n.math('MULTIPLY', slant, 1.0), 0.9))
    c = n.mix(n.ramp(streaks, 0.25, 0.75), colour, tuple(v * 1.35 for v in colour))
    c = n.mix(n.math('MULTIPLY', n.ramp(wave, 0.1, -0.9), 0.75), c, dark)
    c = n.mix(n.math('MULTIPLY', n.ramp(wave, 0.45, 1.0), glare), c, bright)
    c = n.mix(n.math('MULTIPLY', n.ramp(thin, 0.93, 0.985), glare * 0.7), c, edges)
    c = n.mix(n.math('MULTIPLY', n.ramp(streaks, 0.70, 0.74), 0.12), c, edges)
    c = n.mix(n.math('MULTIPLY', edge, 0.80), c, edges)
    c = n.mix(n.math('MULTIPLY', dirt, 0.80), c, tuple(v * 0.15 for v in dark))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': rough, 'Metallic': 1.0, 'Normal': soft}))


def clean(name, colour, rough, edges, metallic=1.0, shine=0.9):
    """New metal without a scratch, as the RC-P120 has it: what it mirrors (shredder_model.py studio) runs
    in soft bands over its rounded corners. `edges`: the thin line of light on its edges."""
    n = sh.Nodes(name)
    soft = n('Bevel', {'Radius': 0.55}, samples=12)
    bend = n('VectorMath', {0: n('NewGeometry', out=1), 1: n('Bevel', {'Radius': 0.12}, samples=8)}, operation='DOT_PRODUCT', out=1)
    corners = n.ramp(n('AmbientOcclusion', {'Distance': 1.2}, out=1, samples=12), 0.80, 0.25)
    c = n.mix(n.math('MULTIPLY', n.ramp(n.math('SUBTRACT', 1.0, bend), 0.02, 0.10), shine), colour, edges)
    c = n.mix(n.math('MULTIPLY', corners, 0.7), c, tuple(v * 0.2 for v in colour))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': rough, 'Metallic': metallic, 'Normal': soft}))


def lit(name, deep, colour, core):
    """A lit pane (made by `glass`): deep at its rim, almost white where the lamp is behind it."""
    n = sh.Nodes(name)
    parts = n.tree.nodes.new('ShaderNodeSeparateColor')
    n.tree.links.new(n('Attribute', attribute_name='glass'), parts.inputs[0])
    c = n.mix(n.ramp(parts.outputs[0], 0.0, 0.5), deep, colour)
    c = n.mix(n.ramp(parts.outputs[0], 0.55, 1.0), c, core)
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def lamp(g, part, face, panes, lift=0.05, frame=0.14, apart=1.1):
    """Lights in a face: panes of the material 'lit' in dark frames. `make` puts real lamps over them for
    the bake, so the metal beside them glows too."""
    if not g.high: return
    g.detail(part, 'gap', face.shapes, [grow(p, frame) for p in panes], lift - 0.02)
    g.detail(part, 'lit', glass, face, panes, lift)
    for p in panes:
        u, v = [a for a, _ in p], [b for _, b in p]
        long_u = max(u) - min(u) >= max(v) - min(v)
        a, b = (min(p), max(p)) if long_u else (min(p, key=lambda q: q[1]), max(p, key=lambda q: q[1]))
        mu, mv = sum(u) / len(u), sum(v) / len(v)
        size = math.dist(a, b)
        n = max(1, round(size / apart))
        for k in range(n):
            t = ((k + 0.5) / n - 0.5) * 0.9
            light_at(g, face.point(mu + ((b[0] - a[0]) * t if long_u else 0), mv + (0 if long_u else (b[1] - a[1]) * t), 0.55))


def light_at(g, point, strength=1.0):
    if g.high: g.__dict__.setdefault('lamps', []).append((point, strength))


def ribbon(path, wide):
    """A band along a path of points, its corners whole: the polygons to draw it with."""
    sides = []
    for i, p in enumerate(path):
        a, b = path[max(i - 1, 0)], path[min(i + 1, len(path) - 1)]
        size = lambda q, o: math.dist(q, o) or 1.0
        d0 = ((p[0] - a[0]) / size(p, a), (p[1] - a[1]) / size(p, a)) if i else None
        d1 = ((b[0] - p[0]) / size(p, b), (b[1] - p[1]) / size(p, b)) if i < len(path) - 1 else None
        d0, d1 = d0 or d1, d1 or d0
        nu, nv = -(d0[1] + d1[1]), d0[0] + d1[0]
        k = wide / 2 / max(0.35, (nu * -d0[1] + nv * d0[0]))        # further out where the path turns
        sides.append(((p[0] + nu * k, p[1] + nv * k), (p[0] - nu * k, p[1] - nv * k)))
    return [[a0, b0, b1, a1] for (a0, a1), (b0, b1) in zip(sides, sides[1:])]


def neon(g, part, face, path, colour, wide=0.24, glow=0.0, lift=0.03):
    """A thin line of light let into a face: a dark groove, the light (material `colour`), and its paler
    middle (material `colour`_core). `glow`: how strongly it lights the metal beside it in the bake; the
    colour is `make`'s lamps[colour]."""
    if not g.high: return
    g.detail(part, 'gap', face.shapes, ribbon(path, wide * 2.1), lift - 0.012)
    g.detail(part, colour, face.shapes, ribbon(path, wide), lift)
    g.detail(part, colour + '_core', face.shapes, ribbon(path, wide * 0.42), lift + 0.008)
    if glow:
        for a, b in zip(path, path[1:]):
            n = max(1, round(math.dist(a, b) / 1.2))
            for k in range(n):
                t = (k + 0.5) / n
                g.__dict__.setdefault('neons', {}).setdefault(colour, []).append((face.point(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, 0.5), glow))


def shine_of(name, colour):
    """A light of one even colour, for `neon`."""
    n = sh.Nodes(name)
    return n.done(n('Emission', {'Color': (*colour, 1.0), 'Strength': 1.0}))


def place_lamps(g, colour, power, lights=None):
    if isinstance(colour, dict):        # {material: (colour, power)}: `neon`'s lights
        return [o for name, (c, p) in colour.items() for o in place_lamps(g, c, p, g.__dict__.get('neons', {}).get(name, []))]
    out = []
    for point, strength in g.__dict__.get('lamps', []) if lights is None else lights:
        data = bpy.data.lights.new('lamp', 'POINT')
        data.color, data.energy, data.shadow_soft_size = colour, power * strength, 0.25
        obj = bpy.data.objects.new('lamp', data)
        obj.location = to_blender(point)
        bpy.context.scene.collection.objects.link(obj)
        out.append(obj)
    return out


# ---- The steps every gun goes through ----------------------------------------------------------------

def make(name, build, materials, slot, joints, shine, detail, gun_x, tp_scale, tp_at, tp_ratio=0.6, spare=(), hidden=(), pose=None, fine=False, tp_pose=None, eye=None, lamps=None, tp_only=(), weights=None, reference=None, lights=None, repeat=None):
    """Makes <name>_fp.glb, <name>_tp.glb and <name>.png in the out folder.
    build(high) -> the Gun; slot = 'tex_XXXX'; joints = the object name of each part that is not on
    the body (g0_bone33); shine = how strongly a part mirrors; detail = how much texture it gets;
    gun_x = the middle of the game's gun, across; tp_* = how the third-person model lies (muzzle
    along -x, up +z); spare = parts only the first person has (what the hand brings); hidden = parts
    left out of the pictures; pose(part, obj) puts a part where it is in the game's hands, for the
    --shape pictures; fine = bakes at twice the size and shrinks it, which keeps thin lines whole;
    tp_pose(part, obj) = pose, for the third person's model; eye = where the player's eye is, for one more
    picture; it can go on with how many degrees high the view is and how many it looks down (measured
    on screenshots: the Reaper 74.5 and 4.8, the Devastator 60 and 0), or, for things that aren't held
    level, (place, degrees high, ahead, up); lamps = the colour and power of the lamps that `lamp` asks for,
    or {material: (colour, power)} for `neon`'s; tp_only = parts only the third person has (what the game code draws on the
    gun in the hands); weights = {object: (its own joint, f)}, for parts that bend: f((x, y, z)) -> {joint: how much
    of the point moves with it}, the rest moves with the object's own joint; reference = (the game gun's .glb, where its
    middle is), to compare with in the file that `--shape --review <version>` saves for the user; lights = {material: colour}:
    what the game code lights up, shown lit in the pictures and in the file that `--review <version>` saves after the bake;
    repeat = {part: (n, (x, y))}: the game's version of the part is one slice of n, baked once and then turned n times about
    the line along the gun through (x, y), for what turns and must look the same from every side."""
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if '--shape' in ARGS:       # a quick look at the shape: no texture
        shape_pictures(name, build, tuple(spare) if tp_pose else () if pose else (*spare, *hidden), pose, repeat)
        if eye: eye_picture(eye, os.path.join(OUT, 'shape_eye.png'))
        if '--review' in ARGS: review_file(f'{name}_shape_v{ARGS[ARGS.index("--review") + 1]}', reference)
        return
    sh.studio()
    sh.JOINT, sh.DETAIL = joints, detail   # the Shredder's unwrap and bake look them up
    guns = [build(True), build(False)]
    for g in guns:
        for _, _, o in g.pieces:
            for v in o.data.vertices: v.co.x += gun_x
    high, low = sh.by_part(guns[0], materials()), sh.by_part(guns[1])
    print(f'[{name}] {triangles(low.values())} triangles:', {n: triangles([o]) for n, o in low.items()})
    sh.unwrap(low)
    size, fine = sh.TEX, fine and not sh.QUICK
    if fine: sh.TEX, sh.SAMPLES = size * 2, max(8, sh.SAMPLES // 3)
    burning = place_lamps(guns[0], *(lamps if isinstance(lamps, tuple) else (lamps, 0))) if lamps else []
    image = sh.bake(high, low, name)
    for o in burning: bpy.data.objects.remove(o)
    if fine:
        image.scale(size, size)
        image.save()
    for o in high.values(): bpy.data.objects.remove(o)
    for part, turns in (repeat or {}).items(): turned(low[part], *turns)
    for part, o in low.items():  # one material for each reflection strength, all with the one texture
        look = slot + (f'_e{shine[part]}_m0' if shine.get(part) else '')
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get(look) or kit.game_material(image, look))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, f'{name}.blend'))
    seen = [(n, o) for n, o in low.items() if n not in spare and n not in hidden]
    shown = posed_copies(seen, low, build, pose, lights or {}) if pose and tp_pose else []
    if '--no-render' not in ARGS: kit.pictures(shown or [o for _, o in seen], os.path.join(OUT, 'view'))
    if eye: eye_picture(eye, os.path.join(OUT, 'view_eye.png'))
    if '--review' in ARGS: review_file(f'{name}_textures_v{ARGS[ARGS.index("--review") + 1]}', None)
    if shown:
        for o in shown: bpy.data.objects.remove(o)
        for o in low.values(): o.hide_render = False
        for o in low.values(): o.hide_set(False)

    copies = []
    for part, o in low.items():
        if part in spare: continue
        c = o.copy()
        c.data = c.data.copy()
        bpy.context.scene.collection.objects.link(c)
        if tp_pose: tp_pose(part, c)
        copies.append(c)
    tp = join(copies, 'g0_bone0')
    modify(tp, 'DECIMATE', ratio=tp_ratio)
    for v in tp.data.vertices:
        x, y, z = v.co.x - gun_x, v.co.z, -v.co.y
        v.co = to_blender((-z * tp_scale + tp_at[0], -x * tp_scale + tp_at[1], y * tp_scale + tp_at[2]))
    tp.data.materials.clear()
    tp.data.materials.append(bpy.data.materials.get(slot) or kit.game_material(image, slot))
    fix_normals(tp)
    print(f'[{name}] third person: {triangles([tp])} triangles')
    kit.export([tp], os.path.join(OUT, f'{name}_tp.glb'))
    bpy.data.objects.remove(tp)

    by_joint = {}
    for part, o in low.items():
        if part not in tp_only: by_joint.setdefault(joints.get(part, 'g0_bone33'), []).append(o)
    joined = {joint: join(parts, joint) for joint, parts in by_joint.items()}
    bones = [skeleton([(joined[o], *w) for o, w in weights.items()])] if weights else []
    kit.export(list(joined.values()), os.path.join(OUT, f'{name}_fp.glb'), bones)


def turned(obj, n, axis):
    """A slice, turned n times about the line along the gun through `axis` (x, y), all in the one object."""
    mesh, slices = bmesh.new(), obj.data.copy()
    for i in range(n):
        about = to_blender((*axis, 0.0))
        part = slices.copy()
        part.transform(Matrix.Translation(about) @ Matrix.Rotation(2 * math.pi * i / n, 4, 'Y') @ Matrix.Translation(-about))
        mesh.from_mesh(part)
        bpy.data.meshes.remove(part)
    mesh.to_mesh(obj.data)
    mesh.free()
    obj.data.set_sharp_from_angle(angle=math.radians(16))


def posed_copies(seen, low, build, pose, lights):
    """The parts as the game's hands hold them, for the pictures, with what the game code lights up lit."""
    out = []
    for part, o in seen:
        c = o.copy()
        c.data = c.data.copy()
        bpy.context.scene.collection.objects.link(c)
        out.append(pose(part, c) or c)
    names = {part for part, _ in seen}
    for part, material, o in build(False).pieces:
        if part not in names or material not in lights:
            bpy.data.objects.remove(o)
            continue
        for v in o.data.vertices: v.co += v.normal * 0.02
        pose(part, o)
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get('game light ' + material) or shine_of('game light ' + material, lights[material]))
        out.append(o)
    for o in low.values():
        o.hide_render = True
        o.hide_set(True)
    return out


def skeleton(objects):
    """Hangs objects on joints: [(object, its own joint, f), ...], see `make`. glb2xbla.py reads only which joint
    has how much of a point: where the bones are here doesn't matter."""
    shares, used = [], set()
    for obj, own, f in objects:
        for v in obj.data.vertices:
            w = {j: k for j, k in f((v.co.x, v.co.z, -v.co.y)).items() if k > 0.01}
            w[own] = max(0.0, 1 - sum(w.values()))
            best = sorted(w.items(), key=lambda jk: -jk[1])[:3]     # the game's vertices have three
            total = sum(k for _, k in best)
            shares.append((obj, v.index, [(j, k / total) for j, k in best if k > 0]))
            used |= {j for j, _ in best}
    data = bpy.data.armatures.new('armature')
    frame = bpy.data.objects.new('armature', data)
    bpy.context.scene.collection.objects.link(frame)
    sh.select([frame])
    bpy.ops.object.mode_set(mode='EDIT')
    for j in sorted(used):
        bone = data.edit_bones.new(f'bone_{j}')
        bone.head, bone.tail = (0, 0, 0), (0, 0, 1)
    bpy.ops.object.mode_set(mode='OBJECT')
    for obj, _, _ in objects:
        for j in sorted(used): obj.vertex_groups.new(name=f'bone_{j}')
        obj.parent = frame
        obj.modifiers.new('armature', 'ARMATURE').object = frame
    for obj, index, best in shares:
        for j, k in best: obj.vertex_groups[f'bone_{j}'].add([index], k, 'REPLACE')
    return frame


def eye_picture(eye, path):
    """What the player sees: the gun from their eye, on a wide screen."""
    scene, cam = bpy.context.scene, bpy.context.scene.camera
    if len(eye) == 4:
        (x, y, z), high, ahead, up = eye
        back, up = -to_blender(ahead).normalized(), to_blender(up)
        side = up.cross(back).normalized()
        turn = Matrix((side, back.cross(side), back)).transposed().to_euler()
    else:
        x, y, z, high, down = (*eye, 74.5, 4.8)[:5]
        turn = to_blender((0, -math.tan(math.radians(down)), 1)).to_track_quat('-Z', 'Y').to_euler()
    scene.render.resolution_x, scene.render.resolution_y = 1280, 720
    cam.data.type, cam.data.sensor_fit, cam.data.angle, cam.data.clip_start = 'PERSP', 'VERTICAL', math.radians(high), 0.1
    cam.location = to_blender((x, y, z))
    cam.rotation_euler = turn
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def review_file(name, reference):
    """<name>.blend, for the user to look at, change or mark: it opens in the camera at the player's eye, and has the
    game gun in a hidden collection."""
    path = os.path.join(OUT, name + '.blend')
    if os.path.exists(path): sys.exit(f'{path} is there already: give the review a new number')
    scene = bpy.context.scene
    if reference:
        file, middle = reference
        box = bpy.data.collections.new('reference')
        scene.collection.children.link(box)
        before = set(scene.objects)
        bpy.ops.import_scene.gltf(filepath=file)
        for o in set(scene.objects) - before:
            for c in list(o.users_collection): c.objects.unlink(o)
            box.objects.link(o)
            if not o.parent: o.location.x -= middle
        box.hide_viewport = box.hide_render = True
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type != 'VIEW_3D': continue
            area.spaces[0].region_3d.view_perspective = 'CAMERA'
            area.spaces[0].shading.type = 'MATERIAL'
    bpy.ops.wm.save_as_mainfile(filepath=path)
    print('saved for review:', path)


def shape_pictures(name, build, leave_out, pose, repeat=None):
    """--shape: the game's version in plain colours, one for each material (about 15 seconds)."""
    colours = {}
    for part, material, o in build(False).pieces:
        if part in leave_out:
            o.hide_render = True
            continue
        if part in (repeat or {}): turned(o, *repeat[part])
        if pose: pose(part, o)
        if material not in colours:
            m = bpy.data.materials.new(material)
            m.use_nodes = True
            k = len(colours)
            m.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (*SHAPE_COLOURS.get(material, (0.2 + 0.1 * (k % 4),) * 3), 1)
            colours[material] = m
        o.data.materials.clear()        # (a boolean cut leaves empty places)
        o.data.materials.append(colours[material])
        o.name = part
    kit.lights()
    seen = [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.hide_render]
    print(f'[{name}] {triangles(seen)} triangles')
    kit.pictures(seen, os.path.join(OUT, 'shape'))


SHAPE_COLOURS = {'olive': (0.10, 0.13, 0.04), 'bone': (0.6, 0.57, 0.48), 'soul': (0.3, 0.9, 1.0), 'violet': (0.4, 0.1, 0.9), 'armour': (0.16, 0.15, 0.20), 'metal': (0.06, 0.065, 0.075), 'steel': (0.35, 0.37, 0.40), 'rubber': (0.02, 0.02, 0.022), 'gap': (0.005, 0.005, 0.005),
                 'lip': (0.35, 0.42, 0.45), 'slate': (0.12, 0.15, 0.17), 'green': (0.12, 0.30, 0.03), 'green2': (0.04, 0.20, 0.07), 'lamp': (0.35, 0.9, 0.05)}
