# The Plasma Rifle, made from scratch in Blender (headless). make_plasma.py runs this.
#
#   blender --background --factory-startup --python plasma_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a guest, after the gun of the same name in Turok 2 (its frame, redrawn; none of that game's files are used), in
# Perfect Dark's clean dark metal. Its signature is the frame: an open skeleton stock, and a bar that runs from the
# cut-corner collar in front back to a ribbed canister. The stock is two fifths of its length and the barrel a quarter; the
# grip leans forward; the magazine is flat and rectangular, with a blue edge. Green plasma shines between the canister's ribs.
# On the bar stands a small scope, which the original doesn't have: a lens in front, and at its rear end a monitor that shows its user
# the sniper's visor (the Containment ring, src/pd_plasma_visor.h), so that one can tell that this gun has a scope. The gun is
# held to the right of the head, so the monitor stands to the left above the scope, where the eyes are, but not so
# far left that it would hide the barrel.
#
# How it is made: with gun_kit.py's steps. The AR34's skeleton animates it:
#   joint 33          the gun's body
#   joint 38          the magazine; joint 39 the one that the left hand brings, kept beside the gun in the
#                     file, SPARE away from the first
# The right hand closes round z -10 to -5 below y -7.4, the left one lies under z 10 to 22 at y -7.5. Measured on the AR34.
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import bar, corner, crown, facet, flank, grip_ring, grow, lamp, light_at, loft, on_side, rings
from shredder_model import Gun, circle, rect, screws

MIDDLE = 28.4                       # the AR34's middle, across
SPARE = (18.1, 0.73, 24.55)         # from the magazine to the one the hand brings
BARREL, THIN = 0.9, -4.6            # the heights of the two barrels
CAN, CAN_R = 4.0, 2.45              # the canister's axis and radius
RIBS = [-15.4 + k * 1.34 for k in range(8)]
MAG = -18.8                         # where the magazine stands
SCREEN = (2.373, 1.378, -0.58)      # how far the monitor is from right behind the scope: to its left (+x), up, back. The user's own placing


def face_light(g, part, face, outline, frame=0.22):
    lamp(g, part, face, [outline], 0.05, frame, 1.2)


def dome(side, x, z, y, r, n):
    """A round rivet on a side."""
    steps = [(x - 0.2, r), (x + 0.12, r), (x + 0.34, r * 0.86), (x + 0.52, r * 0.58), (x + 0.6, 0.06)]
    return revolve([(side * a, q) for a, q in steps], n, (0, y, z), 'x', closed=False)


def block(y, x0, x1, z0, z1, cut):
    """One level of an upright rectangular piece with cut corners, for rings()."""
    return [(x1 - cut, y, z1), (x1, y, z1 - cut), (x1, y, z0 + cut), (x1 - cut, y, z0), (x0 + cut, y, z0), (x0, y, z0 + cut), (x0, y, z1 - cut), (x0 + cut, y, z1)]


def magazine(g, part, move):
    """A broad flat cartridge, and a narrower, longer one on each side of it, with a blue light down its rear edge."""
    dx, dy, dz = move
    z = MAG + dz
    piece = lambda *levels: gun.hard(rings([block(y + dy, x0 + dx, x1 + dx, z + z0, z + z1, cut) for y, x0, x1, z0, z1, cut in levels]))
    g.add(part, 'gunmetal', piece((-21.9, -0.9, 0.9, -4.0, 4.0, 0.25), (-21.5, -1.1, 1.1, -4.3, 4.3, 0.3), (-6.4, -1.1, 1.1, -4.3, 4.3, 0.3)), 0.06)
    for s in (1, -1):
        x = sorted((s * 0.9, s * 2.2))
        g.add(part + '_steel', 'frame', piece((-25.6, x[0] + 0.15, x[1] - 0.15, -2.1, 2.1, 0.25), (-25.2, x[0], x[1], -2.35, 2.35, 0.42), (-7.0, x[0], x[1], -2.35, 2.35, 0.42)), 0.05)
        f = on_side(s, s * dx + 2.2)
        g.detail(part + '_steel', 'gap', f.shapes, [rect(z - 2.0, z - 0.45, dy - 24.3, dy - 8.8)], 0.012)
        g.detail(part + '_steel', 'blue', f.shapes, [rect(z - 1.85, z - 0.6, dy - 24.1, dy - 9.0)], 0.02)
        g.detail(part + '_steel', 'blue_core', f.shapes, [rect(z - 1.45, z - 1.0, dy - 23.9, dy - 9.2)], 0.026)
        g.detail(part + '_steel', 'gap', f.shapes, [rect(z + 0.9, z + 1.05, dy - 24.3, dy - 8.8)], 0.012)
        g.detail(part, 'gap', on_side(s, s * dx + 1.1).shapes, [rect(z + 2.95, z + 3.15, dy - 20.6, dy - 8.2), rect(z - 3.15, z - 2.95, dy - 20.6, dy - 8.2)], 0.012)


def scope(g, n):
    """The scope on the bar (whose top is at y 6): two feet, a slim body with a lens in front, a monitor on a neck at its rear, up to the left."""
    for z in (8.6, 14.2): g.add('scope', 'steel', loft((z - 0.7, 0.9, 5.3, 7.0, 0.2), (z + 0.7, 0.9, 5.3, 7.0, 0.2)), 0.06)
    body = [(7.7, 1.05, 6.95, 8.85, 0.4), (8.15, 1.5, 6.5, 9.3, 0.5), (11.6, 1.35, 6.6, 9.1, 0.5), (12.4, 1.1, 6.9, 8.8, 0.5)]
    g.add('scope', 'frame', loft(*body), 0.1)
    for s in (1, -1): face_light(g, 'scope', flank(s, body[1], body[2]), [(10.0, 7.7), (11.3, 7.7), (11.3, 8.0), (10.0, 8.0)], 0.09)
    at = (0, 7.85, 0)
    g.add('scope_lens', 'gunmetal', revolve([(12.0, 1.0), (13.0, 1.3), (16.6, 1.5), (17.0, 1.38), (16.9, 1.15), (16.2, 1.1), (16.1, 0.05)], n, at, closed=False), 0)
    g.detail('scope_lens', 'glass', revolve, [(16.28, 1.06), (16.28, 0.05)], 48, at, 'z', False)
    g.detail('scope_lens', 'gap', revolve, [(14.6, 1.41), (14.74, 1.42)], 96, at, 'z', False)
    # The monitor leans back, towards the eye. Its face: across, and up from its lower edge.
    dx, dy, dz = SCREEN
    wide, low, high, lean, near = 2.35, 6.3 + dy, 10.1 + dy, 1.1, 5.0 + dz
    g.add('monitor', 'gunmetal', sh.slab([(near, low), (near + lean, high), (near + 1.9 + lean, high), (near + 2.6, low + 0.4), (near + 2.2, low)], wide, 0.3, dx), 0.08)
    # The neck that holds it: out of the scope's upper left edge, back into the middle of the monitor, with the pivot it tilts on.
    level = lambda x0, x1, y0, y1, z, cut: [(x1 - cut, y0, z), (x1, y0 + cut, z), (x1, y1 - cut, z), (x1 - cut, y1, z), (x0 + cut, y1, z), (x0, y1 - cut, z), (x0, y0 + cut, z), (x0 + cut, y0, z)]
    g.add('neck', 'frame', gun.hard(rings([level(1.4, 3.2, 8.5, 10.1, 7.0, 0.3), level(1.3, 3.1, 8.4, 10.0, 7.9, 0.3), level(-0.6, 1.1, 7.5, 9.0, 10.2, 0.3)])), 0.08)
    g.add('pivot', 'steel', revolve([(0.95, 0.05), (0.95, 0.5), (1.05, 0.6), (3.45, 0.6), (3.55, 0.5), (3.55, 0.05)], n, (0, 9.25, 7.85), 'x', closed=False), 0)
    # The monitor's front side, which others see: a seam and four screws.
    rise = math.hypot(0.4, high - low - 0.4)
    back = gun.drawing((dx, low + 0.4, near + 2.6), (1, 0, 0), (0, (high - low - 0.4) / rise, 0.4 / rise), (0, 0, 1))
    g.detail('monitor', 'gap', back.shapes, [rect(-2.0, 2.0, 2.55, 2.63)], 0.012)
    screws(g, 'monitor', back, [(u, v) for u in (-1.75, 1.75) for v in (0.35, 2.95)], 0.16)
    tall = math.hypot(high - low, lean)
    f = gun.drawing((dx, low, near), (1, 0, 0), (0, (high - low) / tall, lean / tall), (0, 0.3, -1))
    x, y0, y1 = wide - 0.5, 0.5, tall - 0.5
    g.detail('monitor', 'lip', f.shapes, [rect(-x - 0.12, x + 0.12, y0 - 0.12, y1 + 0.12)], 0.012)
    g.detail('monitor', 'screen', f.shapes, [rect(-x, x, y0, y1)], 0.02)
    # What it shows: the ring with its three clamps, the sight, and a row of cells below.
    mid, size = (y0 + y1) / 2 + 0.18, 1.02
    spot = lambda a, q: (q * math.sin(a), mid + q * math.cos(a))
    arc = lambda a, b, q0, q1: [spot(a, q0), spot(a, q1), spot(b, q1), spot(b, q0)]
    steps = 48
    g.detail('monitor', 'green', f.shapes, [arc(k * math.tau / steps, (k + 1) * math.tau / steps, size - 0.1, size + 0.1) for k in range(steps)], 0.028)
    g.detail('monitor', 'green_core', f.shapes, [arc(a - 0.17, a + 0.17, size - 0.2, size + 0.28) for a in (0.0, math.tau / 3, -math.tau / 3)], 0.036)
    g.detail('monitor', 'green_core', f.shapes, [circle(0, mid, 0.13, 16)] + [arc(a - 0.06 / 0.4, a + 0.06 / 0.4, 0.3, 0.55) for a in (k * math.pi / 2 for k in range(4))], 0.036)
    g.detail('monitor', 'green', f.shapes, [rect(-1.3 + k * 0.45, -0.98 + k * 0.45, y0 + 0.14, y0 + 0.36) for k in range(6)], 0.03)
    light_at(g, f.point(0, mid, 0.6), 0.25)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    n = r(72, 20)

    # ---- The receiver: slim plates of steel with slanted upper edges ----
    X = 2.9
    body = [(-28.0, 1.9, -5.6, -0.9, 0.9), (-23.0, X, -7.2, 1.6, 1.6), (2.4, X, -7.2, 1.6, 1.6), (3.4, 2.6, -6.9, 1.3, 1.5)]
    g.add('body', 'frame', loft(*body), 0.16)
    for s in (1, -1):
        top, f = corner(s, body[1], body[2]), on_side(s, X)
        # Slots along the slanted edge, in pairs as on the picture.
        for z in (1.0, -2.0, -11.8, -14.8):
            slot = [(z - 0.95, 0.72), (z + 0.75, 0.72), (z + 0.95, 0.88), (z + 0.95, 1.55), (z - 0.75, 1.55), (z - 0.95, 1.39)]
            g.detail('body', 'lip', top.shapes, [grow(slot, 0.1)], 0.012)
            g.detail('body', 'black', top.shapes, [slot], 0.025)
        # The raised dark panel.
        panel = [(-8.9, -6.2), (-5.2, -6.2), (-4.5, -5.4), (-4.5, -0.1), (-9.6, -0.1), (-9.6, -5.4)]
        g.add('panel', 'gunmetal', facet(s, panel, X - 0.1, X + 0.4, 0.6), 0.06)
        p = on_side(s, X + 0.4)
        inner = grow(panel, -0.75)
        g.detail('panel', 'gap', p.shapes, [grow(inner, 0.12)], 0.015)
        g.detail('panel', 'black', p.shapes, [inner], 0.02)
        for k in range(3): face_light(g, 'panel', p, [(-8.35 + 0.2 * k, -4.7 + k * 1.3), (-6.05 + 0.2 * k, -4.7 + k * 1.3), (-5.85 + 0.2 * k, -4.05 + k * 1.3), (-8.15 + 0.2 * k, -4.05 + k * 1.3)], 0.09)
        # Two round rivets, a dark window under each, seams and screws.
        for z, y, size in ((0.0, -2.4, 1.2), (-17.2, -2.5, 1.45)):
            g.detail('body', 'gap', f.shapes, [circle(z, y, size + 0.3, 40)], 0.012)
            g.add('rivets', 'steel', dome(s, X, z, y, size, r(48, 14)), 0.0)
        for window in (rect(-1.1, 1.1, -6.3, -4.5), rect(-20.6, -14.0, -6.4, -4.9)):
            g.detail('body', 'lip', f.shapes, [grow(window, 0.15)], 0.01)
            g.detail('body', 'black', f.shapes, [window], 0.02)
        g.detail('body', 'gap', f.shapes, [rect(-22.1, -21.94, -7.0, -0.2), rect(-11.3, -11.14, -7.0, -0.2)], 0.012)
        screws(g, 'body', f, [(-20.9, -0.9), (-12.4, -6.2), (-12.4, -0.9), (-3.4, -0.9), (-3.4, -6.2)], 0.24)

    # ---- The canister on top, in its cradle, with a low saddle behind it ----
    at = (0, CAN, 0)
    steps = [(-16.6, CAN_R - 1.0), (-16.5, CAN_R - 0.5)]
    for z in RIBS:
        for dz, dr in ((-0.42, -0.5), (-0.32, -0.08), (-0.18, 0.02), (0.18, 0.02), (0.32, -0.08), (0.42, -0.5)) if g.high else ((-0.42, -0.46), (-0.27, 0.0), (0.27, 0.0), (0.42, -0.46)):
            steps.append((z + dz, CAN_R + dr))
    steps += [(-5.0, CAN_R - 0.5)]
    g.add('canister', 'gunmetal', revolve([(-16.6, 0.05)] + steps, n, at, closed=False), 0)
    g.add('canister_steel', 'steel', revolve([(-5.3, 2.0), (-5.25, CAN_R + 0.05), (-5.05, CAN_R + 0.18), (1.6, CAN_R + 0.18), (1.75, CAN_R + 0.05)], n, at, closed=False), 0)
    g.add('canister_cap', 'gunmetal', revolve([(1.7, CAN_R - 0.1), (1.8, CAN_R + 0.26), (4.9, CAN_R + 0.26), (5.5, CAN_R - 0.1), (5.7, CAN_R - 0.6), (5.7, 0.05)], n, at, closed=False), 0)
    for z in (-3.7, 0.6): g.detail('canister_steel', 'gap', revolve, [(z - 0.08, CAN_R + 0.19), (z + 0.08, CAN_R + 0.19)], 96, at, 'z', False)
    for k in range(12):      # slots round the smooth band
        g.detail('canister_steel', 'black', gun.plate, k * 30 + 8, k * 30 + 22, [(-2.6, CAN_R + 0.1), (-1.0, CAN_R + 0.1), (-1.0, CAN_R + 0.205), (-2.6, CAN_R + 0.205)], 8, (0, CAN))
    for a, b in zip(RIBS, RIBS[1:]):        # a ring of plasma in each gap, nearly as high as the ribs: seen from behind it would sink
        z = (a + b) / 2
        g.add('coils', 'green', revolve([(z - 0.20, CAN_R - 0.5), (z - 0.14, CAN_R - 0.08), (z + 0.14, CAN_R - 0.08), (z + 0.20, CAN_R - 0.5)], n, at, closed=False), 0)
        g.detail('coils', 'green_core', revolve, [(z - 0.07, CAN_R - 0.06), (z + 0.07, CAN_R - 0.06)], 96, at, 'z', False)
        for k in range(12): light_at(g, ((CAN_R + 0.3) * math.sin(k * math.tau / 12), CAN + (CAN_R + 0.3) * math.cos(k * math.tau / 12), z), 0.16)
    g.add('cradle', 'gunmetal', loft((-15.6, 1.7, 1.2, 2.7, 0.3), (4.4, 1.7, 1.2, 2.7, 0.3)), 0.08)
    g.add('saddle', 'gunmetal', gun.hard(rings([block(y, -x, x, z0, z1, cut) for y, x, z0, z1, cut in ((1.2, 2.1, -22.4, -16.3, 0.6), (2.4, 2.0, -21.6, -16.3, 0.6), (4.6, 1.3, -18.9, -16.4, 0.5))])), 0.07)

    # ---- In front: the tube, the ribbed handguard, the collar with cut corners, the bar back to the canister ----
    g.add('tube', 'steel', revolve([(2.6, 2.3), (24.0, 2.3)], n, (0, 0.2, 0), closed=False), 0)
    for z in (4.6, 12.6): g.detail('tube', 'gap', revolve, [(z, 2.32), (z + 0.14, 2.32)], 96, (0, 0.2, 0), 'z', False)
    g.add('guard', 'black', loft((3.0, 2.5, -7.2, -0.7, 0.9), (24.0, 2.5, -7.2, -0.7, 0.9)), 0.05)
    for k in range(9):
        z = 5.2 + k * 2.1
        g.add('guard', 'gunmetal', loft(*[(z + dz, 2.5 + d, -7.2 - d, -1.0 + d, 0.9) for dz, d in ((-0.66, 0.03), (-0.44, 0.34), (0.44, 0.34), (0.66, 0.03))]), 0.05)
    collar = [(23.6, 2.9, -7.3, 3.4, 1.7), (24.0, 3.2, -7.6, 3.7, 1.8), (26.8, 3.2, -7.6, 3.7, 1.8), (27.4, 2.8, -7.2, 3.3, 1.6)]
    g.add('collar', 'frame', loft(*collar), 0.14)
    g.detail('collar', 'gap', gun.seam, collar, 26.1, 0.12)
    for s in (1, -1):
        f = corner(s, collar[1], collar[2])
        slot = rect(24.4, 25.7, 0.5, 2.05)
        g.detail('collar', 'lip', f.shapes, [grow(slot, 0.12)], 0.012)
        g.detail('collar', 'black', f.shapes, [slot], 0.022)
        face_light(g, 'collar', on_side(s, 3.2), [(24.6, -3.9), (25.2, -3.9), (25.2, -0.3), (24.6, -0.3)], 0.1)
        screws(g, 'collar', on_side(s, 3.2), [(24.9, 1.0), (24.9, -5.3)], 0.24)
    # The bar: slanting up from the collar, then back over the gun into the canister's cap.
    g.add('carry', 'gunmetal', bar([(25.6, 3.0, 0.29, 0.96), (17.4, 5.5, 0.15, 0.99), (4.6, 5.5, 0.0, 1.0)], 1.05, 0.5), 0.12)
    f = gun.between((0, 6.0, 17.0), (0, 6.0, 6.0), (1, 0, 0), (0, 1, 0))
    g.detail('carry', 'gap', f.shapes, [rect(1.4, 9.8, -0.42, 0.42)], 0.015)
    g.detail('carry', 'black', f.shapes, [rect(1.5, 9.7, -0.33, 0.33)], 0.02)

    scope(g, r(48, 14))

    # ---- The barrels: a long one with bands above, a thin one below ----
    at = (0, BARREL, 0)
    g.add('barrel', 'gunmetal', revolve([(26.6, 2.1), (33.2, 2.1)], n, at, closed=False), 0)
    tube = [(33.0, 2.0), (33.1, 2.22), (61.0, 2.22), (61.6, 2.1), (61.8, 1.9), (61.6, 1.62), (54.0, 1.5), (53.9, 0.05)]
    g.add('barrel', 'steel', revolve(tube, n, at, closed=False), 0)
    for z in (33.4, 38.4, 43.4):
        g.add('barrel_rings', 'gunmetal', revolve([(z - 0.95, 2.1), (z - 0.8, 2.52), (z + 0.8, 2.52), (z + 0.95, 2.1)], n, at, closed=False), 0.05)
    for z in (36.0, 41.0, 59.6): g.detail('barrel', 'gap', revolve, [(z, 2.235), (z + 0.14, 2.235)], 96, at, 'z', False)
    g.detail('barrel', 'green', revolve, [(54.15, 1.42), (54.15, 0.3)], 48, at, 'z', False)
    for k in range(6): light_at(g, (0.8 * math.sin(k), BARREL + 0.8 * math.cos(k), 57.0), 0.25)
    g.add('barrel_thin', 'steel', revolve([(26.6, 1.3), (40.6, 1.3), (41.0, 1.15), (41.0, 0.85), (38.0, 0.8), (37.9, 0.05)], r(48, 14), (0, THIN, 0), closed=False), 0.04)

    # ---- Under it: the grip that leans forward, the trigger, and the magazine's well ----
    g.add('grip', 'frame', sh.slab([(-13.4, -6.8), (-13.4, -8.2), (-11.6, -10.9), (-6.4, -10.9), (-4.2, -8.4), (-4.2, -6.8)], 1.75, 0.3), 0.1)
    lean = (0.86, 0.51)         # across it
    g.add('grip', 'frame', bar([(-9.9, -9.0, *lean), (-3.1, -20.4, *lean)], 1.6, 2.85), 0.35)
    g.add('grip', 'gunmetal', bar([(-3.4, -19.9, *lean), (-2.8, -20.9, *lean)], 1.75, 3.0), 0.2)
    g.add('grip', 'steel', bar([(-1.9, -6.8, 1.0, 0.0), (-1.6, -8.3, 1.0, -0.1), (-0.7, -9.7, 0.9, -0.5)], 0.42, 0.4), 0.05)
    g.add('well', 'gunmetal', loft((MAG - 5.0, 2.5, -8.1, -5.0, 0.7), (MAG + 5.0, 2.5, -8.1, -5.0, 0.7)), 0.12)
    magazine(g, 'mag', (0, 0, 0))
    magazine(g, 'new', SPARE)

    # ---- The skeleton stock, two fifths of the gun: a tube above, and one below that a slanted plate with a rivet joins to the receiver ----
    g.add('stock', 'frame', bar([(-25.0, -2.9, -0.03, 1.0), (-78.0, -4.7, -0.03, 1.0)], 1.45, 2.2), 0.55)
    g.add('stock', 'frame', bar([(-40.0, -10.5, -0.21, 0.98), (-78.0, -18.7, -0.21, 0.98)], 1.4, 2.1), 0.52)
    g.add('stock', 'frame', sh.slab([(-47.4, -11.0), (-43.2, -5.0), (-29.0, -3.0), (-26.6, -4.0), (-26.6, -6.0), (-31.4, -8.4), (-36.9, -13.2), (-39.0, -13.3)], 1.55, 0.35), 0.1)
    for s in (1, -1):
        g.detail('stock', 'gap', on_side(s, 1.55).shapes, [circle(-38.9, -9.1, 2.15, 40)], 0.012)
        g.add('rivets', 'steel', dome(s, 1.5, -38.9, -9.1, 1.9, r(40, 12)), 0.0)
        g.detail('stock', 'gap', on_side(s, 1.36).shapes, [rect(-70.2, -70.05, -5.6, -3.3), rect(-50.2, -50.05, -4.9, -2.7)], 0.012)
    butt = [(-76.4, -1.8), (-81.4, -1.8), (-82.2, -2.6), (-84.2, -21.6), (-83.4, -22.5), (-76.4, -22.5)]
    g.add('butt', 'gunmetal', sh.slab(butt, 1.8, 0.35), 0.1)
    for s in (1, -1):
        g.detail('butt', 'gap', on_side(s, 1.8).shapes, [[(-79.0, -2.2), (-78.84, -2.2), (-80.6, -22.1), (-80.76, -22.1)]], 0.012)
        screws(g, 'butt', on_side(s, 1.8), [(-77.7, -3.4), (-77.7, -20.9)], 0.3)
    return g


JOINTS = {'mag': 'g1_bone38', 'mag_steel': 'g1_bone38', 'new': 'g2_bone39', 'new_steel': 'g2_bone39'}   # all other parts: g0_bone33
SHINE = {'body': 22, 'canister_cap': 17, 'saddle': 14, 'butt': 10, 'grip': 18, 'panel': 18, 'rivets': 30, 'canister': 18, 'coils': 0, 'canister_steel': 32, 'cradle': 8, 'tube': 28, 'guard': 12, 'collar': 17, 'carry': 16, 'barrel': 32, 'barrel_rings': 12,
         'barrel_thin': 24, 'well': 8, 'mag': 9, 'mag_steel': 26, 'new': 9, 'new_steel': 26, 'stock': 22, 'scope': 20, 'scope_lens': 18, 'monitor': 12, 'neck': 16, 'pivot': 28}
DETAIL = {'canister_cap': 0.9, 'saddle': 0.9, 'butt': 0.3, 'body': 1.15, 'panel': 1.1, 'rivets': 0.8, 'canister': 1.0, 'coils': 0.5, 'canister_steel': 1.15, 'cradle': 0.4, 'tube': 0.8, 'guard': 0.8, 'collar': 1.0, 'carry': 0.9, 'barrel': 0.8,
          'barrel_rings': 0.7, 'barrel_thin': 0.5, 'grip': 0.45, 'well': 0.5, 'mag': 0.55, 'mag_steel': 0.45, 'new': 0.55, 'new_steel': 0.45, 'stock': 0.4, 'scope': 0.9, 'scope_lens': 0.9, 'monitor': 1.5, 'neck': 0.9, 'pivot': 0.9}
GREEN = (0.10, 1.0, 0.14)


def materials():
    return {'steel': gun.clean('steel', (0.075, 0.080, 0.088), 0.13, (0.72, 0.75, 0.78)),
            'frame': gun.clean('frame', (0.026, 0.0285, 0.032), 0.13, (0.46, 0.49, 0.53)),
            'gunmetal': gun.clean('gunmetal', (0.0055, 0.006, 0.0068), 0.13, (0.24, 0.255, 0.27), metallic=0.0),
            'black': sh.flat('black', (0.005, 0.005, 0.006)), 'gap': sh.flat('gap', (0.003, 0.003, 0.003)), 'lip': sh.flat('lip', (0.10, 0.105, 0.11)), 'rubber': sh.rubber(),
            'lit': gun.lit('lit', (0.01, 0.20, 0.02), GREEN, (0.72, 1.0, 0.70)),
            'green': gun.shine_of('green', (0.05, 0.62, 0.08)), 'green_core': gun.shine_of('green_core', (0.50, 1.0, 0.50)),
            'screen': gun.shine_of('screen', (0.004, 0.06, 0.014)), 'glass': gun.shine_of('glass', (0.02, 0.22, 0.06)),
            'blue': gun.shine_of('blue', (0.10, 0.36, 0.85)), 'blue_core': gun.shine_of('blue_core', (0.55, 0.82, 1.0))}


gun.SHAPE_COLOURS.update({'screen': (0.01, 0.12, 0.03), 'glass': (0.05, 0.4, 0.12), 'steel': (0.33, 0.35, 0.37), 'frame': (0.14, 0.15, 0.16), 'blue': (0.1, 0.4, 0.9), 'blue_core': (0.6, 0.85, 1.0), 'gunmetal': (0.045, 0.048, 0.052), 'green': (0.1, 0.9, 0.15), 'green_core': (0.5, 1.0, 0.5), 'black': (0.01, 0.01, 0.01), 'lit': (0.2, 1.0, 0.2)})

if __name__ == '__main__':
    # Third person and the eye: measured on the AR34's two meshes and a screenshot of it.
    gun.make('plasma', build, materials, 'tex_0FA1', JOINTS, SHINE, DETAIL, MIDDLE, 6.28, (-43.5, 4.5, 18.0), 0.6, spare=('new', 'new_steel'), hidden=('new', 'new_steel'), fine=True,
             eye=(10.9 + (0.0 if '--shape' in sys.argv else MIDDLE), 15.1, -35.2, 60.0, 0.0), lamps=(GREEN, 40.0), reference=('F:/Workspace/pd-models/plasma/ref/09C8.glb', MIDDLE))
