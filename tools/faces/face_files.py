# The game files of one photo face (character customization, docs/plans/character-custom.md).
#
# A photo face is an extra head, a "Perfect Head" (the N64's cut Game Boy Camera heads,
# revived by src/pd_perfect_heads.h): a copy of a donor head whose face texture is the
# photo. Face slot i (0-17) is made of three loose files in the override folder:
#
#   file_<0x2A0 + 2i>.bin  a copy of the donor's N64 head file, its display-list nodes
#                          linked to the mesh below instead of the donor's mesh
#   file_<0x2A1 + 2i>.bin  a copy of the donor's XBLA mesh, its face sub-mesh drawing
#                          texture slot 0xD20 + i instead of the donor's face texture
#   tex_<0xD20 + i>.bin/.hdr  the face texture (texture slot 0xD20 + i taken over with the
#                          donor face texture's size and format; mips made)
#
# The ids are empty archive ids and texture slots no match loads (docs/research/
# gun-models.md, "Slot choice"); the custom weapons use 0x271-0x28E and 0xD01-0xD12.
#
# Usage:
#   python -I tools/faces/face_files.py <slot 0-17> (<face.png> | --checker) --donor <head>
#          --unpack F:\Workspace\pd-unpack --raw game\DataFiles\Textures.raw -o <dir>
#          [--name <name>] [--install <override folder> ...] [--shape <mesh.bin>]
# <face.png> is at the donor texture's size (make_face.py writes it); --checker draws a
# test pattern instead. --donor is a head number with an entry in tools/faces/donors.json.
# --shape: a reshaped copy of the donor's mesh (make_head.py writes it): its vertex positions
# and normals replace the copy's, so the face slot gets a head of its own shape.
import argparse
import json
import os
import shutil
import subprocess
import sys
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(os.path.dirname(HERE), 'models')
sys.path.insert(0, MODELS)
from glb2xbla import relink_n64  # noqa: E402
from xbla_format import read_mesh, write_mesh  # noqa: E402

FIRST_FILE = 0x2A0
FIRST_SLOT = 0xD20
GLASSES_TEXTURE = 0x1306  # the sunglasses most heads wear
SLOTS = 18


def ids(slot):
    """(N64 head file, mesh file, texture slot) of face slot `slot`."""
    return FIRST_FILE + 2 * slot, FIRST_FILE + 2 * slot + 1, FIRST_SLOT + slot


def donors():
    return {int(k): v for k, v in json.load(open(os.path.join(HERE, 'donors.json')))['heads'].items()}


def write_faces_toml(path, faces):
    """faces.toml at `path`: the list of faces ({name, donor[, female]}) in slot order.
    `female = true` gives a face a woman's voice in the game (default: a man's)."""
    lines = ["# Photo faces (tools/faces/README.md): face i is head 74 + i, after the game's heads.",
             '# Every PC in a match needs the same list and the same face files.']
    for f in faces:
        text = str(f['name']).replace(chr(92), '').replace('"', "'")  # no backslashes or quotes
        lines += ['', '[[face]]', f'name = "{text}"', f'donor = {int(f["donor"])}']
        if f.get('female'): lines.append('female = true')
    with open(path, 'w', encoding='utf-8', newline='\n') as out:
        out.write('\n'.join(lines) + '\n')


def update_faces_toml(folder, slot, name, donor):
    """faces.toml in `folder`: face `slot` named `name`, made from head `donor`. The list is
    in slot order (face i = head 74 + i); a slot not made yet before this one gets a
    placeholder entry (the game then shows that slot's donor head)."""
    path = os.path.join(folder, 'faces.toml')
    faces = tomllib.load(open(path, 'rb')).get('face', []) if os.path.exists(path) else []
    while len(faces) <= slot: faces.append({'name': f'Face {len(faces) + 1}', 'donor': 17})
    faces[slot] = {'name': name, 'donor': donor, 'female': faces[slot].get('female', False)}
    write_faces_toml(path, faces)


def main():
    ap = argparse.ArgumentParser(description='The game files of one photo face.')
    ap.add_argument('slot', type=int)
    ap.add_argument('image', nargs='?', help='the face texture (PNG at the donor texture size)')
    ap.add_argument('--checker', action='store_true', help='a test pattern instead of an image')
    ap.add_argument('--donor', type=int, required=True, help='the donor head number (donors.json)')
    ap.add_argument('--unpack', required=True, help='pdunpack output (files\\file_XXXX.bin)')
    ap.add_argument('--raw', required=True, help="the game's DataFiles\\Textures.raw")
    ap.add_argument('-o', '--out', required=True)
    ap.add_argument('--name', help='the name faces.toml gives the face (default: "Face <slot + 1>")')
    ap.add_argument('--install', action='append', default=[])
    ap.add_argument('--keep-glasses', action='store_true', help="keep the donor's sunglasses (texture 0x1306)")
    ap.add_argument('--shape', help="a reshaped copy of the donor's mesh: its vertex positions and normals are used")
    a = ap.parse_args()
    if not 0 <= a.slot < SLOTS: sys.exit(f'the slot must be 0-{SLOTS - 1}')
    d = donors().get(a.donor)
    if not d: sys.exit(f'head {a.donor} has no entry in donors.json')
    n64, mesh_id, face_tex = int(d['n64'], 16), int(d['mesh'], 16), int(d['face_texture'], 16)
    new_n64, new_mesh, tex_slot = ids(a.slot)
    os.makedirs(a.out, exist_ok=True)
    f = lambda n: os.path.join(a.unpack, 'files', f'file_{n:04X}.bin')

    # The mesh: the face sub-mesh (the one drawing the donor's face texture) draws the slot.
    mesh = read_mesh(open(f(mesh_id), 'rb').read())
    retextured = 0
    for s in mesh['subs']:
        if s['texture'] & 0x7FFF == face_tex:
            s['texture'] = (s['texture'] & 0x8000) | tex_slot
            retextured += 1
    if not retextured: sys.exit(f'mesh 0x{mesh_id:04X} has no sub-mesh with texture 0x{face_tex:04X}')
    # Most heads wear sunglasses: a sub-mesh drawing texture 0x1306 over the eyes. Unless
    # --keep-glasses, it is collapsed to one triangle with all three corners on the same
    # vertex, which draws nothing; the tables stay as they are (a group the head's display
    # list links keeps its sub-mesh, and no draw is ever empty).
    glasses = 0
    for s in mesh['subs']:
        if s['texture'] & 0x7FFF == GLASSES_TEXTURE and not a.keep_glasses:
            i = 3 * s['first']
            mesh['indices'][i:i + 3] = [mesh['indices'][i]] * 3
            s['count'] = 1
            glasses += 1
    if a.shape:
        shape = read_mesh(open(a.shape, 'rb').read())
        if len(shape['verts']) != len(mesh['verts']):
            sys.exit(f"{a.shape} has {len(shape['verts'])} vertices, the donor's mesh {len(mesh['verts'])}")
        for v, w in zip(mesh['verts'], shape['verts']):
            v['pos'], v['normal'] = w['pos'], w['normal']
    open(os.path.join(a.out, f'file_{new_mesh:04X}.bin'), 'wb').write(write_mesh(mesh))

    # The N64 head file, linked to the new mesh.
    data, changed = relink_n64(open(f(n64), 'rb').read(), new_mesh, mesh_id, node_types=(0x18,))  # head DL nodes
    if not changed: sys.exit(f'file 0x{n64:04X} has no link to mesh 0x{mesh_id:04X}')
    open(os.path.join(a.out, f'file_{new_n64:04X}.bin'), 'wb').write(data)

    # The texture slot, with the donor face texture's size and format.
    if not a.checker and not a.image: sys.exit('give the face image, or --checker')
    image = ['--checker'] if a.checker else [a.image]
    subprocess.check_call([sys.executable, '-I', os.path.join(MODELS, 'texpack.py'), a.raw, f'{tex_slot:X}', *image,
                           '--slot', f'{face_tex:X}', '-o', os.path.join(a.out, f'tex_{tex_slot:04X}.bin')])
    print(f'face slot {a.slot} (donor head {a.donor}): N64 file 0x{new_n64:04X} ({changed} links), '
          f'mesh 0x{new_mesh:04X} ({retextured} sub-mesh retextured, {glasses} sunglasses removed), '
          f'texture slot 0x{tex_slot:04X}' + (f', shape from {os.path.basename(a.shape)}' if a.shape else ''))

    names = [f'file_{new_n64:04X}.bin', f'file_{new_mesh:04X}.bin', f'tex_{tex_slot:04X}.bin',
             f'tex_{tex_slot:04X}.hdr']
    label = a.name or f'Face {a.slot + 1}'
    update_faces_toml(a.out, a.slot, label, a.donor)
    for folder in a.install:
        os.makedirs(folder, exist_ok=True)
        for name in names:
            shutil.copy(os.path.join(a.out, name), os.path.join(folder, name))
        update_faces_toml(folder, a.slot, label, a.donor)
        print('installed in', folder)


if __name__ == '__main__':
    main()
