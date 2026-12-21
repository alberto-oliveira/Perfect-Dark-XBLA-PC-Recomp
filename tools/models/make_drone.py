# The Drone's own models (pd_drone.h).
#   - The drone (a Laptop sentry wearing the CamSpy's model, 0x1A0): the CamSpy's own shape,
#     its near-black metal lifted to a light, cool steel (so it reads against dark walls),
#     its panel lines kept; its lens and its little display glowing red-orange (the drone's
#     beam colour, pd_drone.h kBeamColour 0xFF5A1E).
#   - The launcher (the Slayer, weapon 25): the CamSpy's own colours, a dark matte gunmetal,
#     its Skedar veins and scratches smoothed towards plain panels, its green glass glowing the
#     drone's red-orange. The rocket it holds is the drone folded up: the drone's light steel,
#     its glass red-orange (an atlas of its own). First person, and third person/pickup.
#   - The detonator in the left hand (the remote mine's first-person file): the same gunmetal,
#     its red buttons and display glowing red-orange.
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
#   what            N64 file (from)    mesh (from)      atlas slot (like)        model number
#   drone           0x299 (0x771)      0x29A (0x841)    0xD18 (0xF82)            0x1A0 (its own)
#   launcher, 1st   0x271 (0x38A)      0x272 (0xA2F)    0xD19, rocket 0xD1A (0x15D8)
#   launcher, 3rd   0x273 (0x35D)      0x274 (0x85D)    0xD1B (0xFE2)            0x1B1
#   detonator       0x275 (0x393)      0x276 (0xA26)    0xD1C (0x15A0)
# src/pd_drone.h (InstallModel) points model 0x1A0 at file 0x299 when the files are there;
# src/pd_custom_weapons.h gives the Drone the launcher's files (model 0x1B1: a solo-only object
# of a gun's scale, in neither the third-person table nor the multiplayer pickups) and the
# detonator (left_own_file).

import colorsys, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from recolour import read_png, write_png  # noqa: E402

NODE_DL = 0x18  # the CamSpy's display-list nodes (as a head's)
DRONE = dict(n64=0x771, mesh=0x841, tex=0xF82, new_n64=0x299, new_mesh=0x29A, slot=0xD18, node=NODE_DL)
LAUNCHER_FP = dict(n64=0x38A, mesh=0xA2F, tex=0x15D8, new_n64=0x271, new_mesh=0x272, slot=0xD19, rocket_slot=0xD1A)
LAUNCHER_TP = dict(n64=0x35D, mesh=0x85D, tex=0xFE2, new_n64=0x273, new_mesh=0x274, slot=0xD1B)
DETONATOR = dict(n64=0x393, mesh=0xA26, tex=0x15A0, new_n64=0x275, new_mesh=0x276, slot=0xD1C)
ALL = (DRONE, LAUNCHER_FP, LAUNCHER_TP, DETONATOR)
ROCKET_BONE = 35  # the launcher's first person: the rocket's part (its second sub-mesh)
# The first-person launcher is drawn smaller (the third hands-on): the gun and the rocket
# scaled together about the right hand's grip, in model space (XBLA mesh units, a tenth of
# the N64 file's; a vertex is relative to its joint, at the joint's absolute N64 position
# / 10). The hand's joints stay, so the grip still fits; the reload moves the rocket's
# joint as before, from a rocket now seated in the smaller barrel.
FP_SCALE = 0.85
FP_PIVOT = (0.0, -2.2, 5.0)  # N64 (0, -22, 50): between the right hand's fingers
FP_JOINTS = {33: (0.0, -9.07, 2.82), 35: (0.0, 0.0, -10.32)}  # gun, rocket


def shrink_fp(mesh):
    n = 0
    for v in mesh['verts']:
        j = FP_JOINTS.get(v['bones'][0])
        if j is None: continue
        model = [p + o for p, o in zip(v['pos'], j)]
        v['pos'] = tuple(c + FP_SCALE * (m - c) - o for m, c, o in zip(model, FP_PIVOT, j))
        n += 1
    print(f'first person: {n} of {len(mesh["verts"])} vertices scaled by {FP_SCALE}')
NODE_GUNDL = 0x04

COLOURS = dict(
    steel=(0.66, 0.72, 0.80),   # light, cool steel
    shade=(0.20, 0.23, 0.28),   # its darkest panel lines
    glow=(1.00, 0.35, 0.12),    # the beam's red-orange (0xFF5A1E)
    hot=(1.00, 0.85, 0.60),     # the glow's brightest
    gun_dark=(0.10, 0.11, 0.13),   # the CamSpy's own gunmetal, darkest
    gun_light=(0.55, 0.59, 0.65),  # and lightest (lifted: a held gun is lit by its dark room)
)
BRIGHT = (255, 255, 255, 255)  # vertex colour of glowing triangles: no baked shade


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


def box_blur(vals, w, h, r):
    """A box blur of a w x h list of values (radius r texels), in two passes with running sums."""
    out = [0.0] * (w * h)
    for y in range(h):  # rows
        row = vals[y * w:(y + 1) * w]
        acc = sum(row[0:r + 1]) + row[0] * r
        for x in range(w):
            out[y * w + x] = acc / (2 * r + 1)
            acc += row[min(w - 1, x + r + 1)] - row[max(0, x - r)]
    res = [0.0] * (w * h)
    for x in range(w):  # columns
        col = out[x::w]
        acc = sum(col[0:r + 1]) + col[0] * r
        for y in range(h):
            res[y * w + x] = acc / (2 * r + 1)
            acc += col[min(h - 1, y + r + 1)] - col[max(0, y - r)]
    return res


def ramp(x, lo, hi):
    """0 below lo, 1 above hi, a smooth step between."""
    t = clamp((x - lo) / (hi - lo))
    return t * t * (3 - 2 * t)


def green_glass(hh, s, v):
    """How much a texel is the Slayer's glowing green glass, 0..1 (soft edges: a hard cut on
    its noisy texture made blocky orange patches, the third hands-on)."""
    deg = hh * 360
    return ramp(s, 0.18, 0.38) * ramp(v, 0.04, 0.12) * ramp(deg, 40, 60) * (1 - ramp(deg, 160, 180))


def red_light(hh, s, v):
    """How much a texel is the detonator's red buttons and display, 0..1."""
    deg = (hh * 360 + 180) % 360  # red around 180
    return ramp(s, 0.35, 0.55) * ramp(v, 0.18, 0.32) * ramp(deg, 145, 165) * (1 - ramp(deg, 195, 215))


def paint_metal(src, dst, glows_at, dark, light, smooth=0.55, gain=1.6):
    """An atlas in the drone's colours: the texels `glows_at` picks glow red-orange (white-hot
    where they were brightest); the rest is metal from `dark` to `light` by its brightness,
    `smooth` of its fine detail (scratches, the Skedar veins) blurred away so the panels read
    plain, as the CamSpy's. The glow is a blurred mask blended over the metal, its colour from
    the blurred brightness: per texel, the source's noise gave blocky patches. Returns a
    512 x 512 mask of the glowing texels."""
    w, h, px = read_png(src)
    hsv = [colorsys.rgb_to_hsv(px[i] / 255, px[i + 1] / 255, px[i + 2] / 255) for i in range(0, len(px), 4)]
    vals = [v for _, _, v in hsv]
    soft = box_blur(vals, w, h, max(1, w // 128))
    r = max(1, w // 256)
    weight = box_blur(box_blur([glows_at(*c) for c in hsv], w, h, r), w, h, r)  # ~ a soft Gaussian
    bright = box_blur(vals, w, h, r)
    out = bytearray(px)
    glows = bytearray(512 * 512)
    for n in range(w * h):
        i = n * 4
        vv = smooth * soft[n] + (1 - smooth) * vals[n]
        new = mix(dark, light, clamp(vv * gain) ** 0.9)
        a = ramp(weight[n], 0.25, 0.6)
        if a > 0:
            # brighter than the drone's lens (paint_camspy): a gun's glass is lit by its room
            b = bright[n]
            glow = mix(COLOURS['glow'], COLOURS['hot'], clamp(0.25 + (b - 0.4) * 1.6))
            glow = tuple(c * (0.9 + 0.3 * b) for c in glow)
            new = mix(new, glow, a)
            if a > 0.5: glows[min(511, (n // w) * 512 // h) * 512 + min(511, (n % w) * 512 // w)] = 1
        out[i], out[i + 1], out[i + 2] = (int(clamp(c) * 255 + 0.5) for c in new)
    write_png(dst, w, h, bytes(out))
    return glows


def light_glowing(mesh, glows, label):
    """The triangles textured from glowing texels take full-white vertex colours (no baked
    shade: they look lit from inside, as the drone's lens)."""
    idx, vs = mesh['indices'], mesh['verts']
    lit = set()
    for t in range(len(idx) // 3):
        tri = idx[t * 3:t * 3 + 3]
        u = sum(vs[i]['uv'][0] for i in tri) / 3
        v = sum(vs[i]['uv'][1] for i in tri) / 3
        m = min(511, max(0, int((1 - v) % 1.0 * 512))) * 512 + min(511, max(0, int(u % 1.0 * 512)))
        if glows[m]: lit.update(tri)
    for i in lit: vs[i]['argb'] = BRIGHT
    print(f'{label}: {len(lit)} of {len(vs)} vertices lit')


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
        mesh = xf.read_mesh(open(f(d['mesh']), 'rb').read())
        slots = [(d['slot'], new)]
        # 2: the atlas(es); 3: the mesh takes them
        if d is DRONE:
            paint_camspy(src, new)
        else:
            glows = paint_metal(src, new, red_light if d is DETONATOR else green_glass,
                                COLOURS['gun_dark'], COLOURS['gun_light'])
            light_glowing(mesh, glows, f'mesh 0x{d["new_mesh"]:04X}')
        if d is LAUNCHER_FP: shrink_fp(mesh)
        for sub in mesh['subs']:
            sub['texture'] = (sub['texture'] & 0x8000) | d['slot']
            sub['env'] = min(sub['env'], 12)
        if 'rocket_slot' in d:  # the rocket: the drone folded up, in the drone's steel
            rocket = os.path.join(png, f'drone_{d["rocket_slot"]:04X}.png')
            paint_metal(src, rocket, green_glass, COLOURS['shade'], COLOURS['steel'], gain=1.8)
            idx, vs = mesh['indices'], mesh['verts']
            for sub in mesh['subs']:
                if vs[idx[sub['first'] * 3]]['bones'][0] == ROCKET_BONE:
                    sub['texture'] = (sub['texture'] & 0x8000) | d['rocket_slot']
            slots.append((d['rocket_slot'], rocket))
        open(os.path.join(game, f'file_{d["new_mesh"]:04X}.bin'), 'wb').write(xf.write_mesh(mesh))
        # 4: the N64 file
        data, changed = relink_n64(open(f(d['n64']), 'rb').read(), d['new_mesh'], d['mesh'],
                                   (d.get('node', NODE_GUNDL),))
        open(os.path.join(game, f'file_{d["new_n64"]:04X}.bin'), 'wb').write(data)
        print(f'N64 file 0x{d["new_n64"]:04X} (from 0x{d["n64"]:04X}): {changed} links 0x{d["mesh"]:04X} -> '
              f'0x{d["new_mesh"]:04X}')
        # 5: the texture slots
        for slot, image in slots:
            py('texpack.py', raw, f'{slot:X}', image, '--slot', f'{d["tex"]:X}',
               '-o', os.path.join(game, f'tex_{slot:04X}.bin'))

    for override in installs:
        os.makedirs(override, exist_ok=True)
        for name in sorted(os.listdir(game)):
            shutil.copy(os.path.join(game, name), os.path.join(override, name))
        print('installed in', override)


if __name__ == '__main__':
    main()
