# The sniper's own model (pd_sniper.h, weapon 0x42): the vanilla Sniper Rifle in arctic white with
# graphite details and amber accents, a longer barrel with a muzzle brake, and a wider scope.
# docs/research/custom-weapons.md, "Sniper"; the method is the Chameleon's and the Swap Mine's
# (make_chameleon.py, make_swapmine.py): the edits are done in Python, straight on the XBLA meshes.
#
#   python -I make_sniper.py <work dir> --install <override folder> [--install <another> ...]
#                            [--data <DataFiles folder>] [--barrel 1.3] [--scope 1.1] [--shine 20]
#
# What it does (every file comes from the game's data, so each PC makes its own):
#   1. pdunpack: the Sniper Rifle's high-detail first-person file 0x38C and its mesh 0xA32, its
#      third-person/pickup file 0x35F (model 0x10C) and its mesh 0x85E, and their atlases 0x15D9
#      (first person) and 0xFE3 (third person; the same layout).
#   2. Each atlas is recoloured (`paint`): the dark body becomes arctic white (its darkest lines
#      stay grey, so the panels still read), the brushed-silver parts and the brown pad graphite,
#      the scope lens (a disc in the atlas) a smooth amber glass; and two solid spots (graphite, amber) go in texels no triangle
#      uses, for the new parts.
#   3. The meshes:
#        - the barrel is made longer: the vertices in front of the handguard (first person: body
#          bone 33, z > 38; third person: x < -500, the gun along -x) move --barrel times as far
#          from there;
#        - a muzzle brake, a new part turned around the barrel's new end (BRAKE_PROFILE): a
#          collar with an amber band, two vents between baffles, a chamfered front and a bore,
#          in the barrel's own texture darkened to graphite;
#        - the scope is made wider: its vertices move --scope times as far from its axis;
#        - every sub-mesh takes the new atlas's slot, and its reflection is lowered to --shine
#          (white washes out to silver under a strong one, as the Chameleon's scales did).
#      First person 0xA32 -> 0x28C, third person 0x85E -> 0x28E.
#   4. Copies of the N64 files that link the new meshes (glb2xbla.relink_n64): first person
#      0x38C -> 0x28B (with the muzzle position node, part 50, moved to the longer barrel's end),
#      third person 0x35F -> 0x28D.
#   5. texpack.py --slot: texture slots 0xD11 (first person, like 0x15D9) and 0xD12 (third
#      person, like 0xFE3), with mips.
# src/pd_custom_weapons.h gives the sniper these files (0x28B; model 0x19F = file 0x28D).
import colorsys, math, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from make_slowgun import move_part_node  # noqa: E402
from make_swapmine import Builder, find_spots, used_texels  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

FP_N64, FP_MESH, TP_N64, TP_MESH = 0x38C, 0xA32, 0x35F, 0x85E
NEW_FP_N64, NEW_FP_MESH, NEW_TP_N64, NEW_TP_MESH = 0x28B, 0x28C, 0x28D, 0x28E
FP_TEX, TP_TEX = 0x15D9, 0xFE3
SLOT_FP, SLOT_TP = 0xD11, 0xD12
MUZZLE_PART = 50     # MODELPART_GUN_MUZZLEPOS
FP_N64_SCALE = 10.0  # N64 model units per XBLA mesh unit (first person)

# First person (mesh units; the gun points along +z, y up). The body is bone 33; the rounds in
# the magazine are bones 36-39.
FP_BODY_BONE = 33
FP_BARREL_CUT = 38.0                        # the handguard's front: the barrel is in front of it
FP_SCOPE_AXIS = (5.5, 19.5)                 # (x, y): the scope's axis
FP_SCOPE_Y, FP_SCOPE_Z = 14.5, (-27.0, -1.0)  # the scope: above y, between those z
# Third person (one rigid group; the gun points along -x, y = width, z = height).
TP_BARREL_CUT = -500.0
TP_SCOPE_Z, TP_SCOPE_X = 100.0, (-135.0, 215.0)

WHITE = (0.94, 0.97, 1.00)
GRAPHITE = (0.20, 0.21, 0.24)
AMBER = (1.00, 0.62, 0.12)
# The scope lens in the atlas (512ths: centre and radius), measured from the texture: it is
# painted as one smooth amber glass, with a highlight up and to the left.
LENS_C, LENS_R = (471.0, 385.0), 27.0
SPOT = 8  # the solid spots' size, in 512ths of the atlas (the atlas is packed: the Swap Mine's 16 don't fit)


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def py(script, *args):
    run(sys.executable, '-I', os.path.join(HERE, script), *args)


# ---- 2. The atlas -------------------------------------------------------------------------

def recolour(r, g, b):
    """One texel: the dark body white, the bright metal and the brown pad graphite, the teal
    scope lens amber."""
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    if s > 0.2 and v > 0.08 and 140 / 360 <= h <= 230 / 360:
        # the lens: a clean amber glass (its blotchy teal shading would look like rust)
        k = 0.7 + 0.3 * min(1.0, v / 0.5)
        return tuple(c * k for c in AMBER)
    if s > 0.25 and v > 0.08 and h < 50 / 360:  # the brown pad: graphite rubber, its grain kept
        k = 0.6 + 0.8 * min(1.0, v / 0.5)
        return tuple(min(1.0, c * k) for c in GRAPHITE)
    if v >= 0.55:  # brushed silver: graphite, its shading kept
        k = 0.75 + 0.9 * (v - 0.55)
        return tuple(min(1.0, c * k) for c in GRAPHITE)
    k = 0.35 + 0.65 * (v / 0.55) ** 0.6  # the body: white, its dark lines grey
    return tuple(c * k for c in WHITE)


def paint(src, dst, spots):
    w, h, px = read_png(src)
    sx, sy = w / 512, h / 512
    out = bytearray(px)
    lcx, lcy, lr = LENS_C[0] * sx, LENS_C[1] * sy, LENS_R * sx
    for i in range(0, len(out), 4):
        x, y = (i // 4) % w, (i // 4) // w
        d = math.hypot(x - lcx, y - lcy) / lr
        if d < 1.0:
            glint = max(0.0, 1.0 - math.hypot(x - (lcx - lr * 0.35), y - (lcy - lr * 0.35)) / (lr * 0.3))
            k = 0.55 + 0.45 * (1.0 - d)
            out[i], out[i + 1], out[i + 2] = (int(min(1.0, c * k + glint * 0.6) * 255 + 0.5) for c in AMBER)
            continue
        r, g, b = (out[i + k] / 255 for k in range(3))
        out[i], out[i + 1], out[i + 2] = (int(c * 255 + 0.5) for c in recolour(r, g, b))
    for (x0, y0), colour in zip(spots, (GRAPHITE, AMBER)):
        for y in range(int(y0 * sy), int((y0 + SPOT) * sy)):
            for x in range(int(x0 * sx), int((x0 + SPOT) * sx)):
                i = (y * w + x) * 4
                out[i], out[i + 1], out[i + 2] = (int(c * 255 + 0.5) for c in colour)
    write_png(dst, w, h, bytes(out))


def spot_uv(spot):
    """A new part's texture coordinate (every vertex the same: a solid colour), the spot's centre.
    The game reads v upwards: PNG row = (1 - v) x height."""
    return ((spot[0] + SPOT / 2) / 512, 1 - (spot[1] + SPOT / 2) / 512)


# ---- 3. The meshes ------------------------------------------------------------------------

def add_parts(mesh, bld, slot, label):
    """The new parts' triangles go in one new sub-mesh, last in group 0 (the body); the
    sub-meshes of the groups after it move up by one."""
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
    print(f'{label}: +{len(bld.verts)} vertices / {len(bld.tris)} triangles (muzzle brake)')


# The muzzle brake is turned like on a lathe: a profile of (position along the barrel, radius)
# points, each in barrel radii from the barrel's end, swept around the barrel's axis in
# BRAKE_SIDES steps. Each piece between two points has a look:
#   'body'  - the barrel's own texture (a strip of the atlas the barrel wraps around itself,
#             BARREL_U along it and BARREL_V around), darkened to graphite by the vertex colour
#             (the game multiplies the texture by it: the meshes' own vertices carry baked
#             greys), so it keeps the metal's detail instead of a flat colour;
#   'slot'  - a vent between two baffles, the graphite spot, darker still;
#   'amber' - the amber spot: a thin band at the back, like the lens.
BRAKE_SIDES = 16                 # the barrel's own count of sides
BARREL_U, BARREL_V = (0.70, 0.86), (0.519, 0.686)
BRAKE_PROFILE = [                # from the back (the barrel's surface) round to the bore
    (-2.40, 1.00, 'amber'), (-2.40, 1.18, 'amber'), (-2.25, 1.18, 'body'),     # amber band
    (-2.25, 1.30, 'body'), (-1.55, 1.30, 'body'),                              # collar
    (-1.55, 1.02, 'slot'), (-1.30, 1.02, 'slot'), (-1.30, 1.30, 'body'),       # vent 1
    (-0.85, 1.30, 'body'),                                                     # baffle
    (-0.85, 1.02, 'slot'), (-0.60, 1.02, 'slot'), (-0.60, 1.30, 'body'),       # vent 2
    (0.25, 1.30, 'body'), (0.45, 1.12, 'body'),                                # front, chamfered
    (0.45, 0.50, 'slot'), (0.00, 0.50, 'slot'), (0.00, 0.00, 'slot'),          # the bore
]
TINT = {'body': (255, 92, 96, 106), 'slot': (255, 70, 70, 74), 'amber': (255, 232, 232, 232)}


def brake(bld, axis, end, centre, r, graphite_uv, amber_uv):
    """The muzzle brake around a barrel along `axis` (1-based axis index, negative = the barrel
    points along minus), of radius `r`, whose end is at `end` on that axis; `centre` = the
    barrel's axis on the two other coordinates, in order."""
    k, sign = abs(axis) - 1, (1 if axis > 0 else -1)
    others = [a for a in range(3) if a != k]
    flat = {'slot': graphite_uv, 'amber': amber_uv}

    def point(t, rad, angle):
        p = [0.0, 0.0, 0.0]
        p[k] = end + sign * t * r
        p[others[0]] = centre[0] + rad * r * math.cos(angle)
        p[others[1]] = centre[1] + rad * r * math.sin(angle)
        return p

    for (t0, r0, look), (t1, r1, _) in zip(BRAKE_PROFILE, BRAKE_PROFILE[1:]):
        if (t0, r0) == (t1, r1):
            continue
        # The piece's outward normal in (along, out) terms: the profile turned 90 degrees.
        # Going round the outside back to front, then in at the front and back into the bore,
        # (-dr, dt) always points away from the metal.
        dt, dr = t1 - t0, r1 - r0
        n_along, n_out = -dr, dt
        for i in range(BRAKE_SIDES):
            a0, a1 = (2 * math.pi * j / BRAKE_SIDES for j in (i, i + 1))
            quad = []
            for (t, rad, f), angle in (((t0, r0, 0), a0), ((t1, r1, 1), a0), ((t1, r1, 1), a1), ((t0, r0, 0), a1)):
                n = [0.0, 0.0, 0.0]
                n[k] = sign * n_along
                n[others[0]] = n_out * math.cos(angle)
                n[others[1]] = n_out * math.sin(angle)
                if look == 'body':
                    uv = (BARREL_U[0] + (BARREL_U[1] - BARREL_U[0]) * f,
                          BARREL_V[0] + (BARREL_V[1] - BARREL_V[0]) * angle / (2 * math.pi))
                else:
                    uv = flat[look]
                quad.append(bld.vert(point(t, rad, angle), n, uv))
                bld.verts[-1]['argb'] = TINT[look]
            mid = (a0 + a1) / 2
            out = [0.0, 0.0, 0.0]
            out[k] = sign * n_along
            out[others[0]] = n_out * math.cos(mid)
            out[others[1]] = n_out * math.sin(mid)
            bld.tri(quad[0], quad[1], quad[2], out)
            bld.tri(quad[0], quad[2], quad[3], out)


def tip_radius(points, along, centre, others):
    """The barrel's radius at its end: the farthest of the points from the axis."""
    return max(math.hypot(p[others[0]] - centre[0], p[others[1]] - centre[1]) for p in points)


def edit_fp(mesh, barrel, scope, shine, spots):
    sx, sy = FP_SCOPE_AXIS
    longer = wider = 0
    for v in mesh['verts']:
        x, y, z = v['pos']
        if v['bones'][0] != FP_BODY_BONE:
            continue
        if z > FP_BARREL_CUT:
            z = FP_BARREL_CUT + (z - FP_BARREL_CUT) * barrel
            longer += 1
        elif y > FP_SCOPE_Y and FP_SCOPE_Z[0] < z < FP_SCOPE_Z[1]:
            x, y = sx + (x - sx) * scope, sy + (y - sy) * scope
            wider += 1
        v['pos'] = (x, y, z)
    for s in mesh['subs']: s['env'] = min(s['env'], shine)
    # the barrel's new end and its cross-section (from the barrel's own vertices)
    tip = [v['pos'] for v in mesh['verts'] if v['bones'][0] == FP_BODY_BONE and v['pos'][2] > FP_BARREL_CUT]
    end = max(p[2] for p in tip)
    last = [p for p in tip if p[2] > end - 5.0]  # past the tip's cone, to the silencer's full width
    cx = (min(p[0] for p in last) + max(p[0] for p in last)) / 2
    cy = (min(p[1] for p in last) + max(p[1] for p in last)) / 2
    r = tip_radius(last, 2, (cx, cy), (0, 1))
    bld = Builder(mesh['skinned'])  # rigid on bone 33 (make_swapmine's MINE_BONE is 33 too)
    brake(bld, 3, end, (cx, cy), r, *(spot_uv(s) for s in spots))
    print(f'first person: barrel radius {r:.2f}; {longer} barrel vertices x{barrel} (end z {end:.1f}), {wider} scope vertices x{scope}')
    add_parts(mesh, bld, SLOT_FP, 'first person')
    return end


def edit_tp(mesh, barrel, scope, shine, spots):
    scope_verts = [v for v in mesh['verts']
                   if v['pos'][2] > TP_SCOPE_Z and TP_SCOPE_X[0] < v['pos'][0] < TP_SCOPE_X[1]]
    ys = [v['pos'][1] for v in scope_verts]
    zs = [v['pos'][2] for v in scope_verts]
    ay, az = (min(ys) + max(ys)) / 2, (min(zs) + max(zs)) / 2
    longer = 0
    for v in mesh['verts']:
        x, y, z = v['pos']
        if x < TP_BARREL_CUT:
            x = TP_BARREL_CUT + (x - TP_BARREL_CUT) * barrel
            longer += 1
        v['pos'] = (x, y, z)
    for v in scope_verts:
        x, y, z = v['pos']
        v['pos'] = (x, ay + (y - ay) * scope, az + (z - az) * scope)
    for s in mesh['subs']: s['env'] = min(s['env'], shine)
    tip = [v['pos'] for v in mesh['verts'] if v['pos'][0] < TP_BARREL_CUT]
    end = min(p[0] for p in tip)
    last = [p for p in tip if p[0] < end + 40.0]  # past the tip's cone, to the silencer's full width
    cy = (min(p[1] for p in last) + max(p[1] for p in last)) / 2
    cz = (min(p[2] for p in last) + max(p[2] for p in last)) / 2
    r = tip_radius(last, 0, (cy, cz), (1, 2))
    bld = Builder(False)
    brake(bld, -1, end, (cy, cz), r, *(spot_uv(s) for s in spots))
    print(f'third person: barrel radius {r:.2f}; {longer} barrel vertices x{barrel} (end x {end:.1f}), {len(scope_verts)} scope '
          f'vertices x{scope} around (y {ay:.1f}, z {az:.1f})')
    add_parts(mesh, bld, SLOT_TP, 'third person')


def main():
    a = sys.argv[1:]
    out = a[0]
    opt = lambda name, default=None: a[a.index(name) + 1] if name in a else default
    data_dir = opt('--data', os.path.join(HERE, '..', '..', 'game', 'DataFiles'))
    barrel, scope = float(opt('--barrel', '1.3')), float(opt('--scope', '1.1'))
    shine = int(opt('--shine', '20'))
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

    # 2: the atlases (one spot pair, free in both: the two meshes share the atlas layout)
    used = used_texels([fp], 512)
    used_tp = used_texels([tp], 512)
    spots = find_spots(bytes(max(u, t) for u, t in zip(used, used_tp)), 512, 2, block=SPOT)
    paint(os.path.join(png, f'tex_{FP_TEX:04X}.png'), os.path.join(png, 'sniper_fp.png'), spots)
    paint(os.path.join(png, f'tex_{TP_TEX:04X}.png'), os.path.join(png, 'sniper_tp.png'), spots)

    # 3: the meshes
    fp_end_before = max(v['pos'][2] for v in fp['verts'] if v['bones'][0] == FP_BODY_BONE)
    edit_fp(fp, barrel, scope, shine, spots)
    open(os.path.join(game, f'file_{NEW_FP_MESH:04X}.bin'), 'wb').write(xf.write_mesh(fp))
    edit_tp(tp, barrel, scope, shine, spots)
    open(os.path.join(game, f'file_{NEW_TP_MESH:04X}.bin'), 'wb').write(xf.write_mesh(tp))

    # 4: the N64 files, linking the new meshes; the muzzle position
    for n64, new_n64, mesh, new_mesh in ((FP_N64, NEW_FP_N64, FP_MESH, NEW_FP_MESH), (TP_N64, NEW_TP_N64, TP_MESH, NEW_TP_MESH)):
        data, changed = relink_n64(open(f(n64), 'rb').read(), new_mesh, mesh)
        open(os.path.join(game, f'file_{new_n64:04X}.bin'), 'wb').write(data)
        print(f'N64 file 0x{new_n64:04X} (from 0x{n64:04X}): {changed} links 0x{mesh:04X} -> 0x{new_mesh:04X}')
    shift = (fp_end_before - FP_BARREL_CUT) * (barrel - 1) * FP_N64_SCALE  # N64 units
    move_part_node(os.path.join(game, f'file_{NEW_FP_N64:04X}.bin'), MUZZLE_PART, shift)

    # 5: texture slots
    for slot, donor, image in ((SLOT_FP, FP_TEX, 'sniper_fp.png'), (SLOT_TP, TP_TEX, 'sniper_tp.png')):
        py('texpack.py', raw, f'{slot:X}', os.path.join(png, image), '--slot', f'{donor:X}',
           '-o', os.path.join(game, f'tex_{slot:04X}.bin'))

    for i, arg in enumerate(a):
        if arg != '--install': continue
        override = a[i + 1]
        os.makedirs(override, exist_ok=True)
        for name in sorted(os.listdir(game)):
            shutil.copy(os.path.join(game, name), os.path.join(override, name))
            print('installed', os.path.join(override, name))


if __name__ == '__main__':
    main()
