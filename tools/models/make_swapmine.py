# The Swap Mine's own model, the "swap puck": the remote mine repainted and given two new parts.
#   - Its round face is split down the middle, cyan on one half and magenta on the other, with two
#     opposed chevrons ("> o <": one in each half, in the other half's colour, pointing at each
#     other across the lens: the swap) and a glowing white-cyan lens in the middle.
#   - Its blue rim becomes gunmetal, with its hazard stripes cyan on the cyan side and magenta on
#     the other; its yellow spike legs magenta; the dome a bright white-cyan.
#   - New geometry: a raised ring around the lens, and two emitter prongs standing on the rim at
#     opposite sides (a cyan one on the cyan side, a magenta one on the magenta side).
#   - The detonator in the left hand (the same first-person file) gets the gunmetal body and cyan
#     buttons.
# docs/research/custom-weapons.md, "Swap Mine".
#
#   python -I make_swapmine.py <work dir> --install <override folder> [--install <another> ...]
#                              [--data <DataFiles folder>]
#
# What it does (every file comes from the game's data, so each PC makes its own):
#   1. pdunpack: the remote mine's first-person file 0x393 (the mine in group 0, the detonator in
#      group 1, both in mesh 0xA26), its thrown/pickup model file 0x368 (model 0x115, mesh 0x858),
#      and their atlases 0x15A0 (first person) and 0xFC7 (third person; the same layout).
#   2. Each atlas is repainted (`paint_atlas`), with three solid spots (cyan, magenta, white-cyan)
#      in texels no triangle uses, for the new parts.
#   3. The meshes: every sub-mesh takes the new atlas's slot; the ring and the prongs go in one
#      new sub-mesh in group 0 (the mine; first person: rigid on its bone 33).
#      First person 0xA26 -> 0x288, third person 0x858 -> 0x28A.
#   4. Copies of the N64 files that link the new meshes (glb2xbla.relink_n64): first person
#      0x393 -> 0x287, thrown/pickup 0x368 -> 0x289.
#   5. texpack.py --slot: texture slots 0xD0D (like 0x15A0) and 0xD0F (like 0xFC7), with mips.
# src/pd_custom_weapons.h gives the Swap Mine these files (0x287; model 0x111 = file 0x289, also
# the thrown mine's model: pd_swap.h InstallModel). The ids and slots are the ones the swap gun's
# model used (tools/debug-bank/swap-gun/make_swapgun.py); its slots 0xD0E and 0xD10 are no longer
# needed and --install removes them.
#
# Coordinates (mesh units): the mine's face looks up (+y) in both meshes; first person is about
# 1/15 of third person's size.
import colorsys, math, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from recolour import read_png, write_png  # noqa: E402

FP_N64, FP_MESH, TP_N64, TP_MESH = 0x393, 0xA26, 0x368, 0x858
NEW_FP_N64, NEW_FP_MESH, NEW_TP_N64, NEW_TP_MESH = 0x287, 0x288, 0x289, 0x28A
FP_TEX, TP_TEX = 0x15A0, 0xFC7
SLOT_FP, SLOT_TP = 0xD0D, 0xD0F
STALE_SLOTS = (0xD0E, 0xD10)  # the swap gun's second atlases

MINE_BONE = 33  # first person: the mine (group 0's bone)

CYAN = (0.20, 0.88, 1.00)
MAGENTA = (1.00, 0.22, 0.86)
LENS = (0.85, 1.00, 1.00)
GUNMETAL = (0.42, 0.46, 0.52)

# The round face in the atlas (PNG pixels, 512 x 512): its centre and radii. Measured from the
# texture: the blue segmented ring and the wires inside it end at FACE_R, the navy rim with the
# hazard stripes at RIM_R; the wires (where the dome sits) are inside LENS_R.
FACE_C = (125.0, 379.0)
FACE_R, RIM_R, LENS_R = 93.0, 122.0, 40.0
DOME_C, DOME_R = (176.0, 190.0), 18.0  # the small blue ball: the dome's texture
NUT_C, NUT_R = (28.0, 266.0), 26.0     # the grey hex nut on top of the dome


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def py(script, *args):
    run(sys.executable, '-I', os.path.join(HERE, script), *args)


def normalise(n):
    l = math.sqrt(sum(c * c for c in n))
    return tuple(c / l for c in n) if l > 1e-9 else n


# ---- 2. The atlas -------------------------------------------------------------------------

def used_texels(meshes, size):
    """A size x size mask of the texels the meshes' triangles cover (plus a margin): the spots
    for the new parts go where it is False."""
    used = bytearray(size * size)
    for m in meshes:
        idx, verts = m['indices'], m['verts']
        for t in range(len(idx) // 3):
            pts = [(verts[i]['uv'][0] * size, (1 - verts[i]['uv'][1]) * size) for i in idx[t * 3:t * 3 + 3]]
            x0, x1 = int(min(p[0] for p in pts)) - 3, int(max(p[0] for p in pts)) + 3
            y0, y1 = int(min(p[1] for p in pts)) - 3, int(max(p[1] for p in pts)) + 3
            for y in range(max(0, y0), min(size, y1 + 1)):  # the bounding box: coarse, on the safe side
                used[y * size + max(0, x0):y * size + min(size, x1 + 1)] = b'\x01' * (min(size, x1 + 1) - max(0, x0))
    return used


def find_spots(used, size, count, block=16):
    """`count` free block x block squares (top-left corners), apart from each other."""
    spots = []
    for y in range(0, size - block, block):
        for x in range(0, size - block, block):
            if all(not any(used[(y + j) * size + x:(y + j) * size + x + block]) for j in range(block)):
                spots.append((x, y))
                if len(spots) == count: return spots
    sys.exit(f'only {len(spots)} free {block}x{block} spots in the atlas')


def in_chevron(px, py, cx, cy, size, pointing):
    """A chevron (">" if pointing = +1, "<" if -1) centred at (cx, cy): two arms meeting at
    the tip. True inside it."""
    dx, dy = (px - cx) * pointing, abs(py - cy)
    # the V: the band between two parallel lines at 45 degrees, cut off at half the size
    if dy > size / 2: return False
    d = dx + dy - size / 4   # distance from the arms' centre line (along x)
    return -size / 5 <= d <= size / 5


def paint_atlas(src, dst, spots):
    w, h, px = read_png(src)
    sx, sy = w / 512, h / 512
    out = bytearray(px)
    fcx, fcy = FACE_C[0] * sx, FACE_C[1] * sy
    for y in range(h):
        for x in range(w):
            i = (y * w + x) * 4
            r, g, b = px[i] / 255, px[i + 1] / 255, px[i + 2] / 255
            hh, s, v = colorsys.rgb_to_hsv(r, g, b)
            deg = hh * 360
            lum = 0.3 * r + 0.59 * g + 0.11 * b
            dist = math.hypot((x - fcx) / sx, (y - fcy) / sy)
            left = x < fcx
            new = None
            if dist < LENS_R:
                # the lens: glowing white-cyan, the wires' shading kept faintly
                k = 0.75 + 0.35 * lum
                new = tuple(min(1.0, c * k) for c in LENS)
            elif dist < FACE_R:
                half, other = (CYAN, MAGENTA) if left else (MAGENTA, CYAN)
                # the chevrons: "> o <", each in the other half's colour, with a dark edge
                ccx = fcx + (-1 if left else 1) * 66 * sx
                pointing = 1 if left else -1
                inside = in_chevron(x / sx, y / sy, ccx / sx, fcy / sy, 44, pointing)
                edge = in_chevron(x / sx, y / sy, ccx / sx, fcy / sy, 52, pointing) and not inside
                if inside:
                    new = tuple(min(1.0, c * 1.1) for c in other)
                elif edge:
                    new = (0.05, 0.05, 0.08)
                else:
                    k = 0.30 + 0.95 * lum  # the panel shading, in the half's colour
                    new = tuple(min(1.0, c * k) for c in half)
            elif dist < RIM_R:
                if 30 <= deg <= 75 and s > 0.35:  # the hazard stripes' yellow
                    new = tuple(c * (0.4 + 0.7 * v) for c in (CYAN if left else MAGENTA))
                else:
                    new = tuple(c * (0.35 + 1.1 * lum) for c in GUNMETAL)
            elif math.hypot((x - DOME_C[0] * sx) / sx, (y - DOME_C[1] * sy) / sy) < DOME_R:
                new = tuple(min(1.0, c * (0.7 + 0.5 * lum)) for c in LENS)  # the dome
            elif math.hypot((x - NUT_C[0] * sx) / sx, (y - NUT_C[1] * sy) / sy) < NUT_R:
                new = tuple(min(1.0, c * (0.45 + 0.7 * lum)) for c in (0.55, 0.95, 1.0))  # the nut: lit cyan
            elif 30 <= deg <= 75 and s > 0.35 and v > 0.25:                 # yellow: magenta
                new = tuple(c * (0.25 + 0.85 * v) for c in MAGENTA)
            elif (deg <= 15 or deg >= 340) and s > 0.45 and v > 0.2:        # red lights: cyan
                new = tuple(min(1.0, c * (0.4 + 0.9 * v)) for c in CYAN)
            elif 195 <= deg <= 255 and s > 0.25:                            # navy: gunmetal
                new = tuple(c * (0.35 + 1.1 * lum) for c in GUNMETAL)
            if new:
                out[i], out[i + 1], out[i + 2] = (int(max(0.0, min(1.0, c)) * 255 + 0.5) for c in new)
    for (x0, y0), colour in zip(spots, (CYAN, MAGENTA, LENS)):
        for y in range(int(y0 * sy), int((y0 + 16) * sy)):
            for x in range(int(x0 * sx), int((x0 + 16) * sx)):
                i = (y * w + x) * 4
                out[i], out[i + 1], out[i + 2] = (int(c * 255 + 0.5) for c in colour)
    write_png(dst, w, h, bytes(out))


def spot_uv(spot):
    """A new part's texture coordinate (every vertex the same: a solid colour, sampled from the
    full-size texture; make_swapgun.py's finding), the spot's centre. The game reads v upwards:
    PNG row = (1 - v) x height."""
    return ((spot[0] + 8) / 512, 1 - (spot[1] + 8) / 512)


# ---- 3. The meshes ------------------------------------------------------------------------

def group_verts(mesh, g):
    first, count, _ = mesh['groups'][g]
    vs = set()
    for s in mesh['subs'][first:first + count]:
        for t in range(s['first'], s['first'] + s['count']):
            vs.update(mesh['indices'][t * 3:t * 3 + 3])
    return vs


def measure_face(mesh):
    """The face (from the vertices textured inside the atlas's face circle): its centre on the
    up axis' plane, its level (y), its radius, and which way (+1 or -1 along x or z) the
    atlas's cyan half lies."""
    vs = group_verts(mesh, 0)
    face = []
    for i in vs:
        u, v = mesh['verts'][i]['uv']
        px, py = u * 512, (1 - v) * 512
        if math.hypot(px - FACE_C[0], py - FACE_C[1]) < FACE_R:
            face.append(i)
    ps = [mesh['verts'][i]['pos'] for i in face]
    top = max(p[1] for p in ps)
    # the face itself: the face-textured vertices near the top (not the rim's sides)
    flat = [p for p in ps if p[1] > top - 0.25 * (top - min(p[1] for p in ps))] or ps
    # the centre: under the dome, the mine's highest point (its legs point down)
    dome = max((mesh['verts'][i]['pos'] for i in vs), key=lambda p: p[1])
    cx, cz = dome[0], dome[2]
    level = sum(p[1] for p in flat) / len(flat)
    radius = max(math.hypot(p[0] - cx, p[2] - cz) for p in flat)
    # the cyan half is the atlas's left (u below the face centre): which world axis follows u?
    best = None
    for axis in (0, 2):
        c = (cx, None, cz)[axis]
        cor = sum((mesh['verts'][i]['uv'][0] * 512 - FACE_C[0]) * (mesh['verts'][i]['pos'][axis] - c) for i in face)
        if best is None or abs(cor) > abs(best[1]): best = (axis, cor)
    axis, cor = best
    cyan_side = -1 if cor > 0 else 1  # u grows with +axis: the cyan (low u) half is on -axis
    return (cx, level, cz), radius, axis, cyan_side


class Builder:
    """New vertices and triangles: rigid on the mine's bone (first person) or plain."""

    def __init__(self, skinned):
        self.skinned, self.verts, self.tris = skinned, [], []

    def vert(self, pos, normal, uv):
        v = {'pos': tuple(pos), 'uv': uv, 'normal': normalise(normal), 'argb': (255, 200, 200, 200)}
        if self.skinned:
            v.update(bones=(MINE_BONE, MINE_BONE, MINE_BONE), weights=(1.0, 0.0, 0.0), bone_count=3)
        self.verts.append(v)
        return len(self.verts) - 1

    def tri(self, a, b, c, outward):
        """A triangle facing `outward`. The game's triangles are clockwise seen from the front,
        so the cross product (b - a) x (c - a) of a front-facing one points AWAY from the viewer."""
        pa, pb, pc = (self.verts[i]['pos'] for i in (a, b, c))
        e1 = [pb[k] - pa[k] for k in range(3)]
        e2 = [pc[k] - pa[k] for k in range(3)]
        n = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
        if sum(n[k] * outward[k] for k in range(3)) > 0:
            b, c = c, b
        self.tris.append((a, b, c))


def add_ring(bld, centre, radius, tube, uv, around=32, sides=8):
    """A flat torus lying on the face (its axis up), around the lens."""
    cx, cy, cz = centre
    grid = []
    for i in range(around):
        t = 2 * math.pi * i / around
        ox, oz = math.cos(t), math.sin(t)
        row = []
        for j in range(sides):
            p = 2 * math.pi * j / sides
            out, up = math.cos(p), math.sin(p)
            pos = (cx + ox * (radius + out * tube), cy + up * tube, cz + oz * (radius + out * tube))
            row.append(bld.vert(pos, (ox * out, up, oz * out), uv))
        grid.append(row)
    for i in range(around):
        for j in range(sides):
            a, b = grid[i][j], grid[(i + 1) % around][j]
            c, d = grid[(i + 1) % around][(j + 1) % sides], grid[i][(j + 1) % sides]
            out = bld.verts[a]['normal']
            bld.tri(a, b, c, out)
            bld.tri(a, c, d, out)


def add_prong(bld, base, width, height, uv, tip_uv):
    """An emitter prong: a square post standing on the face, with a small pyramid tip in
    `tip_uv`'s colour (the glowing end)."""
    bx, by, bz = base
    hw = width / 2
    corners = [(bx - hw, bz - hw), (bx + hw, bz - hw), (bx + hw, bz + hw), (bx - hw, bz + hw)]
    top = by + height
    for k in range(4):  # the sides
        (x0, z0), (x1, z1) = corners[k], corners[(k + 1) % 4]
        nrm = normalise(((x0 + x1) / 2 - bx, 0.0, (z0 + z1) / 2 - bz))
        ids = [bld.vert(p, nrm, uv) for p in ((x0, by, z0), (x1, by, z1), (x1, top, z1), (x0, top, z0))]
        bld.tri(ids[0], ids[1], ids[2], nrm)
        bld.tri(ids[0], ids[2], ids[3], nrm)
    apex = (bx, top + width * 0.9, bz)
    for k in range(4):  # the tip
        (x0, z0), (x1, z1) = corners[k], corners[(k + 1) % 4]
        nrm = normalise(((x0 + x1) / 2 - bx, width * 0.5, (z0 + z1) / 2 - bz))
        ids = [bld.vert(p, nrm, tip_uv) for p in ((x0, top, z0), (x1, top, z1), apex)]
        bld.tri(ids[0], ids[1], ids[2], nrm)


def edit(mesh, slot, spots, label):
    (cx, level, cz), radius, axis, cyan_side = measure_face(mesh)
    bld = Builder(mesh['skinned'])
    cyan_uv, magenta_uv, lens_uv = (spot_uv(s) for s in spots)
    # The ring around the lens (the lens is LENS_R / FACE_R of the face's radius).
    add_ring(bld, (cx, level + radius * 0.03, cz), radius * 0.50, radius * 0.06, lens_uv)
    # The prongs on the gunmetal rim (outside the face's radius), on the axis the split runs
    # across: cyan on the cyan side.
    for side, uv in ((cyan_side, cyan_uv), (-cyan_side, magenta_uv)):
        p = [cx, level, cz]
        p[axis] += side * radius * 1.15
        add_prong(bld, tuple(p), radius * 0.13, radius * 0.42, uv, lens_uv)
    # Every sub-mesh takes the new atlas; the new parts get one sub-mesh of their own, last in
    # group 0 (the sub-meshes of the groups after it move up by one).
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
    print(f'{label}: face centre ({cx:.2f}, {level:.2f}, {cz:.2f}) radius {radius:.2f}, split across '
          f'{"xz"[axis // 2]} (cyan at {cyan_side:+d}); +{len(bld.verts)} vertices / {len(bld.tris)} triangles '
          f'(ring, 2 prongs)')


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
    run(unpack, 'pack', os.path.join(data_dir, 'PackedSegFile'), f'{FP_N64:X},{FP_MESH:X},{TP_N64:X},{TP_MESH:X}', files)
    textures = f'{FP_TEX:X},{TP_TEX:X}'
    run(unpack, 'tex', raw, textures, tex)
    py('textures.py', raw, tex, png, textures)
    f = lambda n: os.path.join(files, f'file_{n:04X}.bin')
    fp = xf.read_mesh(open(f(FP_MESH), 'rb').read())
    tp = xf.read_mesh(open(f(TP_MESH), 'rb').read())

    # 2: the atlases, with the new parts' spots where no triangle of either mesh reaches
    spots = find_spots(used_texels([fp, tp], 512), 512, 3)
    print('spots (cyan, magenta, lens):', spots)
    for texture, name in ((FP_TEX, 'mine_fp.png'), (TP_TEX, 'mine_tp.png')):
        paint_atlas(os.path.join(png, f'tex_{texture:04X}.png'), os.path.join(png, name), spots)

    # 3: the meshes
    edit(fp, SLOT_FP, spots, 'first person')
    open(os.path.join(game, f'file_{NEW_FP_MESH:04X}.bin'), 'wb').write(xf.write_mesh(fp))
    edit(tp, SLOT_TP, spots, 'thrown/pickup')
    open(os.path.join(game, f'file_{NEW_TP_MESH:04X}.bin'), 'wb').write(xf.write_mesh(tp))

    # 4: the N64 files, linking the new meshes
    for n64, new_n64, mesh, new_mesh in ((FP_N64, NEW_FP_N64, FP_MESH, NEW_FP_MESH), (TP_N64, NEW_TP_N64, TP_MESH, NEW_TP_MESH)):
        data, changed = relink_n64(open(f(n64), 'rb').read(), new_mesh, mesh)
        open(os.path.join(game, f'file_{new_n64:04X}.bin'), 'wb').write(data)
        print(f'N64 file 0x{new_n64:04X} (from 0x{n64:04X}): {changed} links 0x{mesh:04X} -> 0x{new_mesh:04X}')

    # 5: texture slots
    for slot, donor, image in ((SLOT_FP, FP_TEX, 'mine_fp.png'), (SLOT_TP, TP_TEX, 'mine_tp.png')):
        py('texpack.py', raw, f'{slot:X}', os.path.join(png, image), '--slot', f'{donor:X}',
           '-o', os.path.join(game, f'tex_{slot:04X}.bin'))

    for override in installs:
        os.makedirs(override, exist_ok=True)
        for name in sorted(os.listdir(game)):
            shutil.copy(os.path.join(game, name), os.path.join(override, name))
        for slot in STALE_SLOTS:
            for ext in ('bin', 'hdr'):
                stale = os.path.join(override, f'tex_{slot:04X}.{ext}')
                if os.path.exists(stale): os.remove(stale)
        print('installed in', override)


if __name__ == '__main__':
    main()
