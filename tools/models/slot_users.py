# Who draws each texture slot: look here BEFORE a mod takes one over.
#
#   python slot_users.py <unpacked files dir> <image.bin> [first-last ...] [--override <dir>]
#
#     python slot_users.py F:/Workspace/pd-unpack/files tools/re/out/image.bin D00-E9C       every slot in that range
#     python slot_users.py ... --override game/DataFiles/override                            our own slots that clash
#
# It looks in every packed file: the stages (what they load and what their rooms draw), the N64 models (their texture
# lists) and XBLA's meshes (one texture a sub-mesh); and in the program itself, for its lists of textures (12 bytes
# each, as a model's). "free" = none of them names it. A slot can still be resident (loaded at start-up, so that it
# can't be taken over): the game's log says so, "texture slot 0x.... is resident".
import glob
import os
import re
import struct
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'maps')]
from pdmap.bg import G_TEXCMD, BgFile
from pdmap.stages import ARENAS

LAST = 5746                                       # Textures.raw has 5747
ARENA = {a.stage: a.name for a in ARENAS}
ARENA.update({0x2C: 'solo Villa', 0x1D: 'Chicago', 0x2F: 'Area 51', 0x2D: 'Carrington Institute'})   # src/pd_stages.h
G_STAGES, STAGES, STAGE_SIZE = 0x5C2790, 61, 0x38  # the game's stage table in the image: +0 stage number, +8 bg file


def stage_names(image):
    """{bg file: the stages that use it}. A stage's NUMBER is not its file's: Ravine is stage 0x17 with file 0x004."""
    names = defaultdict(list)
    for i in range(STAGES):
        at = G_STAGES + i * STAGE_SIZE
        stage, file = struct.unpack('>H', image[at:at + 2])[0], struct.unpack('>H', image[at + 8:at + 10])[0]
        names[file].append(ARENA.get(stage, f'0x{stage:02X}, not an arena online'))
    return names


def stage_textures(data):
    bg = BgFile.parse(data)
    if len(bg.rooms) < 2 or not bg.textures: raise ValueError
    found = set(bg.textures)
    for room in bg.room_gfx.values():
        for _, commands in room.dls:
            found |= {w1 & 0xFFFF for w0, w1 in commands if w0 >> 24 == G_TEXCMD}
    return {t for t in found if t <= LAST}


def model_textures(data):
    count, start = struct.unpack('>hI', data[0x16:0x1C])
    start -= 0x05000000                           # pointers in a model file are 0x05000000 + offset
    if not 0 < count < 200 or not 0x1C <= start <= len(data) - count * 12: raise ValueError
    numbers = [struct.unpack('>I', data[start + i * 12:start + i * 12 + 4])[0] for i in range(count)]
    return {n for n in numbers if n <= LAST}      # (the others point into the file)


def mesh_textures(data):
    verts, at_verts, at_indices, subs, at_subs, bones = struct.unpack('>6I', data[:24])
    size = 48 if bones else 36
    if not 0 < subs < 100 or bones > 200 or at_subs + subs * 12 > len(data) or at_verts + verts * size > len(data): raise ValueError
    return {struct.unpack('>I', data[at_subs + i * 12 + 8:at_subs + i * 12 + 12])[0] & 0xFFFF for i in range(subs)}


def program_textures(image):
    """Lists of {u32 number, u8 width, u8 height, ...}, 12 bytes each: two or more in a row that look like one."""
    found, at = set(), 0
    good = lambda a: image[a:a + 2] == b'\0\0' and 0 < struct.unpack('>I', image[a:a + 4])[0] <= LAST and \
        4 <= image[a + 4] <= 128 and 4 <= image[a + 5] <= 128 and image[a + 6] <= 6 and image[a + 7] <= 4 and image[a + 8] <= 3
    for at in range(0, len(image) - 24, 4):
        if good(at) and good(at + 12): found |= {struct.unpack('>I', image[a:a + 4])[0] for a in (at, at + 12)}
    return found


def main():
    args = sys.argv[1:]
    ours = None
    if '--override' in args:
        i = args.index('--override')
        ours = {int(m[1], 16) for m in (re.search(r'tex_([0-9A-F]{4})\.', p) for p in glob.glob(args[i + 1] + '/tex_*')) if m}
        del args[i:i + 2]
    image = open(args[1], 'rb').read()
    stages, users, seen = stage_names(image), defaultdict(list), defaultdict(int)
    for path in sorted(glob.glob(args[0] + '/file_*.bin')):
        number = int(path[-8:-4], 16)
        data = open(path, 'rb').read()
        for kind, read in (('stage', stage_textures), ('model', model_textures), ('mesh', mesh_textures)):
            try:
                found = read(data)
            except Exception:
                continue                          # not a file of this kind
            seen[kind] += 1
            for t in found: users[t].append(f"{kind} file {number:03X}" + (f" ({'; '.join(stages[number])})" if kind == 'stage' else ''))
            break
    for t in program_textures(image): users[t].append('program')
    print(f"read {seen['stage']} stages, {seen['model']} models, {seen['mesh']} meshes")
    wanted = [n for r in args[2:] for n in range(int(r.split('-')[0], 16), int(r.split('-')[-1], 16) + 1)] or sorted(ours or [])
    run = []
    def flush():
        if run: print(f'0x{run[0]:04X}-0x{run[-1]:04X}  free ({len(run)})')
        run.clear()
    for t in wanted:
        if run and (users[t] or t != run[-1] + 1): flush()
        if users[t]: print(f"0x{t:04X}{' OURS' if ours and t in ours else ''}  " + ', '.join(users[t][:8]) + (' ...' if len(users[t]) > 8 else ''))
        else: run.append(t)
    flush()


if __name__ == '__main__':
    main()
