# The Longshot's own model (the sniper: src/pd_sniper.h), made from scratch: blender/longshot_model.py makes it and
# bakes its texture; this turns it into game files.
#
#   python make_sniper.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--install <override dir>]
#
#      what             N64 file (from)   mesh (from)      texture   model number
#      first person     0x28B (0x38C)     0x28C (0xA32)    0xD11                    the Sniper Rifle's
#      pickup           0x28D (0x35F)     0x28E (0x85E)    0xD11     0x19F (a solo-only object)
# src/pd_custom_weapons.h gives the weapon these files.
# (Before, it was the Sniper Rifle painted over: tools/debug-bank/last-looks/make_sniper.py. Its second texture,
# 0xD12, is no longer needed.)
from gun_build import arguments, install, make_model

FP = {'n64': 0x38C, 'mesh': 0xA32, 'new_n64': 0x28B, 'new_mesh': 0x28C}
TP = {'n64': 0x35F, 'mesh': 0x85E, 'new_n64': 0x28D, 'new_mesh': 0x28E}


if __name__ == '__main__':
    a, out = arguments()
    if a.blender or a.no_bake: make_model(a, out, 'longshot', 0xD11, FP, TP)
    install(a, out)
