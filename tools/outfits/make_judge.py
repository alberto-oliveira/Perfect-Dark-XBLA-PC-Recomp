# "Judge", ADM's outfit (docs/plans/outfits.md), made from the FBI agent (MP body 36):
# his coat and trousers dark, his white shirt kept, his blue tie red, his badge removed,
# and dark sleeves in first person.
#
#   python tools/outfits/make_judge.py [--slot 0] [--name Judge] [--preview]
#          [--install <override folder> ...]
#
# The FBI agent's mesh (0x954) draws one texture, 0x12FA (1024x1024): the coat (front,
# back, sleeves), the trousers, the shirt and tie (in the coat's V), the shoes, the neck's
# skin and the badge (its own little picture). The badge is modelled: 10 triangles of
# their own on the left of the chest, drawing that picture, laid over a hole in the
# coat (without them, the coat's inside shows). His first-person hands (file
# 0x535, mesh 0x9FA) draw 0x1524 (the sleeve, with a strip of wrist skin) and 0x150F
# (the hands).
#
# What this script does (the boxes are in the upright texture, x0, y0, x1, y1):
#   - the cloth goes dark, keeping its folds (make_adm_coat.black_cloth);
#   - the shirt (grey-white texels, its shadows too, in the shirt's two areas) and the
#     shoes keep their colours, and so does the skin;
#   - the tie (its blue texels) is painted red with its own brightness, so its knot,
#     folds and dotted pattern stay;
#   - the badge is flattened into the coat (each of its vertices moved onto the nearest
#     coat vertex, with that vertex's normal: its sides shrink to nothing, its front lies
#     where the coat would be and is lit like it) and its picture painted over with a
#     piece of the coat's cloth (outfit_files.py --mesh);
#   - the first-person sleeve goes dark, the wrist's skin stays.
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


def _load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


coat = _load('make_adm_coat', os.path.join(HERE, 'make_adm_coat.py'))  # black_cloth, keep_mask
mh = coat.mh  # make_head.py: blender_exe

DONOR = 36           # the FBI agent
MESH = 0x954
BODY_TEX = 0x12FA
SLEEVE_TEX = 0x1524  # the first-person sleeve

KEEP_SKIN = [(0, 0, 265, 160)]      # the neck's skin
KEEP_SHOES = [(620, 0, 1024, 200)]  # the shoe and its sole
TIE_BOX = (480, 285, 560, 530)      # the tie, down the coat's V
SHIRT_BOXES = [(430, 205, 610, 520), (790, 195, 930, 280)]  # the front's V, the back's collar
BADGE_BOX = (262, 330, 356, 468)    # the badge's picture (its triangles draw only this)
CLOTH_AT = (380, 600)               # a plain piece of the coat's front, copied over the badge
KEEP_SLEEVE = [(0, 0, 145, 512)]    # the first-person wrist's skin strip

TIE = np.array([168, 20, 28], float)


def lum(rgb):
    return rgb @ np.array([0.299, 0.587, 0.114])


def paint_body(img):
    """0x12FA: the cloth dark; shirt, shoes and skin kept; the tie red; the badge
    covered with cloth."""
    img = img.copy()
    H, W = img.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W]
    # The badge: a piece of plain coat in its place (made dark below with the rest).
    x0, y0, x1, y1 = BADGE_BOX
    cx, cy = CLOTH_AT
    img[y0:y1, x0:x1] = img[cy:cy + y1 - y0, cx:cx + x1 - x0]
    r, g, b = img[..., 0], img[..., 1], img[..., 2]
    light = lum(img)
    # The shirt: nearly grey (spread under 14: the coat's brown is 17-33) and not dark
    # (the trousers are under 50), in its two areas; its shadows count too.
    shirt = coat.keep_mask((H, W), SHIRT_BOXES) & (light > 60) & (img.max(-1) - img.min(-1) < 14)
    x0, y0, x1, y1 = TIE_BOX
    tie = (xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1) & (b > r + 12) & ~shirt
    keep = coat.keep_mask((H, W), KEEP_SKIN + KEEP_SHOES) | shirt
    out = np.where(keep[..., None], img, coat.black_cloth(img))
    # Red with the tie's own brightness (relative to its middle), so the pattern stays.
    shade = np.clip(light / max(np.median(light[tie]), 1.0), 0.35, 1.5)[..., None]
    out[tie] = np.clip(TIE * shade, 0, 255)[tie]
    print(f'shirt {int(shirt.sum())} texels kept, tie {int(tie.sum())} texels red')
    return out


def flatten_badge(mesh, size):
    """The badge's vertices (those of the triangles whose three UVs are inside BADGE_BOX)
    moved onto the nearest other vertex of the body, taking its normal."""
    P = np.array([v['pos'] for v in mesh['verts']], float)
    UV = np.array([v['uv'] for v in mesh['verts']], float) * np.array(size)
    tri = np.array(mesh['indices']).reshape(-1, 3)
    x0, y0, x1, y1 = BADGE_BOX
    u = UV[tri]
    badge = ((u[..., 0] > x0) & (u[..., 0] < x1) & (u[..., 1] > y0) & (u[..., 1] < y1)).all(1)
    mine = np.unique(tri[badge])
    others = np.setdiff1d(np.unique(tri[~badge]), mine)
    for i in mine:
        k = others[np.argmin(((P[others] - P[i]) ** 2).sum(1))]
        mesh['verts'][i]['pos'] = mesh['verts'][k]['pos']
        mesh['verts'][i]['normal'] = mesh['verts'][k]['normal']
    print(f'badge: {int(badge.sum())} triangles, {len(mine)} vertices flattened into the coat')
    return mesh


def main():
    ap = argparse.ArgumentParser(description="Judge: the FBI agent's suit, dark, with a red tie and no badge.")
    ap.add_argument('--slot', type=int, default=0)
    ap.add_argument('--name', default='Judge')
    ap.add_argument('-o', '--out', default=os.path.join(HERE, 'out', 'judge'))
    ap.add_argument('--install', action='append', default=[])
    ap.add_argument('--preview', action='store_true', help='render the body (Blender) into the work folder')
    ap.add_argument('--blender')
    ap.add_argument('--unpack', default=os.path.join(os.path.dirname(os.path.dirname(REPO)), 'pd-unpack'))
    ap.add_argument('--raw', default=os.path.join(REPO, 'game', 'DataFiles', 'Textures.raw'))
    a = ap.parse_args()
    a.out = os.path.abspath(a.out)  # Blender reads paths from its own folder
    os.makedirs(a.out, exist_ok=True)

    # The donor's textures, upright.
    tmp = tempfile.mkdtemp(prefix='pdjudge_')
    subprocess.check_call([sys.executable, os.path.join(MODELS, 'textures.py'), a.raw, os.path.join(a.unpack, 'tex'),
                           tmp, f'{BODY_TEX:X},{SLEEVE_TEX:X}', '--opaque'], stdout=subprocess.DEVNULL)
    up = lambda t: np.asarray(Image.open(os.path.join(tmp, f'tex_{t:04X}.png')).convert('RGB')
                              .transpose(Image.FLIP_TOP_BOTTOM), float)
    body, sleeve = up(BODY_TEX), up(SLEEVE_TEX)

    body_out = paint_body(body)
    keep = coat.keep_mask(sleeve.shape[:2], KEEP_SLEEVE)
    sleeve_out = np.where(keep[..., None], sleeve, coat.black_cloth(sleeve))


    mesh = read_mesh(open(os.path.join(a.unpack, 'files', f'file_{MESH:04X}.bin'), 'rb').read())
    mesh = flatten_badge(mesh, (body.shape[1], body.shape[0]))
    new_mesh = os.path.join(a.out, 'judge_mesh.bin')
    open(new_mesh, 'wb').write(write_mesh(mesh))

    paths = {}
    for t, img in ((BODY_TEX, body_out), (SLEEVE_TEX, sleeve_out)):
        paths[t] = os.path.join(a.out, f'judge_{t:04X}.png')
        Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(paths[t])
    print('textures:', ', '.join(paths.values()))

    cmd = [sys.executable, os.path.join(HERE, 'outfit_files.py'), str(a.slot), '--donor', str(DONOR),
           '--name', a.name, '-o', a.out, '--unpack', a.unpack, '--raw', a.raw, '--mesh', new_mesh,
           '--texture', f'{BODY_TEX:X}={paths[BODY_TEX]}', '--hand-texture', f'{SLEEVE_TEX:X}={paths[SLEEVE_TEX]}']
    for folder in a.install: cmd += ['--install', folder]
    subprocess.check_call(cmd)

    if a.preview:
        tex_dir = os.path.join(a.out, 'preview_tex'); os.makedirs(tex_dir, exist_ok=True)
        Image.open(paths[BODY_TEX]).save(os.path.join(tex_dir, f'tex_{BODY_TEX:04X}.png'))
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
