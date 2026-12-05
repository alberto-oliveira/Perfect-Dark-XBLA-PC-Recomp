"""The bots' navigation graph, generated from the map's floors.

Bots (simulants) find their way with WAYPOINTS: pads linked to their
neighbours, grouped into WAYGROUPS (a coarse graph the route finder searches
first). Vanilla arenas link waypoints both ways, ~310 units apart, about 3
neighbours each, in groups of ~7.

Here:
  1. Points are sampled on every walkable floor face, in a grid `SPACING`
     apart, kept away from the face's edges (deadly floors are skipped).
  2. Two points are linked when they are close, a person could walk straight
     from one to the other: no wall in between (walls are polygons; openings
     are holes in them) and solid floor all along the way, at a walkable
     height (no gaps, no cliffs).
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
GROUP_SIZE = 10
PAD_HEIGHT = 63    # vanilla pads sit this far above the floor
STEP_UP = 45       # the most a point may rise over the floor between it and the next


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


def _segment_hits_wall(p, q, walls):
    """Does the segment p-q (raised to knee and chest height) cross a wall?"""
    # Measured from the higher end, so the riser at the top of stairs or the
    # edge of the ledge they lead to doesn't count as a wall.
    top = max(p[1], q[1])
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


def add_waypoints(m, faces, pads, report, fixed=(), exclude=(), blockers=()):
    """fixed: extra waypoints given as (pad, links to other fixed ones by index,
    link to the nearby floor's waypoints?, one-way links to other fixed ones):
    the lifts' and teleporters' pads. exclude: boxes
    (x0, z0, x1, z1, y0, y1) where no waypoints are generated (lift shafts).
    blockers: extra polygons the bots can't cross (laser gates)."""
    floors, walls = [], []
    for f in faces:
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
    safe = [f for f in floors if not f["die"]]

    # 1. sample points
    points = []          # (x, y, z, room)
    for fl in safe:
        x0, z0, x1, z1 = fl["box"]
        nx = max(1, int((x1 - x0 - 2 * MARGIN) // SPACING) + 1)
        nz = max(1, int((z1 - z0 - 2 * MARGIN) // SPACING) + 1)
        for i in range(nx):
            for j in range(nz):
                x = (x0 + x1) / 2 if nx == 1 else x0 + MARGIN + (x1 - x0 - 2 * MARGIN) * i / (nx - 1)
                z = (z0 + z1) / 2 if nz == 1 else z0 + MARGIN + (z1 - z0 - 2 * MARGIN) * j / (nz - 1)
                y = fl["height"](x, z)
                if y is None:
                    continue
                if _covered(floors, x, z, y):
                    continue        # inside a solid standing on this floor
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
        d = math.dist(p[:3], q[:3])
        steps = max(2, int(d // 40))
        for k in range(1, steps):
            t = k / steps
            x = p[0] + (q[0] - p[0]) * t
            z = p[2] + (q[2] - p[2]) * t
            y = p[1] + (q[1] - p[1]) * t
            g = _floor_height(safe, x, z, y)
            if g is None or abs(g - y) > STEP_UP:
                return False
        return not _segment_hits_wall(p, q, walls)

    links = defaultdict(set)
    for i, p in enumerate(points):
        for j in range(i + 1, len(points)):
            q = points[j]
            if math.dist(p[:3], q[:3]) <= LINK and walkable(p, q):
                links[i].add(j)
                links[j].add(i)
    # thin out: drop a link i-j if some k links both and is roughly on the way
    # (keeps the graph like vanilla's, ~3-4 neighbours)
    for i in range(len(points)):
        for j in list(links[i]):
            if j < i:
                continue
            dij = math.dist(points[i][:3], points[j][:3])
            for k in links[i] & links[j]:
                if math.dist(points[i][:3], points[k][:3]) + math.dist(points[k][:3], points[j][:3]) < dij * 1.08:
                    links[i].discard(j)
                    links[j].discard(i)
                    break

    # 2b. the fixed points (lifts): appended after the generated ones
    nfree = len(points)
    blocked = set()                      # (u, v): links that can't be taken from u to v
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
                if math.dist(points[j][:3], points[i][:3]) <= LINK and walkable(points[i], points[j]):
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
            if len(pts) >= 20:
                lo = [min(p[k] for p in pts) for k in range(3)]
                hi = [max(p[k] for p in pts) for k in range(3)]
                report.warn(f"waypoints: an island of {len(pts)} points in x {lo[0]:.0f}..{hi[0]:.0f}, "
                            f"y {lo[1]:.0f}..{hi[1]:.0f}, z {lo[2]:.0f}..{hi[2]:.0f}")
    report.info(f"waypoints: {len(points)} points, {sum(len(v) for v in links.values()) // 2} links, "
                f"{len(groups)} groups, {islands} island(s)")
    return points, links
