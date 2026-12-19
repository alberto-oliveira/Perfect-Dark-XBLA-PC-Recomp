# ADM's coat, the first custom outfit (docs/plans/outfits.md): Mr Blonde's white coat
# (MP body 16) in black, with a white shirt collar and a red tie instead of the
# turtleneck, and black sleeves in first person.
#
#   python tools/outfits/make_adm_coat.py [--slot 0] [--name Judge] [--preview]
#          [--install <override folder> ...]
#
# Mr Blonde's mesh (0x9B1) draws two textures:
#   0x13D8 (1024x1024)  the coat (front, back, lapels), the sleeves, the hands, a shoe sole
#   0x13D7 (1024x512)   the shoes, the trousers, a strip along the coat's front edge, and
#                       the turtleneck's knit: the neck tube and the V on the chest
# and his first-person hands (file 0x532, mesh 0xA04) draw 0x152E (the sleeve, with a
# strip of wrist skin) and 0x151C (the hands).
#
# What this script does:
#   - the cloth and the shoes go black, keeping their folds (their brightness,
#     darkened); the hands keep their colours;
#   - the knit is painted from where each of its texels is on the body (the mesh traced
#     texel by texel, as make_head.py does for heads): a white shirt, and skin on the
#     part of the tube inside the head's neck;
#   - the collar's points and the tie are MODELLED: new triangles added to the body mesh
#     (sub-mesh 0, which draws 0x13D7), laid over the knit's surface. Each new vertex
#     takes the bone weights of the body vertex nearest to it, so it moves with the
#     chest. They draw small patches of plain colour painted where 0x13D7 has nothing.
#   - the first-person sleeve goes black.
# The textures and the mesh go to outfit_files.py, which makes the outfit's game files.
#
# Needs Pillow and numpy; --preview also needs Blender. Run without python's -I flag.
import argparse
import importlib.util
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MODELS = os.path.join(REPO, 'tools', 'models')
sys.path.insert(0, MODELS)
from xbla_format import read_mesh, write_mesh  # noqa: E402

_spec = importlib.util.spec_from_file_location('make_head', os.path.join(REPO, 'tools', 'faces', 'make_head.py'))
mh = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(mh)  # surface_map (texel -> 3D point) and the Blender helpers

DONOR = 16          # Mr Blonde
MESH = 0x9B1
COAT_TEX, KNIT_TEX = 0x13D8, 0x13D7
SLEEVE_TEX = 0x152E  # the first-person sleeve

# Boxes of the upright textures (x0, y0, x1, y1) that keep their own colours.
KEEP_13D8 = [(770, 0, 1024, 405)]    # the hand
KEEP_SLEEVE = [(0, 0, 45, 512)]      # the first-person wrist's skin strip
KNIT_BOX = (455, 0, 800, 320)        # the knit (and a few texels of other parts)

# The knit on the body (units: about 1 cm; y up from the feet, z forward, x across).
# The turtleneck's tube runs from 158 (where it meets the chest) up into the head, its
# top tilted: about 164 at the front, 168 at the back. The V below it runs down to 145.
CENTRE_X = 0.5           # the front's middle
NECK = 165.0             # above this, inside the head's neck: skin
KNOT = (157.4, 161.2)    # the tie's knot: from the chest up the front of the tube
TIE_TIP = 147.3          # where the tie goes under the coat (the V closes at about 146.8)
V_SLOPE = 0.65           # the V's half width: about V_SLOPE x (y - 146.8)

SKIN = np.array([170, 124, 100], float)   # ADM's neck (his face texture's, about)
SHIRT = np.array([236, 236, 232], float)
TIE = np.array([170, 18, 26], float)

# The plain-colour patches the new geometry draws (0x13D7, upright pixels).
PATCH = 24
PATCH_COLOURS = {'shirt': SHIRT, 'shirt_edge': SHIRT * 0.62, 'tie': TIE, 'tie_edge': TIE * 0.55,
                 'knot': TIE * 0.86}


def black_cloth(rgb):
    """White cloth made black: its brightness (the folds and seams) kept, darkened."""
    lum = rgb @ np.array([0.299, 0.587, 0.114])
    v = 6 + 0.2 * lum
    return np.stack([v, v, v * 1.04], -1)


def keep_mask(shape, boxes):
    m = np.zeros(shape, bool)
    for x0, y0, x1, y1 in boxes:
        m[y0:y1, x0:x1] = True
    return m


def broad_light(rgb, radius):
    """The broad light and shadow of a picture (brightness 0-1, blurred: the knit's
    stitches go, its shading stays), to shade the new paint with."""
    from PIL import ImageFilter
    lum = (rgb @ np.array([0.299, 0.587, 0.114])).astype(np.uint8)
    blurred = np.asarray(Image.fromarray(lum).filter(ImageFilter.GaussianBlur(radius)), float) / 255
    return np.clip(blurred / max(np.percentile(blurred[blurred > 0.05], 90), 1e-3), 0.35, 1.1)


def paint_knit(img, pos, box):
    """The knit texels (in `box`, covered by the mesh, above the chest) painted: a white
    shirt, and skin above NECK. Returns the picture and the knit mask."""
    H, W = img.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W]
    x0, y0, x1, y1 = box
    have = np.isfinite(pos[..., 0])
    knit = have & (xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1) & (np.nan_to_num(pos[..., 1]) > 140)
    shade = broad_light(img, 6)[..., None]
    neck = knit & (np.nan_to_num(pos[..., 1]) >= NECK)
    out = img.copy()
    out[knit] = (SHIRT * shade)[knit]
    out[neck] = (SKIN * np.clip(shade, 0.7, 1.05))[neck]
    print(f'knit: {int(knit.sum())} texels painted (neck {int(neck.sum())})')
    return out, knit


def free_patches(have, names, size=PATCH):
    """Squares of `size` texels that no triangle draws (with a margin, for the mipmaps):
    {name: (x0, y0)}."""
    H, W = have.shape
    found = {}
    margin = 8
    for y in range(margin, H - size - margin, size + margin):
        for x in range(margin, W - size - margin, size + margin):
            if len(found) == len(names): return found
            if not have[y - margin:y + size + margin, x - margin:x + size + margin].any():
                found[names[len(found)]] = (x, y)
    if len(found) < len(names): sys.exit('0x13D7 has no room left for the colour patches')
    return found


# ---- The modelled collar and tie ----------------------------------------------------

class Builder:
    """New vertices and triangles for the body mesh, laid over the knit's surface."""

    def __init__(self, mesh, sub, patches, size):
        self.mesh = mesh
        self.P = np.array([v['pos'] for v in mesh['verts']], float)
        tri = np.array(mesh['indices']).reshape(-1, 3)[sub['first']:sub['first'] + sub['count']]
        UV = np.array([v['uv'] for v in mesh['verts']], float) * np.array(size)
        # The surface the pieces lie on: the knit's triangles above the chest.
        c = UV[tri].mean(1)
        x0, y0, x1, y1 = KNIT_BOX
        keep = (c[:, 0] >= x0) & (c[:, 0] < x1) & (c[:, 1] >= y0) & (c[:, 1] < y1) & (self.P[tri].mean(1)[:, 1] > 140)
        self.tri = tri[keep]
        self.near = np.unique(self.tri)  # the vertices whose bone weights new ones copy
        self.uv = {k: ((x + PATCH / 2) / size[0], (y + PATCH / 2) / size[1]) for k, (x, y) in patches.items()}
        self.verts, self.tris = [], []

    def surface(self, x, y):
        """The knit's surface seen from the front at (x, y): (point, outward normal)."""
        A, B, C = (self.P[self.tri[:, k]] for k in range(3))
        # A ray from (x, y, +100) toward -z against every triangle (Moller-Trumbore).
        o, d = np.array([x, y, 100.0]), np.array([0, 0, -1.0])
        e1, e2 = B - A, C - A
        p = np.cross(d, e2)
        det = (e1 * p).sum(1)
        ok = np.abs(det) > 1e-9
        inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
        t0 = o - A
        u = (t0 * p).sum(1) * inv
        q = np.cross(t0, e1)
        v = (d * q).sum(1) * inv
        t = (e2 * q).sum(1) * inv
        hit = ok & (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (t > 0)
        if not hit.any(): sys.exit(f'no knit surface in front at x {x:.1f} y {y:.1f}')
        i = np.argmin(np.where(hit, t, np.inf))
        n = -np.cross(e1[i], e2[i])  # clockwise winding: the cross product points in
        n /= np.linalg.norm(n)
        if n[2] < 0: n = -n
        return o + d * t[i], n

    def vertex(self, p, n, colour):
        """A new vertex at p (normal n) drawing a patch; bone weights from the nearest
        knit vertex."""
        k = self.near[np.argmin(((self.P[self.near] - p) ** 2).sum(1))]
        src = self.mesh['verts'][k]
        self.verts.append({'pos': tuple(map(float, p)), 'uv': self.uv[colour], 'normal': tuple(map(float, n)),
                           'argb': src['argb'], 'bones': src['bones'], 'weights': src['weights'],
                           'bone_count': src['bone_count']})
        return len(self.mesh['verts']) + len(self.verts) - 1

    def point(self, i):
        n = len(self.mesh['verts'])
        return np.array(self.verts[i - n]['pos'] if i >= n else self.mesh['verts'][i]['pos'])

    def face(self, a, b, c, outward):
        """A triangle, wound clockwise as seen from `outward` (the side it faces)."""
        pa, pb, pc = (self.point(i) for i in (a, b, c))
        if np.dot(-np.cross(pb - pa, pc - pa), outward) < 0: b, c = c, b
        self.tris.append((a, b, c))

    def sheet(self, grid, offset, colour, edge_colour, walls):
        """A sheet over the surface: grid[r] = a row of (x, y) points (rows of equal
        length; a last row of one point closes the sheet at a tip), each raised
        offset(r, c) along the surface's normal. walls: the border sides to close down
        to the surface ('left', 'right', 'top', 'bottom'), so the sheet has a thickness."""
        R = len(grid)
        top, normal = {}, {}
        for r in range(R):
            for c, (x, y) in enumerate(grid[r]):
                s, n = self.surface(x, y)
                normal[r, c] = n
                top[r, c] = self.vertex(s + n * offset(r, c), n, colour)
        centre = np.mean([self.point(i) for i in top.values()], 0)
        for r in range(R - 1):
            a, b = len(grid[r]), len(grid[r + 1])
            for c in range(a - 1):
                n = normal[r, c]
                if a == b:
                    self.face(top[r, c], top[r, c + 1], top[r + 1, c + 1], n)
                    self.face(top[r, c], top[r + 1, c + 1], top[r + 1, c], n)
                elif b == 1:  # a row closing at a tip
                    self.face(top[r, c], top[r, c + 1], top[r + 1, 0], n)
        # The walls: each border side, point by point, closed down to the surface.
        sides = {'top': [(0, c) for c in range(len(grid[0]))],
                 'bottom': [(R - 1, c) for c in range(len(grid[R - 1]))],
                 'left': [(r, 0) for r in range(R)],
                 'right': [(r, len(grid[r]) - 1) for r in range(R)]}
        for side in walls:
            ring = sides[side]
            for (r0, c0), (r1, c1) in zip(ring, ring[1:]):
                p0, p1 = self.point(top[r0, c0]), self.point(top[r1, c1])
                out = (p0 + p1) / 2 - centre
                out -= normal[r0, c0] * np.dot(out, normal[r0, c0])
                out /= np.linalg.norm(out) + 1e-9
                ids = []
                for (r, c), p in (((r0, c0), p0), ((r1, c1), p1)):
                    ids.append(self.vertex(p, out, edge_colour))
                    ids.append(self.vertex(p - normal[r, c] * (offset(r, c) - 0.03), out, edge_colour))
                t0, b0, t1, b1 = ids
                self.face(t0, t1, b1, out)
                self.face(t0, b1, b0, out)

    def add_to(self, sub_index):
        """The new triangles at the end of sub-mesh `sub_index` (the later ones shift)."""
        mesh = self.mesh
        subs = mesh['subs']
        end = (subs[sub_index]['first'] + subs[sub_index]['count']) * 3
        mesh['verts'].extend(self.verts)
        mesh['indices'][end:end] = [i for t in self.tris for i in t]
        subs[sub_index]['count'] += len(self.tris)
        for s in subs[sub_index + 1:]: s['first'] += len(self.tris)
        if len(mesh['verts']) > 0xFFFF: sys.exit('too many vertices for 16-bit indices')
        return len(self.verts), len(self.tris)


def lerp(a, b, t):
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)


def model_collar(b):
    """The collar's two points and the tie (knot and blade)."""
    cx = CENTRE_X
    n = 4
    for s in (-1, 1):
        # A collar point: from the collar's front (beside the knot) down onto the chest,
        # standing a little more off the chest toward its tip.
        inner, outer, tip = (cx + s * 1.1, 162.2), (cx + s * 5.0, 160.8), (cx + s * 3.0, 153.8)
        grid = [[lerp(lerp(inner, outer, c / n), tip, r / n) for c in range(n + 1)] for r in range(n)] + [[tip]]
        b.sheet(grid, lambda r, c: 0.18 + 0.32 * r / n, 'shirt', 'shirt_edge', ('left', 'right'))
    # The knot: wider at the top, bulging in the middle.
    rows = 4
    grid = []
    for r in range(rows + 1):
        t = r / rows
        y = KNOT[1] + (KNOT[0] - KNOT[1]) * t
        half = 1.5 + (0.8 - 1.5) * t
        grid.append([(cx + half * (c / 2 - 1), y) for c in range(5)])
    b.sheet(grid, lambda r, c: 0.55 + 0.45 * np.sin(np.pi * r / rows) * np.sin(np.pi * c / 4), 'knot', 'tie_edge',
            ('left', 'right', 'bottom', 'top'))
    # The blade: from under the knot, widening, and where the V closes in, narrowing
    # with it to a point (it goes on under the coat).
    half = lambda y: min(0.78 + (KNOT[0] - y) * 0.075, V_SLOPE * (y - 146.8) - 0.12)
    ys = list(np.arange(KNOT[0] + 0.3, TIE_TIP + 0.9, -0.7)) + [TIE_TIP + 0.9]
    grid = [[(cx + half(y) * k, y) for k in (-1, 0, 1)] for y in ys] + [[(cx, TIE_TIP)]]
    b.sheet(grid, lambda r, c: 0.3 + (0.1 if c == 1 else 0.0), 'tie', 'tie_edge', ('left', 'right'))


def main():
    ap = argparse.ArgumentParser(description="ADM's coat: Mr Blonde's coat in black, shirt collar and red tie.")
    ap.add_argument('--slot', type=int, default=0)
    ap.add_argument('--name', default='Judge')
    ap.add_argument('-o', '--out', default=os.path.join(HERE, 'out', 'adm_coat'))
    ap.add_argument('--install', action='append', default=[])
    ap.add_argument('--preview', action='store_true', help='render the body (Blender) into the work folder')
    ap.add_argument('--blender')
    ap.add_argument('--unpack', default=os.path.join(os.path.dirname(os.path.dirname(REPO)), 'pd-unpack'))
    ap.add_argument('--raw', default=os.path.join(REPO, 'game', 'DataFiles', 'Textures.raw'))
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)

    # The donor's textures, upright.
    tmp = tempfile.mkdtemp(prefix='pdcoat_')
    subprocess.check_call([sys.executable, os.path.join(MODELS, 'textures.py'), a.raw, os.path.join(a.unpack, 'tex'),
                           tmp, f'{KNIT_TEX:X},{COAT_TEX:X},{SLEEVE_TEX:X}', '--opaque'], stdout=subprocess.DEVNULL)
    up = lambda t: np.asarray(Image.open(os.path.join(tmp, f'tex_{t:04X}.png')).convert('RGB')
                              .transpose(Image.FLIP_TOP_BOTTOM), float)
    coat, knit_tex, sleeve = up(COAT_TEX), up(KNIT_TEX), up(SLEEVE_TEX)

    # 0x13D8: black, but the hand.
    keep = keep_mask(coat.shape[:2], KEEP_13D8)
    coat_out = np.where(keep[..., None], coat, black_cloth(coat))

    # 0x13D7: the knit painted from the body, the rest (the shoes too) black.
    mesh = read_mesh(open(os.path.join(a.unpack, 'files', f'file_{MESH:04X}.bin'), 'rb').read())
    P = np.array([v['pos'] for v in mesh['verts']], float)
    UV = np.array([v['uv'] for v in mesh['verts']], float)
    tri = np.array(mesh['indices']).reshape(-1, 3)
    sub_index = next(i for i, s in enumerate(mesh['subs']) if s['texture'] & 0x7FFF == KNIT_TEX)
    sub = mesh['subs'][sub_index]
    size = (knit_tex.shape[1], knit_tex.shape[0])
    pos, _ = mh.surface_map(P, UV, tri[sub['first']:sub['first'] + sub['count']], size)
    knit_out, knit = paint_knit(knit_tex, pos, KNIT_BOX)
    knit_out = np.where(knit[..., None], knit_out, black_cloth(knit_tex))

    # The modelled collar and tie, drawing patches of plain colour in free texels.
    patches = free_patches(np.isfinite(pos[..., 0]), list(PATCH_COLOURS))
    for name, (x, y) in patches.items():
        knit_out[y:y + PATCH, x:x + PATCH] = PATCH_COLOURS[name]
    b = Builder(mesh, sub, patches, size)
    model_collar(b)
    nv, nt = b.add_to(sub_index)
    print(f'collar and tie: {nv} vertices, {nt} triangles added; patches at '
          + ', '.join(f'{k} {v}' for k, v in patches.items()))
    new_mesh = os.path.join(a.out, 'adm_coat_mesh.bin')
    open(new_mesh, 'wb').write(write_mesh(mesh))

    # 0x152E: the first-person sleeve, black but the wrist's skin.
    keep = keep_mask(sleeve.shape[:2], KEEP_SLEEVE)
    sleeve_out = np.where(keep[..., None], sleeve, black_cloth(sleeve))

    paths = {}
    for t, img in ((COAT_TEX, coat_out), (KNIT_TEX, knit_out), (SLEEVE_TEX, sleeve_out)):
        paths[t] = os.path.join(a.out, f'adm_coat_{t:04X}.png')
        Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(paths[t])
    print('textures:', ', '.join(paths.values()))

    cmd = [sys.executable, os.path.join(HERE, 'outfit_files.py'), str(a.slot), '--donor', str(DONOR),
           '--name', a.name, '-o', a.out, '--unpack', a.unpack, '--raw', a.raw, '--mesh', new_mesh,
           '--texture', f'{COAT_TEX:X}={paths[COAT_TEX]}', '--texture', f'{KNIT_TEX:X}={paths[KNIT_TEX]}',
           '--hand-texture', f'{SLEEVE_TEX:X}={paths[SLEEVE_TEX]}']
    for folder in a.install: cmd += ['--install', folder]
    subprocess.check_call(cmd)

    if a.preview:
        tex_dir = os.path.join(a.out, 'preview_tex'); os.makedirs(tex_dir, exist_ok=True)
        for t, p in paths.items(): Image.open(p).save(os.path.join(tex_dir, f'tex_{t:04X}.png'))
        glb = os.path.join(a.out, 'preview.glb')
        subprocess.check_call([sys.executable, os.path.join(MODELS, 'xblamesh.py'), 'glb', new_mesh, '-o', glb,
                               '--textures', tex_dir], stdout=subprocess.DEVNULL)
        prefix = os.path.join(a.out, 'preview')
        subprocess.check_call([mh.blender_exe(a), '--background', '--factory-startup', '--python',
                               os.path.join(HERE, 'blender_body.py'), '--', glb, prefix],
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        views = [Image.open(f'{prefix}_{v}.png').convert('RGB') for v in ('front', 'three', 'side', 'back', 'chest')]
        sheet = Image.new('RGB', (500 * 5, 800), 'black')
        for i, im in enumerate(views): sheet.paste(im, (500 * i, 0))
        sheet.save(prefix + '.png')
        print('preview:', prefix + '.png')


if __name__ == '__main__':
    main()
