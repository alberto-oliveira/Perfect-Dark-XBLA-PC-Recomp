# The Longshot (the sniper, src/pd_sniper.h), made from scratch in Blender (headless). make_sniper.py runs this.
#
#   blender --background --factory-startup --python longshot_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a heavy precision rifle. A long fluted graphite barrel that floats free over a slim body in arctic
# white, a round muzzle nozzle with rows of holes, a large angular scope with amber glass, and a skeleton stock. The magazine sits behind
# the grip, where the Sniper Rifle has it: its skeleton animates this one (joint 33 = the rifle, 40 = the magazine,
# 41 = the one the hand brings; 36-39, four pieces round the game gun's scope, have nothing here).
#
# The gun's middle is at x 5.5 in the game's file (gun_x); here it is 0. The muzzle is where the Sniper Rifle's is
# (0, 6.23, 71.7), so the shot and its tracer need no change.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import detonator_model as det
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import bar, facet, grip_ring, hard, lines, loft, neon
from shredder_model import Gun, circle, rect, rings, screws

BORE = 6.23
SCOPE = 17.8        # the scope's axis


def flutes(steps, around=6):
    """The barrel with grooves along it: steps = [(z, radius, how deep the grooves are), ...]."""
    out = []
    for z, r, deep in steps:
        ring = []
        for k in range(around):
            for turn, d in ((-0.30, 0), (0.12, 0), (0.24, 1), (0.58, 1)):
                a = 2 * math.pi * (k + turn) / around
                ring.append(((r - d * deep) * math.sin(a), BORE + (r - d * deep) * math.cos(a), z))
        out.append(ring)
    return rings(out)


def magazine(g, part, at=(0.0, 0.0, 0.0)):
    """Slim, a little curved, with a window that shows amber rounds. `at`: moved there from the well."""
    x, y, z = at
    mag = [(-5.9, -40.6, -31.6), (-5.2, -41.4, -31.0), (1.0, -41.8, -31.4), (8.0, -41.8, -31.6)]
    g.add(part, 'graphite', hard(rings([[(x + sx * w, y + h, z + zz) for sx, w, zz in ((1, 0.7, a), (1, 1.0, a + 0.5), (1, 1.0, b - 0.5), (1, 0.7, b), (-1, 0.7, b), (-1, 1.0, b - 0.5), (-1, 1.0, a + 0.5), (-1, 0.7, a))] for h, a, b in mag]), 25), 0.07)
    g.add(part, 'gunmetal', hard(rings([[(x + sx * w, y + h, z + zz) for sx, zz in ((1, -41.9), (1, -30.6), (-1, -30.6), (-1, -41.9))] for h, w in ((-6.5, 1.0), (-5.4, 1.25), (-4.8, 1.25))]), 25), 0.08)
    for s in (1, -1):
        f = gun.drawing((x + s * 1.0, y, z), (0, 0, 1), (0, 1, 0), (s, 0, 0))
        g.detail(part, 'steel', f.shapes, [rect(-40.4, -32.6, -3.9, 1.5)], 0.015)
        g.detail(part, 'black', f.shapes, [rect(-40.2, -32.8, -3.7, 1.3)], 0.025)
        for k in range(3):
            v = -3.0 + k * 1.6
            g.detail(part, 'brass', f.raised, [[(-39.6, v - 0.55), (-35.6, v - 0.55), (-34.6, v - 0.28), (-33.4, v), (-34.6, v + 0.28), (-35.6, v + 0.55), (-39.6, v + 0.55)]], 0.10)


SLEEVE = 1.95               # the nozzle's radius


def hole(g, part, z, turn, size):
    """A round hole in the nozzle: a bright countersunk edge, dark inside. `turn`: degrees round it, 0 = up."""
    if not g.high: return
    def patch(steps):       # rings round the hole, laid on the sleeve: [(radius, how far off the sleeve), ...]
        out = []
        for r, lift in steps:
            ring = []
            for k in range(28):
                b = 2 * math.pi * k / 28
                a = math.radians(turn) + r * math.sin(b) / SLEEVE
                ring.append(((SLEEVE + lift) * math.sin(a), BORE + (SLEEVE + lift) * math.cos(a), z + r * math.cos(b)))
            out.append(ring)
        return rings(out, False)
    g.detail(part, 'steel', patch, [(size + 0.13, 0.0), (size + 0.09, 0.035), (size + 0.02, 0.035), (size - 0.04, 0.012)])
    g.detail(part, 'black', patch, [(size, 0.02), (size * 0.5, 0.022), (0.01, 0.022)])


def scope(g):
    r = lambda h, l: h if g.high else l
    p = 'scope'
    # The tube is a long box with cut corners, wide at both ends.
    box = lambda z, w, cut: (z, w, SCOPE - w, SCOPE + w, cut)
    back = [box(-22.6, 2.35, 0.8), box(-21.8, 2.7, 0.9), box(-17.6, 2.7, 0.9), box(-16.4, 2.2, 0.75)]
    tube = [box(-17.0, 2.2, 0.75), box(2.5, 2.2, 0.75)]
    bell = [box(1.6, 2.3, 0.8), box(5.6, 3.7, 1.3), box(12.2, 3.9, 1.35), box(13.4, 3.5, 1.2)]
    g.add(p, 'graphite', hard(loft(*tube), 25), 0.12)
    g.add(p, 'graphite', hard(loft(*back), 25), 0.14)
    g.add(p, 'graphite', hard(loft(*bell), 25), 0.16)
    # The glass at both ends, sunk in a steel rim.
    for z, away, w in ((-22.6, -1, 2.05), (13.4, 1, 3.05)):
        ring = lambda half, zz: [(x, SCOPE + y, zz) for x, y in ((half, -half * 0.55), (half, half * 0.55), (half * 0.55, half), (-half * 0.55, half), (-half, half * 0.55), (-half, -half * 0.55), (-half * 0.55, -half), (half * 0.55, -half))]
        g.add(p, 'steel', hard(rings([ring(w, z - away * 0.1), ring(w, z + away * 0.14), ring(w - 0.25, z + away * 0.14)]), 25), 0.03)
        g.add('glass', 'amber', rings([ring(w - 0.22, z + away * 0.16), ring((w - 0.22) * 0.6, z + away * 0.34), ring(0.15, z + away * 0.42)]), 0)
    # The middle block with the two turrets.
    g.add(p, 'gunmetal', hard(loft((-11.6, 2.75, SCOPE - 2.6, SCOPE + 2.75, 0.8), (-5.0, 2.75, SCOPE - 2.6, SCOPE + 2.75, 0.8)), 25), 0.12)
    for at, axis, sign in (((0, SCOPE, -8.3), 'y', 1), ((0, SCOPE, -8.3), 'x', 1)):
        g.add(p, 'graphite', revolve([(sign * 2.6, 1.55), (sign * 3.1, 1.75), (sign * 4.4, 1.75), (sign * 4.7, 1.45)], r(40, 10), at, axis), 0.05)
        g.detail(p, 'steel', revolve, [(sign * 3.0, 1.77), (sign * 3.18, 1.77)], 40, at, axis, False)
        for k in range(20 if g.high else 0):     # the grip on its rim
            a = 2 * math.pi * k / 20
            c, s = math.cos(a) * 1.76, math.sin(a) * 1.76
            place = (c, SCOPE + 3.8, -8.3 + s) if axis == 'y' else (sign * 3.8, SCOPE + c, -8.3 + s)
            g.detail(p, 'black', revolve, [(-0.42, 0.10), (0.42, 0.10)], 6, place, axis)
    g.detail(p, 'amber_line', gun.on_top(SCOPE + 4.7).shapes, [rect(-9.3, -7.3, -0.12, 0.12)], 0.02)
    # Bands, and a line of amber light at the back, where the player looks along it.
    for s in (1, -1):
        f = gun.on_side(s, 2.7)
        g.detail(p, 'black', f.shapes, [rect(-21.2 + k * 0.8, -20.8 + k * 0.8, SCOPE - 1.5, SCOPE + 1.5) for k in range(4)], 0.02)
        f = gun.flank(s, bell[1], bell[2])
        lines(g, p, f, [[(6.6, SCOPE + 1.5), (11.6, SCOPE + 1.5)], [(6.6, SCOPE - 1.5), (11.6, SCOPE - 1.5)]], 0.16)
        g.detail(p, 'snow', f.shapes, [rect(6.8, 11.4, SCOPE - 0.9, SCOPE + 0.9)], 0.02)
        g.detail(p, 'black', f.shapes, [[(7.4 + k * 0.7, SCOPE - 0.9), (7.7 + k * 0.7, SCOPE - 0.9), (8.2 + k * 0.7, SCOPE + 0.9), (7.9 + k * 0.7, SCOPE + 0.9)] for k in range(2)], 0.03)
        f = gun.on_side(s, 2.2)
        lines(g, p, f, [[(-15.8, SCOPE), (-12.4, SCOPE)], [(-4.2, SCOPE), (1.2, SCOPE)]], 0.14)
        screws(g, p, gun.on_side(s, 2.75), [(-10.9, SCOPE - 1.6), (-5.7, SCOPE - 1.6)], 0.2)
    g.detail(p, 'snow', gun.on_top(SCOPE + 2.7).shapes, [rect(-21.2, -18.4, -0.6, 0.6)], 0.02)
    # Its two mounts: open legs down to the rail.
    for z in (-14.6, -0.6):
        g.add('mounts', 'gunmetal', hard(loft((z - 1.3, 2.75, SCOPE - 2.75, SCOPE + 0.5, 0.5), (z + 1.3, 2.75, SCOPE - 2.75, SCOPE + 0.5, 0.5)), 25), 0.10)
        for s in (1, -1):
            g.add('mounts', 'gunmetal', hard(rings([[(s * x, y, zz) for x, zz in ((x0, z - w), (x1, z - w), (x1, z + w), (x0, z + w))] for y, x0, x1, w in ((SCOPE - 2.5, 0.9, 2.3, 1.25), (12.2, 1.0, 2.0, 0.9), (10.4, 0.7, 2.4, 1.5))]), 25), 0.08)
            screws(g, 'mounts', gun.on_side(s, 2.75), [(z, SCOPE - 1.7)], 0.26)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l

    # The barrel, free of everything in front of the receiver.
    g.add('barrel', 'graphite', revolve([(3.0, 2.0), (12.5, 2.0), (13.6, 1.62), (17.0, 1.62)], r(48, 14), (0, BORE, 0)), 0.08)
    g.add('barrel', 'graphite', flutes([(16.8, 1.58, 0.0), (19.0, 1.56, 0.0), (20.0, 1.55, 0.36), (54.5, 1.40, 0.32), (55.5, 1.40, 0.0), (61.0, 1.38, 0.0)]), 0.03)
    for z in (13.0, 56.6): g.add('barrel', 'steel', revolve([(z, 1.62 if z < 20 else 1.42), (z + 0.15, 1.95 if z < 20 else 1.66), (z + 1.2, 1.95 if z < 20 else 1.66), (z + 1.35, 1.6 if z < 20 else 1.4)], r(48, 14), (0, BORE, 0)), 0.04)
    # The nozzle: a round sleeve of steel over the muzzle, with rows of round holes for the gas.
    g.add('brake', 'steel', revolve([(58.4, 1.42), (58.7, 1.75), (59.6, 1.75), (59.9, 1.6)], r(56, 14), (0, BORE, 0)), 0.05)
    g.add('brake', 'gunmetal', revolve([(59.8, 1.60), (60.4, SLEEVE), (70.2, SLEEVE), (71.0, 1.75), (71.7, 1.72), (71.7, 1.10), (70.6, 1.0)], r(56, 14), (0, BORE, 0)), 0.06)
    for z in (60.9, 69.6): g.detail('brake', 'gap', revolve, [(z, SLEEVE + 0.015), (z + 0.16, SLEEVE + 0.015)], 56, (0, BORE, 0), 'z', False)
    g.add('brake', 'black', revolve([(70.7, 1.02), (70.9, 0.05)], r(32, 10), (0, BORE, 0)), 0)
    for row in range(4):
        for k in range(8):
            hole(g, 'brake', 62.4 + row * 2.0, 45 * k + (22.5 if row % 2 else 0), 0.56)

    # The chassis: graphite, from the receiver to the front of the forend, low enough to leave the barrel free.
    chassis = [(-22.5, 1.7, 2.6, 8.6, 0.6), (-20.0, 2.3, 1.2, 9.3, 0.7), (7.0, 2.4, 0.9, 9.3, 0.7), (10.0, 2.2, 0.6, 7.0, 0.6)]
    g.add('receiver', 'graphite', hard(loft(*chassis), 25), 0.12)
    fore = [(9.0, 2.2, 0.2, 3.4, 0.6), (13.0, 2.1, -0.1, 3.4, 0.6), (38.0, 1.7, 0.7, 3.2, 0.5), (42.0, 1.1, 1.6, 3.0, 0.3)]
    g.add('forend', 'graphite', hard(loft(*fore), 25), 0.10)
    # The rail on top, under the scope.
    g.add('receiver', 'gunmetal', loft((-20.5, 1.25, 9.1, 10.3, 0.2), (8.5, 1.25, 9.1, 10.3, 0.2)), 0.06)
    g.detail('receiver', 'black', gun.on_top(10.3).shapes, [rect(-19.8 + k * 1.5, -19.1 + k * 1.5, -1.25, 1.25) for k in range(19)], 0.02)

    # The white shells: long plates with slanted ends, over receiver and forend.
    for s, a, b, c in ((1, 'shell_left', 'fore_left', 'stock'), (-1, 'shell_right', 'fore_right', 'stock')):
        plate = [(-20.6, 8.4), (3.0, 8.4), (8.6, 5.6), (8.6, 1.6), (4.5, 1.4), (-7.0, 1.4), (-10.0, 3.0), (-20.6, 3.4)]
        g.add(a, 'snow', facet(s, plate, 2.2, 3.05, 0.95), 0.14)
        f = gun.on_side(s, 3.05)
        port = [(-6.6, 7.7), (1.0, 7.7), (2.6, 6.6), (2.6, 5.0), (-5.4, 5.0), (-6.6, 5.9)]         # the ejection port
        g.detail(a, 'gap', f.shapes, [gun.grow(port, 0.16)], 0.02)
        g.detail(a, 'gunmetal', f.shapes, [port], 0.03)
        g.detail(a, 'steel', f.raised, [[(-5.4, 7.0), (0.4, 7.0), (1.4, 6.3), (1.4, 5.7), (-5.4, 5.7)]], 0.10)
        lines(g, a, f, [[(-19.4, 7.5), (-8.6, 7.5)], [(-8.0, 2.4), (-6.2, 4.0), (6.6, 4.0)]], 0.15)
        neon(g, a, f, [(-19.2, 4.6), (-13.2, 4.6)], 'amber_line', 0.34, 0.5)
        g.detail(a, 'graphite', f.shapes, [[(-12.4 + k * 0.8, 4.2), (-12.0 + k * 0.8, 4.2), (-11.4 + k * 0.8, 5.0), (-11.8 + k * 0.8, 5.0)] for k in range(3)], 0.02)
        screws(g, a, f, [(-19.4, 6.4), (-9.0, 6.6), (6.6, 5.0), (3.4, 2.4), (-8.6, 3.4)], 0.24)
        plate = [(9.6, 2.9), (37.0, 2.75), (39.6, 1.9), (37.0, 1.1), (14.0, 0.5), (9.6, 0.7)]
        g.add(b, 'snow', facet(s, plate, 1.6, 2.65, 0.96), 0.10)
        f = gun.between((s * 2.65, 0, 9.6), (s * 2.65, 0, 39.6), (0, 1, 0), (s, 0, 0))
        g.detail(b, 'gap', f.shapes, [[(13.0 + k * 6.0, 1.15), (17.0 + k * 6.0, 1.15), (17.8 + k * 6.0, 2.3), (13.8 + k * 6.0, 2.3)] for k in range(4)], 0.02)
        g.detail(b, 'graphite', f.shapes, [[(13.25 + k * 6.0, 1.28), (16.9 + k * 6.0, 1.28), (17.5 + k * 6.0, 2.17), (13.9 + k * 6.0, 2.17)] for k in range(4)], 0.03)

    # The stock: a beam back to the magazine's well, the well, a butt on two struts, a cheek rest. The rest is open.
    g.add('stock', 'graphite', hard(loft((-31.5, 1.5, 4.2, 8.3, 0.5), (-21.5, 1.6, 4.4, 8.6, 0.5)), 25), 0.10)
    g.add('stock', 'graphite', hard(loft((-43.4, 1.7, 2.4, 8.6, 0.5), (-30.2, 1.8, 2.0, 8.6, 0.5)), 25), 0.12)
    for s in (1, -1):
        plate = [(-42.8, 8.2), (-26.0, 8.0), (-23.4, 6.6), (-29.4, 5.2), (-30.6, 2.6), (-42.8, 2.9)]
        g.add('stock', 'snow', facet(s, plate, 1.5, 2.35, 0.95), 0.12)
        f = gun.on_side(s, 2.35)
        lines(g, 'stock', f, [[(-41.6, 7.2), (-27.0, 7.2)], [(-41.6, 3.8), (-31.6, 3.8)]], 0.15)
        screws(g, 'stock', f, [(-41.6, 5.6), (-31.4, 5.6)], 0.24)
        g.detail('stock', 'graphite', f.shapes, [[(-40.0 + k * 1.1, 4.8), (-39.4 + k * 1.1, 4.8), (-38.6 + k * 1.1, 6.4), (-39.2 + k * 1.1, 6.4)] for k in range(5)], 0.02)
    g.add('stock', 'graphite', hard(loft((-42.6, 1.35, 9.6, 11.4, 0.5), (-41.6, 1.6, 9.4, 12.0, 0.6), (-29.5, 1.5, 9.4, 11.7, 0.6), (-27.0, 1.0, 9.4, 10.4, 0.3)), 25), 0.14)
    for z in (-40.0, -31.0): g.add('stock', 'steel', revolve([(8.3, 0.45), (9.7, 0.45)], r(20, 6), (0, 0, z), 'y'), 0)
    g.add('stock', 'gunmetal', bar([(-42.5, 6.6, 0, 1), (-47.2, 7.0, 0, 1)], 1.0, 0.8), 0.08)
    g.add('stock', 'gunmetal', bar([(-42.6, 3.2, 0.75, 0.66), (-47.2, -2.6, 0.75, 0.66)], 0.8, 0.65), 0.08)
    g.add('stock', 'graphite', hard(loft((-47.8, 1.6, -5.2, 11.0, 0.7), (-46.4, 1.4, -4.6, 10.4, 0.6)), 25), 0.12)
    g.add('stock', 'rubber', hard(loft((-49.4, 1.5, -4.8, 10.6, 0.7), (-47.7, 1.75, -5.4, 11.2, 0.7)), 25), 0.16)

    # The grip and the trigger in its guard.
    g.add('grip', 'graphite', hard(loft((-20.6, 1.5, -0.6, 2.8, 0.5), (-9.0, 1.7, -0.6, 2.2, 0.5)), 25), 0.10)
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in ((-16.6, 0.2, 2.7, 1.6, 0.05), (-17.0, -1.6, 2.2, 1.45, 0.08), (-18.0, -5.6, 2.15, 1.5, 0.10), (-19.2, -10.4, 2.5, 1.55, 0.10), (-19.4, -11.3, 2.4, 1.45, 0.10))]), 0.2)
    g.add('grip', 'gunmetal', bar([(-9.2, -0.4, 0.2, 1), (-8.9, -2.0, 0.9, 0.4), (-9.6, -4.3, 0.9, -0.4), (-11.6, -5.0, 0.1, -1), (-15.6, -4.9, 0, -1)], 0.65, 0.32), 0.08)
    g.add('grip', 'steel', bar([(-12.2, -0.4, 1, 0), (-12.0, -1.8, 1, 0.1), (-12.6, -3.4, 1, 0.3)], 0.35, 0.36), 0.05)

    scope(g)
    magazine(g, 'magazine')
    magazine(g, 'hand_mag', (16.7, -5.0, 58.0))
    return g


def amber(name='amber'):
    """The scope's glass, as a coated lens looks from outside: dark and deep in the middle, amber light gathered low
    in it, a bright thin edge, and a window mirrored in its upper half."""
    n = sh.Nodes(name)
    pos = n('NewGeometry')
    x = n.math('SUBTRACT', n('SeparateXYZ', {'Vector': pos}), GUN_X)
    y = n.math('SUBTRACT', n('SeparateXYZ', {'Vector': pos}, out=2), SCOPE)
    front = n.ramp(n('SeparateXYZ', {'Vector': pos}, out=1), 1.0, -1.0)          # (Blender's y: the gun's -z)
    size = n.math('ADD', 1.85, front)                                            # half the glass's width: 1.85 and 2.85
    u, v = n.math('DIVIDE', x, size), n.math('DIVIDE', y, size)
    round_ = lambda a, b, sy=1.0: n.math('SQRT', n.math('ADD', n.math('MULTIPLY', a, a), n.math('MULTIPLY', n.math('MULTIPLY', b, b), sy)))
    away = round_(u, v)
    both = lambda *f: f[0] if len(f) == 1 else n.math('MULTIPLY', f[0], both(*f[1:]))
    c = n.mix(n.ramp(away, 0.15, 0.95), (0.012, 0.0045, 0.0015), (0.075, 0.022, 0.0025))
    # The light gathered low in it: a soft crescent.
    low = both(n.ramp(round_(u, n.math('ADD', v, -0.30)), 0.72, 1.12), n.ramp(v, 0.25, -0.75))
    c = n.mix(low, c, (0.80, 0.30, 0.030))
    # The window: two panes, slanted, brighter to the top.
    lean = n.math('ADD', u, n.math('MULTIPLY', v, 0.35))
    inside = lambda t, a, b, soft=0.03: both(n.ramp(t, a - soft, a + soft), n.ramp(t, b + soft, b - soft))
    pane = both(n.math('ADD', inside(lean, -0.50, -0.16), inside(lean, -0.10, 0.12)), inside(v, 0.12, 0.66), n.ramp(v, -0.15, 0.75))
    c = n.mix(n.math('MULTIPLY', pane, 0.62), c, (0.92, 0.80, 0.62))
    # A second, weaker mirror image from the lens behind it.
    c = n.mix(both(inside(lean, 0.16, 0.36, 0.05), inside(v, -0.46, -0.20, 0.05), 0.28), c, (0.70, 0.45, 0.80))
    # Its ground edge.
    c = n.mix(both(n.ramp(away, 0.90, 0.97), 0.85), c, (0.95, 0.52, 0.14))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


GUN_X = 5.5
AMBER = (0.90, 0.33, 0.012)


def materials():
    m = det.materials(AMBER, AMBER)
    # New metal, without a scratch: blued steel, a satin silver-white, gunmetal, bright steel.
    m['graphite'] = gun.clean('graphite', (0.040, 0.044, 0.052), 0.20, (0.42, 0.46, 0.52))
    m['gunmetal'] = gun.clean('gunmetal', (0.115, 0.122, 0.135), 0.17, (0.62, 0.66, 0.72))
    m['snow'] = gun.clean('snow', (0.66, 0.69, 0.72), 0.24, (1.0, 1.0, 1.0), metallic=0.75)
    m['steel'] = gun.clean('steel', (0.46, 0.48, 0.50), 0.14, (0.95, 0.97, 1.0))
    m['brass'] = gun.clean('brass', (0.62, 0.30, 0.055), 0.18, (1.0, 0.75, 0.35))
    m['amber'] = amber()
    for end in ('', '_core'): m['amber_line' + end] = gun.shine_of('amber_line' + end, AMBER if not end else (1.0, 0.62, 0.20))
    return m


JOINTS = {'magazine': 'g1_bone40', 'hand_mag': 'g2_bone41'}         # all other parts: g0_bone33
SHINE = {'barrel': 20, 'brake': 22, 'receiver': 12, 'forend': 12, 'scope': 14, 'glass': 10, 'mounts': 10, 'stock': 9, 'shell_left': 9, 'shell_right': 9, 'fore_left': 9, 'fore_right': 9, 'magazine': 10, 'hand_mag': 10}
DETAIL = {'barrel': 0.55, 'brake': 1.0, 'receiver': 0.6, 'forend': 0.5, 'scope': 1.35, 'glass': 2.2, 'mounts': 0.7, 'shell_left': 1.25, 'shell_right': 0.95, 'fore_left': 0.9, 'fore_right': 0.7, 'stock': 0.95, 'grip': 0.45, 'magazine': 0.8, 'hand_mag': 0.9}
gun.SHAPE_COLOURS.update({'graphite': (0.05, 0.053, 0.058), 'snow': (0.75, 0.79, 0.81), 'amber': (1.0, 0.45, 0.03), 'amber_line': (1.0, 0.45, 0.03), 'brass': (0.8, 0.45, 0.1)})

if __name__ == '__main__':
    # Third person: ten times the first person's, measured from the Sniper Rifle's two meshes.
    gun.make('longshot', build, materials, 'tex_0D11', JOINTS, SHINE, DETAIL, GUN_X, 10.0, (-62, -25, -49), 0.6, spare=('hand_mag',), hidden=('hand_mag',), fine=True,
             eye=((20.5, 24.4, -44.3), 67, (-0.31, -0.29, 9.99), (0, 1, 0)), lamps={'amber_line': ((1.0, 0.45, 0.06), 5.0)})
