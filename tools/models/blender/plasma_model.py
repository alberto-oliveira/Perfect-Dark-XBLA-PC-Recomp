# The Plasma Rifle, made from scratch in Blender (headless). make_plasma.py runs this.
#
#   blender --background --factory-startup --python plasma_model.py -- <out dir> [--quick] [--no-render] [--shape]
#
# The design: a guest, after the gun of the same name in Turok 2 (its frame, redrawn; none of that game's files are used), in
# Perfect Dark's clean dark metal. Its signature is the frame: an open skeleton stock, and a bar that runs from the
# cut-corner collar in front back to a big ribbed canister, which lies before a tall slanted block. Green plasma shines
# between the canister's ribs and in the two cylinders that are its magazine.
#
# How it is made: with gun_kit.py's steps. The AR34's skeleton animates it:
#   joint 33          the gun's body
#   joint 38          the magazine (two cylinders); joint 39 the one that the left hand brings, kept beside the gun in the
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
BARREL, THIN = -0.6, -5.4           # the heights of the two barrels
CAN, CAN_R = 5.7, 3.6               # the canister's axis and radius
RIBS = [-9.6 + k * 1.72 for k in range(8)]
CYLINDERS = (-15.9, -21.7)          # where the magazine's two cylinders stand


def face_light(g, part, face, outline, frame=0.22):
    lamp(g, part, face, [outline], 0.05, frame, 1.2)


def dome(side, x, z, y, r, n):
    """A round rivet on a side."""
    steps = [(x - 0.2, r), (x + 0.12, r), (x + 0.34, r * 0.86), (x + 0.52, r * 0.58), (x + 0.6, 0.06)]
    return revolve([(side * a, q) for a, q in steps], n, (0, y, z), 'x', closed=False)


def magazine(g, part, move):
    """Two cylinders side by side, a yoke that joins them, and a window of plasma down each side of both."""
    dx, dy, dz = move
    r = lambda h, l: h if g.high else l
    n = r(48, 14)
    for z in CYLINDERS:
        at = (dx, dy, z + dz)
        g.add(part, 'gunmetal', revolve([(-8.0, 2.1), (-9.2, 2.45), (-10.4, 2.45), (-10.7, 2.2), (-22.4, 2.2), (-22.7, 2.5), (-24.0, 2.5), (-24.5, 2.2), (-24.6, 1.5)], n, at, 'y'), 0.06)
        g.add(part + '_steel', 'steel', revolve([(-11.6, 2.25), (-11.7, 2.5), (-12.5, 2.5), (-12.6, 2.25)], n, at, 'y', closed=False), 0.05)
        g.add(part + '_steel', 'steel', revolve([(-20.6, 2.25), (-20.7, 2.5), (-21.5, 2.5), (-21.6, 2.25)], n, at, 'y', closed=False), 0.05)
        for s in (1, -1):
            # The window follows the round wall: three panes side by side.
            for a in (-26, 0, 26):
                t = math.radians(a)
                out = (s * math.cos(t), 0, math.sin(t))
                f = gun.drawing((dx + out[0] * 2.17, dy, z + dz + out[2] * 2.17), (-s * math.sin(t), 0, math.cos(t)), (0, 1, 0), out)
                if a == 0: face_light(g, part, f, rect(-0.42, 0.42, -19.4, -13.8), 0.16)
                else: g.detail(part, 'green', f.shapes, [rect(-0.34, 0.34, -19.2, -14.0)], 0.05)
    # The yoke between them, where the hand holds the pair.
    y = lambda v: v + dy
    mid = (CYLINDERS[0] + CYLINDERS[1]) / 2 + dz
    g.add(part, 'gunmetal', rings([[(dx + x, y(a), mid + e) for a, e in ((-11.0, -2.4), (-11.0, 2.4), (-22.6, 2.4), (-22.6, -2.4))] for x in (-1.0, 1.0)]), 0.1)


def build(high):
    g = Gun(high)
    r = lambda h, l: h if high else l
    n = r(72, 20)

    # ---- The body: broad plates with slanted upper edges ----
    body = [(-25.0, 3.3, -6.2, 2.6, 1.5), (-22.5, 4.2, -8.8, 3.6, 2.2), (15.2, 4.2, -8.2, 3.6, 2.2), (17.0, 3.7, -7.6, 3.0, 2.0)]
    g.add('body', 'gunmetal', loft(*body), 0.20)
    for s in (1, -1):
        side, top = flank(s, body[1], body[2]), corner(s, body[1], body[2])
        # Slots along the slanted edge, in pairs as on the picture.
        for z in (13.2, 10.2, 7.2, -4.6, -8.0, -11.4):
            slot = [(z - 1.05, 0.95), (z + 0.85, 0.95), (z + 1.05, 1.15), (z + 1.05, 1.95), (z - 0.85, 1.95), (z - 1.05, 1.75)]
            g.detail('body', 'lip', top.shapes, [grow(slot, 0.12)], 0.012)
            g.detail('body', 'black', top.shapes, [slot], 0.025)
        # The raised dark panel, that bends over the edge.
        x = 4.2
        panel = [(-1.9, -7.0), (3.2, -7.0), (4.0, -6.0), (4.0, 0.9), (-2.9, 0.9), (-2.9, -6.0)]
        g.add('panel', 'gunmetal', facet(s, panel, x - 0.1, x + 0.55, 0.9), 0.07)
        f = on_side(s, x + 0.55)
        inner = [(-1.5, -5.6), (2.4, -5.6), (3.0, -5.0), (3.0, 0.1), (-1.9, 0.1), (-1.9, -5.0)]
        g.detail('panel', 'gap', f.shapes, [grow(inner, -0.15)], 0.015)
        g.detail('panel', 'black', f.shapes, [grow(inner, -0.3)], 0.02)
        for k in range(3): face_light(g, 'panel', f, [(-1.1 + 0.25 * k, -4.6 + k * 1.55), (1.8 + 0.25 * k, -4.6 + k * 1.55), (2.05 + 0.25 * k, -3.75 + k * 1.55), (-0.85 + 0.25 * k, -3.75 + k * 1.55)], 0.1)
        # Two round rivets, a small square window under the front one, seams and screws.
        for z, y in ((10.6, -1.5), (-12.6, -2.6)):
            g.detail('body', 'gap', on_side(s, x).shapes, [circle(z, y, 1.95, 40)], 0.012)
            g.add('rivets', 'steel', dome(s, x, z, y, 1.6, r(48, 14)), 0.0)
        window = rect(9.2, 12.0, -6.9, -4.6)
        g.detail('body', 'lip', on_side(s, x).shapes, [grow(window, 0.18)], 0.01)
        g.detail('body', 'black', on_side(s, x).shapes, [window], 0.02)
        g.detail('body', 'gap', on_side(s, x).shapes, [rect(-20.6, -20.4, -8.0, 1.0), rect(6.2, 6.36, -8.0, 1.2), rect(-7.0, -6.84, -8.0, 1.2)], 0.012)
        screws(g, 'body', on_side(s, x), [(-18.9, 0.2), (-18.9, -7.2), (14.0, 0.2), (14.0, -7.0), (-8.4, -7.2), (7.6, -7.2)], 0.28)

    # ---- The canister on top, and the tall block behind it ----
    at = (0, CAN, 0)
    steps = [(-15.0, CAN_R - 0.75), (RIBS[0] - 0.9, CAN_R - 0.72)]
    for z in RIBS:
        for dz, dr in ((-0.52, -0.72), (-0.40, -0.10), (-0.24, 0.02), (0.24, 0.02), (0.40, -0.10), (0.52, -0.72)) if high else ((-0.52, -0.66), (-0.34, 0.0), (0.34, 0.0), (0.52, -0.66)):
            steps.append((z + dz, CAN_R + dr))
    steps += [(3.7, CAN_R - 0.72), (3.9, CAN_R - 0.72)]
    g.add('canister', 'gunmetal', revolve(steps, n, at, closed=False), 0)
    g.add('canister_steel', 'steel', revolve([(3.5, 3.2), (3.55, CAN_R + 0.12), (3.8, CAN_R + 0.3), (8.2, CAN_R + 0.3), (8.7, CAN_R + 0.1), (9.3, CAN_R - 0.55), (9.5, CAN_R - 1.0), (9.3, CAN_R - 1.35), (9.0, 0.05)], n, at, closed=False), 0)
    g.detail('canister_steel', 'gap', revolve, [(7.55, CAN_R + 0.315), (7.72, CAN_R + 0.315)], 96, at, 'z', False)
    for k in range(12):      # slots round the smooth band
        g.detail('canister_steel', 'black', gun.plate, k * 30 + 8, k * 30 + 22, [(4.9, CAN_R + 0.2), (6.3, CAN_R + 0.2), (6.3, CAN_R + 0.325), (4.9, CAN_R + 0.325)], 8, (0, CAN))
    for a, b in zip(RIBS, RIBS[1:]):        # a ring of plasma in each gap, nearly as high as the ribs: seen from behind it would sink
        z = (a + b) / 2
        g.add('coils', 'green', revolve([(z - 0.24, CAN_R - 0.72), (z - 0.17, CAN_R - 0.10), (z + 0.17, CAN_R - 0.10), (z + 0.24, CAN_R - 0.72)], n, at, closed=False), 0)
        g.detail('coils', 'green_core', revolve, [(z - 0.08, CAN_R - 0.08), (z + 0.08, CAN_R - 0.08)], 96, at, 'z', False)
        for k in range(12): light_at(g, ((CAN_R + 0.35) * math.sin(k * math.tau / 12), CAN + (CAN_R + 0.35) * math.cos(k * math.tau / 12), z), 0.20)
    # The cradle it lies in.
    g.add('cradle', 'gunmetal', loft((-13.0, 2.8, 2.4, 4.4, 0.5), (8.0, 2.8, 2.4, 4.4, 0.5)), 0.1)
    # The block: its front leans back, its top is cut, and a fold runs down each side.
    def level(y, z0, z1, wide, nose):
        return [(wide - nose, y, z1), (wide, y, z1 - nose), (wide, y, z0 + 0.8), (wide - 0.8, y, z0), (-wide + 0.8, y, z0), (-wide, y, z0 + 0.8), (-wide, y, z1 - nose), (-wide + nose, y, z1)]
    g.add('block', 'gunmetal', gun.hard(rings([level(2.6, -24.6, -10.8, 3.95, 1.3), level(3.7, -24.4, -11.2, 3.9, 1.3), level(8.3, -21.6, -13.0, 2.55, 1.0), level(9.3, -20.4, -13.8, 1.6, 0.8)])), 0.07)
    back = gun.drawing((0, 3.7, -24.4), (1, 0, 0), (0, 4.6, 2.8), (0, 0, -1))
    g.detail('block', 'gap', back.shapes, [[(-1.9, 0.7), (1.9, 0.7), (1.3, 4.6), (-1.3, 4.6)]], 0.015)
    g.detail('block', 'black', back.shapes, [[(-1.75, 0.85), (1.75, 0.85), (1.18, 4.45), (-1.18, 4.45)]], 0.02)
    for k in range(3): face_light(g, 'block', back, rect(-0.95, 0.95, 1.35 + k * 1.0, 1.85 + k * 1.0), 0.1)
    screws(g, 'block', back, [(-2.5, 0.5), (2.5, 0.5)], 0.24)
    for s in (1, -1):
        f = gun.drawing((s * 3.9, 3.7, 0), (0, 0, 1), (-s * 1.35, 4.6, 0), (s, 0.3, 0))
        g.detail('block', 'gap', f.shapes, gun.ribbon([(-22.2, 0.5), (-19.8, 4.0), (-15.2, 4.0), (-14.2, 0.5)], 0.14), 0.02)
        screws(g, 'block', f, [(-20.6, 0.9), (-15.4, 0.9)], 0.26)

    # ---- In front: the tube, the ribbed handguard, the collar with cut corners, the bar back to the canister ----
    g.add('tube', 'steel', revolve([(15.0, 3.0), (27.0, 3.0)], n, (0, 0.9, 0), closed=False), 0)
    g.detail('tube', 'gap', revolve, [(21.0, 3.02), (21.16, 3.02)], 96, (0, 0.9, 0), 'z', False)
    guard = [(16.4, 3.1, -7.4, -0.6, 1.1), (26.6, 3.1, -7.4, -0.6, 1.1)]
    g.add('guard', 'rubber', loft(*guard), 0.05)
    for k in range(6):
        z = 17.4 + k * 1.62
        g.add('guard', 'gunmetal', loft(*[(z + dz, 3.1 + d, -7.4 - d, -0.9 + d, 1.1) for dz, d in ((-0.5, 0.05), (-0.34, 0.34), (0.34, 0.34), (0.5, 0.05))]), 0.05)
    collar = [(26.4, 3.9, -7.9, 5.6, 2.3), (26.8, 4.2, -8.2, 5.9, 2.4), (30.2, 4.2, -8.2, 5.9, 2.4), (30.8, 3.7, -7.7, 5.4, 2.2)]
    g.add('collar', 'gunmetal', loft(*collar), 0.16)
    g.detail('collar', 'gap', gun.seam, collar, 29.3, 0.14)
    for s in (1, -1):
        f = corner(s, collar[1], collar[2])
        slot = rect(27.4, 28.9, 0.7, 2.6)
        g.detail('collar', 'lip', f.shapes, [grow(slot, 0.14)], 0.012)
        g.detail('collar', 'black', f.shapes, [slot], 0.022)
        f = flank(s, collar[1], collar[2])
        screws(g, 'collar', on_side(s, 4.2), [(27.8, 2.4), (27.8, -4.9)], 0.3)
        face_light(g, 'collar', on_side(s, 4.2), [(27.45, -3.4), (28.25, -3.4), (28.25, 0.9), (27.45, 0.9)], 0.12)
    # The bar: up from the collar, back over the gun, into the canister's face.
    path = [(30.0, 5.2, 1.0, 0.0), (29.2, 6.6, 0.75, 0.75), (27.2, 7.3, 0.15, 1.0), (9.0, 7.6, 0.0, 1.0)]
    g.add('carry', 'gunmetal', bar(path, 1.25, 0.62), 0.16)
    f = gun.between((0, 7.3 + 0.62, 27.2), (0, 7.6 + 0.62, 9.0), (1, 0, 0), (0, 1, 0))
    g.detail('carry', 'gap', f.shapes, [rect(2.4, 15.6, -0.5, 0.5)], 0.015)
    g.detail('carry', 'black', f.shapes, [rect(2.5, 15.5, -0.4, 0.4)], 0.02)
    screws(g, 'carry', f, [(1.2, 0.0), (16.8, 0.0)], 0.26)

    # ---- The barrels: a thick one with rings above, a plain thin one below ----
    at = (0, BARREL, 0)
    tube = [(30.0, 2.45), (33.0, 2.45), (33.2, 2.2), (50.2, 2.2), (50.9, 2.0), (51.1, 1.75), (50.9, 1.5), (45.0, 1.4), (44.9, 0.05)]
    g.add('barrel', 'steel', revolve(tube, n, at, closed=False), 0)
    for z in (35.2, 37.7, 40.2):
        g.add('barrel_rings', 'gunmetal', revolve([(z - 0.75, 2.2), (z - 0.6, 2.62), (z + 0.6, 2.62), (z + 0.75, 2.2)], n, at, closed=False), 0.05)
    g.detail('barrel', 'gap', revolve, [(43.0, 2.215), (43.16, 2.215)], 96, at, 'z', False)
    g.detail('barrel', 'green', revolve, [(45.15, 1.35), (45.15, 0.3)], 48, at, 'z', False)
    for k in range(6): light_at(g, (0.8 * math.sin(k), BARREL + 0.8 * math.cos(k), 47.5), 0.25)
    for a in range(0, 360, 60):
        g.detail('barrel', 'black', gun.plate, a - 11, a + 11, [(46.2, 2.1), (48.6, 2.1), (48.6, 2.225), (46.2, 2.225)], 6, (0, BARREL))
    g.add('barrel_thin', 'gunmetal', revolve([(30.0, 1.5), (40.6, 1.5), (41.0, 1.3), (41.0, 1.0), (38.0, 0.9), (37.9, 0.05)], r(48, 14), (0, THIN, 0), closed=False), 0.04)

    # ---- Under it: the grip, its guard, the trigger, and the well of the two cylinders ----
    grip = [(-7.0, -7.0, 2.7, 1.55), (-9.0, -7.3, 2.35, 1.4), (-12.5, -7.8, 2.2, 1.4), (-15.4, -8.2, 2.35, 1.5), (-16.4, -8.4, 2.1, 1.3)]
    g.add('grip', 'rubber', rings([grip_ring(z, y, d, w, 0.16) for y, z, d, w in grip][::-1]), 0.12)
    g.add('grip', 'gunmetal', bar([(-4.4, -8.6, 0.0, 1.0), (-3.6, -11.0, 0.8, 0.5), (0.2, -11.3, -0.2, 1.0), (2.6, -9.6, -1.0, 0.4), (3.0, -7.6, -1.0, 0.0)], 0.6, 0.28), 0.06)
    g.add('grip', 'steel', bar([(-1.6, -7.8, 1.0, 0.0), (-1.2, -9.1, 1.0, 0.1), (-0.6, -10.1, 0.9, 0.4)], 0.4, 0.32), 0.05)
    g.add('well', 'gunmetal', loft((-25.6, 3.0, -9.9, -5.0, 1.2), (-25.0, 3.2, -10.2, -5.0, 1.3), (-12.8, 3.2, -10.2, -5.0, 1.3), (-12.2, 3.0, -9.9, -5.0, 1.2)), 0.12)
    magazine(g, 'mag', (0, 0, 0))
    magazine(g, 'new', SPARE)

    # ---- The skeleton stock: a straight bar above, a slanted strut below, round joints ----
    g.add('stock', 'steel', bar([(-23.0, 0.6, 0.0, 1.0), (-30.0, 0.9, 0.0, 1.0), (-48.5, 1.4, 0.0, 1.0)], 1.35, 1.25), 0.34)
    g.add('stock', 'steel', bar([(-23.6, -5.2, -0.2, 1.0), (-31.0, -5.6, 0.0, 1.0), (-48.5, -11.0, 0.2, 1.0)], 1.3, 1.2), 0.34)
    g.add('stock', 'steel', bar([(-31.2, -5.6, 1.0, 0.0), (-31.2, 0.9, 1.0, 0.0)], 0.95, 0.95), 0.25)
    butt = [(-47.4, 2.9), (-50.6, 2.9), (-51.4, 2.0), (-50.4, -12.4), (-49.6, -13.0), (-46.6, -13.0), (-47.2, -6.0)]
    g.add('stock', 'gunmetal', sh.slab(butt, 1.65, 0.3), 0.1)
    for z, y in ((-31.2, 0.9), (-31.2, -5.6)):
        for s in (1, -1):
            g.add('rivets', 'steel', dome(s, 1.35, z, y, 1.55, r(40, 12)), 0.0)
    for s in (1, -1): screws(g, 'stock', on_side(s, 1.65), [(-49.0, 1.2), (-48.3, -11.3)], 0.3)
    return g


JOINTS = {'mag': 'g1_bone38', 'mag_steel': 'g1_bone38', 'new': 'g2_bone39', 'new_steel': 'g2_bone39'}   # all other parts: g0_bone33
SHINE = {'body': 15, 'panel': 18, 'rivets': 30, 'canister': 18, 'coils': 0, 'canister_steel': 32, 'cradle': 8, 'block': 17, 'tube': 28, 'guard': 12, 'collar': 17, 'carry': 16, 'barrel': 32, 'barrel_rings': 12,
         'barrel_thin': 10, 'well': 8, 'mag': 9, 'mag_steel': 26, 'new': 9, 'new_steel': 26, 'stock': 22}
DETAIL = {'body': 1.15, 'panel': 1.1, 'rivets': 0.8, 'canister': 1.0, 'coils': 0.5, 'canister_steel': 1.15, 'cradle': 0.4, 'block': 1.2, 'tube': 0.8, 'guard': 0.8, 'collar': 1.0, 'carry': 0.9, 'barrel': 0.8,
          'barrel_rings': 0.7, 'barrel_thin': 0.5, 'grip': 0.45, 'well': 0.5, 'mag': 0.55, 'mag_steel': 0.45, 'new': 0.55, 'new_steel': 0.45, 'stock': 0.4}
GREEN = (0.10, 1.0, 0.14)


def materials():
    return {'steel': gun.clean('steel', (0.075, 0.080, 0.088), 0.13, (0.72, 0.75, 0.78)),
            'gunmetal': gun.clean('gunmetal', (0.0055, 0.006, 0.0068), 0.13, (0.24, 0.255, 0.27), metallic=0.0),
            'black': sh.flat('black', (0.005, 0.005, 0.006)), 'gap': sh.flat('gap', (0.003, 0.003, 0.003)), 'lip': sh.flat('lip', (0.10, 0.105, 0.11)), 'rubber': sh.rubber(),
            'lit': gun.lit('lit', (0.01, 0.20, 0.02), GREEN, (0.72, 1.0, 0.70)),
            'green': gun.shine_of('green', (0.05, 0.62, 0.08)), 'green_core': gun.shine_of('green_core', (0.50, 1.0, 0.50))}


gun.SHAPE_COLOURS.update({'steel': (0.33, 0.35, 0.37), 'gunmetal': (0.045, 0.048, 0.052), 'green': (0.1, 0.9, 0.15), 'green_core': (0.5, 1.0, 0.5), 'black': (0.01, 0.01, 0.01), 'lit': (0.2, 1.0, 0.2)})

if __name__ == '__main__':
    # Third person and the eye: measured on the AR34's two meshes and a screenshot of it.
    gun.make('plasma', build, materials, 'tex_0FA1', JOINTS, SHINE, DETAIL, MIDDLE, 6.28, (-43.5, 4.5, 18.0), 0.6, spare=('new', 'new_steel'), hidden=('new', 'new_steel'), fine=True,
             eye=(10.9 + (0.0 if '--shape' in sys.argv else MIDDLE), 15.1, -35.2, 60.0, 0.0), lamps=(GREEN, 40.0), reference=('F:/Workspace/pd-models/plasma/ref/09C8.glb', MIDDLE))
