# The Drone's launcher, made from scratch in Blender (headless). make_drone.py runs this.
#
#   blender --background --factory-startup --python drone_launcher_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a catapult. The folded drone (drone_model.py) sits at the back in an open cradle, close to the
# player, its eye looking forward, a propulsor behind it; in front of it runs an open channel between two long arms, with a launch rail on
# its floor. Under the channel a short heavy body of dark gunmetal with the grip; on the slope of each arm a
# red-orange status window. Light steel only where the arms touch the drone.
#
# The Slayer's skeleton animates it: joint 33 = the launcher, joint 35 = the propulsor (what the Slayer loads from
# behind: its reload pushes it in along the gun, so nothing may stand behind the drone, or beside its rear half).
# The drone hangs on joint 34, which the Slayer never moves: the game code keeps it on the propulsor.
# It is as large as the reduced Slayer was (0.85), and its grip is where that one's was.
# The game code hides the drone while the launcher is empty (src/main.cpp, "The Drone's launcher").
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import detonator_model as det
import drone_model as dm
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import bar, drawing, facet, grip_ring, hard, lines, loft, neon
from shredder_model import Gun, circle, rect, rings, screws

SEAT, SIZE = (0.0, 1.4, -6.0), 1.25         # where the drone sits in the cradle, and how large it is


def propulsor(g, part='propulsor'):
    """What throws the drone: a short drum behind it, with three claws on its tail and a glowing nozzle at the back.
    It stays when the drone leaves; the reload's hand throws it away and brings the next one with a drone on it."""
    r = lambda h, l: h if g.high else l
    at = (SEAT[0], SEAT[1] + 0.2, 0)
    g.add(part, 'gunmetal', revolve([(-14.9, 0.4), (-14.9, 2.3), (-15.3, 2.75), (-18.4, 2.75), (-19.2, 2.2)], r(48, 14), at), 0.08)
    g.add(part, 'alloy', revolve([(-15.9, 2.80), (-16.0, 3.02), (-17.6, 3.02), (-17.7, 2.80)], r(48, 14), at), 0.05)
    for z in (-15.72, -18.05): g.detail(part, 'ember', revolve, [(z, 2.775), (z + 0.26, 2.775)], 48, at, 'z', False)
    g.add(part, 'steel', revolve([(-19.0, 1.7), (-19.6, 1.85), (-20.9, 2.35), (-20.9, 2.05), (-19.7, 1.35)], r(48, 14), at), 0.04)
    g.add(part, 'jet', revolve([(-19.75, 1.5), (-19.9, 0.05)], r(40, 12), at), 0)
    for k in range(10):         # vents round the drum
        a = math.radians(k * 36 + 18)
        n = (math.sin(a), math.cos(a), 0)
        f = drawing((at[0] + 3.02 * n[0], at[1] + 3.02 * n[1], 0), (0, 0, 1), (n[1], -n[0], 0), n)
        g.detail(part, 'black', f.shapes, [rect(-17.35, -16.25, -0.28, 0.28)], 0.02)
    # The claws: they reach over the drone's tail.
    for turn in (0, 120, 240):
        a = math.radians(turn)
        n, side = (math.sin(a), math.cos(a)), (math.cos(a), -math.sin(a))
        block = [[(at[0] + n[0] * d + side[0] * w * s, at[1] + n[1] * d + side[1] * w * s, z) for s, d in ((1, d0), (1, d1), (-1, d1), (-1, d0))]
                 for z, d0, d1, w in ((-17.0, 2.5, 3.3, 0.62), (-14.6, 2.5, 3.45, 0.55), (-12.6, 2.3, 2.95, 0.40), (-11.6, 1.9, 2.35, 0.28))]
        g.add(part, 'alloy', hard(rings(block), 25), 0.06)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The body under the channel: a wedge, lower in front.
    body = [(-9.0, 2.6, -7.0, -4.2, 0.9), (-6.5, 3.7, -8.6, -3.5, 1.4), (11.0, 3.9, -8.8, -3.3, 1.5), (18.0, 3.2, -7.2, -3.4, 1.1), (24.0, 2.0, -5.4, -3.6, 0.6)]
    g.add('body', 'gunmetal', hard(loft(*body), 25), 0.16)
    for z in (-5.2, 10.0): g.detail('body', 'gap', gun.seam, body, z, 0.16)
    plate = [(-4.4, -4.4), (9.2, -4.4), (9.2, -6.6), (7.4, -7.9), (-3.0, -7.9), (-4.4, -6.8)]
    for s in (1, -1):
        g.add('body', 'alloy', facet(s, plate, 3.4, 4.35, 0.94), 0.10)
        f = gun.on_side(s, 4.35)
        g.detail('body', 'black', f.shapes, [rect(-3.4 + k * 0.9, -2.9 + k * 0.9, -7.2, -5.2) for k in range(5)], 0.02)
        lines(g, 'body', f, [[(1.8, -5.3), (8.4, -5.3)], [(1.8, -5.9), (5.0, -5.9), (5.6, -6.5), (8.4, -6.5)]], 0.15)
        screws(g, 'body', f, [(-3.7, -4.9), (8.6, -4.8), (7.2, -7.3)], 0.2)

    # The rail: a long beam, from under the drone to the front, two bright runners on it.
    rail = [(-15.5, 1.3, -4.6, -3.2, 0.4), (-13.0, 1.9, -5.0, -2.9, 0.5), (36.0, 1.6, -4.7, -2.9, 0.5), (39.0, 1.0, -4.3, -3.0, 0.3)]
    g.add('rail', 'gunmetal', hard(loft(*rail), 25), 0.10)
    top = gun.on_top(-2.9)
    for s in (1, -1):
        g.add('rail', 'steel', loft((-14.0, 0.24, -3.0, -2.55, 0.08), (37.0, 0.24, -3.0, -2.55, 0.08)), 0.03)
        for v in g.pieces[-1][2].data.vertices: v.co.x += s * 1.05
    g.detail('rail', 'black', top.shapes, [[(-13.0, -0.72), (-13.0, 0.72), (36.0, 0.72), (36.0, -0.72)]], 0.02)
    neon(g, 'rail', top, [(-12.4, 0), (35.4, 0)], 'ember', 0.52, 0.5, 0.03)
    g.detail('rail', 'gunmetal', top.raised, [[(-12.0 + k * 2.6, -0.72), (-12.0 + k * 2.6, 0.72), (-11.3 + k * 2.6, 0.72), (-11.3 + k * 2.6, -0.72)] for k in range(19)], 0.10)

    # The two arms: they grow out of the body, hold the drone by its shoulders and run on to the front.
    for part, s in (('arm_left', 1), ('arm_right', -1)):
        # z, x inside, x outside, y low, y high; the outer upper edge is cut wide: the slope the player sees
        path = [(-5.0, 5.7, 6.5, -1.4, 0.2), (-1.5, 5.4, 7.4, -2.6, 1.7), (13.0, 5.0, 7.3, -2.8, 1.9), (27.0, 4.2, 6.0, -2.7, 1.0), (37.5, 3.5, 4.7, -2.4, 0.0), (41.0, 2.9, 3.4, -1.9, -0.9)]
        ring = lambda z, x0, x1, y0, y1: [(s * x, y, z) for x, y in ((x0, y0 + 0.3), (x0 + 0.3, y0), (x1 - 0.5, y0), (x1, y0 + 0.5), (x1, y1 - (y1 - y0) * 0.42), (x1 - (x1 - x0) * 0.55, y1), (x0 + 0.25, y1), (x0, y1 - 0.25))]
        g.add(part, 'gunmetal', hard(rings([ring(*p) for p in path]), 25), 0.13)
        # Ribs that join them to the rail and the body.
        for z in (2.0, 16.0, 30.0):
            wide = 6.6 - max(0, z - 13) * 0.10
            g.add('rail', 'gunmetal', hard(rings([[(s * x, y, z + dz) for y, dz in ((-3.0, -0.8), (-3.0, 0.8), (-4.3, 1.1), (-4.3, -1.1))] for x in (1.4, wide - 0.6)]), 25), 0.07)
        # The slope: from (x1, low) up to the top, between sections 2 and 3.
        a, b = path[1], path[2]
        low = lambda p: (s * p[2], p[4] - (p[4] - p[3]) * 0.42, p[0])
        high_ = lambda p: (s * (p[2] - (p[2] - p[1]) * 0.55), p[4], p[0])
        up = tuple(h - l for h, l in zip(high_(b), low(b)))
        f = gun.between(low(a), low(b), up, (s, 1, 0))
        pane = [(0.6, 0.35), (10.6, 0.35), (10.6, 1.75), (0.6, 1.75)]
        g.detail(part, 'steel', f.shapes, [gun.grow(pane, 0.17)], 0.014)
        g.detail(part, 'black', f.shapes, [pane], 0.026)
        for k in range(3): neon(g, part, f, [(1.3 + k * 3.1, 1.05), (3.7 + k * 3.1, 1.05)], 'left', 0.72, 1.0, 0.05)
        screws(g, part, f, [(-0.6, 1.05), (11.7, 1.05)], 0.22)
        f = gun.between(low(path[2]), low(path[3]), up, (s, 1, 0))
        lines(g, part, f, [[(14.0, 0.7), (25.6, 0.7)], [(14.0, 1.25), (20.0, 1.25), (20.8, 0.95), (25.6, 0.95)]], 0.15)
        side = gun.between((s * a[2], 0, a[0]), (s * b[2], 0, b[0]), (0, 1, 0), (s, 0, 0))
        g.detail(part, 'black', side.shapes, [rect(1.0, 11.0, -1.9, -0.6)], 0.02)
        g.detail(part, 'gunmetal', side.raised, [rect(1.5 + k * 1.2, 2.2 + k * 1.2, -1.75, -0.75) for k in range(8)], 0.09)
        # The pad that touches the drone, and a steel cap on the front.
        g.add(part, 'armour', hard(rings([[(s * x, y0 + b_ * h, z + a_ * w) for a_, b_ in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for x, w, h, z, y0 in ((5.9, 2.0, 1.3, 0.0, 0.0), (4.4, 1.5, 1.0, -0.4, 0.3), (3.9, 1.2, 0.8, -0.6, 0.4))]), 25), 0.08)
        g.add(part, 'steel', hard(rings([ring(*p) for p in ((36.2, 3.55, 4.95, -2.55, 0.22), (38.2, 3.35, 4.7, -2.45, 0.05))]), 25), 0.06)

    # The grip and the trigger in its guard.
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in ((3.4, -8.2, 2.7, 1.5, 0.05), (3.0, -9.6, 2.1, 1.3, 0.08), (2.6, -12.0, 1.95, 1.3, 0.10), (2.2, -15.2, 2.15, 1.35, 0.10))]), 0.2)
    g.add('grip', 'gunmetal', rings([[(sx * w, y, z) for sx, z in ((1, a), (1, b), (-1, b), (-1, a))] for w, y, a, b in ((1.5, -14.8, -0.2, 4.5), (1.65, -15.9, -0.4, 4.7), (1.4, -16.8, 0.1, 4.3))]), 0.13)
    g.add('grip', 'gunmetal', bar([(9.8, -8.2, 0.2, 1), (10.0, -9.8, 0.9, 0.4), (9.2, -11.6, 1, -0.3), (7.2, -12.3, 0.1, -1), (4.2, -12.2, 0, -1)], 0.62, 0.3), 0.08)
    g.add('grip', 'steel', bar([(6.9, -8.4, 1, 0), (7.1, -9.8, 1, 0.1), (6.5, -11.0, 1, 0.3)], 0.32, 0.32), 0.05)

    dm.drone(g, 'drone', SIZE, SEAT, dm.FOLD)
    propulsor(g)
    return g


JOINTS = {'drone': 'g0_bone34', 'propulsor': 'g0_bone35'}             # all other parts: g0_bone33
SHINE = {'body': 13, 'rail': 13, 'arm_left': 13, 'arm_right': 13, 'drone': 14, 'propulsor': 16}
DETAIL = {'body': 0.7, 'arm_left': 1.3, 'arm_right': 1.2, 'grip': 0.45, 'rail': 0.75, 'drone': 1.0, 'propulsor': 1.1}


def materials():
    m = dm.materials()
    m['eye'] = dm.eye('eye', SEAT[:2], size=SIZE)
    # New metal, without a scratch, and lights as bright as a texture can be (the game adds their glow).
    m['gunmetal'] = gun.clean('gunmetal', (0.060, 0.064, 0.072), 0.18, (0.50, 0.54, 0.60))
    m['alloy'] = gun.clean('alloy', (0.22, 0.23, 0.25), 0.16, (0.85, 0.88, 0.92))
    m['armour'] = gun.clean('armour', (0.25, 0.265, 0.28), 0.18, (0.85, 0.88, 0.90))
    m['steel'] = gun.clean('steel', (0.46, 0.48, 0.50), 0.14, (0.95, 0.97, 1.0))
    for name in ('ember', 'left'):
        m[name] = gun.shine_of(name, (1.0, 0.155, 0.014))
        m[name + '_core'] = gun.shine_of(name + '_core', (1.0, 0.60, 0.22))
    return m


if __name__ == '__main__':
    # Third person: as large beside the hand as the Slayer (the first person's is 0.85 of it, about (6.87, 2.18)).
    gun.make('drone_launcher', build, materials, 'tex_0D19', JOINTS, SHINE, DETAIL, 0.0, 11.76, (32.8, 6.0, -36.1), 0.5, fine=True,
             eye=((17.9, 19.5, -43.8), 67, (-0.48, -0.31, 9.98), (0, 1, 0)), lamps={**dm.LAMPS, 'ember': ((1.0, 0.18, 0.02), 6.0)})
