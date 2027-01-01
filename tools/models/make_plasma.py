# The Plasma Rifle (weapon 0x3F, src/pd_plasma.h): its model and textures.
#
#   python make_plasma.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--install <override dir>]
#
# blender/plasma_model.py makes the model and bakes its texture, slot 0xFA1 (like the Shotgun's 0x15C9: 1024 x
# 1024); glb2xbla.py turns it into files 0x328-0x32B on the AR34's skeletons:
#
#   what                    N64 file (from)    mesh (from)      model number
#   first person            0x328 (0x4B7)      0x329 (0x9C8)
#   third person, pickup    0x32A (0x351)      0x32B (0x82A)    0x1AD
#
# Slot 0xFA2 is the same texture with dark green lights: the 2nd function's (pd_plasma.h kTexSniper; the game code puts
# it on the gun in the player's own hands, as the Scorpion's).
import os

import numpy as np

import gun_build as gun
from make_shredder import save
from recolour import read_png

FP = dict(n64=0x4B7, mesh=0x9C8, new_n64=0x328, new_mesh=0x329)
TP = dict(n64=0x351, mesh=0x82A, new_n64=0x32A, new_mesh=0x32B)


def deep(image):
    """Every strong green becomes the sniper's: darker, and a little towards blue. The greys stay."""
    rgb = image[..., :3]
    high, low = rgb.max(-1), rgb.min(-1)
    strong = np.where(rgb[..., 1] >= high, (high - low) / np.maximum(high, 1e-6), 0)
    t = np.clip((strong - 0.14) / 0.2, 0, 1)[..., None]
    out = image.copy()
    out[..., :3] = rgb * (1 - t) + rgb * np.array((0.10, 0.46, 0.34)) * t
    return out


def main():
    a, out = gun.arguments()
    if a.blender or a.no_bake:
        gun.make_model(a, out, 'plasma', 0xFA1, FP, TP)
        w, h, data = read_png(os.path.join(a.work, 'plasma_1024.png' if a.quick else 'model/plasma.png'))
        png = os.path.join(a.work, 'plasma_deep.png')
        save(png, deep(np.frombuffer(bytes(data), np.uint8).reshape(h, w, 4) / 255.0))
        gun.pack(0xFA2, png, gun.GUN_DONOR, out)
    gun.install(a, out)


if __name__ == '__main__':
    main()
