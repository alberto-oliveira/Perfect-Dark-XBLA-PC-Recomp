# The Beetle (weapon 0x3E, src/pd_beetle.h): the perch in the hand, and the beetle as it flies.
#
#   python make_beetle.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--only gun|loose] [--install <override dir>]
#
# (--quick: a coarse bake for trying things. --no-bake: packs the models that are already in <work dir>.)
#
#      slot    what                                             format and size like
#      0xF9F   the gun                                          0x15C9 (the Shotgun's)
#      0xFA0   the beetle in the world                          0x15C9
#
# blender/beetle_model.py makes both. glb2xbla.py turns the gun into files 0x324-0x327 on the Mauler's skeletons (first
# person 0x4CB, mesh 0xA2E; third person and pickup 0x34A, mesh 0x850). The flying beetle is no model of the game: its faces go
# to src/pd_beetle_mesh.h, and the game code draws them.
import json
import os
import subprocess
import sys

import gun_build as gun

FP = dict(n64=0x4CB, mesh=0xA2E, new_n64=0x324, new_mesh=0x325)
TP = dict(n64=0x34A, mesh=0x850, new_n64=0x326, new_mesh=0x327)
HEADER = os.path.join(gun.HERE, '..', '..', 'src', 'pd_beetle_mesh.h')
NAMES = {'body': 'kBodyMesh', 'case_l': 'kLeftCaseMesh', 'case_r': 'kRightCaseMesh'}


def make_loose(a, out):
    folder = os.path.join(a.work, 'model')
    if not a.no_bake:
        subprocess.run([a.blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(gun.HERE, 'blender', 'beetle_model.py'), '--', folder, '--loose', *(['--quick'] if a.quick else [])], check=True)
    gun.pack(0xFA0, os.path.join(folder, 'beetle_loose.png'), 0x15C9, out)
    parts = json.load(open(os.path.join(folder, 'beetle_loose.json')))
    lines = ['// The flying Beetle: made by tools/models/make_beetle.py, not by hand.',
             '// Each part is a list of faces with four corners: x (left), y (up), z (ahead), about the middle of its body, and the',
             '// place in the texture, s and t.',
             '#pragma once', '', 'namespace pd::beetle {', '', 'struct MeshFace {', '  float corner[4][5];', '};']
    for part, faces in parts.items():
        lines += ['', f'inline constexpr MeshFace {NAMES[part]}[{len(faces)}] = {{']
        for face in faces:
            # Blender counts the picture's height from the bottom, the game from the top.
            face = [[x, y, z, u, round(1 - v, 4)] for x, y, z, u, v in face]
            face = (face + [face[-1]] * 2)[:4]      # a triangle: its last corner twice
            # The game's quads: the two lower corners from left to right, then the two upper ones.
            lines.append('    {{' + ', '.join('{' + ', '.join(f'{x:g}f' if '.' in f'{x:g}' else f'{x:g}.0f' for x in corner) + '}' for corner in (face[0], face[1], face[3], face[2])) + '}},')
        lines.append('};')
    lines += ['', '}  // namespace pd::beetle', '']
    open(HEADER, 'w', encoding='utf8', newline='\r\n').write('\n'.join(lines))
    print('beetle:', sum(len(f) for f in parts.values()), 'faces')


def main():
    only = None
    if '--only' in sys.argv:
        k = sys.argv.index('--only')
        only = sys.argv[k + 1]
        del sys.argv[k:k + 2]
    a, out = gun.arguments()
    if only != 'gun': make_loose(a, out)
    if only != 'loose': gun.make_model(a, out, 'beetle', 0xF9F, FP, TP)
    gun.install(a, out)


if __name__ == '__main__':
    main()
