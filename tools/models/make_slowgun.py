# Chronos (src/pd_slow.h): its model, its texture and its violet muzzle flash.
#
#   python make_slowgun.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--install <override dir>]
#
# (--quick: a small, coarse bake for trying things. --no-bake: packs the model that is already in
# <work dir>.)
#
# 1. The model: blender/chronos_model.py makes it and bakes its texture; gun_build.py turns it into
#    game meshes, linked by copies of the DY357 Magnum's N64 files (its skeleton and animations):
#      what                     N64 file (from)   mesh (from)      model number
#      first person             0x27F (0x4BD)     0x280 (0x9DA)
#      third person, pickup     0x281 (0x34B)     0x282 (0x83C)    0x1A1 (pd_custom_weapons.h)
#    Its texture is slot 0xD07 (like the Shotgun's 0x15C9: 1024 x 1024).
# 2. The muzzle flashes become violet, the colour of its shots, and move to the new muzzle:
#      - first person: the flash (part 90, drawn from the N64 display list) names its texture in the
#        list (`C0580004` + texture number): the Magnum's 0x39B becomes slot 0xD09, a violet copy of
#        it; the part's vertices move forward (patch_model.py --offset), and so does the muzzle
#        (part 50, where the shot and its tracer start);
#      - third person: its chrgunfire node (the flash quad) uses texconfig[0], the orange 0x96A: slot
#        0xD0A, a violet copy of it; it moves forward too.
#
# (Before 2026-12-26 it was a recoloured Magnum; that script is in the history at ffe0191.)
import os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gun_build as gb  # noqa: E402

FP = dict(n64=0x4BD, mesh=0x9DA, new_n64=0x27F, new_mesh=0x280)
TP = dict(n64=0x34B, mesh=0x83C, new_n64=0x281, new_mesh=0x282)
SLOT = 0xD07
MAGNUM_FP_FLASH, MAGNUM_TP_FLASH = 0x39B, 0x96A
SLOT_FP_FLASH, SLOT_TP_FLASH = 0xD09, 0xD0A
FLASH_HUE = '275'                   # violet, as the shots' beams (pd_slow_beam_tint, 0xB050FF)
MUZZLE_PART, FLASH_PART = 50, 90
FORWARD = 13.0 - 6.5                # chronos_model.py MUZZLE, and the Magnum's (mesh units)
FP_N64_SCALE, TP_SCALE = 10.0, 7.87  # N64 units in one of them, first and third person


def violet_fp_flash(path):
    """First-person N64 file: the flash's display list names the Magnum's flash texture
    (`C0580004 0000039B`): the violet slot instead."""
    d = bytearray(open(path, 'rb').read())
    old = bytes.fromhex('C0580004') + struct.pack('>I', MAGNUM_FP_FLASH)
    at = d.find(old)
    if at < 0: sys.exit('the first-person flash texture was not found')
    struct.pack_into('>I', d, at + 4, SLOT_FP_FLASH)
    open(path, 'wb').write(d)
    print(f'first-person flash texture 0x{MAGNUM_FP_FLASH:04X} -> 0x{SLOT_FP_FLASH:04X} at 0x{at:X}')


def violet_tp_flash(path, dx):
    """Third-person N64 file: its chrgunfire node (the flash quad) uses texconfig[0]: the
    violet flash slot; the flash moves dx along x, to the new muzzle."""
    d = bytearray(open(path, 'rb').read())
    base = 0x05000000
    u32 = lambda o: struct.unpack('>I', d[o:o + 4])[0]
    seen, stack, done = set(), [u32(0)], False
    while stack:
        p = stack.pop()
        while p and p not in seen and 0 <= p - base < len(d):
            seen.add(p); o = p - base
            if struct.unpack('>H', d[o:o + 2])[0] & 0xFF == 0x0C:  # chrgunfire
                rod = u32(o + 4) - base
                tc = u32(rod + 24) - base
                old = struct.unpack('>i', d[tc:tc + 4])[0]
                struct.pack_into('>i', d, tc, SLOT_TP_FLASH)
                x = struct.unpack('>f', d[rod:rod + 4])[0]
                struct.pack_into('>f', d, rod, x + dx)
                print(f'third-person flash: texture 0x{old:04X} -> 0x{SLOT_TP_FLASH:04X}, x {x:.1f} -> '
                      f'{struct.unpack(">f", d[rod:rod + 4])[0]:.1f}')
                done = True
            child = u32(o + 0x14)
            if child: stack.append(child)
            p = u32(o + 0x0C)
    if not done: sys.exit('no chrgunfire node in the third-person file')
    open(path, 'wb').write(d)


def main():
    a, out = gb.arguments()
    if not (a.blender or a.no_bake): sys.exit('--blender is missing')
    gb.make_model(a, out, 'chronos', SLOT, FP, TP)

    raw, tex, png = os.path.join(gb.GAME, 'Textures.raw'), os.path.join(a.work, 'tex'), os.path.join(a.work, 'png')
    for f in (tex, png): os.makedirs(f, exist_ok=True)
    numbers = f'{MAGNUM_FP_FLASH:X},{MAGNUM_TP_FLASH:X}'
    gb.subprocess.run([gb.UNPACK, 'tex', raw, numbers, tex], check=True)
    gb.tool('textures.py', raw, tex, png, numbers)
    for slot, donor in ((SLOT_FP_FLASH, MAGNUM_FP_FLASH), (SLOT_TP_FLASH, MAGNUM_TP_FLASH)):
        image = os.path.join(png, f'flash_{slot:04X}.png')
        gb.tool('recolour.py', os.path.join(png, f'tex_{donor:04X}.png'), image, '--flash', '--flash-hue', FLASH_HUE, '--flash-from', '0', '120')
        gb.pack(slot, image, donor, out)
    fp = os.path.join(out, f'file_{FP["new_n64"]:04X}.bin')
    violet_fp_flash(fp)
    gb.tool('patch_model.py', fp, fp, '--offset', str(FLASH_PART), '0', '0', f'{FORWARD * FP_N64_SCALE:.1f}')
    gb.move_part_node(fp, MUZZLE_PART, FORWARD * FP_N64_SCALE)
    violet_tp_flash(os.path.join(out, f'file_{TP["new_n64"]:04X}.bin'), -FORWARD * TP_SCALE)
    gb.install(a, out)


if __name__ == '__main__':
    main()
