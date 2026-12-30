# The Argos R1's launcher, made from scratch in Blender (headless). make_argos.py runs this.
#
#   blender --background --factory-startup --python argos_model.py -- <out dir> [--quick] [--no-render] [--shape] [--review <version>]
#
# The design: dataDyne: dark gunmetal, clean bevels, thin edges of light, no wear. A short, heavy launcher: its front is
# an open cradle, a tray with two claws, in which the next spider lies folded, its eye looking ahead. The shell behind it is
# low and level, without the AR34's bridge and barrel. Behind the grip goes the magazine: two more spiders, one above the
# other, whose eyes show through windows in its front.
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
from dart_model import pipe, revolve
from gas_model import boss, recess
from gun_kit import grip_ring, lines, loft
from shredder_model import Gun, circle, rect, rings, screws

GUN_X = 28.4
SPARE = (18.17, 0.72, 24.58)        # joint 39 minus joint 38
CRADLE = (0.0, 2.3, 31.6)           # the middle of the folded spider (src/pd_argos.h)
SMALL = 0.74                        # the spider in the launcher: this much of its real size
CLAW = 6.9                          # the tray's radius


def magazine(g, part, move=(0.0, 0.0, 0.0)):
    """A slim box that leans back a little, as the AR34's, with two eyes in its front."""
    x0, y0, z0 = move
    def cut(y, z, deep, wide):
        c = 0.8
        return [(x0 + a, y0 + y, z0 + z + b) for a, b in ((wide, -deep + c), (wide, deep - c), (wide - c, deep), (-wide + c, deep), (-wide, deep - c), (-wide, -deep + c), (-wide + c, -deep), (wide - c, -deep))]
    box = [(-9.0, -18.6), (-22.2, -19.8)]
    g.add(part, 'gunmetal', rings([cut(-22.2, -19.8, 5.2, 2.5), cut(-9.0, -18.6, 5.2, 2.5)]), 0.2)
    g.add(part, 'alloy', rings([cut(-24.6, -20.0, 5.0, 2.4), cut(-24.0, -19.95, 5.7, 2.95), cut(-22.0, -19.75, 5.7, 2.95), cut(-21.6, -19.7, 5.3, 2.6)]), 0.16)
    for y in (-12.7, -18.0):        # an eye in its ring
        z = -18.6 + (y + 9.0) * (1.2 / 13.2) + 5.2
        at = (x0, y0 + y, z0 + z)
        g.add(part, 'steel', revolve([(-0.4, 2.0), (0.35, 2.0), (0.5, 1.7), (0.1, 1.45)], 40 if g.high else 10, at, closed=False), 0)
        g.add(part, 'lens', revolve([(0.05, 1.5), (0.45, 1.1), (0.62, 0.5), (0.65, 0.02)] if g.high else [(0.05, 1.5), (0.45, 1.1), (0.65, 0.02)], 40 if g.high else 10, at, closed=False), 0)
    if not g.high: return
    for s in (1, -1):
        f = gun.drawing((x0 + s * 2.5, y0 - 9.0, z0 - 18.6), (0, 0, 1), (0, 1, 1.2 / 13.2), (s, 0, 0))
        g.detail(part, 'alloy', f.raised, [rect(-3.4, 3.2, -11.6, -7.4), rect(-3.4, 3.2, -6.3, -2.1)], 0.16)
        lines(g, part, f, [[(-2.4, -10.6), (2.2, -10.6)], [(-2.4, -5.3), (2.2, -5.3)]], 0.18)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The upper shell: long and faceted, highest over the grip, falling towards the cradle, so that the player sees the
    # spider past it.
    shell = [(-25.5, 2.6, 0.2, 5.0, 1.3), (-19.0, 3.7, -1.6, 6.6, 2.2), (-9.0, 3.9, -1.8, 7.0, 2.5), (1.0, 4.1, -1.8, 6.2, 2.4), (12.0, 4.4, -2.2, 4.6, 2.0), (17.4, 3.9, -2.0, 3.0, 1.4)]
    body = loft(*shell)
    vents = [(2.2, -0.2), (9.4, -0.2), (11.0, 1.2), (10.0, 2.1), (2.2, 2.7)]
    hatch = [(-17.4, 0.2), (-10.6, 0.2), (-10.6, 3.0), (-12.0, 4.0), (-17.4, 3.6)]
    for s in (1, -1):
        recess(body, gun.flank(s, shell[3], shell[4]), vents, 0.45, 0.35)
        recess(body, gun.flank(s, shell[1], shell[2]), hatch, 0.35, 0.3)
    g.add('shell', 'gunmetal', body, 0.24)
    for z in (-20.6, -9.4, 0.4, 13.6): g.detail('shell', 'gap', gun.seam, shell, z, 0.16)
    # A plate of lighter metal along the back, with a groove that leads the eye to the cradle.
    spine = [(-24.6, 0.7, 4.2, 5.5, 0.3), (-18.0, 1.7, 5.8, 7.7, 0.6), (-9.0, 1.9, 6.2, 8.1, 0.7), (1.0, 1.8, 5.2, 7.2, 0.6), (10.0, 1.5, 4.0, 5.6, 0.5), (13.4, 0.8, 3.4, 4.5, 0.3)]
    back = loft(*spine)
    recess(back, gun.crown(spine[2], spine[3]), rect(-7.6, -0.4, -0.5, 0.5), 0.4, 0.1)
    g.add('spine', 'alloy', back, 0.2)
    for z in (-13.0, 3.0): g.detail('spine', 'gap', gun.seam, spine, z, 0.15)
    # The lower frame: narrower, so that the shell stands over it with a dark step between them.
    frame = [(-27.5, 1.9, -6.6, 1.0, 0.7), (-25.0, 2.4, -7.2, 1.0, 0.8), (-10.0, 2.6, -7.2, 0.0, 0.8), (4.0, 2.7, -5.2, 0.0, 0.8), (17.2, 3.0, -4.8, 0.0, 0.8)]
    g.add('frame', 'alloy', loft(*frame), 0.18)
    for z in (-11.6, 2.4): g.detail('frame', 'gap', gun.seam, frame, z, 0.15)
    for s in (1, -1):
        f = gun.flank(s, shell[3], shell[4])
        g.detail('shell', 'gap', f.shapes, [[(2.9 + k * 1.75, 0.4), (3.95 + k * 1.75, 0.4), (4.6 + k * 1.75, 2.0), (3.55 + k * 1.75, 2.0)] for k in range(4)], -0.42)
        gun.neon(g, 'shell', f, [(2.2, -1.0), (10.2, -1.0), (12.0, 0.8)], 'line', 0.20, 0.5)
        screws(g, 'shell', f, [(11.6, 2.0)], 0.2)
        f = gun.flank(s, shell[1], shell[2])
        g.add('shell', 'alloy', boss(f, gun.grow(hatch, -0.6), -0.05, 0.22, -0.38), 0.05)
        screws(g, 'shell', gun.flank(s, shell[1], shell[2]), [(-18.3, 4.0), (-9.9, 4.2), (-9.9, -0.8)], 0.24)
        f = gun.flank(s, shell[2], shell[3])
        if high:
            letters = sh.lettering('R1', 0, 0, 2.2)
            wide = max(u for stroke in letters for u, _ in stroke)
            g.detail('shell', 'lip', f.shapes, [[((-7.2 + u) if s < 0 else (-7.2 + wide - u), 0.9 + v) for u, v in stroke] for stroke in letters], 0.03)
        screws(g, 'frame', gun.flank(s, frame[2], frame[3]), [(-8.6, -5.6)], 0.22)
        screws(g, 'frame', gun.flank(s, frame[1], frame[2]), [(-23.4, -3.6), (-23.4, -5.8)], 0.22)
    # The stock: open. A bar above, a strut below, a rubber pad.
    g.add('stock', 'gunmetal', loft((-39.4, 1.5, 0.8, 4.3, 0.7), (-31.0, 1.7, 1.0, 4.6, 0.8), (-24.0, 2.1, 0.9, 4.9, 0.9)), 0.16)
    g.add('stock', 'alloy', gun.bar([(-39.2, -5.6, 0.45, 1.0), (-33.4, -5.3, 0.1, 1.0), (-29.0, -4.0, -0.35, 1.0), (-25.6, -2.6, -0.35, 1.0)], 1.2, 1.15), 0.14)
    g.add('stock', 'rubber', loft((-42.2, 1.8, -7.4, 4.4, 0.8), (-41.6, 2.2, -7.9, 4.9, 0.9), (-38.8, 2.2, -7.2, 4.6, 0.9)), 0.16)

    # The cradle. A collar round the shell's front, a tray under the spider, two claws at its sides that bend in at the end.
    axis = (0.0, CRADLE[1], 0.0)
    # The collar is open above, or it would hide the spider from the player.
    ring = [(15.6, 3.8), (16.4, 6.8), (17.6, 7.4), (20.4, 7.4), (21.2, 6.9), (21.2, 3.8)]
    g.add('cradle', 'gunmetal', gun.plate(56, 304, ring if high else [ring[k] for k in (0, 1, 3, 4, 5)], r(48, 14), axis), 0.12)
    g.add('cradle', 'gunmetal', loft((14.6, 4.4, CRADLE[1] - 5.4, CRADLE[1] + 0.9, 1.4), (19.8, 4.4, CRADLE[1] - 5.4, CRADLE[1] + 0.6, 1.4)), 0.14)
    g.detail('cradle', 'line', gun.plate, 62, 298, [(18.4, 7.3), (18.4, 7.44), (18.75, 7.44), (18.75, 7.3)], 48, axis)
    g.add('cradle', 'alloy', gun.plate(128, 232, [(20.0, CLAW - 0.6), (20.0, CLAW + 0.6), (36.4, CLAW + 0.5), (38.6, CLAW - 0.2), (38.6, CLAW - 0.6)], r(20, 6), axis), 0.14)
    for s in (1, -1):
        claw = [(19.6, CLAW + 0.1, 2.6, 0.8), (27.0, CLAW + 0.8, 2.2, 0.8), (35.0, CLAW + 0.6, 1.6, 0.7), (41.2, CLAW - 0.9, 0.85, 0.55), (43.6, CLAW - 2.7, 0.25, 0.25)]
        g.add('cradle', 'gunmetal', gun.rib(claw, s * 88, axis, r(28, 7)), 0)
        g.detail('cradle', 'line', gun.rib, [(22.0, CLAW + 1.22, 0.16, 0.14), (27.0, CLAW + 1.55, 0.16, 0.14), (35.0, CLAW + 1.25, 0.13, 0.13)], s * 88, axis, 16)
        for z in (22.6, 25.2): g.detail('cradle', 'steel', revolve, [(s * (CLAW + 0.4), 0.55), (s * (CLAW + 1.6), 0.55), (s * (CLAW + 1.7), 0.05)], 20, (0.0, CRADLE[1] - 1.5, z), 'x', False)

    # The front hand's place: ribbed rubber under the shell. The grip, its guard and the trigger.
    pad = [(5.0, 2.0, -6.4, -3.4, 0.6), (7.0, 3.1, -7.4, -2.8, 0.9), (22.0, 3.1, -7.4, -2.8, 0.9), (26.4, 2.4, -6.4, -3.4, 0.7)]
    g.add('pad', 'rubber', loft(*pad), 0.18)
    for k in range(7): g.detail('pad', 'gap', gun.seam, pad, 8.6 + k * 2.0, 0.35)
    grip = [(-6.4, -6.2, 3.2, 1.7), (-8.4, -6.6, 2.8, 1.7), (-12.0, -7.8, 2.7, 1.75), (-15.6, -9.2, 2.9, 1.85), (-16.8, -9.7, 2.7, 1.7)]
    g.add('pad', 'rubber', rings([grip_ring(z, y, d, w, 0.28) for y, z, d, w in grip][::-1]), 0.14)
    g.add('pad', 'gunmetal', gun.bar([(5.6, -6.2, 1.0, 0.0), (4.6, -9.0, 1.0, 0.4), (2.4, -10.2, 0.3, 1.0), (-1.6, -10.4, 0.0, 1.0), (-4.6, -10.0, -0.2, 1.0)], 0.7, 0.34), 0.08)
    g.add('pad', 'steel', gun.bar([(0.4, -6.0, 1.0, 0.0), (0.7, -7.6, 1.0, 0.1), (1.5, -9.0, 0.9, 0.4)], 0.45, 0.38), 0.05)
    # The magazine's well.
    g.add('well', 'alloy', rings([[(a, y, z + b) for a, b in ((3.1, -d + 0.9), (3.1, d - 0.9), (2.2, d), (-2.2, d), (-3.1, d - 0.9), (-3.1, -d + 0.9), (-2.2, -d), (2.2, -d))]
                                  for y, z, d in ((-10.4, -18.8, 5.9), (-9.8, -18.8, 6.3), (-6.6, -18.6, 6.3))]), 0.16)
    magazine(g, 'mag')
    magazine(g, 'spare', SPARE)

    # The next spider, folded.
    lift = 4.0 * SMALL
    for part, material, o in spider.assembled(high, 0.0, True, 1.0, lambda n: 'lens' if n == 'lens' else 'spider', SMALL, (CRADLE[0], CRADLE[1] - lift, CRADLE[2])):
        g.pieces.append((part, material, o))
    return g


JOINTS = {'mag': 'g1_bone38', 'spare': 'g2_bone39'}
SHINE = {'shell': 34, 'spine': 40, 'frame': 34, 'stock': 30, 'cradle': 34, 'well': 34, 'mag': 30, 'spare': 30, 'spider': 34}
DETAIL = {'shell': 1.3, 'spine': 1.1, 'frame': 0.7, 'stock': 0.7, 'cradle': 1.0, 'pad': 0.6, 'well': 0.5, 'mag': 0.7, 'spare': 0.5, 'spider': 0.8, 'lens': 0.5}


def materials():
    m = spider.materials()
    m.update({'line': gun.shine_of('line', (0.55, 0.80, 1.0)), 'line_core': gun.shine_of('line_core', (0.9, 0.97, 1.0)),
              'lip': sh.flat('lip', (0.16, 0.17, 0.19)), 'rubber': sh.rubber()})
    return m


gun.SHAPE_COLOURS.update({'line': (0.5, 0.8, 1.0), 'rubber': (0.018, 0.018, 0.02)})
EYE = ((14.2, 15.6, -37.8), 60, (-0.087, 0.019, 0.996), (0, 1, 0))      # the player's eye, fitted to a picture of the AR34 in the game

if __name__ == '__main__':
    gun.make('argos', build, materials, 'tex_0F9B', JOINTS, SHINE, DETAIL, GUN_X, 6.3, (-46.0, 4.5, -35.0), 0.6, spare=('spare',), hidden=('spare',), fine=True, reference=('F:/Workspace/pd-models/argos/ref/09C8.glb', GUN_X),
             eye=EYE, lamps={'line': ((0.55, 0.80, 1.0), 2.0)})
