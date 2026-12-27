# The Pulsar's gun, made from scratch in Blender (headless). make_pulsar.py runs this.
#
#   blender --background --factory-startup --python pulsar_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a compact dataDyne launcher in the RC-P120's colours: a clean, near-black body and polished
# silver, without a scratch. The orbs lie in a row in an open rack on top of the housing; the front one goes
# through the feed's hood into a short, fat barrel. The orbs in the rack and the lights are drawn by the game
# code (src/main.cpp, "The Pulsar's gun"): their colour changes with the function. What it draws can't be
# hidden by the gun, so nothing may stand between the player's eye and those places.
#
# How it is made: with gun_kit.py's steps. The RC-P120's skeleton animates it:
#   joint 33           the gun's body
#   joint 34           the charging handle: the hand pulls it back 5.7 at the end of a reload. Its fingers
#                      close at x 2 to 7, y 3 to 9, z 3 to 15, so nothing else may be there.
#   joint 39           the magazine under the stock
#   joint 40           the full one that the left hand brings in a reload, SPARE further left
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
RACK = 9.45                      # how high the middles of the orbs in the rack are (pd_pulsar.h kRackHigh)
ORBS = (1.6, -1.9, -5.4, -8.9)  # where they lie; the first one goes first (pd_pulsar.h kOrbsAt)
ORB = 1.6                        # their size (pd_pulsar.h kOrbInRack)
SPARE = 20.4                     # how much further left the one in the hand is

sh.LETTERS.update({
    'D': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1.3, 6), (3, 6), (4, 5), (4, 1), (3, 0), (1.3, 0), (1.3, 1), (2.7, 1), (3, 1.4), (3, 4.6), (2.7, 5), (1.3, 5)]],
    '4': [[(0, 6), (1, 6), (1, 3), (0, 3)], [(0, 2), (0, 3), (3, 3), (3, 2)], [(3, 0), (3, 6), (4, 6), (4, 0)]],
    'E': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1.3, 5), (1.3, 6), (4, 6), (4, 5)], [(1.3, 2.6), (1.3, 3.5), (3.3, 3.5), (3.3, 2.6)], [(1.3, 0), (1.3, 1), (4, 1), (4, 0)]],
})


def ring_steps(z, half, low, high):
    """A band round the barrel with cut edges."""
    return [(z - half, low), (z - half + 0.25, high), (z + half - 0.25, high), (z + half, low)]


def magazine(g, part, dx, bright):
    """The box that goes up into the stock. The player sees it in the hand, in a reload."""
    block = [(-7.4, 1.5, 2.9, 0.0), (2.4, 1.5, 2.9, 0.0)]
    g.add(part, 'gunmetal', rings([[(dx + a, h, -21.7 + z) for a, z in ((w, -d + 0.5), (w, d - 0.5), (w - 0.5, d), (-w + 0.5, d), (-w, d - 0.5), (-w, -d + 0.5), (-w + 0.5, -d), (w - 0.5, -d))] for h, w, d, _ in block]), 0.10)
    g.add(bright, 'silver', rings([[(dx + a * k, h, -21.7 + z * k) for a, z in ((1.9, -3.4), (1.9, 3.4), (-1.9, 3.4), (-1.9, -3.4))] for h, k in ((-8.4, 0.86), (-7.9, 1.0), (-6.6, 1.0))]), 0.12)
    for side in (1, -1):
        f = gun.on_side(side, side * dx + 1.52)
        g.detail(part, 'black', f.shapes, [rect(-23.6, -19.8, -5.6, 1.4)], 0.015)
        g.detail(part, 'gunmetal', f.raised, [rect(-23.3, -20.1, -5.2 + k * 1.3, -4.4 + k * 1.3) for k in range(5)], 0.12)


def orb(g, centre, size):
    """An orb as the game code draws it (pd_pulsar.h, "naval mine"): twelve pentagonal plates round a ball
    of light, a stud on each. In the game's version it is a plain ball with this baked on."""
    ball = lambda r, n, m: revolve([(-r * math.cos(math.pi * k / n), max(0.02, r * math.sin(math.pi * k / n))) for k in range(n + 1)], m, centre, 'y', closed=False)
    if not g.high:
        g.add('orbs', 'gunmetal', ball(size, 6, 10), 0)
        return
    g.add('orbs', 'energy', ball(size * 0.9, 24, 40), 0)
    a, b = 0.5257311, 0.8506508
    upright = lambda p: (p[0] * b - p[1] * a, p[0] * a + p[1] * b, p[2])  # one stud up, one down
    middles = [Vector(upright(p)) for s in (a, -a) for t in (b, -b) for p in ((s, t, 0), (0, s, t), (t, 0, s))]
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

    # The housing: black, faceted, with a level top for the rack.
    cover = [(-19.0, 2.5, 3.2, 6.5, 0.8), (-16.0, 3.2, 2.2, 7.4, 1.2), (-7.0, 3.4, 1.4, 7.75, 1.4), (2.6, 3.4, 1.2, 7.75, 1.4), (5.0, 3.2, 1.4, 7.5, 1.4)]
    g.add('cover', 'alloy', gun.hard(loft(*cover), 25), 0.14)
    for z in (-15.0, -11.4, 1.7): g.detail('cover', 'gap', gun.seam, cover, z, 0.16)
    for s in (1, -1):
        # The corner: the groove of the light, screws beside its ends.
        for a, b, z0, z1 in ((1, 2, -11.0, -7.0), (2, 3, -7.0, 1.2)):
            f = gun.corner(s, cover[a], cover[b])
            g.detail('cover', 'gap', f.shapes, [rect(z0, z1, 0.76, 1.20)], 0.02)
        # The side: the marking on a raised plate, a row of slots, and a screw in each corner.
        f = gun.flank(s, cover[2], cover[3])
        plate_ = [(-6.5, 2.1), (-6.5, 5.3), (-5.9, 5.9), (0.6, 5.9), (1.2, 5.3), (1.2, 2.7), (0.6, 2.1)]
        g.detail('cover', 'gap', f.shapes, [gun.grow(plate_, 0.12)], 0.012)
        g.detail('cover', 'gunmetal', f.raised, [plate_], 0.12)
        if high:
            letters = sh.lettering('DD-4E', 0, 0, 1.5)
            wide = max(u for stroke in letters for u, _ in stroke)
            g.detail('cover', 'white', f.shapes, [[((-5.6 + u) if s < 0 else (-5.6 + wide - u), 3.9 + v) for u, v in stroke] for stroke in letters], 0.14)
        g.detail('cover', 'white', f.shapes, [[(-5.6 + k * 0.62, 2.7), (-5.3 + k * 0.62, 2.7), (-4.9 + k * 0.62, 3.4), (-5.2 + k * 0.62, 3.4)] for k in range(8)], 0.14)
        screws(g, 'cover', gun.drawing((s * (3.4 + 0.13), 0, 0), (0, 0, 1), (0, 1, 0), (s, 0, 0)), [(-6.0, 2.6), (-6.0, 5.4), (0.7, 2.6), (0.7, 5.4)], 0.24)
        f = gun.flank(s, cover[1], cover[2])
        g.detail('cover', 'gap', f.shapes, [[(-14.4, 3.0), (-14.0, 2.6), (-8.0, 2.6), (-7.6, 3.0), (-7.6, 3.2), (-8.0, 2.8), (-14.0, 2.8), (-14.4, 3.2)]], 0.02)
        g.detail('cover', 'black', f.shapes, [rect(-13.6 + k * 0.95, -13.1 + k * 0.95, 3.6, 5.6) for k in range(6)], 0.02)
        screws(g, 'cover', f, [(-14.2, 5.6), (-14.2, 2.0), (-7.8, 5.6)], 0.24)

    # The rack on it: a dark bed with a seat for each orb, between two low silver rails.
    f = gun.on_top(7.76)
    g.detail('cover', 'black', f.shapes, [[(-10.7, -1.75), (3.4, -1.75), (3.4, 1.75), (-10.7, 1.75)]], 0.01)
    for z in ORBS:
        g.detail('cover', 'gunmetal', f.shapes, [circle(z, 0.0, 1.35, 28)], 0.03)
        g.detail('cover', 'gap', f.shapes, [circle(z, 0.0, 1.0, 24)], 0.05)
    for s in (1, -1):
        g.add('silver', 'silver', gun.hard(rings([[(s * (1.72 + a), 7.6 + h, z) for a, h in ((0.0, 0.0), (0.0, t), (0.28, t), (0.42, t - 0.15), (0.42, 0.0))] for z, t in ((-11.2, 0.2), (-10.4, 0.62), (3.2, 0.62), (4.0, 0.3))]), 25), 0.05)
        top = gun.on_top(8.23)
        screws(g, 'silver', top, [(z, s * 1.93) for z in (-10.0, -7.15, -3.65, -0.15, 2.9)], 0.13)
    # The feed's hood: the front orb goes under it into the barrel.
    hood = [(3.7, 1.95, 6.8, 9.9, 0.9), (4.5, 2.0, 6.8, 9.9, 0.9), (7.4, 1.7, 6.4, 7.8, 0.6)]
    g.add('cover', 'alloy', gun.hard(loft(*hood), 25), 0.10)
    g.detail('cover', 'gap', gun.seam, hood, 5.0, 0.14)
    f = gun.crown(hood[1], hood[2])
    g.detail('cover', 'black', f.shapes, [rect(5.5 + k * 0.55, 5.8 + k * 0.55, -0.75, 0.75) for k in range(3)], 0.02)
    screws(g, 'cover', gun.on_side(1, 2.0), [(4.2, 8.4)], 0.2)

    # The silver shroud over the barrel's root, slotted as the RC-P120's. The charging handle runs in the slot
    # on its corner.
    shroud = [(4.4, 3.5, 0.0, 7.55, 1.75), (5.0, 3.62, -0.2, 7.6, 1.8), (13.6, 3.6, -1.0, 6.95, 1.8), (14.4, 3.45, -0.9, 6.75, 1.75)]
    g.add('silver', 'silver', gun.hard(loft(*shroud), 25), 0.12)
    g.detail('silver', 'gap', gun.seam, shroud, 5.5, 0.12)
    for s in (1, -1):
        f = gun.corner(s, shroud[1], shroud[2])
        g.detail('silver', 'gap', f.shapes, [rect(6.0, 13.0, 0.85, 1.70)], 0.03)
        f = gun.flank(s, shroud[1], shroud[2])
        g.detail('silver', 'black', f.shapes, [[(6.4 + k * 1.35, 2.0), (6.95 + k * 1.35, 2.0), (7.95 + k * 1.35, 4.2), (7.4 + k * 1.35, 4.2)] for k in range(4)], 0.03)
        screws(g, 'silver', f, [(6.1, 4.5), (13.0, 1.0)], 0.24)
    f = gun.crown(shroud[1], shroud[2])
    g.detail('silver', 'black', f.shapes, [[(8.3 + k * 1.3, e * 0.15), (8.8 + k * 1.3, e * 0.15), (9.6 + k * 1.3, e * 1.2), (9.1 + k * 1.3, e * 1.2)] for k in range(3) for e in (1, -1)], 0.03)

    # The charging handle, on the bolt's joint: a stem out of the slot and a grooved knob for the fingers.
    g.add('handle', 'gunmetal', rings([[(x + a * 0.55, y + b * 0.45, 12.0 + c) for a, b, c in ((0.6, -0.8, -0.75), (0.6, -0.8, 0.75), (-0.6, 0.8, 0.75), (-0.6, 0.8, -0.75))] for x, y in ((2.1, 5.5), (4.0, 7.0))]), 0.08)
    knob = [(0.0, 0.5), (0.0, 0.8), (0.25, 0.95), (1.9, 0.95), (2.15, 0.75), (2.15, 0.05)]
    turned = lambda steps: rings([[(3.7 + 0.80 * u + 0.60 * r_ * math.cos(a), 6.75 + 0.60 * u - 0.80 * r_ * math.cos(a), 12.0 + r_ * math.sin(a)) for u, r_ in steps] for a in (math.tau * k / r(32, 8) for k in range(r(32, 8) + 1))], False)
    g.add('handle', 'silver', turned(knob), 0.04)
    if high:
        for k in range(4): g.detail('handle', 'gap', turned, [(0.45 + k * 0.4, 0.97), (0.60 + k * 0.4, 0.97)])

    # The barrel: dark, fat, two silver coil rings, a flared mouth. The light lies in the groove round each.
    g.add('barrel', 'gunmetal', revolve([(14.3, 3.2), (14.35, 3.45), (22.0, 3.45)], r(72, 18), (0, BORE, 0), closed=False), 0.06)
    for z in (16.4, 19.2):
        g.add('silver', 'silver', revolve(ring_steps(z, 0.95, 3.5, 4.35), r(72, 18), (0, BORE, 0)), 0.07)
        g.detail('silver', 'gap', revolve, [(z - 0.26, 4.37), (z + 0.26, 4.37)], 72, (0, BORE, 0), 'z', False)
    for z in (15.1, 17.8, 20.5):
        for i in range(12):
            a = math.radians(i * 30)
            f = gun.drawing((3.46 * math.sin(a), BORE + 3.46 * math.cos(a), z), (0, 0, 1), (math.cos(a), -math.sin(a), 0), (math.sin(a), math.cos(a), 0))
            g.detail('barrel', 'black', f.shapes, [rect(-0.35, 0.35, -0.5, 0.5)], 0.02)
    g.add('silver', 'silver', revolve([(21.4, 3.5), (21.9, 4.3), (22.8, 4.75), (25.6, 5.05), (26.4, 4.8), (26.5, 3.9), (25.6, 3.35)], r(72, 20), (0, BORE, 0), closed=False), 0.08)
    g.add('mouth', 'gunmetal', revolve([(25.7, 3.4), (24.6, 3.0), (20.6, 2.9), (20.5, 0.05)], r(72, 20), (0, BORE, 0), closed=False), 0)
    g.detail('silver', 'gap', revolve, [(23.2, 4.85), (23.72, 4.90)], 72, (0, BORE, 0), 'z', False)
    for i in range(12):           # notches and screws round the mouth, in turn
        a = math.radians(i * 30)
        f = gun.drawing((4.97 * math.sin(a), BORE + 4.97 * math.cos(a), 24.9), (0, 0, 1), (math.cos(a), -math.sin(a), 0), (math.sin(a), math.cos(a), 0))
        if i % 2: screws(g, 'silver', f, [(0.0, 0.0)], 0.26)
        else: g.detail('silver', 'black', f.shapes, [rect(-0.7, 0.8, -0.5, 0.5)], 0.03)

    # The stock's sides: a long groove and two screws.
    for s in (1, -1):
        f = gun.flank(s, frame[1], frame[2])
        lines(g, 'frame', f, [[(-23.8, 4.4), (-19.6, 4.4), (-18.6, 3.4), (-18.6, 0.4)]], 0.16)
        screws(g, 'frame', f, [(-23.6, 0.0), (-19.4, 0.0)], 0.3)

    # Below: the fore-end, the grip and its guard, where the RC-P120's are.
    fore = [(3.0, 2.2, -5.2, -1.2, 0.8), (5.4, 2.6, -6.0, -0.8, 1.0), (17.0, 2.4, -5.8, -0.8, 1.0), (21.6, 1.6, -4.0, -0.9, 0.7)]
    g.add('fore', 'rubber', loft(*fore), 0.14)
    for k in range(8): g.detail('fore', 'gap', gun.seam, fore, 6.2 + k * 1.3, 0.35)
    grip = [(-1.4, -5.6, 2.9, 1.6), (-3.6, -5.9, 2.6, 1.5), (-6.4, -6.9, 2.4, 1.6), (-9.2, -8.2, 2.5, 1.7), (-10.4, -8.6, 2.7, 1.8), (-10.9, -8.8, 2.4, 1.5)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.22) for y, z, d, w in grip][::-1]), 0.12)
    g.add('grip', 'gunmetal', gun.bar([(-3.4, -1.5, 0.0, 1.0), (0.4, -1.8, 0.5, 0.8), (1.0, -3.4, 1.0, 0.0), (-0.6, -4.6, 0.2, -1.0), (-3.8, -4.4, -0.1, -1.0)], 0.6, 0.28), 0.06)
    g.add('grip', 'silver', gun.bar([(-1.9, -1.5, 1.0, 0.0), (-1.4, -2.8, 1.0, 0.1), (-1.0, -3.7, 0.9, 0.4)], 0.4, 0.35), 0.05)

    magazine(g, 'box', 0.0, 'box_silver')
    magazine(g, 'spare', SPARE, 'spare_silver')
    # The orbs as others see them, in a colour that goes with both functions. (In the player's own hands
    # the game code draws them.)
    for z in ORBS: orb(g, (0.0, RACK, z), ORB)
    return g


JOINTS = {'handle': 'g0_bone34', 'box': 'g1_bone39', 'box_silver': 'g1_bone39', 'spare': 'g2_bone40', 'spare_silver': 'g2_bone40'}  # all other parts: g0_bone33
# How strongly each part mirrors the room: the RC-P120's own numbers, 10 for its black and 40 for its silver.
SHINE = {'frame': 10, 'cover': 10, 'barrel': 10, 'mouth': 10, 'stock': 6, 'box': 10, 'spare': 10, 'orbs': 14, 'silver': 40, 'handle': 40, 'box_silver': 40, 'spare_silver': 40}
DETAIL = {'frame': 0.55, 'stock': 0.45, 'cover': 1.35, 'barrel': 0.9, 'mouth': 0.7, 'fore': 0.5, 'grip': 0.45, 'box': 0.45, 'spare': 0.6, 'orbs': 0.6, 'handle': 1.0,
          'silver': 1.0, 'box_silver': 0.4, 'spare_silver': 0.6}


def materials():
    black = gun.clean('gunmetal', (0.010, 0.010, 0.011), 0.20, (0.13, 0.13, 0.14), metallic=0.0)
    return {'gunmetal': black, 'alloy': gun.clean('alloy', (0.016, 0.016, 0.017), 0.16, (0.20, 0.20, 0.21), metallic=0.0),
            'silver': gun.clean('silver', (0.48, 0.49, 0.52), 0.13, (1.0, 1.0, 1.0)),
            'steel': gun.clean('steel', (0.30, 0.30, 0.32), 0.25, (0.5, 0.5, 0.5)),  # the screws
            'black': sh.flat('black', (0.006, 0.006, 0.007)), 'white': sh.flat('white', (0.80, 0.80, 0.80)),
            'gap': sh.flat('gap', (0.003, 0.003, 0.003)), 'lip': sh.flat('lip', (0.12, 0.12, 0.125)), 'rubber': sh.rubber(),
            # The panes are grey glass: the game code lights them in the function's colour.
            'lit': gun.lit('lit', (0.05, 0.05, 0.055), (0.16, 0.16, 0.17), (0.32, 0.32, 0.34)),
            'energy': gun.lit('energy', (1.0, 0.98, 0.85), (1.0, 0.98, 0.85), (1.0, 0.98, 0.85))}


gun.SHAPE_COLOURS.update({'gunmetal': (0.03, 0.03, 0.03), 'alloy': (0.05, 0.05, 0.055), 'silver': (0.7, 0.7, 0.72), 'lit': (0.9, 0.9, 0.7), 'white': (0.8, 0.8, 0.8), 'black': (0.02, 0.02, 0.02), 'energy': (1.0, 1.0, 0.8)})

if __name__ == '__main__':
    # Third person: measured from the RC-P120's two meshes. The eye: from a screenshot of it.
    gun.make('pulsar', build, materials, 'tex_0D9C', JOINTS, SHINE, DETAIL, 0.0, 9.98, (6.6, 4.0, 18.0), 0.6, spare=('spare', 'spare_silver'), hidden=('spare', 'spare_silver'), fine=True,
             eye=(11.2, 16.5, -28.5, 65.5, 0.0), tp_only=('orbs',))
