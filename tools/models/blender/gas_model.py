# The gas weapon's gun, made from scratch in Blender (headless). make_gas.py runs this.
#
#   blender --background --factory-startup --python gas_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a Carrington Institute gun: clean off-white shells on a steel frame, with deep blue accents. It says
# what it does: a clear canister of green gas stands in an open bay in the middle of it, behind the wide
# launcher that throws the mines; the Igniter's slim barrel runs above both. The gas in the canister is a part on
# a joint that the SuperDragon doesn't use: the game code stretches it as high as mines are left (GasPoseGun).
#
# How it is made: with gun_kit.py's steps. The SuperDragon's skeleton animates it:
#   joint 33           the gun's body
#   joint 40           the launcher's magazine: the canister. The left hand takes it from below in its reload.
#   joint 41           the full one that the hand brings, SPARE_CAN further left
#   joint 39 and 42    the same for the Igniter's magazine, behind it
# The hands close round the grip (z 24 to 32) and the front grip (z 65 to 72).
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import grip_ring, lines, loft
from shredder_model import Gun, circle, rect, rings, screws

BARREL = 6.6                      # the Igniter's barrel, how high
LAUNCHER = 0.4                    # the launcher's middle, how high
CAN = (0.0, 0.0, 56.7)            # the canister's axis
CAN_WIDE = 2.75                   # its glass, half as wide
CAN_LOW, CAN_HIGH = -8.6, 1.6     # the glass goes from here to here (pd_gas.h kCanLow, kCanHigh)
SPARE_CAN, SPARE_MAG = 19.4, 23.9

sh.LETTERS.update({
    'C': [[(4, 6), (1, 6), (0, 5), (0, 1), (1, 0), (4, 0), (4, 1), (1.4, 1), (1, 1.4), (1, 4.6), (1.4, 5), (4, 5)]],
    'I': [[(1.4, 0), (1.4, 6), (2.6, 6), (2.6, 0)]],
    '3': [[(0, 6), (4, 6), (4, 5), (0, 5)], [(1.2, 2.6), (1.2, 3.5), (4, 3.5), (4, 2.6)], [(0, 0), (0, 1), (4, 1), (4, 0)], [(3, 1.2), (3, 2.4), (4, 2.4), (4, 1.2)], [(3, 3.7), (3, 4.8), (4, 4.8), (4, 3.7)]],
    '9': [[(4, 6), (4, 0), (3, 0), (3, 6)], [(0, 3), (0, 6), (2.8, 6), (2.8, 5), (1, 5), (1, 3)], [(0, 2), (0, 2.9), (2.8, 2.9), (2.8, 2)], [(0.4, 0), (0.4, 0.9), (2.8, 0.9), (2.8, 0)]],
})


def canister(g, part, dx, caps):
    """The gas: a clear tube between two steel caps, in a cage of four rods."""
    r = lambda h, l: h if g.high else l
    at = (CAN[0] + dx, 0.0, CAN[2])
    g.add(part, 'tube', revolve([(CAN_LOW - 0.1, CAN_WIDE - 0.45), (CAN_HIGH + 0.1, CAN_WIDE - 0.45)], r(64, 16), at, 'y', closed=False), 0)
    g.add(caps, 'steel', revolve([(CAN_HIGH - 0.1, 2.75), (CAN_HIGH, 3.1), (CAN_HIGH + 0.7, 3.1), (CAN_HIGH + 1.0, 2.8), (CAN_HIGH + 1.0, 1.4), (CAN_HIGH + 1.7, 1.3), (CAN_HIGH + 1.8, 0.05)], r(64, 16), at, 'y'), 0.08)
    g.add(caps, 'white', revolve([(-11.2, 0.05), (-11.2, 2.3), (-10.8, 2.8), (-9.4, 3.1), (-9.2, 3.1)], r(64, 16), at, 'y'), 0.10)
    g.add(caps, 'steel', revolve([(-9.25, 3.05), (-9.2, 3.2), (-8.6, 3.2), (CAN_LOW + 0.1, 2.75)], r(64, 16), at, 'y'), 0.06)
    g.detail(caps, 'blue', revolve, [(-10.35, 2.93), (-9.85, 3.04)], 64, at, 'y', False)
    for k in range(4):
        a = math.radians(45 + 90 * k)
        x, z, rod = at[0] + 2.95 * math.sin(a), at[2] + 2.95 * math.cos(a), 0.26
        g.add(caps, 'steel', rings([[(x + rod * math.cos(t), y, z + rod * math.sin(t)) for t in (math.tau * i / r(16, 4) for i in range(r(16, 4)))] for y in (CAN_LOW - 0.2, CAN_HIGH + 0.2)]), 0)


def magazine(g, part, dx):
    """The Igniter's: a slim white box, leaning forward as the SuperDragon's."""
    def cut(y, z, deep, wide):
        return [(dx + a, y, z + b) for a, b in ((wide, -deep + 0.6), (wide, deep - 0.6), (wide - 0.5, deep), (-wide + 0.5, deep), (-wide, deep - 0.6), (-wide, -deep + 0.6), (-wide + 0.5, -deep), (wide - 0.5, -deep))]
    g.add(part, 'white', rings([cut(-12.6, 47.0, 3.4, 1.35), cut(0.1, 44.7, 3.4, 1.35)]), 0.12)
    g.add(part, 'steel', rings([cut(-14.1, 47.2, 3.4, 1.35), cut(-13.6, 47.2, 3.75, 1.6), cut(-12.5, 47.0, 3.75, 1.6)]), 0.12)
    for s in (1, -1):
        f = gun.drawing((dx + s * 1.36, 0.1, 44.7), (0, 0, 1), (0, 1, -2.3 / 12.7), (s, 0, 0))
        # The rounds behind a window, and a line of blue.
        g.detail(part, 'gap', f.shapes, [rect(-2.0, 0.4, -11.4, -3.4)], 0.02)
        g.detail(part, 'brass', f.raised, [rect(-1.7, 0.1, -11.1 + k * 1.1, -10.35 + k * 1.1) for k in range(7)], 0.05)
        g.detail(part, 'blue', f.shapes, [rect(1.4, 2.0, -11.4, -3.4)], 0.02)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The steel frame that everything hangs on. Under the barrel it is the canister bay's roof.
    frame = [(13.0, 1.9, -1.6, 3.2, 0.7), (19.0, 2.4, -3.0, 3.4, 0.8), (36.0, 2.5, -3.4, 3.4, 0.8), (50.6, 2.5, -3.0, 3.4, 0.8), (52.0, 2.4, -1.6, 3.4, 0.8)]
    g.add('frame', 'steel', loft(*frame), 0.14)
    for z in (22.0, 39.5): g.detail('frame', 'gap', gun.seam, frame, z)
    for s in (1, -1):
        f = gun.flank(s, frame[1], frame[2])
        lines(g, 'frame', f, [[(23.4, 1.9), (36.6, 1.9), (38.2, 0.3), (38.2, -1.6)]], 0.16)
        g.detail('frame', 'black', f.shapes, [rect(24.0 + k * 1.25, 24.7 + k * 1.25, -1.9, 0.9) for k in range(6)], 0.02)
        screws(g, 'frame', f, [(20.6, 1.6), (20.6, -1.8), (34.2, -1.4)], 0.24)
        f = gun.flank(s, frame[2], frame[3])
        g.detail('frame', 'gap', f.shapes, [rect(41.4, 48.8, -1.9, 1.9)], 0.014)
        g.detail('frame', 'white', f.raised, [rect(41.6, 48.6, -1.7, 1.7)], 0.10)
        g.detail('frame', 'blue', gun.on_side(s, 2.5 + 0.10).shapes, [rect(42.2, 48.0, -1.1, -0.6)], 0.02)
        screws(g, 'frame', gun.on_side(s, 2.5 + 0.10), [(42.4, 0.9), (47.8, 0.9)], 0.2)
    g.add('frame', 'steel', loft((50.0, 1.5, 4.0, 8.4, 0.7), (63.6, 1.5, 4.0, 8.4, 0.7)), 0.12)

    # The stock: a white shell, cut open in the middle, with a rubber end.
    stock = [(7.4, 1.9, -5.4, 9.2, 1.0), (9.0, 2.3, -5.2, 9.4, 1.1), (13.0, 2.3, -2.6, 8.0, 1.0), (19.5, 2.2, -1.8, 5.8, 0.9)]
    g.add('stock', 'white', loft(*stock), 0.18)
    g.add('stock', 'rubber', loft((5.9, 1.7, -5.4, 9.2, 1.0), (6.5, 2.2, -5.9, 9.7, 1.1), (7.8, 2.3, -5.8, 9.6, 1.1)), 0.14)
    g.detail('stock', 'gap', gun.seam, stock, 10.6, 0.14)
    for s in (1, -1):
        f = gun.flank(s, stock[1], stock[2])
        g.detail('stock', 'blue', f.shapes, [[(11.3, -2.6), (12.1, -2.2), (12.1, 7.0), (11.3, 7.4)]], 0.02)
        f = gun.flank(s, stock[2], stock[3])
        g.detail('stock', 'gap', f.shapes, [[(13.8, 0.5), (18.6, 0.5), (18.6, 3.4), (13.8, 4.6)]], 0.02)
        g.detail('stock', 'steel', f.raised, [rect(14.2 + k * 1.1, 14.75 + k * 1.1, 0.8, 3.1) for k in range(4)], 0.08)

    # The housing: one long, smooth white shell with a level top, a blue band along its side, vents behind.
    cover = [(18.0, 1.9, 2.6, 6.2, 0.9), (24.0, 2.8, 2.4, 10.4, 1.7), (28.0, 3.0, 2.4, 11.6, 1.9), (44.0, 3.0, 2.4, 11.6, 1.9), (49.0, 2.8, 2.6, 10.0, 1.7), (50.6, 2.4, 3.0, 9.2, 1.5)]
    g.add('cover', 'white', loft(*cover), 0.24)
    for z in (27.2, 44.6): g.detail('cover', 'gap', gun.seam, cover, z, 0.15)
    for s in (1, -1):
        f = gun.flank(s, cover[2], cover[3])
        band = [(28.4, 3.5), (43.6, 3.5), (43.6, 4.9), (41.8, 6.0), (28.4, 6.0)]
        g.detail('cover', 'gap', f.shapes, [gun.grow(band, 0.13)], 0.014)
        g.detail('cover', 'blue', f.raised, [band], 0.09)
        if high:
            letters = sh.lettering('CI-39', 0, 0, 1.35)
            wide = max(u for stroke in letters for u, _ in stroke)
            face = gun.on_side(s, 3.0 + 0.10)
            g.detail('cover', 'paint', face.shapes, [[((29.6 + u) if s < 0 else (29.6 + wide - u), 4.1 + v) for u, v in stroke] for stroke in letters], 0.02)
            g.detail('cover', 'paint', face.shapes, [[(36.2 + k * 0.8, 4.1), (36.6 + k * 0.8, 4.1), (37.2 + k * 0.8, 5.45), (36.8 + k * 0.8, 5.45)] for k in range(3)], 0.02)
        # The Institute's mark: a ring round an upright lens.
        g.detail('cover', 'blue', f.shapes, [[(41.4 + rad * math.cos(a), 8.0 + rad * math.sin(a)) for rad, a in ((1.05, a0), (1.05, a1), (0.8, a1), (0.8, a0))] for a0, a1 in ((math.tau * k / 24, math.tau * (k + 1) / 24) for k in range(24))], 0.02)
        g.detail('cover', 'blue', f.shapes, [[(41.4, 7.3), (41.75, 8.0), (41.4, 8.7), (41.05, 8.0)]], 0.02)
        screws(g, 'cover', f, [(28.7, 7.2), (28.7, 9.0), (43.3, 9.0)], 0.2)
        f = gun.flank(s, cover[1], cover[2])
        g.detail('cover', 'black', f.shapes, [[(24.4 + k * 0.8, 4.0), (24.85 + k * 0.8, 4.0), (25.35 + k * 0.8, 7.4), (24.9 + k * 0.8, 7.4)] for k in range(3)], 0.02)
        # A row of lamps in the cut corner: what the player sees of it.
        f = gun.corner(s, cover[2], cover[3])
        gun.lamp(g, 'cover', f, [rect(30.0 + k * 2.4, 31.9 + k * 2.4, 1.0, 1.55) for k in range(4)], 0.04)
    # The top: a steel spine with a sight line.
    f = gun.on_top(11.6)
    g.detail('cover', 'gap', f.shapes, [rect(28.3, 43.7, -0.92, 0.92)], 0.012)
    g.add('cover', 'steel', loft((27.6, 0.62, 11.3, 11.8, 0.2), (28.4, 0.8, 11.3, 12.15, 0.3), (43.2, 0.8, 11.3, 12.15, 0.3), (44.0, 0.62, 11.3, 11.8, 0.2)), 0.06)
    f = gun.on_top(12.15)
    g.detail('cover', 'black', f.shapes, [rect(29.4 + k * 0.9, 29.8 + k * 0.9, -0.5, 0.5) for k in range(15)], 0.012)

    # The Igniter's barrel: slim, bare steel, a dark nozzle with a blue ring.
    axis = (0.0, BARREL, 0.0)
    g.add('barrel', 'steel', revolve([(62.0, 1.05), (80.4, 1.05)], r(48, 12), axis, closed=False), 0)
    g.add('barrel', 'gunmetal', revolve([(79.6, 1.1), (79.8, 1.55), (84.8, 1.55), (85.4, 1.3), (85.4, 0.7), (82.5, 0.55), (82.4, 0.03)], r(48, 14), axis, closed=False), 0.07)
    g.detail('barrel', 'blue', revolve, [(80.5, 1.57), (81.1, 1.57)], 48, axis, 'z', False)
    for k in range(3): g.detail('barrel', 'black', revolve, [(82.0 + k * 0.8, 1.57), (82.35 + k * 0.8, 1.57)], 48, axis, 'z', False)

    # The launcher: a wide tube in a white nose that also holds the barrel; the canister's gas goes in behind.
    nose = [(63.0, 2.7, -3.2, 8.6, 1.3), (63.8, 3.1, -3.5, 8.9, 1.5), (74.0, 3.1, -3.3, 8.5, 1.5), (77.0, 2.6, -2.7, 7.9, 1.3)]
    g.add('nose', 'white', loft(*nose), 0.22)
    for z in (65.2, 73.0): g.detail('nose', 'gap', gun.seam, nose, z, 0.14)
    for s in (1, -1):
        f = gun.flank(s, nose[1], nose[2])
        band = [(65.8, 3.5), (72.4, 3.5), (72.4, 6.0), (67.0, 6.0), (65.8, 4.9)]
        g.detail('nose', 'gap', f.shapes, [gun.grow(band, 0.13)], 0.014)
        g.detail('nose', 'blue', f.raised, [band], 0.09)
        g.detail('nose', 'black', f.shapes, [rect(66.4 + k * 1.3, 67.1 + k * 1.3, -0.9, 2.3) for k in range(5)], 0.02)
        screws(g, 'nose', f, [(64.5, -1.2), (64.5, 6.4), (73.6, 6.0)], 0.2)
    low = (0.0, LAUNCHER, 0.0)
    g.add('launcher', 'steel', revolve([(76.0, 2.45), (76.2, 2.75), (79.0, 2.75), (79.2, 3.05), (80.6, 3.05), (80.9, 2.8), (80.9, 2.25)], r(64, 18), low, closed=False), 0.08)
    g.add('launcher', 'gunmetal', revolve([(80.85, 2.3), (76.4, 2.1), (76.3, 0.04)], r(64, 18), low, closed=False), 0)
    g.detail('launcher', 'blue', revolve, [(77.2, 2.77), (77.9, 2.77)], 64, low, 'z', False)
    g.detail('launcher', 'green', revolve, [(76.45, 1.5), (76.46, 0.05)], 48, low, 'z', False)
    # The bay's floor pipe: from the frame, past the canister, to the launcher, on the right side only.
    g.add('frame', 'gunmetal', revolve([(51.0, 0.5), (64.0, 0.5)], r(24, 8), (-2.0, 3.2, 0.0), closed=False), 0)
    g.add('frame', 'steel', loft((50.8, 2.7, 2.8, 4.8, 0.6), (62.8, 2.7, 2.8, 4.8, 0.6)), 0.14)   # what the canister plugs into

    # The magazine's well, the grip with its guard, and the front grip.
    g.add('well', 'white', rings([[(a, y, z + b) for a, b in ((2.1, -d + 0.8), (2.1, d - 0.8), (1.5, d), (-1.5, d), (-2.1, d - 0.8), (-2.1, -d + 0.8), (-1.5, -d), (1.5, -d))] for y, z, d in ((-5.4, 45.7, 4.5), (-5.0, 45.6, 4.9), (-2.4, 45.2, 5.0))]), 0.14)
    grip = [(-2.4, 29.4, 3.0, 1.5), (-5.0, 29.0, 2.6, 1.5), (-9.0, 27.8, 2.4, 1.55), (-13.4, 26.3, 2.6, 1.6), (-14.6, 25.9, 2.8, 1.7), (-15.2, 25.7, 2.5, 1.5)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.22) for y, z, d, w in grip][::-1]), 0.12)
    g.add('grip', 'gunmetal', gun.bar([(37.4, -3.2, 1.0, 0.0), (37.2, -5.6, 1.0, 0.3), (35.8, -6.9, 0.4, 1.0), (32.6, -7.2, 0.0, 1.0), (30.6, -7.0, -0.2, 1.0)], 0.6, 0.3), 0.06)
    g.add('grip', 'steel', gun.bar([(33.6, -3.0, 1.0, 0.0), (33.9, -4.4, 1.0, 0.1), (34.5, -5.7, 0.9, 0.4)], 0.4, 0.35), 0.05)
    fore = [(-3.0, 69.6, 2.7, 1.5), (-5.6, 69.3, 2.3, 1.5), (-8.8, 68.4, 2.2, 1.5), (-10.4, 67.8, 2.4, 1.6), (-11.0, 67.6, 2.1, 1.4)]
    g.add('fore', 'rubber', rings([grip_ring(z, y, d, w, 0.15) for y, z, d, w in fore][::-1]), 0.12)

    canister(g, 'can', 0.0, 'can_caps')
    canister(g, 'spare_can', SPARE_CAN, 'spare_can_caps')
    magazine(g, 'mag', 0.0)
    magazine(g, 'spare_mag', SPARE_MAG)
    # The gas as others see it. (In the player's own hands the game code draws it.)
    # The gas. The one in the hand is always full, and so is the one others see.
    for part, dx in (('gas', 0.0), ('spare_gas', SPARE_CAN)):
        g.add(part, 'green', revolve([(CAN_LOW, CAN_WIDE + 0.12), (CAN_HIGH, CAN_WIDE + 0.12)], r(64, 16), (dx, 0.0, CAN[2]), 'y', closed=False), 0)
        g.detail(part, 'pale', revolve, [(CAN_HIGH - 0.25, CAN_WIDE + 0.14), (CAN_HIGH, CAN_WIDE + 0.14)], 64, (dx, 0.0, CAN[2]), 'y', False)
    return g


SPARES = ('spare_gas', 'spare_can', 'spare_can_caps', 'spare_mag')
GAS_JOINT = 38      # a mark: make_gas.py puts these points on another joint


def gas_bends(p):
    """The gas in the gun moves with its own joint, the rest of the canister with the magazine's."""
    away = math.hypot(p[0] - CAN[0], p[2] - CAN[2])
    return {GAS_JOINT: 1.0} if CAN_WIDE + 0.06 < away < CAN_WIDE + 0.18 and CAN_LOW - 0.05 < p[1] < CAN_HIGH + 0.05 else {}


JOINTS = {'gas': 'g4_bone40', 'can': 'g4_bone40', 'can_caps': 'g4_bone40', 'spare_can': 'g2_bone41', 'spare_gas': 'g2_bone41', 'spare_can_caps': 'g2_bone41', 'mag': 'g3_bone39', 'spare_mag': 'g1_bone42'}
SHINE = {'frame': 36, 'cover': 8, 'stock': 8, 'nose': 8, 'well': 8, 'barrel': 40, 'launcher': 36, 'can': 24, 'can_caps': 30, 'spare_can': 24, 'spare_can_caps': 30, 'mag': 8, 'spare_mag': 8}
DETAIL = {'frame': 0.95, 'stock': 0.7, 'cover': 1.3, 'nose': 1.0, 'barrel': 0.8, 'launcher': 0.8, 'well': 0.5, 'grip': 0.5, 'fore': 0.5, 'can': 0.4, 'can_caps': 0.8,
          'spare_can': 0.4, 'spare_can_caps': 0.7, 'mag': 0.6, 'spare_mag': 0.6, 'gas': 0.4, 'spare_gas': 0.6}


def gas():
    """Glowing gas in a glass: soft clouds, from deep to pale green."""
    n = sh.Nodes('green')
    cloud = n('TexNoise', {'Vector': n('NewGeometry'), 'Scale': 0.45, 'Detail': 4.0, 'Roughness': 0.55})
    c = n.mix(n.ramp(cloud, 0.32, 0.55), (0.03, 0.16, 0.008), (0.16, 0.60, 0.035))
    c = n.mix(n.ramp(cloud, 0.55, 0.75), c, (0.50, 0.95, 0.20))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def materials():
    steel = gun.clean('steel', (0.36, 0.37, 0.39), 0.24, (0.85, 0.87, 0.9))
    return {'white': gun.clean('white', (0.60, 0.61, 0.59), 0.32, (0.95, 0.96, 0.95), metallic=0.0), 'steel': steel,
            'blue': gun.clean('blue', (0.010, 0.035, 0.20), 0.25, (0.10, 0.20, 0.55), metallic=0.0),
            'gunmetal': gun.clean('gunmetal', (0.02, 0.02, 0.023), 0.24, (0.2, 0.2, 0.22), metallic=0.0),
            'brass': gun.clean('brass', (0.55, 0.36, 0.10), 0.25, (0.95, 0.75, 0.35)),
            'tube': gun.clean('tube', (0.020, 0.040, 0.022), 0.10, (0.35, 0.50, 0.38), metallic=0.0),
            'green': gas(), 'pale': sh.flat('pale', (0.75, 1.0, 0.55)), 'paint': sh.flat('paint', (0.75, 0.78, 0.80)),
            'black': sh.flat('black', (0.008, 0.008, 0.010)), 'gap': sh.flat('gap', (0.004, 0.004, 0.005)), 'lip': sh.flat('lip', (0.12, 0.12, 0.125)), 'rubber': sh.rubber(),
            'lit': gun.lit('lit', (0.05, 0.25, 0.02), (0.25, 0.80, 0.08), (0.80, 1.0, 0.55))}


gun.SHAPE_COLOURS.update({'white': (0.75, 0.76, 0.74), 'steel': (0.33, 0.35, 0.38), 'blue': (0.02, 0.06, 0.32), 'gunmetal': (0.03, 0.03, 0.035), 'tube': (0.05, 0.12, 0.05), 'green': (0.2, 0.75, 0.06), 'brass': (0.6, 0.4, 0.1)})

if __name__ == '__main__':
    # Third person: measured from the SuperDragon's two meshes.
    gun.make('gas', build, materials, 'tex_0D9D', JOINTS, SHINE, DETAIL, 0.0, 8.35, (350.6, -2.5, -31.7), 0.6, spare=SPARES, hidden=SPARES, fine=True,
             lamps=((0.35, 1.0, 0.12), 3.0), weights={'g4_bone40': (40, gas_bends)})
