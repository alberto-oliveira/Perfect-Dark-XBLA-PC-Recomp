"""What the ragdoll lab works with, made from the game's own files and from poses recorded in the game.

    python export.py mesh <out/mesh.txt>                     a body's mesh, in the standing pose
    python export.py starts <out/starts.txt> <ragposes...>   the moments before a death, from recorded poses
    python export.py angles <ragposes...>                    how far each joint goes in the game's animations

The outputs come from the game: keep them out of git (out/ is ignored).
"""
import pathlib, sys
import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "models"))
from xbla_format import read_mesh  # noqa: E402

UNPACK = "F:/Workspace/pd-unpack/files/file_%04X.bin"
PARTS = ["pelvis", "chest", "head", "upperarmA", "forearmA", "handA", "upperarmB", "forearmB", "handB",
         "thighA", "shinA", "footA", "thighB", "shinB", "footB"]
PARENT = [-1, 0, 1, 1, 3, 4, 1, 6, 7, 0, 9, 10, 0, 12, 13]
# The probe's slots (neck, waist, shoulders ...) for each part.
SLOT = [4, 1, 0, 2, 5, 6, 3, 7, 8, 9, 10, 11, 12, 13, 14]


def mesh(out, file=2484):
    """A body in trousers: its vertices are in the standing pose, facing +z."""
    m = read_mesh(open(UNPACK % file, "rb").read())
    joints = {}
    for i, b in enumerate(m["bones"]):
        r = np.array([[b[0], b[1], b[2]], [b[4], b[5], b[6]], [b[8], b[9], b[10]]])
        joints[i] = -r.T @ np.array([b[3], b[7], b[11]])
    joints[0] = joints[1] + [0, 42, 0]  # the head's own model isn't in this mesh
    left, right = (2, 5, 6), (3, 7, 8)
    legs = [(9, 10, 11), (12, 13, 14)]
    if joints[9][0] < 0: legs.reverse()
    bone_of = [4, 1, 0, *left, *right, *legs[0], *legs[1]]
    part_of = {b: p for p, b in enumerate(bone_of)}
    with open(out, "w") as f:
        for b in bone_of: print(*np.round(joints[b], 3), file=f)
        print(len(m["verts"]), len(m["indices"]), file=f)
        for v in m["verts"]:
            print(*np.round(v["pos"], 3), *[part_of.get(b, 0) for b in v["bones"]], *np.round(v["weights"], 4), file=f)
        print(*m["indices"], file=f)


def quat(r):
    """The quaternion (w, x, y, z) of a rotation matrix whose COLUMNS are the turned axes."""
    w = np.sqrt(max(0, 1 + r[0, 0] + r[1, 1] + r[2, 2])) / 2
    x = np.sqrt(max(0, 1 + r[0, 0] - r[1, 1] - r[2, 2])) / 2
    y = np.sqrt(max(0, 1 - r[0, 0] + r[1, 1] - r[2, 2])) / 2
    z = np.sqrt(max(0, 1 - r[0, 0] - r[1, 1] + r[2, 2])) / 2
    return np.array([w, np.copysign(x, r[2, 1] - r[1, 2]), np.copysign(y, r[0, 2] - r[2, 0]), np.copysign(z, r[1, 0] - r[0, 1])])


def poses(paths):
    """Every recorded pose: (chr, frame, action, joints 15x3, turns 15x3x3 from the standing pose)."""
    for path in paths:
        models, pos = {}, None
        for line in open(path):
            t = line.split()
            if t[0] == "M":
                models[t[1]] = pos = {"ids": [int(v) for v in t[3:18]], "at": {}}
            elif t[0] == "J":
                pos["at"][int(t[1])] = np.array([float(v) for v in t[11:14]])
            elif t[0] == "P":
                m = models[t[1]]
                w = np.array([float(v) for v in t[5:]]).reshape(-1, 4, 3)
                at, turn = np.zeros((15, 3)), np.zeros((15, 3, 3))
                sign = [0] * 15
                for p in range(15):
                    a = w[m["ids"][SLOT[p]]]
                    at[p] = a[3]
                    axes = a[:3] / np.linalg.norm(a[:3], axis=1)[:, None]  # rows: the joint's axes in the world
                    if p <= 2:
                        turn[p] = axes.T
                        continue
                    # A limb's bone lies along its joint's x axis, one way or the other.
                    child = m["at"][m["ids"][SLOT[p + 1]]] if p not in (5, 8, 11, 14) else None
                    sign[p] = np.sign(child[0]) if child is not None else sign[p - 1]
                    down, front = axes[0] * sign[p], axes[2]
                    turn[p] = np.array([np.cross(-down, front), -down, front]).T
                yield t[3], int(t[2]), int(t[4]), at, turn


def swing_twist(r):
    q = quat(r)
    if q[0] < 0: q = -q
    l = np.hypot(q[0], q[2])
    t = np.array([q[0] / l, 0, q[2] / l, 0]) if l > 1e-6 else np.array([1.0, 0, 0, 0])
    w, x, y, z = q
    tw, _, ty, _ = t
    s = np.array([w * tw + y * ty, x * tw + z * ty * 1.0, y * tw - w * ty, z * tw - x * ty])
    n = np.linalg.norm(s[1:])
    ang = 2 * np.arctan2(n, s[0])
    if ang > np.pi: ang -= 2 * np.pi
    v = s[1:] / n * ang if n > 1e-6 else s[1:] * 2
    twist = 2 * np.arctan2(t[2], t[0])
    if twist > np.pi: twist -= 2 * np.pi
    return np.degrees([v[0], twist, v[2]])


def angles(paths):
    seen = {}
    for chr_, frame, action, at, turn in poses(paths):
        dead = action in (4, 5)
        for p in range(1, 15):
            rel = turn[PARENT[p]].T @ turn[p]
            a = swing_twist(rel)
            root = p
            while PARENT[root] > 1 or (PARENT[root] == 0 and False): root = PARENT[root]
            if p > 2:
                off = turn[PARENT[root]].T @ (at[root] - at[PARENT[root]])
                if off[0] < 0: a = a * [1, -1, -1]
            seen.setdefault((p if p < 6 else p - 3 if p < 9 else p if p < 12 else p - 3, dead), []).append(a)
    for (p, dead), v in sorted(seen.items()):
        v = np.array(v)
        q = np.percentile(v, [1, 10, 50, 90, 99], axis=0)
        print(f"{PARTS[p]:10s} {'dead' if dead else 'live'} n {len(v):6d}  bend {np.round(q[:, 0])}  twist {np.round(q[:, 1])}  side {np.round(q[:, 2])}")


def starts(out, paths):
    """Pairs of poses 6 ticks apart of a living character: the last one is where it dies."""
    last, found = {}, []
    for chr_, frame, action, at, turn in poses(paths):
        if action in (4, 5): last.pop(chr_, None); continue
        if chr_ in last and 0 < frame - last[chr_][0] <= 12 and np.linalg.norm(at[0] - last[chr_][1][0]) < 150:
            found.append((frame - last[chr_][0], at, turn, *last[chr_][1:]))
        last[chr_] = (frame, at, turn)
    np.random.default_rng(5).shuffle(found)
    with open(out, "w") as f:
        for ticks, at, turn, at0, turn0 in found[:400]:
            print(ticks, file=f)
            for a, t in ((at, turn), (at0, turn0)):
                for p in range(15): print(*np.round(a[p], 3), *np.round(quat(t[p]), 5), file=f)
    print(len(found), "found")


if __name__ == "__main__":
    what, args = sys.argv[1], sys.argv[2:]
    {"mesh": lambda: mesh(args[0]), "starts": lambda: starts(args[0], args[1:]), "angles": lambda: angles(args)}[what]()
