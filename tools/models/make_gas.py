# The gas weapon (weapon 0x39, src/pd_gas.h): its textures and its model.
#
#   python make_gas.py <work dir> [--blender <blender.exe>] [--quick] [--no-bake] [--install <override dir>]
#
# (Without --blender only the effects are made. --quick: a coarse bake for trying things. --no-bake: packs the
# model that is already in <work dir>.)
#
#      slot    what                                                          format and size like
#      0xDA6   a puff of gas: white, the game code gives it its green         0x000A (the Laser's glow)
#      0xDA7   the mine's skin (pd_gas.h MineShape: its rows run up the mine) 0x000A
#      0xDA8   a puff on fire: more torn, white too                           0x000A
#      0xD9D   the gun                                                        0x15C9 (the Shotgun's)
#      0xDA9-0xDB6, 0xD32-0xD3C   green fire: every second one of the game's 50 pictures of an explosion
#              (0xE1F-0xE50) with its colours turned (green_fire), as make_phantom.py's cyan one
#      0xD3D-0xD3F   three of those cut out, for our own flames (flame)        0x000A
#
# blender/gas_model.py makes the gun; glb2xbla.py turns it into files 0x2BC-0x2BF on the SuperDragon's skeletons
# (first person 0x4C1, mesh 0x9E2; third person and pickup 0x354, mesh 0x82C).
import colorsys
import os
import subprocess
import sys

import numpy as np

import gun_build as gun
import make_shredder as shredder
import xbla_format as xbla
from recolour import read_png, write_png

FP = dict(n64=0x4C1, mesh=0x9E2, new_n64=0x2BC, new_mesh=0x2BD)
TP = dict(n64=0x354, mesh=0x82C, new_n64=0x2BE, new_mesh=0x2BF)
SIZE = 128


def clouds(seed, first=3, octaves=5, rough=0.55):
    """Soft noise, 0 to 1: random values on finer and finer grids, smoothly joined."""
    random = np.random.default_rng(seed)
    out, weight, total = np.zeros((SIZE, SIZE)), 1.0, 0.0
    for o in range(octaves):
        n = first * 2 ** o
        grid = random.random((n + 1, n + 1))
        at = np.linspace(0, n, SIZE, endpoint=False)
        i, f = at.astype(int), at % 1
        f = f * f * (3 - 2 * f)
        rows = grid[i][:, i] * (1 - f) + grid[i][:, i + 1] * f
        below = grid[i + 1][:, i] * (1 - f) + grid[i + 1][:, i + 1] * f
        out += weight * (rows * (1 - f[:, None]) + below * f[:, None])
        total += weight
        weight *= rough
    out /= total
    return np.clip((out - out.min()) / (out.max() - out.min()), 0, 1)


def puff(seed, torn, dark):
    """A round puff that ends well before the picture does. `torn`: how much its edge is eaten away; `dark`:
    how dark its folds are."""
    y, x = (np.mgrid[0:SIZE, 0:SIZE] - (SIZE - 1) / 2) / (SIZE / 2)
    r = np.hypot(x, y)
    noise, folds = clouds(seed), clouds(seed + 1, 4)
    out = np.ones((SIZE, SIZE, 4))
    edge = np.clip(1.0 - (r + torn * (noise - 0.5)) / 0.95, 0, 1)
    out[..., 3] = np.clip(1.7 * edge * edge * (3 - 2 * edge), 0, 1) * (0.72 + 0.28 * noise) * np.clip((0.99 - r) * 12, 0, 1)
    out[..., :3] = (1 - dark * folds)[..., None]
    return out


def mine_skin():
    """The mine: s runs round it, t from its foot to the top of its window."""
    out = np.ones((SIZE, SIZE, 4))
    t = np.linspace(0, 1, SIZE)[:, None]
    s = np.linspace(0, 1, SIZE, endpoint=False)[None, :]
    light = 0.80 + 0.20 * np.cos(2 * np.pi * (s - 0.2))   # a soft light from one side
    def band(a, b, colour, shade=1.0):
        rows = (t[:, 0] >= a) & (t[:, 0] < b)
        out[rows, :, :3] = np.array(colour) * (light * shade * np.ones_like(t))[rows][..., None]
    white, blue, steel = (0.90, 0.91, 0.90), (0.05, 0.13, 0.42), (0.55, 0.58, 0.62)
    band(0.00, 0.12, (0.07, 0.07, 0.08))
    band(0.12, 0.30, white, 0.86)
    band(0.17, 0.24, blue)
    band(0.30, 0.46, white)
    band(0.285, 0.305, (0.98, 0.98, 0.98))                # the light on the edge
    for k in range(3):                                   # three vents in the slope, a joint between them
        round_ = np.abs((s[0] - k / 3 + 0.5) % 1 - 0.5)
        rows = (t[:, 0] > 0.34) & (t[:, 0] < 0.43)
        out[np.ix_(rows, round_ < 0.055)] = (0.03, 0.05, 0.03, 1)
        joint = np.abs((s[0] - k / 3 - 1 / 6 + 0.5) % 1 - 0.5) < 0.006
        rows = (t[:, 0] > 0.12) & (t[:, 0] < 0.46)
        out[np.ix_(rows, joint)] = (0.25, 0.26, 0.28, 1)
    band(0.46, 0.55, steel)
    band(0.55, 0.60, (0.03, 0.04, 0.03))
    glow = (t >= 0.60)
    heat = np.clip((t - 0.60) / 0.40, 0, 1)
    colour = np.stack([0.22 + 0.55 * heat, 0.62 + 0.38 * heat, 0.05 + 0.45 * heat], -1) * np.ones((1, SIZE, 1))
    out[..., :3] = np.where(glow[..., None], colour, out[..., :3])
    return np.clip(out, 0, 1)


def green_fire(source, target):
    """A picture of the game's fire with other hues, as bright, as strong and as solid as before: red becomes a deep
    green, yellow a pale yellow-green."""
    w, h, px = read_png(source)
    px = np.frombuffer(bytes(px), np.uint8).reshape(-1, 4).copy()
    for i in np.flatnonzero(px[:, 3]):
        hue, sat, val = colorsys.rgb_to_hsv(*(px[i, :3] / 255.0))
        degrees = hue * 360 - (360 if hue * 360 > 300 else 0)
        turned = 128 - np.clip(degrees, -30, 75) * 0.62
        px[i, :3] = np.round(np.array(colorsys.hsv_to_rgb(turned / 360, sat, val)) * 255)
    write_png(target, w, h, px.tobytes())


def flame(source, target):
    """One of the green pictures for our own flames, which are drawn once and not twice over each other as the
    game's: more solid, and half the size as the other effects are."""
    w, h, px = read_png(source)
    px = np.frombuffer(bytes(px), np.uint8).reshape(h, w, 4).astype(float) / 255
    px[..., 3] = np.clip(px[..., 3] * 1.4, 0, 1)
    shredder.save(target, px[::2, ::2])


def fire_slot(i):
    return 0xDA9 + i if i < 14 else 0xD32 + i - 14      # as pd_gas.h FireSlot


def make_fire(work, out):
    """The game's pictures, unpacked with their transparency (the PNGs in pd-unpack have lost it), then turned green."""
    raw, folder = os.path.join(gun.GAME, 'Textures.raw'), os.path.join(work, 'fire')
    os.makedirs(folder, exist_ok=True)
    numbers = ','.join(f'{0xE1F + i * 2:X}' for i in range(25))
    subprocess.run([gun.UNPACK, 'tex', raw, numbers, folder], check=True)
    subprocess.run([sys.executable, '-I', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'textures.py'), raw, folder, folder, numbers], check=True)
    for i in range(25):
        png = os.path.join(work, f'gas_{fire_slot(i):04X}.png')
        green_fire(os.path.join(folder, f'tex_{0xE1F + i * 2:04X}.png'), png)
        shredder.pack(fire_slot(i), png, 0xE1F + i * 2, out)
    for i, picture in enumerate((6, 15, 21)):
        png = os.path.join(work, f'gas_{0xD3D + i:04X}.png')
        flame(os.path.join(work, f'gas_{fire_slot(picture):04X}.png'), png)
        shredder.pack(0xD3D + i, png, 0x000A, out)


def make_effects(work, out):
    for slot, image in ((0xDA6, puff(5, 0.45, 0.30)), (0xDA7, mine_skin()), (0xDA8, puff(21, 0.75, 0.45))):
        png = os.path.join(work, f'gas_{slot:04X}.png')
        shredder.save(png, image)
        shredder.pack(slot, png, 0x000A, out)


# Joints. The gas in the gun's canister and the mine in the launcher need one each that the game code can move. The
# SuperDragon's unused ones (34 to 38) draw nothing, so they get those of what the hand brings in the two reloads:
# the gas that of the canister (free outside that reload; in it, it is the gas in the hand's canister), the mine that
# of the magazine (always free: gas_model.py makes no second magazine). gas_model.py marks the points with joints 38
# and 37, and here they move to where the hand's things are: {mark: (what they are drawn beside, their joint)}.
MOVES = {38: (40, 41), 37: (33, 42)}


def on_hand_joints(path):
    mesh = xbla.read_mesh(open(path, 'rb').read())
    rest = lambda joint: [mesh['bones'][joint][k] for k in (3, 7, 11)]      # minus where the joint rests
    for mark, (beside, joint) in MOVES.items():
        move = [a - b for a, b in zip(rest(beside), rest(joint))]
        marked = [v for v in mesh['verts'] if v['bones'][0] == mark]
        for v in marked: v['pos'], v['bones'] = tuple(p + m for p, m in zip(v['pos'], move)), (joint,) * 3
        print(f'joint {joint}: {len(marked)} points moved by {[round(m, 2) for m in move]}')
    for joint in (33, 39, 40, 41, 42): print(f'joint {joint} rests at {[round(-x, 3) for x in rest(joint)]}')
    open(path, 'wb').write(xbla.write_mesh(mesh))


def main():
    a, out = gun.arguments()
    make_effects(a.work, out)
    make_fire(a.work, out)
    if a.blender or a.no_bake: gun.make_model(a, out, 'gas', 0xD9D, FP, TP)
    if a.blender or a.no_bake: on_hand_joints(os.path.join(out, f'file_{FP["new_mesh"]:04X}.bin'))
    gun.install(a, out)


if __name__ == '__main__':
    main()
