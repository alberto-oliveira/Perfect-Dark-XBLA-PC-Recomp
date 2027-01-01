"""The bots' navigation graph, generated from the map's floors.

Bots (simulants) find their way with WAYPOINTS: pads linked to their
neighbours, grouped into WAYGROUPS (a coarse graph the route finder searches
first). Vanilla arenas link waypoints both ways, ~310 units apart, about 3
neighbours each, in groups of ~7.

Here:
  1. Points are sampled on every walkable floor face, in a grid `SPACING`
     apart, kept away from the face's edges (deadly floors are skipped), and
     not under anything too low to stand (HEADROOM; a hanging ramp's underside).
  2. Two points are linked when they are close, a person could walk straight
     from one to the other: no wall in between (walls are polygons; openings
     are holes in them) and solid floor all along the way, at a walkable
     height (no gaps, no cliffs, no step up the side of a ramp) and with
     HEADROOM all along. A step down off an edge (up to STEP_DOWN) is a
     one-way link: down only.
  3. Groups: points of one room, cut into clusters of at most GROUP_SIZE by a
     breadth-first walk; groups are neighbours when any of their points are.
"""
import math
from collections import defaultdict, deque

from .geom import FLOOR, WALL, BARRIER
from .pads import Pad, Waypoint, Waygroup

SPACING = 200
MARGIN = 70        # keep points this far inside a floor face
LINK = 330         # longest link
LONG_LINK = 500    # ... and between two areas that would stay apart otherwise (.map files)
GROUP_SIZE = 10
PAD_HEIGHT = 63    # vanilla pads sit this far above the floor
STEP_UP = 45       # the most a point may rise over the floor between it and the next
STEP_DOWN = 120    # the most the floor may drop on a link (taken one way only, down)
HEADROOM = 200     # the least room under anything overhead, for a point or a link
                   # (the Atrium's doorways are 220 high)
SLOPE_HEADROOM = 40  # more under a sloped underside (a hanging ramp): its sides are wall
                   # tiles in 40-high pieces, each tested over its whole height range.
                   # Spires' simulants got stuck under a ramp with 214 left.


def _floor_height(floors, x, z, y_hint):
    """The floor under (x, z) nearest below y_hint + STEP_UP, or None."""
    best = None
    for f in floors:
        if not f["box"][0] <= x <= f["box"][2] or not f["box"][1] <= z <= f["box"][3]:
            continue
        y = f["height"](x, z)
        if y is None or y > y_hint + STEP_UP:
            continue
        if best is None or y > best:
            best = y
    return best


def _covered(floors, x, z, y):
    """Is there another floor less than a person's height above (x, y, z)?
    (The top of a block standing on this floor: the point is inside it.)"""
    for f in floors:
        if not f["box"][0] <= x <= f["box"][2] or not f["box"][1] <= z <= f["box"][3]:
            continue
        h = f["height"](x, z)
        if h is not None and y + 1 < h < y + 180:
            return True
    return False


def _low_overhead(ceilings, x, z, y):
    """Is something overhead (a face looking down: a ramp's or a slab's
    underside, a room's ceiling) too low above the floor at y: less than
    HEADROOM, plus SLOPE_HEADROOM if it slopes?
    A floor top only shows a solid's top (_covered); a hanging ramp's top can
    be well over a person's height while its underside is too low to pass.
    A solid standing right on the floor at y (its underside in the same plane) counts
    too: the point would be inside it (the Tower's walls are blocks on blocks, and
    130 of its waypoints were inside them)."""
    for c in ceilings:
        if not c["box"][0] <= x <= c["box"][2] or not c["box"][1] <= z <= c["box"][3]:
            continue
        h = c["height"](x, z)
        if h is not None and (y + 1 < h < y + c["need"] or c["solid"] and abs(h - y) <= 1):
            return True
    return False


def _plane_height(pts):
    """y on a (planar) floor polygon at (x, z), or None if outside it."""
    a, b, c = pts[0], pts[1], pts[2]
    ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    vx, vy, vz = c[0] - a[0], c[1] - a[1], c[2] - a[2]
    nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
    if abs(ny) < 1e-6:
        return lambda x, z: None
    n = len(pts)

    def inside(x, z):
        sign = 0
        for i in range(n):
            x0, _, z0 = pts[i]
            x1, _, z1 = pts[(i + 1) % n]
            c = (x1 - x0) * (z - z0) - (z1 - z0) * (x - x0)
            if abs(c) < 1e-6:
                continue
            s = 1 if c > 0 else -1
            if sign == 0:
                sign = s
            elif s != sign:
                return False
        return True

    def h(x, z):
        if not inside(x, z):
            return None
        return a[1] - (nx * (x - a[0]) + nz * (z - a[2])) / ny
    return h


class _WallGrid:
    """The walls sorted into squares seen from above, so that a link is tested only
    against the walls near it (on the Tower, testing all of them took 7 s)."""
    CELL = 400

    def __init__(self, walls):
        self.cells = defaultdict(list)
        for i, w in enumerate(walls):
            b = w["box"]
            for key in self._keys(b[0], b[2], b[3], b[5]):
                self.cells[key].append((i, w))

    def _keys(self, x0, z0, x1, z1):
        c = self.CELL
        return [(i, j) for i in range(math.floor(x0 / c), math.floor(x1 / c) + 1)
                for j in range(math.floor(z0 / c), math.floor(z1 / c) + 1)]

    def near(self, p, q):
        found = {}
        for key in self._keys(min(p[0], q[0]), min(p[2], q[2]), max(p[0], q[0]), max(p[2], q[2])):
            found.update(self.cells.get(key, ()))
        return found.values()


def _under_solid(floors, ceilings, x, z, y):
    """Is the first thing over (x, y, z) a top with nothing under it? Then the point is
    inside a solid that is open below, as the space under a flight of stairs."""
    def first(items):
        hs = [c["height"](x, z) for c in items
              if c["box"][0] <= x <= c["box"][2] and c["box"][1] <= z <= c["box"][3]]
        return min((h for h in hs if h is not None and h > y + 1), default=math.inf)
    # (glass floors are one surface, seen from both sides)
    return first(f for f in floors if f["face"].kind != "glass") < first(ceilings) - 2


def _inside_solid(p, grid):
    """Is p (on a floor) inside something solid that stands through the floor, as a pillar
    going up several storeys? Then the nearest wall is seen from its back in all four
    directions. (One direction isn't enough: across an open side, the first wall may be
    the back of another room's.)"""
    a = (p[0], p[1] + 60, p[2])
    return all(_sees_back(a, k, sign, grid) for k in (0, 2) for sign in (1, -1))


def _sees_back(a, k, sign, grid):
    """Looking from a along axis k (0 x, 2 z): is the nearest wall seen from its back?"""
    for far in range(25):                                # one grid cell further each time
        o, b = list(a), list(a)
        o[k] += sign * far * grid.CELL
        b[k] += sign * (far + 1) * grid.CELL
        nearest = None
        for w in grid.near(o, b):
            n = w["n"]
            if n[k] and _seg_poly(a, b, w):
                d = (w["d"] - sum(n[c] * a[c] for c in range(3) if c != k)) / n[k]
                if nearest is None or abs(d - a[k]) < nearest[0]:
                    nearest = (abs(d - a[k]), n[k] * sign)
        if nearest:
            return nearest[1] > 0
    return False


def _segment_hits_wall(p, q, grid):
    """Does the segment p-q (raised to knee and chest height) cross a wall?"""
    # Measured from the higher end, so the riser at the top of stairs or the
    # edge of the ledge they lead to doesn't count as a wall.
    top = max(p[1], q[1])
    walls = grid.near(p, q)
    for lift in (STEP_UP + 5, 110):
        a = (p[0], top + lift, p[2])
        b = (q[0], top + lift, q[2])
        for w in walls:
            if _seg_poly(a, b, w):
                return True
    return False


def _seg_poly(a, b, w):
    n, d0, pts, box = w["n"], w["d"], w["pts"], w["box"]
    if max(a[0], b[0]) < box[0] or min(a[0], b[0]) > box[3] or max(a[1], b[1]) < box[1] or \
            min(a[1], b[1]) > box[4] or max(a[2], b[2]) < box[2] or min(a[2], b[2]) > box[5]:
        return False
    da = n[0] * a[0] + n[1] * a[1] + n[2] * a[2] - d0
    db = n[0] * b[0] + n[1] * b[1] + n[2] * b[2] - d0
    if (da > 0) == (db > 0) or da == db:
        return False
    t = da / (da - db)
    x = [a[k] + (b[k] - a[k]) * t for k in range(3)]
    # inside the convex polygon: same side of every edge (in the plane)
    sign = 0
    for i in range(len(pts)):
        e = [pts[(i + 1) % len(pts)][k] - pts[i][k] for k in range(3)]
        r = [x[k] - pts[i][k] for k in range(3)]
        c = (e[1] * r[2] - e[2] * r[1], e[2] * r[0] - e[0] * r[2], e[0] * r[1] - e[1] * r[0])
        s = c[0] * n[0] + c[1] * n[1] + c[2] * n[2]
        if abs(s) < 1e-6:
            continue
        s = 1 if s > 0 else -1
        if sign == 0:
            sign = s
        elif s != sign:
            return False
    return True


def _samples(fl):
    """Where to put waypoints on a floor face: a grid SPACING apart, MARGIN in
    from its edges. Along x and z (its box) for a floor whose edges run along
    them; along the face's own longest edge and across it for any other (a
    diagonal strip: a grid over its box would miss it), keeping only points
    at least MARGIN from every edge."""
    pts = [(p[0], p[2]) for p in fl["face"].pts]
    n = len(pts)
    edges = [(pts[i], pts[(i + 1) % n]) for i in range(n)]
    if all(abs(a[0] - b[0]) < 1e-6 or abs(a[1] - b[1]) < 1e-6 for a, b in edges):
        x0, z0, x1, z1 = fl["box"]
        nx = max(1, int((x1 - x0 - 2 * MARGIN) // SPACING) + 1)
        nz = max(1, int((z1 - z0 - 2 * MARGIN) // SPACING) + 1)
        for i in range(nx):
            for j in range(nz):
                x = (x0 + x1) / 2 if nx == 1 else x0 + MARGIN + (x1 - x0 - 2 * MARGIN) * i / (nx - 1)
                z = (z0 + z1) / 2 if nz == 1 else z0 + MARGIN + (z1 - z0 - 2 * MARGIN) * j / (nz - 1)
                yield x, z
        return
    a, b = max(edges, key=lambda e: math.dist(e[0], e[1]))
    ln = math.dist(a, b)
    u = ((b[0] - a[0]) / ln, (b[1] - a[1]) / ln)
    v = (-u[1], u[0])
    us = [p[0] * u[0] + p[1] * u[1] for p in pts]
    vs = [p[0] * v[0] + p[1] * v[1] for p in pts]
    u0, u1, v0, v1 = min(us), max(us), min(vs), max(vs)
    nu = max(1, int((u1 - u0 - 2 * MARGIN) // SPACING) + 1)
    nv = max(1, int((v1 - v0 - 2 * MARGIN) // SPACING) + 1)

    def edge_dist(x, z):
        best = float("inf")
        for (ax, az), (bx, bz) in edges:
            ex, ez = bx - ax, bz - az
            le = math.hypot(ex, ez) or 1.0
            best = min(best, abs((x - ax) * ez - (z - az) * ex) / le)
        return best
    for i in range(nu):
        for j in range(nv):
            cu = (u0 + u1) / 2 if nu == 1 else u0 + MARGIN + (u1 - u0 - 2 * MARGIN) * i / (nu - 1)
            cv = (v0 + v1) / 2 if nv == 1 else v0 + MARGIN + (v1 - v0 - 2 * MARGIN) * j / (nv - 1)
            x, z = cu * u[0] + cv * v[0], cu * u[1] + cv * v[1]
            if edge_dist(x, z) >= MARGIN - 1:
                yield x, z


def _straight(fl):
    """Do all its edges run along x or z?"""
    pts = fl["face"].pts
    return all(abs(p[0] - q[0]) < 1e-6 or abs(p[2] - q[2]) < 1e-6 for p, q in zip(pts, pts[1:] + pts[:1]))


def _floor_samples(floors, whole=False):
    """(floor, x, z) of every sample. A floor face on its own is sampled by _samples. But a
    floor with cut corners, or with a turned piece standing on it, comes in many odd
    fragments, each too narrow for a point: those are put together again first. whole: put
    every floor together (.map files, where a wall's edge may divide any floor anywhere)."""
    levels = defaultdict(list)
    for fl in floors:
        flat = fl["face"].normal[1] > 0.9999
        levels[(fl["face"].room.index, round(fl["face"].pts[0][1])) if flat else id(fl)].append(fl)
    fragments, together = set(), []
    for level in levels.values():
        todo = list(level)
        while todo:
            group, grow = [], [todo.pop(0)]
            while grow:                                    # everything that touches it
                a = grow.pop()
                group.append(a)
                b = a["box"]
                near = [f for f in todo if f["box"][0] <= b[2] + 1 and f["box"][2] >= b[0] - 1 and
                        f["box"][1] <= b[3] + 1 and f["box"][3] >= b[1] - 1]
                todo = [f for f in todo if not any(f is n for n in near)]
                grow += near
            odd = sum(not _straight(f) for f in group)
            if (odd or whole) and not (len(group) == 1 and len(group[0]["face"].pts) == 4):
                together.append(group)
                fragments.update(id(f) for f in group)
    for fl in floors:
        if id(fl) not in fragments:
            yield from ((fl, x, z) for x, z in _samples(fl))
    for group in together:
        yield from _group_samples(group)


def _group_samples(group, step=35):
    """Points over several fragments of one floor: MARGIN from the edges of them together, and
    about SPACING apart. Done on a fine grid: which of its points lie on the floor, and which
    of those have only floor within MARGIN?"""
    import numpy as np
    x0, z0 = (min(f["box"][k] for f in group) for k in (0, 1))
    x1, z1 = (max(f["box"][k] for f in group) for k in (2, 3))
    xs, zs = np.arange(x0 + step / 2, x1, step), np.arange(z0 + step / 2, z1, step)
    X, Z = np.meshgrid(xs, zs, indexing="ij")
    on = np.full(X.shape, -1)
    for i, f in enumerate(group):
        pts = [(p[0], p[2]) for p in f["face"].pts]
        sides = [(b[0] - a[0]) * (Z - a[1]) - (b[1] - a[1]) * (X - a[0]) for a, b in zip(pts, pts[1:] + pts[:1])]
        on[np.all([s >= -1 for s in sides], axis=0) | np.all([s <= 1 for s in sides], axis=0)] = i
    kept = []
    for r in (round(MARGIN / step), 1):                    # then the passages too narrow for that margin
        wide = np.pad(on >= 0, r)
        free = np.ones(on.shape, dtype=bool)
        for i in range(-r, r + 1):
            for j in range(-r, r + 1):
                if i * i + j * j <= r * r + 1:
                    free &= wide[r + i:r + i + on.shape[0], r + j:r + j + on.shape[1]]
        for i, j in np.argwhere(free):
            p = (float(xs[i]), float(zs[j]))
            if all(math.dist(p, q) >= SPACING - step / 2 for q in kept):
                kept.append(p)
                yield group[on[i, j]], *p
    for fl in group:                                       # and ledges too narrow for both
        for p in _samples(fl) if _straight(fl) else ():
            if all(math.dist(p, q) >= SPACING for q in kept):
                yield fl, *p


def add_waypoints(m, faces, pads, report, fixed=(), exclude=(), blockers=()):
    """fixed: extra waypoints given as (pad, links to other fixed ones by index,
    link to the nearby floor's waypoints?, one-way links to other fixed ones):
    the lifts' and teleporters' pads. exclude: boxes
    (x0, z0, x1, z1, y0, y1) where no waypoints are generated (lift shafts).
    blockers: extra polygons the bots can't cross (laser gates)."""
    floors, walls, ceilings = [], [], []
    for f in faces:
        if f.normal[1] < -0.3 and not f.detail:
            # Looking down, drawn or not: what a person walking under it hits.
            xs = [p[0] for p in f.pts]
            zs = [p[2] for p in f.pts]
            # solid: a block's underside, not the ceiling of the room below (which may lie
            # in one plane with the floor above it)
            ceilings.append({"solid": f.kind != "ceiling", "box": (min(xs), min(zs), max(xs), max(zs)), "height": _plane_height(f.pts),
                             "need": HEADROOM + (SLOPE_HEADROOM if f.normal[1] > -0.999 else 0)})
        if f.collide == FLOOR:
            xs = [p[0] for p in f.pts]
            zs = [p[2] for p in f.pts]
            floors.append({"face": f, "box": (min(xs), min(zs), max(xs), max(zs)), "height": _plane_height(f.pts),
                           "die": f.die})
        elif f.collide in (WALL, BARRIER):
            n = f.normal
            walls.append({"n": n, "d": sum(n[k] * f.pts[0][k] for k in range(3)), "pts": f.pts,
                          "box": tuple(min(p[k] for p in f.pts) for k in range(3)) +
                                 tuple(max(p[k] for p in f.pts) for k in range(3))})
    for pts in blockers:
        a_, b_, c_ = pts[0], pts[1], pts[2]
        u = [b_[k] - a_[k] for k in range(3)]
        v = [c_[k] - a_[k] for k in range(3)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        ln = math.sqrt(sum(c * c for c in n)) or 1.0
        n = tuple(c / ln for c in n)
        walls.append({"n": n, "d": sum(n[k] * pts[0][k] for k in range(3)), "pts": pts,
                      "box": tuple(min(p[k] for p in pts) for k in range(3)) +
                             tuple(max(p[k] for p in pts) for k in range(3))})
    wall_grid = _WallGrid(walls)
    safe = [f for f in floors if not f["die"]]

    # 1. sample points
    points = []          # (x, y, z, room)
    for fl, x, z in _floor_samples(safe, getattr(m, "whole_floors", False)):
        y = fl["height"](x, z)
        if y is None:
            continue
        if _covered(floors, x, z, y):
            continue        # inside a solid standing on this floor
        if _low_overhead(ceilings, x, z, y):
            continue        # under a ramp or a slab, too low to stand
        if _under_solid(floors, ceilings, x, z, y) or _inside_solid((x, y, z), wall_grid):
            continue        # under solid stairs, or in a pillar that stands through this floor
        if any(e[0] <= x <= e[2] and e[1] <= z <= e[3] and e[4] <= y <= e[5] for e in exclude):
            continue        # a lift shaft
        points.append((x, y, z, fl["face"].room.index))
    # drop near-duplicates (faces sharing edges)
    uniq = []
    for p in points:
        if all(math.dist(p[:3], q[:3]) > 60 for q in uniq):
            uniq.append(p)
    points = uniq

    # 2. links
    def walkable(p, q):
        """Which ways a person can walk straight between p and q: (p -> q, q -> p).
        A step down off an edge (a platform, a ramp's side) can be taken one way
        only: down."""
        d = math.dist(p[:3], q[:3])
        steps = max(2, int(d // 40))
        up = down = False               # a step up / down on the way from p to q
        prev = p[1]                     # the floor under the last sample
        for k in range(1, steps + 1):
            if k < steps:
                t = k / steps
                x = p[0] + (q[0] - p[0]) * t
                z = p[2] + (q[2] - p[2]) * t
                y = p[1] + (q[1] - p[1]) * t
                g = _floor_height(safe, x, z, y)
                if g is None or abs(g - y) > STEP_UP:
                    return False, False
                if _low_overhead(ceilings, x, z, g):
                    return False, False     # passes under a ramp or a slab
            else:
                g = q[1]
            # The floor itself must not jump from one sample to the next: a line
            # from the ground up to the middle of a ramp stays within STEP_UP of
            # both floors, but at the ramp's side the floor rises by a wall's height.
            rise = g - prev
            if rise > STEP_UP:
                up = True
            elif rise < -STEP_UP:
                down = True
            if abs(rise) > STEP_DOWN:
                return False, False
            prev = g
        if up and down or _segment_hits_wall(p, q, wall_grid):
            return False, False
        return not up, not down

    links = defaultdict(set)
    blocked = set()                      # (u, v): links that can't be taken from u to v
    for i, p in enumerate(points):
        for j in range(i + 1, len(points)):
            q = points[j]
            if math.dist(p[:3], q[:3]) > LINK:
                continue
            fwd, back = walkable(p, q)
            if fwd or back:
                links[i].add(j)
                links[j].add(i)
                if not fwd:
                    blocked.add((i, j))  # a step down from j to i: no way up
                if not back:
                    blocked.add((j, i))

    # Points may fall just too far apart where a floor ends at a room's edge or narrows: areas
    # with no link between them get the shortest longer one that can be walked both ways.
    if getattr(m, "whole_floors", False):
        area = list(range(len(points)))              # union-find: each point's way to its area

        def area_of(i):
            while area[i] != i:
                area[i] = i = area[area[i]]
            return i
        for i in links:
            for j in links[i]:
                area[area_of(i)] = area_of(j)
        far = sorted((math.dist(p[:3], q[:3]), i, j) for i, p in enumerate(points) for j, q in enumerate(points[:i])
                     if abs(p[0] - q[0]) < LONG_LINK and abs(p[2] - q[2]) < LONG_LINK and area_of(i) != area_of(j))
        for d, i, j in far:
            if LINK < d <= LONG_LINK and area_of(i) != area_of(j) and walkable(points[i], points[j]) == (True, True):
                links[i].add(j)
                links[j].add(i)
                area[area_of(i)] = area_of(j)

    def one_way(u, v):
        return (u, v) in blocked or (v, u) in blocked

    # thin out: drop a link i-j if some k links both and is roughly on the way
    # (keeps the graph like vanilla's, ~3-4 neighbours). One-way links are left
    # alone, and don't count as a way round.
    for i in range(len(points)):
        for j in list(links[i]):
            if j < i or one_way(i, j):
                continue
            dij = math.dist(points[i][:3], points[j][:3])
            for k in links[i] & links[j]:
                if one_way(i, k) or one_way(k, j):
                    continue
                if math.dist(points[i][:3], points[k][:3]) + math.dist(points[k][:3], points[j][:3]) < dij * 1.08:
                    links[i].discard(j)
                    links[j].discard(i)
                    break

    # 2b. the fixed points (lifts): appended after the generated ones
    nfree = len(points)
    for k, (pad, flinks, to_floor, oneway) in enumerate(fixed):
        x, y, z = pad.pos
        points.append((float(x), float(y) - 50, float(z), None))
    for k, (pad, flinks, to_floor, oneway) in enumerate(fixed):
        i = nfree + k
        for f in flinks:
            links[i].add(nfree + f)
            links[nfree + f].add(i)
        for f in oneway:                 # a teleporter: from here to there only
            # The game's links are always two-sided: a one-way link is listed
            # on both ends, and the end you can't leave by it is flagged (below).
            links[i].add(nfree + f)
            links[nfree + f].add(i)
            blocked.add((nfree + f, i))
        if to_floor:
            near = sorted(range(nfree), key=lambda j: math.dist(points[j][:3], points[i][:3]))[:6]
            got = 0
            for j in near:
                if math.dist(points[j][:3], points[i][:3]) <= LINK and all(walkable(points[i], points[j])):
                    links[i].add(j)
                    links[j].add(i)
                    got += 1
                    if got == 3:
                        break
            if not got:
                report.warn(f"waypoints: a lift's wait point at {pad.pos} has no floor waypoint near it")

    # 3. groups
    group_of = {}
    groups = []
    by_room = defaultdict(list)
    alone = {u for pair in blocked for u in pair}   # each teleporter end: a group of its own,
    for i, p in enumerate(points):                   # so the group graph is one-way there too
        by_room[100000 + i if i in alone else p[3] if p[3] is not None else -1].append(i)  # lift points: own group
    for room, members in sorted(by_room.items()):
        left = set(members)
        while left:
            start = min(left)
            cluster, queue = [], deque([start])
            left.discard(start)
            while queue and len(cluster) < GROUP_SIZE:
                u = queue.popleft()
                cluster.append(u)
                for v in sorted(links[u]):
                    if v in left:
                        left.discard(v)
                        queue.append(v)
            for u in queue:           # not taken this time: back in the pool
                left.add(u)
            for u in cluster:
                group_of[u] = len(groups)
            groups.append(cluster)

    first_pad = len(pads.pads)
    for p in points[:nfree]:
        # Pads sit PAD_HEIGHT above the floor, as vanilla ones do: the bots check
        # they can see the next pad, and a pad at floor level hides behind the
        # edges of floors (they block sight), e.g. at the top of stairs.
        pads.pads.append(Pad(pos=(int(round(p[0])), int(round(p[1])) + PAD_HEIGHT, int(round(p[2])))))
    for k, (pad, flinks, to_floor, oneway) in enumerate(fixed):
        pads.pads.append(pad)                       # lift pads keep their own flags and lift number
    # One-way links, as in every vanilla arena: the end you leave from lists the
    # other end | 0x4000, the end you arrive at lists it back | 0x8000. The route
    # finder (N64 waypoints.c) floods forward skipping 0x8000 entries, then walks
    # back from the goal skipping 0x4000 ones; a link listed on one end only
    # leaves that walk with no way back, and the game crashes (a NULL waypoint).
    def flagged(u, v):
        return v | (0x8000 if (u, v) in blocked else 0x4000 if (v, u) in blocked else 0)

    for i, p in enumerate(points):
        pads.waypoints.append(Waypoint(first_pad + i, group_of[i], [flagged(i, v) for v in sorted(links[i])]))
    # Groups follow their points: a group pair joined only by one-way links is
    # one-way too, flagged the same way.
    goes = set()                         # (group, group) pairs some link goes along
    for u in range(len(points)):
        for v in links[u]:
            if group_of[u] != group_of[v] and (u, v) not in blocked:
                goes.add((group_of[u], group_of[v]))
    for gi, members in enumerate(groups):
        g = Waygroup()
        g.waypoints = sorted(members)
        nb = {b for a, b in goes if a == gi} | {a for a, b in goes if b == gi}
        g.neighbours = [gj | (0 if (gi, gj) in goes and (gj, gi) in goes else 0x4000 if (gi, gj) in goes else 0x8000)
                        for gj in sorted(nb)]
        pads.waygroups.append(g)

    # checks
    comp = {}
    for s in range(len(points)):
        if s in comp:
            continue
        stack = [s]
        comp[s] = s
        while stack:
            u = stack.pop()
            for v in links[u]:
                if v not in comp:
                    comp[v] = s
                    stack.append(v)
    islands = len(set(comp.values()))
    sizes = sorted((list(comp.values()).count(c) for c in set(comp.values())), reverse=True)
    # Single points are tops of blocks nobody can climb: harmless. Bigger ones
    # are areas the bots can't reach.
    if len([n for n in sizes if n > 2]) > 1:
        report.warn(f"waypoints: {islands} separate islands (sizes {sizes[:6]}): bots can't reach every area")
        # where the big ones (other than the main one) are: their bounding boxes
        members = {}
        for i, c in comp.items():
            members.setdefault(c, []).append(points[i])
        for pts in sorted(members.values(), key=len, reverse=True)[1:]:
            if len(pts) >= 4:
                lo = [min(p[k] for p in pts) for k in range(3)]
                hi = [max(p[k] for p in pts) for k in range(3)]
                report.warn(f"waypoints: an island of {len(pts)} points in x {lo[0]:.0f}..{hi[0]:.0f}, "
                            f"y {lo[1]:.0f}..{hi[1]:.0f}, z {lo[2]:.0f}..{hi[2]:.0f}")
    report.info(f"waypoints: {len(points)} points, {sum(len(v) for v in links.values()) // 2} links, "
                f"{len(groups)} groups, {islands} island(s)")
    return points, links
