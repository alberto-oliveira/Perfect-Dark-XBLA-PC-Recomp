# The Swap Mine's own look, two locked halves (src/pd_swap.h): blender/swapmine_model.py makes its model and
# bakes the texture; this turns it into game files.
#
#   python make_swapmine.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--install <override dir>]
#
#      what                     N64 file (from)   mesh (from)      model number
#      first person             0x287 (0x393)     0x288 (0xA26)                    the remote mine's: the mine, and the detonator in the left hand
#      thrown, pickup           0x289 (0x368)     0x28A (0x858)    0x111 (a solo-only object)
#      texture 0xD0D, 1024 x 1024
# (Before, the mine was the remote mine painted over: tools/debug-bank/last-looks/make_swapmine.py. Its second
# texture, 0xD0F, is no longer needed.)
from gun_build import arguments, install, make_model

SLOT = 0xD0D
FP = {'n64': 0x393, 'mesh': 0xA26, 'new_n64': 0x287, 'new_mesh': 0x288}
TP = {'n64': 0x368, 'mesh': 0x858, 'new_n64': 0x289, 'new_mesh': 0x28A}


if __name__ == '__main__':
    a, out = arguments()
    if a.blender or a.no_bake: make_model(a, out, 'swapmine', SLOT, FP, TP)
    install(a, out)
