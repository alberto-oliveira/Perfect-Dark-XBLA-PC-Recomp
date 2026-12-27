# The Scorpion's own files (weapon 0x4C, src/pd_scorpion.h): its model and its missiles' skin.
#
#   python make_scorpion.py <work dir> [--blender <blender.exe>] [--quick] [--no-bake] [--install <override dir>]
#
# (Without --blender the gun's model is left out. --quick: a small, coarse bake for trying things.
# --no-bake: packs the model that is already in <work dir>.)
#
# 1. The gun: blender/scorpion_model.py makes it and bakes its texture; gun_build.py turns it into game
#    meshes, linked by copies of the Rocket Launcher's N64 files (its skeleton and animations). Its
#    texture is slot 0xD93 (like the Shotgun's 0x15C9: 1024 x 1024).
# 2. Slot 0xD92: the skin of a missile in the air, painted here. The game code turns the missile on a
#    lathe itself (pd_scorpion.h kMissileShape).
#
#   what              N64 file (from)    mesh (from)      model number
#   gun, 1st          0x2B0 (0x388)      0x2B1 (0x9E0)
#   gun, 3rd          0x2B2 (0x35B)      0x2B3 (0x83E)    0x1B0
import os, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gun_build as gb            # noqa: E402
from make_shredder import save    # noqa: E402

FP = dict(n64=0x388, mesh=0x9E0, new_n64=0x2B0, new_mesh=0x2B1)
TP = dict(n64=0x35B, mesh=0x83E, new_n64=0x2B2, new_mesh=0x2B3)
SLOT, SKIN, SKIN_DONOR = 0xD93, 0xD92, 0x000A
# Down the missile's skin, from its tail to its nose: where each part starts, its colour, and whether
# light and shade play on it.
PARTS = ((0.0, (0.05, 0.05, 0.06), True), (0.14, (0.44, 0.47, 0.49), True), (0.24, (0.06, 0.065, 0.07), True), (0.32, (0.50, 0.53, 0.55), True),
         (0.60, (0.06, 0.065, 0.07), True), (0.66, (0.46, 0.49, 0.51), True), (0.72, (0.13, 0.62, 0.08), True), (0.95, (0.60, 1.0, 0.45), False))


def missile_skin():
    v, u = np.mgrid[0:128, 0:128] / 127.0
    out = np.ones((128, 128, 4))
    turn = u * 6.2832
    gloss = 0.55 + 0.45 * np.cos(turn * 2 - 0.8) + 0.8 * np.exp(-((u - 0.30) / 0.03) ** 2) + 0.5 * np.exp(-((u - 0.80) / 0.02) ** 2)
    for start, colour, metal in PARTS:
        here = v >= start
        for c in range(3): out[..., c][here] = (colour[c] * (0.45 + 0.7 * gloss) if metal else np.full_like(u, colour[c]))[here]
    marks = (np.abs(v - 0.46) < 0.03) & ((u * 4 % 1.0) < 0.35)
    out[..., :3][marks] = (0.55, 0.95, 0.35)
    for start, _, _ in PARTS[1:]: out[..., :3] *= (1 - 0.8 * np.exp(-((v - start) / 0.012) ** 2))[..., None]     # dark joints
    return np.clip(out, 0, 1)


def main():
    a, out = gb.arguments()
    png = os.path.join(a.work, 'scorpion_missile.png')
    save(png, missile_skin())
    gb.pack(SKIN, png, SKIN_DONOR, out)
    if a.blender or a.no_bake: gb.make_model(a, out, 'scorpion', SLOT, FP, TP)
    gb.install(a, out)


if __name__ == '__main__':
    main()
