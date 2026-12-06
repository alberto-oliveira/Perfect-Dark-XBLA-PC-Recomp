# DEBUG BANK (2026-12-05): the swap gun's model script, from before the redesign as the Swap Mine
# (the gun itself is in git history at 2a67f23). Its ids (files 0x287-0x28A, texture slots
# 0xD0D-0xD10) now belong to tools/models/make_swapmine.py. To run it again, copy it back to
# tools/models/ (it imports xbla_format, glb2xbla and recolour from its own folder).
#
# The swap gun's own model ("Transposer"): the Callisto NTG split in two colours down its middle,
# cyan on one side and magenta on the other (each side's details in the other side's colour), a
# longer horn with two ring emitters around it (one cyan, one magenta), and two opposed chevron
# fins on its back (one pointing forward, one back: the swap). (The "horn" in the code is the
# Callisto's rounded front shell, z 15-30 in first person.) docs/research/custom-weapons.md,
# "Swap gun". The first custom model with NEW geometry: the rings and fins are built here in
# Python and added to the XBLA meshes (xbla_format.py), rigid on the gun's body bone.
#
#   python -I make_swapgun.py <work dir> --install <override folder> [--data <DataFiles folder>]
#                             [--horn 1.35]
#
# What it does (every file comes from the game's data, so each PC makes its own):
#   1. pdunpack: the Callisto's low-detail first-person file 0x4C6 and its mesh 0xA1C, its
#      third-person/pickup file 0x356 (model 0x103) and its mesh 0x84F, and their textures 0x1574
#      (first person) and 0xFB4 (third person; the same atlas layout, smaller).
#   2. Two recoloured copies of each atlas (`swap_atlas`): A keeps the Callisto's cyan with its
#      green glowing dots made magenta; B turns the cyan to magenta and the dots cyan.
#   3. The meshes, edited here:
#        - the horn (the gun's tapered front) is made --horn times as long;
#        - every sub-mesh is split by side: triangles on one side of the gun's middle keep the
#          A atlas, the others get the B atlas (a sub-mesh has one texture; each half becomes
#          its own sub-mesh in the same group);
#        - the new parts go in two sub-meshes of their own in group 0 (the body's bone), one
#          per atlas, all coloured by one bright spot of the shell (cyan in A, magenta in B):
#          two elliptic rings around the front, sized from its own cross-section where they
#          sit, and two chevrons on the back, standing on its top surface.
#      First person 0xA1C -> 0x288, third person 0x84F -> 0x28A.
#   4. Copies of the N64 files that link the new meshes (glb2xbla.relink_n64): first person
#      0x4C6 -> 0x287, third person 0x356 -> 0x289. The gun fires crossbow bolts (no muzzle
#      flash), so the flashes are left alone.
#   5. texpack.py --slot: texture slots 0xD0D/0xD0E (first person A/B, like 0x1574) and
#      0xD0F/0xD10 (third person A/B, like 0xFB4), with mips.
# src/pd_custom_weapons.h gives the swap gun these files (0x287, model 0x111 = file 0x289).
#
# Coordinates (mesh units): first person, the gun points along +z, y is up, x across (the
# horn runs from z = 15 to the tip at 30); third person (one rigid group), the gun points
# along -x, z is up, y across, about ten times as large (the horn from x = -61 to -212).
import colorsys, math, os, shutil, struct, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from recolour import read_png, write_png  # noqa: E402

FP_N64, FP_MESH, TP_N64, TP_MESH = 0x4C6, 0xA1C, 0x356, 0x84F
NEW_FP_N64, NEW_FP_MESH, NEW_TP_N64, NEW_TP_MESH = 0x287, 0x288, 0x289, 0x28A
FP_TEX, TP_TEX = 0x1574, 0xFB4
SLOT_FP_A, SLOT_FP_B, SLOT_TP_A, SLOT_TP_B = 0xD0D, 0xD0E, 0xD0F, 0xD10

# The new parts' colour: one vivid, even spot of the Callisto's shell, PNG pixel (440, 845)
# (a pale spot such as (560, 780) stays cyan in B: its saturation is under the hue shift's 0.15).
# A part in atlas A (the cyan side) is cyan there; in atlas B (the magenta side), magenta. Every
# vertex of a part uses this same texture coordinate (see shell_uv).
SHELL_SPOT = (440, 845)

BODY_BONE = 33  # first person: the body (group 0's bone)


class Frame:
    """One view's mesh coordinates: which axis the gun points along (and which way is
    forward), which is up and which is across, and the sizes of the new parts."""

    def __init__(self, along, forward, up, across, horn_cut, scale):
        self.along, self.forward, self.up, self.across = along, forward, up, across
        self.horn_cut = horn_cut  # where the horn starts (along the gun)
        self.scale = scale        # mesh units per first-person unit

    def front(self, p):  # how far forward a point is, past the horn's start
        return (p[self.along] - self.horn_cut) * self.forward

    def point(self, along, up, across):
        p = [0.0, 0.0, 0.0]
        p[self.along], p[self.up], p[self.across] = along, up, across
        return tuple(p)


FP = Frame(along=2, forward=+1, up=1, across=0, horn_cut=15.0, scale=1.0)
TP = Frame(along=0, forward=-1, up=2, across=1, horn_cut=-61.0, scale=10.0)


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def py(script, *args):
    run(sys.executable, '-I', os.path.join(HERE, script), *args)


def normalise(n):
    l = math.sqrt(sum(c * c for c in n))
    return tuple(c / l for c in n) if l > 1e-9 else n


# ---- 2. The atlases ---------------------------------------------------------------------

def swap_atlas(src, dst, side):
    """Side 'A': the Callisto's cyan, its green dots magenta. Side 'B': the cyan becomes
    magenta and the dots cyan. Hue rotations keep the shading; pure black stays black."""
    w, h, px = read_png(src)
    out = bytearray(px)
    for i in range(0, len(px), 4):
        r, g, b = px[i] / 255, px[i + 1] / 255, px[i + 2] / 255
        hh, s, v = colorsys.rgb_to_hsv(r, g, b)
        deg = hh * 360
        dot = 50 <= deg <= 140 and s > 0.3 and v > 0.2      # the green glowing dots
        if dot:
            # A: magenta dots; B: cyan dots, brighter (they read as lights)
            hh, s, v = (305 / 360 if side == 'A' else 188 / 360), min(1.0, s * 1.1), min(1.0, v * 1.25)
        elif side == 'B' and s > 0.15:                       # the cyan and teal shell
            hh = ((deg + 120) % 360) / 360                   # cyan 185 -> magenta 305
        r, g, b = colorsys.hsv_to_rgb(hh, s, v)
        out[i], out[i + 1], out[i + 2] = int(r * 255 + 0.5), int(g * 255 + 0.5), int(b * 255 + 0.5)
    write_png(dst, w, h, bytes(out))


def shell_uv():
    """The new parts' texture coordinates (every vertex the same), for PNG pixel SHELL_SPOT.
    The game reads a mesh's v upwards: PNG row = (1 - v) x height (test swap-skin: with v = row
    / height, the parts drew the colours of the mirrored rows). Blender shows it the other way
    up (xblamesh.py glb passes v unchanged), so these parts look wrong there; the game is what
    counts. A coordinate that does not change across a triangle makes the game sample the
    full-size texture: the first rings, whose coordinates ran across a small painted patch,
    drew black, from a tiny mip level."""
    return (SHELL_SPOT[0] / 1024, 1 - SHELL_SPOT[1] / 1024)


# ---- 3. The meshes ----------------------------------------------------------------------

def main_bone(v):
    return v['bones'][0] if v['weights'][0] >= 0.5 else v['bones'][1]


def stretch_horn(mesh, frame, factor):
    """Everything in front of the horn's start moves `factor` times as far from it (first
    person: only the body's vertices; the hand and magazine bones sit behind the horn)."""
    n = 0
    for v in mesh['verts']:
        if mesh['skinned'] and main_bone(v) != BODY_BONE:
            continue
        d = frame.front(v['pos'])
        if d > 0:
            p = list(v['pos'])
            p[frame.along] = frame.horn_cut + frame.forward * d * factor
            v['pos'] = tuple(p)
            n += 1
    return n


def cross_section(mesh, frame, at, half_width):
    """The body's outline at `at` along the gun: centre (up, across) and half sizes. The window
    (`half_width` each way) widens until it holds vertices: the mesh is sparse in places."""
    ups, acr = [], []
    while not ups and half_width < 6 * frame.scale:
        for v in mesh['verts']:
            if mesh['skinned'] and main_bone(v) != BODY_BONE:
                continue
            p = v['pos']
            if abs(p[frame.along] - at) <= half_width:
                ups.append(p[frame.up])
                acr.append(p[frame.across])
        half_width *= 1.5
    if not ups: sys.exit(f'no vertices at {at}')
    return ((max(ups) + min(ups)) / 2, (max(acr) + min(acr)) / 2, (max(ups) - min(ups)) / 2, (max(acr) - min(acr)) / 2)


def top_at(mesh, frame, at, centre_across, half_width):
    """The body's highest point near the middle at `at` along the gun."""
    best = None
    while best is None and half_width < 6 * frame.scale:  # widening, as cross_section
        for v in mesh['verts']:
            if mesh['skinned'] and main_bone(v) != BODY_BONE:
                continue
            p = v['pos']
            if abs(p[frame.along] - at) <= half_width and abs(p[frame.across] - centre_across) <= 1.0 * frame.scale:
                best = p[frame.up] if best is None else max(best, p[frame.up])
        half_width *= 1.5
    if best is None: sys.exit(f'no top at {at}')
    return best


class Builder:
    """New vertices and triangles, rigid on the body (first person) or plain (third person)."""

    def __init__(self, skinned):
        self.skinned, self.verts, self.tris = skinned, [], []

    def vert(self, pos, normal, uv):
        v = {'pos': tuple(pos), 'uv': uv, 'normal': normalise(normal), 'argb': (255, 200, 200, 200)}
        if self.skinned:
            v.update(bones=(BODY_BONE, BODY_BONE, BODY_BONE), weights=(1.0, 0.0, 0.0), bone_count=3)
        self.verts.append(v)
        return len(self.verts) - 1

    def tri(self, a, b, c, outward):
        """A triangle facing `outward`. The game's triangles are clockwise seen from the front,
        so the cross product (b - a) x (c - a) of a front-facing one points AWAY from the viewer."""
        pa, pb, pc = (self.verts[i]['pos'] for i in (a, b, c))
        e1 = [pb[k] - pa[k] for k in range(3)]
        e2 = [pc[k] - pa[k] for k in range(3)]
        n = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
        if sum(n[k] * outward[k] for k in range(3)) > 0:  # counter-clockwise from outside: flip
            b, c = c, b
        self.tris.append((a, b, c))


def add_ring(bld, frame, at, centre, half, tube, around=32, sides=10):
    """An elliptic ring around the gun's axis at `at`: semi-axes `half` (up, across), a round
    tube of radius `tube`."""
    cu, ca = centre
    ru, ra = half
    grid = []
    for i in range(around):
        t = 2 * math.pi * i / around
        eu, ea = cu + ru * math.sin(t), ca + ra * math.cos(t)
        nu, na = normalise((ra * math.sin(t), ru * math.cos(t)))  # the ellipse's outward normal
        row = []
        for j in range(sides):
            p = 2 * math.pi * j / sides
            # the tube: out from the ellipse (nu, na) and along the gun
            du, da, dl = nu * math.cos(p) * tube, na * math.cos(p) * tube, math.sin(p) * tube
            pos = frame.point(at + dl, eu + du, ea + da)
            nrm = frame.point(math.sin(p), nu * math.cos(p), na * math.cos(p))
            row.append(bld.vert(pos, nrm, shell_uv()))
        grid.append(row)
    for i in range(around):
        for j in range(sides):
            a, b = grid[i][j], grid[(i + 1) % around][j]
            c, d = grid[(i + 1) % around][(j + 1) % sides], grid[i][(j + 1) % sides]
            out = bld.verts[a]['normal']
            bld.tri(a, b, c, out)
            bld.tri(a, c, d, out)


def add_chevron(bld, frame, at, base_up, centre_across, size, point_forward):
    """A chevron (a V seen from above) standing on the back: its tip `at` along the gun,
    pointing forward or back, `size` = (width, depth, thickness, height)."""
    w, dep, th, ht = size
    s = 1 if point_forward else -1  # the tip's side, along "forward"
    fwd = frame.forward * s
    # The outline seen from above, as (along, across) pairs, going round the V.
    outline = [(at, 0.0), (at - fwd * dep, w / 2), (at - fwd * (dep + th), w / 2 - th * 0.4),
               (at - fwd * th, 0.0),
               (at - fwd * (dep + th), -(w / 2 - th * 0.4)), (at - fwd * dep, -w / 2)]
    bottom, top = base_up - 0.25 * frame.scale, base_up + ht
    n = len(outline)
    # The top: two quads (the V's arms), lit from above.
    def cap(level, up_sign):
        ids = [bld.vert(frame.point(a, level, centre_across + c), frame.point(0, up_sign, 0), shell_uv())
               for a, c in outline]
        normal = frame.point(0, up_sign, 0)
        for quad in ((0, 1, 2, 3), (0, 3, 4, 5)):
            a, b, c, d = (ids[q] for q in quad)
            bld.tri(a, b, c, normal)
            bld.tri(a, c, d, normal)
    cap(top, 1)
    cap(bottom, -1)
    # The sides: one quad per outline edge, facing out of the outline.
    cx = sum(a for a, _ in outline) / n
    for i in range(n):
        (a0, c0), (a1, c1) = outline[i], outline[(i + 1) % n]
        mid_a, mid_c = (a0 + a1) / 2, (c0 + c1) / 2
        ea, ec = a1 - a0, c1 - c0
        na, nc = ec, -ea  # perpendicular to the edge, then turned to face outwards
        if (mid_a - cx) * na + mid_c * nc < 0: na, nc = -na, -nc
        nrm = frame.point(na, 0, nc)
        ids = [bld.vert(frame.point(a, u, centre_across + c), nrm, shell_uv())
               for (a, c, u) in ((a0, c0, bottom), (a1, c1, bottom), (a1, c1, top), (a0, c0, top))]
        bld.tri(ids[0], ids[1], ids[2], nrm)
        bld.tri(ids[0], ids[2], ids[3], nrm)


def rebuild(mesh, frame, slot_a, slot_b, extra):
    """Splits every sub-mesh by side (A / B atlas) and adds the new parts: `extra` = {'A':
    Builder, 'B': Builder}, each a sub-mesh of its own in group 0 with that side's atlas.
    Groups keep their numbers (the N64 file links them by number)."""
    verts, idx = mesh['verts'], mesh['indices']
    # The gun's middle, across: from the body's vertices.
    acr = [v['pos'][frame.across] for v in verts if not mesh['skinned'] or main_bone(v) == BODY_BONE]
    middle = (max(acr) + min(acr)) / 2
    new_subs, new_idx, new_groups = [], [], []
    for gi, (first, count, bone) in enumerate(mesh['groups']):
        g_first = len(new_subs)
        for s in mesh['subs'][first:first + count]:
            sides = {'A': [], 'B': []}
            for t in range(s['first'], s['first'] + s['count']):
                tri = idx[t * 3:t * 3 + 3]
                c = sum(verts[i]['pos'][frame.across] for i in tri) / 3
                sides['A' if c >= middle else 'B'].append(tri)
            for side, slot in (('A', slot_a), ('B', slot_b)):
                if not sides[side]: continue
                new_subs.append({'first': len(new_idx) // 3, 'count': len(sides[side]), 'env_map': s['env_map'],
                                 'env': s['env'], 'texture': (s['texture'] & 0x8000) | slot})
                for tri in sides[side]: new_idx.extend(tri)
        if gi == 0:  # the rings and chevrons
            for side, slot in (('A', slot_a), ('B', slot_b)):
                bld = extra[side]
                if not bld.tris: continue
                base = len(verts)
                verts.extend(bld.verts)
                new_subs.append({'first': len(new_idx) // 3, 'count': len(bld.tris), 'env_map': 0, 'env': 0,
                                 'texture': slot})
                for tri in bld.tris: new_idx.extend(i + base for i in tri)
        new_groups.append((g_first, len(new_subs) - g_first, bone))
    mesh['subs'], mesh['indices'], mesh['groups'] = new_subs, new_idx, new_groups
    if len(verts) > 0xFFFF: sys.exit(f'{len(verts)} vertices: the limit is 65535')


def edit(mesh, frame, horn, slot_a, slot_b, label):
    stretched = stretch_horn(mesh, frame, horn)
    tip = frame.horn_cut + frame.forward * 15.0 * frame.scale * horn  # the front's new tip, along the gun
    extra = {'A': Builder(mesh['skinned']), 'B': Builder(mesh['skinned'])}  # cyan parts, magenta parts
    # Two rings around the front, at 40% and 75% of its length: cyan behind, magenta in front.
    for frac, side in ((0.40, 'A'), (0.75, 'B')):
        at = frame.horn_cut + (tip - frame.horn_cut) * frac
        # Measured over a wide slice: the shell bulges, and a ring sized from a thin slice
        # sat buried in it (test swap-skin).
        cu, ca, hu, ha = cross_section(mesh, frame, at, 1.5 * frame.scale)
        margin = 0.6 * frame.scale
        add_ring(extra[side], frame, at, (cu, ca), (hu + margin, ha + margin), 0.7 * frame.scale)
    # Two chevrons on the back, behind the front: the front one points forward (cyan), the back
    # one points back (magenta).
    _, centre_across, _, _ = cross_section(mesh, frame, frame.horn_cut - frame.forward * 8 * frame.scale, 0.6 * frame.scale)
    size = (3.4 * frame.scale, 2.2 * frame.scale, 0.9 * frame.scale, 1.4 * frame.scale)
    for back, forward, side in ((4.0, True, 'A'), (16.0, False, 'B')):
        at = frame.horn_cut - frame.forward * back * frame.scale
        base_up = top_at(mesh, frame, at, centre_across, 0.8 * frame.scale)
        add_chevron(extra[side], frame, at, base_up, centre_across, size, forward)
    rebuild(mesh, frame, slot_a, slot_b, extra)
    added_v = sum(len(b.verts) for b in extra.values())
    added_t = sum(len(b.tris) for b in extra.values())
    print(f'{label}: front x{horn} ({stretched} vertices), +{added_v} vertices / {added_t} triangles '
          f'(2 rings, 2 chevrons), {len(mesh["subs"])} sub-meshes')


def main():
    a = sys.argv[1:]
    out = a[0]
    opt = lambda name, default=None: a[a.index(name) + 1] if name in a else default
    data_dir = opt('--data', os.path.join(HERE, '..', '..', 'game', 'DataFiles'))
    horn = float(opt('--horn', '1.35'))
    files, tex, png, game = (os.path.join(out, x) for x in ('files', 'tex', 'png', 'game'))
    for f in (files, tex, png, game): os.makedirs(f, exist_ok=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    if not os.path.exists(unpack): sys.exit(f'{unpack} is missing: run tools/models/pdunpack/build.bat first')
    raw = os.path.join(data_dir, 'Textures.raw')

    # 1-2: the game's files, the atlases recoloured
    run(unpack, 'pack', os.path.join(data_dir, 'PackedSegFile'), f'{FP_N64:X},{FP_MESH:X},{TP_N64:X},{TP_MESH:X}', files)
    textures = f'{FP_TEX:X},{TP_TEX:X}'
    run(unpack, 'tex', raw, textures, tex)
    py('textures.py', raw, tex, png, textures)
    for texture, prefix in ((FP_TEX, 'fp'), (TP_TEX, 'tp')):
        for side in 'AB':
            swap_atlas(os.path.join(png, f'tex_{texture:04X}.png'), os.path.join(png, f'swap_{prefix}_{side}.png'), side)

    # 3: the meshes
    f = lambda n: os.path.join(files, f'file_{n:04X}.bin')
    fp = xf.read_mesh(open(f(FP_MESH), 'rb').read())
    edit(fp, FP, horn, SLOT_FP_A, SLOT_FP_B, 'first person')
    open(os.path.join(game, f'file_{NEW_FP_MESH:04X}.bin'), 'wb').write(xf.write_mesh(fp))
    tp = xf.read_mesh(open(f(TP_MESH), 'rb').read())
    edit(tp, TP, horn, SLOT_TP_A, SLOT_TP_B, 'third person')
    open(os.path.join(game, f'file_{NEW_TP_MESH:04X}.bin'), 'wb').write(xf.write_mesh(tp))

    # 4: the N64 files, linking the new meshes
    for n64, new_n64, mesh, new_mesh in ((FP_N64, NEW_FP_N64, FP_MESH, NEW_FP_MESH), (TP_N64, NEW_TP_N64, TP_MESH, NEW_TP_MESH)):
        data, changed = relink_n64(open(f(n64), 'rb').read(), new_mesh, mesh)
        open(os.path.join(game, f'file_{new_n64:04X}.bin'), 'wb').write(data)
        print(f'N64 file 0x{new_n64:04X} (from 0x{n64:04X}): {changed} links 0x{mesh:04X} -> 0x{new_mesh:04X}')

    # 5: texture slots
    for slot, donor, image in ((SLOT_FP_A, FP_TEX, 'swap_fp_A.png'), (SLOT_FP_B, FP_TEX, 'swap_fp_B.png'),
                               (SLOT_TP_A, TP_TEX, 'swap_tp_A.png'), (SLOT_TP_B, TP_TEX, 'swap_tp_B.png')):
        py('texpack.py', raw, f'{slot:X}', os.path.join(png, image), '--slot', f'{donor:X}',
           '-o', os.path.join(game, f'tex_{slot:04X}.bin'))

    if '--install' in a:
        override = opt('--install')
        os.makedirs(override, exist_ok=True)
        for name in sorted(os.listdir(game)):
            shutil.copy(os.path.join(game, name), os.path.join(override, name))
            print('installed', os.path.join(override, name))


if __name__ == '__main__':
    main()
