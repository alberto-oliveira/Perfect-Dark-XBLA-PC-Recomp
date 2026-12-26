# The Thunder Fence's gun (weapon 0x4B, src/pd_fence.h).
#
#   python make_fence.py <work folder> --install <override folder> [--blender <blender.exe>] [--quick]
#
# (--quick: a small, coarse bake for trying things out. --no-bake: the model from an earlier bake.)
#
# blender/fence_model.py makes it and bakes its texture; glb2xbla.py turns it into files 0x2CC-0x2CF on
# the Devastator's skeletons (first person 0x389, third person 0x35C). Its texture is slot 0xD90 (like
# the Shotgun's 0x15C9: 1024 x 1024). Slot 0xD91 is the skin of the mines in the world, which the game
# code turns on a lathe itself (src/main.cpp FenceNodeShape).
#
# Files whose names start with tex_ and file_ go into the override folder
# (assets\\DataFiles\\override); nothing else there is touched.
import argparse, os, shutil, subprocess, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from make_shredder import GAME, pack, save, tool  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

GUN_SLOT, GUN_DONOR = 0xD90, 0x15C9
NODE_SLOT, NODE_DONOR = 0xD91, 0x000A
# Down the mine's skin (src/pd_fence.h kNodeShape says how far down each of its rings is): where each
# material starts, its colour, and whether light and shade play on it.
NODE = ((0.0, (0.17, 0.18, 0.21), True), (0.30, (0.52, 0.54, 0.60), True), (0.55, (0.92, 0.97, 1.0), False),
        (0.65, (0.34, 0.36, 0.41), True), (0.90, (0.95, 0.99, 1.0), False))
FP = dict(glb='fence_fp.glb', n64=0x389, mesh=0x9DD, new_n64=0x2CC, new_mesh=0x2CD)
TP = dict(glb='fence_tp.glb', n64=0x35C, mesh=0x836, new_n64=0x2CE, new_mesh=0x2CF)


def node_skin():
    """A mine: down the picture from its rim over its lid and lamp up the antenna; across: round it."""
    v, u = np.mgrid[0:128, 0:128] / 127.0
    out = np.ones((128, 128, 4))
    # Bands of light, as on polished metal: two strong ones and thin ones between them.
    turn = u * 6.2832
    gloss = 0.55 + 0.45 * np.cos(turn * 2 - 0.8) + 0.9 * np.exp(-((u - 0.30) / 0.03) ** 2) + 0.6 * np.exp(-((u - 0.80) / 0.02) ** 2)
    for start, colour, metal in NODE:
        here = v >= start
        for c in range(3): out[..., c][here] = (colour[c] * (0.45 + 0.75 * gloss) if metal else np.full_like(u, colour[c]))[here]
    # White marks round the rim, and three dark slots in the lid.
    marks = (np.abs(v - 0.14) < 0.035) & ((u * 6 % 1.0) < 0.30)
    out[..., :3][marks] = (0.86, 0.88, 0.92)
    slots = (v > 0.36) & (v < 0.49) & ((u * 3 % 1.0) < 0.16)
    out[..., :3][slots] = (0.03, 0.03, 0.04)
    for start, _, _ in NODE[1:]: out[..., :3] *= (1 - 0.85 * np.exp(-((v - start) / 0.014) ** 2))[..., None]     # dark joints
    return np.clip(out, 0, 1)


def make_model(work, out, blender, quick, bake):
    model = os.path.join(work, 'model')
    if bake:
        subprocess.run([blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(HERE, 'blender', 'fence_model.py'), '--', model, *(['--quick'] if quick else [])], check=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    subprocess.run([unpack, 'pack', os.path.join(GAME, 'PackedSegFile'), ','.join(f'{d[k]:X}' for d in (FP, TP) for k in ('n64', 'mesh')), work], check=True)
    file = lambda n: os.path.join(work, f'file_{n:04X}.bin')
    for d in (FP, TP):
        tool('glb2xbla.py', os.path.join(model, d['glb']), '--template-n64', file(d['n64']), '--template-mesh', file(d['mesh']),
             '--mesh-id', f'{d["new_mesh"]:X}', '--file-id', f'{d["new_n64"]:X}', '-o', out)
    png = os.path.join(model, 'fence.png')
    w, h, data = read_png(png)
    if w != 1024:  # a --quick bake: each texel doubled
        png = os.path.join(work, 'fence_1024.png')
        image = np.frombuffer(bytes(data), np.uint8).reshape(h, w, 4)
        write_png(png, 1024, 1024, image.repeat(1024 // h, 0).repeat(1024 // w, 1).tobytes())
    pack(GUN_SLOT, png, GUN_DONOR, out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('work')
    p.add_argument('--install')
    p.add_argument('--blender', default='blender')
    p.add_argument('--quick', action='store_true')
    p.add_argument('--no-bake', action='store_true')
    a = p.parse_args()
    out = os.path.join(a.work, 'files')
    os.makedirs(out, exist_ok=True)
    png = os.path.join(a.work, 'fence_node.png')
    save(png, node_skin())
    pack(NODE_SLOT, png, NODE_DONOR, out)
    make_model(a.work, out, a.blender, a.quick, not a.no_bake)
    if a.install:
        for name in sorted(os.listdir(out)):
            shutil.copy2(os.path.join(out, name), os.path.join(a.install, name))
            print('installed', name)


if __name__ == '__main__':
    main()
