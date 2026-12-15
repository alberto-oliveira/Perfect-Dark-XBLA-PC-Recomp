# The game files of one custom outfit (docs/plans/outfits.md, src/pd_outfits.h).
#
# An outfit is a copy of one of the game's multiplayer bodies (its donor) with its own
# textures. Outfit slot i (0-15) is made of loose files in the override folder:
#
#   file_<0x2D0 + 2i>.bin  a copy of the donor's N64 body file, its display-list nodes
#                          linked to the mesh below instead of the donor's mesh
#   file_<0x2D1 + 2i>.bin  a copy of the donor's XBLA mesh, its sub-meshes drawing the
#                          outfit's texture slots instead of the donor's textures
#   tex_<0xD40 + 4i + k>.bin/.hdr  the outfit's k-th texture (the k-th texture the donor's
#                          mesh draws, in sub-mesh order), with that texture's size and format
#   outfits.toml           the list of outfits (shared by all slots)
#
# The ids are empty archive ids and texture slots no match loads (the faces use
# 0x2A0-0x2C3 and 0xD20-0xD31, the custom weapons 0x271-0x28E and 0xD01-0xD12).
#
# Usage:
#   python -I tools/outfits/outfit_files.py <slot> --donor <MP body> (--checker |
#          --texture <donor texture hex>=<png> ...) -o <dir> [--name <name>]
#          [--install <override folder> ...]
# A texture not given keeps the donor's own picture (copied into the outfit's slot).
# --checker draws a test pattern on every texture. The PNGs are upright (as textures.py
# exports and recolour scripts write them) at the donor texture's size.
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(os.path.dirname(HERE), 'models')
sys.path.insert(0, MODELS)
from glb2xbla import relink_n64  # noqa: E402
from xbla_format import read_mesh, write_mesh  # noqa: E402

FIRST_FILE = 0x2D0
FIRST_SLOT = 0xD40
SLOTS = 16
TEXTURES_PER_OUTFIT = 4
NODE_DL = 0x18  # a body's display-list nodes link the XBLA mesh at node +2, as a head's


def ids(slot):
    """(N64 body file, mesh file, first texture slot) of outfit slot `slot`."""
    return FIRST_FILE + 2 * slot, FIRST_FILE + 2 * slot + 1, FIRST_SLOT + TEXTURES_PER_OUTFIT * slot


def donors():
    """donors.json: the MP bodies an outfit can be made from ({MP body: {name, n64}})."""
    return {int(k): v for k, v in json.load(open(os.path.join(HERE, 'donors.json')))['bodies'].items()}


def mesh_links(data):
    """The XBLA meshes an N64 model file's display-list nodes link (the node walk of
    glb2xbla.relink_n64): {mesh id: number of links}."""
    base = 0x05000000
    u32 = lambda o: struct.unpack('>I', data[o:o + 4])[0]
    seen, stack, links = set(), [u32(0)], {}
    while stack:
        p = stack.pop()
        while p and p not in seen and 0 <= p - base < len(data):
            seen.add(p)
            o = p - base
            typ, link = struct.unpack('>HH', data[o:o + 4])
            if typ & 0xFF == NODE_DL and link not in (0, 0xFFFF):
                links[link & 0xFFF] = links.get(link & 0xFFF, 0) + 1
            child = u32(o + 0x14)
            if child: stack.append(child)
            p = u32(o + 0x0C)
    return links


def write_outfits_toml(path, outfits):
    lines = ['# Custom outfits (tools/outfits/README.md): outfit i is MP body 64 + i.',
             '# Every PC in a match needs the same list and the same outfit files.']
    for o in outfits:
        text = str(o['name']).replace(chr(92), '').replace('"', "'")
        lines += ['', '[[outfit]]', f'name = "{text}"', f'donor = {int(o["donor"])}']
    with open(path, 'w', encoding='utf-8', newline='\n') as out:
        out.write('\n'.join(lines) + '\n')


def update_outfits_toml(folder, slot, name, donor):
    """outfits.toml in `folder`: outfit `slot` named `name`, made from MP body `donor`. A
    slot not made yet before this one gets a placeholder entry (it draws its donor)."""
    path = os.path.join(folder, 'outfits.toml')
    outfits = tomllib.load(open(path, 'rb')).get('outfit', []) if os.path.exists(path) else []
    while len(outfits) <= slot: outfits.append({'name': f'Outfit {len(outfits) + 1}', 'donor': 16})
    outfits[slot] = {'name': name, 'donor': donor}
    write_outfits_toml(path, outfits)


def main():
    repo = os.path.dirname(os.path.dirname(HERE))
    ap = argparse.ArgumentParser(description='The game files of one custom outfit.')
    ap.add_argument('slot', type=int)
    ap.add_argument('--donor', type=int, required=True, help='the donor MP body number (donors.json)')
    ap.add_argument('--texture', action='append', default=[], metavar='HEX=PNG',
                    help="a new picture for one of the donor's textures, e.g. 13D8=coat.png (upright)")
    ap.add_argument('--checker', action='store_true', help='a test pattern on every texture')
    ap.add_argument('-o', '--out', required=True)
    ap.add_argument('--name', help='the name outfits.toml gives the outfit (default: "Outfit <slot + 1>")')
    ap.add_argument('--install', action='append', default=[])
    ap.add_argument('--unpack', default=os.path.join(os.path.dirname(os.path.dirname(repo)), 'pd-unpack'))
    ap.add_argument('--raw', default=os.path.join(repo, 'game', 'DataFiles', 'Textures.raw'))
    a = ap.parse_args()
    if not 0 <= a.slot < SLOTS: sys.exit(f'the slot must be 0-{SLOTS - 1}')
    d = donors().get(a.donor)
    if not d: sys.exit(f'MP body {a.donor} has no entry in tools/outfits/donors.json')
    n64 = int(d['n64'], 16)
    new_n64, new_mesh, first_tex = ids(a.slot)
    os.makedirs(a.out, exist_ok=True)
    f = lambda n: os.path.join(a.unpack, 'files', f'file_{n:04X}.bin')
    data = open(f(n64), 'rb').read()

    # The donor's mesh (one: the bodies seen so far link a single mesh).
    links = mesh_links(data)
    if len(links) != 1: sys.exit(f'file 0x{n64:04X} links {len(links)} meshes ({links}): one is supported')
    mesh_id = next(iter(links))
    mesh = read_mesh(open(f(mesh_id), 'rb').read())

    # Its textures, in sub-mesh order, each moved to one of the outfit's slots.
    textures = []
    for s in mesh['subs']:
        t = s['texture'] & 0x7FFF
        if t not in textures: textures.append(t)
    if len(textures) > TEXTURES_PER_OUTFIT:
        sys.exit(f'mesh 0x{mesh_id:04X} draws {len(textures)} textures: at most {TEXTURES_PER_OUTFIT} fit a slot')
    slot_of = {t: first_tex + k for k, t in enumerate(textures)}
    for s in mesh['subs']:
        s['texture'] = (s['texture'] & 0x8000) | slot_of[s['texture'] & 0x7FFF]
    open(os.path.join(a.out, f'file_{new_mesh:04X}.bin'), 'wb').write(write_mesh(mesh))

    # The N64 body file, linked to the new mesh.
    relinked, changed = relink_n64(data, new_mesh, mesh_id, node_types=(NODE_DL,))
    if not changed: sys.exit(f'file 0x{n64:04X} has no link to mesh 0x{mesh_id:04X}')
    open(os.path.join(a.out, f'file_{new_n64:04X}.bin'), 'wb').write(relinked)

    # The textures: a given picture, the checker, or the donor's own.
    given = {}
    for item in a.texture:
        key, _, png = item.partition('=')
        given[int(key, 16)] = png
    unknown = set(given) - set(textures)
    if unknown: sys.exit(f'mesh 0x{mesh_id:04X} draws no texture {", ".join(f"{t:04X}" for t in unknown)}')
    names = [f'file_{new_n64:04X}.bin', f'file_{new_mesh:04X}.bin']
    for t in textures:
        slot = slot_of[t]
        tmp = tempfile.mkdtemp(prefix='pdoutfit_')
        if a.checker:
            image = ['--checker']
        elif t in given:
            # texpack.py takes the picture as the game stores it (upside down); ours is upright.
            from PIL import Image
            stored = os.path.join(tmp, f'tex_{t:04X}.png')
            Image.open(given[t]).transpose(Image.FLIP_TOP_BOTTOM).save(stored)
            image = [stored]
        else:  # the donor's own picture (textures.py exports it as stored)
            subprocess.check_call([sys.executable, '-I', os.path.join(MODELS, 'textures.py'), a.raw,
                                   os.path.join(a.unpack, 'tex'), tmp, f'{t:X}'], stdout=subprocess.DEVNULL)
            image = [os.path.join(tmp, f'tex_{t:04X}.png')]
        subprocess.check_call([sys.executable, '-I', os.path.join(MODELS, 'texpack.py'), a.raw, f'{slot:X}', *image,
                               '--slot', f'{t:X}', '-o', os.path.join(a.out, f'tex_{slot:04X}.bin')])
        names += [f'tex_{slot:04X}.bin', f'tex_{slot:04X}.hdr']
    print(f'outfit slot {a.slot} = MP body {64 + a.slot} (donor MP body {a.donor}, {d["name"]}): N64 file '
          f'0x{new_n64:04X} ({changed} links), mesh 0x{new_mesh:04X}, textures '
          + ', '.join(f'0x{t:04X} -> 0x{slot_of[t]:04X}' for t in textures))

    label = a.name or f'Outfit {a.slot + 1}'
    update_outfits_toml(a.out, a.slot, label, a.donor)
    for folder in a.install:
        os.makedirs(folder, exist_ok=True)
        for name in names:
            shutil.copy(os.path.join(a.out, name), os.path.join(folder, name))
        update_outfits_toml(folder, a.slot, label, a.donor)
        print('installed in', folder)


if __name__ == '__main__':
    main()
