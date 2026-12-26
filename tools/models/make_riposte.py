# The Riposte (weapon 0x49, src/pd_riposte.h): its barrier's texture and its model.
#
#   python make_riposte.py <work dir> [--blender <blender.exe>] [--quick] [--no-bake] [--install <override dir>]
#
# (Without --blender only the barrier's texture is made. --quick: a small, coarse bake for trying
# things. --no-bake: packs the model that is already in <work dir>.)
#
# 1. The barrier's hexagons, slot 0xD88 (format and size like 0x000A, the Laser's glow), painted here
#    from formulas and white: the game code tints them. They repeat in both directions. The beams, rings
#    and sparks of its lance are the Charge Dart Rifle's (0xD84-0xD86, make_dart.py).
#
# 2. The model: blender/riposte_model.py makes it and bakes its texture; glb2xbla.py turns it into
#    game meshes, linked by copies of the K7 Avenger's N64 files (its skeleton and animations):
#      what                     N64 file (from)   mesh (from)      model number
#      first person             0x2C4 (0x4B8)     0x2C5 (0x9C9)
#      third person, pickup     0x2C6 (0x354)     0x2C7 (0x82C)    0x1B9 (pd_custom_weapons.h)
#    Its texture is slot 0xD89 (like the Shotgun's 0x15C9: 1024 x 1024).
#
# Files whose names start with tex_ and file_ go into the override folder
# (assets\DataFiles\override); nothing else there is touched.
import argparse, os, shutil, subprocess, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from make_shredder import GAME, pack, save, smooth, tool  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

HEX, FX_DONOR = 0xD88, 0x000A
ACROSS, DOWN = 5, 4         # hexagon pairs in the texture
GUN_SLOT, GUN_DONOR = 0xD89, 0x15C9
FP = dict(glb='riposte_fp.glb', n64=0x4B8, mesh=0x9C9, new_n64=0x2C4, new_mesh=0x2C5)
TP = dict(glb='riposte_tp.glb', n64=0x354, mesh=0x82C, new_n64=0x2C6, new_mesh=0x2C7)


def hexagons():
    """Bright lines between hexagons, each filled a little, brighter towards its rim. The middles of
    the hexagons are two grids, one shifted by half a cell; a point belongs to the nearest middle."""
    y, x = np.mgrid[0:128, 0:128]
    x, y = (x + 0.5) / 128 * ACROSS, (y + 0.5) / 128 * DOWN * np.sqrt(3)       # a cell: 1 wide, sqrt(3) high
    edge = np.zeros_like(x)
    nearest = np.full_like(x, 9.0)
    for sx, sy in ((0, 0), (0.5, np.sqrt(3) / 2)):
        dx = np.abs((x - sx + 0.5) % 1.0 - 0.5)
        dy = np.abs((y - sy + np.sqrt(3) / 2) % np.sqrt(3) - np.sqrt(3) / 2)
        away = np.hypot(dx, dy)
        out = np.maximum(dx, dx * 0.5 + dy * np.sqrt(3) / 2) * 2                # 0 in its middle, 1 at its rim
        edge = np.where(away < nearest, out, edge)
        nearest = np.minimum(nearest, away)
    alpha = 0.16 + 0.30 * edge ** 3 + 0.75 * smooth(0.80, 0.97, edge)
    return np.dstack([np.ones(alpha.shape + (3,)), np.clip(alpha, 0, 1)])


def make_effect(work, out):
    png = os.path.join(work, f'riposte_{HEX:04X}.png')
    save(png, hexagons())
    pack(HEX, png, FX_DONOR, out)


def make_model(work, out, blender, quick, bake):
    model = os.path.join(work, 'model')
    if bake:
        subprocess.run([blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(HERE, 'blender', 'riposte_model.py'), '--', model, *(['--quick'] if quick else [])], check=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    subprocess.run([unpack, 'pack', os.path.join(GAME, 'PackedSegFile'), ','.join(f'{d[k]:X}' for d in (FP, TP) for k in ('n64', 'mesh')), work], check=True)
    file = lambda n: os.path.join(work, f'file_{n:04X}.bin')
    for d in (FP, TP):
        tool('glb2xbla.py', os.path.join(model, d['glb']), '--template-n64', file(d['n64']), '--template-mesh', file(d['mesh']),
             '--mesh-id', f'{d["new_mesh"]:X}', '--file-id', f'{d["new_n64"]:X}', '-o', out)
    png = os.path.join(model, 'riposte.png')
    w, h, data = read_png(png)
    if w != 1024:  # a --quick bake: each texel doubled
        png = os.path.join(work, 'riposte_1024.png')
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
