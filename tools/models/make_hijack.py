# The Hijack (weapon 0x3B, src/pd_hijack.h): its model and texture.
#
#   python make_hijack.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--install <override dir>]
#
# blender/hijack_model.py makes the model and bakes its texture, slot 0xF98 (like the Shotgun's 0x15C9: 1024 x
# 1024); glb2xbla.py turns it into files 0x31C-0x31F on the Cyclone's skeletons:
#
#   what                    N64 file (from)    mesh (from)      model number
#   first person            0x31C (0x4BB)      0x31D (0x9D5)
#   third person, pickup    0x31E (0x355)      0x31F (0x834)    0x1A3
#
# Slot 0xF99 is the same texture with amber lights: the 2nd function's (pd_hijack.h kTexSnatch; the game code puts it
# on the gun in the player's own hands, as the Scorpion's).
#
# Its beams, its lights and what it has caught are drawn by the game code.
import os

import numpy as np

import gun_build as gun
from make_shredder import save
from recolour import read_png

FP = dict(n64=0x4BB, mesh=0x9D5, new_n64=0x31C, new_mesh=0x31D)
TP = dict(n64=0x355, mesh=0x834, new_n64=0x31E, new_mesh=0x31F)


def amber(image):
    """Every strong blue becomes amber, as bright as it was; the greys (steel is a little blue) stay."""
    rgb = image[..., :3]
    high, low = rgb.max(-1), rgb.min(-1)
    strong = (high - low) / np.maximum(high, 1e-6)
    blue = (rgb[..., 2] >= rgb[..., 0]) & (rgb[..., 2] >= rgb[..., 1])
    t = np.clip((np.where(blue, strong, 0) - 0.14) / 0.2, 0, 1)[..., None]
    full = np.array((1.0, 0.50, 0.04))
    out = image.copy()
    out[..., :3] = rgb * (1 - t) + high[..., None] * (1 - strong[..., None] * (1 - full)) * t
    return out


def main():
    a, out = gun.arguments()
    if a.blender or a.no_bake:
        gun.make_model(a, out, 'hijack', 0xF98, FP, TP)
        w, h, data = read_png(os.path.join(a.work, 'hijack_1024.png' if a.quick else 'model/hijack.png'))
        png = os.path.join(a.work, 'hijack_amber.png')
        save(png, amber(np.frombuffer(bytes(data), np.uint8).reshape(h, w, 4) / 255.0))
        gun.pack(0xF99, png, gun.GUN_DONOR, out)
    gun.install(a, out)


if __name__ == '__main__':
    main()
