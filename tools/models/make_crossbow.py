# The Demolition Bow's own models (the Detonator Crossbow in the code: src/pd_crossbow.h), made from scratch:
# blender/crossbow_model.py (the weapon), blender/xbow_bolt_model.py (the bolt it shoots) and blender/detonator_model.py
# (the left hand) make the models and bake their textures; this turns them into game files.
#
#   python make_crossbow.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--only weapon|bolt|detonator]
#                           [--install <override dir>]
#
#      what                     N64 file (from)   mesh (from)      texture   model number
#      weapon, first person     0x310 (0x38D)     0x311 (0x9D2)    0xD95                    the crossbow's
#      weapon, pickup           0x312 (0x360)     0x313 (0x833)    0xD95     0x1AF (a solo-only object)
#      detonator                0x314 (0x393)     0x315 (0xA26)    0xD96                    the remote mine's
#      the bolt that flies      0x316 (0x374)     0x317 (0x832)    0xD97     0x1AC (a solo-only object)
# src/pd_custom_weapons.h gives the weapon its files and the detonator (left_own_file); src/pd_crossbow.h (InstallBolt)
# gives its shot the bolt. The normal crossbow keeps all of its own.
import sys

from gun_build import arguments, install, make_model

FP = {'n64': 0x38D, 'mesh': 0x9D2, 'new_n64': 0x310, 'new_mesh': 0x311}
TP = {'n64': 0x360, 'mesh': 0x833, 'new_n64': 0x312, 'new_mesh': 0x313}
BOLT = {'n64': 0x374, 'mesh': 0x832, 'new_n64': 0x316, 'new_mesh': 0x317}
DETONATOR = {'n64': 0x393, 'mesh': 0xA26, 'new_n64': 0x314, 'new_mesh': 0x315}


if __name__ == '__main__':
    only = sys.argv.pop(sys.argv.index('--only') + 1) if '--only' in sys.argv else None
    if only: sys.argv.remove('--only')
    a, out = arguments()
    if a.blender or a.no_bake:
        if only in (None, 'weapon'): make_model(a, out, 'crossbow', 0xD95, FP, TP, 'weapon')
        if only in (None, 'bolt'): make_model(a, out, 'xbow_bolt', 0xD97, None, BOLT, 'bolt')
        if only in (None, 'detonator'): make_model(a, out, 'detonator', 0xD96, DETONATOR, None, 'detonator', ('xbow', 'tex_0D96'))
    install(a, out)
