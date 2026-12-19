# The Phantom's own models (pd_phantom.h): the launcher, its orb and the Wraith Hands.
#   - The launcher (weapon 0x43, from the Rocket Launcher): its own shape and texture detail,
#     recoloured: cool gunmetal, its bright metal steel, and its coloured parts glowing cyan
#     (lit from inside: full-white vertex colours): the loaded rocket's nose, the striped hose
#     and rod, the lights; its yellow WARNING panel becomes a window of swirling cyan energy,
#     darker at its edges.
#   - The orb (the thrown Haunt orb, which flies nose first): the Rocket Launcher's rocket in
#     the same colours, all of it lit from inside.
#   - The Wraith Hands (weapon 0x45, from the Combat Knife): the knife's own shape, its blade a
#     glowing spectral cyan (lit from inside: full-white vertex colours), its handle gunmetal.
# The method is the sniper's and the Swap Mine's (make_sniper.py, make_swapmine.py): the edits
# are done in Python, straight on the XBLA meshes. (The Devastator-based launcher, with added
# parts, is in the history at bf09315; the Cuckoo's make_cuckoo.py at b82488c.)
#
#   python -I make_phantom.py <work dir> --install <override folder> [--install <another> ...]
#                             [--data <DataFiles folder>]
#
# What it does (every file comes from the game's data, so each PC makes its own):
#   1. pdunpack: the Rocket Launcher's first-person file 0x388 (mesh 0x9E0, atlas 0x14C3) and
#      third-person file 0x35B (model 0x108, mesh 0x83E, atlas 0xF7E); the rocket's file 0x372
#      (model 0x11F, mesh 0x83F, atlas 0xF7E: the same atlas); the Combat Knife's first-person
#      file 0x38F (mesh 0xA12, atlas 0x154D) and third-person file 0x362 (model 0x10F, mesh
#      0x849, atlas 0xFA7).
#   2. The atlases are repainted (paint_launcher, paint_knife); a mask of the glowing texels
#      comes back from the painting.
#   3. The meshes: every sub-mesh takes its new atlas's slot; the triangles textured from the
#      glowing texels (and the whole orb) take full-white vertex colours; the knife's blade too.
#   4. Copies of the N64 files that link the new meshes (glb2xbla.relink_n64).
#   5. texpack.py --slot: the new atlases in texture slots 0xD13-0xD17 (slots from 0xD00 up are
#      never loaded in a multiplayer match: docs/research/gun-models.md).
#   6. The cyan fire: the 50 animation frames of an explosion's flames (textures 0xE1F-0xE50)
#      turned from orange to cyan (paint_fire), in texture slots 0xD50-0xD83 (not 0xD72, 0xD74); the Phantom's
#      explosions are drawn from them (pd_phantom.h, "Cyan fire").
#
#   what              N64 file (from)    mesh (from)      atlas slot (like)   model number
#   launcher, 1st     0x28F (0x388)      0x290 (0x9E0)    0xD13 (0x14C3)
#   launcher, 3rd     0x291 (0x35B)      0x292 (0x83E)    0xD14 (0xF7E)       0x1A4
#   orb               0x293 (0x372)      0x294 (0x83F)    0xD15 (0xF7E)       0x1A6
#   Hands, 1st        0x295 (0x38F)      0x296 (0xA12)    0xD16 (0x154D)
#   Hands, 3rd        0x297 (0x362)      0x298 (0x849)    0xD17 (0xFA7)       0x1A2
# The model numbers are borrowed: solo-only objects of a gun's scale (409) that are neither a
# weapon's third-person model nor a multiplayer pickup. src/pd_custom_weapons.h gives the
# weapons their files; pd_phantom.h (InstallOrbModel) gives the orb its own.

import colorsys, math, os, random, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from recolour import read_png, write_png  # noqa: E402

LAUNCHER_FP = dict(n64=0x388, mesh=0x9E0, tex=0x14C3, new_n64=0x28F, new_mesh=0x290, slot=0xD13)
LAUNCHER_TP = dict(n64=0x35B, mesh=0x83E, tex=0xF7E, new_n64=0x291, new_mesh=0x292, slot=0xD14)
ORB = dict(n64=0x372, mesh=0x83F, tex=0xF7E, new_n64=0x293, new_mesh=0x294, slot=0xD15)
HANDS_FP = dict(n64=0x38F, mesh=0xA12, tex=0x154D, new_n64=0x295, new_mesh=0x296, slot=0xD16, donor=0xFC7)
HANDS_TP = dict(n64=0x362, mesh=0x849, tex=0xFA7, new_n64=0x297, new_mesh=0x298, slot=0xD17, donor=0xFC7)
ALL = (LAUNCHER_FP, LAUNCHER_TP, ORB, HANDS_FP, HANDS_TP)
FIRE_FRAMES, FIRE_TEX = 50, 0xE1F   # frame i: texture FIRE_TEX + i -> slot fire_slot(i)
def fire_slot(i):
    """0xD50-0xD83 without 0xD72 and 0xD74 (loaded at start-up: can't be taken over); as
    pd_phantom.h FireSlot."""
    slot = 0xD50 + i
    if slot >= 0xD72: slot += 1
    if slot >= 0xD74: slot += 1
    return slot

COLOURS = dict(
    gunmetal=(0.17, 0.19, 0.22),
    dark=(0.06, 0.07, 0.08),
    steel=(0.50, 0.55, 0.60),
    glow=(0.45, 0.92, 1.00),   # the Phantom's cyan (pd_phantom.h kBlastColour 0x70E8FF)
    pale=(0.85, 1.00, 1.00),
    deep=(0.10, 0.45, 0.55),
)

# Vertex colours (the game multiplies the texture by them; the meshes' own carry baked
# light: 232 lit, 120 in the shadow). The glowing parts take full white: no shading, so they
# look lit from inside.
BRIGHT = (255, 255, 255, 255)


def run(*args):
    subprocess.run([str(a) for a in args], check=True)


def py(script, *args):
    run(sys.executable, '-I', os.path.join(HERE, script), *args)


def clamp(c):
    return max(0.0, min(1.0, c))


def mix(a, b, t):
    return tuple(x * (1 - t) + y * t for x, y in zip(a, b))


# ---- 2. The atlases -----------------------------------------------------------------------

def brushed(x, y):
    """Brushed metal at atlas pixel (x, y) (in 512ths): fine streaks along x, 0.9-1.06."""
    r = random.Random(int(y * 3) * 7919)
    return 0.95 + 0.07 * r.random() + 0.03 * math.sin(x / 9.0 + r.random() * 6.0)


# The Rocket Launcher's yellow WARNING panel in its atlas (512ths: x0, y0, x1, y1), the side of
# its tube: painted as a window of swirling energy.
PANEL = (328, 263, 372, 386)


def energy(x, y, box):
    """The panel's energy at atlas pixel (x, y) (512ths): cyan swirls rising through it, paler
    where they cross, and dimmer towards its edges (a window set into the metal)."""
    u, v = (x - box[0]) / (box[2] - box[0]), (y - box[1]) / (box[3] - box[1])
    swirl = 0.5 + 0.5 * math.sin(2 * math.pi * (1.5 * u + 2.0 * v) + 2.2 * math.sin(2 * math.pi * (1.2 * v - 0.4 * u)))
    wisp = 0.5 + 0.5 * math.sin(2 * math.pi * (3.0 * v - 1.0 * u) + 1.8 * math.cos(2 * math.pi * 2.0 * u))
    c = mix(COLOURS['glow'], COLOURS['pale'], clamp(swirl ** 3 + 0.5 * wisp ** 6))
    c = mix(COLOURS['deep'], c, 0.55 + 0.45 * swirl)
    edge = min(x - box[0], box[2] - x, y - box[1], box[3] - y)  # 512ths to the nearest edge
    return tuple(ch * (0.30 + 0.70 * clamp(edge / 7.0)) for ch in c)


def paint_fire(src, dst):
    """An explosion frame from orange to the Phantom's cyan. Only the hue changes (the
    brightness and saturation stay, so the game blends it as it does the orange): red becomes
    a deep blue, orange a sky blue, yellow a pale cyan, and the white-hot core stays white."""
    w, h, px = read_png(src)
    out = bytearray(px)
    for i in range(0, len(px), 4):
        r, g, b = px[i] / 255, px[i + 1] / 255, px[i + 2] / 255
        hue, sat, val = colorsys.rgb_to_hsv(r, g, b)
        deg = hue * 360
        if deg > 300: deg -= 360                       # magenta-reds count as red
        deg = 215 - max(-30.0, min(deg, 90.0)) * 0.5   # 0 (red) -> 215, 60 (yellow) -> 185
        out[i:i + 3] = bytes(int(round(c * 255)) for c in colorsys.hsv_to_rgb((deg % 360) / 360, sat, val))
    write_png(dst, w, h, bytes(out))


def paint_launcher(src, dst, tint=0.0):
    """The Rocket Launcher's atlas (also its rocket's), recoloured. Returns a 512 x 512 mask of
    the glowing texels. `tint`: how far the metal leans to the deep cyan (the orb's)."""
    w, h, px = read_png(src)
    sx, sy = w / 512, h / 512
    out = bytearray(px)
    glows = bytearray(512 * 512)
    for i in range(0, len(out), 4):
        x, y = (i // 4) % w / sx, (i // 4) // w / sy
        r, g, b = (out[i + k] / 255 for k in range(3))
        hh, s, v = colorsys.rgb_to_hsv(r, g, b)
        glow = True
        if PANEL[0] <= x <= PANEL[2] and PANEL[1] <= y <= PANEL[3]:
            new = energy(x, y, PANEL)
        elif s > 0.35 and v > 0.15 and (hh < 170 / 360 or hh > 330 / 360):
            # the coloured parts (green nose, striped hose and rod, orange cone, lights): cyan,
            # their shading kept, pale where they were brightest
            new = tuple(c * (0.55 + 0.55 * v) for c in mix(COLOURS['glow'], COLOURS['pale'], clamp((v - 0.6) * 2.0)))
        else:
            glow = False
            if v >= 0.42:
                new = tuple(c * (0.45 + 0.65 * v) * brushed(x, y) for c in COLOURS['steel'])
            else:  # the dark panels: gunmetal, their rivets and panel lines kept
                new = tuple(c * (0.35 + 2.4 * v) * brushed(x, y) for c in COLOURS['gunmetal'])
            new = mix(new, tuple(c * (0.5 + v) for c in COLOURS['deep']), tint)
        if glow: glows[min(511, int(y)) * 512 + min(511, int(x))] = 1
        out[i], out[i + 1], out[i + 2] = (int(clamp(c) * 255 + 0.5) for c in new)
    write_png(dst, w, h, bytes(out))
    return glows


def light_glowing(mesh, glows, slot, label, everything=False):
    """Every sub-mesh takes the new atlas (and at most a little of its environment map's
    shine); the triangles textured from glowing texels (all of them with `everything`) take
    full-white vertex colours: no baked shade, they look lit from inside."""
    for s in mesh['subs']:
        s['texture'] = (s['texture'] & 0x8000) | slot
        s['env'] = min(s['env'], 12)
    idx, vs = mesh['indices'], mesh['verts']
    lit = set()
    for t in range(len(idx) // 3):
        tri = idx[t * 3:t * 3 + 3]
        u = sum(vs[i]['uv'][0] for i in tri) / 3
        v = sum(vs[i]['uv'][1] for i in tri) / 3
        m = min(511, max(0, int((1 - v) % 1.0 * 512))) * 512 + min(511, max(0, int(u % 1.0 * 512)))
        if everything or glows[m]: lit.update(tri)
    for i in lit: vs[i]['argb'] = BRIGHT
    print(f'{label}: {len(lit)} of {len(vs)} vertices lit')


# The knife's atlas: the blade is its lower half (rows 280 and down). Only the texels the
# blade's own triangles cover (and no other triangle: the guard is partly textured from there)
# are repainted: a spectral cyan following the steel's own shading (its fuller and bevels stay
# readable), pale where the steel was bright. The rest: the guard steel, the handle gunmetal.


def raster_uvs(mesh, keep, size=512):
    """A size x size mask of the texels covered by the triangles `keep(three positions)` picks
    (each triangle filled, a hair over its edges)."""
    mask = bytearray(size * size)
    idx, verts = mesh['indices'], mesh['verts']
    for t in range(len(idx) // 3):
        tri = idx[t * 3:t * 3 + 3]
        if not keep([verts[i]['pos'] for i in tri]): continue
        (x0, y0), (x1, y1), (x2, y2) = [(verts[i]['uv'][0] * size, (1 - verts[i]['uv'][1]) * size) for i in tri]
        d = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
        if abs(d) < 1e-9: continue
        for y in range(max(0, int(min(y0, y1, y2))), min(size, int(max(y0, y1, y2)) + 1)):
            for x in range(max(0, int(min(x0, x1, x2))), min(size, int(max(x0, x1, x2)) + 1)):
                px, py = x + 0.5, y + 0.5
                a = ((x1 - px) * (y2 - py) - (x2 - px) * (y1 - py)) / d
                b = ((x2 - px) * (y0 - py) - (x0 - px) * (y2 - py)) / d
                if a >= -0.05 and b >= -0.05 and 1 - a - b >= -0.05: mask[y * size + x] = 1
    return mask


def grow(mask, size=512, by=3):
    """The mask grown by `by` texels (so the lower mip levels keep the blade's colour at its
    edges)."""
    out = bytearray(mask)
    for _ in range(by):
        prev = bytes(out)
        for y in range(size):
            for x in range(size):
                if prev[y * size + x]: continue
                if (x > 0 and prev[y * size + x - 1]) or (x < size - 1 and prev[y * size + x + 1]) or \
                   (y > 0 and prev[(y - 1) * size + x]) or (y < size - 1 and prev[(y + 1) * size + x]):
                    out[y * size + x] = 1
    return out


def paint_knife(src, dst, blade, other):
    """`blade`/`other`: 512 x 512 masks of the texels the blade's and the other triangles use."""
    w, h, px = read_png(src)
    sx, sy = w / 512, h / 512
    out = bytearray(px)
    for i in range(0, len(out), 4):
        x, y = (i // 4) % w / sx, (i // 4) // w / sy
        m = int(y) * 512 + int(x)
        v = max(out[i:i + 3]) / 255
        if blade[m] and not other[m]:
            new = tuple(c * (0.80 + 0.25 * v) for c in mix(COLOURS['glow'], COLOURS['pale'], clamp((v - 0.55) * 2.2)))
        elif y >= KNIFE_BLADE_Y:
            new = tuple(c * (0.40 + 0.7 * v) for c in COLOURS['steel'])
        else:
            new = tuple(c * (0.45 + 0.9 * v) * brushed(x, y) for c in COLOURS['gunmetal'])
        out[i], out[i + 1], out[i + 2] = (int(clamp(c) * 255 + 0.5) for c in new)
    write_png(dst, w, h, bytes(out))


def light_blade(mesh, is_blade, slot, label):
    """The knife keeps its own shape: every sub-mesh takes the new atlas and drops its
    environment map (the steel's shine), and the blade's vertices take full white (no baked
    shade: the blade looks lit from inside, whatever the room's light)."""
    for s in mesh['subs']:
        s['texture'] = (s['texture'] & 0x8000) | slot
        s['env'] = 0
    n = 0
    for v in mesh['verts']:
        if is_blade(v['pos']):
            v['argb'] = BRIGHT
            n += 1
    print(f'{label}: {n} blade vertices lit')


KNIFE_BLADE_Y = 280


# The orb is drawn ORB_SCALE times the rocket's size (only drawn: the hits come from the N64
# model's own box, which stays), with its tail on the object's origin, where its ray starts
# (pd_phantom.h, "The ray"): the whole rocket flies ahead of its ray.
ORB_SCALE = 2.5


def grow_orb(mesh):
    tail = min(v['pos'][2] for v in mesh['verts'])  # the rocket points along +z
    for v in mesh['verts']:
        x, y, z = v['pos']
        v['pos'] = (x * ORB_SCALE, y * ORB_SCALE, (z - tail) * ORB_SCALE)
    print(f'orb: {ORB_SCALE}x, its tail (z {tail:.0f}) moved to the origin')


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
    ids = ','.join(f'{d[k]:X}' for d in ALL for k in ('n64', 'mesh'))
    run(unpack, 'pack', os.path.join(data_dir, 'PackedSegFile'), ids, files)
    textures = ','.join(f'{d["tex"]:X}' for d in ALL)
    run(unpack, 'tex', raw, textures, tex)
    py('textures.py', raw, tex, png, textures)
    f = lambda n: os.path.join(files, f'file_{n:04X}.bin')
    mesh = {id(d): xf.read_mesh(open(f(d['mesh']), 'rb').read()) for d in ALL}
    M = lambda d: mesh[id(d)]
    src_png = lambda d: os.path.join(png, f'tex_{d["tex"]:04X}.png')
    new_png = lambda d: os.path.join(png, f'phantom_{d["slot"]:04X}.png')

    # 2-3: the launcher (both views) and the orb, the rocket
    for d, label in ((LAUNCHER_FP, 'launcher, first person'), (LAUNCHER_TP, 'launcher, third person')):
        light_glowing(M(d), paint_launcher(src_png(d), new_png(d)), d['slot'], label)
    light_glowing(M(ORB), paint_launcher(src_png(ORB), new_png(ORB), tint=0.35), ORB['slot'], 'orb', everything=True)
    grow_orb(M(ORB))

    # the Hands: the Combat Knife's own shape, its blade (first person: in front of the guard,
    # x > 13.5; third person: z < -15) a glowing spectral cyan
    for d, is_blade in ((HANDS_FP, lambda q: q[0] > 13.5), (HANDS_TP, lambda q: q[2] < -15.0)):
        knife = M(d)
        blade = raster_uvs(knife, lambda ps: all(is_blade(q) for q in ps))
        other = raster_uvs(knife, lambda ps: not all(is_blade(q) for q in ps))
        paint_knife(src_png(d), new_png(d), grow(blade), other)
        light_blade(knife, is_blade, d['slot'], 'Hands, ' + ('first' if d is HANDS_FP else 'third') + ' person')

    # write the meshes; 4: the N64 files, linking the new meshes; 5: the texture slots
    for d in ALL:
        open(os.path.join(game, f'file_{d["new_mesh"]:04X}.bin'), 'wb').write(xf.write_mesh(M(d)))
        data, changed = relink_n64(open(f(d['n64']), 'rb').read(), d['new_mesh'], d['mesh'])
        open(os.path.join(game, f'file_{d["new_n64"]:04X}.bin'), 'wb').write(data)
        print(f'N64 file 0x{d["new_n64"]:04X} (from 0x{d["n64"]:04X}): {changed} links 0x{d["mesh"]:04X} -> '
              f'0x{d["new_mesh"]:04X}')
        py('texpack.py', raw, f'{d["slot"]:X}', new_png(d), '--slot', f'{d.get("donor", d["tex"]):X}',
           '-o', os.path.join(game, f'tex_{d["slot"]:04X}.bin'))

    # 6: the cyan fire
    fire = ','.join(f'{FIRE_TEX + i:X}' for i in range(FIRE_FRAMES))
    run(unpack, 'tex', raw, fire, tex)
    py('textures.py', raw, tex, png, fire)
    for i in range(FIRE_FRAMES):
        src, slot = FIRE_TEX + i, fire_slot(i)
        dst = os.path.join(png, f'phantom_fire_{slot:04X}.png')
        paint_fire(os.path.join(png, f'tex_{src:04X}.png'), dst)
        py('texpack.py', raw, f'{slot:X}', dst, '--slot', f'{src:X}', '-o', os.path.join(game, f'tex_{slot:04X}.bin'))
    print(f'cyan fire: textures 0x{FIRE_TEX:04X}-0x{FIRE_TEX + FIRE_FRAMES - 1:04X} -> slots '
          f'0x{fire_slot(0):04X}-0x{fire_slot(FIRE_FRAMES - 1):04X}')

    for override in installs:
        os.makedirs(override, exist_ok=True)
        for name in sorted(os.listdir(game)):
            shutil.copy(os.path.join(game, name), os.path.join(override, name))
        print('installed in', override)


if __name__ == '__main__':
    main()
