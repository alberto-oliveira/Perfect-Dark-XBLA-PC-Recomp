"""Automatic checks of a built map: what usually goes wrong, each with a spot to look at.

export.py and the viewer run them on every build. Each finding is a dict:
  kind    flicker, hole, back, outside, scale, use, moved
  text    what it is, in one line
  at      the spot, normal = the side it is seen from, room = the room's name

  python tools/maps/checks.py felicity        the same checks on one of the game's arenas
                                              (only flicker and backs: the rest needs a map of ours)
"""
import os
import sys
import math
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import texrules  # noqa: E402
from pdmap.geom import BARRIER, MAX_WALL  # noqa: E402

EYE = 100            # over a waypoint (which hangs 63 over the floor): a standing player's eyes
VIEWS, RAYS = 120, 400

# What is normal: 0 to 1 overlapping pair in Felicity and G5, 0 to 0.8% of the view on backs.


def problem(kind, text, at=None, normal=None, room=None):
    pt = lambda p: None if p is None else [round(float(c), 1) for c in p]
    return dict(kind=kind, text=text, at=pt(at), normal=pt(normal), room=room)


# ---- flicker: two faces in one place ---------------------------------------------------

def _overlap(a, b, n):
    """(the area two triangles in one plane share, its middle): a cut down by b's edges.
    Looked at along the plane's main axis, so it is a cut in two dimensions."""
    main = int(np.abs(n).argmax())
    u, v = (main + 1) % 3, (main + 2) % 3
    turn = 1 if n[main] > 0 else -1                       # which way round the corners run
    poly, clip = [tuple(p) for p in a.tolist()], b.tolist()
    for k in range(3):
        p0, p1 = clip[k], clip[(k + 1) % 3]
        eu, ev = p1[u] - p0[u], p1[v] - p0[v]
        side = [turn * (eu * (p[v] - p0[v]) - ev * (p[u] - p0[u])) for p in poly]
        out = []
        for i, p in enumerate(poly):
            j = (i + 1) % len(poly)
            if side[i] >= 0:
                out.append(p)
            if (side[i] >= 0) != (side[j] >= 0):
                f = side[i] / (side[i] - side[j])
                out.append(tuple(p[c] + (poly[j][c] - p[c]) * f for c in range(3)))
        poly = out
        if len(poly) < 3:
            return 0.0, None
    area = sum(poly[i][u] * poly[i - 1][v] - poly[i - 1][u] * poly[i][v] for i in range(len(poly))) / 2
    return abs(area / n[main]), np.array(poly).mean(0)


def flicker(d, name, least=100):
    """Opaque triangles in the same plane, facing the same way, that share more than `least`
    square units. (A see-through one on top of an opaque one is how overlays work.)"""
    N, area = d.normals()
    planes = defaultdict(list)
    for i in np.nonzero((area > 50) & ~d.X)[0]:
        planes[tuple(np.round(N[i], 2) + 0.0) + (round(float(N[i] @ d.P[i, 0])),)].append(i)
    spots = {}
    for ids in planes.values():
        if len(ids) < 2:
            continue
        ids = np.array(ids)
        lo, hi = d.P[ids].min(1), d.P[ids].max(1)
        for x in range(len(ids) - 1):
            # in the plane, boxes that only touch don't count; across it they are all flat
            gap = np.minimum(hi[x], hi[x + 1:]) - np.maximum(lo[x], lo[x + 1:])
            for y in np.nonzero((gap > -0.5).all(1) & ((gap > 1).sum(1) >= 2))[0]:
                i, j = ids[x], ids[x + 1 + y]
                a, at = _overlap(d.P[i], d.P[j], N[i])
                if a > least:
                    # one finding per pair of textures and place, not one per triangle
                    key = (min(d.T[i], d.T[j]), max(d.T[i], d.T[j]), d.R[i], tuple(np.round(N[i], 1)), *(at // 400))
                    old = spots.get(key, (0, None, None))
                    spots[key] = (old[0] + a, at, N[i])
    return [problem("flicker", f"two surfaces in one place flicker: {k[0]:04X} and {k[1]:04X}, {a / 1e4:.2f} m2", at, n,
                    name(k[2])) for k, (a, at, n) in sorted(spots.items(), key=lambda s: -s[1][0])]


# ---- what a player sees: backs of walls, and holes -------------------------------------

def directions(count):
    """`count` directions spread evenly over a sphere."""
    i = np.arange(count) + 0.5
    y = 1 - 2 * i / count
    a = i * 2.39996323
    r = np.sqrt(1 - y * y)
    return np.stack([np.cos(a) * r, y, np.sin(a) * r], 1)


def first_hits(P, N, eye, D):
    """For rays from `eye` along D: (distance, triangle) of the first one hit from its front,
    and the same from its back; inf where nothing is. All rays share the eye, so a triangle is hit when the ray lies on
    the same side of the three planes through the eye and its edges."""
    V = (P - eye).astype(np.float32)
    D32 = D.astype(np.float32)
    pos = neg = None
    for k in range(3):
        # (written out: numpy's @ starts threads, which cost 30 ms for a product this small)
        c = np.cross(V[:, k], V[:, (k + 1) % 3])
        side = D32[:, :1] * c[:, 0] + D32[:, 1:2] * c[:, 1] + D32[:, 2:] * c[:, 2]
        up, down = side >= 0, side <= 0
        pos, neg = (up, down) if pos is None else (pos & up, neg & down)
    ray, tri = np.nonzero(pos | neg)                     # few pairs are left: the rest only for them
    along = (D[ray] * N[tri]).sum(1)
    flat = np.abs(along) < 1e-6
    t = np.where(flat, np.inf, ((P[tri, 0] - eye) * N[tri]).sum(1) / np.where(flat, 1.0, along))
    t = np.where(t > 1e-3, t, np.inf)
    order = np.argsort(-t)                               # the nearest is written last, and stays
    out = []
    for facing in (along < 0, along > 0):
        o = order[facing[order]]
        best, which = np.full(len(D), np.inf), np.zeros(len(D), int)
        best[ray[o]], which[ray[o]] = t[o], tri[o]
        out.append((best, which))
    return out


def _leaves_by(rooms, barriers, p, v):
    """A ray that hits nothing: follow it through the rooms to where it leaves the map.
    rooms: [(lo, hi, room)], barriers: [(lo, hi)]. Returns (spot, axis, sign, room), or None
    if it leaves by the open sky or an open side. (Plain numbers, not numpy: for a few dozen
    rooms at a time that is many times faster.)"""
    def holding(q, but=None):
        for k, (lo, hi, _) in enumerate(rooms):
            if k != but and lo[0] <= q[0] <= hi[0] and lo[1] <= q[1] <= hi[1] and lo[2] <= q[2] <= hi[2]:
                return k
        return None
    along = lambda d: (at[0] + v[0] * d, at[1] + v[1] * d, at[2] + v[2] * d)
    k, at = holding(p), p
    if k is None:
        return None
    for _ in range(3 * len(rooms)):
        lo, hi, r = rooms[k]
        out = [(hi[c] - at[c]) / v[c] if v[c] > 0 else (lo[c] - at[c]) / v[c] if v[c] < 0 else math.inf for c in range(3)]
        axis = out.index(min(out))
        at = along(out[axis])
        # into the next room, perhaps through a wall's thickness
        nxt = None
        for depth in range(1, MAX_WALL + 2, 20):
            q = along(depth / abs(v[axis]))
            nxt = holding(q, k)
            if nxt is not None:
                break
        if nxt is not None:
            k, at = nxt, q
            continue
        sign = 1 if v[axis] > 0 else -1
        if axis == 1 and sign > 0 and r.ceiling_tex is None:
            return None                                     # the sky
        q = along(1.0 / abs(v[axis]))
        if any(o.ceiling_tex is None and q[1] >= b[1] - 1 and a[0] <= q[0] <= b[0] and a[2] <= q[2] <= b[2] for a, b, o in rooms):
            return None                                     # over the top of a room open to the sky
        if any(all(a[c] - 2 <= at[c] <= b[c] + 2 for c in range(3)) for a, b in barriers):
            return None                                     # an open side, behind its invisible wall
        return np.array(at), axis, sign, r
    return None


def views(d, m, points, name):
    """Look around from some of the waypoints: what shows its back (the game doesn't draw
    it, so you see through it), and where you can see out of the map."""
    if not len(points):
        return [], 0.0
    if m:
        # the faces as the map describes them: the same surfaces as in d, before they
        # were cut for the light, so there are far fewer
        tris = [(f.pts[0], f.pts[k], f.pts[k + 1], f) for f in m.the_faces if f.tex is not None for k in range(1, len(f.pts) - 1)]
        P = np.array([t[:3] for t in tris], dtype=float)
        N = np.array([t[3].normal for t in tris], dtype=float)
        R, T = np.array([t[3].room.index for t in tris]), np.array([t[3].tex for t in tris])
    else:
        N, area = d.normals()
        keep = area > 1
        P, N, R, T = d.P[keep], N[keep], d.R[keep], d.T[keep]
    rng = np.random.default_rng(1)
    eyes = np.asarray(points, float)[rng.permutation(len(points))[:VIEWS]] + (0, EYE, 0)
    up = np.array([[0.0, 1.0, 0.0]])
    D = directions(RAYS)
    backs, holes, seen, total = {}, {}, 0, 0
    rooms = [([float(c) for c in r.lo], [float(c) for c in r.hi], r) for r in m.rooms if not getattr(r, "padding", False)] if m else []
    barriers = [([min(p[c] for p in f.pts) for c in range(3)], [max(p[c] for p in f.pts) for c in range(3)])
                for f in m.the_faces if f.collide == BARRIER] if m else []

    def look(eye):
        room_above = first_hits(P, N, eye - (0, EYE, 0), up)[0][0][0]
        if room_above < EYE + 20:                        # a duct: the eyes of someone crawling
            eye = eye - (0, EYE - room_above / 2, 0)
        return eye, first_hits(P, N, eye, D)

    with ThreadPoolExecutor(4) as pool:                  # (numpy lets threads work side by side)
        looks = list(pool.map(look, eyes))
    for eye, ((front, _), (t, i)) in looks:
        hit = np.isfinite(front)
        total += len(D)
        # a back with a front right behind it isn't noticed: a floor in one plane with the
        # ceiling of the room below
        back = t < front - 3
        seen += int(back.sum())
        for k in np.nonzero(back)[0]:
            at = eye + D[k] * t[k]
            key = (R[i[k]], T[i[k]], *(at // 400))
            n, a, nrm = backs.get(key, (0, at, -N[i[k]]))
            backs[key] = (n + 1, a, nrm)
        if m:
            for k in np.nonzero(~hit)[0]:
                left = _leaves_by(rooms, barriers, eye.tolist(), D[k].tolist())
                if left:
                    at, axis, sign, r = left
                    key = (r.name, axis, sign, *(at // 400))
                    nrm = np.zeros(3)
                    nrm[axis] = -sign
                    holes[key] = (holes.get(key, (0,))[0] + 1, at, nrm)
    out = [problem("hole", f"you can see out of the map here ({n} of the test looks)", at, nrm, k[0])
           for k, (n, at, nrm) in sorted(holes.items(), key=lambda h: -h[1][0]) if n > 1]
    out += [problem("back", f"the back of a surface shows: {k[1]:04X} ({n} of the test looks)", at, nrm, name(k[0]))
            for k, (n, at, nrm) in sorted(backs.items(), key=lambda b: -b[1][0]) if n > 1]
    return out, 100 * seen / max(1, total)


# ---- the map's own description --------------------------------------------------------------

def outside(m):
    """Surfaces that stick out of the room they belong to: the game doesn't draw them once
    you look from another room. (Tunnels through walls reach out by a wall's thickness.)"""
    out, seen = [], set()
    for f in m.the_faces:
        r = f.room
        far = max(max(r.lo[k] - min(p[k] for p in f.pts), max(p[k] for p in f.pts) - r.hi[k]) for k in range(3))
        if far > MAX_WALL + 1 and (r.name, f.tex) not in seen:
            seen.add((r.name, f.tex))
            at = [sum(p[k] for p in f.pts) / len(f.pts) for k in range(3)]
            out.append(problem("outside", f"a surface reaches {far / 100:.1f} m out of its room", at, f.normal, r.name))
    return out


# ---- textures against Rare's use of them ------------------------------------------------------

def textures(d, name, rules, least=2.0):
    """A texture drawn much larger or smaller than in any of the game's stages, or on floors
    though Rare only put it on walls. One finding per texture, at its largest piece."""
    N, area = d.normals()
    s, t = texrules.scales(d)
    out, off, tot = [], 0.0, area.sum()
    for tex in sorted(set(d.T.tolist())):
        rule = rules.get(tex)
        i = np.nonzero((d.T == tex) & (area > 10))[0]
        if not len(i) or not rule or rule["m2"] < least:
            continue
        m2 = area[i].sum() / 1e4
        big = i[area[i].argmax()]
        at, where = d.P[big].mean(0), name(d.R[big])
        words, bad = [], np.zeros(len(i), bool)
        for label, mine, want in (("wide", s[i], rule["s"]), ("high", t[i], rule["t"])):
            if want is None:
                continue
            wrong = np.isfinite(mine) & ((mine < want[0] * 0.8) | (mine > want[2] * 1.25))
            bad |= wrong
            if area[i][wrong].sum() > 0.2 * area[i].sum():
                here = texrules.spread(mine[wrong], area[i][wrong])[1]
                words.append(f"{here / 100:.1f} m {label} (Rare: {want[0] / 100:.1f}-{want[2] / 100:.1f})")
        off += area[i][bad].sum()
        if words:
            out.append((area[i][bad].sum(), problem("scale", f"{tex:04X} is drawn {', '.join(words)}, on {m2:.0f} m2", at, N[big], where)))
        floor = i[N[i, 1] > 0.7]
        if len(floor) and rule["use"]["floor"] <= 3 and area[floor].sum() > 4e4:
            big = floor[area[floor].argmax()]
            out.append((area[floor].sum(), problem("use", f"{tex:04X} is on {area[floor].sum() / 1e4:.0f} m2 of floor; Rare has it on walls",
                                                   d.P[big].mean(0), N[big], name(d.R[big]))))
    return [p for _, p in sorted(out, key=lambda o: -o[0])], 100 * off / max(1.0, tot)


# ---- all of them ------------------------------------------------------------------------------

def run(d, m=None, points=(), faces=()):
    """d: the built map (pdmap.drawn.Drawn); m: its Map, None for a game's arena; points: the
    waypoints' positions; faces: the Map's faces. Returns (findings, lines for the report)."""
    names = {r.index: r.name for r in m.rooms} if m else {}
    name = lambda n: names.get(int(n), f"room {n}")
    found = flicker(d, name)
    pairs = len(found)
    if m:
        m.the_faces = faces
        found += outside(m)
        points = [(p[0], p[1] + 63, p[2]) for p in points]   # the builder's points lie on the floor
    seen, back = views(d, m, points, name)
    found += seen
    line = f"checks: {pairs} places flicker, {back:.2f}% of the view shows backs"
    if m:
        if os.path.exists(texrules.OUT):
            tex, off = textures(d, name, texrules.load())
            found += tex
            line += f", {sum(p['kind'] == 'hole' for p in found)} holes, {off:.0f}% of the surface at a scale Rare never used"
        found += getattr(m, "problems", [])        # what the .map reader noticed (pdmap/mapsource.py)
    return found, [line]


if __name__ == "__main__":
    from viewer.stage import find_arena, UNPACKED
    from pdmap.drawn import Drawn
    from pdmap.pads import PadsFile
    from pdmap.stages import file_path, ARENAS
    for a in [find_arena(n) for n in sys.argv[1:]] or ARENAS:
        d_ = Drawn(open(file_path(f"{UNPACKED}/files", a.bg), "rb").read())
        pf = PadsFile.parse(open(file_path(f"{UNPACKED}/files", a.pads), "rb").read())
        found_, lines_ = run(d_, None, [pf.pads[w.pad].pos for w in pf.waypoints])
        print(f"{a.name:12s}", *lines_)
        for p in found_[:3]:
            print("   ", p["kind"], p["text"], p["at"], p["room"])
