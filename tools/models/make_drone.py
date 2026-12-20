# The Drone's own models (pd_drone.h).
#   - The drone (a Laptop sentry wearing the CamSpy's model, 0x1A0): the CamSpy's own shape,
#     its near-black metal lifted to a light, cool steel (so it reads against dark walls),
#     its panel lines kept; its lens and its little display glowing red-orange (the drone's
#     beam colour, pd_drone.h kBeamColour 0xFF5A1E).
# The method is the Phantom's (make_phantom.py): the edits are done in Python, straight on the
# XBLA meshes and the atlas.
#
#   python -I make_drone.py <work dir> --install <override folder> [--install <another> ...]
#                           [--data <DataFiles folder>]
#
# What it does (every file comes from the game's data, so each PC makes its own):
#   1. pdunpack: the CamSpy's model file 0x771 (it links XBLA mesh 0x841 through a 0x18 node,
#      as heads do; atlas 0xF82, 512 x 512).
#   2. The atlas is repainted (paint_camspy).
#   3. The mesh's sub-meshes take the new atlas's slot (its vertex colours are already full
#      white: how light it looks is the texture's).
#   4. A copy of the N64 file that links the new mesh (glb2xbla.relink_n64, node type 0x18).
#   5. texpack.py --slot: the new atlas in texture slot 0xD18 (slots from 0xD00 up are never
#      loaded in a multiplayer match: docs/research/gun-models.md).
#
#   what     N64 file (from)    mesh (from)      atlas slot (like)   model number
#   drone    0x299 (0x771)      0x29A (0x841)    0xD18 (0xF82)       0x1A0 (its own)
# src/pd_drone.h (InstallModel) points model 0x1A0 at file 0x299 when the files are there.

import colorsys, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from recolour import read_png, write_png  # noqa: E402

NODE_DL = 0x18  # the CamSpy's display-list nodes (as a head's)
DRONE = dict(n64=0x771, mesh=0x841, tex=0xF82, new_n64=0x299, new_mesh=0x29A, slot=0xD18)
ALL = (DRONE,)

COLOURS = dict(
    steel=(0.66, 0.72, 0.80),   # light, cool steel
    shade=(0.20, 0.23, 0.28),   # its darkest panel lines
    glow=(1.00, 0.35, 0.12),    # the beam's red-orange (0xFF5A1E)
    hot=(1.00, 0.85, 0.60),     # the glow's brightest
)


LENS = (51, 49, 30)  # the lens glass in the atlas (x, y, radius; 512 x 512): all of it glows


def run(*args):
    subprocess.run(args, check=True)


def py(script, *args):
    run(sys.executable, '-I', os.path.join(HERE, script), *args)


def clamp(c):
    return max(0.0, min(1.0, c))


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def paint_camspy(src, dst):
    """The CamSpy's atlas: the coloured texels (the green lens and display) glow red-orange;
    everything else (near-black metal, value about 0.05-0.35) becomes light steel, its
    shading stretched so panel lines and edges stay readable."""
    w, h, px = read_png(src)
    out = bytearray(px)
    for i in range(0, len(out), 4):
        r, g, b = (out[i + k] / 255 for k in range(3))
        hh, s, v = colorsys.rgb_to_hsv(r, g, b)
        x, y = (i // 4) % w * 512 / w, (i // 4) // w * 512 / h
        in_lens = (x - LENS[0]) ** 2 + (y - LENS[1]) ** 2 < LENS[2] ** 2
        if in_lens or (s > 0.40 and v > 0.22 and 70 / 360 < hh < 200 / 360):  # the lens, the display
            # the lens glass and the display: lit red-orange, white-hot where they were brightest
            new = mix(COLOURS['glow'], COLOURS['hot'], clamp((v - 0.5) * 1.6))
            new = tuple(c * (0.75 + 0.35 * v) for c in new)
        else:
            t = clamp(v * 2.6)  # 0 (black) .. 1 (its brightest metal, ~0.38)
            new = mix(COLOURS['shade'], COLOURS['steel'], t ** 0.8)
        out[i], out[i + 1], out[i + 2] = (int(clamp(c) * 255 + 0.5) for c in new)
    write_png(dst, w, h, bytes(out))


def main():
    a = sys.argv[1:]
    out = a[0]
    opt = lambda name, default=None: a[a.index(name) + 1] if name in a else default
    installs = [a[i + 1] for i, x in enumerate(a) if x == '--install']
    data_dir = opt('--data', os.path.join(HERE, '..', '..', 'game', 'DataFiles'))
    files, tex, png, game = (os.path.join(out, x) for x in ('files', 'tex', 'png', 'game'))
    for f in (files, tex, png, game): os.makedirs(f, exist_ok=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    if not os.path.exists(unpack): sys.exit(f'{unpack} is missing: run tools/models/pdunpack/build.bat first')
    raw = os.path.join(data_dir, 'Textures.raw')

    # 1: the game's files
    run(unpack, 'pack', os.path.join(data_dir, 'PackedSegFile'), ','.join(f'{d[k]:X}' for d in ALL for k in ('n64', 'mesh')), files)
    textures = ','.join(f'{d["tex"]:X}' for d in ALL)
    run(unpack, 'tex', raw, textures, tex)
    py('textures.py', raw, tex, png, textures)
    f = lambda n: os.path.join(files, f'file_{n:04X}.bin')

    for d in ALL:
        src = os.path.join(png, f'tex_{d["tex"]:04X}.png')
        new = os.path.join(png, f'drone_{d["slot"]:04X}.png')
        # 2: the atlas
        paint_camspy(src, new)
        # 3: the mesh
        mesh = xf.read_mesh(open(f(d['mesh']), 'rb').read())
        for s in mesh['subs']:
            s['texture'] = (s['texture'] & 0x8000) | d['slot']
        open(os.path.join(game, f'file_{d["new_mesh"]:04X}.bin'), 'wb').write(xf.write_mesh(mesh))
        # 4: the N64 file
        data, changed = relink_n64(open(f(d['n64']), 'rb').read(), d['new_mesh'], d['mesh'], (NODE_DL,))
        open(os.path.join(game, f'file_{d["new_n64"]:04X}.bin'), 'wb').write(data)
        print(f'N64 file 0x{d["new_n64"]:04X} (from 0x{d["n64"]:04X}): {changed} links 0x{d["mesh"]:04X} -> '
              f'0x{d["new_mesh"]:04X}')
        # 5: the texture slot
        py('texpack.py', raw, f'{d["slot"]:X}', new, '--slot', f'{d["tex"]:X}',
           '-o', os.path.join(game, f'tex_{d["slot"]:04X}.bin'))

    for override in installs:
        os.makedirs(override, exist_ok=True)
        for name in sorted(os.listdir(game)):
            shutil.copy(os.path.join(game, name), os.path.join(override, name))
        print('installed in', override)


if __name__ == '__main__':
    main()
