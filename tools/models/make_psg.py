# The PSG (weapon 0x4A, src/pd_psg.h): its orb's textures and its model.
#
#   python make_psg.py <work folder> --install <override folder> [--blender <blender.exe>] [--quick]
#
# (Without --blender only the orb's textures are made. --quick: a small, coarse bake for trying
# things out. --no-bake: the model from an earlier bake.)
#
# 1. The orb, white (the game colours them; format and size like 0x000A, the Laser's glow):
#      0xD8C   the core: a solid disc
#      0xD8D   the rim: a thin bright circle with a glow round it
#      0xD8E   the disc of light round it: spiral streaks, with a hole in the middle
# 2. The model: blender/psg_model.py makes it and bakes its texture; glb2xbla.py turns it into
#    files 0x2C8-0x2CB on the Reaper's skeletons (first person 0x39D, third person as TP says).
#    Its texture is slot 0xD8F (like the Shotgun's 0x15C9: 1024 x 1024).
#
# Files whose names start with tex_ and file_ go into the override folder
# (assets\\DataFiles\\override); nothing else there is touched.
import argparse, os, shutil, subprocess, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from make_shredder import GAME, pack, save, smooth, tool  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

CORE, RIM, DISC, FX_DONOR = 0xD8C, 0xD8D, 0xD8E, 0x000A
RIM_AT = 0.5                # the core's edge in the rim's texture (1 = the texture's edge); pd_psg.h kRimScale
GUN_SLOT, GUN_DONOR = 0xD8F, 0x15C9
FP = dict(glb='psg_fp.glb', n64=0x39D, mesh=0xA2B, new_n64=0x2C8, new_mesh=0x2C9)
TP = dict(glb='psg_tp.glb', n64=0x354, mesh=0x82C, new_n64=0x2CA, new_mesh=0x2CB)


def polar():
    y, x = np.mgrid[0:128, 0:128]
    x, y = (x + 0.5) / 64 - 1, (y + 0.5) / 64 - 1
    return np.hypot(x, y), np.arctan2(y, x)


def white(alpha):
    return np.dstack([np.ones(alpha.shape + (3,)), np.clip(alpha, 0, 1)])


def core():
    r, _ = polar()
    return white(1 - smooth(0.93, 0.99, r))


def rim():
    """A thin line at the core's edge; its glow falls off outwards, and quickly inwards."""
    r, _ = polar()
    line = np.exp(-((r - RIM_AT) / 0.03) ** 2)
    glow = np.where(r > RIM_AT, 0.55 * np.exp(-(r - RIM_AT) / 0.13), 0.55 * np.exp(-(RIM_AT - r) / 0.03))
    return white((line + glow) * (1 - smooth(0.85, 0.99, r)))


def disc():
    """Streaks that wind inwards, brightest near the hole."""
    r, a = polar()
    rng = np.random.default_rng(7)
    light = np.zeros_like(r)
    for k in range(1, 9):                          # arms of different counts, all wound the same way
        turns = a * k + 7.0 * np.log(np.maximum(r, 0.05)) * (1 + 0.15 * k) + rng.uniform(0, 6.28)
        light += rng.uniform(0.4, 1.0) * (0.5 + 0.5 * np.cos(turns)) ** 3
    light = light / light.max()
    body = smooth(0.30, 0.40, r) * (1 - smooth(0.45, 0.98, r)) ** 1.2
    return white(body * (0.25 + 1.1 * light))


def make_effect(work, out):
    for slot, image in ((CORE, core()), (RIM, rim()), (DISC, disc())):
        png = os.path.join(work, f'psg_{slot:04X}.png')
        save(png, image)
        pack(slot, png, FX_DONOR, out)


def make_model(work, out, blender, quick, bake):
    model = os.path.join(work, 'model')
    if bake:
        subprocess.run([blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(HERE, 'blender', 'psg_model.py'), '--', model, *(['--quick'] if quick else [])], check=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    subprocess.run([unpack, 'pack', os.path.join(GAME, 'PackedSegFile'), ','.join(f'{d[k]:X}' for d in (FP, TP) for k in ('n64', 'mesh')), work], check=True)
    file = lambda n: os.path.join(work, f'file_{n:04X}.bin')
    for d in (FP, TP):
        tool('glb2xbla.py', os.path.join(model, d['glb']), '--template-n64', file(d['n64']), '--template-mesh', file(d['mesh']),
             '--mesh-id', f'{d["new_mesh"]:X}', '--file-id', f'{d["new_n64"]:X}', '-o', out)
    png = os.path.join(model, 'psg.png')
    w, h, data = read_png(png)
    if w != 1024:  # a --quick bake: each texel doubled
        png = os.path.join(work, 'psg_1024.png')
        image = np.frombuffer(bytes(data), np.uint8).reshape(h, w, 4)
        write_png(png, 1024, 1024, image.repeat(1024 // h, 0).repeat(1024 // w, 1).tobytes())
    pack(GUN_SLOT, png, GUN_DONOR, out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('work')
    p.add_argument('--install')
    p.add_argument('--blender')
    p.add_argument('--quick', action='store_true')
    p.add_argument('--no-bake', action='store_true')
    a = p.parse_args()
    out = os.path.join(a.work, 'files')
    os.makedirs(out, exist_ok=True)
    make_effect(a.work, out)
    if a.blender or a.no_bake: make_model(a.work, out, a.blender, a.quick, not a.no_bake)
    if a.install:
        for name in sorted(os.listdir(out)):
            shutil.copy2(os.path.join(out, name), os.path.join(a.install, name))
            print('installed', name)


if __name__ == '__main__':
    main()
