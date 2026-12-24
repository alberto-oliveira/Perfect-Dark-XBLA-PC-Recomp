# The Shredder (weapon 0x52, src/pd_shredder.h): its textures and its model.
#
#   python make_shredder.py <work dir> [--install <override dir>] [--effects-only]
#
# 1. The effects' textures, painted here from formulas (no game texture is copied):
#      slot    what                                             format and size like
#      0xD24   the bolt: a comet, electric blue, white core     0x085A (the Mauler's, green)
#      0xD25   the same with a longer and whiter core           0x085A
#      0xD26   the energy wave: a ring                          0x000A (the Laser's glow)
#    Transparency makes the shape: the colour is blue all over, so no dark edge shows.
#
# Files whose names start with tex_ go into the override folder (assets\DataFiles\override);
# nothing that is there already is touched (the Carom LX's old files stay too).
import argparse, os, shutil, subprocess, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from recolour import write_png  # noqa: E402

GAME = os.path.join(HERE, '..', '..', 'game', 'DataFiles')
RAW = os.path.join(GAME, 'Textures.raw')

DEEP = np.array([0.08, 0.34, 1.0])   # the electric blue
LIGHT = np.array([0.45, 0.80, 1.0])  # halfway to the core
WHITE = np.array([0.94, 0.99, 1.0])


def smooth(a, b, x):
    """0 below a, 1 above b, an even curve between."""
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blend(core):
    """Blue -> light blue -> white as `core` goes 0 -> 0.5 -> 1."""
    c = core[..., None]
    return np.where(c < 0.5, DEEP + (LIGHT - DEEP) * c * 2, LIGHT + (WHITE - LIGHT) * (c * 2 - 1))


def comet(core_width, core_start):
    """128 x 256: the head near the bottom (v = 1), the tail tapering to the top."""
    y, x = np.mgrid[0:256, 0:128]
    v, u = (y + 0.5) / 256, np.abs((x + 0.5) / 128 * 2 - 1)   # u: 0 in the middle, 1 at the edge
    # How wide the glow is: grows along the tail, then rounds off at the head.
    round_head = np.sqrt(np.clip(1 - np.clip((v - 0.76) / 0.20, 0, 1) ** 2, 0, 1))
    width = (0.10 + 0.90 * np.sqrt(np.clip(v / 0.76, 0, 1))) * round_head
    d = u / np.maximum(width, 1e-3)
    fade_in = smooth(0.02, 0.45, v)
    glow = np.clip(1 - d, 0, 1) ** 1.6 * 0.80 * fade_in * (round_head > 0)
    core_w = core_width * (0.35 + 0.65 * smooth(core_start, 0.75, v)) * round_head
    core = np.clip(1.35 - u / np.maximum(core_w, 1e-3), 0, 1) * smooth(core_start, core_start + 0.30, v)
    core *= round_head > 0
    alpha = np.clip(glow + core, 0, 1)
    return np.dstack([blend(np.clip(core + glow * 0.35, 0, 1)), alpha])


def ring():
    """128 x 128: a thin bright rim with a softer band inside it, and a faint second ripple."""
    y, x = np.mgrid[0:128, 0:128]
    r = np.hypot((x + 0.5) / 64 - 1, (y + 0.5) / 64 - 1)
    rim = np.exp(-((r - 0.86) / 0.045) ** 2)
    band = np.where(r < 0.86, np.exp(-((r - 0.86) / 0.24) ** 2), 0) * 0.55
    ripple = np.exp(-((r - 0.52) / 0.05) ** 2) * 0.35
    alpha = np.clip(rim + band + ripple, 0, 1) * (1 - smooth(0.92, 0.99, r))
    return np.dstack([blend(np.clip(rim, 0, 1) * 0.9), alpha])


def save(path, image):
    h, w = image.shape[:2]
    write_png(path, w, h, (np.clip(image, 0, 1) * 255 + 0.5).astype(np.uint8).tobytes())


def pack(slot, png, donor, out_dir):
    """tex_<slot>.bin and .hdr: the picture as the game stores it, in a slot like `donor`."""
    subprocess.run([sys.executable, '-I', os.path.join(HERE, 'texpack.py'), RAW, f'{slot:X}', png, '--slot',
                    f'{donor:X}', '-o', os.path.join(out_dir, f'tex_{slot:04X}.bin')], check=True)


def make_effects(work, out):
    for slot, image, donor in ((0xD24, comet(0.20, 0.15), 0x085A), (0xD25, comet(0.30, 0.02), 0x085A),
                               (0xD26, ring(), 0x000A)):
        png = os.path.join(work, f'shredder_{slot:04X}.png')
        save(png, image)
        pack(slot, png, donor, out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('work')
    p.add_argument('--install')
    p.add_argument('--effects-only', action='store_true')
    a = p.parse_args()
    out = os.path.join(a.work, 'files')
    os.makedirs(out, exist_ok=True)
    make_effects(a.work, out)
    if a.install:
        for name in sorted(os.listdir(out)):
            shutil.copy2(os.path.join(out, name), os.path.join(a.install, name))
            print('installed', name)


if __name__ == '__main__':
    main()
