# The Pulsar DD-4E (weapon 0x4E, src/pd_pulsar.h): its textures and its model.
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
# The orb's shape is made by the game code (src/main.cpp PulsarBall).
import argparse, os, shutil, subprocess

import numpy as np

import make_shredder as shredder
from recolour import read_png, write_png

# Each function's colours, as the Shredder's DEEP, LIGHT and WHITE: the edge, halfway, the core.
COLOURS = {
    'timed': ((1.0, 0.76, 0.05), (1.0, 0.92, 0.42), (1.0, 1.0, 0.90)),
    'proximity': ((0.10, 0.92, 0.22), (0.50, 1.0, 0.55), (0.93, 1.0, 0.94)),
}


def orb_skin(colours):
    """The orb's skin (pd_pulsar.h kSkin...), a quarter for each thing:
      top left      a polished dark ball, lit from above: the plates take their shine from it
      top right     the ball of light inside
      bottom left   a plate's side: lit by the light at its foot (the top), metal at its edge
      bottom right  a brighter ball, for the studs"""
    deep, light, white = (np.array(c) for c in colours)
    y, x = (np.mgrid[0:64, 0:64] - 31.5) / (0.22 * 128)       # -1 to 1 over the ball
    r = np.hypot(x, y)
    up, side = -y, x
    bump = lambda v, at, wide: np.exp(-((v - at) / wide) ** 2)

    def ball(dark, bright, tint):
        # A dark floor, a sharp horizon, a bright sky low over it, and a lamp up on the left.
        tone = 0.35 + 0.65 * np.clip(up * 6 + 0.6, 0, 1) * np.clip(1.15 - 0.55 * up, 0, 1)
        tone = tone + 1.3 * bump(up, 0.30 + 0.10 * side, 0.13) + 1.2 * bump(np.hypot(side + 0.38, up - 0.62), 0, 0.16)
        c = np.array(dark) + (np.array(bright) - np.array(dark)) * np.clip(tone - 0.35, 0, 2)[..., None] / 2
        # What lies away from us mirrors the orb's own light.
        return c + deep * (np.clip(r - 0.70, 0, 0.5) * tint)[..., None]

    angle = np.arctan2(y, x)
    strands = 0.5 + 0.5 * np.sin(angle * 5 + 9 * r + 1.6 * np.sin(angle * 3 - 7 * r))
    heat = np.clip(1.30 - 0.70 * r + 0.55 * (strands ** 3 - 0.3), 0, 1)[..., None]
    core = np.where(heat < 0.5, deep + (light - deep) * heat * 2, light + (white - light) * (heat * 2 - 1))
    out = np.ones((128, 128, 4))
    out[:64, :64, :3] = ball((0.045, 0.047, 0.055), (0.95, 0.97, 1.0), 0.9)
    out[64:, 64:, :3] = ball((0.12, 0.12, 0.135), (1.0, 1.0, 1.0), 0.5)
    out[:64, 64:, :3] = core
    out[:64, 64:, 3] = np.clip((1.0 - r) * 14, 0, 1)
    down = np.linspace(0, 1, 64)[:, None, None]
    out[64:, :64, :3] = (light * (1 - down) + deep * down) * (1 - 0.85 * down) + np.array((0.07, 0.07, 0.08)) * down
    return np.clip(out, 0, 1)


def make_effects(work, out):
    for i, (name, colours) in enumerate(COLOURS.items()):
        shredder.DEEP, shredder.LIGHT, shredder.WHITE = (np.array(c) for c in colours)
        for slot, image, donor in ((0xD98 + i, shredder.comet(0.20, 0.15), 0x085A), (0xD9A + i, shredder.ring(), 0x000A),
                                   (0xD9E + i, orb_skin(colours), 0x000A)):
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
