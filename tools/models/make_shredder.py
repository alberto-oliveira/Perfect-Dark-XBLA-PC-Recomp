# The Shredder (weapon 0x52, src/pd_shredder.h): its textures and its model.
#
#   python make_shredder.py <work dir> [--blender <blender.exe>] [--quick] [--no-bake] [--review <n>] [--install <override dir>]
#
# (Without --blender only the effects are made. --quick: a small, coarse bake for trying things.
# --no-bake: packs the model that is already in <work dir>.)
#
# 1. The effects' textures, painted here from formulas (no game texture is copied):
#      slot    what                                             format and size like
#      0xD24   the bolt: a comet, electric blue, white core     0x085A (the Mauler's, green)
#      0xD25   the same with a longer and whiter core           0x085A
#      0xD26   the energy wave: a ring                          0x000A (the Laser's glow)
#    Transparency makes the shape: the colour is blue all over, so no dark edge shows.
#
# 2. The model: blender/shredder_model.py makes it and bakes its texture; glb2xbla.py turns it
#    into game meshes, linked by copies of the Shotgun's N64 files (its skeleton and animations):
#      what                     N64 file (from)   mesh (from)      model number
#      first person             0x2A8 (0x386)     0x2A9 (0xA28)
#      third person, pickup     0x2AA (0x359)     0x2AB (0x85A)    0x116 (a solo-only object)
#    Its texture is slot 0xD28 (like the Shotgun's 0x15C9: 1024 x 1024).
# 3. The muzzle flash: a flat, round, blue burst (`burst`), 0xD29 for the third person (in a slot
#    like 0x96A) and 0xD2A-0xD2D for its four quarters in the first person (like 0x3AD, 0x3AB,
#    0x3AC, 0x3AE); the N64 copies point at them, at the Shredder's own muzzle.
#
# Files whose names start with tex_ go into the override folder (assets\DataFiles\override);
# nothing that is there already is touched (the Carom LX's old files stay too).
import argparse, os, shutil, struct, subprocess, sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import xbla_format as xbla  # noqa: E402
from recolour import read_png, write_png  # noqa: E402

GAME = os.path.join(HERE, '..', '..', 'game', 'DataFiles')
RAW = os.path.join(GAME, 'Textures.raw')

DEEP = np.array([0.08, 0.34, 1.0])   # the electric blue
LIGHT = np.array([0.45, 0.80, 1.0])  # halfway to the core
WHITE = np.array([0.94, 0.99, 1.0])


def smooth(a, b, x):
    """0 below a, 1 above b, an even curve between."""
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blend(core):
    """Blue -> light blue -> white as `core` goes 0 -> 0.5 -> 1."""
    c = core[..., None]
    return np.where(c < 0.5, DEEP + (LIGHT - DEEP) * c * 2, LIGHT + (WHITE - LIGHT) * (c * 2 - 1))


def comet(core_width, core_start):
    """128 x 256: the head near the bottom (v = 1), the tail tapering to the top."""
    y, x = np.mgrid[0:256, 0:128]
    v, u = (y + 0.5) / 256, np.abs((x + 0.5) / 128 * 2 - 1)   # u: 0 in the middle, 1 at the edge
    # How wide the glow is: grows along the tail, then rounds off at the head.
    round_head = np.sqrt(np.clip(1 - np.clip((v - 0.76) / 0.20, 0, 1) ** 2, 0, 1))
    width = (0.10 + 0.90 * np.sqrt(np.clip(v / 0.76, 0, 1))) * round_head
    d = u / np.maximum(width, 1e-3)
    fade_in = smooth(0.02, 0.45, v)
    glow = np.clip(1 - d, 0, 1) ** 1.6 * 0.80 * fade_in * (round_head > 0)
    core_w = core_width * (0.35 + 0.65 * smooth(core_start, 0.75, v)) * round_head
    core = np.clip(1.35 - u / np.maximum(core_w, 1e-3), 0, 1) * smooth(core_start, core_start + 0.30, v)
    core *= round_head > 0
    alpha = np.clip(glow + core, 0, 1)
    return np.dstack([blend(np.clip(core + glow * 0.35, 0, 1)), alpha])


def ring():
    """128 x 128: a thin bright rim with a softer band inside it, and a faint second ripple."""
    y, x = np.mgrid[0:128, 0:128]
    r = np.hypot((x + 0.5) / 64 - 1, (y + 0.5) / 64 - 1)
    rim = np.exp(-((r - 0.86) / 0.045) ** 2)
    band = np.where(r < 0.86, np.exp(-((r - 0.86) / 0.24) ** 2), 0) * 0.55
    ripple = np.exp(-((r - 0.52) / 0.05) ** 2) * 0.35
    alpha = np.clip(rim + band + ripple, 0, 1) * (1 - smooth(0.92, 0.99, r))
    return np.dstack([blend(np.clip(rim, 0, 1) * 0.9), alpha])


def save(path, image):
    h, w = image.shape[:2]
    write_png(path, w, h, (np.clip(image, 0, 1) * 255 + 0.5).astype(np.uint8).tobytes())


def pack(slot, png, donor, out_dir):
    """tex_<slot>.bin and .hdr: the picture as the game stores it, in a slot like `donor`."""
    subprocess.run([sys.executable, '-I', os.path.join(HERE, 'texpack.py'), RAW, f'{slot:X}', png, '--slot',
                    f'{donor:X}', '-o', os.path.join(out_dir, f'tex_{slot:04X}.bin')], check=True)


def make_effects(work, out):
    for slot, image, donor in ((0xD24, comet(0.20, 0.15), 0x085A), (0xD25, comet(0.30, 0.02), 0x085A),
                               (0xD26, ring(), 0x000A)):
        png = os.path.join(work, f'shredder_{slot:04X}.png')
        save(png, image)
        pack(slot, png, donor, out)


# ---- The model ------------------------------------------------------------------------------

FP = dict(glb='shredder_fp.glb', n64=0x386, mesh=0xA28, new_n64=0x2A8, new_mesh=0x2A9)
TP = dict(glb='shredder_tp.glb', n64=0x359, mesh=0x85A, new_n64=0x2AA, new_mesh=0x2AB)
GUN_SLOT, GUN_DONOR = 0xD28, 0x15C9
TP_FLASH, PETALS = (0x96A, 0xD29), {0x3AD: 0xD2A, 0x3AB: 0xD2B, 0x3AC: 0xD2C, 0x3AE: 0xD2D}
TP_FLASH_SIZE = (130, 130, 130)  # the Shotgun's is longer than wide: 180, 138, 142
MUZZLE_AHEAD = 33  # how much further forward than the Shotgun's our muzzle is, in N64 units (1/10 of the mesh's)


def tool(script, *args): subprocess.run([sys.executable, '-I', os.path.join(HERE, script), *map(str, args)], check=True)


# The first person's flash: four squares side by side, one for each quarter of the burst.
# For each: its texture, the way it lies from the middle (x, y), and the corner of its texture
# that is in the middle (0 = the first texel, 1 = the last), as in the Shotgun's four petals.
QUARTERS = [(0xD2A, (1, -1), (1, 1)), (0xD2B, (1, 1), (1, 0)), (0xD2C, (-1, 1), (0, 0)), (0xD2D, (-1, -1), (0, 1))]
FLASH_VERTICES = 0x2F00   # in the first person's N64 file: 16 of 12 bytes (x y z, 2 flags, s t)
FLASH_RADIUS = 88         # N64 units: a little wider than the gun's front, so it shows around it


def burst(x, y):
    """The burst's picture at x, y (-1 to 1): a white-hot middle, short uneven rays, a thin ring
    (a small copy of the energy waves) and a soft glow."""
    r, angle = np.hypot(x, y), np.arctan2(y, x)
    # The rays: a direction, a length and a width each.
    rays = np.zeros_like(r)
    for at, length, width in ((0.35, 0.95, 0.10), (1.20, 0.70, 0.13), (1.95, 0.90, 0.09), (2.85, 0.75, 0.12),
                              (-2.65, 0.95, 0.10), (-1.85, 0.68, 0.14), (-1.15, 0.92, 0.09), (-0.40, 0.72, 0.12)):
        off = np.abs(np.angle(np.exp(1j * (angle - at))))          # how far from the ray's direction
        side = off * np.maximum(r, 0.05) / (width * np.clip(1 - r / length, 1e-3, 1))
        rays = np.maximum(rays, np.clip(1 - side, 0, 1) * np.clip(1.4 * (1 - r / length), 0, 1))
    core = np.exp(-(r / 0.24) ** 2)
    ring_ = np.exp(-((r - 0.58) / 0.045) ** 2) * 0.42
    glow = np.clip(1 - r, 0, 1) ** 2 * 0.42
    alpha = np.clip(core + rays * 0.9 + ring_ + glow, 0, 1) * (1 - smooth(0.88, 1.0, r))
    return np.dstack([blend(np.clip(core * 1.3 + rays * 0.75 + ring_ * 0.4, 0, 1)), alpha])


def make_flashes(work, out):
    # The third person's: the whole burst, in the middle of its picture as the Shotgun's is.
    y, x = np.mgrid[0:256, 0:256]
    png = os.path.join(work, f'shredder_{TP_FLASH[1]:04X}.png')
    save(png, burst((x + 0.5) / 128 - 1, (y + 0.5) / 128 - 1))
    pack(TP_FLASH[1], png, TP_FLASH[0], out)
    donors = {new: old for old, new in PETALS.items()}
    v, u = np.mgrid[0:32, 0:32]
    for slot, (qx, qy), (mid_u, mid_v) in QUARTERS:
        # how far each texel is from the texture's corner that lies in the middle, 0 to 1
        across, along = np.abs(u - mid_u * 31) / 31, np.abs(v - mid_v * 31) / 31
        png = os.path.join(work, f'shredder_{slot:04X}.png')
        save(png, burst(across * qx, along * qy))
        pack(slot, png, donors[slot], out)


def flat_flash(path):
    """The Shotgun's four petals make a cone 575 units long, out of the muzzle: along the bolt, so
    the two were hard to tell apart. Ours are four squares that make one flat burst at the muzzle."""
    d = bytearray(open(path, 'rb').read())
    for i, (_, (qx, qy), (mid_u, mid_v)) in enumerate(QUARTERS):
        # Each petal's vertices: the middle, the outer corner, its end on the y axis or the x
        # axis, its end on the other. Which is which is read from where they are.
        for k in range(4):
            o = FLASH_VERTICES + (i * 4 + k) * 12
            x, y, z = struct.unpack_from('>3h', d, o)
            out_x, out_y = int(abs(x) > 5), int(abs(y) > 5)
            s = 992 * abs(mid_u - out_x)
            t = 1984 * abs(mid_v - out_y)  # twice: the game takes these slots' height as 64, not 32
            struct.pack_into('>3h', d, o, out_x * qx * FLASH_RADIUS, out_y * qy * FLASH_RADIUS, MUZZLE_AHEAD + 4)
            struct.pack_into('>2h', d, o + 8, s, t)
    open(path, 'wb').write(d)


def blue_first_person_flash(path):
    """The flash's display list names its textures as {C0580004, number}: ours instead."""
    d = bytearray(open(path, 'rb').read())
    changed = 0
    for o in range(0, len(d) - 7, 8):
        mark, number = struct.unpack_from('>II', d, o)
        if mark == 0xC0580004 and number in PETALS:
            struct.pack_into('>I', d, o + 4, PETALS[number])
            changed += 1
    # The model's own texture list (12 bytes each, the number first) tells the game what to load.
    count = struct.unpack_from('>h', d, 0x16)[0]
    first = struct.unpack_from('>I', d, 0x18)[0] - 0x05000000
    for o in range(first, first + count * 12, 12):
        number = struct.unpack_from('>I', d, o)[0]
        if number in PETALS: struct.pack_into('>I', d, o, PETALS[number])
    if changed != len(PETALS): sys.exit(f'first-person flash: {changed} textures found, {len(PETALS)} expected')
    open(path, 'wb').write(d)


def blue_third_person_flash(path):
    """The flash is a chrgunfire node (type 0x0C): its position, its size, its texture."""
    d = bytearray(open(path, 'rb').read())
    base = 0x05000000
    u32 = lambda o: struct.unpack_from('>I', d, o)[0]
    stack, seen, done = [u32(0)], set(), False
    while stack:
        p = stack.pop()
        while p and p not in seen and 0 <= p - base < len(d):
            seen.add(p)
            o = p - base
            if d[o + 1] == 0x0C:
                node = u32(o + 4) - base
                struct.pack_into('>i', d, u32(node + 24) - base, TP_FLASH[1])
                x, y, z = struct.unpack_from('>3f', d, node)
                struct.pack_into('>3f', d, node, x - MUZZLE_AHEAD, y, z)
                struct.pack_into('>3f', d, node + 12, *TP_FLASH_SIZE)
                done = True
            if u32(o + 0x14): stack.append(u32(o + 0x14))
            p = u32(o + 0x0C)
    if not done: sys.exit('no flash node in the third-person file')
    open(path, 'wb').write(d)


def moving_joints(path):
    """The drum and the front hang on two joints that the Shotgun has but its own mesh doesn't use. They get
    the body's resting place here; where they are in the game is up to main.cpp ShredPoseGun."""
    mesh = xbla.read_mesh(open(path, 'rb').read())
    for joint in (35, 36): mesh['bones'][joint] = mesh['bones'][33]
    open(path, 'wb').write(xbla.write_mesh(mesh))


def make_model(work, out, blender, quick, bake, review):
    model = os.path.join(work, 'model')
    if bake:
        subprocess.run([blender, '--background', '--factory-startup', '--python-exit-code', '1', '--python',
                        os.path.join(HERE, 'blender', 'shredder_model.py'), '--', model, *(['--quick'] if quick else []),
                        *(['--review', review] if review else [])], check=True)
    unpack = os.path.join(HERE, 'pdunpack', 'pdunpack.exe')
    subprocess.run([unpack, 'pack', os.path.join(GAME, 'PackedSegFile'), ','.join(f'{d[k]:X}' for d in (FP, TP) for k in ('n64', 'mesh')), work], check=True)
    file = lambda n: os.path.join(work, f'file_{n:04X}.bin')
    for d in (FP, TP):
        tool('glb2xbla.py', os.path.join(model, d['glb']), '--template-n64', file(d['n64']), '--template-mesh', file(d['mesh']),
             '--mesh-id', f'{d["new_mesh"]:X}', '--file-id', f'{d["new_n64"]:X}', '-o', out)
    fp, tp = (os.path.join(out, f'file_{d["new_n64"]:04X}.bin') for d in (FP, TP))
    moving_joints(os.path.join(out, f'file_{FP["new_mesh"]:04X}.bin'))
    flat_flash(fp)
    blue_first_person_flash(fp)
    blue_third_person_flash(tp)
    # The third person's picture is the same one: no second texture to load.
    w, h, data = read_png(os.path.join(model, 'shredder.png'))
    png = os.path.join(model, 'shredder.png')
    if w != 1024:  # a --quick bake: each texel doubled
        png = os.path.join(work, 'shredder_1024.png')
        image = np.frombuffer(bytes(data), np.uint8).reshape(h, w, 4)
        write_png(png, 1024, 1024, image.repeat(1024 // h, 0).repeat(1024 // w, 1).tobytes())
    pack(GUN_SLOT, png, GUN_DONOR, out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument('work')
    p.add_argument('--install')
    p.add_argument('--blender')
    p.add_argument('--quick', action='store_true')
    p.add_argument('--no-bake', action='store_true')
    p.add_argument('--review', help='also saves model/shredder_textures_v<REVIEW>.blend, for the user to look at')
    a = p.parse_args()
    out = os.path.join(a.work, 'files')
    os.makedirs(out, exist_ok=True)
    make_effects(a.work, out)
    if a.blender or a.no_bake:
        make_flashes(a.work, out)
        make_model(a.work, out, a.blender, a.quick, not a.no_bake, a.review)
    if a.install:
        for name in sorted(os.listdir(out)):
            shutil.copy2(os.path.join(out, name), os.path.join(a.install, name))
            print('installed', name)


if __name__ == '__main__':
    main()
