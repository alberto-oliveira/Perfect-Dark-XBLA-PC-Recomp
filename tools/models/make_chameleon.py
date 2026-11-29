# The Chameleon's own model: the silenced Falcon 2 in green-to-teal scales with orange ones
# here and there, a longer silencer, and a raised ridge (a "crest") along the slide.
# docs/research/custom-weapons.md, "Chameleon"; the method is Chronos's (make_slowgun.py):
# the mesh edits are done in Python, straight on the XBLA meshes (xbla_format.py).
#
#   python -I make_chameleon.py <work dir> --install <override folder> [--data <DataFiles folder>]
#                               [--silencer 1.4] [--crest 0.9] [--shine 20]
#
# What it does (every file comes from the game's data, so each PC makes its own):
#   1. pdunpack: the Falcon 2's low-detail first-person file 0x39C and its mesh 0x9E5, the
#      silenced Falcon's third-person/pickup file 0x34E (model 0xFB) and its mesh 0x844, and
#      the textures 0x14D1 (first person) and 0xF93 (third person).
#   2. recolour.py --chameleon: the scales.
#   3. The meshes, edited here:
#        - the silencer is made longer: in first person it is sub-mesh 7 (the silencer, shown
#          only by the silenced Falcon), whose vertices in front of z = 18.5 move --silencer
#          times as far from there; in third person (one rigid group, the gun along -x) the
#          vertices in front of x = -105 (the silencer runs from -105 to -273);
#        - the crest: the slide's top (first person: bone 40's vertices above y = -1.0; third
#          person: z above 38 between x = -100 and 100) is raised by --crest (first-person mesh
#          units; about 9 times as much in third person);
#        - their reflection (the sub-mesh's env-map strength, 60 on most of the Falcon) is
#          lowered to --shine: at 60 the shine washed the scales out to silver (test C1);
#        - their texture becomes the new texture slot.
#      First person 0x9E5 -> 0x284, third person 0x844 -> 0x286.
#   4. Copies of the N64 files that link the new meshes (glb2xbla.relink_n64): first person
#      0x39C -> 0x283, third person 0x34E -> 0x285. In the first-person one the muzzle position
#      node (part 50, MODELPART_GUN_MUZZLEPOS: where the shot and its tracer start) moves to
#      the longer silencer's end. The silenced Falcon shows no muzzle flash, so the flashes
#      are left alone.
#   5. texpack.py --slot: texture slots 0xD0B (first person, like 0x14D1) and 0xD0C (third
#      person, like 0xF93), with mips.
# src/pd_custom_weapons.h gives the Chameleon these files (0x283, model 0x19E = file 0x285).
import os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from make_slowgun import move_part_node  # noqa: E402

FP_N64, FP_MESH, TP_N64, TP_MESH = 0x39C, 0x9E5, 0x34E, 0x844
NEW_FP_N64, NEW_FP_MESH, NEW_TP_N64, NEW_TP_MESH = 0x283, 0x284, 0x285, 0x286
FP_TEX, TP_TEX = 0x14D1, 0xF93
SLOT_FP, SLOT_TP = 0xD0B, 0xD0C
MUZZLE_PART = 50   # MODELPART_GUN_MUZZLEPOS
FP_N64_SCALE = 10.0  # N64 model units per XBLA mesh unit (first person)

# First person (mesh units; the gun points along +z, y up): the silencer is sub-mesh 7,
# z 18.5 .. 35.5; the slide is bone 40 (its top at y = -0.54).
FP_SILENCER_SUB = 7
FP_SILENCER_CUT, FP_SILENCER_END = 18.5, 35.47
FP_SLIDE_BONE, FP_CREST_ABOVE = 40, -1.0
# Third person (unskinned; the gun points along -x, y = width, z = height).
TP_SILENCER_CUT = -105.0
TP_CREST_ABOVE, TP_CREST_X = 38.0, (-100.0, 100.0)
TP_PER_FP = 9.0  # third-person units per first-person mesh unit (the silencers' lengths)


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def py(script, *args):
    run(sys.executable, '-I', os.path.join(HERE, script), *args)


def edit_fp(mesh, silencer, crest, shine):
    """First person: the longer silencer, the crest, the new texture slot."""
    sub = mesh['subs'][FP_SILENCER_SUB]
    silencer_verts = set(mesh['indices'][sub['first'] * 3:(sub['first'] + sub['count']) * 3])
    long_ = raised = 0
    for i, v in enumerate(mesh['verts']):
        x, y, z = v['pos']
        main_bone = v['bones'][0] if v['weights'][0] >= 0.5 else v['bones'][1]
        if i in silencer_verts and z > FP_SILENCER_CUT:
            z = FP_SILENCER_CUT + (z - FP_SILENCER_CUT) * silencer
            long_ += 1
        elif main_bone == FP_SLIDE_BONE and y > FP_CREST_ABOVE:
            y += crest
            raised += 1
        v['pos'] = (x, y, z)
    for s in mesh['subs']:
        if s['texture'] & 0x7FFF == FP_TEX: s['texture'] = (s['texture'] & 0x8000) | SLOT_FP
        s['env'] = min(s['env'], shine)
    print(f'first person: {long_} silencer vertices x{silencer}, {raised} slide vertices +{crest}')


def edit_tp(mesh, silencer, crest, shine):
    """Third person: the same, by position (one rigid group)."""
    long_ = raised = 0
    for v in mesh['verts']:
        x, y, z = v['pos']
        if x < TP_SILENCER_CUT:
            x = TP_SILENCER_CUT + (x - TP_SILENCER_CUT) * silencer
            long_ += 1
        elif TP_CREST_X[0] <= x <= TP_CREST_X[1] and z > TP_CREST_ABOVE:
            z += crest * TP_PER_FP
            raised += 1
        v['pos'] = (x, y, z)
    for s in mesh['subs']:
        if s['texture'] & 0x7FFF == TP_TEX: s['texture'] = (s['texture'] & 0x8000) | SLOT_TP
        s['env'] = min(s['env'], shine)
    print(f'third person: {long_} silencer vertices x{silencer}, {raised} slide vertices +{crest * TP_PER_FP:.1f}')


def main():
    a = sys.argv[1:]
    out = a[0]
    opt = lambda name, default=None: a[a.index(name) + 1] if name in a else default
    data_dir = opt('--data', os.path.join(HERE, '..', '..', 'game', 'DataFiles'))
    silencer, crest = float(opt('--silencer', '1.4')), float(opt('--crest', '0.9'))
    shine = int(opt('--shine', '20'))
    files, tex, png, game = (os.path.join(out, x) for x in ('files', 'tex', 'png', 'game'))
    for f in (files, tex, png, game): os.makedirs(f, exist_ok=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    if not os.path.exists(unpack): sys.exit(f'{unpack} is missing: run tools/models/pdunpack/build.bat first')
    raw = os.path.join(data_dir, 'Textures.raw')

    # 1-2: the game's files, the textures recoloured
    run(unpack, 'pack', os.path.join(data_dir, 'PackedSegFile'), f'{FP_N64:X},{FP_MESH:X},{TP_N64:X},{TP_MESH:X}', files)
    textures = f'{FP_TEX:X},{TP_TEX:X}'
    run(unpack, 'tex', raw, textures, tex)
    py('textures.py', raw, tex, png, textures)
    for name, texture in (('cham_fp.png', FP_TEX), ('cham_tp.png', TP_TEX)):
        py('recolour.py', os.path.join(png, f'tex_{texture:04X}.png'), os.path.join(png, name), '--chameleon')

    # 3: the meshes
    f = lambda n: os.path.join(files, f'file_{n:04X}.bin')
    fp = xf.read_mesh(open(f(FP_MESH), 'rb').read())
    edit_fp(fp, silencer, crest, shine)
    open(os.path.join(game, f'file_{NEW_FP_MESH:04X}.bin'), 'wb').write(xf.write_mesh(fp))
    tp = xf.read_mesh(open(f(TP_MESH), 'rb').read())
    edit_tp(tp, silencer, crest, shine)
    open(os.path.join(game, f'file_{NEW_TP_MESH:04X}.bin'), 'wb').write(xf.write_mesh(tp))

    # 4: the N64 files, linking the new meshes; the muzzle position
    for n64, new_n64, mesh, new_mesh in ((FP_N64, NEW_FP_N64, FP_MESH, NEW_FP_MESH), (TP_N64, NEW_TP_N64, TP_MESH, NEW_TP_MESH)):
        data, changed = relink_n64(open(f(n64), 'rb').read(), new_mesh, mesh)
        open(os.path.join(game, f'file_{new_n64:04X}.bin'), 'wb').write(data)
        print(f'N64 file 0x{new_n64:04X} (from 0x{n64:04X}): {changed} links 0x{mesh:04X} -> 0x{new_mesh:04X}')
    shift = (FP_SILENCER_END - FP_SILENCER_CUT) * (silencer - 1) * FP_N64_SCALE  # N64 units
    move_part_node(os.path.join(game, f'file_{NEW_FP_N64:04X}.bin'), MUZZLE_PART, shift)

    # 5: texture slots
    for slot, donor, image in ((SLOT_FP, FP_TEX, 'cham_fp.png'), (SLOT_TP, TP_TEX, 'cham_tp.png')):
        py('texpack.py', raw, f'{slot:X}', os.path.join(png, image), '--slot', f'{donor:X}',
           '-o', os.path.join(game, f'tex_{slot:04X}.bin'))

    if '--install' in a:
        override = opt('--install')
        os.makedirs(override, exist_ok=True)
        for name in sorted(os.listdir(game)):
            shutil.copy(os.path.join(game, name), os.path.join(override, name))
            print('installed', os.path.join(override, name))


if __name__ == '__main__':
    main()
