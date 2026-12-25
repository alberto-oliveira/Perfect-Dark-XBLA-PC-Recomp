# Chronos's model, made from scratch in Blender (headless). make_slowgun.py runs this.
#
#   blender --background --factory-startup --python chronos_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design, "Stasis": a revolver whose barrel is flying apart and stands still in that instant.
# Armour plates hang round a violet core, further out and more askew towards the front; thin struts
# hold them, so it still is a machine. Its end is whole: a plain muzzle with a sight. The drum has six glowing cells, and so
# does what the reload brings. No clock, dial or numeral.
#
# How it is made: with gun_kit.py's steps. The Magnum's skeleton animates it:
#   joint 33   the gun's body            joint 38   the hammer
#   joint 34   the drum                  joint 46   the six loose rounds, each a group (g4 to g9)
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import above, clean_metal, left, light, revolve, right
from gun_kit import bar, grip_ring, loft, plate, tilt
from shredder_model import Face, Gun, circle, rect, rings, screws, slab

BORE = 1.9            # the barrel's height
DRUM = 0.56           # the drum's
MUZZLE = 13.0         # make_slowgun.py moves the muzzle here
# The Magnum's loose rounds: their middles, from group 4 to 9 (measured), all z -15.1 to -11.7.
ROUNDS = [(29.25, 1.85), (27.95, 1.5), (27.65, 0.25), (28.55, -0.75), (29.85, -0.35), (30.25, 0.95)]
# The plates, stage by stage: z from and to, how far out they have flown, how askew (degrees).
STAGES = [(-7.4, -3.0, 0.10, 2), (-2.3, 1.7, 0.38, 6), (2.4, 5.9, 0.62, 9)]


def cell(g, part, x, y, z0, z1, radius, sides):
    """An energy cell: a glowing hexagon with a dark cap at each end."""
    g.add(part, 'violet', revolve([(z0 + 0.35, radius * 0.86), (z1 - 0.35, radius * 0.86)], sides, (x, y, 0), 'z', False), 0)
    for a, b in ((z0, z0 + 0.5), (z1 - 0.5, z1)): g.add(part, 'steel', revolve([(a, radius * 0.8), (a + 0.1, radius), (b - 0.1, radius), (b, radius * 0.8)], sides, (x, y, 0)), 0.03)
    g.detail(part, 'steel', revolve, [((z0 + z1) / 2 - 0.12, radius * 0.87), ((z0 + z1) / 2 - 0.12, radius * 0.95), ((z0 + z1) / 2 + 0.12, radius * 0.95), ((z0 + z1) / 2 + 0.12, radius * 0.87)], sides, (x, y, 0), 'z', False)


def shard(a0, a1, steps, sides, centre, slant):
    """A plate broken off askew: its two ends run slanting across it (`slant`: how far, back and front)."""
    o = plate(a0, a1, steps, sides, centre)
    zs = [z for z, _ in steps]
    z0, z1, middle = min(zs), max(zs), math.radians((a0 + a1) / 2)
    for v in o.data.vertices:       # Blender's axes: z up, -y forward
        across = (v.co.x * math.cos(middle) - (v.co.z - centre[1]) * math.sin(middle)) / 1.9
        t = (-v.co.y - z0) / (z1 - z0)
        v.co.y -= across * (slant[0] * (1 - t) + slant[1] * t)
    return o


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    random.seed(7)

    # The frame: round the drum's window, a block in front of it and the recoil shield behind.
    g.add('frame', 'metal', loft((-20.6, 0.85, -0.6, 1.3, 0.3), (-18.4, 1.15, -3.9, 2.9, 0.4), (-16.4, 1.45, -3.0, 3.7, 0.5), (-15.45, 1.45, -2.7, 3.8, 0.5)), 0.12)
    g.add('frame', 'steel', plate(0, 360, [(-16.0, 0.3), (-15.45, 0.3), (-15.45, 2.2), (-15.8, 2.2)], r(48, 12), (0, DRUM)), 0.08)
    g.add('frame', 'metal', loft((-15.6, 0.95, 3.05, 3.9, 0.3), (-9.6, 0.95, 3.05, 3.9, 0.3)), 0.10)
    g.add('frame', 'metal', loft((-15.8, 0.95, -2.75, -1.95, 0.25), (-9.6, 0.95, -2.75, -1.95, 0.25)), 0.10)
    front = [(-9.95, 1.35, -2.7, 3.9, 0.5), (-8.4, 1.5, -2.2, 4.1, 0.6), (-7.2, 1.25, -0.4, 3.7, 0.6)]
    g.add('frame', 'metal', loft(*front), 0.12)
    g.detail('frame', 'gap', gun.seam, front, -8.8)
    for side in (left, right):
        f = side(1.42, -1.6, -8.05 if side is left else -9.75)
        g.detail('frame', 'green', f.shapes, [rect(0.35, 1.35, 0.9, 1.15), rect(0.35, 1.35, 1.35, 1.6)], 0.06)
        f = side(1.42, -2.4, -15.8 if side is left else -18.0)
        g.detail('frame', 'steel', f.raised, f.frame(0.2, 2.0, 0.5, 4.6, 0.2), 0.10)
        g.detail('frame', 'violet', f.shapes, [rect(0.75, 1.45, 1.1 + k * 1.1, 1.75 + k * 1.1) for k in range(3)], 0.05)
        screws(g, 'frame', f, [(1.1, 0.0)], 0.22)
    # The rear sight and the line of light on the top strap, under the player's eyes.
    for x in (0.55, -0.55): g.add('sight', 'steel', slab([(-16.2, 3.6), (-15.9, 4.7), (-15.0, 4.7), (-13.6, 3.8)], 0.24, x=x), 0.05)
    top = above(0.95, 3.9, -9.9)
    g.detail('frame', 'gap', top.shapes, [rect(0.2, 3.4, 0.55, 1.35)], 0.02)
    g.detail('frame', 'violet', top.shapes, [rect(0.4 + k * 0.62, 0.8 + k * 0.62, 0.7, 1.2) for k in range(5)], 0.04)

    # The core: a thin tube of violet light in a cage of three steel rods, from the frame to the muzzle.
    g.add('core', 'violet', revolve([(-7.4, 0.62), (MUZZLE - 0.8, 0.50)], r(32, 8), (0, BORE, 0), 'z', False), 0)
    for a in (0, 120, 240):
        x, y = 0.95 * math.sin(math.radians(a + 60)), BORE + 0.95 * math.cos(math.radians(a + 60))
        g.add('rods', 'steel', revolve([(-7.4, 0.17), (MUZZLE - 0.7, 0.17)], r(12, 4), (x, y, 0), 'z', False), 0)
    for z in (-2.65, 2.05, 6.3):
        g.add('rods', 'metal', plate(0, 360, [(z - 0.28, 0.72), (z + 0.28, 0.72), (z + 0.28, 1.22), (z - 0.28, 1.22)], r(40, 10), (0, BORE)), 0.05)
    # The barrel's end, whole again: an eight-sided sleeve with a front sight, a crown and a bore.
    sleeve = [(6.4, 1.55, BORE - 1.55, BORE + 1.55, 0.62), (7.0, 1.85, BORE - 1.85, BORE + 1.85, 0.74), (11.2, 1.75, BORE - 1.75, BORE + 1.75, 0.70), (11.8, 1.45, BORE - 1.45, BORE + 1.45, 0.58)]
    g.add('sleeve', 'armour', loft(*sleeve), 0.10)
    g.detail('sleeve', 'gap', gun.seam, sleeve, 7.6)
    g.detail('sleeve', 'steel', loft, *[(z, w, BORE - w, BORE + w, w * 0.4) for z, w in ((10.3, 1.74), (10.35, 1.86), (10.8, 1.85), (10.85, 1.74))])
    for s in (1, -1):
        f = gun.on_side(s, 1.8)
        g.detail('sleeve', 'gap', f.shapes, [rect(8.1, 9.9, BORE - 0.42, BORE + 0.42)], 0.05)
        g.detail('sleeve', 'violet', f.shapes, [rect(8.25 + k * 0.55, 8.6 + k * 0.55, BORE - 0.28, BORE + 0.28) for k in range(3)], 0.07)
    g.add('sleeve', 'steel', slab([(8.4, BORE + 1.7), (10.6, BORE + 2.75), (11.1, BORE + 2.75), (11.3, BORE + 1.6)], 0.2), 0.04)
    g.add('muzzle', 'steel', plate(0, 360, [(MUZZLE - 1.4, 0.62), (MUZZLE - 1.4, 1.28), (MUZZLE - 0.2, 1.28), (MUZZLE, 1.1), (MUZZLE, 0.68)], r(48, 12), (0, BORE)), 0.07)

    # The plates. Each stage was once a closed eight-sided sleeve, cut in five uneven pieces.
    cuts = [(-32, 32), (38, 96), (102, 176), (184, 258), (264, 322)]
    for n, (z0, z1, out, askew) in enumerate(STAGES):
        for k, (a0, a1) in enumerate(cuts):
            a0, a1 = a0 + random.uniform(-3, 3) * n, a1 - random.uniform(0, 4) * n
            m = math.radians((a0 + a1) / 2)
            up = (math.sin(m), math.cos(m))
            fly = out * random.uniform(0.75, 1.25)
            shift = random.uniform(-0.25, 0.45) * n
            about = (up[0] * 1.9, BORE + up[1] * 1.9, (z0 + z1) / 2)
            turns = [random.uniform(0.5, 1.0) * askew * random.choice((-1, 1)) for _ in range(3)]
            turns[2] *= 0.6
            move = (up[0] * fly, up[1] * fly, shift)
            lay = lambda o: tilt(o, about, turns, move)
            slant = (random.uniform(-0.45, 0.45) * n, random.uniform(-0.8, 0.8) * (n + 0.4))
            wide = 1.95 - 0.05 * n
            g.add('plates', 'armour', lay(shard(a0, a1, [(z0, wide - 0.36), (z1, wide - 0.40), (z1 - 0.12, wide), (z0 + 0.25, wide + 0.06)], r(16, 2), (0, BORE), slant)), 0.07)
            # A light seam along its inside edge, a groove and a rivet outside.
            g.detail('plates', 'gap', lambda: lay(plate(a0 + 8, a1 - 8, [(z0 + 0.95, wide), (z0 + 0.95, wide + 0.08), (z0 + 1.12, wide + 0.08), (z0 + 1.12, wide)], 12, (0, BORE))))
            if k in (1, 4): g.detail('plates', 'green', lambda: lay(plate((a0 + a1) / 2 - 9, (a0 + a1) / 2 + 9, [(z1 - 1.0, wide), (z1 - 1.0, wide + 0.06), (z1 - 0.72, wide + 0.06), (z1 - 0.72, wide)], 8, (0, BORE))))
            # The strut that holds it: from the nearest collar to its middle.
            foot = (up[0] * 1.0, BORE + up[1] * 1.0, z0 - 0.35 if n else z0 + 1.0)
            head = (up[0] * (1.55 + fly), BORE + up[1] * (1.55 + fly), (z0 + z1) / 2 + shift)
            if n:
                side = (up[1] * 0.13, -up[0] * 0.13)
                g.add('struts', 'steel', rings([[(p[0] + side[0] * s, p[1] + side[1] * s, p[2] + 0.13 * e) for s, e in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for p in (foot, head)]), 0)

    # The drum: two dark plates on a hub, with the six cells between them.
    at = (0, DRUM, 0)
    g.add('drum', 'metal', revolve([(-15.2, 0.75), (-10.2, 0.75)], r(24, 6), at, 'z', False), 0)
    for a, b in ((-15.3, -14.5), (-10.9, -10.1)):
        g.add('drum', 'metal', revolve([(a, 1.9), (a + 0.12, 2.32), (b - 0.12, 2.32), (b, 1.9)], r(48, 12), at), 0.06)
    g.add('drum', 'steel', revolve([(-13.0, 0.9), (-12.9, 2.2), (-12.5, 2.2), (-12.4, 0.9)], r(48, 12), at), 0.05)
    for k in range(6):
        a = 2 * math.pi * (k + 0.5) / 6
        cell(g, 'cells', 1.42 * math.sin(a), DRUM + 1.42 * math.cos(a), -14.8, -10.6, 0.70, r(24, 6))
    # The six loose rounds of the reload.
    for k, (x, y) in enumerate(ROUNDS): cell(g, f'round{k}', x, y, -15.1, -11.7, 0.62, r(24, 6))

    # The hammer: a hook of steel.
    g.add('hammer', 'steel', slab([(-17.0, 1.2), (-16.6, 2.9), (-17.6, 3.1), (-18.2, 4.1), (-19.9, 4.5), (-19.9, 4.1), (-18.9, 3.4), (-18.6, 2.4), (-19.4, 1.2)], 0.36), 0.08)

    # The grip, where the Magnum's is: rubber with a steel backstrap and foot; the guard and trigger.
    path = [(-19.6, 0.4, 2.0, 1.05, 0.55), (-20.6, -2.2, 2.6, 1.35, 0.45), (-22.3, -5.6, 2.55, 1.45, 0.35), (-23.4, -9.0, 2.7, 1.5, 0.15), (-23.6, -10.6, 2.9, 1.5, 0.05)]
    g.add('grip', 'rubber', rings([grip_ring(*p) for p in path]), 0.22)
    g.add('grip', 'metal', rings([grip_ring(*p) for p in ((-23.6, -10.5, 3.1, 1.65, 0.05), (-23.6, -11.6, 3.0, 1.55, 0.03))]), 0.12)
    g.add('strap', 'steel', bar([(-20.0, 1.25, 0.2, 1), (-21.9, 0.0, 0.8, 0.9), (-23.15, -2.4, 1, 0.45), (-24.85, -5.8, 1, 0.3), (-26.15, -9.0, 1, 0.25), (-26.55, -10.8, 1, 0.05)], 0.66, 0.28), 0.08)
    back = Face((0.3, -8.8, -26.4), (0, 0.93, 0.36), (-1, 0, 0))
    back.n = -back.n if back.n.z > 0 else back.n
    g.detail('strap', 'violet', back.shapes, [rect(0.3 + k * 1.3, 1.1 + k * 1.3, 0.12, 0.48) for k in range(4)], 0.12)
    for side in (left, right):
        f = side(1.5, -8.6, -21.0 if side is left else -25.0)
        g.detail('grip', 'gap', f.shapes, [[(0.4 + k * 0.7, 0.2), (0.7 + k * 0.7, 0.2), (0.0 + k * 0.7, 3.4), (-0.3 + k * 0.7, 3.4)] if side is left else
                                           [(0.4 + k * 0.7, 0.2), (0.7 + k * 0.7, 0.2), (1.4 + k * 0.7, 3.4), (1.1 + k * 0.7, 3.4)] for k in range(5)], 0.04)
    g.add('guard', 'metal', bar([(-10.9, -2.5, 1, 0), (-11.4, -4.6, 1, 0.2), (-12.6, -6.4, 0.5, 0.9), (-15.6, -6.6, 0, 1), (-18.4, -5.4, -0.6, 0.8), (-19.6, -4.4, -0.6, 0.8)], 0.5, 0.2), 0.06)
    g.add('guard', 'steel', bar([(-14.6, -2.6, 1, 0), (-14.9, -4.0, 1, 0.1), (-14.3, -5.4, 1, 0.35)], 0.28, 0.26), 0.05)
    return g


JOINTS = {'drum': 'g0_bone34', 'cells': 'g0_bone34', 'hammer': 'g0_bone38', **{f'round{k}': f'g{1 + k}_bone46' for k in range(6)}}
SHINE = {'frame': 14, 'sight': 14, 'rods': 30, 'sleeve': 14, 'muzzle': 30, 'plates': 14, 'struts': 30, 'drum': 14, 'hammer': 18, 'strap': 12, 'guard': 24}
DETAIL = {'frame': 1.3, 'sight': 1.0, 'core': 0.6, 'sleeve': 1.1, 'plates': 1.25, 'cells': 0.9, 'drum': 0.9, 'grip': 0.8, 'guard': 0.7, 'struts': 0.4, 'rods': 0.6, 'hammer': 1.1, 'strap': 1.3,
          **{f'round{k}': 0.55 for k in range(6)}}


def materials():
    return {'gap': sh.flat('gap', (0.007, 0.007, 0.010)), 'rubber': sh.rubber(), 'violet': light('violet', (0.42, 0.10, 0.92), 0.45), 'green': light('green', (0.32, 0.80, 0.03), 0.6),
            'armour': clean_metal('armour', (0.034, 0.030, 0.048), (0.074, 0.066, 0.098), 0.24, (0.56, 0.53, 0.68)),
            'metal': clean_metal('metal', (0.017, 0.017, 0.022), (0.036, 0.036, 0.045), 0.26, (0.30, 0.30, 0.36)),
            'steel': clean_metal('steel', (0.09, 0.09, 0.11), (0.17, 0.17, 0.20), 0.22, (0.75, 0.75, 0.84))}


ROUND_PARTS = tuple(f'round{k}' for k in range(6))
if __name__ == '__main__':
    gun.make('chronos', build, materials, 'tex_0D07', JOINTS, SHINE, DETAIL, 0.0, 7.87, (-68.8, -19.5, -24.1), 0.6, spare=ROUND_PARTS)
