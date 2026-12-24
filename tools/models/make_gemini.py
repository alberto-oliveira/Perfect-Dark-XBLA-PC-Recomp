# Gemini's own model and texture (src/pd_gemini.h), made from scratch in Blender.
#
#   python -I make_gemini.py <work dir> --blender <blender.exe> [--install <override folder>] [--quick]
#                            [--data <DataFiles folder>]
#
#   1. blender/gemini_model.py models it, bakes its texture and writes two .glb files.
#   2. pdunpack: the Phoenix's model files, whose skeleton, parts and animations Gemini uses.
#   3. glb2xbla.py: the .glb files -> the game's mesh format, and copies of the Phoenix's N64
#      files that draw them. Joints: 33 the gun, 37 the spare cell (the Phoenix's orb,
#      shown while reloading).
#   4. texpack.py: the texture into slot 0xD1D (from 0xD00 up nothing is loaded in a match).
#
#   what                    N64 file (from)    mesh (from)       model number
#   first person            0x29B (0x37C)      0x29C (0xA19)
#   third person, pickup    0x29D (0x34D)      0x29E (0x84E)     0x1B5 (a solo-only object)
import os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
FP = dict(glb='gemini_fp.glb', n64=0x37C, mesh=0xA19, new_n64=0x29B, new_mesh=0x29C)
TP = dict(glb='gemini_tp.glb', n64=0x34D, mesh=0x84E, new_n64=0x29D, new_mesh=0x29E)
SLOT, DONOR = 0xD1D, 0x1573  # the texture's slot, and the texture whose format it takes (512 x 512)


def run(*args): subprocess.run(args, check=True)
def py(script, *args): run(sys.executable, '-I', os.path.join(HERE, script), *args)


def main():
    a = sys.argv[1:]
    out = a[0]
    opt = lambda name, default=None: a[a.index(name) + 1] if name in a else default
    installs = [a[i + 1] for i, x in enumerate(a) if x == '--install']
    data = opt('--data', os.path.join(HERE, '..', '..', 'game', 'DataFiles'))
    model, files, game = (os.path.join(out, x) for x in ('model', 'files', 'game'))
    for f in (model, files, game): os.makedirs(f, exist_ok=True)
    extra = [x for x in ('--quick', '--no-render') if x in a]
    run(opt('--blender', 'blender'), '--background', '--factory-startup', '--python-exit-code', '1', '--python',
        os.path.join(HERE, 'blender', 'gemini_model.py'), '--', model, *extra)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    if not os.path.exists(unpack): sys.exit(f'{unpack} is missing: run tools/models/pdunpack/build.bat first')
    run(unpack, 'pack', os.path.join(data, 'PackedSegFile'), ','.join(f'{d[k]:X}' for d in (FP, TP) for k in ('n64', 'mesh')), files)
    file = lambda n: os.path.join(files, f'file_{n:04X}.bin')
    for d in (FP, TP):
        py('glb2xbla.py', os.path.join(model, d['glb']), '--template-n64', file(d['n64']), '--template-mesh', file(d['mesh']),
           '--mesh-id', f'{d["new_mesh"]:X}', '--file-id', f'{d["new_n64"]:X}', '-o', game)
    py('texpack.py', os.path.join(data, 'Textures.raw'), f'{SLOT:X}', os.path.join(model, 'gemini.png'), '--slot', f'{DONOR:X}',
       '-o', os.path.join(game, f'tex_{SLOT:04X}.bin'))
    for override in installs:
        for name in sorted(os.listdir(game)): shutil.copy(os.path.join(game, name), os.path.join(override, name))
        print('installed in', override)


main()
