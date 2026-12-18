# Suits made from the President (MP body 51): his three-piece suit in new colours, a new
# shirt colour and a new tie colour, in first person too (the sleeve and its cuff), and
# lighter skin on the hands (the President's are dark brown; the suits are worn with the
# photo faces).
#
#   python tools/outfits/make_suits.py [--first-slot 1] [--only navy,grey,tan] [--preview]
#          [--install <override folder> ...]
#
# Each entry of SUITS becomes one outfit, in slots first-slot, first-slot + 1, ... in order.
#
# The President's mesh (0x9B9) draws one texture, 0x13F9 (1024x1024): the jacket (front,
# back, sleeves), the trousers, the black waistcoat with its buttons, the turquoise shirt
# (in the jacket's V, the collar strip, the cuffs), the pocket square (shirt colour), the
# teal tie with its diamond pattern, the hand's skin and the shoes. His first-person hands
# (file 0x52E, mesh 0xA07) draw 0x152F (the hands) and 0x1532 (the sleeve, with a
# turquoise cuff at the wrist and a strip of wrist skin on its left).
#
# How a part is recoloured (paint() below): every texel of the part takes the part's new
# colour scaled by the texel's brightness relative to the part's typical brightness (its
# median). So the pinstripes, folds, shadows and the tie's diamond pattern all stay, only
# the colour changes; the waistcoat, darker than the jacket, becomes a darker shade of
# the suit's colour.
#
# Telling the parts apart, by colour (the boxes are in the upright texture, x0, y0, x1, y1):
#   - "cyan" texels (green and blue both well above red) are the shirt or the tie: the
#     soft weight `cyan` handles the anti-aliased edges between them and the cloth;
#   - in TIE_BOX, cyan texels where blue is not above green are the tie (the shirt is
#     bluer: blue - green is about 18 on the shirt, about 5 on the tie);
#   - the skin (SKIN boxes, and all of the hands texture) takes SKIN, with its shading;
#   - the shoes and the little colour swatches keep their own colours (KEEP);
#   - the waistcoat's buttons (bright and grey) keep theirs;
#   - everything else is cloth.
#
# Needs Pillow and numpy; --preview also needs Blender. Run without python's -I flag.
import argparse
import os
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MODELS = os.path.join(REPO, 'tools', 'models')
sys.path.insert(0, HERE)
import make_judge  # noqa: E402  (keep_mask via its make_adm_coat, the Blender helper mh)

coat = make_judge.coat
mh = make_judge.mh

DONOR = 51           # the President
MESH = 0x9B9
BODY_TEX = 0x13F9
SLEEVE_TEX = 0x1532  # the first-person sleeve
HANDS_TEX = 0x152F   # the first-person hands

SKIN = (214, 168, 140)           # the hands' new skin (RGB at the skin's usual brightness)
SKIN_BODY = [(850, 0, 1024, 300)]   # the hand, in the body texture
SKIN_SLEEVE = [(0, 0, 100, 512)]    # the wrist strip, in the sleeve texture
KEEP = [(880, 320, 1024, 590),   # a shoe
        (830, 640, 1024, 900),   # the other shoe's view
        (0, 80, 60, 230)]        # small colour swatches
TIE_BOX = (215, 40, 282, 250)    # the tie, down the shirt
BUTTON_BOX = (205, 230, 290, 450)  # the waistcoat's buttons

# name, slot key, suit colour, shirt colour, tie colour (RGB at the part's usual brightness)
SUITS = [
    ('Navy Suit', 'navy', (14, 20, 46), (232, 232, 228), (170, 22, 30)),
    ('Grey Suit', 'grey', (96, 98, 102), (232, 232, 228), (32, 64, 170)),
    ('Tan Suit', 'tan', (156, 124, 86), (176, 204, 232), (112, 22, 38)),
]


def lum(rgb):
    return rgb @ np.array([0.299, 0.587, 0.114])


def paint(img, part, colour, brightest=2.0):
    """The texels of `part` (bool mask) in `colour`, each scaled by its brightness over
    the part's median brightness (so the pattern and the shading stay), at most
    `brightest` times (a light colour would otherwise burn out to white)."""
    light = lum(img)
    shade = np.clip(light / max(np.median(light[part]), 1.0), 0.15, brightest)[..., None]
    return np.clip(np.array(colour, float) * shade, 0, 255)


def cyan_weight(img):
    """0-1: how much a texel is the shirt's or tie's turquoise (1) rather than cloth (0)."""
    r, g, b = img[..., 0], img[..., 1], img[..., 2]
    return np.clip((np.minimum(g - r, b - r) - 12) / 20, 0, 1)


def skin(img, boxes=None):
    """The skin texels (in `boxes`, or the whole texture) in SKIN; the rest unchanged.
    Black texels (lum <= 10: no triangle draws them) are left alone."""
    H, W = img.shape[:2]
    part = (coat.keep_mask((H, W), boxes) if boxes else np.ones((H, W), bool)) & (lum(img) > 10)
    out = img.copy()
    out[part] = paint(img, part, SKIN, brightest=1.15)[part]
    return out


def recolour(img, suit, shirt, tie, tie_box=None, keep_boxes=(), button_box=None, skin_boxes=()):
    """A texture of the President's (body or sleeve) in the suit's colours."""
    H, W = img.shape[:2]
    yy, xx = np.mgrid[0:H, 0:W]
    r, g, b = img[..., 0], img[..., 1], img[..., 2]
    cyan = cyan_weight(img)
    is_tie = np.zeros((H, W), bool)
    if tie_box:
        x0, y0, x1, y1 = tie_box
        is_tie = (xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1) & (cyan > 0.5) & (b - g < 12)
    is_shirt = (cyan > 0.5) & ~is_tie
    is_cloth = cyan < 0.5
    keep = coat.keep_mask((H, W), list(keep_boxes) + list(skin_boxes))
    if button_box:
        x0, y0, x1, y1 = button_box
        keep |= ((xx >= x0) & (xx < x1) & (yy >= y0) & (yy < y1) & (lum(img) > 110)
                 & (img.max(-1) - img.min(-1) < 40))

    cloth_out = paint(img, is_cloth & ~keep & (lum(img) > 8), suit)
    shirt_out = paint(img, is_shirt, shirt)
    out = cloth_out * (1 - cyan[..., None]) + shirt_out * cyan[..., None]  # soft edges
    if is_tie.any():
        out[is_tie] = paint(img, is_tie, tie)[is_tie]
    out[keep] = img[keep]
    if skin_boxes:
        out = np.where(coat.keep_mask((H, W), list(skin_boxes))[..., None], skin(img, list(skin_boxes)), out)
    print(f'  cloth {int(is_cloth.sum())}, shirt {int(is_shirt.sum())}, tie {int(is_tie.sum())} texels')
    return out


def preview(a, out_dir, body_png):
    tex_dir = os.path.join(out_dir, 'preview_tex'); os.makedirs(tex_dir, exist_ok=True)
    Image.open(body_png).save(os.path.join(tex_dir, f'tex_{BODY_TEX:04X}.png'))
    glb = os.path.join(out_dir, 'preview.glb')
    mesh = os.path.join(a.unpack, 'files', f'file_{MESH:04X}.bin')
    subprocess.check_call([sys.executable, os.path.join(MODELS, 'xblamesh.py'), 'glb', mesh, '-o', glb,
                           '--textures', tex_dir], stdout=subprocess.DEVNULL)
    prefix = os.path.join(out_dir, 'preview')
    subprocess.check_call([mh.blender_exe(a), '--background', '--factory-startup', '--python',
                           os.path.join(HERE, 'blender_body.py'), '--', glb, prefix],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    views = [Image.open(f'{prefix}_{v}.png').convert('RGB') for v in ('front', 'three', 'side', 'back', 'chest')]
    sheet = Image.new('RGB', (500 * 5, 800), 'black')
    for i, im in enumerate(views): sheet.paste(im, (500 * i, 0))
    sheet.save(prefix + '.png')
    print('  preview:', prefix + '.png')


def main():
    ap = argparse.ArgumentParser(description="Suits: the President's suit in new colours.")
    ap.add_argument('--first-slot', type=int, default=1, help='the outfit slot of the first suit (1)')
    ap.add_argument('--only', help='comma-separated keys of SUITS to make (default: all)')
    ap.add_argument('-o', '--out', default=os.path.join(HERE, 'out', 'suits'))
    ap.add_argument('--install', action='append', default=[])
    ap.add_argument('--preview', action='store_true', help='render each suit (Blender) into its work folder')
    ap.add_argument('--blender')
    ap.add_argument('--unpack', default=os.path.join(os.path.dirname(os.path.dirname(REPO)), 'pd-unpack'))
    ap.add_argument('--raw', default=os.path.join(REPO, 'game', 'DataFiles', 'Textures.raw'))
    a = ap.parse_args()
    a.out = os.path.abspath(a.out)  # Blender reads paths from its own folder

    # The donor's textures, upright.
    tmp = tempfile.mkdtemp(prefix='pdsuits_')
    subprocess.check_call([sys.executable, os.path.join(MODELS, 'textures.py'), a.raw, os.path.join(a.unpack, 'tex'),
                           tmp, f'{BODY_TEX:X},{SLEEVE_TEX:X},{HANDS_TEX:X}', '--opaque'], stdout=subprocess.DEVNULL)
    up = lambda t: np.asarray(Image.open(os.path.join(tmp, f'tex_{t:04X}.png')).convert('RGB')
                              .transpose(Image.FLIP_TOP_BOTTOM), float)
    body, sleeve, hands = up(BODY_TEX), up(SLEEVE_TEX), up(HANDS_TEX)
    hands_out = skin(hands)  # the same for every suit

    only = set(a.only.split(',')) if a.only else None
    for k, (name, key, suit, shirt, tie) in enumerate(SUITS):
        if only and key not in only: continue
        slot = a.first_slot + k
        out_dir = os.path.join(a.out, key); os.makedirs(out_dir, exist_ok=True)
        print(f'{name} (outfit {slot}):')
        body_out = recolour(body, suit, shirt, tie, TIE_BOX, KEEP, BUTTON_BOX, SKIN_BODY)
        sleeve_out = recolour(sleeve, suit, shirt, tie, skin_boxes=SKIN_SLEEVE)
        paths = {}
        for t, img in ((BODY_TEX, body_out), (SLEEVE_TEX, sleeve_out), (HANDS_TEX, hands_out)):
            paths[t] = os.path.join(out_dir, f'{key}_{t:04X}.png')
            Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(paths[t])
        cmd = [sys.executable, os.path.join(HERE, 'outfit_files.py'), str(slot), '--donor', str(DONOR),
               '--name', name, '-o', out_dir, '--unpack', a.unpack, '--raw', a.raw,
               '--texture', f'{BODY_TEX:X}={paths[BODY_TEX]}', '--hand-texture', f'{SLEEVE_TEX:X}={paths[SLEEVE_TEX]}',
               '--hand-texture', f'{HANDS_TEX:X}={paths[HANDS_TEX]}']
        for folder in a.install: cmd += ['--install', folder]
        subprocess.check_call(cmd)
        if a.preview: preview(a, out_dir, paths[BODY_TEX])


if __name__ == '__main__':
    main()
