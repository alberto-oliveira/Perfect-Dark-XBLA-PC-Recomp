# The Cuckoo's own models (pd_cuckoo.h): the launcher, its eggs and the Cuckoo Clock.
#   - The launcher (weapon 0x43, from the Devastator): a cuckoo-clock gun. Its dark panels become
#     walnut with a wood grain, its metal brass, its grenade rounds cream eggs. New parts: a clock
#     face on each side (cream dial, brass rim, dark hands), a gable roof along its top with a
#     little bird on the front of the ridge, and two pine-cone weights hanging on chains under
#     the front, like a cuckoo clock's.
#   - The egg (the thrown Egg and Brood, the eggs stuck in players and the nests): the remote
#     mine's model (the eggs are copies of its throw) replaced by a speckled cream egg.
#   - The Cuckoo Clock (weapon 0x45, from the Combat Knife): the knife's blade is taken off and a
#     small cuckoo-clock house stands on the handle: a walnut box with a dial on both faces, a
#     gable roof, the cuckoo's door under it and the bird looking out.
# The method is the sniper's and the Swap Mine's (make_sniper.py, make_swapmine.py): the edits
# are done in Python, straight on the XBLA meshes.
#
#   python -I make_cuckoo.py <work dir> --install <override folder> [--install <another> ...]
#                            [--data <DataFiles folder>]
#
# What it does (every file comes from the game's data, so each PC makes its own):
#   1. pdunpack: the Devastator's first-person file 0x389 (mesh 0x9DD, atlas 0x14A6) and
#      third-person file 0x35C (model 0x109, mesh 0x836, atlas 0xF77); the remote mine's
#      thrown/pickup file 0x368 (model 0x115, mesh 0x858, atlas 0xFC7); the Combat Knife's
#      first-person file 0x38F (mesh 0xA12, atlas 0x154D) and third-person file 0x362 (model
#      0x10F, mesh 0x849, atlas 0xFA7).
#   2. The atlases are repainted, with solid spots (walnut, dark wood, brass, cream, ink, cone
#      brown) in texels no triangle uses, for the new parts; the egg gets an atlas of its own
#      (cream with brown speckles, painted from nothing).
#   3. The meshes: every sub-mesh takes its new atlas's slot; the new parts go in one new
#      sub-mesh in group 0 (first person: rigid on the body bone 33). The new parts are built
#      once, in the first-person coordinates, and carried over to third person by a fixed
#      scale and axis swap (Frame below).
#   4. Copies of the N64 files that link the new meshes (glb2xbla.relink_n64).
#   5. texpack.py --slot: the new atlases in texture slots 0xD13-0xD17 (slots from 0xD00 up are
#      never loaded in a multiplayer match: docs/research/gun-models.md).
#
#   what              N64 file (from)    mesh (from)      atlas slot (like)   model number
#   launcher, 1st     0x28F (0x389)      0x290 (0x9DD)    0xD13 (0x14A6)
#   launcher, 3rd     0x291 (0x35C)      0x292 (0x836)    0xD14 (0xF77)       0x1A4
#   egg               0x293 (0x368)      0x294 (0x858)    0xD15 (0xFC7)       0x1A6
#   Clock, 1st        0x295 (0x38F)      0x296 (0xA12)    0xD16 (0x154D)
#   Clock, 3rd        0x297 (0x362)      0x298 (0x849)    0xD17 (0xFA7)       0x1A2
# The model numbers are borrowed: solo-only objects of a gun's scale (409) that are neither a
# weapon's third-person model nor a multiplayer pickup. src/pd_custom_weapons.h gives the
# weapons their files; pd_cuckoo.h (InstallModel) gives the eggs theirs.
import colorsys, math, os, random, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from make_swapmine import Builder, find_spots, normalise, used_texels  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

LAUNCHER_FP = dict(n64=0x389, mesh=0x9DD, tex=0x14A6, new_n64=0x28F, new_mesh=0x290, slot=0xD13)
LAUNCHER_TP = dict(n64=0x35C, mesh=0x836, tex=0xF77, new_n64=0x291, new_mesh=0x292, slot=0xD14)
EGG = dict(n64=0x368, mesh=0x858, tex=0xFC7, new_n64=0x293, new_mesh=0x294, slot=0xD15)
CLOCK_FP = dict(n64=0x38F, mesh=0xA12, tex=0x154D, new_n64=0x295, new_mesh=0x296, slot=0xD16, donor=0xFC7)
CLOCK_TP = dict(n64=0x362, mesh=0x849, tex=0xFA7, new_n64=0x297, new_mesh=0x298, slot=0xD17, donor=0xFC7)
ALL = (LAUNCHER_FP, LAUNCHER_TP, EGG, CLOCK_FP, CLOCK_TP)

WALNUT = (0.50, 0.29, 0.14)
DARK_WOOD = (0.25, 0.13, 0.06)
BRASS = (0.88, 0.68, 0.30)
CREAM = (0.97, 0.93, 0.80)
INK = (0.07, 0.05, 0.04)
CONE = (0.36, 0.21, 0.09)
SPOT_COLOURS = (WALNUT, DARK_WOOD, BRASS, CREAM, INK, CONE)
# A solid spot's size, in 512ths of the atlas: big, and one spot's width apart from the next,
# so the lower mip levels (a gun seen from afar) still have its colour at its centre (8 was
# too small: the Clock came out all brown, its spots averaged together).
SPOT = 16

# Vertex colours (the game multiplies the texture by them; the meshes' own carry baked
# light: 232 lit, 120 in the shadow).
LIT, SHADE = (255, 232, 232, 232), (255, 150, 150, 150)

FP_BODY_BONE = 33


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def py(script, *args):
    run(sys.executable, '-I', os.path.join(HERE, script), *args)


def clamp(c):
    return max(0.0, min(1.0, c))


# ---- 2. The atlases -----------------------------------------------------------------------

def grain(x, y):
    """Walnut grain at atlas pixel (x, y) (in 512ths): long wavy streaks along x, 0.75-1.1."""
    w = y + 5.0 * math.sin(x / 41.0) + 2.0 * math.sin(x / 13.0 + y / 29.0)
    return 0.92 + 0.10 * math.sin(w * 0.85) + 0.06 * math.sin(w * 2.3 + x / 70.0)


def speckle(x, y, seed=0):
    """Brown speckles on cream: 0 (cream) .. 1 (a dark speck), from a hashed grid."""
    best = 0.0
    cx, cy = int(x // 6), int(y // 6)
    for gx in (cx - 1, cx, cx + 1):
        for gy in (cy - 1, cy, cy + 1):
            r = random.Random(gx * 7919 + gy * 104729 + seed)
            if r.random() > 0.45: continue
            px, py, size = gx * 6 + r.random() * 6, gy * 6 + r.random() * 6, 0.6 + r.random() ** 3 * 3.2
            d = math.hypot(x - px, y - py) / size
            if d < 1.0: best = max(best, (1.0 - d) ** 0.5 * (0.5 + 0.5 * r.random()))
    return best


def egg_colour(x, y, seed=0):
    s = speckle(x, y, seed)
    return tuple(c * (1 - s) + d * s for c, d in zip(CREAM, (0.42, 0.24, 0.12)))


# The Devastator's grenade round in its atlas (512ths): a rectangle, painted as an egg.
ROUND_BOX = (367, 202, 406, 264)


def paint_launcher(src, dst, spots):
    w, h, px = read_png(src)
    sx, sy = w / 512, h / 512
    out = bytearray(px)
    for i in range(0, len(out), 4):
        x, y = (i // 4) % w / sx, (i // 4) // w / sy
        r, g, b = (out[i + k] / 255 for k in range(3))
        hh, s, v = colorsys.rgb_to_hsv(r, g, b)
        if ROUND_BOX[0] <= x <= ROUND_BOX[2] and ROUND_BOX[1] <= y <= ROUND_BOX[3]:
            k = 0.55 + 0.6 * v
            new = tuple(c * k for c in egg_colour(x * 2, y * 2))
        elif v >= 0.42 or (s > 0.12 and v > 0.18 and 170 / 360 <= hh <= 235 / 360):
            k = 0.45 + 0.65 * v           # bright metal and the blue-grey parts: brass
            new = tuple(c * k for c in BRASS)
        else:
            k = (0.30 + 2.6 * v) * grain(x, y)  # the dark panels: walnut, the panel lines darker
            new = tuple(c * k for c in WALNUT)
        out[i], out[i + 1], out[i + 2] = (int(clamp(c) * 255 + 0.5) for c in new)
    paint_spots(out, w, h, spots)
    write_png(dst, w, h, bytes(out))


# The knife's atlas: the blade is the lower half (taken off, but the guard is textured from
# there): brass; the handle above: walnut.
KNIFE_BLADE_Y = 280


# The Clock's new parts are coloured by their vertices over a white square of the atlas (in
# the blade's part, unused once the blade is off): the game draws the knife from a low mip
# level (its small solid spots came out all brown, averaged with the wood around them), and a
# square this big stays white at its centre down to the 8 x 8 level.
KNIFE_WHITE = (128, 296, 352, 408)   # x0, y0, x1, y1 (512ths)


def paint_knife(src, dst):
    w, h, px = read_png(src)
    sx, sy = w / 512, h / 512
    out = bytearray(px)
    for i in range(0, len(out), 4):
        x, y = (i // 4) % w / sx, (i // 4) // w / sy
        v = max(out[i:i + 3]) / 255
        if KNIFE_WHITE[0] <= x < KNIFE_WHITE[2] and KNIFE_WHITE[1] <= y < KNIFE_WHITE[3]:
            new = (1.0, 1.0, 1.0)
        elif y >= KNIFE_BLADE_Y:
            new = tuple(c * (0.35 + 0.7 * v) for c in BRASS)
        else:
            new = tuple(c * (0.40 + 0.75 * v) * grain(x, y) for c in WALNUT)
        out[i], out[i + 1], out[i + 2] = (int(clamp(c) * 255 + 0.5) for c in new)
    write_png(dst, w, h, bytes(out))


def paint_egg(dst, w, h):
    """The egg's own atlas: u around the egg, v from its bottom (row h-1) to its top (row 0);
    cream with brown speckles, a little darker towards the bottom."""
    out = bytearray(w * h * 4)
    for y in range(h):
        k = 0.88 + 0.12 * (1 - y / h)
        pole = min(1.0, min(y, h - 1 - y) / (0.09 * h))
        for x in range(w):
            # speckles on a grid in 512ths; the seam (x = 0 = w) is hidden by the egg's
            # speckles being small
            c = egg_colour(x * 512 / w, y * 512 / h, 7)
            if pole < 1.0:  # no speckles at the poles, where the rows squeeze them into streaks
                c = tuple(e * pole + q * (1 - pole) for e, q in zip(c, CREAM))
            i = (y * w + x) * 4
            out[i:i + 4] = bytes((*(int(clamp(ch * k) * 255 + 0.5) for ch in c), 255))
    write_png(dst, w, h, bytes(out))


def spaced_spots(used, size=512):
    """The spots: free SPOT x SPOT squares on a grid twice as wide (so no two touch)."""
    spots = []
    for y in range(0, size - SPOT, 2 * SPOT):
        for x in range(0, size - SPOT, 2 * SPOT):
            if all(not any(used[(y + j) * size + x:(y + j) * size + x + SPOT]) for j in range(SPOT)):
                spots.append((x, y))
                if len(spots) == len(SPOT_COLOURS): return spots
    sys.exit(f'only {len(spots)} free {SPOT}x{SPOT} spots in the atlas')


def paint_spots(out, w, h, spots):
    sx, sy = w / 512, h / 512
    for (x0, y0), colour in zip(spots, SPOT_COLOURS):
        for y in range(int(y0 * sy), int((y0 + SPOT) * sy)):
            for x in range(int(x0 * sx), int((x0 + SPOT) * sx)):
                i = (y * w + x) * 4
                out[i], out[i + 1], out[i + 2] = (int(c * 255 + 0.5) for c in colour)


def spot_uvs(spots):
    """Each colour's texture coordinate (every vertex of a part the same: a solid colour), the
    spot's centre. The game reads v upwards: PNG row = (1 - v) x height."""
    uv = [((x + SPOT / 2) / 512, 1 - (y + SPOT / 2) / 512) for x, y in spots]
    return dict(zip(('walnut', 'dark', 'brass', 'cream', 'ink', 'cone'), uv))


# ---- 3. The new parts ---------------------------------------------------------------------

class Frame:
    """Where the parts go: a part is built in local coordinates (the first-person ones, or the
    Clock's own a/w/t axes) and `map` puts a point in the mesh: origin + scale x (the local
    axes' images)."""

    def __init__(self, origin, ax, ay, az, scale):
        self.o, self.axes, self.s = origin, (ax, ay, az), scale

    def map(self, p):
        return tuple(self.o[k] + self.s * sum(p[i] * self.axes[i][k] for i in range(3)) for k in range(3))

    def dir(self, n):
        return normalise(tuple(sum(n[i] * self.axes[i][k] for i in range(3)) for k in range(3)))


class Parts:
    """A Builder whose positions and normals go through a Frame, with a few shapes."""

    def __init__(self, skinned, frame, uvs, white_uv=None):
        self.b, self.f, self.uv, self.white = Builder(skinned), frame, uvs, white_uv

    def quad(self, pts, normal, look, argb=LIT):
        n = self.f.dir(normal)
        uv = None if self.white else self.uv[look]
        if self.white:  # the colour in the vertices, over a white texture
            colour = dict(zip(('walnut', 'dark', 'brass', 'cream', 'ink', 'cone'), SPOT_COLOURS))[look]
            uv, argb = self.white, (255, *(int(c * argb[1] + 0.5) for c in colour))
        ids = []
        for p in pts:
            ids.append(self.b.vert(self.f.map(p), n, uv))
            self.b.verts[-1]['argb'] = argb
        self.b.tri(ids[0], ids[1], ids[2], n)
        if len(ids) == 4: self.b.tri(ids[0], ids[2], ids[3], n)

    def box(self, centre, u, v, w, look, argb=LIT):
        """A box: centre and its three half-axis vectors (any orientation)."""
        c = centre
        for axis, (a, b) in ((u, (v, w)), (v, (w, u)), (w, (u, v))):
            for sign in (1, -1):
                f = [c[k] + sign * axis[k] for k in range(3)]
                pts = [[f[k] + sa * a[k] + sb * b[k] for k in range(3)] for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                self.quad(pts, [sign * axis[k] for k in range(3)], look, argb)

    def lathe(self, base, axis, profile, look, sides=12, argb=LIT):
        """A body turned around `axis` (a unit vector) from `base`: profile = [(along, radius)].
        The outward normals come from the profile turned 90 degrees."""
        a = normalise(axis)
        e1 = normalise(cross(a, (0, 0, 1) if abs(a[2]) < 0.9 else (1, 0, 0)))
        e2 = cross(a, e1)
        ring = lambda t, r, ang: [base[k] + a[k] * t + r * (e1[k] * math.cos(ang) + e2[k] * math.sin(ang)) for k in range(3)]
        for (t0, r0), (t1, r1) in zip(profile, profile[1:]):
            if (t0, r0) == (t1, r1): continue
            dt, dr = t1 - t0, r1 - r0
            n_along, n_out = -dr, dt
            if n_along == 0 and n_out == 0: continue
            for i in range(sides):
                a0, a1 = (2 * math.pi * j / sides for j in (i, i + 1))
                mid = (a0 + a1) / 2
                n = [a[k] * n_along + n_out * (e1[k] * math.cos(mid) + e2[k] * math.sin(mid)) for k in range(3)]
                pts = [ring(t0, r0, a0), ring(t1, r1, a0), ring(t1, r1, a1), ring(t0, r0, a1)]
                if r0 == 0: pts = [pts[0], pts[1], pts[2]]
                elif r1 == 0: pts = [pts[0], pts[1], pts[3]]
                self.quad(pts, n, look, argb)

    def disc(self, centre, normal, radius, look, sides=20, argb=LIT):
        n = normalise(normal)
        self.lathe(centre, n, [(0.0, radius), (0.0, 0.0)], look, sides, argb)

    def ring(self, centre, normal, r0, r1, depth, look, sides=20, back=0.6):
        """A rim: a flat annulus from r0 to r1, `depth` above `centre`, with its outer wall
        reaching `back` behind it (into the surface it sits on, so no gap shows)."""
        self.lathe([centre[k] - normal[k] * back for k in range(3)], normal,
                   [(0.0, r1), (back + depth, r1), (back + depth, r0)], look, sides)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def clock_face(p, centre, normal, up, radius, hour=10.1, minute=2.0):
    """A clock face on a surface facing `normal`: a cream dial, a brass rim, four hour marks and
    two hands (the time: hour and minute positions on the dial, 0-12)."""
    n = normalise(normal)
    upv = normalise(up)
    right = cross(upv, n)
    lift = lambda d: [centre[k] + n[k] * d for k in range(3)]
    p.ring(lift(0.0), n, radius * 0.86, radius * 1.08, radius * 0.16, 'brass')
    p.disc(lift(radius * 0.05), n, radius * 0.88, 'cream')
    for q in range(4):  # the marks at 12, 3, 6, 9
        ang = q * math.pi / 2
        d = [upv[k] * math.cos(ang) + right[k] * math.sin(ang) for k in range(3)]
        side = [upv[k] * -math.sin(ang) + right[k] * math.cos(ang) for k in range(3)]
        c = [lift(radius * 0.09)[k] + d[k] * radius * 0.68 for k in range(3)]
        p.box(c, [d[k] * radius * 0.11 for k in range(3)], [side[k] * radius * 0.045 for k in range(3)],
              [n[k] * radius * 0.03 for k in range(3)], 'ink')
    for pos, length, width in ((hour / 12, 0.48, 0.06), (minute / 12, 0.74, 0.04)):
        ang = pos * 2 * math.pi
        d = [upv[k] * math.cos(ang) + right[k] * math.sin(ang) for k in range(3)]
        side = [upv[k] * -math.sin(ang) + right[k] * math.cos(ang) for k in range(3)]
        c = [lift(radius * 0.12)[k] + d[k] * radius * length / 2 for k in range(3)]
        p.box(c, [d[k] * radius * length / 2 for k in range(3)], [side[k] * radius * width for k in range(3)],
              [n[k] * radius * 0.03 for k in range(3)], 'ink')
    p.disc(lift(radius * 0.16), n, radius * 0.08, 'brass', 8)  # the hands' pin


def bird(p, at, facing, size):
    """The cuckoo: a small brown body, a cream breast, a brass beak and two ink eyes."""
    f = normalise(facing)
    up = (0.0, 1.0, 0.0) if abs(f[1]) < 0.9 else (1.0, 0.0, 0.0)
    side = normalise(cross(up, f))
    up = cross(f, side)
    off = lambda c, a, b, d: [c[k] + f[k] * a + up[k] * b + side[k] * d for k in range(3)]
    tail = off(at, -size * 1.3, 0, 0)
    p.lathe(tail, f, [(0, 0), (size * 0.3, size * 0.55), (size * 1.2, size * 0.75), (size * 2.0, size * 0.55),
                      (size * 2.3, 0)], 'cone', 10)
    p.lathe(off(at, size * 0.45, size * 0.55, 0), up, [(0, 0), (size * 0.2, size * 0.55), (size * 0.75, size * 0.5),
                                                    (size * 1.1, 0)], 'cone', 10)  # the head
    p.lathe(off(at, size * 0.95, size * 1.0, 0), f, [(0, size * 0.16), (size * 0.55, 0)], 'brass', 6)  # the beak
    for s in (1, -1):
        p.disc(off(at, size * 0.85, size * 1.15, s * size * 0.45), [side[k] * s + f[k] * 0.4 for k in range(3)],
               size * 0.11, 'ink', 6)
    p.box(off(at, size * 0.3, -size * 0.2, 0), [f[k] * size * 0.55 for k in range(3)],
          [up[k] * size * 0.3 for k in range(3)], [side[k] * size * 0.5 for k in range(3)], 'cream')  # the breast


def gable_roof(p, front, back, eave_y, ridge_y, half_width, plank, look_plank='dark', look_end='walnut'):
    """A gable roof whose ridge runs along z (from `back` to `front` z), local axes: x side,
    y up. Two planks, the two gable ends filled."""
    zc, zh = (front + back) / 2, (front - back) / 2
    for sx in (1, -1):
        # the plank from the eave (x = sx * half_width, eave_y) to the ridge (0, ridge_y)
        mx, my = sx * half_width / 2, (eave_y + ridge_y) / 2
        dx, dy = -sx * half_width / 2, (ridge_y - eave_y) / 2
        n = normalise((sx * abs(dy), abs(dx), 0.0))
        p.box((mx + n[0] * plank, my + n[1] * plank, zc), (dx * 1.08, dy * 1.08, 0.0), (0.0, 0.0, zh * 1.04),
              (n[0] * plank, n[1] * plank, 0.0), look_plank)
    for z, sign in ((front, 1), (back, -1)):
        p.quad([(-half_width, eave_y, z), (half_width, eave_y, z), (0.0, ridge_y, z)], (0, 0, sign), look_end)


def pine_weight(p, top, length, radius, chain, chain_w):
    """A pine-cone weight hanging on a chain from `top`, down (-y)."""
    x, y, z = top
    for i in range(int(chain / (chain_w * 3))):  # the chain: links alternating in two planes
        cy = y - chain_w * 1.5 - i * chain_w * 3
        if i % 2:
            p.box((x, cy, z), (chain_w * 0.5, 0, 0), (0, chain_w * 1.6, 0), (0, 0, chain_w * 0.18), 'brass')
        else:
            p.box((x, cy, z), (chain_w * 0.18, 0, 0), (0, chain_w * 1.6, 0), (0, 0, chain_w * 0.5), 'brass')
    yc = y - chain
    p.lathe((x, yc, z), (0, -1, 0), [(0, 0), (0, radius * 0.45)], 'brass', 10)
    prof = [(0, radius * 0.45)]
    scales = 5
    for i in range(scales):  # the cone's scales: a bumpy profile, widest a third of the way down
        t = (i + 0.5) / scales
        r = radius * (0.55 + 0.45 * math.sin(math.pi * min(1.0, t * 1.4)))
        prof += [(length * (i + 0.15) / scales, r * 0.82), (length * (i + 0.85) / scales, r)]
    prof += [(length, radius * 0.25), (length * 1.08, 0)]
    p.lathe((x, yc, z), (0, -1, 0), prof, 'cone', 10)


def launcher_parts(p, m):
    """The launcher's new parts, in first-person coordinates (x side, y up, z forward); `m`:
    the body's measurements (from the first-person mesh)."""
    for sx in (1, -1):
        side_x = m['right'] if sx > 0 else m['left']
        clock_face(p, (side_x + sx * 0.25, m['dial_y'], m['dial_z']), (sx, 0, 0), (0, 1, 0), m['dial_r'])
    top = m['top']
    # (low and narrow: in first person it is near the eye and would hide the view)
    gable_roof(p, m['roof_front'], m['roof_back'], top - 0.4, top + 1.7, 3.0, 0.18)
    bird(p, (0.0, top + 1.85, m['roof_front'] - 1.2), (0, 0, 1), 0.9)
    for sx in (1, -1):
        pine_weight(p, (sx * 1.9, m['bottom_front'] + 0.2, m['weights_z']), 5.6, 1.5, 4.6, 0.5)


def measure_launcher(fp):
    vs = [v['pos'] for v in fp['verts'] if v['bones'][0] == FP_BODY_BONE]
    band = [p for p in vs if -4 <= p[2] <= 4 and 0 <= p[1] <= 6]
    top = max(p[1] for p in vs if -21 <= p[2] <= -9)
    front = [p for p in vs if 12 <= p[2] <= 20]
    m = dict(right=max(p[0] for p in band), left=min(p[0] for p in band), dial_y=3.0, dial_z=0.0, dial_r=3.4,
             top=top, roof_back=-19.0, roof_front=-9.0, bottom_front=min(p[1] for p in front), weights_z=16.0)
    print('launcher (first person):', {k: round(v, 2) for k, v in m.items()})
    return m


# Third person = first person turned and scaled: the gun points along -x (first person +z),
# z is up (first person y), y is the side (first person -x); 10 third-person units to one.
TP_SCALE = 10.0


def tp_frame(fp, tp):
    """The third-person frame, its offsets from both meshes' extents (back, top and side)."""
    fv = [v['pos'] for v in fp['verts'] if v['bones'][0] == FP_BODY_BONE]
    tv = [v['pos'] for v in tp['verts']]
    ox = max(p[0] for p in tv) + TP_SCALE * min(p[2] for p in fv)   # tp x = ox - s * z (the back)
    oz = max(p[2] for p in tv) - TP_SCALE * max(p[1] for p in fv)   # tp z = oz + s * y (the top)
    oy = max(p[1] for p in tv) + TP_SCALE * min(p[0] for p in fv)   # tp y = oy - s * x (the left side)
    print(f'third person frame: origin ({ox:.1f}, {oy:.1f}, {oz:.1f}), scale {TP_SCALE}')
    return Frame((ox, oy, oz), (0, -1, 0), (0, 0, 1), (-1, 0, 0), TP_SCALE)


# The Clock: local axes a (along the blade, from the guard), w (the blade's width), t (its
# thickness); first-person units.
def clock_parts(p):
    # The house: length (along a), half width, half thickness. Square across: a player holds
    # the knife edge-on to the others, so the house shows a dial on each of its four sides.
    L, W, T = 12.0, 4.0, 4.0
    a0 = 1.0                         # from the guard
    c = (a0 + L / 2, 0.0, 0.0)
    # local coordinates for the shapes are (w, a, t): "up" for the roof is along the blade (a)
    p.box((0.0, c[0], 0.0), (W, 0, 0), (0, L / 2, 0), (0, 0, T), 'walnut')
    gable_roof_clock(p, a0 + L, W, T)
    for st in (1, -1):
        clock_face(p, (0.0, a0 + L * 0.42, st * (T + 0.05)), (0, 0, st), (0, 1, 0), W * 0.78)
        clock_face(p, (st * (W + 0.05), a0 + L * 0.42, 0.0), (st, 0, 0), (0, 1, 0), T * 0.78, 4.0, 8.5)
        door = (0.0, a0 + L + 1.25, st * (T + 0.05))
        p.box(door, (0.75, 0, 0), (0, 0.8, 0), (0, 0, 0.06), 'ink')
    bird(p, (0.0, a0 + L + 1.3, T + 1.2), (0, 0, 1), 0.75)
    p.box((0.0, a0 + 0.3, 0.0), (W * 1.1, 0, 0), (0, 0.4, 0), (0, 0, T * 1.15), 'brass')  # the base moulding


def gable_roof_clock(p, base_a, W, T):
    """The Clock's roof: in (w, a, t) coordinates, the ridge along t."""
    ridge = base_a + 3.4
    for sw in (1, -1):
        # plank from (sw * (W + 0.8), base_a - 0.3) to (0, ridge)
        x0, y0, x1, y1 = sw * (W + 0.9), base_a - 0.4, 0.0, ridge
        m = ((x0 + x1) / 2, (y0 + y1) / 2)
        d = ((x1 - x0) / 2, (y1 - y0) / 2)
        l = math.hypot(*d)
        n = (sw * abs(d[1]) / l, abs(d[0]) / l, 0.0)
        p.box((m[0] + n[0] * 0.25, m[1] + n[1] * 0.25, 0.0), (d[0] * 1.06, d[1] * 1.06, 0.0), (0, 0, T * 1.3),
              (n[0] * 0.25, n[1] * 0.25, 0.0), 'dark')
    for st in (1, -1):
        p.quad([(-W, base_a, st * T), (W, base_a, st * T), (0.0, ridge - 0.2, st * T)], (0, 0, st), 'walnut')


# ---- 3. The meshes ------------------------------------------------------------------------

def add_parts(mesh, bld, slot, label):
    """Every sub-mesh takes the new atlas; the new parts' triangles go in one new sub-mesh, last
    in group 0; the sub-meshes of the groups after it move up by one."""
    for s in mesh['subs']:
        s['texture'] = (s['texture'] & 0x8000) | slot
    base = len(mesh['verts'])
    mesh['verts'].extend(bld.verts)
    first_tri = len(mesh['indices']) // 3
    for tri in bld.tris:
        mesh['indices'].extend(i + base for i in tri)
    g0_first, g0_count, g0_bone = mesh['groups'][0]
    insert_at = g0_first + g0_count
    mesh['subs'].insert(insert_at, {'first': first_tri, 'count': len(bld.tris), 'env_map': 0, 'env': 0,
                                    'texture': slot})
    mesh['groups'] = [(f + (1 if f >= insert_at and gi > 0 else 0), c + (1 if gi == 0 else 0), b)
                      for gi, (f, c, b) in enumerate(mesh['groups'])]
    if len(mesh['verts']) > 0xFFFF: sys.exit(f'{len(mesh["verts"])} vertices: the limit is 65535')
    print(f'{label}: +{len(bld.verts)} vertices / {len(bld.tris)} triangles')


def drop_triangles(mesh, gone):
    """Takes off the triangles for which gone(three positions) is true; each sub-mesh keeps the
    rest of its own (the vertices stay, unused)."""
    idx, verts = mesh['indices'], mesh['verts']
    new_idx, dropped = [], 0
    for s in mesh['subs']:
        first = len(new_idx) // 3
        for t in range(s['first'], s['first'] + s['count']):
            tri = idx[t * 3:t * 3 + 3]
            if gone([verts[i]['pos'] for i in tri]):
                dropped += 1
                continue
            new_idx.extend(tri)
        s['first'], s['count'] = first, len(new_idx) // 3 - first
    mesh['indices'] = new_idx
    return dropped


def make_egg(mesh, slot):
    """The remote mine's mesh becomes an egg standing on its wide end, as big as the mine is
    across, centred where the mine is, its bottom at the mine's (its face looks up, +y)."""
    vs = [v['pos'] for v in mesh['verts']]
    lo = [min(p[k] for p in vs) for k in range(3)]
    hi = [max(p[k] for p in vs) for k in range(3)]
    cx, cz = (lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2
    height = 0.8 * max(hi[0] - lo[0], hi[2] - lo[2])
    radius = height * 0.37
    bottom = lo[1]
    around, rows = 24, 16
    verts, indices = [], []
    light = normalise((0.35, 0.9, 0.25))
    for j in range(rows + 1):
        th = math.pi * j / rows                    # 0 at the bottom, pi at the top
        y = (1 - math.cos(th)) / 2                 # 0..1
        r = radius * math.sin(th) * (1 + 0.13 * math.cos(th))  # wider low, pointed high
        dr = radius * (math.cos(th) * (1 + 0.13 * math.cos(th)) - 0.13 * math.sin(th) ** 2)
        dy = math.sin(th) / 2 * height
        for i in range(around + 1):
            ang = 2 * math.pi * i / around
            ca, sa = math.cos(ang), math.sin(ang)
            n = normalise((dy * ca, -dr, dy * sa)) if 0 < j < rows else (0.0, -1.0 if j == 0 else 1.0, 0.0)
            shade = int(150 + 82 * max(0.0, sum(n[k] * light[k] for k in range(3))))
            verts.append({'pos': (cx + r * ca, bottom + y * height, cz + r * sa), 'uv': (i / around, 0.03 + 0.94 * y),
                          'normal': n, 'argb': (255, shade, shade, shade)})
    bld = Builder(False)
    bld.verts = verts
    for j in range(rows):
        for i in range(around):
            a, b = j * (around + 1) + i, j * (around + 1) + i + 1
            c, d = a + around + 1, b + around + 1
            mid = verts[a]['normal'] if 0 < j else verts[c]['normal']
            for tri in ((a, b, d), (a, d, c)):
                ps = [verts[k]['pos'] for k in tri]
                if len({tuple(round(x, 4) for x in q) for q in ps}) < 3: continue  # the poles
                centre = [sum(q[k] for q in ps) / 3 for k in range(3)]
                out = (centre[0] - cx, centre[1] - (bottom + height / 2), centre[2] - cz)
                bld.tri(*tri, out)
    mesh['verts'], mesh['indices'] = bld.verts, [i for t in bld.tris for i in t]
    mesh['subs'] = [{'first': 0, 'count': len(bld.tris), 'env_map': 0, 'env': 0, 'texture': slot}]
    mesh['groups'] = [(0, 1, mesh['groups'][0][2])]
    print(f'egg: height {height:.1f}, radius {radius:.1f}, centre ({cx:.1f}, {cz:.1f}), bottom {bottom:.1f}; '
          f'{len(verts)} vertices / {len(bld.tris)} triangles')


def main():
    a = sys.argv[1:]
    out = a[0]
    opt = lambda name, default=None: a[a.index(name) + 1] if name in a else default
    installs = [a[i + 1] for i, x in enumerate(a) if x == '--install']
    data_dir = opt('--data', os.path.join(HERE, '..', '..', 'game', 'DataFiles'))
    files, tex, png, game = (os.path.join(out, x) for x in ('files', 'tex', 'png', 'game'))
    for f in (files, tex, png, game): os.makedirs(f, exist_ok=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    if not os.path.exists(unpack): sys.exit(f'{unpack} is missing: run tools/models/pdunpack/build.bat first')
    raw = os.path.join(data_dir, 'Textures.raw')

    # 1: the game's files
    ids = ','.join(f'{d[k]:X}' for d in ALL for k in ('n64', 'mesh'))
    run(unpack, 'pack', os.path.join(data_dir, 'PackedSegFile'), ids, files)
    textures = ','.join(f'{d["tex"]:X}' for d in ALL)
    run(unpack, 'tex', raw, textures, tex)
    py('textures.py', raw, tex, png, textures)
    f = lambda n: os.path.join(files, f'file_{n:04X}.bin')
    mesh = {id(d): xf.read_mesh(open(f(d['mesh']), 'rb').read()) for d in ALL}
    M = lambda d: mesh[id(d)]
    src_png = lambda d: os.path.join(png, f'tex_{d["tex"]:04X}.png')
    new_png = lambda d: os.path.join(png, f'cuckoo_{d["slot"]:04X}.png')

    # 2-3: the launcher (one spot set, free in both atlases: they share the layout)
    fp, tp = M(LAUNCHER_FP), M(LAUNCHER_TP)
    spots = spaced_spots(bytes(max(u, t) for u, t in zip(used_texels([fp], 512), used_texels([tp], 512))))
    print('launcher spots:', spots)
    for d in (LAUNCHER_FP, LAUNCHER_TP): paint_launcher(src_png(d), new_png(d), spots)
    uvs = spot_uvs(spots)
    m = measure_launcher(fp)
    p = Parts(fp['skinned'], Frame((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), 1.0), uvs)
    launcher_parts(p, m)
    for s in fp['subs']: s['env'] = min(s['env'], 12)
    add_parts(fp, p.b, LAUNCHER_FP['slot'], 'launcher, first person')
    frame = tp_frame(xf.read_mesh(open(f(LAUNCHER_FP['mesh']), 'rb').read()), tp)
    p = Parts(False, frame, uvs)
    launcher_parts(p, m)
    for s in tp['subs']: s['env'] = min(s['env'], 12)
    add_parts(tp, p.b, LAUNCHER_TP['slot'], 'launcher, third person')

    # the egg
    w, h, _ = read_png(src_png(EGG))
    paint_egg(new_png(EGG), w, h)
    make_egg(M(EGG), EGG['slot'])

    # the Clock: the blade off (first person: in front of the guard, x > 13.5; third person:
    # z < -15), then the house on the guard
    cfp, ctp = M(CLOCK_FP), M(CLOCK_TP)
    n1 = drop_triangles(cfp, lambda ps: all(q[0] > 13.5 for q in ps))
    n2 = drop_triangles(ctp, lambda ps: all(q[2] < -15.0 for q in ps))
    print(f'Clock: blade off ({n1} / {n2} triangles)')
    used = bytes(max(u, t) for u, t in zip(used_texels([cfp], 512), used_texels([ctp], 512)))
    x0, y0, x1, y1 = KNIFE_WHITE
    if any(any(used[y * 512 + x0:y * 512 + x1]) for y in range(y0, y1)): sys.exit("the knife atlas's white square is in use")
    for d in (CLOCK_FP, CLOCK_TP): paint_knife(src_png(d), new_png(d))
    white = ((x0 + x1) / 2 / 512, 1 - (y0 + y1) / 2 / 512)
    uvs = None
    # local (w, a, t) -> first person: w = z (the blade's width), a = x, t = y; from the guard
    # (x 13, the blade's middle z 3.7, y -5.45)
    p = Parts(cfp['skinned'], Frame((12.5, -5.45, 3.7), (0, 0, 1), (1, 0, 0), (0, 1, 0), 1.0), uvs, white)
    clock_parts(p)
    for s in cfp['subs']: s['env'] = 0
    add_parts(cfp, p.b, CLOCK_FP['slot'], 'Clock, first person')
    # third person: w = x, a = -z, t = y; the knife is 7.5 units to one (the blade: 30.7 long
    # in first person, 230 in third), the house a third bigger still: the others spot a
    # carrier by it
    p = Parts(False, Frame((78.0, -7.5, -8.0), (1, 0, 0), (0, 0, -1), (0, 1, 0), 10.0), uvs, white)
    clock_parts(p)
    for s in ctp['subs']: s['env'] = 0
    add_parts(ctp, p.b, CLOCK_TP['slot'], 'Clock, third person')

    # write the meshes; 4: the N64 files, linking the new meshes; 5: the texture slots
    for d in ALL:
        open(os.path.join(game, f'file_{d["new_mesh"]:04X}.bin'), 'wb').write(xf.write_mesh(M(d)))
        data, changed = relink_n64(open(f(d['n64']), 'rb').read(), d['new_mesh'], d['mesh'])
        open(os.path.join(game, f'file_{d["new_n64"]:04X}.bin'), 'wb').write(data)
        print(f'N64 file 0x{d["new_n64"]:04X} (from 0x{d["n64"]:04X}): {changed} links 0x{d["mesh"]:04X} -> '
              f'0x{d["new_mesh"]:04X}')
        py('texpack.py', raw, f'{d["slot"]:X}', new_png(d), '--slot', f'{d.get("donor", d["tex"]):X}',
           '-o', os.path.join(game, f'tex_{d["slot"]:04X}.bin'))

    for override in installs:
        os.makedirs(override, exist_ok=True)
        for name in sorted(os.listdir(game)):
            shutil.copy(os.path.join(game, name), os.path.join(override, name))
        print('installed in', override)


if __name__ == '__main__':
    main()
