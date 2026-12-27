# The Hydra (weapon 0x4D, src/pd_hydra.h): its model and texture.
#
#   python make_hydra.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--install <override dir>]
#
# blender/hydra_model.py makes the model and bakes its texture, slot 0xD94 (like the Shotgun's 0x15C9: 1024 x
# 1024); glb2xbla.py turns it into files 0x2B8-0x2BB on the Callisto's skeletons:
#
#   what                    N64 file (from)    mesh (from)
#   first person            0x2B8 (0x4C6)      0x2B9 (0xA1C)
#   third person, pickup    0x2BA (0x356)      0x2BB (0x84F)
#
# Its shots, motes and the lights of its charge are drawn by the game code, with the Charge Dart's textures.
import gun_build as gun

FP = dict(n64=0x4C6, mesh=0xA1C, new_n64=0x2B8, new_mesh=0x2B9)
TP = dict(n64=0x356, mesh=0x84F, new_n64=0x2BA, new_mesh=0x2BB)


def main():
    a, out = gun.arguments()
    if a.blender or a.no_bake: gun.make_model(a, out, 'hydra', 0xD94, FP, TP)
    gun.install(a, out)


if __name__ == '__main__':
    main()
