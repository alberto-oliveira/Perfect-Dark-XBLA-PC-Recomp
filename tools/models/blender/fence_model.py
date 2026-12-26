# The Thunder Fence's gun, made from scratch in Blender (headless). make_fence.py runs this.
#
#   blender --background --factory-startup --python fence_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a compact launcher in black gunmetal and brushed steel, in the line of the Devastator, the
# K7 and the Shotgun. Two long rails run forward from a low, faceted housing, held by steel clamps, and
# an arc burns between their tips. On its left lies a flat magazine with three mines in a row, each one
# with its blue lamp up: a shot takes the front one, and the next slides into its place.
# The arc and the mines' lamps are lit by the game code (src/main.cpp, "The Thunder Fence's gun").
#
# How it is made: with gun_kit.py's steps. The Devastator's skeleton animates it:
#   joint 33           the gun's body
#   joint 35           its front end: the rails' last third (the Devastator's barrel)
#   joint 37           the magazine in the gun, joint 38: its mines, each one a part of its own that the
#                      game hides when it is spent (the last one first)
#   joint 39           the full magazine that the left hand brings in a reload, SPARE further left
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import clean_metal, light, revolve
from gun_kit import facet, grip_ring, lines, loft
from shredder_model import Gun, circle, rect, rings, screws

AXIS = 2.6                       # the rails' height
RAIL = 3.0                       # how far each rail's middle is from the gun's
MAG = (9.6, 0.4)                 # the magazine's middle across, and its floor
MINES = (-9.2, -3.4, 2.4)        # where its mines lie, the last one goes first: pd_fence.h kMinesAt
SPARE = 24.3                     # how much further left the one in the hand is

sh.LETTERS.update({
    'T': [[(0, 6), (4, 6), (4, 5), (0, 5)], [(1.5, 4.7), (2.5, 4.7), (2.5, 0), (1.5, 0)]],
    'F': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1.3, 6), (4, 6), (4, 5), (1.3, 5)], [(1.3, 3.6), (3.4, 3.6), (3.4, 2.7), (1.3, 2.7)]],
    '3': [[(0, 6), (3, 6), (4, 5), (4, 3.4), (3, 3.4), (3, 5), (0, 5)], [(1, 3.4), (3.4, 3.1), (4, 2.6), (4, 1), (3, 1), (3, 2.6), (1, 2.6)], [(0, 0), (3, 0), (4, 0.8), (0, 0.8)]],
})


def rail(z, s, wide, low, high, cut):
    """A cut through one rail: flat inside, faceted outside."""
    x = lambda out: s * (RAIL + out * wide)
    return [(x(-1), low + cut * 0.4, z), (x(-1), high - cut * 0.4, z), (x(-0.5), high, z), (x(0.35), high, z), (x(1), high - cut, z), (x(1), low + cut, z), (x(0.35), low, z), (x(-0.5), low, z)]


def rails(g, part, sections):
    for s in (1, -1): g.add(part, 'gunmetal', gun.hard(rings([rail(z, s, *c) for z, *c in sections]), 30), 0.12)


def mine(g, part, dx, z):
    """A mine in the magazine: a steel puck with a black band, its antenna folded in its lid."""
    r = lambda h, l: h if g.high else l
    at = (MAG[0] + dx, MAG[1], z)
    g.add(part, 'gunmetal', revolve([(0.1, 2.0), (0.4, 2.45), (1.2, 2.45), (1.5, 2.2)], r(48, 12), at, 'y'), 0.07)
    g.add(part, 'alloy', revolve([(1.4, 2.25), (1.7, 2.2), (2.1, 1.65), (2.2, 1.1), (2.1, 0.4)], r(48, 12), at, 'y'), 0.06)
    f = gun.drawing((at[0], at[1] + 2.16, z), (1, 0, 0), (0, 0, 1), (0, 1, 0))
    gun.lamp(g, part, f, [circle(0, 0, 0.72, 24)], 0.06, 0.18)
    if not g.high: return
    for k in range(3):       # its three feet, folded
        a = math.radians(90 + k * 120)
        c, s = math.cos(a), math.sin(a)
        f2 = gun.drawing((at[0], at[1] + 1.93, z), (1, 0, 0), (0, 0, 1), (0, 1, 0))
        g.detail(part, 'gap', f2.shapes, [[(c * a0 - s * b, s * a0 + c * b) for a0, b in ((1.2, -0.28), (2.1, -0.28), (2.1, 0.28), (1.2, 0.28))]], 0.02)


def magazine(g, part, dx):
    """The tray: a black frame with a steel lip, three wells, a spring block behind the last mine."""
    x, y = MAG[0] + dx, MAG[1]
    z0, z1 = MINES[0] - 3.4, MINES[2] + 3.4
    g.add(part, 'gunmetal', rings([[(x + w, h, z) for w, h in ((3.2, y - 0.2), (2.5, y - 1.3), (-2.9, y - 1.3), (-3.3, y - 0.2), (-3.3, y + 0.1), (3.2, y + 0.1))] for z in (z0, z1)]), 0.12)
    for w0, w1 in ((2.65, 3.45), (-3.3, -2.65)):
        g.add(part, 'alloy', rings([[(x + w, h, z) for w, h in ((w0, y), (w0, y + 0.95), (w1 - 0.25 * (1 if w1 > 0 else 0), y + 0.95), (w1, y + 0.6), (w1, y - 0.7), (w0, y - 0.7))] for z in (z0 + 0.4, z1 - 0.2)]), 0.10)
    g.add(part, 'alloy', rings([[(x + w, h, z) for w, h in ((3.4, y - 1.0), (3.4, y + 0.7), (3.0, y + 1.1), (-3.0, y + 1.1), (-3.3, y + 0.8), (-3.3, y - 1.0))] for z in (z0 - 1.3, z0 + 0.7)]), 0.14)
    f = gun.on_side(1, x + 3.45)
    if g.high:
        g.detail(part, 'white', f.shapes, [[(MINES[0] - 1.2 + 3.0 - u, y - 0.42 + v) for u, v in stroke] for stroke in sh.lettering('TF-3', 0, 0, 0.8)], 0.03)
        g.detail(part, 'gap', f.shapes, [rect(z, z + 0.35, y - 0.4, y + 0.35) for z in (-3.6, -2.9, -2.2)], 0.03)
        g.detail(part, 'white', f.shapes, [[(1.0, y - 0.35), (1.9, y), (1.0, y + 0.35)], [(2.3, y - 0.35), (3.2, y), (2.3, y + 0.35)]], 0.03)
    f = gun.on_top(y + 0.1)
    for z in MINES: g.detail(part, 'gap', f.shapes, [circle(z, x - 0.05, 2.6, 40)], 0.02)
    f = gun.on_top(y + 1.1)
    screws(g, part, f, [(z0 - 0.3, x + 2.2), (z0 - 0.3, x - 2.2)], 0.24)
    g.detail(part, 'gap', f.shapes, [rect(z0 - 0.75 + k * 0.45, z0 - 0.55 + k * 0.45, x - 1.4, x + 1.4) for k in range(3)], 0.02)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The frame: a dark spine that carries everything.
    frame = [(-24.0, 2.2, -3.6, 1.6, 0.8), (-21.0, 3.0, -4.8, 2.2, 1.1), (-6.0, 3.2, -5.2, 2.2, 1.2), (8.0, 3.0, -5.0, 1.6, 1.1), (13.0, 2.2, -3.8, 0.8, 0.8)]
    g.add('frame', 'gunmetal', loft(*frame), 0.14)
    for z in (-15.6, -5.0, 6.4): g.detail('frame', 'gap', gun.seam, frame, z)

    # The housing: a low wedge of brushed steel over it, faceted, cut open along its top.
    cover = [(-25.6, 2.5, -0.9, 3.4, 0.6), (-23.8, 3.4, -1.3, 5.5, 1.1), (-13.0, 3.7, -1.3, 6.2, 1.5), (-1.0, 3.5, -1.0, 5.7, 1.5), (6.8, 2.6, -0.4, 4.4, 1.1)]
    g.add('cover', 'alloy', gun.hard(loft(*cover), 25), 0.16)
    for z in (-19.6, -8.4, 1.8): g.detail('cover', 'gap', gun.seam, cover, z, 0.16)
    # Two armour ridges along its top, and a sight between them at the back.
    for s in (1, -1):
        ridge = [(-24.2, 5.0, 0.05), (-21.6, 5.65, 1.3), (-13.0, 6.2, 1.6), (-3.0, 5.8, 1.3), (3.6, 5.05, 0.05)]
        g.add('cover', 'alloy', gun.hard(rings([[(s * x, y + dy, z) for x, dy in ((1.45, -0.5), (2.7, -0.9), (2.6, h * 0.45), (2.05, h), (1.55, h * 0.9))] for z, y, h in ridge]), 25), 0.10)
        f = gun.drawing((s * 2.62, 0, 0), (0, 0, 1), (0, 1, 0), (s, 0.25, 0))
        g.detail('cover', 'gap', f.shapes, [rect(-19.6 + k * 0.9, -19.2 + k * 0.9, 5.9, 6.35) for k in range(4)] + [rect(-7.0 + k * 0.9, -6.6 + k * 0.9, 6.05, 6.45) for k in range(3)], 0.03)
    # On its top: a black panel with the arc coils' light under a grille, and an ammo marking.
    for a, b in ((cover[2], cover[3]),):
        f = gun.crown(a, b)
        g.detail('cover', 'black', f.raised, [[(-12.6, -1.3), (-11.8, -1.75), (-2.4, -1.65), (-1.6, -1.1), (-1.6, 1.1), (-2.4, 1.65), (-11.8, 1.75), (-12.6, 1.3)]], 0.12)
        gun.lamp(g, 'cover', f, [rect(-11.6 + k * 1.6, -10.6 + k * 1.6, -1.05, 1.05) for k in range(6)], 0.16, 0.12)
        g.detail('cover', 'gunmetal', f.raised, [rect(-12.0, -2.0, -0.16, 0.16)], 0.30)
    f = gun.crown(cover[1], cover[2])
    g.detail('cover', 'black', f.shapes, [[(-21.6, -0.95), (-14.4, -1.35), (-14.4, 1.35), (-21.6, 0.95)]], 0.02)
    g.detail('cover', 'white', f.shapes, [[(-17.2 + v * 1.0, 1.05 - u) for u, v in stroke] for stroke in sh.lettering('TF-3', 0, 0, 1.0)] if high else [], 0.04)
    g.detail('cover', 'white', f.shapes, [rect(-20.8 + k * 0.5, -20.55 + k * 0.5, -0.6, 0.6) for k in range(4)], 0.04)
    for s in (1, -1):
        for a, b in ((cover[1], cover[2]), (cover[2], cover[3])):
            f = gun.corner(s, a, b)
            top = a[4] * 1.3
            lines(g, 'cover', f, [[(a[0] + 1.6, top * 0.28), (b[0] - 1.4, top * 0.28)]], 0.14)
        f = gun.flank(s, cover[2], cover[3])
        g.detail('cover', 'black', f.shapes, [[(-12.0, 0.2), (-11.0, 3.4), (-2.6, 3.0), (-2.0, 0.2)]], 0.02)
        g.detail('cover', 'gunmetal', f.raised, [[(-10.6 + k * 1.25, 0.7), (-10.0 + k * 1.25, 2.8), (-9.4 + k * 1.25, 2.8), (-10.0 + k * 1.25, 0.7)] for k in range(6)], 0.22)
        f = gun.flank(s, cover[1], cover[2])
        lines(g, 'cover', f, [[(-21.8, 0.4), (-18.6, 0.4), (-17.4, 1.8), (-13.6, 1.8)]], 0.16)
        gun.lamp(g, 'cover', f, [rect(-16.6, -14.2, -0.2, 0.3)], 0.05)
        screws(g, 'cover', f, [(-21.4, 2.2), (-14.2, 3.6)], 0.26)
    # The back: a dark cap with a lamp.
    f = gun.drawing((0, 1.9, -25.4), (1, 0, 0), (0, 1, 0), (0, 0, -1))
    gun.lamp(g, 'cover', f, [rect(-0.7, 0.7, -0.35, 0.35)])

    # The rails: black steel on both sides of a dark bed, blue light along their inner sides.
    rails(g, 'rails', [(2.0, 1.6, AXIS - 2.0, AXIS + 2.0, 0.9), (10.0, 1.55, AXIS - 2.1, AXIS + 2.0, 0.9), (27.4, 1.35, AXIS - 1.8, AXIS + 1.7, 0.8)])
    g.add('rails', 'gunmetal', rings([[(w, y, z) for w, y in ((RAIL - 0.8, AXIS - 1.0), (-RAIL + 0.8, AXIS - 1.0), (-RAIL + 0.8, AXIS - 1.9), (RAIL - 0.8, AXIS - 1.9))] for z in (4.0, 27.0)]), 0.06)
    f = gun.on_top(AXIS - 1.0)
    gun.lamp(g, 'rails', f, [rect(7.2 + k * 2.05, 8.7 + k * 2.05, -0.55, 0.55) for k in range(9)], 0.05, 0.16)
    for s in (1, -1):
        f = gun.between((s * (RAIL + 1.55), 0, 10.0), (s * (RAIL + 1.35), 0, 27.4), (0, 1, 0), (s, 0, 0))
        lines(g, 'rails', f, [[(10.8, AXIS + 0.35), (15.4, AXIS + 0.35), (16.2, AXIS - 0.35), (26.2, AXIS - 0.35)]], 0.14)
        g.detail('rails', 'white', f.shapes, [rect(24.4 + k * 0.55, 24.7 + k * 0.55, AXIS + 0.15, AXIS + 0.65) for k in range(3)], 0.03)
    # Steel clamps that hold them together.
    for z, big in ((5.6, 0.62), (12.6, 0.5), (19.6, 0.38)):
        out, top, low = RAIL + 1.55 + big, AXIS + 2.0 + big * 0.8, AXIS - 2.1 - big
        outline = [(out - 1.0, top), (out, top - 1.0), (out, low + 1.0), (out - 1.0, low)]
        for s in (1, -1):
            g.add('rails', 'alloy', rings([[(s * x, y, z + e) for x, y in outline + [(RAIL - 1.0, low), (RAIL - 1.0, top)]] for e in (-1.1, 1.1)]), 0.14)
            f = gun.drawing((s * out, AXIS, z), (0, 0, 1), (0, 1, 0), (s, 0, 0))
            screws(g, 'rails', f, [(0.0, 0.55), (0.0, -0.75)], 0.27)
        g.add('rails', 'alloy', rings([[(x, y, z + e) for x, y in ((RAIL, low + 0.05), (RAIL, low + 0.9), (-RAIL, low + 0.9), (-RAIL, low + 0.05))] for e in (-0.9, 0.9)]), 0.08)

    # Their last third, which kicks back: slim blades, steel along the edge, close at the tips.
    rails(g, 'fork', [(27.2, 1.3, AXIS - 1.7, AXIS + 1.6, 0.8), (35.0, 1.15, AXIS - 1.4, AXIS + 1.4, 0.7), (40.0, 0.75, AXIS - 0.6, AXIS + 1.1, 0.4), (43.6, 0.22, AXIS + 0.3, AXIS + 0.75, 0.1)])
    for s in (1, -1):
        g.add('fork', 'steel', rings([[(s * x, y, z) for x, y in ((RAIL + w + 0.12, h0), (RAIL + w + 0.12, h1), (RAIL + w - 0.3, h1), (RAIL + w - 0.3, h0))] for z, w, h0, h1 in ((29.0, 1.27, AXIS - 0.75, AXIS + 0.7), (35.0, 1.12, AXIS - 0.5, AXIS + 0.6), (39.6, 0.78, AXIS + 0.1, AXIS + 0.55))]), 0.06)
        # The electrode at its tip: a steel ball in a black socket, on the inner side.
        g.add('fork', 'gunmetal', revolve([(s * a, b) for a, b in ((3.0, 0.7), (2.6, 0.85), (2.2, 0.75))][::-s], r(28, 8), (0, AXIS + 0.35, 39.4), 'x'), 0.04)
        g.add('fork', 'steel', revolve([(s * a, b) for a, b in ((2.4, 0.5), (1.9, 0.48), (1.55, 0.3), (1.45, 0.03))][::-s], r(28, 8), (0, AXIS + 0.35, 39.4), 'x'), 0)
        f = gun.drawing((s * (RAIL - 1.28), AXIS, 30.0), (0, 0, 1), (0, 1, 0), (-s, 0, 0))
        gun.lamp(g, 'fork', f, [rect(-1.2 + k * 1.7, 0.1 + k * 1.7, -0.22, 0.28) for k in range(3)], 0.10, 0.12)

    # The magazine's well, on the left: a steel arm from the frame, open above.
    zm = (MINES[0] + MINES[2]) / 2
    g.add('well', 'gunmetal', rings([[(x, y, zm + d) for y, d in ((yb, -w), (yt, -w), (yt, w), (yb, w))] for x, yb, yt, w in ((2.6, -4.4, -0.2, 7.0), (6.0, -3.4, -1.0, 6.4), (10.6, -2.4, -1.0, 5.4), (12.2, -1.9, -1.1, 4.6))]), 0.14)
    g.add('well', 'alloy', rings([[(x, y, zm + d) for y, d in ((yb, -w), (yt, -w), (yt, w), (yb, w))] for x, yb, yt, w in ((3.2, -0.9, 3.0, 6.4), (5.2, -0.7, 2.4, 5.6), (6.1, -0.6, 1.4, 5.0))]), 0.14)
    f = gun.drawing((3.2, 3.0, zm), (0, 0, 1), (2.0, -0.6, 0), (0, 1, 0))
    g.detail('well', 'black', f.shapes, [[(-4.6, 0.35), (4.6, 0.35), (4.0, 1.6), (-4.0, 1.6)]], 0.03)
    g.detail('well', 'white', f.shapes, [[(-2.6 + k * 1.5, 0.6), (-1.8 + k * 1.5, 1.0), (-2.6 + k * 1.5, 1.4)] for k in range(4)], 0.05)

    # Below: the fore-end and the grip with its guard.
    fore = [(3.0, 2.3, -6.4, -3.0, 0.9), (6.0, 2.7, -7.4, -2.6, 1.1), (17.0, 2.3, -6.2, -1.2, 1.0), (21.0, 1.4, -4.2, -0.8, 0.6)]
    g.add('fore', 'rubber', loft(*fore), 0.14)
    for k in range(8): g.detail('fore', 'gap', gun.seam, fore, 7.0 + k * 1.2, 0.35)
    grip = [(-3.6, -14.6, 3.4, 1.9), (-6.0, -14.9, 3.0, 1.8), (-9.0, -15.9, 2.9, 1.9), (-12.6, -17.2, 3.0, 2.0), (-14.4, -17.8, 3.2, 2.1), (-15.0, -18.0, 2.9, 1.8)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.22) for y, z, d, w in grip][::-1]), 0.12)
    g.add('grip', 'gunmetal', gun.bar([(-12.0, -4.6, 0.0, 1.0), (-7.2, -5.2, 0.5, 0.8), (-6.4, -7.4, 1.0, 0.0), (-8.4, -8.8, 0.2, -1.0), (-12.6, -8.4, -0.1, -1.0)], 0.7, 0.32), 0.06)
    g.add('grip', 'steel', gun.bar([(-10.6, -4.6, 1.0, 0.0), (-10.0, -6.2, 1.0, 0.1), (-9.6, -7.4, 0.9, 0.4)], 0.45, 0.4), 0.05)

    magazine(g, 'drum', 0.0)
    magazine(g, 'spare', SPARE)
    for k, z in enumerate(MINES):
        mine(g, f'node{k}', 0.0, z)
        mine(g, 'spare', SPARE, z)
    return g


NODES = range(len(MINES))
JOINTS = {'fork': 'g0_bone35', 'drum': 'g2_bone37', 'spare': 'g1_bone39', **{f'node{k}': f'g{3 + k}_bone38' for k in NODES}}  # all other parts: g0_bone33
SHINE = {'frame': 12, 'cover': 16, 'rails': 14, 'fork': 16, 'well': 14, 'drum': 13, 'spare': 13, **{f'node{k}': 13 for k in NODES}}
DETAIL = {'frame': 0.6, 'cover': 1.35, 'rails': 1.05, 'fork': 1.1, 'well': 0.9, 'fore': 0.5, 'grip': 0.5, 'drum': 1.2, 'spare': 0.8, **{f'node{k}': 1.3 for k in NODES}}


def materials():
    return {'gunmetal': gun.polished('gunmetal', (0.006, 0.0065, 0.008), (0.022, 0.024, 0.029), (0.085, 0.092, 0.108), (0.36, 0.38, 0.42), 0.7, 0.24),
            'alloy': gun.polished('alloy', (0.030, 0.033, 0.040), (0.080, 0.086, 0.100), (0.27, 0.285, 0.32), (0.85, 0.88, 0.93), 0.65),
            'steel': clean_metal('steel', (0.30, 0.31, 0.33), (0.45, 0.46, 0.48), 0.20, (0.95, 0.96, 0.98)),
            'black': sh.flat('black', (0.010, 0.011, 0.013)), 'white': sh.flat('white', (0.72, 0.75, 0.80)),
            'gap': sh.flat('gap', (0.005, 0.005, 0.006)), 'lip': sh.flat('lip', (0.42, 0.44, 0.48)), 'rubber': sh.rubber(),
            'lit': gun.lit('lit', (0.01, 0.06, 0.30), (0.06, 0.36, 1.0), (0.70, 0.92, 1.0))}


gun.SHAPE_COLOURS.update({'gunmetal': (0.055, 0.058, 0.068), 'alloy': (0.30, 0.31, 0.34), 'lit': (0.1, 0.45, 1.0), 'white': (0.8, 0.8, 0.8), 'black': (0.02, 0.02, 0.02)})

if __name__ == '__main__':
    # Third person: measured from the Devastator's two meshes.
    gun.make('fence', build, materials, 'tex_0D90', JOINTS, SHINE, DETAIL, 0.0, 9.98, (-52.6, 2.6, 14.2), 0.6, spare=('spare',), hidden=('spare',), fine=True,
             eye=(17.5, 18.2, -50.0, 60.0, 0.0), lamps=((0.10, 0.42, 1.0), 60.0))
