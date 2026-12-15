# ADM's coat, the first custom outfit (docs/plans/outfits.md): Mr Blonde's white coat
# (MP body 16) painted black, with a white shirt collar and a red tie instead of the
# turtleneck.
#
#   python tools/outfits/make_adm_coat.py [--slot 0] [--name "ADM coat"] [--preview]
#          [--install <override folder> ...]
#
# Mr Blonde's mesh (0x9B1) draws two textures:
#   0x13D8 (1024x1024)  the coat (front, back, lapels), the sleeves, the hands, a shoe sole
#   0x13D7 (1024x512)   the shoes, the trousers, a strip along the coat's front edge, and
#                       the turtleneck's knit: the neck tube and the V on the chest
# The cloth is made black keeping its folds (its brightness, darkened); the hands, shoes
# and sole keep their own colours. The knit is painted from where each of its texels is
# on the body (the mesh traced texel by texel, as make_head.py does for heads): a white
# collar band around the neck with points at the front, the neck above it skin, and
# below it a white shirt front with a red tie down the middle.
# The textures go to outfit_files.py, which makes the outfit's game files.
#
# Needs Pillow and numpy; --preview also needs Blender. Run without python's -I flag.
import argparse
import importlib.util
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MODELS = os.path.join(REPO, 'tools', 'models')
sys.path.insert(0, MODELS)
from xbla_format import read_mesh  # noqa: E402

_spec = importlib.util.spec_from_file_location('make_head', os.path.join(REPO, 'tools', 'faces', 'make_head.py'))
mh = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(mh)  # surface_map (texel -> 3D point) and the Blender helpers

DONOR = 16          # Mr Blonde
MESH = 0x9B1
COAT_TEX, KNIT_TEX = 0x13D8, 0x13D7

# Boxes of the upright textures (x0, y0, x1, y1) that keep their own colours, and the
# height on the body below which they do (None: all of the box). The shoe boxes also hold
# a few texels of the coat's lining, higher up, which go black with the rest.
KEEP_13D8 = [((770, 0, 1024, 405), None),    # the hand
             ((0, 800, 120, 1024), 15.0)]    # the shoe sole
KEEP_13D7 = [((0, 0, 452, 262), 15.0)]       # the shoes
KNIT_BOX = (455, 0, 800, 320)        # the knit (and a few texels of other parts)

# The knit on the body (units: about 1 cm; y up from the feet, z forward, x across).
# The turtleneck's tube runs from 158 (where it meets the chest) up into the head, its
# top tilted: about 164 at the front, 168 at the back. The V below it runs down to 145.
CENTRE_X = 0.5           # the front's middle
TUBE = 158.0             # the tube's bottom: the whole tube is the collar
NECK = 165.0             # above this, inside the head's neck: skin
POINT_TIP = 154.0        # how low the collar's points come on the chest
KNOT = (156.5, 161.0)    # the tie's knot: from the chest up the front of the tube
TIE_TIP = 145.5          # where the V (and the tie) ends

SKIN = np.array([170, 124, 100], float)   # ADM's neck (his face texture's, about)
SHIRT = np.array([236, 236, 232], float)
TIE = np.array([170, 18, 26], float)


def black_cloth(rgb):
    """White cloth made black: its brightness (the folds and seams) kept, darkened."""
    lum = rgb @ np.array([0.299, 0.587, 0.114])
    v = 6 + 0.2 * lum
    return np.stack([v, v, v * 1.04], -1)


def keep_mask(pos, boxes):
    """The texels of `boxes` (see KEEP_13D8) that keep their colours; pos: surface_map's."""
    m = np.zeros(pos.shape[:2], bool)
    below = lambda h: np.nan_to_num(pos[..., 1], nan=1e9) < h   # texels off the mesh: never
    for (x0, y0, x1, y1), height in boxes:
        box = np.zeros_like(m); box[y0:y1, x0:x1] = True
        m |= box & (below(height) if height is not None else True)
    return m


def in_triangle(X, Y, a, b, c):
    """Points (X, Y) inside the triangle a, b, c (2D)."""
    def side(p, q):
        return (q[0] - p[0]) * (Y - p[1]) - (q[1] - p[1]) * (X - p[0])
    d1, d2, d3 = side(a, b), side(b, c), side(c, a)
    return ~(((d1 < 0) | (d2 < 0) | (d3 < 0)) & ((d1 > 0) | (d2 > 0) | (d3 > 0)))


def outline(mask, width):
    """The texels of `mask` within `width` texels of its edge."""
    im = Image.fromarray((mask * 255).astype(np.uint8)).filter(ImageFilter.MinFilter(2 * width + 1))
    return mask & (np.asarray(im) < 128)


def broad_light(rgb, radius):
    """The broad light and shadow of a picture (brightness 0-1, blurred: the knit's
    stitches go, its shading stays), to shade the new paint with."""
    lum = (rgb @ np.array([0.299, 0.587, 0.114])).astype(np.uint8)
    blurred = np.asarray(Image.fromarray(lum).filter(ImageFilter.GaussianBlur(radius)), float) / 255
    return np.clip(blurred / max(np.percentile(blurred[blurred > 0.05], 90), 1e-3), 0.35, 1.1)


def paint_knit(img, pos, nrm, box):
    """The knit texels (in `box`, covered by the mesh, above the chest) painted by where
    they are: collar, skin above it, shirt and tie below."""
    H, W = img.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W]
    x0, y0, x1, y1 = box
    have = np.isfinite(pos[..., 0])
    knit = have & (xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1) & (np.nan_to_num(pos[..., 1]) > 140)
    light = broad_light(img, 6)
    X, Y = pos[..., 0] - CENTRE_X, pos[..., 1]
    front = nrm[..., 2] > 0.3
    out = img.copy()

    # The collar: the whole tube, and two points coming down onto the chest beside the knot.
    collar = Y >= TUBE
    for side in (-1, 1):
        inner, outer = side * 1.0, side * 4.2
        collar |= front & in_triangle(X, Y, (inner, TUBE + 0.6), (outer, TUBE + 0.6), (side * 2.0, POINT_TIP))
    neck = Y >= NECK
    # The tie: a knot over the collar's join, narrower at its bottom, then a blade
    # widening toward a pointed tip.
    k = (Y - KNOT[0]) / (KNOT[1] - KNOT[0])                    # 0 at the knot's bottom, 1 at its top
    knot = front & (k >= 0) & (k < 1) & (np.abs(X) < 0.8 + 0.7 * k)
    half = 0.8 + (KNOT[0] - Y) * 0.075
    tip = np.clip((Y - TIE_TIP) / 1.6, 0, 1)                   # the last 1.6: down to a point
    blade = front & (Y < KNOT[0]) & (Y >= TIE_TIP) & (np.abs(X) < half * tip)
    tie = knot | blade

    shade = light[..., None]
    out[knit] = (SHIRT * shade)[knit]                          # the shirt front and the collar
    out[knit & neck] = (SKIN * np.clip(shade, 0.7, 1.05))[knit & neck]
    line = outline(knit & collar & ~neck, 2) & ~outline(knit, 2) | outline(knit & (Y < TUBE) & collar, 2)
    out[line & knit] = (SHIRT * 0.55 * shade)[line & knit]     # the collar's edges
    stripe = 0.9 + 0.1 * (np.sin((X + Y) * 2.4) > 0.5)        # a faint diagonal stripe
    out[knit & tie] = (TIE * shade * stripe[..., None])[knit & tie]
    out[knit & knot] = (TIE * 0.82 * shade)[knit & knot]
    tie_edge = outline(knit & tie, 2) | outline(knit & knot, 2) & (Y < KNOT[0] + 0.5)
    out[knit & tie_edge] = (TIE * 0.45 * shade)[knit & tie_edge]
    print(f'knit: {int(knit.sum())} texels painted (collar {int((knit & collar & ~neck).sum())}, tie {int((knit & tie).sum())}, '
          f'neck {int((knit & neck).sum())})')
    return out, knit


def main():
    ap = argparse.ArgumentParser(description="ADM's coat: Mr Blonde's coat in black, shirt collar and red tie.")
    ap.add_argument('--slot', type=int, default=0)
    ap.add_argument('--name', default='ADM coat')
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
                           tmp, f'{KNIT_TEX:X},{COAT_TEX:X}', '--opaque'], stdout=subprocess.DEVNULL)
    up = lambda t: np.asarray(Image.open(os.path.join(tmp, f'tex_{t:04X}.png')).convert('RGB')
                              .transpose(Image.FLIP_TOP_BOTTOM), float)
    coat, knit_tex = up(COAT_TEX), up(KNIT_TEX)

    # Where each texel of a texture is on the body (its 3D point and normal; NaN off the mesh).
    mesh = read_mesh(open(os.path.join(a.unpack, 'files', f'file_{MESH:04X}.bin'), 'rb').read())
    P = np.array([v['pos'] for v in mesh['verts']], float)
    UV = np.array([v['uv'] for v in mesh['verts']], float)
    tri = np.array(mesh['indices']).reshape(-1, 3)

    def surface(tex, img):
        subs = [tri[s['first']:s['first'] + s['count']] for s in mesh['subs'] if s['texture'] & 0x7FFF == tex]
        return mh.surface_map(P, UV, np.concatenate(subs), (img.shape[1], img.shape[0]))

    # 0x13D8: black, but the hand and the sole.
    coat_pos = surface(COAT_TEX, coat)[0]
    keep = keep_mask(coat_pos, KEEP_13D8)
    coat_out = np.where(keep[..., None], coat, black_cloth(coat))

    # 0x13D7: the knit painted from the body, the shoes kept, the rest black.
    pos, nrm = surface(KNIT_TEX, knit_tex)
    knit_out, knit = paint_knit(knit_tex, pos, nrm, KNIT_BOX)
    keep = keep_mask(pos, KEEP_13D7) | knit
    knit_out = np.where(keep[..., None], knit_out, black_cloth(knit_tex))

    paths = {}
    for t, img in ((COAT_TEX, coat_out), (KNIT_TEX, knit_out)):
        paths[t] = os.path.join(a.out, f'adm_coat_{t:04X}.png')
        Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(paths[t])
    print('textures:', ', '.join(paths.values()))

    cmd = [sys.executable, os.path.join(HERE, 'outfit_files.py'), str(a.slot), '--donor', str(DONOR),
           '--name', a.name, '-o', a.out, '--unpack', a.unpack, '--raw', a.raw]
    for t, p in paths.items(): cmd += ['--texture', f'{t:X}={p}']
    for folder in a.install: cmd += ['--install', folder]
    subprocess.check_call(cmd)

    if a.preview:
        tex_dir = os.path.join(a.out, 'preview_tex'); os.makedirs(tex_dir, exist_ok=True)
        for t, p in paths.items(): Image.open(p).save(os.path.join(tex_dir, f'tex_{t:04X}.png'))
        glb = os.path.join(a.out, 'preview.glb')
        subprocess.check_call([sys.executable, os.path.join(MODELS, 'xblamesh.py'), 'glb',
                               os.path.join(a.unpack, 'files', f'file_{MESH:04X}.bin'), '-o', glb, '--textures', tex_dir],
                              stdout=subprocess.DEVNULL)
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
