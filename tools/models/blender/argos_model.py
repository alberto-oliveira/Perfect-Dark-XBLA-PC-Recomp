# The Argos R1's launcher, made from scratch in Blender (headless). make_argos.py runs this.
#
#   blender --background --factory-startup --python argos_model.py -- <out dir> [--quick] [--no-render] [--shape] [--review <version>]
#
# The design: dataDyne, and a device rather than a gun (the user's wish, with the Drone's launcher as the example): no
# receiver, barrel or stock. The next spider sits large and open on a low sled, right before the player. Four jointed
# arms hold it, with balls of light at their elbows like those at its own knees. Before it a short ramp with lights that
# lead forward. Below, behind the grip, a round canister with two more spiders, whose eyes show through its windows.
#
# How it is made: with gun_kit.py's steps and argos_spider_model.py's spider. The AR34's skeleton animates it:
#   joint 33   the body
#   joint 38   the magazine, behind the grip
#   joint 39   the full one that the hand brings, in the game's rest pose SPARE away
# The game's gun has its middle at x = 28.4; here it is 0.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import argos_spider_model as spider
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gas_model import boss, recess
from gun_kit import grip_ring, hard, loft
from mathutils import Vector
from shredder_model import Gun, rect, rings, screws

GUN_X = 28.4
SPARE = (18.17, 0.72, 24.58)        # joint 39 minus joint 38
CRADLE = (0.0, 3.6, 0.5)            # the middle of the folded spider (src/pd_argos.h)
SMALL = 0.95                        # the spider in the launcher: this much of its real size
CAN = (0.0, -18.8)                  # the canister's axis, upright: x and z


sh.LETTERS.update({
    'R': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1, 5), (1, 6), (3.4, 6), (4, 5.4), (4, 5)], [(3, 5), (4, 5), (4, 3), (3, 3)], [(1, 2.2), (1, 3.1), (4, 3.1), (3.4, 2.2)], [(1.7, 2.3), (2.9, 2.3), (4.1, 0), (2.9, 0)]],
    '1': [[(1.6, 0), (1.6, 6), (2.6, 6), (2.6, 0)], [(0.6, 4.6), (1.6, 6), (1.6, 4.8), (1.1, 4.1)]],
})


def limb(a, b, wide, deep):
    """A tapered beam from a to b, `wide` across (along the gun) and `deep` in the plane it bends in: (at a, at b)."""
    a, b = Vector(a), Vector(b)
    way = (b - a).normalized()
    along = Vector((0, 0, 1))
    out = way.cross(along).normalized()
    cuts = []
    for p, w, d in ((a, wide[0], deep[0]), (a.lerp(b, 0.25), wide[0] * 1.08, deep[0] * 1.08), (b, wide[1], deep[1])):
        cuts.append([tuple(p + along * w * u + out * d * v) for u, v in ((1, -0.5), (1, 0.5), (0.5, 1), (-0.5, 1), (-1, 0.5), (-1, -0.5), (-0.5, -1), (0.5, -1))])
    return rings(cuts)


def canister(g, part, move=(0.0, 0.0, 0.0)):
    """The two spare spiders: a round can with a rounded foot, an eye in a window for each."""
    x, y, z = CAN[0] + move[0], move[1], CAN[1] + move[2]
    r = lambda h, l: h if g.high else l
    at = (x, y, z)
    can = [(-24.6, 0.1), (-24.6, 2.6), (-23.8, 4.0), (-22.6, 4.6), (-10.2, 4.6), (-9.4, 4.0), (-9.4, 0.1)]
    g.add(part, 'gunmetal', revolve(can if g.high else [can[k] for k in (0, 1, 3, 4, 6)], r(56, 14), at, 'y', closed=False), 0.1)
    for low, high_ in ((-23.2, -21.8), (-16.6, -15.6), (-11.4, -10.4)):
        g.add(part, 'alloy', revolve([(low, 4.4), (low + 0.15, 4.95), (high_ - 0.15, 4.95), (high_, 4.4)], r(56, 14), at, 'y', closed=False), 0.04)
    for y0 in (-13.5, -19.2):
        # The window is towards the front and the left, where the player and whoever is before the gun can see it.
        eye = (x, y + y0, z + 4.2)
        g.add(part, 'steel', revolve([(-0.6, 2.1), (0.7, 2.1), (0.9, 1.8), (0.4, 1.5)], r(40, 10), eye, closed=False), 0)
        g.add(part, 'lens', revolve([(0.35, 1.55), (0.8, 1.1), (1.0, 0.5), (1.05, 0.02)] if g.high else [(0.35, 1.55), (0.8, 1.1), (1.05, 0.02)], r(40, 10), eye, closed=False), 0)
        for turn in (60, 120, 240, 300):        # upright slits round the rest
            a = math.radians(turn)
            n = (math.sin(a), 0, math.cos(a))
            f = gun.drawing((x + 4.62 * n[0], y + y0, z + 4.62 * n[2]), (0, 1, 0), (n[2], 0, -n[0]), n)
            g.detail(part, 'gap', f.shapes, [rect(-1.5, 1.5, -0.95 + k * 0.7, -0.45 + k * 0.7) for k in range(3)], 0.03)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The sled: low and flat, a wedge that is open in the middle, where the spider sits.
    sled = [(-26.0, 3.4, -5.6, -1.4, 1.0), (-22.5, 5.4, -7.0, -0.6, 1.6), (-8.0, 5.9, -7.0, -1.0, 1.7), (9.0, 5.7, -5.8, -1.4, 1.6), (18.0, 4.4, -5.0, -1.8, 1.2), (21.0, 3.2, -4.6, -2.2, 0.8)]
    body = loft(*sled)
    seat = [(-13.5, -3.6), (-13.5, 3.6), (-11.5, 4.6), (12.5, 4.4), (14.5, 3.0), (14.5, -3.0), (12.5, -4.4), (-11.5, -4.6)]
    recess(body, gun.on_top(-1.2), seat, 0.9, 0.3)
    panel = [(-6.6, -4.6), (6.4, -4.2), (7.6, -3.2), (6.4, -2.6), (-6.6, -2.6)]
    for s in (1, -1): recess(body, gun.flank(s, sled[2], sled[3]), panel, 0.4, 0.3)
    g.add('sled', 'gunmetal', hard(body, 25), 0.18)
    for z in (-20.8, -9.2, 10.4): g.detail('sled', 'gap', gun.seam, sled, z, 0.16)
    for s in (1, -1):
        f = gun.flank(s, sled[2], sled[3])
        g.detail('sled', 'gap', f.shapes, [[(-5.6 + k * 1.3, -4.1), (-4.8 + k * 1.3, -4.1), (-4.4 + k * 1.3, -3.0), (-5.2 + k * 1.3, -3.0)] for k in range(4)], -0.37)
        gun.neon(g, 'sled', f, [(0.6, -3.5), (5.6, -3.4)], 'line', 0.22, 0.5, -0.36)
        screws(g, 'sled', f, [(-7.4, -5.0), (8.0, -4.6)], 0.24)
        f = gun.flank(s, sled[1], sled[2])
        g.add('sled', 'alloy', boss(f, [(-21.0, -5.0), (-11.0, -5.0), (-10.2, -4.2), (-10.2, -2.6), (-21.0, -2.6)], 0.35, 0.3), 0.08)
        if high:
            letters = sh.lettering('R1', 0, 0, 1.6)
            wide = max(u for stroke in letters for u, _ in stroke)
            g.detail('sled', 'gap', f.shapes, [[((-19.6 + u) if s < 0 else (-19.6 + wide - u), -4.6 + v) for u, v in stroke] for stroke in letters], 0.38)

    # Behind the spider a low block with the state of the canister: two lamps in dark rings, turned up to the player.
    back = [(-25.4, 2.6, -1.8, 1.2, 0.7), (-23.6, 3.8, -1.6, 2.6, 1.1), (-17.6, 3.6, -1.6, 2.4, 1.1), (-15.2, 2.6, -1.8, 1.0, 0.7)]
    g.add('back', 'alloy', loft(*back), 0.18)
    top = gun.crown(back[1], back[2])
    for v in (-1.35, 1.35):
        middle = tuple(top.point(-20.6, v, 0.0))
        g.add('back', 'steel', revolve([(-0.2, 1.15), (0.28, 1.15), (0.4, 0.95), (0.15, 0.8)], r(32, 8), middle, 'y', closed=False), 0)
        g.add('back', 'lens', revolve([(0.12, 0.85), (0.34, 0.5), (0.4, 0.02)], r(32, 8), middle, 'y', closed=False), 0)
    # What throws it: a coil at the spider's back.
    axis = (0.0, CRADLE[1] - 0.6, 0.0)
    g.add('back', 'gunmetal', revolve([(-17.0, 0.4), (-17.0, 2.2), (-15.9, 2.9), (-14.9, 2.9), (-14.4, 2.4), (-14.4, 0.3)], r(48, 12), axis, closed=False), 0.08)
    g.detail('back', 'line', revolve, [(-15.6, 2.93), (-15.25, 2.93)], 48, axis, 'z', False)

    # Four arms hold it. Each: a shoulder on the sled, a beam out to the elbow, a ball of light, a claw over the shell.
    for s in (1, -1):
        for z, reach, high_ in ((11.4, 9.4, 3.4), (-10.6, 10.6, 3.8)):
            shoulder, elbow, tip = Vector((s * 5.2, -2.6, z)), Vector((s * reach, high_, z)), Vector((s * (reach - 5.4), high_ + 4.4, z + (1.4 if z > 0 else -0.6)))
            g.add('arms', 'steel', revolve([(-1.9, 0.05), (-1.9, 1.5), (-1.6, 1.8), (1.6, 1.8), (1.9, 1.5), (1.9, 0.05)], r(32, 8), tuple(shoulder), closed=False), 0)
            down, up = (shoulder - elbow).normalized(), (tip - elbow).normalized()
            g.add('arms', 'gunmetal', limb(shoulder, elbow + down * 1.35, (1.55, 1.1), (1.5, 1.0)), 0.16)
            g.add('arms', 'alloy', limb(elbow + up * 1.35, tip, (1.15, 0.4), (1.0, 0.3)), 0.12)
            g.add('arms', 'ball', revolve([(-1.6, 0.05), (-1.1, 1.15), (0.0, 1.6), (1.1, 1.15), (1.6, 0.05)], r(28, 8), tuple(elbow), closed=False), 0)

    # The ramp: a flat tongue between two low rails, its lights lead forward.
    ramp = [(16.0, 3.2, -4.4, -2.5, 0.5), (22.0, 3.0, -4.2, -2.5, 0.5), (33.0, 2.1, -3.9, -2.7, 0.4), (36.0, 1.1, -3.6, -2.9, 0.25)]
    g.add('ramp', 'gunmetal', hard(loft(*ramp), 25), 0.12)
    for s in (1, -1):
        g.add('ramp', 'alloy', rings([[(s * (x + a), y + b, z) for a, b in ((-0.5, -0.9), (0.6, -0.9), (0.9, 0.2), (0.4, 1.0), (-0.3, 1.0), (-0.5, 0.4))] for z, x, y in ((14.0, 3.9, -2.4), (22.0, 3.6, -2.2), (33.0, 2.5, -2.6), (37.6, 1.7, -3.2))]), 0.12)
    f = gun.crown(ramp[1], ramp[2])
    for k in range(4):
        u, w = 17.6 + k * 4.2, 1.5 - k * 0.16
        gun.neon(g, 'ramp', f, [(u, -w), (u + 1.5, 0.0), (u, w)], 'line', 0.34, 0.6)

    # The front hand's place, the grip, its guard and the trigger.
    pad = [(5.0, 2.2, -7.4, -4.4, 0.7), (7.0, 3.2, -8.6, -4.2, 1.0), (19.0, 3.0, -8.0, -3.8, 1.0), (23.0, 2.0, -6.4, -3.6, 0.7)]
    g.add('pad', 'rubber', loft(*pad), 0.18)
    for k in range(6): g.detail('pad', 'gap', gun.seam, pad, 8.4 + k * 1.9, 0.35)
    grip = [(-6.2, -6.2, 3.2, 1.7), (-8.4, -6.6, 2.8, 1.7), (-12.0, -7.8, 2.7, 1.75), (-15.6, -9.2, 2.9, 1.85), (-16.8, -9.7, 2.7, 1.7)]
    g.add('pad', 'rubber', rings([grip_ring(z, y, d, w, 0.28) for y, z, d, w in grip][::-1]), 0.14)
    g.add('pad', 'gunmetal', gun.bar([(5.6, -6.6, 1.0, 0.0), (4.6, -9.0, 1.0, 0.4), (2.4, -10.2, 0.3, 1.0), (-1.6, -10.4, 0.0, 1.0), (-4.6, -10.0, -0.2, 1.0)], 0.7, 0.34), 0.08)
    g.add('pad', 'steel', gun.bar([(0.4, -6.0, 1.0, 0.0), (0.7, -7.6, 1.0, 0.1), (1.5, -9.0, 0.9, 0.4)], 0.45, 0.38), 0.05)
    # The collar that takes the canister.
    g.add('well', 'alloy', revolve([(-9.9, 4.7), (-9.9, 5.5), (-9.2, 5.8), (-7.0, 5.8), (-6.2, 5.2)], r(56, 14), (CAN[0], 0.0, CAN[1]), 'y', closed=False), 0.06)
    canister(g, 'mag')
    canister(g, 'spare', SPARE)

    # The next spider, folded.
    lift = 4.0 * SMALL
    for part, material, o in spider.assembled(high, 0.0, True, 1.0, lambda n: 'lens' if n == 'lens' else 'spider', SMALL, (CRADLE[0], CRADLE[1] - lift, CRADLE[2])):
        g.pieces.append((part, material, o))
    return g


JOINTS = {'mag': 'g1_bone38', 'spare': 'g2_bone39'}
SHINE = {'sled': 34, 'back': 36, 'arms': 36, 'ramp': 34, 'well': 34, 'mag': 30, 'spare': 30, 'spider': 34}
DETAIL = {'sled': 1.0, 'back': 1.2, 'arms': 1.0, 'ramp': 1.1, 'pad': 0.5, 'well': 0.5, 'mag': 0.6, 'spare': 0.4, 'spider': 1.1, 'lens': 0.4}


def materials():
    m = spider.materials()
    m.update({'lens': gun.clean('lens', (0.010, 0.011, 0.013), 0.06, (0.10, 0.11, 0.13), metallic=0.0),      # dark: the game code lights it
              'ball': gun.clean('ball', (0.030, 0.031, 0.034), 0.10, (0.20, 0.21, 0.24), metallic=0.0),       # so are the knees
              'line': gun.shine_of('line', (0.55, 0.80, 1.0)), 'line_core': gun.shine_of('line_core', (0.9, 0.97, 1.0)),
              'lip': sh.flat('lip', (0.16, 0.17, 0.19)), 'rubber': sh.rubber()})
    return m


gun.SHAPE_COLOURS.update({'line': (0.5, 0.8, 1.0), 'rubber': (0.018, 0.018, 0.02)})
EYE = ((14.2, 15.6, -37.8), 60, (-0.087, 0.019, 0.996), (0, 1, 0))      # the player's eye, fitted to a picture of the AR34 in the game

if __name__ == '__main__':
    gun.make('argos', build, materials, 'tex_0F9B', JOINTS, SHINE, DETAIL, GUN_X, 6.3, (-46.0, 4.5, -35.0), 0.6, spare=('spare',), hidden=('spare',), fine=True, reference=('F:/Workspace/pd-models/argos/ref/09C8.glb', GUN_X),
             eye=EYE, lamps={'line': ((0.55, 0.80, 1.0), 2.0)})
