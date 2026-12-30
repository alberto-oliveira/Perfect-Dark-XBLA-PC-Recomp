# The Argos R1's launcher, made from scratch in Blender (headless). make_argos.py runs this.
#
#   blender --background --factory-startup --python argos_model.py -- <out dir> [--quick] [--no-render] [--shape] [--review <version>]
#
# The design: dataDyne, and a device rather than a gun (the user's wish): held in one hand, no receiver, barrel or
# magazine. In it sits a spider's egg: a dark shell with the spider's eight legs folded over it, a ball of light at each
# knee, and in the end that faces the player an eye that looks at them. A ring on a hinge holds the egg; before it are a
# gate of light and two fangs that show it the way out. A reload tips the ring up, and the left hand puts in a new egg.
#
# How it is made: with gun_kit.py's steps. The Tranquilizer's skeleton animates it; its three capsules are our eggs:
#   joint 33   the body, whose hinge is at (0, 0, 0)
#   joint 35   the egg that a reload throws out: here two halves of an empty shell
#   joint 36   the egg in the ring
#   joint 38   the egg that the hand brings
#   joint 37   turns with the hinge and has nothing on it in the game's gun. The ring is on it, and the game code puts it
#              where joint 36 is (src/main.cpp ArgosPoseGun): so the ring is made at joint 36's place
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
from mathutils import Matrix, Vector
from shredder_model import Gun, rect, rings, screws

SEATS = {'shell': (0.0, 6.0, 4.1), 'mag': (0.0, 6.0, 7.25), 'ring': (0.0, 6.0, 7.25), 'spare': (0.0, 6.0, 10.33)}     # where the joints rest
OFF = Vector((0.0, 0.5, 0.35))      # the egg's middle, seen from its joint: +y towards its eye, +z up once it is seated
# From a joint's own space to where it is seated, seen from the body: measured in the game with the Tranquilizer.
SEATED = Matrix(((1, 0, 0, 0), (0, 0.469, 0.883, 1.076), (0, -0.883, 0.469, -1.914), (0, 0, 0, 1)))


sh.LETTERS.update({
    'R': [[(0, 0), (0, 6), (1, 6), (1, 0)], [(1, 5), (1, 6), (3.4, 6), (4, 5.4), (4, 5)], [(3, 5), (4, 5), (4, 3), (3, 3)], [(1, 2.2), (1, 3.1), (4, 3.1), (3.4, 2.2)], [(1.7, 2.3), (2.9, 2.3), (4.1, 0), (2.9, 0)]],
    '1': [[(1.6, 0), (1.6, 6), (2.6, 6), (2.6, 0)], [(0.6, 4.6), (1.6, 6), (1.6, 4.8), (1.1, 4.1)]],
})


def beam(points, wide, thick, out):
    """A bent bar through `points`: (half as wide, half as thick) at each; `out`: the side its back is on, at each."""
    cuts = []
    for i, p in enumerate(points):
        p, a, b = Vector(p), Vector(points[max(i - 1, 0)]), Vector(points[min(i + 1, len(points) - 1)])
        way = (b - a).normalized()
        side = way.cross(Vector(out[i])).normalized()
        up = side.cross(way)
        w, t = wide[i], thick[i]
        cuts.append([tuple(p + side * w * u + up * t * v) for u, v in ((1, -0.4), (0.55, -1), (-0.55, -1), (-1, -0.4), (-1, 0.35), (-0.5, 1), (0.5, 1), (1, 0.35))])
    return rings(cuts)


def arc(section, first, last, steps, at, axis='y'):
    """Part of a hoop about an axis through `at`: section = [(along the axis, radius), ...]; its angles in degrees, from
    +z for the axis y and from +y for the axis z, towards +x."""
    cuts = []
    for k in range(steps + 1):
        a = math.radians(first + (last - first) * k / steps)
        s, c = math.sin(a), math.cos(a)
        cuts.append([(at[0] + r * s, at[1] + h, at[2] + r * c) if axis == 'y' else (at[0] + r * s, at[1] + r * c, at[2] + h) for h, r in section])
    return rings(cuts)


def egg_wide(y):
    """How wide the egg's shell is, `y` from its middle: fatter at the back, slimmer at the eye."""
    t = max(-1.0, min(1.0, y / (3.5 if y > 0 else 3.9)))
    return 2.45 * math.sqrt(max(0.0, 1.0 - abs(t) ** (2.3 if y > 0 else 2.1)))


def egg(g, part):
    """The spider's egg, about its joint's place at rest."""
    r = lambda h, l: h if g.high else l
    rest = Vector(SEATS[part]) + OFF
    at = tuple(rest)
    # The shell, cut off where the eye is. Dark, with a groove round its waist.
    ys = [-3.9, -3.75, -3.3, -2.5, -1.4, 0.0, 1.2, 2.2, 2.75] if g.high else [-3.9, -3.3, -1.6, 0.4, 2.0, 2.75]
    g.add(part, 'gunmetal', revolve([(y, max(0.05, egg_wide(y))) for y in ys], r(56, 20), at, 'y', closed=False), 0)
    for y in (-2.3, 1.0): g.detail(part, 'line', revolve, [(y - 0.07, egg_wide(y - 0.07) + 0.015), (y + 0.07, egg_wide(y + 0.07) + 0.015)], 56, at, 'y', False)
    # The eye: a steel ring and the lens, as the spider's own.
    g.add(part, 'steel', revolve([(2.5, 1.72), (3.05, 1.72), (3.3, 1.5), (3.3, 1.28), (3.0, 1.14)] if g.high else [(2.5, 1.72), (3.2, 1.6), (3.1, 1.15)], r(48, 16), at, 'y', closed=False), 0)
    g.add(part, 'lens', revolve([(3.0, 1.2), (3.35, 1.02), (3.6, 0.66), (3.7, 0.3), (3.72, 0.02)] if g.high else [(3.0, 1.2), (3.45, 0.85), (3.72, 0.03)], r(48, 16), at, 'y', closed=False), 0)
    # The legs, folded: from the back of the shell to a knee at its waist, and on to beside the eye.
    for k in range(8):
        a = math.radians(22.5 + 45 * k)
        n = Vector((math.sin(a), 0, math.cos(a)))
        on = lambda y, lift: tuple(rest + n * (egg_wide(y) + lift) + Vector((0, y, 0)))
        knee = 0.2
        back, front = [-3.0, -2.0, -0.75], [1.05, 1.9, 2.75]
        if not g.high: back, front = [-3.0, -0.75], [1.05, 2.75]
        n0 = lambda count: [tuple(n)] * count
        pick = lambda three: three if g.high else (three[0], three[2])
        g.add(part, 'alloy', beam([on(y, 0.16) for y in back], pick((0.16, 0.34, 0.38)), pick((0.16, 0.24, 0.26)), n0(len(back))), 0.06)
        g.add(part, 'steel', beam([on(y, 0.16) for y in front], pick((0.32, 0.26, 0.12)), pick((0.24, 0.20, 0.10)), n0(len(front))), 0.05)
        ball = [(-0.52, 0.03), (-0.36, 0.38), (0.0, 0.52), (0.36, 0.38), (0.52, 0.03)]
        g.add(part, 'ball', revolve(ball, r(24, 6), on(knee, 0.12), 'y', closed=False), 0)


def ring(g):
    """What holds the egg: a horseshoe about its waist, open below, with four fingers along its back, and the hinge's arms."""
    r = lambda h, l: h if g.high else l
    rest = Vector(SEATS['ring']) + OFF
    at = tuple(rest)
    hoop = [(-0.95, 3.15), (-0.6, 3.02), (0.35, 3.02), (0.65, 3.2), (0.65, 3.6), (0.3, 3.92), (-0.6, 3.92), (-0.95, 3.65)] if g.high else [(-0.95, 3.05), (0.65, 3.05), (0.6, 3.7), (-0.6, 3.92)]
    g.add('ring', 'alloy', arc(hoop, -128, 128, r(48, 22), at), 0.07)
    g.detail('ring', 'gap', arc, [(0.60, 3.30), (0.68, 3.30), (0.68, 3.62), (0.60, 3.62)], -112, 112, 48, at)
    g.detail('ring', 'line', arc, [(0.60, 3.38), (0.71, 3.38), (0.71, 3.54), (0.60, 3.54)], -110, 110, 48, at)
    for s in (1, -1):       # the arms to the hinge, whose middle is 2.2 below the joint
        hinge = Vector(SEATS['ring']) + Vector((s * 3.95, -2.2, -0.05))
        g.add('ring', 'alloy', beam([tuple(hinge), tuple(hinge + Vector((s * 0.02, 1.1, 0.15))), tuple(rest + Vector((s * 3.62, -0.1, 0)))], (0.95, 0.8, 1.0), (0.26, 0.28, 0.34), [(s, 0, 0)] * 3), 0.08)
    for turn in (-122, 122):        # its two ends: lugs
        a = math.radians(turn)
        n = Vector((math.sin(a), 0, math.cos(a)))
        side = Vector((n.z, 0, -n.x))
        g.add('ring', 'steel', beam([tuple(rest + n * 3.5 + side * u + Vector((0, -0.15, 0))) for u in (-0.55, 0.55)], (1.0, 1.0), (0.62, 0.62), [tuple(n)] * 2), 0.1)
    for turn in (-100, -38, 38, 100):       # the fingers hold it from behind
        a = math.radians(turn)
        n = Vector((math.sin(a), 0, math.cos(a)))
        path = [(-0.5, 3.45), (-1.7, 3.2), (-3.0, 2.45), (-3.7, 1.75)] if g.high else [(-0.5, 3.45), (-1.9, 3.15), (-3.7, 1.75)]
        g.add('ring', 'gunmetal', beam([tuple(rest + n * d + Vector((0, y, 0))) for y, d in path], (0.62, 0.55, 0.42, 0.2) if g.high else (0.62, 0.55, 0.2), (0.32, 0.30, 0.24, 0.12) if g.high else (0.32, 0.3, 0.12), [tuple(n)] * len(path)), 0.07)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    for part in ('mag', 'spare'): egg(g, part)
    ring(g)
    # What a reload throws out: two halves of an empty shell.
    rest = Vector(SEATS['shell'])
    for s in (1, -1):
        husk = [(-2.9, 0.6), (-2.2, 1.6), (-0.8, 2.3), (0.8, 2.3), (0.8, 2.12), (-0.8, 2.12), (-2.1, 1.4), (-2.7, 0.5)]
        g.add('shell', 'gunmetal', arc(husk if high else [husk[k] for k in (0, 2, 3, 4, 7)], 20 if s > 0 else 200, 160 if s > 0 else 340, r(20, 6), tuple(rest + Vector((s * 0.5, s * 0.4, 0)))), 0.03)

    # The saddle: a low, flat body between the grip and the egg, that rises to a hinge on each side. Over the hand (behind
    # z = 3) it is as thin and narrow as the Tranquilizer, or it cuts into the hand; before the fingers it is deeper.
    saddle = [(-0.3, 0.9, -2.75, -2.5, 0.1), (0.6, 1.5, -3.05, -2.42, 0.25), (2.6, 1.8, -3.25, -2.45, 0.32), (4.6, 2.1, -4.0, -2.45, 0.6), (6.6, 1.7, -4.0, -2.6, 0.5), (8.4, 0.7, -3.5, -3.0, 0.2)]
    g.add('body', 'gunmetal', hard(loft(*saddle), 25), 0.14)
    for z in (3.4, 6.0): g.detail('body', 'gap', gun.seam, saddle, z, 0.13)
    for s in (1, -1):
        f = gun.flank(s, saddle[3], saddle[4])
        if high: gun.neon(g, 'body', f, [(4.75, -3.2), (5.8, -3.2)], 'line', 0.16, 0.4)
        # The arm up to the hinge, and the hinge: a flat drum with a lit ring.
        g.add('body', 'gunmetal', beam([(s * 1.4, -2.85, 2.0), (s * 3.7, -2.35, 1.5), (s * 4.65, -1.0, 0.5), (s * 4.75, 0.0, 0.0)], (1.3, 1.25, 1.1, 0.95), (0.38, 0.45, 0.45, 0.4), [(0, -1, 0), (s * 0.7, -0.7, 0), (s, -0.2, 0), (s, 0, 0)]), 0.12)
        turn = lambda steps: [(s * a, b) for a, b in steps]
        g.add('body', 'alloy', revolve(turn([(4.15, 0.05), (4.15, 1.35), (4.35, 1.55), (5.2, 1.55), (5.45, 1.3), (5.45, 0.05)]), r(48, 20), (0, 0, 0), 'x', closed=False), 0.05)
        g.detail('body', 'gap', revolve, turn([(5.40, 0.72), (5.47, 0.72), (5.47, 1.08), (5.40, 1.08)]), 48, (0, 0, 0), 'x', False)
        g.detail('body', 'line', revolve, turn([(5.42, 0.80), (5.50, 0.80), (5.50, 1.00), (5.42, 1.00)]), 48, (0, 0, 0), 'x', False)
        g.detail('body', 'steel', revolve, turn([(5.40, 0.42), (5.62, 0.36), (5.62, 0.02)]), 24, (0, 0, 0), 'x', False)

    # The gate: a hoop before the egg, wide enough for it, with light on its inner side and on the side the player sees.
    gate = (0.0, 0.55, 5.6)
    hoop = [(-0.75, 3.6), (-0.45, 3.4), (0.5, 3.4), (0.8, 3.65), (0.7, 4.15), (0.2, 4.45), (-0.4, 4.4), (-0.75, 4.1)] if high else [(-0.75, 3.45), (0.75, 3.45), (0.6, 4.25), (-0.6, 4.35)]
    g.add('gate', 'gunmetal', revolve([*hoop, hoop[0]], r(64, 28), gate, closed=False), 0)
    g.detail('gate', 'gap', revolve, [(-0.70, 3.68), (-0.78, 3.70), (-0.78, 4.06), (-0.70, 4.08)], 64, gate, 'z', False)
    g.detail('gate', 'line', revolve, [(-0.74, 3.78), (-0.82, 3.78), (-0.82, 3.96), (-0.74, 3.96)], 64, gate, 'z', False)
    g.detail('gate', 'line', revolve, [(-0.12, 3.385), (0.12, 3.385)], 64, gate, 'z', False)
    g.add('gate', 'alloy', beam([(0, -2.9, 5.0), (0, -3.6, 5.6), (0, -3.9, 6.4)], (1.5, 1.3, 0.8), (0.7, 0.75, 0.5), [(0, -1, 0)] * 3), 0.1)

    # The fangs, from the hinges past the gate: two beams each, with a ball of light at the joint, as the spider's legs.
    for s in (1, -1):
        g.add('fangs', 'alloy', beam([(s * 4.75, 0.1, 0.8), (s * 5.15, 0.55, 3.0), (s * 5.2, 0.75, 5.6), (s * 5.0, 0.8, 7.9)], (0.95, 0.85, 0.75, 0.55), (0.42, 0.5, 0.45, 0.35), [(s, 0, 0)] * 4), 0.1)
        g.add('fangs', 'ball', revolve([(-0.85, 0.04), (-0.6, 0.62), (0.0, 0.85), (0.6, 0.62), (0.85, 0.04)], r(28, 12), (s * 4.85, 0.8, 8.8), closed=False), 0)
        g.add('fangs', 'gunmetal', beam([(s * 4.7, 0.8, 9.6), (s * 4.3, 0.75, 12.0), (s * 3.3, 0.6, 14.4), (s * 2.3, 0.4, 15.9)], (0.6, 0.62, 0.4, 0.08), (0.36, 0.42, 0.28, 0.06), [(s, 0, 0), (s, 0, 0.2), (s, 0, 0.6), (s, 0, 0.7)]), 0.08)

    # The grip: round, a little bent, with a cap; its button is before the finger. No guard. It is as thick as the
    # Tranquilizer's all along, because the hand is closed around that one.
    grip = [(-2.9, 1.5, 1.2, 1.2), (-4.25, 0.95, 1.5, 1.2), (-5.4, 0.4, 1.5, 1.12), (-6.5, 0.1, 1.38, 1.02), (-8.0, -0.2, 1.38, 0.96), (-9.4, -0.3, 1.6, 1.0), (-10.3, -0.35, 1.8, 1.3)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.08) for y, z, d, w in grip][::-1]), 0.14)
    g.add('grip', 'alloy', rings([grip_ring(z, y, d, w, 0.08) for y, z, d, w in ((-11.3, -0.5, 1.4, 1.0), (-11.0, -0.5, 1.85, 1.4), (-10.2, -0.4, 1.9, 1.5))]), 0.08)
    g.add('grip', 'steel', beam([(0, -4.7, 1.9), (0, -4.7, 2.5)], (0.5, 0.45), (0.6, 0.5), [(0, 1, 0)] * 2), 0.12)
    return g


UPRIGHT = Matrix(((1, 0, 0, 0), (0, 1, 0, 2.195), (0, 0, 1, 0.052), (0, 0, 0, 1)))      # the same while a reload has it tipped up


def seat(part, obj):
    """Puts the egg and the ring where they are in the game's hands."""
    if part in ('mag', 'ring'): gun.place(obj, (UPRIGHT if '--upright' in gun.ARGS else SEATED) @ Matrix.Translation(-Vector(SEATS[part])))


JOINTS = {'mag': 'g2_bone36', 'spare': 'g3_bone38', 'shell': 'g1_bone35', 'ring': 'g0_bone37'}
SHINE = {'body': 34, 'gate': 34, 'fangs': 36, 'ring': 36, 'mag': 36, 'spare': 36, 'shell': 30}
DETAIL = {'body': 1.0, 'gate': 1.0, 'fangs': 1.0, 'ring': 1.2, 'grip': 0.6, 'mag': 1.3, 'spare': 0.9, 'shell': 0.3}


def materials():
    m = spider.materials()
    m.update({'lens': gun.clean('lens', (0.010, 0.011, 0.013), 0.06, (0.10, 0.11, 0.13), metallic=0.0),      # dark: the game code lights it
              'ball': gun.clean('ball', (0.030, 0.031, 0.034), 0.10, (0.20, 0.21, 0.24), metallic=0.0),       # so are the knees
              'line': gun.shine_of('line', (0.55, 0.80, 1.0)), 'line_core': gun.shine_of('line_core', (0.9, 0.97, 1.0)),
              'lip': sh.flat('lip', (0.16, 0.17, 0.19)), 'rubber': sh.rubber()})
    return m


gun.SHAPE_COLOURS.update({'line': (0.5, 0.8, 1.0), 'rubber': (0.018, 0.018, 0.02)})
EYE = ((10.3, 10.95, -32.1), 60, (0.0, 0.0, 1.0), (0, 1, 0))      # the player's eye, measured in the game

if __name__ == '__main__':
    gun.make('argos', build, materials, 'tex_0F9B', JOINTS, SHINE, DETAIL, 0.0, 10.0, (47.0, 5.5, 21.0), 0.6, spare=('spare', 'shell'), hidden=('spare', 'shell'), pose=seat, tp_pose=seat,
             fine=True, reference=('F:/Workspace/pd-models/argos/ref/09D8.glb', 0.0), eye=EYE, lamps={'line': ((0.55, 0.80, 1.0), 2.0)}, lights={'lens': (1.0, 0.10, 0.05), 'ball': (1.0, 0.14, 0.08)})
