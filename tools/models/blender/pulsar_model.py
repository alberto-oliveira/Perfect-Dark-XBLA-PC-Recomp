# The Pulsar's gun, made from scratch in Blender (headless). make_pulsar.py runs this.
#
#   blender --background --factory-startup --python pulsar_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a compact dataDyne launcher in the RC-P120's colours: a clean, near-black body and polished
# silver, without a scratch. A short, fat barrel with
# three coil rings, wide enough for an orb, in front of a low, faceted housing; on its left, in the
# player's view, an open tube with four orbs in a row. The orbs in it, their light and the glass over them
# are drawn by the game code (src/main.cpp, "The Pulsar's gun"), and so is the light in the panes and the
# groove on the housing: their colour changes with the function.
#
# How it is made: with gun_kit.py's steps. The RC-P120's skeleton animates it:
#   joint 33           the gun's body
#   joint 39           the magazine: a block under the stock, where the hand holds it, and the tube on its arm
#   joint 40           the full one that the left hand brings in a reload, SPARE further left
# A reload pulls the magazine straight down, and the new one comes straight up: the arm and the tube
# keep to the left of the body, so that nothing is in their way.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from mathutils import Vector
from dart_model import clean_metal, revolve
from gun_kit import grip_ring, lines, loft, plate
from shredder_model import Gun, circle, rect, rings, screws

BORE = 2.6                       # the barrel's height
TUBE = (6.1, 5.4)                # the tube's middle: left, up (pd_pulsar.h kTube)
ORBS = (9.6, 5.1, 0.6, -3.9)    # where its orbs lie; the first one goes first (pd_pulsar.h kOrbsAt)
TUBE_ENDS = (-6.4, 12.2)
SPARE = 20.4                     # how much further left the one in the hand is

sh.LETTERS.update({
    'D': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1.3, 6), (3, 6), (4, 5), (4, 1), (3, 0), (1.3, 0), (1.3, 1), (2.7, 1), (3, 1.4), (3, 4.6), (2.7, 5), (1.3, 5)]],
    '4': [[(0, 6), (1, 6), (1, 3.2), (0, 2.2)], [(1.3, 2.2), (1.3, 3.1), (2.7, 3.1), (2.7, 2.2)], [(3, 0), (3, 6), (4, 6), (4, 0)]],
    'E': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1.3, 5), (1.3, 6), (4, 6), (4, 5)], [(1.3, 2.6), (1.3, 3.5), (3.3, 3.5), (3.3, 2.6)], [(1.3, 0), (1.3, 1), (4, 1), (4, 0)]],
})


def ring_steps(z, half, low, high):
    """A band round the barrel with cut edges."""
    return [(z - half, low), (z - half + 0.25, high), (z + half - 0.25, high), (z + half, low)]


def magazine(g, part, dx, bright):
    """The block that goes up into the stock, the arm and the tube's cradle: a trough, open to the
    player's eye (up and a little left), between two caps. `part` is black, `bright` silver."""
    r = lambda h, l: h if g.high else l
    x, y = TUBE[0] + dx, TUBE[1]
    # The block, and its foot in the hand.
    g.add(part, 'gunmetal', rings([[(dx + a, h, z) for a, z in ((1.5, -24.6), (1.5, -18.8), (-1.5, -18.8), (-1.5, -24.6))] for h in (-6.6, 2.4)]), 0.14)
    g.add(part, 'alloy', rings([[(dx + a * k, h, -21.7 + z * k) for a, z in ((1.9, -3.4), (1.9, 3.4), (-1.9, 3.4), (-1.9, -3.4))] for h, k in ((-8.4, 0.86), (-7.9, 1.0), (-6.4, 1.0))]), 0.16)
    f = gun.on_side(1, dx + 1.52)
    g.detail(part, 'gap', f.shapes, [rect(-23.8 + k * 1.1, -23.3 + k * 1.1, -5.8, -3.0) for k in range(4)], 0.02)
    # The arm: out from the block under the stock's edge, up its side, forward to the tube.
    g.add(part, 'alloy', rings([[(dx + a, h + e, z) for e, z in ((-0.7, -23.4), (-0.7, -19.4), (0.7, -19.4), (0.7, -23.4))] for a, h in ((0.8, -3.6), (4.2, -3.6))]), 0.14)
    g.add(part, 'alloy', gun.hard(rings([[(dx + a, h, z) for h, z in ((-4.4, -23.4), (-4.4, -19.8), (1.2, -12.6), (2.4, -5.6), (4.6, -5.6), (4.6, -10.8), (0.8, -22.0))] for a in (4.0, 5.3)]), 25), 0.14)
    f = gun.on_side(1, dx + 5.32)
    lines(g, part, f, [[(-21.4, -2.6), (-19.4, -2.2), (-12.8, 2.6), (-8.0, 3.4)]], 0.16)
    screws(g, part, f, [(-21.9, -1.0), (-7.0, 3.4)], 0.3)
    # The trough. Angles as gun_kit.plate's: 0 = up, 90 = left.
    z0, z1 = TUBE_ENDS
    g.add(part, 'gunmetal', plate(108, 318, [(z0, 2.95), (z1, 2.95), (z1, 2.45), (z0, 2.45)], r(28, 7), (x, y)), 0.05)
    for a in (108, 318):         # its two lips, bright: they draw the tube's line
        s, c = math.sin(math.radians(a)), math.cos(math.radians(a))
        g.add(bright, 'silver', revolve([(z0 + 0.4, 0.24), (z1 - 0.4, 0.24)], r(16, 5), (x + 2.72 * s, y + 2.72 * c, 0), 'z', closed=False), 0)
    # In it: a dark bed with a seat for each orb.
    for z in ORBS:
        g.detail(part, 'black', plate, 112, 314, [(z - 1.9, 2.44), (z + 1.9, 2.44), (z + 1.9, 2.40), (z - 1.9, 2.40)], 28, (x, y))
    # Two hoops over it, thin, between the orbs, and the caps at its ends.
    for z in ((ORBS[0] + ORBS[1]) / 2, (ORBS[2] + ORBS[3]) / 2):
        g.add(bright, 'silver', plate(100, 326, [(z - 0.42, 3.2), (z + 0.42, 3.2), (z + 0.42, 2.8), (z - 0.42, 2.8)], r(28, 7), (x, y)), 0.06)
    # The near end is only a low half-cup: a whole cap would hide the last orbs from the player.
    g.add(part, 'alloy', gun.hard(plate(104, 322, [(z0 - 1.6, 0.35), (z0 - 1.6, 2.3), (z0 - 0.9, 3.15), (z0 + 0.5, 3.15), (z0 + 0.5, 2.5), (z0 - 0.3, 2.3), (z0 - 0.3, 0.35)], r(28, 7), (x, y)), 25), 0.07)
    g.add(bright, 'silver', revolve([(z1 - 0.5, 2.6), (z1 - 0.3, 3.0), (z1 + 0.7, 3.0), (z1 + 1.6, 2.2), (z1 + 1.8, 1.2)], r(48, 14), (x, y, 0)), 0.08)
    g.detail(bright, 'gap', revolve, [(z1 + 0.06, 3.02), (z1 + 0.34, 3.02)], 48, (x, y, 0), 'z', False)
    if g.high:                   # a marking on the outside of the trough, facing left
        f = gun.drawing((x + 2.95 * math.sin(math.radians(112)), y + 2.95 * math.cos(math.radians(112)), 0), (0, 0, 1), (-math.cos(math.radians(112)) * -1, 0.93, 0), (1, -0.2, 0))
        g.detail(part, 'white', f.shapes, [[(3.6 - u, -1.0 + v) for u, v in stroke] for stroke in sh.lettering('DD-4E', 0, 0, 0.8)], 0.06)


def orb(g, centre, size):
    """An orb as the game code draws it (pd_pulsar.h, "naval mine"): twelve pentagonal plates round a ball
    of light, a stud on each. In the game's version it is a plain ball with this baked on."""
    ball = lambda r, n, m: revolve([(-r * math.cos(math.pi * k / n), max(0.02, r * math.sin(math.pi * k / n))) for k in range(n + 1)], m, centre, 'y', closed=False)
    if not g.high:
        g.add('orbs', 'gunmetal', ball(size, 6, 10), 0)
        return
    g.add('orbs', 'energy', ball(size * 0.9, 24, 40), 0)
    a, b = 0.5257311, 0.8506508
    middles = [Vector(p) for s in (a, -a) for t in (b, -b) for p in ((s, t, 0), (0, s, t), (t, 0, s))]
    for n in middles:
        near = [m for m in middles if 0.4 < m.dot(n) < 0.5]
        second = next(m for m in near[1:] if m.dot(near[0]) > 0.4)
        u = near[0] + second
        u = (u - n * u.dot(n)).normalized()
        v = n.cross(u)
        out = lambda i: u * math.cos(i * math.tau / 5) + v * math.sin(i * math.tau / 5)
        ring = lambda wide, high: [Vector(centre) + (n + out(i) * 0.7639 * wide).normalized() * high * size for i in range(5)]
        flat = lambda wide, high: [Vector(centre) + (n * high + out(i) * wide) * size for i in range(5)]
        g.add('orbs', 'alloy', gun.hard(rings([ring(0.78, 0.8), ring(0.78, 0.99), ring(0.68, 1.03)]), 25), 0.05)
        g.add('orbs', 'silver', gun.hard(rings([flat(0.17, 0.95), flat(0.12, 1.12)]), 25), 0.03)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The frame: a dark spine from the stock to the barrel.
    frame = [(-27.0, 2.3, -2.4, 5.6, 1.0), (-25.0, 2.9, -3.0, 6.4, 1.3), (-17.0, 3.0, -2.6, 6.2, 1.3), (-12.0, 2.8, -1.8, 5.6, 1.1), (4.0, 2.8, -1.6, 5.4, 1.1), (8.0, 2.6, -1.4, 5.2, 1.1)]
    g.add('frame', 'gunmetal', loft(*frame), 0.14)
    for z in (-20.4, -11.4, -2.2): g.detail('frame', 'gap', gun.seam, frame, z)
    # The stock's end: rubber behind a steel band.
    g.add('stock', 'rubber', loft((-28.4, 2.3, -2.6, 5.8, 1.2), (-27.8, 2.9, -3.2, 6.4, 1.3), (-26.4, 3.0, -3.3, 6.5, 1.3)), 0.16)
    g.add('silver', 'silver', loft((-26.5, 3.0, -3.1, 6.55, 1.35), (-26.2, 3.2, -3.3, 6.75, 1.4), (-24.8, 3.2, -3.3, 6.75, 1.4), (-24.5, 3.0, -3.1, 6.55, 1.35)), 0.10)

    # The housing: black, faceted, highest where the barrel begins.
    cover = [(-19.0, 2.5, 3.2, 6.5, 0.8), (-16.0, 3.2, 2.2, 7.3, 1.3), (-7.0, 3.4, 1.4, 7.7, 1.6), (2.0, 3.4, 1.2, 7.9, 1.7), (7.0, 3.0, 1.6, 7.2, 1.5)]
    g.add('cover', 'alloy', gun.hard(loft(*cover), 25), 0.16)
    for z in (-11.6, -2.6): g.detail('cover', 'gap', gun.seam, cover, z, 0.18)
    # A silver collar round its front end, with slots as in the RC-P120's shroud.
    collar = [(2.6, 3.46, 1.1, 7.98, 1.74), (4.6, 3.32, 1.25, 7.72, 1.68), (7.2, 3.06, 1.5, 7.24, 1.52)]
    g.add('silver', 'silver', gun.hard(loft(*collar), 25), 0.10)
    for a, b in ((collar[0], collar[1]), (collar[1], collar[2])):
        for s in (1, -1):
            f = gun.corner(s, a, b)
            g.detail('silver', 'black', f.shapes, [[(a[0] + 0.45, 0.45), (a[0] + 0.85, 0.45), (a[0] + 1.55, 1.85), (a[0] + 1.15, 1.85)]], 0.03)
        f = gun.crown(a, b)
        g.detail('silver', 'black', f.shapes, [[(a[0] + 0.45, e * 0.2), (a[0] + 0.85, e * 0.2), (a[0] + 1.55, e * 1.1), (a[0] + 1.15, e * 1.1)] for e in (1, -1)], 0.03)
    # Its top: a black panel with vents, the marking, and a low sight channel between two ribs.
    f = gun.crown(cover[2], cover[3])
    g.detail('cover', 'black', f.shapes, [[(-6.4, -1.15), (0.6, -1.25), (1.4, -0.6), (1.4, 0.6), (0.6, 1.25), (-6.4, 1.15)]], 0.02)
    for s in (1, -1):
        g.add('cover', 'gunmetal', gun.hard(rings([[(s * a, h + d, z) for a, d in ((1.35, -0.5), (1.35, t), (0.85, t), (0.7, -0.5))] for z, h, t in ((-6.4, 7.7, 0.05), (-4.6, 7.75, 0.75), (0.6, 7.85, 0.95), (2.0, 7.85, 0.2))]), 25), 0.07)
    gun.lamp(g, 'cover', f, [rect(-5.4 + k * 1.5, -4.7 + k * 1.5, -0.5, 0.5) for k in range(4)], 0.05, 0.12)
    f = gun.crown(cover[1], cover[2])
    g.detail('cover', 'black', f.shapes, [[(-15.2, -1.1), (-12.4, -1.2), (-12.4, 1.2), (-15.2, 1.1)]], 0.02)
    g.detail('cover', 'white', f.shapes, [[(-10.6 + v, 1.62 - u) for u, v in stroke] for stroke in sh.lettering('DD-4E', 0, 0, 0.78)] if high else [], 0.09)
    g.detail('cover', 'white', f.shapes, [rect(-9.2 + k * 0.45, -9.0 + k * 0.45, -1.5, 1.5) for k in range(3)], 0.09)
    for s in (1, -1):
        f = gun.corner(s, cover[2], cover[3])
        g.detail('cover', 'gap', f.shapes, [[(-7.0, 0.95), (-7.0, 1.35), (0.9, 1.40), (0.9, 1.00)]], 0.02)
        f = gun.corner(s, cover[1], cover[2])
        g.detail('cover', 'gap', f.shapes, [[(-11.3, 0.85), (-11.3, 1.25), (-7.0, 1.35), (-7.0, 0.95)]], 0.02)
        f = gun.flank(s, cover[2], cover[3])
        g.detail('cover', 'black', f.shapes, [[(-6.0, 2.2), (-5.0, 5.4), (0.2, 5.4), (1.0, 2.2)]], 0.02)
        g.detail('cover', 'gunmetal', f.raised, [[(-5.0 + k * 1.15, 2.6), (-4.6 + k * 1.15, 5.0), (-4.0 + k * 1.15, 5.0), (-4.4 + k * 1.15, 2.6)] for k in range(5)], 0.2)
        f = gun.flank(s, cover[1], cover[2])
        lines(g, 'cover', f, [[(-15.4, 3.0), (-13.4, 3.0), (-12.4, 4.6), (-8.4, 4.6)]], 0.16)
        screws(g, 'cover', f, [(-14.8, 5.2), (-8.4, 2.6)], 0.27)

    # The barrel: dark, fat, three steel coil rings with windows between their studs, a flared mouth.
    g.add('barrel', 'gunmetal', revolve([(6.0, 3.5), (7.0, 3.9), (8.0, 3.9), (8.3, 3.45), (22.0, 3.45)], r(72, 16), (0, BORE, 0), closed=False), 0.06)
    for k, z in enumerate((10.2, 14.4, 18.6)):
        g.add('silver', 'silver', revolve(ring_steps(z, 1.05, 3.6, 4.35), r(72, 16), (0, BORE, 0)), 0.07)
        g.detail('silver', 'gap', revolve, [(z - 0.16, 4.37), (z + 0.16, 4.37)], 72, (0, BORE, 0), 'z', False)
        for i in range(8):        # the coil's light in the dark groove behind each ring
            a = math.radians(22.5 + i * 45)
            u = (math.cos(a), -math.sin(a), 0)
            f = gun.drawing((3.46 * math.sin(a), BORE + 3.46 * math.cos(a), z + 2.1), (0, 0, 1), u, (math.sin(a), math.cos(a), 0))
            gun.lamp(g, 'barrel', f, [rect(-0.45, 0.45, -0.85, 0.85)], 0.05, 0.14)
    g.add('silver', 'silver', revolve([(21.4, 3.5), (21.9, 4.3), (22.8, 4.75), (25.6, 5.05), (26.4, 4.8), (26.5, 3.9), (25.6, 3.35)], r(72, 18), (0, BORE, 0), closed=False), 0.08)
    g.add('mouth', 'gunmetal', revolve([(25.7, 3.4), (24.6, 3.0), (20.6, 2.9), (20.5, 0.05)], r(72, 18), (0, BORE, 0), closed=False), 0)
    g.detail('silver', 'gap', revolve, [(23.3, 4.86), (23.6, 4.9)], 72, (0, BORE, 0), 'z', False)
    for i in range(6):            # notches round the mouth
        a = math.radians(i * 60)
        f = gun.drawing((4.95 * math.sin(a), BORE + 4.95 * math.cos(a), 24.8), (0, 0, 1), (math.cos(a), -math.sin(a), 0), (math.sin(a), math.cos(a), 0))
        g.detail('silver', 'black', f.shapes, [rect(-0.8, 0.9, -0.55, 0.55)], 0.03)
    # The gate that takes an orb from the tube into the barrel.
    g.add('barrel', 'gunmetal', gun.hard(rings([[(a, h, z) for h, z in ((b0, 12.4), (b0, 15.8), (b1, 15.8), (b1, 12.4))] for a, b0, b1 in ((2.6, 2.0, 6.0), (5.0, 3.2, 7.4), (6.6, 3.8, 7.2), (7.6, 4.6, 6.4))]), 25), 0.14)
    f = gun.on_top(7.42)
    screws(g, "barrel", f, [(14.2, 5.4)], 0.32)

    # Below: the fore-end, the grip and its guard, where the RC-P120's are.
    fore = [(3.0, 2.2, -5.2, -1.2, 0.8), (5.4, 2.6, -6.0, -0.8, 1.0), (17.0, 2.4, -5.8, -0.8, 1.0), (21.6, 1.6, -4.0, -0.9, 0.7)]
    g.add('fore', 'rubber', loft(*fore), 0.14)
    for k in range(8): g.detail('fore', 'gap', gun.seam, fore, 6.2 + k * 1.3, 0.35)
    grip = [(-1.4, -5.6, 2.9, 1.6), (-3.6, -5.9, 2.6, 1.5), (-6.4, -6.9, 2.4, 1.6), (-9.2, -8.2, 2.5, 1.7), (-10.4, -8.6, 2.7, 1.8), (-10.9, -8.8, 2.4, 1.5)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.22) for y, z, d, w in grip][::-1]), 0.12)
    g.add('grip', 'gunmetal', gun.bar([(-3.4, -1.5, 0.0, 1.0), (0.4, -1.8, 0.5, 0.8), (1.0, -3.4, 1.0, 0.0), (-0.6, -4.6, 0.2, -1.0), (-3.8, -4.4, -0.1, -1.0)], 0.6, 0.28), 0.06)
    g.add('grip', 'silver', gun.bar([(-1.9, -1.5, 1.0, 0.0), (-1.4, -2.8, 1.0, 0.1), (-1.0, -3.7, 0.9, 0.4)], 0.4, 0.35), 0.05)

    magazine(g, 'tube', 0.0, 'tube_silver')
    magazine(g, 'spare', SPARE, 'spare_silver')
    # The orbs as others see them, in a colour that goes with both functions. (In the player's own hands
    # the game code draws them.)
    for z in ORBS: orb(g, (*TUBE, z), 2.05)
    return g


JOINTS = {'tube': 'g1_bone39', 'tube_silver': 'g1_bone39', 'spare': 'g2_bone40', 'spare_silver': 'g2_bone40'}  # all other parts: g0_bone33
# How strongly each part mirrors the room: the RC-P120's own numbers, 10 for its black and 40 for its silver.
SHINE = {'frame': 10, 'cover': 10, 'barrel': 10, 'mouth': 10, 'stock': 6, 'tube': 10, 'spare': 10, 'orbs': 14, 'silver': 40, 'tube_silver': 40, 'spare_silver': 40}
DETAIL = {'frame': 0.55, 'stock': 0.45, 'cover': 1.35, 'barrel': 0.9, 'mouth': 0.7, 'fore': 0.5, 'grip': 0.45, 'tube': 1.05, 'spare': 0.6, 'orbs': 0.6,
          'silver': 1.0, 'tube_silver': 1.1, 'spare_silver': 0.6}


def materials():
    black = gun.clean('gunmetal', (0.010, 0.010, 0.011), 0.20, (0.13, 0.13, 0.14), metallic=0.0)
    return {'gunmetal': black, 'alloy': gun.clean('alloy', (0.016, 0.016, 0.017), 0.16, (0.20, 0.20, 0.21), metallic=0.0),
            'silver': gun.clean('silver', (0.48, 0.49, 0.52), 0.13, (1.0, 1.0, 1.0)),
            'steel': gun.clean('steel', (0.10, 0.10, 0.11), 0.25, (0.5, 0.5, 0.5)),  # the screws
            'black': sh.flat('black', (0.006, 0.006, 0.007)), 'white': sh.flat('white', (0.80, 0.80, 0.80)),
            'gap': sh.flat('gap', (0.003, 0.003, 0.003)), 'lip': sh.flat('lip', (0.07, 0.07, 0.075)), 'rubber': sh.rubber(),
            # The panes are grey glass: the game code lights them in the function's colour.
            'lit': gun.lit('lit', (0.05, 0.05, 0.055), (0.16, 0.16, 0.17), (0.32, 0.32, 0.34)),
            'energy': gun.lit('energy', (1.0, 0.98, 0.85), (1.0, 0.98, 0.85), (1.0, 0.98, 0.85))}


gun.SHAPE_COLOURS.update({'gunmetal': (0.03, 0.03, 0.03), 'alloy': (0.05, 0.05, 0.055), 'silver': (0.7, 0.7, 0.72), 'lit': (0.9, 0.9, 0.7), 'white': (0.8, 0.8, 0.8), 'black': (0.02, 0.02, 0.02), 'energy': (1.0, 1.0, 0.8)})

if __name__ == '__main__':
    # Third person: measured from the RC-P120's two meshes. The eye: from a screenshot of it.
    gun.make('pulsar', build, materials, 'tex_0D9C', JOINTS, SHINE, DETAIL, 0.0, 9.98, (6.6, 4.0, 18.0), 0.6, spare=('spare', 'spare_silver'), hidden=('spare', 'spare_silver'), fine=True,
             eye=(11.2, 16.5, -28.5, 65.5, 0.0), tp_only=('orbs',))
