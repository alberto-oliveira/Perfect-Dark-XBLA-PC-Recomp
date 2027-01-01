"""Learn from the game's own stages how each texture is used: data/texrules.json.

For every texture drawn in any stage (arenas and missions):
  s, t    how many units one repeat of it covers, along each direction of the picture:
          [low, usual, high] = 10%, 50% and 90% of the area it is drawn on
  use     share of that area on floors, walls and ceilings, in %
  m2      the area, in square metres (little area = weak evidence)
  fitted  share of the area (%) where the picture starts and ends with its piece, as
          Rare did with panels, doors and trims (a corner of a piece = a corner, or the
          middle, of the picture)

Used by the checks (a texture drawn larger or smaller than Rare ever did) and by the
fitting tool. Numbers only: nothing of the game's files is in it.

  python tools/maps/texrules.py [F:/Workspace/pd-unpack/files]
"""
import json
import os
import sys
from collections import defaultdict
from multiprocessing import Pool

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from pdmap.drawn import Drawn  # noqa: E402

OUT = os.path.join(HERE, "data", "texrules.json")
BG_FILES = range(0x01, 0x3D)          # file numbers of the stages' bg files


def scales(d):
    """Units per repeat along s and t for every triangle (inf where it doesn't change)."""
    e1, e2 = d.P[:, 1] - d.P[:, 0], d.P[:, 2] - d.P[:, 0]
    u1, u2 = d.UV[:, 1] - d.UV[:, 0], d.UV[:, 2] - d.UV[:, 0]
    # The gradient of s over the triangle: g = a e1 + b e2 with g.e1 = ds1 and g.e2 = ds2.
    a, b, c = (e1 * e1).sum(1), (e1 * e2).sum(1), (e2 * e2).sum(1)
    det = a * c - b * b
    ok = det > 1e-3
    det = np.where(ok, det, 1.0)
    out = []
    for k in (0, 1):
        x = (c * u1[:, k] - b * u2[:, k]) / det
        y = (a * u2[:, k] - b * u1[:, k]) / det
        grad = np.linalg.norm(x[:, None] * e1 + y[:, None] * e2, axis=1)
        out.append(np.where(ok & (grad > 1e-6), 1.0 / np.maximum(grad, 1e-6), np.inf))
    return out


def fitted(d):
    """True where all three corners sit on a corner or the middle of the picture."""
    return (np.abs(d.UV * 2 - np.round(d.UV * 2)) < 0.07).all(axis=(1, 2))


def measure(path):
    try:
        d = Drawn(open(path, "rb").read())
    except (ValueError, AssertionError, IndexError, KeyError):
        return None                    # a stub stage, or not a bg file
    if not len(d):
        return None
    n, area = d.normals()
    s, t = scales(d)
    return d.T, area, s, t, n[:, 1], fitted(d)


def spread(v, w):
    """10%, 50%, 90% of the values v, weighted by w."""
    keep = np.isfinite(v)
    if not keep.any():
        return None
    v, w = v[keep], w[keep]
    o = np.argsort(v)
    c = np.cumsum(w[o])
    return [round(float(v[o][np.searchsorted(c, c[-1] * q)]), 1) for q in (0.1, 0.5, 0.9)]


def main(folder="F:/Workspace/pd-unpack/files"):
    paths = [p for p in (f"{folder}/file_{i:04X}.bin" for i in BG_FILES) if os.path.exists(p) and os.path.getsize(p) > 4096]
    with Pool(6) as pool:
        found = [r for r in pool.map(measure, paths, chunksize=1) if r]
    T, area, s, t, ny, fit = (np.concatenate([r[k] for r in found]) for k in range(6))
    rules = {}
    for tex in sorted(set(T.tolist())):
        i = (T == tex) & (area > 10)
        a = area[i]
        if not len(a):
            continue
        part = lambda m: round(float(a[m].sum() / a.sum() * 100))
        up = ny[i]
        rules[f"{tex:04X}"] = dict(s=spread(s[i], a), t=spread(t[i], a), m2=round(float(a.sum()) / 1e4, 1),
                                   use=dict(floor=part(up > 0.7), wall=part(np.abs(up) <= 0.7), ceiling=part(up < -0.7)),
                                   fitted=part(fit[i]))
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("{\n" + ",\n".join(f' "{k}": {json.dumps(v)}' for k, v in rules.items()) + "\n}\n")
    print(f"{len(found)} stages, {len(rules)} textures -> {OUT}")


def load():
    with open(OUT, encoding="utf-8") as f:
        return {int(k, 16): v for k, v in json.load(f).items()}


if __name__ == "__main__":
    main(*sys.argv[1:])
