# The Beetle's models, made from scratch in Blender (headless). make_beetle.py runs this.
#
#   blender --background --factory-startup --python beetle_model.py -- <out dir> [--quick] [--no-render] [--shape]
#   ... --loose      the beetle by itself, as it flies: beetle.json and beetle.png, which the game code draws
#
# The design: Skedar, but not a gun: a perch. A short claw of a grip carries a cradle of two long hooked talons, and between
# them sits the beetle, in full view: a scarab whose shell shines from violet to green-gold. The gun itself is plain dark slate,
# so that the beetle is what one looks at; the light in both is violet.
#
# How it is made: with gun_kit.py's steps. The Mauler's skeleton holds it:
#   joint 33          the perch
#   joint 37          the beetle (body, head, legs)
#   joints 34, 38     its left and right wing case
# The game code moves the last three (src/main.cpp BeetlePoseGun): away while the beetle is out, and up out of the grip when
# the next one takes its place.
# The right hand closes round the grip: z -7.4 to -3.4 at y -5, 1.1 to each side.
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import gemini_model as kit
import gun_kit as gun
import shredder_model as sh
from gemini_model import spline
from gun_kit import bar, facet, facet_face, grip_ring, hard, loft
from mathutils import Matrix, Vector
from shredder_model import Gun, make_object, rings, screws

# ---- Where the beetle sits. src/pd_beetle.h has the same numbers (kSeat, kSeatRise, kHinge): keep them alike -----------
SEAT = (0.0, 5.0, 9.6)          # the beetle's middle, on the gun
RISE = 7.0                      # its head is up by so many degrees
HINGE = (1.0, 1.9, 2.2)         # where the left wing case turns, on the beetle


def seated(p):
    """A point of the beetle (x = its left, y = up, z = ahead), as it lies on the gun."""
    a = math.radians(RISE)
    x, y, z = p
    return (SEAT[0] + x, SEAT[1] + y * math.cos(a) + z * math.sin(a), SEAT[2] + z * math.cos(a) - y * math.sin(a))


def smooth_out(obj):
    """Faces out: `rings` does that, but a mirrored piece may come out wrong."""
    kit.fix_normals(obj)
    return obj


def talon(points, count=11, put=lambda p: p, angle=20, up=(0, 1, 0)):
    """A claw along a curve through points (x, y, z, half wide, half tall): six flat sides that end in a
    point. `up`: any direction that the curve never takes."""
    out = []
    centre = lambda t: Vector(spline([p[:3] for p in points], t))
    for r in range(count):
        t = r / (count - 1)
        c = centre(t)
        d = (centre(t + 0.01) - centre(t - 0.01)).normalized()
        side = Vector(up).cross(d).normalized()
        top = d.cross(side)
        w, h = (max(0.03, v) for v in spline([p[3:5] for p in points], t))
        out.append([put(tuple(c + side * (a * w) + top * (b * h))) for a, b in ((1, 0.05), (0.42, 0.85), (-0.42, 0.85), (-1, 0.05), (-0.42, -0.85), (0.42, -0.85))])
    return hard(rings(out), angle)


# ---- The beetle ---------------------------------------------------------------------------------------------------------------
BACK, FRONT = -7.4, 2.2         # the wing cases, along
WIDE, TALL = 3.85, 3.0


def hull(z):
    """The back's half width and height at z."""
    if z < -1.4: k = math.sqrt(max(0.0, 1 - ((z + 1.4) / (BACK - 0.05 + 1.4)) ** 2)) ** 0.9
    else: k = 1 - 0.10 * ((z + 1.4) / (FRONT + 1.4)) ** 2
    return WIDE * k, TALL * k


def on_back(z, a, less=0.0):
    """The point of the back at z, `a` degrees down from its middle line (to its left), `less` under the surface."""
    w, h = hull(z)
    a = math.radians(a)
    return ((w - less) * math.sin(a), (h - less) * math.cos(a) * (1.0 if math.cos(a) > 0 else 0.5), z)


def wing_case(g, part, put, side):
    """One of the two halves of its shell, ribbed along."""
    rows = [BACK + 0.02 + (FRONT - BACK - 0.02) * (k / 11) ** 1.35 for k in range(12)]
    if g.high: rows = [a + (b - a) * q / 4 for a, b in zip(rows, rows[1:]) for q in range(4)] + [rows[-1]]
    count = 72 if g.high else 9
    first, last = 2.6, 104.0
    out = []
    for z in rows:
        # The ribs: four grooves that fade towards both ends.
        fade = min(1.0, max(0.0, (z - BACK - 0.8) / 2.0), max(0.0, (FRONT - 0.2 - z) / 1.2))
        cut = []
        for i in range(count + 1):
            a = first + (last - first) * i / count
            groove = 0.0
            if g.high:
                for at in (22, 41, 60, 78): groove = max(groove, math.exp(-((a - at) / 2.2) ** 2))
            cut.append(on_back(z, a, 0.17 * groove * fade))
        cut += [on_back(z, first + (last - first) * i / count, 0.30) for i in range(count, -1, -1)]
        out.append([put((side * x, y, q)) for x, y, q in cut])
    o = rings(out)
    o.data.set_sharp_from_angle(angle=math.radians(50))
    g.add(part, 'scarab', o, 0)


def beetle(g, body, left, right, put):
    """The beetle in three parts, about its own middle. `put`: from its places to the model's."""
    r = lambda h, l: h if g.high else l
    for part, side in ((left, 1), (right, -1)): wing_case(g, part, put, side)

    # What the wing cases cover: the body, with bands of light across it, which show when they are open, and in the thin gap
    # between the two.
    under = []
    for k in range(9):
        z = BACK + 0.9 + (FRONT + 1.0 - BACK - 0.9) * k / 8
        w, h = hull(min(z, FRONT))
        w, h = max(0.1, w - 0.75), max(0.1, h - 0.62)
        under.append([put((w * math.sin(a), h * math.cos(a) if math.cos(a) > 0 else 1.5 * math.cos(a) * (w / WIDE) ** 0.5, z)) for a in (2 * math.pi * (i + 0.5) / 14 for i in range(14))])
    g.add(body, 'belly', rings(under), 0)
    if g.high:
        for z in (-5.2, -3.7, -2.2, -0.7, 0.8):
            strip = []
            for e in (-0.16, 0.16):
                w, h = hull(z + e)
                w, h = w - 0.735, h - 0.605
                strip.append([put((w * math.sin(a), h * math.cos(a), z + e)) for a in (math.radians(-62 + 124 * i / 20) for i in range(21))])
            band = [(i, i + 1, 22 + i, 21 + i) for i in range(20)]
            g.pieces.append((body, 'hot', smooth_out(outward(make_object([p for s in strip for p in s], band), put))))
        seam = []
        for i in range(25):
            z = BACK + 1.0 + (FRONT - BACK - 1.2) * i / 24
            for e in (-0.09, 0.09): seam.append(put((e, hull(z)[1] - 0.59, z)))
        g.pieces.append((body, 'hot', outward(make_object(seam, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(24)]), put)))

    # The shield behind its head.
    shield = [(2.15, 2.75, 2.15, -0.7), (2.75, 3.25, 2.55, -0.8), (3.7, 3.15, 2.45, -0.8), (4.8, 2.45, 1.85, -0.7), (5.35, 1.75, 1.3, -0.6)]
    cuts = []
    for z, w, h, low in shield:
        half = [(w * math.sin(a) ** 0.85, h * math.cos(a)) for a in (math.radians(90 * i / 6) for i in range(7))]
        ring = [(-x, y) for x, y in half[:0:-1]] + half + [(w * 0.8, low), (-w * 0.8, low)]
        cuts.append([put((x, y, z - 0.55 * (abs(x) / w) ** 2)) for x, y in ring])     # its sides reach back over the wing cases' shoulders
    g.add(body, 'scarab', rings(cuts), 0.10)
    # The head: a wedge, with an eye on each side and the two jaws.
    head = [(4.6, 1.75, -0.7, 1.25, 0.45, 0.0), (6.0, 1.6, -0.6, 0.95, 0.45, 0.0), (7.1, 1.0, -0.45, 0.45, 0.3, 0.0)]
    g.add(body, 'plate', hard(rings([[put(p) for p in gun.section(*s)] for s in head]), 25), 0.08)
    for s in (1, -1):
        eye = [(4.95, 0.10), (5.15, 0.42), (5.55, 0.55), (5.95, 0.42), (6.15, 0.10)]
        g.add(body, 'hot', rings([[put((s * (1.62 + q * 0.75 * math.cos(t)), 0.45 + q * math.sin(t), z)) for t in (2 * math.pi * i / 8 for i in range(8))] for z, q in eye]), 0)
        g.add(body, 'plate', talon([(s * 0.75, 0.0, 6.6, 0.42, 0.42), (s * 1.75, 0.05, 7.9, 0.40, 0.36), (s * 1.85, 0.25, 9.4, 0.28, 0.26), (s * 0.75, 0.45, 10.7, 0.03, 0.03)], 8, put), 0.04)
        # Its legs: from under the shell out, over a knee and down.
        for z, out, ahead, toe in ((3.0, 4.6, 2.6, 0.2), (-0.6, 4.9, 0.2, -0.6), (-3.6, 4.3, -2.6, -1.4)):
            knee = (s * out, 0.55, z + ahead * 0.55)
            g.add(body, 'plate', talon([(s * 2.3, -0.75, z, 0.40, 0.46), (s * (2.3 + out) / 2, 0.05, z + ahead * 0.3, 0.42, 0.52), (*knee, 0.22, 0.26)], 4, put), 0.04)
            g.add(body, 'plate', talon([(s * (out - 0.1), 0.62, z + ahead * 0.52, 0.24, 0.30), (s * (out + 0.35), -0.85, z + ahead * 0.8, 0.20, 0.24), (s * (out - 0.25), -2.35, z + ahead + toe, 0.03, 0.03)], 4, put), 0.03)


def outward(obj, put):
    """A strip on the beetle's back: its faces up, or they bake black."""
    up = gun.to_blender(Vector(put((0, 1, 0))) - Vector(put((0, 0, 0))))
    turned = sum(p.normal.dot(up) for p in obj.data.polygons) < 0
    if turned: obj.data.flip_normals()
    return obj


# ---- The perch ------------------------------------------------------------------------------------------------------------------
#          z     half wide, low, high, cut, lean
PALM = [(-11.6, 0.35, 3.3, 4.2, 0.12, -0.6), (-9.6, 1.35, 1.9, 4.6, 0.45, -0.7), (-5.0, 2.35, 0.6, 4.6, 0.9, -0.4), (0.0, 2.75, 0.3, 4.1, 1.05, 0.0),
        (3.6, 2.35, 0.5, 3.3, 0.9, 0.5), (4.6, 1.9, 0.8, 2.9, 0.7, 0.4)]
TONGUE = [(3.4, 1.55, 0.9, 2.5, 0.5, 0.0), (9.0, 1.15, 1.0, 2.35, 0.45, 0.0), (14.0, 0.85, 1.5, 2.6, 0.35, 0.0), (17.2, 0.25, 2.5, 3.1, 0.12, 0.0)]


def horn(s):
    """The talon on side s, from the palm round the beetle to its point in front."""
    return [(s * 1.9, 2.5, 0.4, 1.0, 1.6), (s * 4.7, 2.9, 3.2, 1.2, 2.1), (s * 6.7, 4.0, 8.4, 1.1, 1.95), (s * 6.5, 5.7, 14.2, 0.82, 1.4), (s * 4.3, 7.3, 19.0, 0.48, 0.80), (s * 1.4, 7.4, 22.2, 0.04, 0.05)]


def build(high):
    g = Gun(high)
    # The palm, where the grip meets the talons.
    g.add('palm', 'slate', hard(loft(*PALM), 12), 0.15)
    # Three scales along its back, each over the next, as on a Skedar's.
    for z, w, h in ((-7.2, 1.5, 0.75), (-3.8, 1.75, 0.85), (-0.2, 1.9, 0.85)):
        y = 4.55 if z < -4 else 4.6 if z < -1 else 4.05
        scale = [(z + 3.4, w * 0.62, y - 0.75, y - 0.1, 0.25, 0.0), (z + 1.2, w, y - 0.75, y + h * 0.55, 0.4, 0.0), (z - 1.6, w * 0.72, y - 0.6, y + h, 0.4, 0.0), (z - 3.4, 0.12, y + h * 0.45, y + h * 1.02, 0.08, 0.0)]
        g.add('scales', 'plate', hard(loft(*scale[::-1]), 12), 0.08)
    for s in (1, -1):
        # A plate over its side, let in above the hand, and one line of light along it.
        outline = [(2.6, 3.0), (-2.6, 3.9), (-7.6, 3.5), (-5.4, 1.7), (1.0, 1.3)]
        g.add('plates', 'slate', facet(s, outline, 2.1, 3.15, 0.80, (0.1, 0.0)), 0.08)
        face = facet_face(outline, 0.80, (0.1, 0.0))
        side = gun.on_side(s, 3.15)
        low = gun.grow(face, -0.42)
        gun.neon(g, 'plates', side, [low[2], low[3], low[4]], 'hot', 0.18, 0.25)
        screws(g, 'plates', side, [gun.grow(face, -0.6)[0]], 0.2)

        # The talon, with a vein of light on its inner side, that shines on the beetle.
        g.add('talons', 'slate', talon(horn(s), 15), 0.09)
        if high:
            inner = []
            path = lambda t: spline(horn(s), t)
            for i in range(41):
                t = 0.24 + 0.60 * i / 40
                x, y, z, w, h = path(t)
                inner.append((x - s * w * 0.985, y + 0.05 * h, z, 0.10 * min(1.0, i / 6, (40 - i) / 6) + 0.012, 0.13 * min(1.0, i / 6, (40 - i) / 6) + 0.012))
                if i % 4 == 2: g.__dict__.setdefault('neons', {}).setdefault('hot', []).append(((x - s * (w + 0.7), y + 0.2, z), 0.35))
            g.pieces.append(('talons', 'hot', kit.loft('vein', inner, 60, 8)))
        # Its barbs, that point back.
        for t, long in ((0.40, 3.6), (0.60, 2.9)):
            x, y, z, w, h = spline(horn(s), t)
            g.add('talons', 'slate', talon([(x, y + 0.2, z + 0.9, w * 0.75, h * 0.62), (x + s * 1.35, y + 0.75, z - 0.5, w * 0.5, h * 0.40), (x + s * 2.3, y + 1.7, z + 0.9 - long, 0.04, 0.04)], 6), 0.06)
        # A ring where it leaves the palm.
        g.add('collars', 'steel', talon([(s * 2.75, 2.60, 1.05, 1.24, 2.02), (s * 3.45, 2.68, 1.75, 1.30, 2.16)], 2), 0.10)

    # The tongue that the beetle stands on. With the beetle gone its light shows.
    g.add('tongue', 'plate', hard(loft(*TONGUE), 12), 0.10)
    top = gun.crown(TONGUE[0], TONGUE[1])
    gun.neon(g, 'tongue', top, [(4.6, 0.0), (8.6, 0.0)], 'hot', 0.42, 0.5)
    top = gun.crown(TONGUE[1], TONGUE[2])
    for k in range(4): gun.neon(g, 'tongue', top, [(9.7 + k * 1.1, -0.30), (10.1 + k * 1.1, 0.0), (9.7 + k * 1.1, 0.30)], 'hot', 0.16, 0.12)

    # The grip: rubber, with a steel heel that ends in a small claw.
    grip = [(1.6, -2.9, 2.9, 1.75), (-1.2, -3.8, 2.35, 1.35), (-4.6, -5.3, 2.05, 1.20), (-8.4, -7.0, 2.35, 1.40), (-11.0, -8.0, 2.65, 1.60)]
    g.add('grip', 'rubber', rings([grip_ring(q, h, d, w, 0.34) for h, q, d, w in grip][::-1]), 0.14)
    if high:
        for k in range(6):
            h = -2.6 - k * 1.25
            q, d, w = (next(a[i] + (b[i] - a[i]) * (h - a[0]) / (b[0] - a[0]) for a, b in zip(grip, grip[1:]) if b[0] <= h <= a[0]) for i in (1, 2, 3))
            low_, top_ = (grip_ring(q + e * 0.4, h + e, d + 0.03, w + 0.03, 0.34) for e in (-0.14, 0.14))
            g.detail('grip', 'gap', rings, [low_, top_], False)
    heel = [(-10.6, -7.9, 2.85, 1.75), (-11.9, -8.3, 2.9, 1.75), (-12.7, -8.5, 2.3, 1.35)]
    g.add('heel', 'slate', hard(rings([grip_ring(q, h, d, w, 0.34) for h, q, d, w in heel][::-1]), 20), 0.10)
    g.add('heel', 'steel', talon([(0, -12.6, -10.2, 0.75, 0.70), (0, -12.7, -11.9, 0.55, 0.50), (0, -11.6, -13.4, 0.04, 0.04)], 6), 0.05)
    # The guard: a claw in front of the finger; and the trigger.
    g.add('guard', 'slate', talon([(0, 1.3, 5.6, 0.62, 0.62), (0, -1.4, 6.3, 0.52, 0.50), (0, -3.4, 4.2, 0.40, 0.38), (0, -4.0, 1.6, 0.05, 0.05)], 9, up=(0, 0.5, 1)), 0.06)
    g.add('guard', 'steel', bar([(1.2, 0.9, 1.0, 0.0), (1.7, -0.9, 1.0, 0.1), (2.3, -2.1, 0.9, 0.4)], 0.40, 0.34), 0.05)

    beetle(g, 'beetle', 'case_l', 'case_r', seated)
    return g


JOINTS = {'beetle': 'g0_bone37', 'case_l': 'g0_bone34', 'case_r': 'g0_bone38'}       # all other parts: g0_bone33
SHINE = {'palm': 22, 'plates': 24, 'talons': 26, 'collars': 14, 'scales': 18, 'tongue': 12, 'heel': 12, 'guard': 10, 'beetle': 24, 'case_l': 34, 'case_r': 34}
DETAIL = {'palm': 0.9, 'plates': 1.0, 'talons': 0.95, 'collars': 0.8, 'scales': 1.0, 'tongue': 1.0, 'grip': 0.45, 'heel': 0.5, 'guard': 0.5, 'beetle': 1.0, 'case_l': 1.5, 'case_r': 1.5}
VIOLET, PALE = (0.50, 0.045, 1.0), (0.86, 0.66, 1.0)


def sleek(name, colour, bright, edges, rough, slope, glare=0.8, every=1.0):
    """New, polished metal without a scratch, with reflections that slant over its flat faces: each one starts sharp and
    fades out, as a lamp's does on a car. (A flat face mirrors only one spot of the room, and would bake as one plain tone.)
    `slope`: how they lie (across, up, along); `every`: how close together."""
    n = sh.Nodes(name)
    soft = n('Bevel', {'Radius': 0.5}, samples=12)
    bend = n('VectorMath', {0: n('NewGeometry', out=1), 1: n('Bevel', {'Radius': 0.12}, samples=8)}, operation='DOT_PRODUCT', out=1)
    corners = n.ramp(n('AmbientOcclusion', {'Distance': 1.2}, out=1, samples=12), 0.80, 0.25)
    pos = n('NewGeometry')
    split = lambda k: n('SeparateXYZ', {'Vector': pos}, out=k)
    across, along, up = n.math('ABSOLUTE', split(0)), n.math('MULTIPLY', split(1), -1.0), split(2)
    way = n.math('ADD', n.math('ADD', n.math('MULTIPLY', across, slope[0]), n.math('MULTIPLY', up, slope[1])), n.math('MULTIPLY', along, slope[2]))
    t = n.math('FRACT', n.math('MULTIPLY', way, every))
    broad = n.math('MULTIPLY', n.ramp(t, 0.0, 0.03), n.ramp(t, 0.75, 0.0))      # sharp at its start, then it fades
    c = n.mix(n.math('MULTIPLY', broad, glare), colour, bright)
    c = n.mix(n.math('MULTIPLY', n.ramp(n.math('SUBTRACT', 1.0, bend), 0.02, 0.10), 0.9), c, edges)
    c = n.mix(n.math('MULTIPLY', corners, 0.7), c, tuple(v * 0.2 for v in colour))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': rough, 'Metallic': 1.0, 'Normal': soft}))


def scarab(name):
    """The beetle's shell: a metal whose colour follows the way it faces, as a scarab's does: violet on its back, through a
    deep blue-green to green-gold down its sides. Dark: it is polished metal, not paint."""
    n = sh.Nodes(name)
    soft = n('Bevel', {'Radius': 0.25}, samples=12)
    facing = n('SeparateXYZ', {'Vector': soft}, out=2)
    corners = n.ramp(n('AmbientOcclusion', {'Distance': 0.8}, out=1, samples=12), 0.75, 0.25)
    c = n.mix(n.ramp(facing, 0.00, 0.40), (0.085, 0.066, 0.008), (0.008, 0.060, 0.022))
    c = n.mix(n.ramp(facing, 0.38, 0.70), c, (0.006, 0.020, 0.060))
    c = n.mix(n.ramp(facing, 0.66, 0.96), c, (0.046, 0.007, 0.095))
    # What it mirrors: a long lamp to each side draws one sharp line along each half of the back, fading downwards, and a thin
    # one beside it; as on a polished car.
    side = n.math('ABSOLUTE', n('SeparateXYZ', {'Vector': soft}, out=0))
    glow = n.mix(n.ramp(facing, 0.30, 0.90), (0.42, 0.46, 0.12), (0.42, 0.24, 0.72))
    lamp = n.math('MULTIPLY', n.ramp(side, 0.340, 0.365), n.ramp(side, 0.60, 0.38))
    thin = n.math('MULTIPLY', n.ramp(side, 0.655, 0.670), n.ramp(side, 0.715, 0.700))
    c = n.mix(n.math('MULTIPLY', n.math('MULTIPLY', lamp, 0.62), n.ramp(facing, 0.2, 0.5)), c, glow)
    c = n.mix(n.math('MULTIPLY', n.math('MULTIPLY', thin, 0.40), n.ramp(facing, 0.2, 0.5)), c, glow)
    c = n.mix(n.math('MULTIPLY', corners, 0.75), c, (0.002, 0.001, 0.003))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': 0.17, 'Metallic': 1.0, 'Normal': soft}))


def materials():
    return {'slate': sleek('slate', (0.0062, 0.0098, 0.0125), (0.052, 0.074, 0.088), (0.34, 0.42, 0.47), 0.15, (0.9, 0.5, 1.0), 0.80, 0.055),
            'plate': sleek('plate', (0.014, 0.014, 0.019), (0.082, 0.080, 0.105), (0.42, 0.42, 0.52), 0.17, (0.9, 0.5, 1.0), 0.60, 0.11),
            'steel': gun.clean('steel', (0.085, 0.095, 0.105), 0.17, (0.66, 0.74, 0.80)),
            'scarab': scarab('scarab'),
            'belly': gun.clean('belly', (0.020, 0.010, 0.030), 0.25, (0.20, 0.12, 0.30)),
            'gap': sh.flat('gap', (0.003, 0.003, 0.004)), 'rubber': sh.rubber(),
            'hot': gun.shine_of('hot', VIOLET), 'hot_core': gun.shine_of('hot_core', PALE)}


gun.SHAPE_COLOURS.update({'slate': (0.05, 0.065, 0.075), 'plate': (0.085, 0.085, 0.10), 'steel': (0.36, 0.39, 0.42), 'scarab': (0.12, 0.22, 0.20), 'belly': (0.05, 0.02, 0.08),
                          'hot': (0.55, 0.08, 1.0), 'hot_core': (0.9, 0.75, 1)})

APART = {'body': (0, 0, 0), 'case_l': (20, 0, 0), 'case_r': (-20, 0, 0)}       # apart, so that none shades another


def loose_beetle():
    """The beetle as it flies, about its own middle, for the game code: the faces to beetle.json, the texture to beetle.png."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sh.studio()
    guns = [Gun(True), Gun(False)]
    for g in guns:
        beetle(g, 'body', 'case_l', 'case_r', lambda p: p)
        for part, _, o in g.pieces:
            for v in o.data.vertices: v.co += gun.to_blender(APART[part])
    sh.JOINT, sh.DETAIL = {n: n for n in APART}, {'body': 1.0, 'case_l': 1.3, 'case_r': 1.3}
    high, low = sh.by_part(guns[0], materials()), sh.by_part(guns[1])
    sh.RIGHT = 1.0      # it is seen from all sides
    sh.unwrap(low)
    sh.TEX = 256 if sh.QUICK else 1024
    sh.bake(high, low, 'beetle_loose')
    out = {}
    for part, o in low.items():
        uv, faces = o.data.uv_layers.active.data, []
        for p in o.data.polygons:
            corners = []
            for k in p.loop_indices:
                v = o.data.vertices[o.data.loops[k].vertex_index].co
                at = Vector((v.x, v.z, -v.y)) - Vector(APART[part])
                corners.append([round(q, 3) for q in at] + [round(q, 4) for q in uv[k].uv])
            for k in range(1, len(corners) - 1, 2): faces.append([corners[0], *corners[k:k + 3]])
        out[part] = faces
        print(f'[beetle] loose {part}: {len(faces)} faces')
    json.dump(out, open(os.path.join(gun.OUT, 'beetle_loose.json'), 'w'))


def opened(part, p, share):
    """A point of a wing case that is open by `share`, 0 to 1, as the game code turns it (src/pd_beetle.h CaseTurn)."""
    if part == 'body' or not share: return Vector(p)
    side = 1 if part == 'case_l' else -1
    hinge = Vector((side * HINGE[0], HINGE[1], HINGE[2]))
    turn = Matrix.Rotation(math.radians(-side * 62 * share), 3, 'Y') @ Matrix.Rotation(math.radians(38 * share), 3, 'X')
    return hinge + turn @ (Vector(p) - hinge)


def flying():
    """--flying [--review <version>]: the loose beetle as the game draws it (the picture as it is, without light), at rest and
    with its wing cases open."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.view_settings.view_transform = 'Standard'
    parts = json.load(open(os.path.join(gun.OUT, 'beetle_loose.json')))
    image = bpy.data.images.load(os.path.join(gun.OUT, 'beetle_loose.png'))
    image.pack()
    look = bpy.data.materials.new('beetle')
    look.use_nodes = True
    nodes, links = look.node_tree.nodes, look.node_tree.links
    nodes.clear()
    glow, end, texture = (nodes.new('ShaderNode' + k) for k in ('Emission', 'OutputMaterial', 'TexImage'))
    texture.image = image
    links.new(texture.outputs[0], glow.inputs[0])
    links.new(glow.outputs[0], end.inputs[0])
    for name, share, at in (('at rest', 0.0, (11, 0, 0)), ('flying', 1.0, (-11, 0, 0))):
        for part, faces in parts.items():
            verts, polygons, uvs = [], [], []
            for face in faces:
                corners = [c for i, c in enumerate(face) if c not in face[:i]]
                polygons.append(range(len(verts), len(verts) + len(corners)))
                verts += [gun.to_blender(opened(part, c[:3], share) + Vector(at)) for c in corners]
                uvs += [c[3:] for c in corners]
            mesh = bpy.data.meshes.new(f'{name} {part}')
            mesh.from_pydata(verts, [], polygons)
            layer = mesh.uv_layers.new()
            for i, uv in enumerate(uvs): layer.data[i].uv = uv
            mesh.materials.append(look)
            scene.collection.objects.link(bpy.data.objects.new(mesh.name, mesh))
    world = bpy.data.worlds.new('room')
    world.use_nodes = True
    world.node_tree.nodes['Background'].inputs[0].default_value = (0.05, 0.05, 0.05, 1)
    scene.world = world
    scene.camera = bpy.data.objects.new('camera', bpy.data.cameras.new('camera'))
    scene.collection.objects.link(scene.camera)
    engines = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
    scene.render.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in engines else 'BLENDER_EEVEE_NEXT'
    for name, eye in (('front', ((14, 20, 42), 36, (-0.32, -0.45, -1), (0, 1, 0))), ('behind', ((0, 26, -40), 36, (0, -0.62, 1), (0, 1, 0)))):
        gun.eye_picture(eye, os.path.join(gun.OUT, f'flying_{name}.png'))
    if '--review' in gun.ARGS: gun.review_file(f'beetle_flying_v{gun.ARGS[gun.ARGS.index("--review") + 1]}', None)


EYE = (12, 20, -36, 60, 0)

if __name__ == '__main__':
    os.makedirs(gun.OUT, exist_ok=True)
    if '--loose' in gun.ARGS: loose_beetle()
    elif '--flying' in gun.ARGS: flying()
    else:
        gun.make('beetle', build, materials, 'tex_0F9F', JOINTS, SHINE, DETAIL, 0.0, 10.0, (89.0, -13.5, -23.0), 0.6, fine=True, eye=EYE,
                 lamps={'hot': (VIOLET, 9.0)})
