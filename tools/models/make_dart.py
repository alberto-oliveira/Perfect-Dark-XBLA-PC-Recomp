# The Charge Dart Rifle (weapon 0x48, src/pd_dart.h): its textures and its model.
#
#   python make_dart.py <work dir> [--blender <blender.exe>] [--quick] [--no-bake] [--install <override dir>]
#
# (Without --blender only the effects are made. --quick: a small, coarse bake for trying things.
# --no-bake: packs the model that is already in <work dir>.)
#
# 1. The effects' textures, painted here from formulas. All white: the game code tints them in the
#    charge level's colour. Transparency makes the shape.
#      slot    what                                                format and size like
#      0xD84   a beam's cross-section, the same all along it       0x000A (the Laser's glow)
#      0xD85   a ring (the death burst)                            0x000A
#      0xD86   a round glow with short rays (sparks, the charge)   0x000A
#
# 2. The model: blender/dart_model.py makes it and bakes its texture; glb2xbla.py turns it into game
#    meshes, linked by copies of the FarSight's N64 files (its skeleton and animations):
#      what                     N64 file (from)   mesh (from)      model number
#      first person             0x2C0 (0x4CE)     0x2C1 (0xA38)
#      third person, pickup     0x2C2 (0x35E)     0x2C3 (0x866)    0x1B8 (pd_custom_weapons.h)
#    Its texture is slot 0xD87 (like the Shotgun's 0x15C9: 1024 x 1024).
#
# Files whose names start with tex_ and file_ go into the override folder
# (assets\DataFiles\override); nothing else there is touched.
import argparse, os, shutil, subprocess, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from make_shredder import GAME, pack, save, smooth, tool  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

BEAM, RING, SPARK, FX_DONOR = 0xD84, 0xD85, 0xD86, 0x000A
GUN_SLOT, GUN_DONOR = 0xD87, 0x15C9
FP = dict(glb='dart_fp.glb', n64=0x4CE, mesh=0xA38, new_n64=0x2C0, new_mesh=0x2C1)
TP = dict(glb='dart_tp.glb', n64=0x35E, mesh=0x866, new_n64=0x2C2, new_mesh=0x2C3)


def white(alpha):
    return np.dstack([np.ones(alpha.shape + (3,)), np.clip(alpha, 0, 1)])


def grid():
    y, x = np.mgrid[0:128, 0:128]
    return (x + 0.5) / 64 - 1, (y + 0.5) / 64 - 1  # -1 to 1


def beam():
    x, _ = grid()
    return white(np.exp(-(x / 0.42) ** 2) * (1 - smooth(0.80, 1.0, np.abs(x))))


def ring():
    x, y = grid()
    r = np.hypot(x, y)
    rim = np.exp(-((r - 0.84) / 0.05) ** 2)
    inside = np.where(r < 0.84, np.exp(-((r - 0.84) / 0.30) ** 2), 0) * 0.45
    return white((rim + inside) * (1 - smooth(0.92, 0.99, r)))


def spark():
    x, y = grid()
    r, angle = np.hypot(x, y), np.arctan2(y, x)
    rays = np.zeros_like(r)
    for at, length, width in ((0.3, 0.95, 0.10), (1.4, 0.7, 0.12), (2.5, 0.9, 0.09), (-2.6, 0.75, 0.12), (-1.6, 0.95, 0.09), (-0.7, 0.7, 0.13)):
        off = np.abs(np.angle(np.exp(1j * (angle - at))))
        side = off * np.maximum(r, 0.05) / (width * np.clip(1 - r / length, 1e-3, 1))
        rays = np.maximum(rays, np.clip(1 - side, 0, 1) * np.clip(1.3 * (1 - r / length), 0, 1))
    return white((np.exp(-(r / 0.20) ** 2) + rays * 0.7 + np.clip(1 - r, 0, 1) ** 2 * 0.5) * (1 - smooth(0.88, 1.0, r)))


def make_effects(work, out):
    for slot, image in ((BEAM, beam()), (RING, ring()), (SPARK, spark())):
        png = os.path.join(work, f'dart_{slot:04X}.png')
        save(png, image)
        pack(slot, png, FX_DONOR, out)


def make_model(work, out, blender, quick, bake):
    model = os.path.join(work, 'model')
    if bake:
        subprocess.run([blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(HERE, 'blender', 'dart_model.py'), '--', model, *(['--quick'] if quick else [])], check=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    subprocess.run([unpack, 'pack', os.path.join(GAME, 'PackedSegFile'), ','.join(f'{d[k]:X}' for d in (FP, TP) for k in ('n64', 'mesh')), work], check=True)
    file = lambda n: os.path.join(work, f'file_{n:04X}.bin')
    for d in (FP, TP):
        tool('glb2xbla.py', os.path.join(model, d['glb']), '--template-n64', file(d['n64']), '--template-mesh', file(d['mesh']),
             '--mesh-id', f'{d["new_mesh"]:X}', '--file-id', f'{d["new_n64"]:X}', '-o', out)
    png = os.path.join(model, 'dart.png')
    w, h, data = read_png(png)
    if w != 1024:  # a --quick bake: each texel doubled
        png = os.path.join(work, 'dart_1024.png')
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
    make_effects(a.work, out)
    if a.blender or a.no_bake: make_model(a.work, out, a.blender, a.quick, not a.no_bake)
    if a.install:
        for name in sorted(os.listdir(out)):
            shutil.copy2(os.path.join(out, name), os.path.join(a.install, name))
            print('installed', name)


if __name__ == '__main__':
    main()
