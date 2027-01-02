# The Beetle's models, made from scratch in Blender (headless). make_beetle.py runs this.
#
#   blender --background --factory-startup --python beetle_model.py -- <out dir> [--quick] [--no-render] [--shape]
#   ... --loose      the beetle by itself, as it flies: beetle.json and beetle.png, which the game code draws
#
# The design: Skedar, but not a gun: a perch. A short claw of a grip carries a cradle of two long hooked talons, and between
# them sits the beetle, in full view. Everything is cut in flat facets, as from a block: the gun out of dark slate, engraved with
# rows of Skedar signs, traces and drilled discs as the Slayer is; the beetle out of stone, with a carapace like a cut diamond
# in two layers and a great pair of jaws. The light in both is violet; on the beetle it comes out from between the two layers.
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
import random
import gemini_model as kit
import gun_kit as gun
import shredder_model as sh
from gun_kit import bar, drawing, facet, facet_face, grip_ring, grow, hard, loft, ribbon
from mathutils import Matrix, Vector
from shredder_model import Gun, circle, make_object, rings, screws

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


# How a shard is cut, across (1 = outwards) and up: a broad flat outer face, and an edge on its inner side.
SLAB = ((1, 0.55), (0.25, 1), (-0.75, 0.55), (-1, 0), (-0.75, -0.55), (0.25, -1), (1, -0.55))
SPIKE = ((1, 0), (0, 1), (-1, 0), (0, -1))


def shard(points, cut=SPIKE, put=lambda p: p, side=1, up=(0, 1, 0)):
    """A claw of straight pieces, all flat faces and hard edges, through points (x, y, z, half wide, half tall). `up`: any direction
    that it never takes. Returns it and, for each piece, how to draw on it: flat(piece, k) = (the face between the points k and k + 1
    of `cut`, half its length, half its height)."""
    at = [Vector(p[:3]) for p in points]
    out, solid, outwards = [], [], []
    for i, p in enumerate(points):
        d = ((at[i] - at[i - 1]).normalized() if i else Vector()) + ((at[i + 1] - at[i]).normalized() if i < len(at) - 1 else Vector())
        d.normalize()
        across = Vector(up).cross(d).normalized() * side
        top = d.cross(across) * side
        ring = [at[i] + across * (a * p[3]) + top * (b * p[4]) for a, b in cut]
        out.append([put(tuple(q)) for q in ring])
        solid.append([Vector(q) for q in out[-1]])

    def flat(piece, k):
        near, far, n = solid[piece], solid[piece + 1], len(cut)
        a, b, c, d = near[(k + 1) % n], near[k], far[(k + 1) % n], far[k]     # upper and lower corner, here and at the next point
        middle, u = (a + b + c + d) / 4, ((c + d) - (a + b)).normalized()
        v = a - b + c - d
        v = (v - u * v.dot(u)).normalized()
        inside = sum((*near, *far), Vector()) / (2 * n)
        face = drawing(middle, u, v, middle - inside)
        face.at += face.n * max(0.0, *((p - middle).dot(face.n) * 0.8 for p in (a, b, c, d)))      # (its corners don't lie quite in one plane)
        return face, (c + d - a - b).length / 4, ((a - b).length + (c - d).length) / 4
    return hard(rings(out), 8), flat


# The Skedar signs, as they are cut into the Slayer's sides: strokes in a square of 1 by 1.
SIGNS = [[[(0.8, 0.9), (0.2, 0.5), (0.8, 0.1)]], [[(0.2, 0.9), (0.8, 0.5), (0.2, 0.1)]], [[(0.1, 0.2), (0.5, 0.8), (0.9, 0.2)]], [[(0.5, 0.1), (0.5, 0.9)]],
         [[(0.5, 0.95), (0.9, 0.5), (0.5, 0.05), (0.1, 0.5), (0.5, 0.95)]], [[(0.15, 0.9), (0.15, 0.1), (0.8, 0.1)]], [[(0.3, 0.1), (0.3, 0.9)], [(0.7, 0.1), (0.7, 0.9)]],
         [[(0.35, 0.5), (0.65, 0.5)]], [[(0.1, 0.1), (0.9, 0.9)], [(0.6, 0.1), (0.9, 0.4)]], [[(0.2, 0.9), (0.8, 0.9), (0.8, 0.1)], [(0.2, 0.4), (0.4, 0.4)]]]


def signs(g, part, face, u0, u1, v, size, seed, colour=None):
    """A line of signs from u0 to u1, standing on v, `size` high: cut into the metal, or alight (`colour`: the material)."""
    if not g.high: return
    dice = random.Random(seed)
    dark, bright = [], []
    u = u0
    while u + size * 0.8 <= u1:
        for stroke in dice.choice(SIGNS):
            path = [(u + x * size * 0.8, v + y * size) for x, y in stroke]
            dark += ribbon(path, size * 0.20)
            bright += ribbon([(x + size * 0.05, y - size * 0.10) for x, y in path], size * 0.12)
        u += size * (1.0 if dice.random() < 0.8 else 1.7)
    if colour:
        g.detail(part, 'gap', face.shapes, [grow(p, size * 0.05) for p in dark], 0.030)
        g.detail(part, colour, face.shapes, dark, 0.036)
        return
    g.detail(part, 'lip', face.shapes, bright, 0.030)
    g.detail(part, 'gap', face.shapes, dark, 0.036)


def discs(g, part, face, places, r=0.32, glass=False):
    """Drilled discs with a bright rim; `glass`: a light in each."""
    if not g.high: return
    for size, material, lift in ((1.35, 'lip', 0.030), (1.1, 'gap', 0.034)): g.detail(part, material, face.shapes, [circle(u, v, r * size, 10) for u, v in places], lift)
    if glass: g.detail(part, 'green', gun.glass, face, [circle(u, v, r * 0.85, 10) for u, v in places], 0.040)


# ---- The beetle ---------------------------------------------------------------------------------------------------------------
# One half of its shell: a diamond's half, cut in facets that meet in one high point. Points (x, y, z), round its edge from the
# middle line in front; then the high point. Two of them lie one on the other.
LOWER = [(0.06, 2.9, 1.7), (2.5, 2.35, 2.6), (4.5, 0.55, 0.3), (4.75, -0.35, -1.9), (2.75, -0.1, -5.6), (0.06, 0.35, -8.7), (0.06, 2.75, -3.2)]
LOWER_TOP = (2.35, 2.45, -1.7)
UPPER = [(0.32, 3.75, 0.7), (1.8, 3.5, 1.15), (3.3, 2.5, -0.8), (3.0, 2.15, -2.6), (1.45, 2.25, -4.9), (0.32, 2.35, -6.4), (0.32, 3.75, -2.6)]
UPPER_TOP = (1.55, 3.95, -1.5)


def gem(edge, top, thick, side, put, grown=0.0):
    """A plate of stone: facets from `top` down to `edge`, and a flat back `thick` under it. `grown`: larger by so much all round, and flat."""
    n = len(edge)
    cx, cz = sum(p[0] for p in edge) / n, sum(p[2] for p in edge) / n
    out = [grown / max(0.5, math.hypot(x - cx, z - cz)) for x, _, z in edge]
    rim = [(max(0.06, x + (x - cx) * k), y, z + (z - cz) * k) for (x, y, z), k in zip(edge, out)]
    lower = [(cx + (x - cx) * 0.93, y - thick, cz + (z - cz) * 0.93) for x, y, z in rim]
    verts = [put((side * x, y, z)) for x, y, z in (*rim, *lower, top, (cx, sum(p[1] for p in lower) / n, cz))]
    faces = [f for i in range(n) for j in [(i + 1) % n] for f in ((i, j, 2 * n), (i, j, n + j, n + i), (n + i, n + j, 2 * n + 1))]
    return hard(make_object(verts, faces), 6)


def across_facet(a, b, c, side, put, mirror=False):
    """The facet through the points a, b (its lower edge) and c, to draw on from the middle of a-b."""
    a, b, c = (Vector(put((side * p[0], p[1], p[2]))) for p in (a, b, c))
    u = (b - a).normalized()
    v = (c - a) - u * (c - a).dot(u)
    out = u.cross(v)
    if out.dot(Vector(put((0, 1, 0))) - Vector(put((0, 0, 0)))) < 0: out = -out
    return drawing((a + b) / 2, u, v, out)


def wing_case(g, part, put, side):
    """One of the two halves of its shell: two layers of stone, with light between them."""
    g.add(part, 'stone', gem(LOWER, LOWER_TOP, 0.45, side, put), 0)
    g.add(part, 'stone', gem(UPPER, UPPER_TOP, 0.55, side, put), 0)
    if not g.high: return
    # The light under the upper layer: a plate a little larger, that shows as a line round it.
    glow = [(x, y - 0.42, z) for x, y, z in UPPER]
    g.pieces.append((part, 'hot', gem(glow, (UPPER_TOP[0], UPPER_TOP[1] - 0.7, UPPER_TOP[2]), 0.10, side, put, 0.13)))
    # Signs cut into the outer facets of both layers.
    face = across_facet(LOWER[2], LOWER[3], LOWER_TOP, side, put)
    signs(g, part, face, -0.9, 0.95, 0.30, 0.62, 3)
    face = across_facet(LOWER[3], LOWER[4], LOWER_TOP, side, put)
    signs(g, part, face, -1.7, 1.5, 0.30, 0.62, 5)
    face = across_facet(UPPER[3], UPPER[4], UPPER_TOP, side, put)
    gun.lines(g, part, face, [[(-0.9, 0.30), (0.9, 0.30), (0.3, 1.0)]], 0.12)
    face = across_facet(UPPER[2], UPPER[3], UPPER_TOP, side, put)
    gun.lines(g, part, face, [[(-0.55, 0.35), (0.55, 0.35)], [(-0.35, 0.75), (0.35, 0.75)]], 0.12)


def beetle(g, body, left, right, put):
    """The beetle in three parts, about its own middle. `put`: from its places to the model's."""
    for part, side in ((left, 1), (right, -1)): wing_case(g, part, put, side)

    # What the wing cases cover: the body, with bands of light across it, which show when they are open, and in the thin gap
    # between the two.
    #        z    half wide, top, its shoulder, low
    under = [(-7.4, 0.35, 0.55, 0.2, -0.3), (-5.0, 1.75, 1.35, 0.4, -1.0), (-1.8, 3.1, 2.15, 0.2, -1.5), (1.4, 2.6, 2.1, 0.5, -1.4), (3.0, 2.1, 1.7, 0.5, -1.1)]
    cuts = [[(0, top, z), (w * 0.62, top - 0.35, z), (w, y, z), (w * 0.6, low, z), (-w * 0.6, low, z), (-w, y, z), (-w * 0.62, top - 0.35, z)] for z, w, top, y, low in under]
    g.add(body, 'belly', hard(rings([[put(p) for p in c] for c in cuts]), 8), 0)
    if g.high:
        for z in (-5.2, -3.8, -2.4, -1.0, 0.4):
            a, b = next((a, b) for a, b in zip(cuts, cuts[1:]) if a[0][2] <= z <= b[0][2])
            at = lambda i, q: tuple(Vector(a[i]).lerp(Vector(b[i]), (q - a[0][2]) / (b[0][2] - a[0][2])) + Vector((0, 0.05, 0)))
            strip = [put(at(i, z + e - 0.35 * abs(k - 2) * 0.5)) for e in (-0.16, 0.16) for k, i in enumerate((5, 6, 0, 1, 2))]
            g.pieces.append((body, 'hot', outward(make_object(strip, [(i, i + 1, 6 + i, 5 + i) for i in range(4)]), put)))
        seam = [put((e, 0.05 + (cuts[1][0][1] + (cuts[2][0][1] - cuts[1][0][1]) * min(1.0, i / 10)), -5.0 + 6.2 * i / 20)) for i in range(21) for e in (-0.09, 0.09)]
        g.pieces.append((body, 'hot', outward(make_object(seam, [(2 * i, 2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(20)]), put)))

    # The shield behind its head: a wedge of stone whose corners point back over the shell, and a smaller one on it.
    def wedge(sections, material):
        rows = [[(0, top, z), (w * 0.55, top - 0.25, z - 0.1), (w, y, z - sweep), (w * 0.75, low, z), (-w * 0.75, low, z), (-w, y, z - sweep), (-w * 0.55, top - 0.25, z - 0.1)]
                for z, w, top, y, low, sweep in sections]
        g.add(body, material, hard(rings([[put(p) for p in r] for r in rows]), 8), 0)
    wedge([(1.5, 3.0, 2.7, 1.5, -0.8, 1.0), (2.3, 3.75, 3.35, 1.1, -0.9, 1.5), (4.0, 3.1, 2.55, 0.8, -0.8, 0.6), (4.9, 2.1, 1.45, 0.5, -0.6, 0.0)], 'stone')
    wedge([(1.55, 1.2, 3.45, 3.1, 2.0, 0.0), (2.3, 2.0, 3.85, 3.2, 2.0, 0.6), (4.1, 0.9, 2.95, 2.6, 1.6, 0.0)], 'plate')
    # The head: low and broad, with an eye on each corner.
    wedge([(4.3, 1.9, 1.3, 0.5, -0.7, 0.0), (5.4, 2.35, 1.25, 0.35, -0.75, 0.2), (6.5, 1.75, 0.65, 0.2, -0.6, 0.0)], 'plate')
    for s in (1, -1):
        eye = [(1.55, 1.12, 4.9), (2.55, 0.62, 5.0), (2.45, 0.42, 6.1), (1.55, 0.86, 6.15)]
        g.add(body, 'hot', hard(rings([[put((s * x, y + e, z)) for x, y, z in eye] for e in (-0.35, 0.16)]), 8), 0)
        # The jaws, as long as its head and shield together: out, then ahead side by side, with a tooth and a hook.
        jaw = [(1.25, 0.0, 5.4, 0.80, 0.75), (2.6, 0.05, 7.2, 0.92, 0.90), (2.85, 0.25, 9.8, 0.74, 0.78), (2.15, 0.5, 11.9, 0.54, 0.56), (0.7, 0.7, 13.3, 0.03, 0.03)]
        o, flat = shard([(s * x, *q) for x, *q in jaw], SLAB, put, s)
        g.add(body, 'stone', o, 0)
        for face, long, tall in (flat(1, 6), flat(2, 6)): gun.neon(g, body, face, [(-long * 0.75, 0.0), (long * 0.75, 0.0)], 'hot', 0.13, 0.15)
        for z, x, y in ((8.2, 2.3, 0.1), (10.1, 2.4, 0.3)):
            g.add(body, 'stone', shard([(s * x, y, z, 0.42, 0.42), (s * (x - 1.25), y + 0.12, z + 0.75, 0.03, 0.03)], SPIKE, put, s)[0], 0)
        # Its legs: from under the shell out, over a knee and down.
        for z, out, ahead, toe in ((3.0, 4.9, 2.4, 0.4), (-0.6, 5.5, 0.2, -0.6), (-3.6, 4.6, -2.6, -1.6)):
            knee = (s * out, 0.75, z + ahead * 0.55)
            g.add(body, 'plate', shard([(s * 2.0, -0.75, z, 0.45, 0.50), (*knee, 0.38, 0.44)], SPIKE, put, s)[0], 0)
            g.add(body, 'plate', shard([(s * (out - 0.35), 0.95, z + ahead * 0.50, 0.10, 0.12), (s * (out + 0.15), 0.35, z + ahead * 0.66, 0.36, 0.42), (s * (out + 0.1), -2.55, z + ahead + toe, 0.03, 0.03)], SPIKE, put, s)[0], 0)


def outward(obj, put):
    """A strip on the beetle's back: its faces up, or they bake black."""
    up = gun.to_blender(Vector(put((0, 1, 0))) - Vector(put((0, 0, 0))))
    turned = sum(p.normal.dot(up) for p in obj.data.polygons) < 0
    if turned: obj.data.flip_normals()
    return obj


# ---- The perch ------------------------------------------------------------------------------------------------------------------
#          z     half wide, low, high, cut, lean
PALM = [(-11.8, 0.35, 3.2, 4.3, 0.12, -0.6), (-9.4, 1.45, 1.9, 4.7, 0.55, -0.7), (-5.0, 2.45, 0.6, 4.7, 1.0, -0.4), (0.6, 2.75, 0.3, 4.1, 1.15, 0.0),
        (4.6, 1.9, 0.8, 2.9, 0.7, 0.4)]
TONGUE = [(3.4, 1.55, 0.9, 2.5, 0.5, 0.0), (9.0, 1.15, 1.0, 2.35, 0.45, 0.0), (14.0, 0.85, 1.5, 2.6, 0.35, 0.0), (17.2, 0.25, 2.5, 3.1, 0.12, 0.0)]


def horn(s):
    """The talon on side s: five straight pieces from the palm round the beetle to its point in front."""
    return [(s * 1.9, 2.5, 0.2, 0.9, 1.7), (s * 5.3, 3.0, 3.6, 1.0, 2.5), (s * 7.1, 4.2, 9.4, 0.95, 2.35), (s * 6.7, 5.9, 15.6, 0.75, 1.75), (s * 5.1, 7.0, 20.4, 0.48, 1.0), (s * 2.7, 7.2, 24.0, 0.04, 0.05)]


def build(high):
    g = Gun(high)
    # The palm, where the grip meets the talons.
    g.add('palm', 'slate', hard(loft(*PALM), 8), 0)
    for s in (1, -1):
        for a, b, u0, u1, seed in ((PALM[2], PALM[3], -4.6, 0.3, 41), (PALM[1], PALM[2], -8.6, -5.3, 42)): signs(g, 'palm', gun.corner(s, a, b), u0, u1, 0.42 if seed == 41 else 0.32, 0.72 if seed == 41 else 0.6, seed)
    # Three scales along its back, each over the next: arrow heads, cut to an edge along their middle.
    for z, w, h in ((-7.4, 1.6, 0.9), (-3.8, 1.9, 1.0), (0.0, 2.05, 1.0)):
        y = 4.6 if z < -1 else 4.1
        rows = [[(0, y + h * 1.05, z - 3.6), (0.10, y + h * 0.8, z - 3.55), (0.10, y - 0.5, z - 3.3), (-0.10, y - 0.5, z - 3.3), (-0.10, y + h * 0.8, z - 3.55)],
                [(0, y + h, z - 0.6), (w, y + 0.05, z - 1.3), (w * 0.9, y - 0.75, z - 1.2), (-w * 0.9, y - 0.75, z - 1.2), (-w, y + 0.05, z - 1.3)],
                [(0, y + 0.05, z + 2.8), (w * 0.62, y - 0.35, z + 2.2), (w * 0.5, y - 0.9, z + 2.2), (-w * 0.5, y - 0.9, z + 2.2), (-w * 0.62, y - 0.35, z + 2.2)]]
        g.add('scales', 'plate', hard(rings(rows), 8), 0)
        for s in (1, -1):       # a chevron on each half
            a, b, c = ((s * p[0], p[1], p[2]) for p in (rows[1][1], rows[0][0], rows[1][0]))
            face = across_facet(a, b, c, 1, lambda p: p)
            way = 1 if face.u.z < 0 else -1     # (towards the rear tip)
            gun.lines(g, 'scales', face, [[(-1.15 * way, 0.34), (1.0 * way, 0.34)], [(-1.05 * way, 0.68), (0.35 * way, 0.68)]], 0.15)
    for s in (1, -1):
        # A plate over its side, let in above the hand, with the Slayer's rows of signs, one of them alight.
        outline = [(3.0, 2.7), (1.4, 3.9), (-7.4, 4.1), (-9.4, 3.3), (-5.6, 1.35), (1.2, 0.95)]
        g.add('plates', 'slate', facet(s, outline, 2.0, 3.2, 0.86, (0.1, 0.0)), 0)
        face = facet_face(outline, 0.86, (0.1, 0.0))
        side = gun.on_side(s, 3.2)
        gun.border(g, 'plates', side, face, 0.24, 0.12)
        for row, (u0, u1) in enumerate(((-6.4, 0.6), (-5.6, 1.6), (-4.8, 0.9))):
            signs(g, 'plates', side, u0, u1, 3.08 - row * 0.76, 0.62, 11 + row, 'hot' if row == 1 else None)
        discs(g, 'plates', side, [(1.75, 2.05), (1.25, 1.45)], 0.20, True)
        # Its upper edge, the broadest face that its owner sees.
        edge = across_facet(*((x * s, y, z) for x, (z, y) in ((3.2, face[1]), (3.2, face[2]), (2.0, outline[2]))), 1, lambda p: p)
        signs(g, 'plates', edge, -3.5, 3.5, 0.26, 0.80, 15)

        # The talon. On its outer faces: signs near the palm, a panel of violet glass, then traces that run to the point.
        o, flat = shard(horn(s), SLAB, side=s)
        g.add('talons', 'slate', o, 0)
        for k in (0, 1, 2):
            face, long, tall = flat(k, 6)
            if k == 1:
                gun.lines(g, 'talons', face, [[(-long * 0.92, e * (tall - 0.20)), (long * 0.92, e * (tall - 0.20))] for e in (1, -1)], 0.13)
                for row in range(2): signs(g, 'talons', face, -long * 0.88, long * (0.62 if row else 0.88), tall - 1.30 - row * 1.05, 0.86, 21 + row)
                discs(g, 'talons', face, [(long * 0.78, -0.50)], 0.30, True)
            elif k == 2:
                pane = [(-long * 0.86, -tall * 0.60), (long * 0.10, -tall * 0.46), (long * 0.30, tall * 0.46), (-long * 0.86, tall * 0.60)]
                if g.high: gun.inlay(g, 'talons', face, pane, 4, 0.12, 0.24, 0.07)
                gun.lines(g, 'talons', face, [[(long * 0.38, 0.42), (long * 0.62, 0.42), (long * 0.72, 0.16), (long * 0.95, 0.16)], [(long * 0.30, -0.30), (long * 0.62, -0.30), (long * 0.72, -0.14), (long * 0.95, -0.14)]], 0.13)
            else:
                for row in range(2): signs(g, 'talons', face, -long * 0.80, long * 0.80, tall - 1.05 - row * 1.02, 0.80, 51 + row)
                discs(g, 'talons', face, [(-long * 0.35, 0.42 - tall), (0.0, 0.42 - tall), (long * 0.35, 0.42 - tall)], 0.17)
        face, long, tall = flat(3, 6)
        gun.lines(g, 'talons', face, [[(-long * 0.95, 0.16), (long * 0.55, 0.10)], [(-long * 0.95, -0.14), (long * 0.20, -0.10)]], 0.13)
        # And on top, which its owner sees: signs on the outer slope, a trace on the inner one.
        for k in (0, 1, 2):
            face, long, tall = flat(k, 0)
            signs(g, 'talons', face, -long * (0.85 if k else 0.45), long * (0.45 if k == 2 else 0.85), -min(0.36, tall * 0.62), min(0.72, tall * 1.24), 31 + k)
            face, long, tall = flat(k, 1)
            gun.lines(g, 'talons', face, [[(-long * 0.9, 0.12), (-long * 0.1, 0.12), (long * 0.1, -0.12), (long * 0.9, -0.12)]], 0.13)
        # A vein of light along its inner edge, that shines on the beetle.
        if high:
            path = horn(s)
            for a, b in zip(path[1:4], path[2:5]):
                rows = []
                for t in (0.06, 0.94):
                    x, y, z, w, h = (p + (q - p) * t for p, q in zip(a, b))
                    rows.append([(x - s * (w * 0.93 + e), y + v, z) for e, v in ((0.13, 0.0), (0.0, 0.17), (0.0, -0.17))])
                g.pieces.append(('talons', 'hot', rings(rows)))
                for t in (0.2, 0.5, 0.8):
                    x, y, z, w, h = (p + (q - p) * t for p, q in zip(a, b))
                    g.__dict__.setdefault('neons', {}).setdefault('hot', []).append(((x - s * (w + 0.7), y + 0.2, z), 0.35))
        # Its barbs, that point back.
        for i, t, long in ((1, 0.75, 4.6), (2, 0.85, 3.8)):
            x, y, z, w, h = (p + (q - p) * t for p, q in zip(horn(s)[i], horn(s)[i + 1]))
            g.add('talons', 'slate', shard([(x, y + 0.3, z + 1.4, w * 0.7, h * 0.55), (x + s * 1.5, y + 1.2, z - 0.4, w * 0.62, h * 0.42), (x + s * 2.1, y + 2.4, z + 1.2 - long, 0.03, 0.03)], SPIKE, side=s)[0], 0)

    # The tongue that the beetle stands on. With the beetle gone its light shows.
    g.add('tongue', 'plate', hard(loft(*TONGUE), 8), 0)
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
    g.add('heel', 'slate', hard(rings([grip_ring(q, h, d, w, 0.34) for h, q, d, w in heel][::-1]), 8), 0)
    g.add('heel', 'steel', shard([(0, -12.6, -10.2, 0.75, 0.70), (0, -12.8, -11.9, 0.55, 0.50), (0, -11.4, -13.8, 0.04, 0.04)])[0], 0)
    # The guard: a claw in front of the finger; and the trigger.
    g.add('guard', 'slate', shard([(0, 1.3, 5.6, 0.62, 0.62), (0, -1.6, 6.5, 0.55, 0.52), (0, -3.7, 4.4, 0.42, 0.40), (0, -4.2, 1.4, 0.05, 0.05)], up=(0, 0.5, 1))[0], 0)
    g.add('guard', 'steel', bar([(1.2, 0.9, 1.0, 0.0), (1.7, -0.9, 1.0, 0.1), (2.3, -2.1, 0.9, 0.4)], 0.40, 0.34), 0.05)

    beetle(g, 'beetle', 'case_l', 'case_r', seated)
    return g


JOINTS = {'beetle': 'g0_bone37', 'case_l': 'g0_bone34', 'case_r': 'g0_bone38'}       # all other parts: g0_bone33
SHINE = {'palm': 22, 'plates': 24, 'talons': 26, 'collars': 14, 'scales': 18, 'tongue': 12, 'heel': 12, 'guard': 10, 'beetle': 24, 'case_l': 34, 'case_r': 34}
DETAIL = {'palm': 0.9, 'plates': 1.0, 'talons': 0.95, 'collars': 0.8, 'scales': 1.0, 'tongue': 1.0, 'grip': 0.45, 'heel': 0.5, 'guard': 0.5, 'beetle': 1.0, 'case_l': 1.5, 'case_r': 1.5}
VIOLET, PALE = (0.50, 0.045, 1.0), (0.86, 0.66, 1.0)


def sleek(name, colour, bright, edges, rough, slope, glare=0.8, every=1.0, round_=0.10, metal=1.0):
    """New, polished metal without a scratch, with reflections that slant over its flat faces: each one starts sharp and
    fades out, as a lamp's does on a car. (A flat face mirrors only one spot of the room, and would bake as one plain tone.)
    `slope`: how they lie (across, up, along); `every`: how close together."""
    n = sh.Nodes(name)
    soft = n('Bevel', {'Radius': round_}, samples=12)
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
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': rough, 'Metallic': metal, 'Normal': soft}))


def stone(name, colour, light, edges, rough=0.62):
    """Cut stone: dark, grained and flecked, paler where it was chipped along its edges. Not metal: it mirrors nothing, so every
    facet keeps one tone of its own."""
    n = sh.Nodes(name)
    pos, edge, dirt, broad, fine, streaks = sh.wear(n, 0.16)
    grain = n('TexNoise', {'Vector': pos, 'Scale': 9.0, 'Detail': 6.0, 'Roughness': 0.8})
    c = n.mix(n.ramp(broad, 0.36, 0.66), colour, light)
    c = n.mix(n.math('MULTIPLY', n.ramp(grain, 0.40, 0.70), 0.45), c, tuple(v * 1.9 for v in light))
    c = n.mix(n.math('MULTIPLY', n.ramp(fine, 0.60, 0.40), 0.40), c, tuple(v * 0.45 for v in colour))
    # Each facet its own tone, more than the lamps give: by the way it faces (up, outwards, ahead).
    faces = lambda k: n('SeparateXYZ', {'Vector': n('NewGeometry', out=1)}, out=k)
    facing = n.math('ADD', n.math('MULTIPLY', faces(2), 0.95), n.math('ADD', n.math('MULTIPLY', n.math('ABSOLUTE', faces(0)), -0.55), n.math('MULTIPLY', faces(1), -0.75)))
    c = n.mix(n.math('MULTIPLY', n.ramp(facing, 0.75, -0.10), 0.85), c, tuple(v * 0.22 for v in colour))
    c = n.mix(n.math('MULTIPLY', n.ramp(facing, 0.70, 1.15), 0.50), c, tuple(v * 1.8 for v in light))
    c = n.mix(n.math('MULTIPLY', edge, 0.85), c, edges)
    c = n.mix(n.math('MULTIPLY', dirt, 0.65), c, tuple(v * 0.15 for v in colour))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': rough, 'Metallic': 0.0}))


def violet_glass(name):
    """The panes: deep violet at the rim, brighter where the light gathers (gun_kit.py skedar_green, in this gun's colour)."""
    n = sh.Nodes(name)
    parts = n.tree.nodes.new('ShaderNodeSeparateColor')
    n.tree.links.new(n('Attribute', attribute_name='glass'), parts.inputs[0])
    cloud = n('TexNoise', {'Vector': n('NewGeometry'), 'Scale': 0.9, 'Detail': 5.0, 'Roughness': 0.65})
    gather = n.math('ADD', n.math('MULTIPLY', parts.outputs[1], 0.5), n.math('MULTIPLY', n.math('SUBTRACT', cloud, 0.5), 0.9))
    t = n.math('MULTIPLY', parts.outputs[0], n.math('ADD', gather, 0.45), clamp=True)
    c = n.mix(n.ramp(t, 0.0, 0.45), (0.010, 0.002, 0.026), (0.105, 0.012, 0.260))
    c = n.mix(n.ramp(t, 0.40, 1.0), c, (0.42, 0.10, 0.95))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def materials():
    return {'slate': sleek('slate', (0.021, 0.032, 0.040), (0.070, 0.098, 0.115), (0.34, 0.42, 0.47), 0.32, (0.9, 0.5, 1.0), 0.70, 0.055, metal=0.45),
            'plate': sleek('plate', (0.017, 0.016, 0.023), (0.078, 0.076, 0.100), (0.42, 0.42, 0.52), 0.28, (0.9, 0.5, 1.0), 0.60, 0.11, metal=0.6),
            'steel': gun.clean('steel', (0.085, 0.095, 0.105), 0.17, (0.66, 0.74, 0.80)),
            'stone': stone('stone', (0.040, 0.036, 0.050), (0.085, 0.078, 0.100), (0.40, 0.37, 0.45)),
            'green': violet_glass('green'), 'lip': sh.flat('lip', (0.20, 0.26, 0.30)),
            'belly': gun.clean('belly', (0.020, 0.010, 0.030), 0.25, (0.20, 0.12, 0.30)),
            'gap': sh.flat('gap', (0.003, 0.003, 0.004)), 'rubber': sh.rubber(),
            'hot': gun.shine_of('hot', VIOLET), 'hot_core': gun.shine_of('hot_core', PALE)}


gun.SHAPE_COLOURS.update({'slate': (0.05, 0.065, 0.075), 'plate': (0.085, 0.085, 0.10), 'steel': (0.36, 0.39, 0.42), 'stone': (0.20, 0.19, 0.23), 'green': (0.25, 0.04, 0.5), 'lip': (0.2, 0.2, 0.2), 'gap': (0.01, 0.01, 0.01), 'belly': (0.05, 0.02, 0.08),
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
        # Third person: the middle of the grip is where the Mauler's is in others' hands. (The Mauler itself is also tilted 24.7
        # degrees there; with that the cradle points at the ceiling.)
        gun.make('beetle', build, materials, 'tex_0F9F', JOINTS, SHINE, DETAIL, 0.0, 10.0, (12.4, -14.0, -19.3), 0.6, fine=True, eye=EYE,
                 lamps={'hot': (VIOLET, 9.0)})
