# The Chameleon's model and its texture (src/pd_chameleon.h).
#
#   python make_chameleon.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--install <override dir>]
#
# (--quick: a small, coarse bake for trying things. --no-bake: packs the model that is already in
# <work dir>.)
#
# blender/chameleon_model.py makes the model and bakes its texture; gun_build.py turns it into game
# meshes, linked by copies of the silenced Falcon 2's N64 files (its skeleton and animations):
#      what                     N64 file (from)   mesh (from)      model number
#      first person             0x283 (0x39C)     0x284 (0x9E5)
#      third person, pickup     0x285 (0x34E)     0x286 (0x844)    0x19E (pd_custom_weapons.h)
# Its texture is slot 0xD0B (like the Shotgun's 0x15C9: 1024 x 1024). The muzzle (part 50, where the
# shot and its tracer start) moves to the longer silencer's end. The silenced Falcon shows no flash.
#
# (Before 2026-12-26 it was a recoloured Falcon; that script is in the history at ffe0191.)
import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gun_build as gb  # noqa: E402

FP = dict(n64=0x39C, mesh=0x9E5, new_n64=0x283, new_mesh=0x284)
TP = dict(n64=0x34E, mesh=0x844, new_n64=0x285, new_mesh=0x286)
SLOT = 0xD0B
FORWARD = 43.0 - 35.47      # chameleon_model.py MUZZLE, and the silenced Falcon's (mesh units)


def main():
    a, out = gb.arguments()
    if not (a.blender or a.no_bake): sys.exit('--blender is missing')
    gb.make_model(a, out, 'chameleon', SLOT, FP, TP)
    gb.move_part_node(os.path.join(out, f'file_{FP["new_n64"]:04X}.bin'), 50, FORWARD * 10.0)  # N64 units
    gb.install(a, out)


if __name__ == '__main__':
    main()
