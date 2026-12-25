# The Phantom's own files (pd_phantom.h): its model, the spirit's textures, the Wraith Hands and the
# cyan fire.
#
#   python make_phantom.py <work dir> [--blender <blender.exe>] [--quick] [--no-bake] [--install <override dir>]
#
# (Without --blender the gun's model is left out. --quick: a small, coarse bake for trying things.
# --no-bake: packs the model that is already in <work dir>.)
#
# 1. The gun (weapon 0x43): blender/phantom_model.py makes it and bakes its texture; gun_build.py
#    turns it into game meshes, linked by copies of the Rocket Launcher's N64 files (its skeleton
#    and animations). Its texture is slot 0xD13 (like the Shotgun's 0x15C9: 1024 x 1024).
# 2. The spirit it fires: two white textures, painted here from formulas (format and size like
#    0x000A, the Laser's glow); the game code tints them. Transparency makes the shape.
#      0xD8A   a ribbon of smoke: across it from left to right, along it from top to bottom
#      0xD8B   the soul: a soft glow with a bright heart and a few curls
# 3. The Wraith Hands (weapon 0x45, from the Combat Knife): the knife's own shape, its blade a
#    glowing spectral cyan (full-white vertex colours: lit from inside), its handle gunmetal. The
#    edits are done in Python, straight on the XBLA meshes.
# 4. The cyan fire: the 50 frames of an explosion's flames (textures 0xE1F-0xE50) turned from
#    orange to cyan (paint_fire), in texture slots 0xD50-0xD83 (not 0xD72, 0xD74); the Phantom's
#    explosions are drawn from them (pd_phantom.h, "Cyan fire").
#
#   what              N64 file (from)    mesh (from)      texture slot (like)   model number
#   gun, 1st          0x28F (0x388)      0x290 (0x9E0)    0xD13 (0x15C9)
#   gun, 3rd          0x291 (0x35B)      0x292 (0x83E)    the same              0x1A4
#   Hands, 1st        0x295 (0x38F)      0x296 (0xA12)    0xD16 (0x154D)
#   Hands, 3rd        0x297 (0x362)      0x298 (0x849)    0xD17 (0xFA7)         0x1A2
# The model numbers are borrowed: solo-only objects of a gun's scale (409) that are neither a
# weapon's third-person model nor a multiplayer pickup. src/pd_custom_weapons.h gives the weapons
# their files.
#
# (Before 2026-12-26 the gun was a recoloured Rocket Launcher that shot a rocket model of its own,
# files 0x293-0x294 and slots 0xD14-0xD15; that script is in the history at ffe0191.)

import colorsys, math, os, random, subprocess, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gun_build as gb            # noqa: E402
import xbla_format as xf          # noqa: E402
from glb2xbla import relink_n64   # noqa: E402
from make_shredder import save, smooth  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

FP = dict(n64=0x388, mesh=0x9E0, new_n64=0x28F, new_mesh=0x290)
TP = dict(n64=0x35B, mesh=0x83E, new_n64=0x291, new_mesh=0x292)
SLOT = 0xD13
RIBBON, SOUL, FX_DONOR = 0xD8A, 0xD8B, 0x000A
HANDS_FP = dict(n64=0x38F, mesh=0xA12, tex=0x154D, new_n64=0x295, new_mesh=0x296, slot=0xD16, donor=0xFC7)
HANDS_TP = dict(n64=0x362, mesh=0x849, tex=0xFA7, new_n64=0x297, new_mesh=0x298, slot=0xD17, donor=0xFC7)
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
    steel=(0.50, 0.55, 0.60),
    glow=(0.45, 0.92, 1.00),   # the Phantom's cyan (pd_phantom.h kBlastColour 0x70E8FF)
    pale=(0.85, 1.00, 1.00),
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


# ---- 2. The spirit ------------------------------------------------------------------------

def white(alpha):
    return np.dstack([np.ones(alpha.shape + (3,)), np.clip(alpha, 0, 1)])


def ribbon():
    """Smoke: strands along the ribbon that drift from side to side, soft towards its edges."""
    y, x = np.mgrid[0:128, 0:128]
    x, y = (x + 0.5) / 64 - 1, (y + 0.5) / 128
    bent = x + 0.16 * np.sin(5.0 * y + 0.6) + 0.07 * np.sin(13.0 * y + 2.0)
    strands = 0.5 + 0.5 * np.sin(9.0 * bent + 1.5 * np.sin(4.0 * y))
    fine = 0.5 + 0.5 * np.sin(23.0 * bent - 6.0 * y + 1.0)
    body = np.exp(-(bent / 0.50) ** 2)
    return white(body * (0.30 + 0.55 * strands + 0.25 * fine) * (1 - smooth(0.72, 1.0, np.abs(x))))


def soul():
    """A round glow, a bright heart, and faint curls that turn round it."""
    y, x = np.mgrid[0:128, 0:128]
    x, y = (x + 0.5) / 64 - 1, (y + 0.5) / 64 - 1
    r, angle = np.hypot(x, y), np.arctan2(y, x)
    curls = np.clip(np.sin(3 * angle + 7.0 * r), 0, 1) ** 2 * np.exp(-((r - 0.48) / 0.24) ** 2)
    return white((np.exp(-(r / 0.24) ** 2) + 0.42 * np.exp(-(r / 0.50) ** 2) + 0.28 * curls) * (1 - smooth(0.80, 1.0, r)))


def make_spirit(work, out):
    for slot, image in ((RIBBON, ribbon()), (SOUL, soul())):
        png = os.path.join(work, f'phantom_{slot:04X}.png')
        save(png, image)
        gb.pack(slot, png, FX_DONOR, out)


# ---- 4. The cyan fire --------------------------------------------------------------------------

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


# ---- 3. The Wraith Hands ------------------------------------------------------------------------

def brushed(x, y):
    """Brushed metal at atlas pixel (x, y) (in 512ths): fine streaks along x, 0.9-1.06."""
    r = random.Random(int(y * 3) * 7919)
    return 0.95 + 0.07 * r.random() + 0.03 * math.sin(x / 9.0 + r.random() * 6.0)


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


def make_hands(work, out, tex, png):
    """The Combat Knife's own shape, its blade (first person: in front of the guard, x > 13.5; third
    person: z < -15) a glowing spectral cyan."""
    raw = os.path.join(gb.GAME, 'Textures.raw')
    both = (HANDS_FP, HANDS_TP)
    gb.unpack([d[k] for d in both for k in ('n64', 'mesh')], work)
    textures = ','.join(f'{d["tex"]:X}' for d in both)
    run(gb.UNPACK, 'tex', raw, textures, tex)
    py('textures.py', raw, tex, png, textures)
    read = lambda n: open(os.path.join(work, f'file_{n:04X}.bin'), 'rb').read()
    for d, is_blade in ((HANDS_FP, lambda q: q[0] > 13.5), (HANDS_TP, lambda q: q[2] < -15.0)):
        knife = xf.read_mesh(read(d['mesh']))
        blade = raster_uvs(knife, lambda ps: all(is_blade(q) for q in ps))
        other = raster_uvs(knife, lambda ps: not all(is_blade(q) for q in ps))
        image = os.path.join(png, f'phantom_{d["slot"]:04X}.png')
        paint_knife(os.path.join(png, f'tex_{d["tex"]:04X}.png'), image, grow(blade), other)
        light_blade(knife, is_blade, d['slot'], 'Hands, ' + ('first' if d is HANDS_FP else 'third') + ' person')
        open(os.path.join(out, f'file_{d["new_mesh"]:04X}.bin'), 'wb').write(xf.write_mesh(knife))
        data, changed = relink_n64(read(d['n64']), d['new_mesh'], d['mesh'])
        open(os.path.join(out, f'file_{d["new_n64"]:04X}.bin'), 'wb').write(data)
        gb.pack(d['slot'], image, d['donor'], out)


def make_fire(out, tex, png):
    raw = os.path.join(gb.GAME, 'Textures.raw')
    fire = ','.join(f'{FIRE_TEX + i:X}' for i in range(FIRE_FRAMES))
    run(gb.UNPACK, 'tex', raw, fire, tex)
    py('textures.py', raw, tex, png, fire)
    for i in range(FIRE_FRAMES):
        src, slot = FIRE_TEX + i, fire_slot(i)
        image = os.path.join(png, f'phantom_fire_{slot:04X}.png')
        paint_fire(os.path.join(png, f'tex_{src:04X}.png'), image)
        gb.pack(slot, image, src, out)


def main():
    a, out = gb.arguments()
    tex, png = os.path.join(a.work, 'tex'), os.path.join(a.work, 'png')
    for f in (tex, png): os.makedirs(f, exist_ok=True)
    make_spirit(a.work, out)
    if a.blender or a.no_bake: gb.make_model(a, out, 'phantom', SLOT, FP, TP)
    make_hands(a.work, out, tex, png)
    make_fire(out, tex, png)
    gb.install(a, out)


if __name__ == '__main__':
    main()
