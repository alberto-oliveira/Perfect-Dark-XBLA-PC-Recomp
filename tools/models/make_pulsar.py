# The Pulsar (weapon 0x4E, src/pd_pulsar.h): its textures and its model.
#
#   python make_pulsar.py <work dir> [--blender <blender.exe>] [--quick] [--no-bake] [--install <override dir>]
#
# (Without --blender only the effects are made. --quick: a small, coarse bake for trying things out.
# --no-bake: packs the model that is already in <work dir>.)
#
# The shards are the Shredder's, and so are their pictures: the same formulas (make_shredder.py) in the
# colour of the function. A tint in the game can't do it, because it only darkens: blue never turns yellow.
#      slot    what                                      format and size like
#      0xD98   Timed: the bolt, a yellow comet           0x085A (the Mauler's)
#      0xD99   Proximity: the same in green
#      0xD9A   Timed: the wave on a wall, a yellow ring  0x000A (the Laser's glow)
#      0xD9B   Proximity: the same in green
#      0xD9E   Timed: the orb's skin                     0x000A
#      0xD9F   Proximity: the same in green
# The model: blender/pulsar_model.py makes it and bakes its texture, slot 0xD9C (like the Shotgun's 0x15C9:
# 1024 x 1024); glb2xbla.py turns it into files 0x2B4-0x2B7 on the RC-P120's skeletons (first person 0x384,
# third person 0x357).
# The orb is a ball that the game code turns on a lathe (src/main.cpp PulsarDrawOrb).
import argparse, os, shutil, subprocess

import numpy as np

import make_shredder as shredder
from recolour import read_png, write_png

# Each function's colours, as the Shredder's DEEP, LIGHT and WHITE: the edge, halfway, the core.
COLOURS = {
    'timed': ((1.0, 0.76, 0.05), (1.0, 0.92, 0.42), (1.0, 1.0, 0.90)),
    'proximity': ((0.10, 0.92, 0.22), (0.50, 1.0, 0.55), (0.93, 1.0, 0.94)),
}


def orb_skin(light):
    """The orb: down the picture from pole to pole, across it round the ball. Dark metal shells, a wide
    glowing seam round the middle, a thin one near each pole, a lamp on the poles."""
    v, u = np.mgrid[0:128, 0:128] / 127.0
    # Bands of light, as on polished metal, and lighter towards one pole.
    gloss = 0.55 + 0.35 * np.cos(u * 6.2832 * 2 - 0.8) + 0.8 * np.exp(-((u - 0.30) / 0.03) ** 2) + 0.5 * np.exp(-((u - 0.80) / 0.02) ** 2)
    out = np.ones((128, 128, 4))
    for c, base in enumerate((0.20, 0.21, 0.24)): out[..., c] = base * (0.45 + 0.75 * gloss) * (1.15 - 0.3 * v)
    # Joints between the plates: six in each half, set off against each other.
    for half, shift in ((v < 0.5, 0.0), (v >= 0.5, 0.5)):
        joint = half & (np.abs((u * 6 + shift) % 1.0 - 0.5) < 0.045) & (v > 0.20) & (v < 0.80)
        out[..., :3][joint] = (0.03, 0.03, 0.04)
    # Each light sits in a dark groove; its middle is nearly white.
    light = np.array(light)
    for at, wide in ((0.5, 0.045), (0.20, 0.018), (0.80, 0.018), (0.0, 0.06), (1.0, 0.06)):
        d = np.abs(v - at) / wide
        out[..., :3][d < 1.7] = (0.03, 0.03, 0.04)
        core = np.clip(1.2 - d, 0, 1)[..., None]
        out[..., :3] = np.where((d < 1.0)[..., None], light + (1 - light) * core * 0.6, out[..., :3])
    return np.clip(out, 0, 1)


def make_effects(work, out):
    for i, (name, colours) in enumerate(COLOURS.items()):
        shredder.DEEP, shredder.LIGHT, shredder.WHITE = (np.array(c) for c in colours)
        for slot, image, donor in ((0xD98 + i, shredder.comet(0.20, 0.15), 0x085A), (0xD9A + i, shredder.ring(), 0x000A),
                                   (0xD9E + i, orb_skin(colours[0]), 0x000A)):
            png = os.path.join(work, f'pulsar_{slot:04X}.png')
            shredder.save(png, image)
            shredder.pack(slot, png, donor, out)


GUN_SLOT, GUN_DONOR = 0xD9C, 0x15C9
FP = dict(glb='pulsar_fp.glb', n64=0x384, mesh=0xA24, new_n64=0x2B4, new_mesh=0x2B5)
TP = dict(glb='pulsar_tp.glb', n64=0x357, mesh=0x857, new_n64=0x2B6, new_mesh=0x2B7)


def make_model(work, out, blender, quick, bake):
    model = os.path.join(work, 'model')
    if bake:
        subprocess.run([blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(shredder.HERE, 'blender', 'pulsar_model.py'), '--', model, *(['--quick'] if quick else [])], check=True)
    unpack = os.path.join(shredder.HERE, 'pdunpack', 'pdunpack.exe')
    subprocess.run([unpack, 'pack', os.path.join(shredder.GAME, 'PackedSegFile'), ','.join(f'{d[k]:X}' for d in (FP, TP) for k in ('n64', 'mesh')), work], check=True)
    file = lambda n: os.path.join(work, f'file_{n:04X}.bin')
    for d in (FP, TP):
        shredder.tool('glb2xbla.py', os.path.join(model, d['glb']), '--template-n64', file(d['n64']), '--template-mesh', file(d['mesh']),
                      '--mesh-id', f'{d["new_mesh"]:X}', '--file-id', f'{d["new_n64"]:X}', '-o', out)
    png = os.path.join(model, 'pulsar.png')
    w, h, data = read_png(png)
    if w != 1024:  # a --quick bake: each texel doubled
        png = os.path.join(work, 'pulsar_1024.png')
        image = np.frombuffer(bytes(data), np.uint8).reshape(h, w, 4)
        write_png(png, 1024, 1024, image.repeat(1024 // h, 0).repeat(1024 // w, 1).tobytes())
    shredder.pack(GUN_SLOT, png, GUN_DONOR, out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('work')
    p.add_argument('--blender')
    p.add_argument('--quick', action='store_true')
    p.add_argument('--no-bake', action='store_true')
    p.add_argument('--install')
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
