# The Drone's own models (src/pd_drone.h), made from scratch: blender/drone_model.py (the drone that flies),
# blender/drone_launcher_model.py (the weapon, with the same drone folded in it) and blender/detonator_model.py (the left
# hand) make the models and bake their textures; this turns them into game files.
#
#   python make_drone.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--only drone|launcher|detonator]
#                        [--install <override dir>]
#
#      what                     N64 file (from)   mesh (from)      texture   model number
#      the drone                0x299 (0x771)     0x29A (0x841)    0xD18     0x1A0 (the CamSpy's own number)
#      launcher, first person   0x271 (0x38A)     0x272 (0xA2F)    0xD19                    the Slayer's
#      launcher, pickup         0x273 (0x35D)     0x274 (0x85D)    0xD19     0x1B1 (a solo-only object of a gun's scale)
#      detonator                0x275 (0x393)     0x276 (0xA26)    0xD1C                    the remote mine's
# src/pd_drone.h (InstallModel) points model 0x1A0 at file 0x299 when the files are there; src/pd_custom_weapons.h
# gives the Drone the launcher's files and the detonator (left_own_file).
# (Before, these were the CamSpy, the Slayer and the detonator painted over: tools/debug-bank/last-looks/make_drone.py.
# Their other textures, 0xD1A and 0xD1B, are no longer needed.)
import sys

from gun_build import arguments, install, make_model

NODE_HEAD = 0x18                # the CamSpy's mesh hangs on this kind of node, as a head's
DRONE = {'n64': 0x771, 'mesh': 0x841, 'new_n64': 0x299, 'new_mesh': 0x29A, 'node_type': NODE_HEAD}
FP = {'n64': 0x38A, 'mesh': 0xA2F, 'new_n64': 0x271, 'new_mesh': 0x272}
TP = {'n64': 0x35D, 'mesh': 0x85D, 'new_n64': 0x273, 'new_mesh': 0x274}
DETONATOR = {'n64': 0x393, 'mesh': 0xA26, 'new_n64': 0x275, 'new_mesh': 0x276}


if __name__ == '__main__':
    only = sys.argv.pop(sys.argv.index('--only') + 1) if '--only' in sys.argv else None
    if only: sys.argv.remove('--only')
    a, out = arguments()
    if a.blender or a.no_bake:
        if only in (None, 'drone'): make_model(a, out, 'drone', 0xD18, DRONE)
        if only in (None, 'launcher'): make_model(a, out, 'drone_launcher', 0xD19, FP, TP, 'launcher')
        if only in (None, 'detonator'): make_model(a, out, 'detonator', 0xD1C, DETONATOR, None, 'detonator', ('drone', 'tex_0D1C'))
    install(a, out)
