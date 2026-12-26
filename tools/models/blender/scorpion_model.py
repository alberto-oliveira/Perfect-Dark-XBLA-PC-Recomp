# The Scorpion's model, made from scratch in Blender (headless). make_scorpion.py runs this.
#
#   blender --background --factory-startup --python scorpion_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: Turok 2's Scorpion Launcher as dataDyne would build it. From Turok's: three long prongs round
# the barrel, a three-pointed star from the front, each firing one missile; two green cells on top, a round plate at the back with an
# angular ring to carry it by, green panels on grey metal. From dataDyne: gunmetal and brushed steel, clean
# bevels, thin lines of light. In the chamber one sees, through the windows of its sides, the pack of
# three missiles.
# The light in the two cells is drawn by the game code (src/main.cpp, "The Scorpion's gun"): one for each
# pack that is left.
#
# How it is made: with gun_kit.py's steps. The Rocket Launcher's skeleton animates it, as the Phantom:
#   joint 33       the gun's body
#   joints 34, 36  the chamber's two sides, left and right, which turn in the reload
#   joint 37       the pack, as the left hand holds it (the launcher's rocket)
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import clean_metal, hoop, revolve
from gun_kit import bar, facet, grip_ring, hard, inlay, lines, loft, plate
from phantom_model import AXIS, CAPSULE, CHAMBER, GUN_X, MID, pose
from shredder_model import Gun, circle, rect, rings, screws

CELLS = (0.2, 7.2)             # where the two cells stand along the gun, the first to be used in front: pd_scorpion.h kCellsAt
CELL_FLOOR = 7.7               # and how high their collars are
TRIO = 1.85                    # how far each missile of a pack is from its middle
PRONG = 4.9                    # the middle of each prong's mouth from the barrel's: pd_scorpion.h kTubesOut

sh.LETTERS.update({
    'S': [[(0, 5), (0, 6), (4, 6), (4, 5)], [(0, 3.4), (1, 3.4), (1, 5), (0, 5)], [(0, 2.5), (0, 3.4), (4, 3.4), (4, 2.5)], [(3, 1), (3, 2.5), (4, 2.5), (4, 1)], [(0, 0), (0, 1), (4, 1), (4, 0)]],
    'C': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1, 5), (1, 6), (4, 6), (4, 5)], [(1, 0), (1, 1), (4, 1), (4, 0)]],
    '3': [[(3, 0), (3, 6), (4, 6), (4, 0)], [(0, 5), (0, 6), (3, 6), (3, 5)], [(0.8, 2.6), (0.8, 3.5), (3, 3.5), (3, 2.6)], [(0, 0), (0, 1), (3, 1), (3, 0)]],
})


def corners(radius):
    """The middles of three round things in a triangle, one up: (x, y) from the barrel's axis."""
    return [(radius * math.sin(math.radians(a)), radius * math.cos(math.radians(a))) for a in (0, 120, 240)]


def write(g, part, face, text, u, v, height):
    # (On the left side the gun points to the reader's left: the text runs back from `u`.)
    if g.high: g.detail(part, 'white', face.shapes, [[(u - a, v + b) for a, b in reversed(stroke)] for stroke in sh.lettering(text, 0, 0, height)], 0.045)


def missile(g, part, x, y, z, r):
    """One missile of the pack, its nose forward: 15 long."""
    at = (x, y, 0)
    g.add(part, 'alloy', revolve([(z - 6.6, 0.8), (z - 6.0, 1.3), (z + 3.6, 1.3), (z + 4.2, 1.2)], r(28, 7), at), 0.05)
    g.add(part, 'green2', revolve([(z + 4.1, 1.2), (z + 5.8, 0.95), (z + 7.2, 0.5), (z + 7.8, 0.06)], r(28, 7), at), 0)
    g.detail(part, 'gap', revolve, [(z - 7.0, 0.5), (z - 6.55, 0.95)], 28, at)
    for z0 in (z - 4.6, z + 2.2): g.detail(part, 'black', revolve, [(z0, 1.32), (z0 + 0.8, 1.32)], 28, at, 'z', False)


class Turned:
    """Pieces made as for the prong on top, turned round the barrel's axis (0 = up, 90 = left)."""
    def __init__(self, g, angle):
        self.g, self.angle, self.high = g, angle, g.high

    def turn(self, obj): return gun.tilt(obj, (0, AXIS, 0), (0, 0, -self.angle))

    def add(self, part, material, obj, bevel): self.g.add(part, material, self.turn(obj), bevel)

    def detail(self, part, material, shape, *args): self.g.detail(part, material, lambda *a: self.turn(shape(*a)), *args)

    def done(self):
        s, c = math.sin(math.radians(self.angle)), math.cos(math.radians(self.angle))
        for (x, y, z), strength in self.__dict__.get('lamps', []):     # (gun.lamp's lights for the bake)
            y -= AXIS
            gun.light_at(self.g, (x * c + y * s, AXIS + y * c - x * s, z), strength)


def prong(g, high):
    """One prong: a long box of brushed steel out of a dark block, a green band at its root, slots down its
    back, and a slanted mouth with the nose of a missile in it."""
    a = AXIS
    root = [(32.8, 2.1, a + 3.4, a + 6.9, 0.7), (34.2, 2.95, a + 2.6, a + 8.3, 1.0), (37.0, 2.95, a + 2.2, a + 8.5, 1.0), (38.4, 2.5, a + 2.3, a + 7.9, 0.9)]
    body = [(37.0, 2.45, a + 2.2, a + 7.9, 0.9), (54.0, 2.25, a + 2.3, a + 7.5, 0.85)]
    g.add('prongs', 'gunmetal', hard(loft(*root), 25), 0.14)
    g.add('prongs', 'alloy', hard(loft(*body), 25), 0.12)
    # The mouth: its inner edge stands further forward, as if cut at a slant. Out, over the rim, back in.
    out = [gun.section(53.6, 2.5, a + 2.0, a + 7.8, 0.9), gun.section(55.6, 2.5, a + 2.0, a + 7.8, 0.9, -1.4), gun.section(57.8, 2.15, a + 2.4, a + 7.3, 0.8, -2.6)]
    into = [gun.section(57.7, 1.7, a + 2.85, a + 6.85, 0.7, -2.4), gun.section(52.6, 1.6, a + 2.95, a + 6.75, 0.7)]
    g.add('prongs', 'gunmetal', hard(rings(out + into), 25), 0.08)
    g.detail('prongs', 'gap', loft, (52.62, 1.55, a + 3.0, a + 6.7, 0.7), (52.7, 1.55, a + 3.0, a + 6.7, 0.7))
    g.add('prongs', 'green2', revolve([(52.6, 1.4), (53.8, 1.2), (55.0, 0.7), (55.6, 0.06)], 28 if high else 7, (0, a + PRONG, 0)), 0)
    top = gun.crown(*body)
    g.detail('prongs', 'black', top.shapes, [[(43.0, -0.62), (43.0, 0.62), (52.6, 0.58), (52.6, -0.58)]], 0.02)
    g.detail('prongs', 'gap', top.shapes, [[(43.4 + k * 1.55, -0.36), (43.4 + k * 1.55, 0.36), (44.5 + k * 1.55, 0.36), (44.5 + k * 1.55, -0.36)] for k in range(6)], 0.03)
    inlay(g, 'prongs', top, [(38.8, -1.25), (38.8, 1.25), (42.0, 1.25), (42.0, -1.25)], 1, 0.12)
    f = gun.crown(root[1], root[2])
    screws(g, 'prongs', f, [(34.9, 1.4), (34.9, -1.4), (36.4, 1.4), (36.4, -1.4)], 0.24)
    for s in (1, -1):
        f = gun.flank(s, *body)
        inlay(g, 'prongs', f, [(38.8, a + 3.3), (41.0, a + 3.3), (42.4, a + 6.8), (38.8, a + 6.8)], 1, 0.12)       # the band
        gun.lamp(g, 'prongs', f, [rect(43.4, 52.4, a + 3.2, a + 3.5)])
        lines(g, 'prongs', f, [[(43.4, a + 6.0), (46.6, a + 6.0), (47.2, a + 5.4), (52.4, a + 5.4)]], 0.16)
        f = gun.flank(s, root[1], root[2])
        g.detail('prongs', 'gap', f.shapes, [rect(34.9, 36.3, a + 3.9 + k * 1.0, a + 4.4 + k * 1.0) for k in range(3)], 0.03)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    z0, z1 = CHAMBER

    # The back: a faceted housing of gunmetal, with a plate of brushed steel on each flank.
    back = [(-6.2, 3.2, -2.6, 6.0, 1.8), (-3.4, 4.5, -4.2, 7.3, 2.5), (8.0, 4.9, -4.8, 7.4, 2.6), (13.2, 4.7, -3.8, 6.8, 2.3)]
    g.add('back', 'gunmetal', hard(loft(*back), 25), 0.18)
    for z in (-2.2, 11.6): g.detail('back', 'gap', gun.seam, back, z)
    flank = [(-3.6, 2.2), (-1.8, 5.0), (11.0, 5.0), (12.8, 3.2), (12.8, -0.6), (9.4, -3.4), (0.4, -3.4), (-3.6, -0.4)]
    for s in (1, -1):
        g.add('plates', 'alloy', facet(s, flank, 4.0, 5.7, 0.90), 0.16)
        f = gun.on_side(s, 5.7)
        inlay(g, 'plates', f, [(-1.2, 3.0), (-0.4, 4.2), (6.2, 4.2), (6.2, 3.0)], 5, 0.12, 0.24)
        g.detail('plates', 'black', f.shapes, [[(-2.2, 1.9), (10.9, 1.9), (10.9, 1.45), (-2.2, 1.45)]], 0.02)
        g.detail('plates', 'gunmetal', f.raised, [[(-1.8, 0.8), (3.0, 0.8), (3.0, -2.2), (0.9, -2.2), (-1.8, -0.4)]], 0.16)
        for k in range(4): g.detail('plates', 'gap', f.shapes, [[(-0.9 + k * 0.95, 0.3), (-0.45 + k * 0.95, 0.3), (0.15 + k * 0.95, -1.6 + 0.25 * k), (-0.3 + k * 0.95, -1.4 + 0.25 * k)]], 0.18)
        if s > 0: write(g, 'plates', f, 'SC-3', 8.9, -0.75, 1.5)
        g.detail('plates', 'white', f.shapes, [rect(4.5 + k * 0.7, 4.9 + k * 0.7, -1.9, -1.35) for k in range(6)], 0.03)
        gun.lamp(g, 'plates', f, [rect(7.4, 10.4, 3.4, 3.85)])
        screws(g, 'plates', f, [(-2.6, 0.9), (-1.2, 4.55), (10.9, 4.2), (11.4, 0.2), (8.8, -2.6)], 0.24)
    # The slopes above the plates: grooves that run forward.
    for s in (1, -1):
        f = gun.corner(s, back[1], back[2])
        lines(g, 'back', f, [[(-2.8, 0.7), (7.6, 0.7)], [(-2.8, 1.3), (4.4, 1.3), (5.2, 2.1), (7.6, 2.1)]], 0.18)
        gun.lamp(g, 'back', f, [rect(1.2, 4.0, 2.0, 2.3)])

    # The deck on top, with the two cells in it: dark glass between steel collars.
    deck = [(-4.6, 1.6, 6.6, 7.2, 0.3), (-3.4, 2.9, 6.6, CELL_FLOOR, 0.7), (10.6, 2.9, 6.6, CELL_FLOOR, 0.7), (12.8, 1.8, 6.2, 7.2, 0.4)]
    g.add('deck', 'alloy', hard(loft(*deck), 25), 0.14)
    f = gun.on_top(CELL_FLOOR)
    for s in (1, -1):
        lines(g, 'deck', gun.corner(s, deck[1], deck[2]), [[(-2.6, 0.45), (10.0, 0.45)]], 0.14)
        g.detail('deck', 'black', f.shapes, [[(2.7, s * 0.4), (4.7, s * 0.4), (4.7, s * 1.9), (2.7, s * 1.9)]], 0.02)
        g.detail('deck', 'white', f.shapes, [[(2.9 + k * 0.6, s * 0.6), (3.2 + k * 0.6, s * 0.6), (3.5 + k * 0.6, s * 1.7), (3.2 + k * 0.6, s * 1.7)] for k in range(2)], 0.04)
    screws(g, 'deck', f, [(-2.7, 1.7), (-2.7, -1.7), (10.0, 1.7), (10.0, -1.7)], 0.26)
    for z in CELLS:
        at = (0, CELL_FLOOR, z)
        g.add('cells', 'steel', revolve([(-0.6, 2.35), (0.35, 2.35), (0.65, 2.1), (0.65, 1.7)], r(56, 12), at, 'y'), 0.08)
        g.add('cells', 'cell', revolve([(0.3, 1.72), (2.5, 1.72), (2.7, 1.6)], r(56, 12), at, 'y'), 0)
        g.add('cells', 'gunmetal', revolve([(2.5, 1.95), (3.1, 1.95), (3.45, 1.6), (3.45, 0.05)], r(56, 12), at, 'y'), 0.08)
        top = gun.on_top(CELL_FLOOR + 3.45)
        g.detail('cells', 'steel', top.shapes, [circle(z, 0, 1.15, 6)], 0.03)
        g.detail('cells', 'gap', top.shapes, [circle(z, 0, 0.62, 6)], 0.05)
        for k in range(4):      # the cage that holds the glass
            a = math.radians(45 + k * 90)
            c, q = math.cos(a), math.sin(a)
            g.add('cells', 'steel', rings([[(1.86 * c + dx, CELL_FLOOR + h, z + 1.86 * q + dz) for dx, dz in ((-0.2, -0.2), (0.2, -0.2), (0.2, 0.2), (-0.2, 0.2))] for h in (0.4, 2.7)]), 0.04)

    # The round plate at the back, with its ring.
    at = (0, 2.0, 0)
    g.add('butt', 'gunmetal', revolve([(-6.0, 4.6), (-6.7, 4.9), (-7.4, 4.9), (-7.8, 4.5), (-7.8, 0.05)], r(64, 16), at), 0.10)
    g.add('butt', 'steel', revolve([(-6.8, 4.92), (-6.75, 5.1), (-7.25, 5.1), (-7.3, 4.92)], r(64, 16), at), 0.05)
    f = gun.drawing((0, 2.0, -7.8), (-1, 0, 0), (0, 1, 0), (0, 0, -1))
    g.detail('butt', 'black', f.shapes, [circle(0, 0, 3.7, 48)], 0.02)
    g.detail('butt', 'alloy', f.raised, [circle(0, 0, 2.4, 6)], 0.2)
    gun.lamp(g, 'butt', f, [rect(-0.9, 0.9, -0.25, 0.25)], 0.26)
    screws(g, 'butt', f, [(4.15 * math.cos(math.radians(a)), 4.15 * math.sin(math.radians(a))) for a in range(30, 390, 60)], 0.26)
    g.add('butt', 'alloy', hoop(4.3, 0.62, 6, (0, 2.0, -10.6), 'z', 6), 0.10)
    for s in (1, -1):
        g.add('butt', 'steel', bar([(-7.6, 2.0, 0, 1), (-10.6, 2.0, 0, 1)], 0.42, 0.75, s * 3.6), 0.06)

    # The chamber's bed, open above, and its two sides: frames with a window, through which one sees the
    # pack. They turn about the pack's middle; modelled as they stand halfway (see phantom_model.py).
    g.add('bed', 'gunmetal', plate(96, 264, [(z0 - 0.4, 3.55), (z1 + 0.4, 3.55), (z1 + 0.4, 4.15), (z0 - 0.4, 4.15)], r(32, 7), MID), 0.10)
    for z in (z0 - 0.8, z1 - 0.2):
        g.add('bed', 'steel', plate(82, 278, [(z, 3.2), (z + 1.2, 3.2), (z + 1.2, 4.75), (z, 4.75)], r(40, 9), MID), 0.10)
    for k in range(9): g.detail('bed', 'gap', plate, 100, 260, [(z0 + 1.6 + k * 2.05, 3.53), (z0 + 2.3 + k * 2.05, 3.53), (z0 + 2.3 + k * 2.05, 3.56), (z0 + 1.6 + k * 2.05, 3.56)], 24, MID)
    for part, s in (('jaw_left', 1), ('jaw_right', -1)):
        turn = lambda a, b: (a, b) if s > 0 else (360 - b, 360 - a)
        a0, a1 = z0 + 0.4, z1 - 0.4
        for low, top, out in ((47, 64, 5.25), (113, 135, 5.45)):       # the bars along the window
            g.add(part, 'alloy', plate(*turn(low, top), [(a0, 4.4), (a1, 4.4), (a1, out - 0.2), (a1 - 0.5, out), (a0 + 0.5, out), (a0, out - 0.2)], r(10, 2), MID), 0.12)
        for z, w in ((a0, 2.2), (a1 - 2.2, 2.2)): g.add(part, 'alloy', plate(*turn(62, 115), [(z, 4.4), (z + w, 4.4), (z + w, 5.25), (z, 5.25)], r(24, 4), MID), 0.12)
        for k in (1, 2):
            z = a0 + 2.2 + k * (a1 - a0 - 4.4) / 3 - 0.35
            g.add(part, 'gunmetal', plate(*turn(62, 115), [(z, 4.5), (z + 0.7, 4.5), (z + 0.7, 5.0), (z, 5.0)], r(24, 4), MID), 0.08)
        # On the lower bar: light, and a row of marks.
        mid = math.radians((124 if s > 0 else 236))
        p = (5.45 * math.sin(mid), AXIS + 5.45 * math.cos(mid), 0)
        f = gun.drawing(p, (0, 0, 1), (math.cos(mid) * -s, math.sin(mid) * s, 0), (math.sin(mid), math.cos(mid), 0))
        gun.lamp(g, part, f, [rect(z0 + 3.0 + k * 3.4, z0 + 5.4 + k * 3.4, -0.2, 0.2) for k in range(4)], 0.10)

    # The front: a steel hoop, a dark hub with a light in its nose, and round it the three prongs.
    g.add('hoops', 'steel', plate(0, 360, [(32.4, 3.7), (34.0, 3.9), (34.0, 4.85), (32.4, 4.75)], r(64, 14), MID), 0.10)
    g.add('barrel', 'gunmetal', revolve([(33.8, 4.1), (38.8, 4.1), (40.4, 3.0), (44.2, 2.5), (45.4, 1.7), (45.4, 0.05)], r(48, 12), (0, AXIS, 0)), 0.12)
    for z in (39.9, 42.0, 43.0): g.detail('barrel', 'gap', revolve, [(z, 3.35 - (z - 39.9) * 0.19), (z + 0.4, 3.3 - (z - 39.9) * 0.19)], 48, (0, AXIS, 0), 'z', False)
    gun.lamp(g, 'barrel', gun.drawing((0, AXIS, 45.4), (1, 0, 0), (0, 1, 0), (0, 0, 1)), [circle(0, 0, 0.8, 6)], 0.06)
    for angle in (0, 120, 240):
        turned = Turned(g, angle)
        prong(turned, high)
        turned.done()

    # Under the chamber: a wedge of brushed steel that runs up to the prongs.
    low = [(12.4, 1.8, -5.4, -1.4, 0.7), (20.0, 3.2, -6.4, -1.2, 1.4), (32.4, 3.6, -5.6, -0.8, 1.6), (37.4, 1.6, -3.4, -0.8, 0.6)]
    g.add('halves', 'alloy', hard(loft(*low), 25), 0.15)
    for z in (21.4, 32.2): g.detail('halves', 'gap', gun.seam, low, z, 0.15)
    for s in (1, -1):
        f = gun.flank(s, low[1], low[2])
        inlay(g, 'halves', f, [(22.4, -4.4), (30.8, -4.0), (30.8, -2.6), (22.4, -2.8)], 5, 0.13, 0.26)
        lines(g, 'halves', f, [[(22.2, -2.0), (31.2, -1.8)]], 0.16)

    # The grip where the launcher's is, the trigger in its guard, and the bar the reload's left hand
    # steadies it by.
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in ((14.9, -3.6, 2.9, 1.5, 0.0), (14.4, -6.6, 2.0, 1.25, 0.0), (14.4, -11.0, 1.85, 1.25, 0.0), (14.5, -16.6, 2.05, 1.3, 0.0))]), 0.2)
    g.add('grip', 'gunmetal', rings([[(sx * w, y, z) for sx, z in ((1, a), (1, b), (-1, b), (-1, a))] for w, y, a, b in ((1.45, -15.6, 12.2, 16.8), (1.6, -16.8, 12.0, 17.2), (1.4, -18.0, 12.4, 17.0))]), 0.14)
    g.add('grip', 'gunmetal', bar([(17.0, -4.0, 0.2, 1), (20.6, -5.6, 0.9, 0.5), (20.8, -8.2, 1, -0.2), (18.6, -9.8, 0.2, -1), (16.0, -9.9, 0, -1)], 0.6, 0.3), 0.08)
    g.add('grip', 'steel', bar([(18.2, -4.4, 1, 0), (18.4, -6.4, 1, 0.1), (17.8, -8.0, 1, 0.3)], 0.32, 0.32), 0.05)
    g.add('handle', 'gunmetal', revolve([(4.4, 0.75), (10.6, 0.75)], r(24, 7), (0, -0.4, 14.2), 'x'), 0)
    g.add('handle', 'rubber', revolve([(9.8, 0.9), (10.4, 1.25), (20.0, 1.25), (20.6, 1.0)], r(24, 8), (0, -0.4, 14.2), 'x'), 0.12)
    for k in range(6): g.detail('handle', 'gap', revolve, [(11.2 + k * 1.5, 1.27), (11.6 + k * 1.5, 1.27)], 24, (0, -0.4, 14.2), 'x', False)
    g.add('handle', 'alloy', revolve([(20.3, 1.0), (20.6, 1.5), (21.4, 1.5), (21.9, 0.9)], r(24, 8), (0, -0.4, 14.2), 'x'), 0.1)

    # The pack: three missiles between two steel collars.
    cx, cy, cz = CAPSULE
    for x, y in corners(TRIO): missile(g, 'pack', cx + x, cy + y, cz, r)
    for z in (-3.4, 1.6):
        g.add('pack', 'gunmetal', revolve([(cz + z, 2.6), (cz + z + 0.2, 3.15), (cz + z + 1.4, 3.15), (cz + z + 1.6, 2.6)], r(36, 9), (cx, cy, 0)), 0.08)
    g.detail('pack', 'steel', revolve, [(cz - 2.9, 3.17), (cz - 2.3, 3.17)], 36, (cx, cy, 0), 'z', False)
    return g


JOINTS = {'jaw_left': 'g0_bone34', 'jaw_right': 'g0_bone36', 'pack': 'g1_bone37'}  # all other parts: g0_bone33
SHINE = {'back': 13, 'plates': 16, 'deck': 16, 'cells': 20, 'butt': 13, 'bed': 14, 'jaw_left': 16, 'jaw_right': 16, 'hoops': 20, 'barrel': 13, 'prongs': 17, 'halves': 16, 'pack': 16}
DETAIL = {'back': 0.95, 'plates': 1.3, 'deck': 1.2, 'cells': 1.3, 'butt': 0.7, 'jaw_left': 1.2, 'jaw_right': 1.0, 'halves': 1.15, 'prongs': 1.0, 'barrel': 0.6, 'hoops': 0.8,
          'grip': 0.5, 'handle': 0.45, 'bed': 0.6, 'pack': 0.9}


def glass(name, deep, colour, core):
    """A green panel's panes (gun_kit's `glass` gives them their shades): lit glass, calm, a little darker behind."""
    n = sh.Nodes(name)
    parts = n.tree.nodes.new('ShaderNodeSeparateColor')
    n.tree.links.new(n('Attribute', attribute_name='glass'), parts.inputs[0])
    depth, along = parts.outputs[0], parts.outputs[1]
    c = n.mix(n.ramp(depth, 0.0, 0.7), deep, colour)
    c = n.mix(n.math('MULTIPLY', n.ramp(depth, 0.5, 1.0), n.ramp(along, 0.2, 1.0)), c, core)
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def cell_glass():
    """The two cells without their light: deep green, darker at the bottom, with a pale streak."""
    n = sh.Nodes('cell')
    pos = n('NewGeometry')
    high = n('SeparateXYZ', {'Vector': pos}, out=2)
    cloud = n('TexNoise', {'Vector': pos, 'Scale': 0.8, 'Detail': 3.0})
    t = n.math('ADD', n.math('MULTIPLY', n.math('SUBTRACT', high, CELL_FLOOR), 0.35), n.math('MULTIPLY', n.math('SUBTRACT', cloud, 0.5), 0.6))
    c = n.mix(n.ramp(t, 0.1, 0.9), (0.003, 0.014, 0.002), (0.030, 0.120, 0.012))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def materials():
    dark = gun.polished('gunmetal', (0.006, 0.0065, 0.0075), (0.021, 0.023, 0.026), (0.080, 0.087, 0.096), (0.34, 0.36, 0.39), 0.7, 0.24)
    alloy = gun.polished('alloy', (0.030, 0.034, 0.037), (0.078, 0.086, 0.092), (0.25, 0.27, 0.28), (0.80, 0.84, 0.86), 0.65)
    return {'gunmetal': dark, 'alloy': alloy, 'slate': dark,
            'steel': clean_metal('steel', (0.26, 0.28, 0.29), (0.40, 0.42, 0.43), 0.20, (0.92, 0.95, 0.96)),
            'black': sh.flat('black', (0.010, 0.011, 0.012)), 'white': sh.flat('white', (0.66, 0.72, 0.70)),
            'gap': sh.flat('gap', (0.005, 0.005, 0.006)), 'lip': sh.flat('lip', (0.36, 0.40, 0.40)), 'rubber': sh.rubber(),
            'green': glass('green', (0.004, 0.018, 0.003), (0.045, 0.190, 0.018), (0.22, 0.62, 0.08)),
            'green2': clean_metal('green2', (0.020, 0.095, 0.016), (0.040, 0.170, 0.026), 0.24, (0.30, 0.62, 0.22)),
            'cell': cell_glass(), 'lit': gun.lit('lit', (0.02, 0.14, 0.01), (0.16, 0.90, 0.07), (0.78, 1.0, 0.60))}


gun.SHAPE_COLOURS.update({'gunmetal': (0.055, 0.060, 0.066), 'alloy': (0.30, 0.32, 0.33), 'slate': (0.055, 0.060, 0.066), 'lit': (0.3, 1.0, 0.15), 'white': (0.8, 0.8, 0.8), 'black': (0.02, 0.02, 0.02), 'cell': (0.10, 0.45, 0.05)})


def held(part, o):
    pose('capsule' if part == 'pack' else part, o)


if __name__ == '__main__':
    # Third person: as the Phantom, measured from the Rocket Launcher's two meshes.
    gun.make('scorpion', build, materials, 'tex_0D93', JOINTS, SHINE, DETAIL, GUN_X, 10.0, (197.0, 0.0, 72.0), 0.55, spare=('pack',), pose=held, fine=True,
             lamps=((0.30, 1.0, 0.12), 45.0))
