# From a gun's Blender script to its files in the game: the steps that make_phantom.py,
# make_slowgun.py (Chronos) and make_chameleon.py share.
import argparse, os, shutil, struct, subprocess, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from make_shredder import GAME, pack, tool  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

GUN_DONOR = 0x15C9  # the Shotgun's texture: 1024 x 1024 with mips; a new gun's slot is like it
UNPACK = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')


def arguments():
    p = argparse.ArgumentParser()
    p.add_argument('work', help='a folder for everything in between')
    p.add_argument('--install', help='the override folder (game\\DataFiles\\override)')
    p.add_argument('--blender', help='blender.exe; without it no model is made')
    p.add_argument('--quick', action='store_true', help='a small, coarse bake for trying things')
    p.add_argument('--no-bake', action='store_true', help='packs the model that is already in the work folder')
    a = p.parse_args()
    if not os.path.exists(UNPACK): sys.exit(f'{UNPACK} is missing: run tools/models/pdunpack/build.bat first')
    out = os.path.join(a.work, 'files')
    os.makedirs(out, exist_ok=True)
    return a, out


def unpack(numbers, folder):
    os.makedirs(folder, exist_ok=True)
    subprocess.run([UNPACK, 'pack', os.path.join(GAME, 'PackedSegFile'), ','.join(f'{n:X}' for n in numbers), folder], check=True)


def make_model(a, out, name, slot, fp, tp=None, folder='model', extra=()):
    """blender/<name>_model.py makes the model and bakes its texture; glb2xbla.py turns it into game
    meshes, linked by copies of the game gun's N64 files (its skeleton and animations). fp, tp: the
    numbers of the first- and third-person files: n64 and mesh (the game's), new_n64 and new_mesh; and
    node_type, for a model that isn't a gun (glb2xbla.py). Without tp there is only fp, which can be any model.
    folder: where in the work folder the model goes, for a weapon made of several; extra: more arguments for
    the Blender script."""
    model = os.path.join(a.work, folder)
    if not a.no_bake:
        subprocess.run([a.blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(HERE, 'blender', f'{name}_model.py'), '--', model, *(['--quick'] if a.quick else []), *extra], check=True)
    unpack([d[k] for d in (fp, tp) if d for k in ('n64', 'mesh')], a.work)
    file = lambda n: os.path.join(a.work, f'file_{n:04X}.bin')
    for d, view in ((fp, 'fp'), (tp, 'tp')):
        if not d: continue
        tool('glb2xbla.py', os.path.join(model, f'{name}_{view}.glb'), '--template-n64', file(d['n64']), '--template-mesh', file(d['mesh']),
             '--mesh-id', f'{d["new_mesh"]:X}', '--file-id', f'{d["new_n64"]:X}', '-o', out,
             *(['--node-type', f'{d["node_type"]:X}'] if 'node_type' in d else []))
    png = os.path.join(model, f'{name}.png')
    w, h, data = read_png(png)
    if w != 1024:  # a --quick bake: each texel doubled
        png = os.path.join(a.work, f'{name}_1024.png')
        image = np.frombuffer(bytes(data), np.uint8).reshape(h, w, 4)
        write_png(png, 1024, 1024, image.repeat(1024 // h, 0).repeat(1024 // w, 1).tobytes())
    pack(slot, png, GUN_DONOR, out)


def install(a, out):
    if not a.install: return
    for name in sorted(os.listdir(out)):
        shutil.copy2(os.path.join(out, name), os.path.join(a.install, name))
    print(len(os.listdir(out)), 'files installed in', a.install)


def move_part_node(path, part, dz):
    """N64 model file: position node `part` (from the part table: modeldef +8 parts, +12 count, then
    the part numbers) moves dz along z (its data starts with its position, relative to its parent
    node). Part 50 is where a gun's shot and tracer start."""
    d = bytearray(open(path, 'rb').read())
    base = 0x05000000
    u32 = lambda o: struct.unpack('>I', d[o:o + 4])[0]
    parts, count = u32(8) - base, struct.unpack('>h', d[12:14])[0]
    for i in range(count):
        at = parts + count * 4 + i * 2
        if struct.unpack('>H', d[at:at + 2])[0] != part: continue
        node = u32(parts + i * 4) - base
        if struct.unpack('>H', d[node:node + 2])[0] & 0xFF != 0x02: sys.exit(f'part {part} is not a position node')
        rod = u32(node + 4) - base
        z = struct.unpack('>f', d[rod + 8:rod + 12])[0]
        struct.pack_into('>f', d, rod + 8, z + dz)
        open(path, 'wb').write(d)
        print(f'part {part}: z {z:.1f} -> {z + dz:.1f}')
        return
    sys.exit(f'no part {part} in {path}')
