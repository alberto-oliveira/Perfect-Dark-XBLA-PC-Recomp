# The Phantom's own models (pd_phantom.h): the launcher, its orb and the Wraith Hands.
#   - The launcher (weapon 0x43, from the Devastator): dark gunmetal, its bright metal turned
#     to steel, its blue-grey parts a pale glowing cyan. New parts: a soul chamber along its
#     top (an open steel cage, a glowing wisp turning inside it), a round glowing port on each
#     side, and one glowing cell in the drum's side window where the eight grenade rounds were
#     (and in the spare clip a reload brings in).
#   - The orb (the thrown Haunt orb): the remote mine's model (the orb is a copy of its throw)
#     replaced by a glowing cyan sphere, swirled, lit by its vertex colours.
#   - The Wraith Hands (weapon 0x45, from the Combat Knife): the knife's own shape, its blade a
#     glowing spectral cyan (lit from inside: full-white vertex colours), its handle gunmetal.
# The method is the sniper's and the Swap Mine's (make_sniper.py, make_swapmine.py): the edits
# are done in Python, straight on the XBLA meshes. (The Cuckoo's make_cuckoo.py, which this
# replaces, is in the history at b82488c.)
#
#   python -I make_phantom.py <work dir> --install <override folder> [--install <another> ...]
#                             [--data <DataFiles folder>]
#
# What it does (every file comes from the game's data, so each PC makes its own):
#   1. pdunpack: the Devastator's first-person file 0x389 (mesh 0x9DD, atlas 0x14A6) and
#      third-person file 0x35C (model 0x109, mesh 0x836, atlas 0xF77); the remote mine's
#      thrown/pickup file 0x368 (model 0x115, mesh 0x858, atlas 0xFC7); the Combat Knife's
#      first-person file 0x38F (mesh 0xA12, atlas 0x154D) and third-person file 0x362 (model
#      0x10F, mesh 0x849, atlas 0xFA7).
#   2. The atlases are repainted, with solid spots (gunmetal, dark, steel, glow, pale, deep) in
#      texels no triangle uses, for the new parts; the orb gets an atlas of its own.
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
#   orb               0x293 (0x368)      0x294 (0x858)    0xD15 (0xFC7)       0x1A6
#   Hands, 1st        0x295 (0x38F)      0x296 (0xA12)    0xD16 (0x154D)
#   Hands, 3rd        0x297 (0x362)      0x298 (0x849)    0xD17 (0xFA7)       0x1A2
# The model numbers are borrowed: solo-only objects of a gun's scale (409) that are neither a
# weapon's third-person model nor a multiplayer pickup. src/pd_custom_weapons.h gives the
# weapons their files; pd_phantom.h (InstallOrbModel) gives the orb its own.

import colorsys, math, os, random, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from make_swapmine import Builder, normalise, used_texels  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

LAUNCHER_FP = dict(n64=0x389, mesh=0x9DD, tex=0x14A6, new_n64=0x28F, new_mesh=0x290, slot=0xD13)
LAUNCHER_TP = dict(n64=0x35C, mesh=0x836, tex=0xF77, new_n64=0x291, new_mesh=0x292, slot=0xD14)
ORB = dict(n64=0x368, mesh=0x858, tex=0xFC7, new_n64=0x293, new_mesh=0x294, slot=0xD15)
HANDS_FP = dict(n64=0x38F, mesh=0xA12, tex=0x154D, new_n64=0x295, new_mesh=0x296, slot=0xD16, donor=0xFC7)
HANDS_TP = dict(n64=0x362, mesh=0x849, tex=0xFA7, new_n64=0x297, new_mesh=0x298, slot=0xD17, donor=0xFC7)
ALL = (LAUNCHER_FP, LAUNCHER_TP, ORB, HANDS_FP, HANDS_TP)

COLOURS = dict(
    gunmetal=(0.17, 0.19, 0.22),
    dark=(0.06, 0.07, 0.08),
    steel=(0.50, 0.55, 0.60),
    glow=(0.45, 0.92, 1.00),   # the Phantom's cyan (pd_phantom.h kBlastColour 0x70E8FF)
    pale=(0.85, 1.00, 1.00),
    deep=(0.10, 0.45, 0.55),
)
NAMES = tuple(COLOURS)
# A solid spot's size, in 512ths of the atlas: big, and one spot's width apart from the next,
# so the lower mip levels (a gun seen from afar) still have its colour at its centre.
SPOT = 16

# Vertex colours (the game multiplies the texture by them; the meshes' own carry baked
# light: 232 lit, 120 in the shadow). The glowing parts take full white: no shading, so they
# look lit from inside.
LIT, SHADE, BRIGHT = (255, 232, 232, 232), (255, 150, 150, 150), (255, 255, 255, 255)
GLOWING = ('glow', 'pale')

FP_BODY_BONE = 33


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def py(script, *args):
    run(sys.executable, '-I', os.path.join(HERE, script), *args)


def clamp(c):
    return max(0.0, min(1.0, c))


def mix(a, b, t):
    return tuple(x * (1 - t) + y * t for x, y in zip(a, b))


# ---- 2. The atlases -----------------------------------------------------------------------

def brushed(x, y):
    """Brushed metal at atlas pixel (x, y) (in 512ths): fine streaks along x, 0.9-1.06."""
    r = random.Random(int(y * 3) * 7919)
    return 0.95 + 0.07 * r.random() + 0.03 * math.sin(x / 9.0 + r.random() * 6.0)


# The Devastator's grenade round in its atlas (512ths): a rectangle, painted glowing.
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
            new = mix(COLOURS['glow'], COLOURS['pale'], clamp(v * 1.2 - 0.2))  # a glowing round
        elif s > 0.12 and v > 0.18 and 170 / 360 <= hh <= 235 / 360:
            new = tuple(c * (0.55 + 0.6 * v) for c in COLOURS['glow'])        # the blue-grey parts glow
        elif v >= 0.42:
            new = tuple(c * (0.45 + 0.65 * v) * brushed(x, y) for c in COLOURS['steel'])
        else:
            k = (0.35 + 2.4 * v) * brushed(x, y)  # the dark panels: gunmetal, the panel lines darker
            new = tuple(c * k for c in COLOURS['gunmetal'])
        out[i], out[i + 1], out[i + 2] = (int(clamp(c) * 255 + 0.5) for c in new)
    paint_spots(out, w, h, spots)
    write_png(dst, w, h, bytes(out))


# The knife's atlas: the blade is its lower half (rows 280 and down). Only the texels the
# blade's own triangles cover (and no other triangle: the guard is partly textured from there)
# are repainted: a spectral cyan following the steel's own shading (its fuller and bevels stay
# readable), pale where the steel was bright. The rest: the guard steel, the handle gunmetal.


def raster_uvs(mesh, keep, size=512):
    """A size x size mask of the texels covered by the triangles `keep(three positions)` picks
    (each triangle filled, a hair over its edges)."""
    mask = bytearray(size * size)
    idx, verts = mesh['indices'], mesh['verts']
    for t in range(len(idx) // 3):
        tri = idx[t * 3:t * 3 + 3]
        if not keep([verts[i]['pos'] for i in tri]): continue
        (x0, y0), (x1, y1), (x2, y2) = [(verts[i]['uv'][0] * size, (1 - verts[i]['uv'][1]) * size) for i in tri]
        d = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if abs(d) < 1e-9: continue
        for y in range(max(0, int(min(y0, y1, y2))), min(size, int(max(y0, y1, y2)) + 1)):
            for x in range(max(0, int(min(x0, x1, x2))), min(size, int(max(x0, x1, x2)) + 1)):
                px, py = x + 0.5, y + 0.5
                a = ((x1 - px) * (y2 - py) - (x2 - px) * (y1 - py)) / d
                b = ((x2 - px) * (y0 - py) - (x0 - px) * (y2 - py)) / d
                if a >= -0.05 and b >= -0.05 and 1 - a - b >= -0.05: mask[y * size + x] = 1
    return mask


def grow(mask, size=512, by=3):
    """The mask grown by `by` texels (so the lower mip levels keep the blade's colour at its
    edges)."""
    out = bytearray(mask)
    for _ in range(by):
        prev = bytes(out)
        for y in range(size):
            for x in range(size):
                if prev[y * size + x]: continue
                if (x > 0 and prev[y * size + x - 1]) or (x < size - 1 and prev[y * size + x + 1]) or \
                   (y > 0 and prev[(y - 1) * size + x]) or (y < size - 1 and prev[(y + 1) * size + x]):
                    out[y * size + x] = 1
    return out


def paint_knife(src, dst, blade, other):
    """`blade`/`other`: 512 x 512 masks of the texels the blade's and the other triangles use."""
    w, h, px = read_png(src)
    sx, sy = w / 512, h / 512
    out = bytearray(px)
    for i in range(0, len(out), 4):
        x, y = (i // 4) % w / sx, (i // 4) // w / sy
        m = int(y) * 512 + int(x)
        v = max(out[i:i + 3]) / 255
        if blade[m] and not other[m]:
            new = tuple(c * (0.80 + 0.25 * v) for c in mix(COLOURS['glow'], COLOURS['pale'], clamp((v - 0.55) * 2.2)))
        elif y >= KNIFE_BLADE_Y:
            new = tuple(c * (0.40 + 0.7 * v) for c in COLOURS['steel'])
        else:
            new = tuple(c * (0.45 + 0.9 * v) * brushed(x, y) for c in COLOURS['gunmetal'])
        out[i], out[i + 1], out[i + 2] = (int(clamp(c) * 255 + 0.5) for c in new)
    write_png(dst, w, h, bytes(out))


def light_blade(mesh, is_blade, slot, label):
    """The knife keeps its own shape: every sub-mesh takes the new atlas and drops its
    environment map (the steel's shine), and the blade's vertices take full white (no baked
    shade: the blade looks lit from inside, whatever the room's light)."""
    for s in mesh['subs']:
        s['texture'] = (s['texture'] & 0x8000) | slot
        s['env'] = 0
    n = 0
    for v in mesh['verts']:
        if is_blade(v['pos']):
            v['argb'] = BRIGHT
            n += 1
    print(f'{label}: {n} blade vertices lit')


KNIFE_BLADE_Y = 280


def paint_orb(dst, w, h):
    """The orb's own atlas: u around the sphere, v from its bottom (row h-1) to its top (row 0);
    pale cyan swirls on the glow colour. The swirl repeats a whole number of times around (3),
    so the seam at u = 0 = 1 doesn't show."""
    out = bytearray(w * h * 4)
    for y in range(h):
        v = y / (h - 1)
        for x in range(w):
            u = x / w
            swirl = 0.5 + 0.5 * math.sin(2 * math.pi * (3 * u + 1.5 * v) + 2.5 * math.sin(2 * math.pi * v))
            c = mix(COLOURS['glow'], COLOURS['pale'], swirl ** 3)
            i = (y * w + x) * 4
            out[i:i + 4] = bytes((*(int(clamp(ch) * 255 + 0.5) for ch in c), 255))
    write_png(dst, w, h, bytes(out))


def spaced_spots(used, size=512):
    """The spots: free SPOT x SPOT squares on a grid twice as wide (so no two touch)."""
    spots = []
    for y in range(0, size - SPOT, 2 * SPOT):
        for x in range(0, size - SPOT, 2 * SPOT):
            if all(not any(used[(y + j) * size + x:(y + j) * size + x + SPOT]) for j in range(SPOT)):
                spots.append((x, y))
                if len(spots) == len(NAMES): return spots
    sys.exit(f'only {len(spots)} free {SPOT}x{SPOT} spots in the atlas')


def paint_spots(out, w, h, spots):
    sx, sy = w / 512, h / 512
    for (x0, y0), name in zip(spots, NAMES):
        for y in range(int(y0 * sy), int((y0 + SPOT) * sy)):
            for x in range(int(x0 * sx), int((x0 + SPOT) * sx)):
                i = (y * w + x) * 4
                out[i], out[i + 1], out[i + 2] = (int(c * 255 + 0.5) for c in COLOURS[name])


def spot_uvs(spots):
    """Each colour's texture coordinate (every vertex of a part the same: a solid colour), the
    spot's centre. The game reads v upwards: PNG row = (1 - v) x height."""
    return {name: ((x + SPOT / 2) / 512, 1 - (y + SPOT / 2) / 512) for (x, y), name in zip(spots, NAMES)}


# ---- 3. The new parts ---------------------------------------------------------------------

class Frame:
    """Where the parts go: a part is built in local coordinates (the first-person ones, or the
    Hands' own w/a/t axes) and `map` puts a point in the mesh: origin + scale x (the local
    axes' images)."""

    def __init__(self, origin, ax, ay, az, scale):
        self.o, self.axes, self.s = origin, (ax, ay, az), scale

    def map(self, p):
        return tuple(self.o[k] + self.s * sum(p[i] * self.axes[i][k] for i in range(3)) for k in range(3))

    def dir(self, n):
        return normalise(tuple(sum(n[i] * self.axes[i][k] for i in range(3)) for k in range(3)))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


class Parts:
    """A Builder whose positions and normals go through a Frame, with a few shapes. A part's
    `look` is a colour name: from its spot in the atlas (uvs), or, with `white_uv`, from its
    vertex colours over a white texel."""

    def __init__(self, skinned, frame, uvs, white_uv=None):
        self.b, self.f, self.uv, self.white = Builder(skinned), frame, uvs, white_uv

    def quad(self, pts, normal, look, argb=None):
        if argb is None: argb = BRIGHT if look in GLOWING else LIT
        n = self.f.dir(normal)
        if self.white:  # the colour in the vertices, over a white texture
            uv, argb = self.white, (255, *(int(clamp(c) * argb[1] + 0.5) for c in COLOURS[look]))
        else:
            uv = self.uv[look]
        ids = []
        for p in pts:
            ids.append(self.b.vert(self.f.map(p), n, uv))
            self.b.verts[-1]['argb'] = argb
        self.b.tri(ids[0], ids[1], ids[2], n)
        if len(ids) == 4: self.b.tri(ids[0], ids[2], ids[3], n)

    def box(self, centre, u, v, w, look, argb=None):
        """A box: centre and its three half-axis vectors (any orientation)."""
        c = centre
        for axis, (a, b) in ((u, (v, w)), (v, (w, u)), (w, (u, v))):
            for sign in (1, -1):
                f = [c[k] + sign * axis[k] for k in range(3)]
                pts = [[f[k] + sa * a[k] + sb * b[k] for k in range(3)] for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                self.quad(pts, [sign * axis[k] for k in range(3)], look, argb)

    def lathe(self, base, axis, profile, look, sides=12, argb=None, twist=0.0):
        """A body turned around `axis` (a unit vector) from `base`: profile = [(along, radius)].
        The outward normals come from the profile turned 90 degrees. `twist`: radians the rings
        turn per unit along (a wisp's spiral)."""
        a = normalise(axis)
        e1 = normalise(cross(a, (0, 0, 1) if abs(a[2]) < 0.9 else (1, 0, 0)))
        e2 = cross(a, e1)
        ring = lambda t, r, ang: [base[k] + a[k] * t + r * (e1[k] * math.cos(ang + twist * t) +
                                                            e2[k] * math.sin(ang + twist * t)) for k in range(3)]
        for (t0, r0), (t1, r1) in zip(profile, profile[1:]):
            if (t0, r0) == (t1, r1): continue
            dt, dr = t1 - t0, r1 - r0
            n_along, n_out = -dr, dt
            for i in range(sides):
                a0, a1 = (2 * math.pi * j / sides for j in (i, i + 1))
                mid = (a0 + a1) / 2 + twist * (t0 + t1) / 2
                n = [a[k] * n_along + n_out * (e1[k] * math.cos(mid) + e2[k] * math.sin(mid)) for k in range(3)]
                pts = [ring(t0, r0, a0), ring(t1, r1, a0), ring(t1, r1, a1), ring(t0, r0, a1)]
                if r0 == 0: pts = [pts[0], pts[1], pts[2]]
                elif r1 == 0: pts = [pts[0], pts[1], pts[3]]
                self.quad(pts, n, look, argb)

    def disc(self, centre, normal, radius, look, sides=20, argb=None):
        self.lathe(centre, normalise(normal), [(0.0, radius), (0.0, 0.0)], look, sides, argb)

    def ring(self, centre, normal, r0, r1, depth, look, sides=20, back=0.6):
        """A rim: a flat annulus from r0 to r1, `depth` above `centre`, with its outer wall
        reaching `back` behind it (into the surface it sits on, so no gap shows)."""
        self.lathe([centre[k] - normal[k] * back for k in range(3)], normal,
                   [(0.0, r1), (back + depth, r1), (back + depth, r0)], look, sides)


def wisp(p, base, axis, length, radius, sides=6):
    """A wisp: a pale core in a glowing flame-like shell, both twisting, thin at the root, wide
    a third of the way up and pointed at the tip."""
    shell = [(0.0, 0.0), (length * 0.12, radius * 0.6), (length * 0.35, radius), (length * 0.65, radius * 0.7),
             (length * 0.88, radius * 0.3), (length, 0.0)]
    p.lathe(base, axis, shell, 'glow', sides, twist=1.4 / radius)
    core = [(length * 0.08, 0.0), (length * 0.3, radius * 0.45), (length * 0.6, radius * 0.3), (length * 0.8, 0.0)]
    p.lathe(base, axis, core, 'pale', sides, twist=-1.0 / radius)


def soul_chamber(p, back, front, centre_y, radius):
    """The launcher's soul chamber, along z on its top: two steel end caps, four rails between
    them (an open cage) and a wisp lying inside it, from the back."""
    L = front - back
    for z, d in ((back, 1), (front, -1)):  # the caps: short steel cylinders with a dark face
        p.lathe((0.0, centre_y, z), (0, 0, d), [(0.0, 0.0), (0.0, radius * 1.15), (0.6, radius * 1.15), (0.6, 0.0)],
                'steel', 14)
    for q in range(4):
        ang = math.pi / 4 + q * math.pi / 2
        c = (radius * math.cos(ang), centre_y + radius * math.sin(ang), (back + front) / 2)
        p.box(c, (0.13, 0, 0), (0, 0.13, 0), (0, 0, L / 2), 'steel')
    wisp(p, (0.0, centre_y, back + 0.6), (0, 0, 1), L - 1.2, radius * 0.6)


def launcher_parts(p, m):
    """The launcher's new parts, in first-person coordinates (x side, y up, z forward); `m`:
    the body's measurements (from the first-person mesh)."""
    for sx in (1, -1):  # a glowing port on each side, where the drum is
        side_x = m['right'] if sx > 0 else m['left']
        c = (side_x + sx * 0.25, m['port_y'], m['port_z'])
        p.ring(c, (sx, 0, 0), m['port_r'] * 0.78, m['port_r'], m['port_r'] * 0.15, 'steel')
        p.disc((c[0] + sx * 0.03, c[1], c[2]), (sx, 0, 0), m['port_r'] * 0.8, 'glow')
        p.disc((c[0] + sx * 0.06, c[1], c[2]), (sx, 0, 0), m['port_r'] * 0.35, 'pale', 12)
    # (low and narrow: in first person it is near the eye and would hide the view)
    soul_chamber(p, m['chamber_back'], m['chamber_front'], m['top'] + 1.2, 1.25)


def measure_launcher(fp):
    vs = [v['pos'] for v in fp['verts'] if v['bones'][0] == FP_BODY_BONE]
    band = [p for p in vs if -4 <= p[2] <= 4 and 0 <= p[1] <= 6]
    top = max(p[1] for p in vs if -21 <= p[2] <= -9)
    m = dict(right=max(p[0] for p in band), left=min(p[0] for p in band), port_y=3.0, port_z=0.0, port_r=2.6,
             top=top, chamber_back=-19.0, chamber_front=-9.0)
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


def is_round(mesh, tri):
    """Whether a triangle is part of a grenade round: all its texels in the round's patch."""
    vs = mesh['verts']
    return all(ROUND_BOX[0] - 2 <= vs[i]['uv'][0] * 512 <= ROUND_BOX[2] + 2 and
               ROUND_BOX[1] - 2 <= (1 - vs[i]['uv'][1]) * 512 <= ROUND_BOX[3] + 2 for i in tri)


def soul_cell(mesh, subs, bone, uvs, label):
    """The grenade rounds in sub-meshes `subs` (a row of eight little rounds in the drum's side
    window) become one glowing cell: their triangles go, and one box over the space they
    filled takes their place, in the first of those sub-meshes, on their bone (`bone`, None
    for a mesh that isn't skinned). The other sub-meshes keep their triangles."""
    idx, vs = mesh['indices'], mesh['verts']
    gone = []
    for k in subs:
        s = mesh['subs'][k]
        gone += [t for t in range(s['first'], s['first'] + s['count']) if is_round(mesh, idx[t * 3:t * 3 + 3])]
    pts = [vs[i]['pos'] for t in gone for i in idx[t * 3:t * 3 + 3]]
    lo = [min(q[k] for q in pts) for k in range(3)]
    hi = [max(q[k] for q in pts) for k in range(3)]
    centre = [(lo[k] + hi[k]) / 2 for k in range(3)]
    half = [(hi[k] - lo[k]) / 2 for k in range(3)]
    p = Parts(bone is not None, Frame((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), 1.0), uvs)
    p.box(centre, (half[0], 0, 0), (0, half[1], 0), (0, 0, half[2]), 'glow')
    if bone is not None:
        for v in p.b.verts: v['bones'] = (bone, bone, bone)
    base = len(vs)
    vs.extend(p.b.verts)
    gone, into = set(gone), subs[0]
    new_idx = []
    for k, s in enumerate(mesh['subs']):
        first = len(new_idx) // 3
        for t in range(s['first'], s['first'] + s['count']):
            if t not in gone: new_idx.extend(idx[t * 3:t * 3 + 3])
        if k == into:
            for tri in p.b.tris: new_idx.extend(i + base for i in tri)
        s['first'], s['count'] = first, len(new_idx) // 3 - first
    mesh['indices'] = new_idx
    print(f'{label}: {len(gone)} round triangles -> one cell {[round(2 * h, 2) for h in half]} at '
          f'{[round(c, 2) for c in centre]}')


def make_orb(mesh, slot):
    """The remote mine's mesh becomes a sphere a little smaller than the mine is across,
    centred where the mine is, resting on the mine's bottom. Its vertex colours are bright all
    round (it glows), only a little darker away from the light."""
    vs = [v['pos'] for v in mesh['verts']]
    lo = [min(p[k] for p in vs) for k in range(3)]
    hi = [max(p[k] for p in vs) for k in range(3)]
    cx, cz = (lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2
    radius = 0.36 * max(hi[0] - lo[0], hi[2] - lo[2])
    cy = lo[1] + radius
    around, rows = 24, 14
    verts = []
    light = normalise((0.35, 0.9, 0.25))
    for j in range(rows + 1):
        th = math.pi * j / rows                    # 0 at the bottom, pi at the top
        for i in range(around + 1):
            ang = 2 * math.pi * i / around
            n = (math.sin(th) * math.cos(ang), -math.cos(th), math.sin(th) * math.sin(ang))
            shade = int(215 + 40 * max(0.0, sum(n[k] * light[k] for k in range(3))))
            verts.append({'pos': (cx + radius * n[0], cy + radius * n[1], cz + radius * n[2]),
                          'uv': (i / around, 0.03 + 0.94 * j / rows), 'normal': n, 'argb': (255, shade, shade, shade)})
    bld = Builder(False)
    bld.verts = verts
    for j in range(rows):
        for i in range(around):
            a, b = j * (around + 1) + i, j * (around + 1) + i + 1
            c, d = a + around + 1, b + around + 1
            for tri in ((a, b, d), (a, d, c)):
                ps = [verts[k]['pos'] for k in tri]
                if len({tuple(round(x, 4) for x in q) for q in ps}) < 3: continue  # the poles
                centre = [sum(q[k] for q in ps) / 3 for k in range(3)]
                bld.tri(*tri, (centre[0] - cx, centre[1] - cy, centre[2] - cz))
    mesh['verts'], mesh['indices'] = bld.verts, [i for t in bld.tris for i in t]
    mesh['subs'] = [{'first': 0, 'count': len(bld.tris), 'env_map': 0, 'env': 0, 'texture': slot}]
    mesh['groups'] = [(0, 1, mesh['groups'][0][2])]
    print(f'orb: radius {radius:.1f}, centre ({cx:.1f}, {cy:.1f}, {cz:.1f}); '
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
    new_png = lambda d: os.path.join(png, f'phantom_{d["slot"]:04X}.png')

    # 2-3: the launcher (one spot set, free in both atlases: they share the layout)
    fp, tp = M(LAUNCHER_FP), M(LAUNCHER_TP)
    spots = spaced_spots(bytes(max(u, t) for u, t in zip(used_texels([fp], 512), used_texels([tp], 512))))
    print('launcher spots:', spots)
    for d in (LAUNCHER_FP, LAUNCHER_TP): paint_launcher(src_png(d), new_png(d), spots)
    uvs = spot_uvs(spots)
    m = measure_launcher(fp)
    p = Parts(fp['skinned'], Frame((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), 1.0), uvs)
    launcher_parts(p, m)
    # the rounds in the drum (bone 38, a sub-mesh each) and the spare clip's (bone 39, the hand's
    # clip in a reload) become one cell each
    soul_cell(fp, [5, 6, 7, 8, 9, 10, 11, 12], 38, uvs, 'launcher, first person')
    soul_cell(fp, [3], 39, uvs, 'launcher, first person (the spare clip)')
    for s in fp['subs']: s['env'] = min(s['env'], 12)
    add_parts(fp, p.b, LAUNCHER_FP['slot'], 'launcher, first person')
    frame = tp_frame(xf.read_mesh(open(f(LAUNCHER_FP['mesh']), 'rb').read()), tp)
    p = Parts(False, frame, uvs)
    launcher_parts(p, m)
    soul_cell(tp, [0], None, uvs, 'launcher, third person')
    for s in tp['subs']: s['env'] = min(s['env'], 12)
    add_parts(tp, p.b, LAUNCHER_TP['slot'], 'launcher, third person')

    # the orb
    w, h, _ = read_png(src_png(ORB))
    paint_orb(new_png(ORB), w, h)
    make_orb(M(ORB), ORB['slot'])

    # the Hands: the Combat Knife's own shape, its blade (first person: in front of the guard,
    # x > 13.5; third person: z < -15) a glowing spectral cyan
    for d, is_blade in ((HANDS_FP, lambda q: q[0] > 13.5), (HANDS_TP, lambda q: q[2] < -15.0)):
        knife = M(d)
        blade = raster_uvs(knife, lambda ps: all(is_blade(q) for q in ps))
        other = raster_uvs(knife, lambda ps: not all(is_blade(q) for q in ps))
        paint_knife(src_png(d), new_png(d), grow(blade), other)
        light_blade(knife, is_blade, d['slot'], 'Hands, ' + ('first' if d is HANDS_FP else 'third') + ' person')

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
