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
# Its beams, its lights and what it has caught are drawn by the game code.
import gun_build as gun

FP = dict(n64=0x4BB, mesh=0x9D5, new_n64=0x31C, new_mesh=0x31D)
TP = dict(n64=0x355, mesh=0x834, new_n64=0x31E, new_mesh=0x31F)


def main():
    a, out = gun.arguments()
    if a.blender or a.no_bake: gun.make_model(a, out, 'hijack', 0xF98, FP, TP)
    gun.install(a, out)


if __name__ == '__main__':
    main()
