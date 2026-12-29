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
#
# blender/gas_model.py makes the gun; glb2xbla.py turns it into files 0x2BC-0x2BF on the SuperDragon's skeletons
# (first person 0x4C1, mesh 0x9E2; third person and pickup 0x354, mesh 0x82C).
import os

import numpy as np

import gun_build as gun
import make_shredder as shredder
import xbla_format as xbla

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


def make_effects(work, out):
    for slot, image in ((0xDA6, puff(5, 0.45, 0.30)), (0xDA7, mine_skin()), (0xDA8, puff(21, 0.75, 0.45))):
        png = os.path.join(work, f'gas_{slot:04X}.png')
        shredder.save(png, image)
        shredder.pack(slot, png, 0x000A, out)


GAS_MARK, GUN_CAN, HAND_CAN = 38, 40, 41      # joints


def gas_on_hand_joint(path):
    """The gas in the gun's canister needs a joint that the game code can turn and stretch. The SuperDragon's unused
    ones (34 to 38) draw nothing, so it goes on that of the canister in the hand, which is free outside a reload:
    gas_model.py marks it with joint 38, and here it moves to where the hand's canister is. In a reload it is thus
    the gas of the canister in the hand (pd_gas.h kGasJoint)."""
    mesh = xbla.read_mesh(open(path, 'rb').read())
    rest = lambda joint: [mesh['bones'][joint][k] for k in (3, 7, 11)]      # minus where the joint rests
    move = [a - b for a, b in zip(rest(GUN_CAN), rest(HAND_CAN))]
    marked = [v for v in mesh['verts'] if v['bones'][0] == GAS_MARK]
    for v in marked:
        v['pos'], v['bones'] = tuple(p + m for p, m in zip(v['pos'], move)), (HAND_CAN,) * 3
    open(path, 'wb').write(xbla.write_mesh(mesh))
    print(f'the gas: {len(marked)} points moved by {[round(m, 2) for m in move]}')


def main():
    a, out = gun.arguments()
    make_effects(a.work, out)
    if a.blender or a.no_bake: gun.make_model(a, out, 'gas', 0xD9D, FP, TP)
    if a.blender or a.no_bake: gas_on_hand_joint(os.path.join(out, f'file_{FP["new_mesh"]:04X}.bin'))
    gun.install(a, out)


if __name__ == '__main__':
    main()
