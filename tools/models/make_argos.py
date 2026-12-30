# The Argos R1 (weapon 0x3A, src/pd_argos.h): its launcher, and the spider that it launches.
#
#   python make_argos.py <work dir> --blender <blender.exe> [--quick] [--no-bake] [--only launcher|spider] [--install <override dir>]
#
# (--quick: a coarse bake for trying things. --no-bake: packs the models that are already in <work dir>.)
#
#      slot    what                                             format and size like
#      0xF9B   the launcher                                     0x15C9 (the Shotgun's)
#      0xF9C   the spider                                       0x15C9
#
# blender/argos_model.py makes the launcher; glb2xbla.py turns it into files 0x318-0x31B on the Tranquilizer's skeletons
# (first person 0x4BC, mesh 0x9D8; third person and pickup 0x361, mesh 0x83B).
# blender/argos_spider_model.py makes the spider. It is no model of the game: its faces go to src/pd_argos_mesh.h, and
# the game code draws them.
import json
import os
import subprocess
import sys

import gun_build as gun

FP = dict(n64=0x4BC, mesh=0x9D8, new_n64=0x318, new_mesh=0x319)
TP = dict(n64=0x361, mesh=0x83B, new_n64=0x31A, new_mesh=0x31B)
HEADER = os.path.join(gun.HERE, '..', '..', 'src', 'pd_argos_mesh.h')


def make_spider(a, out):
    folder = os.path.join(a.work, 'spider')
    if not a.no_bake:
        subprocess.run([a.blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(gun.HERE, 'blender', 'argos_spider_model.py'), '--', folder, *(['--quick'] if a.quick else [])], check=True)
    gun.pack(0xF9C, os.path.join(folder, 'spider.png'), 0x15C9, out)
    parts = json.load(open(os.path.join(folder, 'spider.json')))
    lines = ['// The spider of the Argos R1: made by tools/models/make_argos.py, not by hand.',
             '// Each part is a list of faces with four corners: x (left), y (up), z (ahead), and its place in the texture, s and t.',
             '// argos_spider_model.py says where each part has its origin.', '#pragma once', '', 'namespace pd::argos {', '',
             'struct MeshFace {', '  float corner[4][5];', '};', '']
    for part, faces in parts.items():
        lines.append(f'inline constexpr MeshFace k{part.capitalize()}Mesh[{len(faces)}] = {{')
        for face in faces:
            # Blender counts the picture's height from the bottom, the game from the top.
            face = [[x, y, z, u, round(1 - v, 4)] for x, y, z, u, v in face]
            face = (face + [face[-1]] * 2)[:4]      # a triangle: its last corner twice
            # The game's quads: the two lower corners from left to right, then the two upper ones.
            lines.append('    {{' + ', '.join('{' + ', '.join(f'{x:g}f' if '.' in f'{x:g}' else f'{x:g}.0f' for x in corner) + '}' for corner in (face[0], face[1], face[3], face[2])) + '}},')
        lines += ['};', '']
    lines += ['}  // namespace pd::argos', '']
    open(HEADER, 'w', encoding='utf8', newline='\r\n').write('\n'.join(lines))
    print('spider:', {part: len(faces) for part, faces in parts.items()})


def main():
    only = None
    if '--only' in sys.argv:
        k = sys.argv.index('--only')
        only = sys.argv[k + 1]
        del sys.argv[k:k + 2]
    a, out = gun.arguments()
    if only != 'launcher': make_spider(a, out)
    if only != 'spider': gun.make_model(a, out, 'argos', 0xF9B, FP, TP)
    gun.install(a, out)


if __name__ == '__main__':
    main()
