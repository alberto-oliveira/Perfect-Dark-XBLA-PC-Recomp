"""From solid pieces (a .map file's brushes) to the surfaces a player sees.

A map file is a heap of convex solids: walls, floors, crates, touching and overlapping as
the editor's user likes. The game wants polygons, each in one room. In between:
  1. each side of each piece becomes a polygon (the piece's planes cut it out);
  2. it is cut at the rooms' limits: what faces no room is never seen and goes;
  3. what other pieces cover is taken away (a crate standing on a floor hides the floor
     under it and its own underside).
Most sides are rectangles along the axes, and those are handled as rectangles: that keeps
them whole where possible, and they come out with exact corners. The rest (turned,
sloped) are cut as polygons.
"""
import math

from .geom import subtract, MAX_WALL

EPS = 0.05           # cm: closer than this is touching
FRONT = 0.5          # how far in front of a surface "what it faces" is looked up


def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(v):
    n = math.sqrt(dot(v, v))
    return (v[0] / n, v[1] / n, v[2] / n) if n > 1e-9 else None


def area(pts):
    """The area of a flat polygon."""
    t = (0.0, 0.0, 0.0)
    for i in range(1, len(pts) - 1):
        c = cross(sub(pts[i], pts[0]), sub(pts[i + 1], pts[0]))
        t = (t[0] + c[0], t[1] + c[1], t[2] + c[2])
    return math.sqrt(dot(t, t)) / 2


def cut(pts, n, d):
    """A polygon cut by the plane n.p = d: (the part behind it, the part in front);
    either may be None."""
    dist = [dot(n, p) - d for p in pts]
    if max(dist) <= EPS:
        return pts, None
    if min(dist) >= -EPS:
        return None, pts
    back, front = [], []
    for i, p in enumerate(pts):
        j = (i + 1) % len(pts)
        if dist[i] <= EPS:
            back.append(p)
        if dist[i] >= -EPS:
            front.append(p)
        if (dist[i] > EPS and dist[j] < -EPS) or (dist[i] < -EPS and dist[j] > EPS):
            t = dist[i] / (dist[i] - dist[j])
            q = tuple(p[k] + (pts[j][k] - p[k]) * t for k in range(3))
            back.append(q)
            front.append(q)
    return (back if len(back) > 2 else None), (front if len(front) > 2 else None)


def _joined(a, b, n):
    """Two flat polygons that share a whole edge as one, if that one is convex; else None."""
    near = lambda p, q: abs(p[0] - q[0]) + abs(p[1] - q[1]) + abs(p[2] - q[2]) < 3 * EPS
    for i in range(len(a)):
        for j in range(len(b)):
            if near(a[i], b[j]) and near(a[i - 1], b[(j + 1) % len(b)]):
                # round a from the edge's end to its start, then on round b
                ring = a[i:] + a[:i] + (b[j + 1:] + b[:j + 1])[1:-1]
                out = []
                for k, p in enumerate(ring):
                    u, v = sub(p, ring[k - 1]), sub(ring[(k + 1) % len(ring)], p)
                    turn = dot(cross(u, v), n) / (math.sqrt(dot(u, u) * dot(v, v)) or 1)
                    if turn < -1e-4:
                        return None                        # a dent
                    if turn > 1e-4:
                        out.append(p)                      # a corner; in the middle of a straight edge it goes
                return out if len(out) > 2 else None
    return None


def join(parts, n):
    """Cutting round many pieces leaves splinters: put together again what makes a convex whole.
    Every triangle counts, the game draws at most 16,666 in a frame."""
    parts = [p if _turns(p, n) else p[::-1] for p in parts]
    found = len(parts) > 1
    while found:
        found = None
        for i in range(len(parts)):
            for j in range(i + 1, len(parts)):
                whole = _joined(parts[i], parts[j], n)
                # the one that saves the most corners first
                if whole and (found is None or len(parts[i]) + len(parts[j]) - len(whole) > found[0]):
                    found = (len(parts[i]) + len(parts[j]) - len(whole), i, j, whole)
        if found:
            _, i, j, whole = found
            parts = [p for k, p in enumerate(parts) if k not in (i, j)] + [whole]
    return parts


def _turns(pts, n):
    """Do its corners run anticlockwise seen from the front?"""
    t = (0.0, 0.0, 0.0)
    for i in range(1, len(pts) - 1):
        c = cross(sub(pts[i], pts[0]), sub(pts[i + 1], pts[0]))
        t = (t[0] + c[0], t[1] + c[1], t[2] + c[2])
    return dot(t, n) > 0


# ---- a solid piece ---------------------------------------------------------------------

class Solid:
    """A convex piece. planes: [(outward normal, distance)]; polys: each side's polygon (None
    for a side that is cut away completely). order: a later piece wins where two lie in the
    same place. hides: does it cover what is behind it (see-through ones don't)?"""

    def __init__(self, planes, order=0, hides=True, **about):
        self.planes, self.order, self.hides = planes, order, hides
        self.__dict__.update(about)
        self.polys = [self._side(i) for i in range(len(planes))]
        pts = [p for poly in self.polys if poly for p in poly]
        self.ok = len(pts) >= 12                           # a tetrahedron has 4 x 3 corners
        if self.ok:
            self.lo = tuple(min(p[k] for p in pts) for k in range(3))
            self.hi = tuple(max(p[k] for p in pts) for k in range(3))
        self.box = self.ok and all(max(abs(c) for c in n) > 0.99999 for n, _ in planes)   # along the axes

    def _side(self, i):
        """Start with a huge square on the plane and cut it by all the others."""
        n, d = self.planes[i]
        a = (1.0, 0.0, 0.0) if abs(n[0]) < 0.9 else (0.0, 1.0, 0.0)
        u = unit(cross(n, a))
        v = cross(n, u)
        c = tuple(n[k] * d for k in range(3))
        B = 40000.0
        poly = [tuple(c[k] + u[k] * su * B + v[k] * sv * B for k in range(3)) for su, sv in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for j, (m, e) in enumerate(self.planes):
            if j != i and poly:
                if dot(n, m) > 0.99999:                    # the same plane twice: keep the first
                    if e < d - EPS or abs(e - d) <= EPS and j < i:
                        return None
                    continue
                poly = cut(poly, m, e)[0]
        if not poly:
            return None
        # corners that should be whole numbers are: the cutting leaves 0.00001 behind
        out = []
        for p in poly:
            p = tuple(float(round(c)) if abs(c - round(c)) < 0.02 else c for c in p)
            if not out or math.dist(p, out[-1]) > EPS:
                out.append(p)
        if len(out) > 1 and math.dist(out[0], out[-1]) <= EPS:
            out.pop()
        return out if len(out) > 2 and area(out) > 1 else None

    def holds(self, p, slack=0.0):
        return all(dot(n, p) - d <= slack for n, d in self.planes)


# ---- where a surface may be ------------------------------------------------------------------

class Space:
    """A box of open space and the room it counts to: a room, or the gap between two rooms
    whose walls stand apart (a doorway's tunnel, which counts to the first of them)."""

    def __init__(self, lo, hi, room, gap=False):
        self.lo, self.hi, self.room, self.gap = lo, hi, room, gap

    def holds(self, p):
        return all(self.lo[k] < p[k] < self.hi[k] for k in range(3))


def spaces(rooms):
    out = [Space(r.lo, r.hi, r) for r in rooms]
    for a in rooms:
        for b in rooms:
            for axis in range(3):
                gap = b.lo[axis] - a.hi[axis]
                if a is not b and 0 < gap <= MAX_WALL:
                    lo = [max(a.lo[k], b.lo[k]) for k in range(3)]
                    hi = [min(a.hi[k], b.hi[k]) for k in range(3)]
                    lo[axis], hi[axis] = a.hi[axis], b.lo[axis]
                    if all(lo[k] < hi[k] for k in range(3)):
                        out.append(Space(tuple(lo), tuple(hi), a, gap=True))
    return out


# ---- what is covered -----------------------------------------------------------------------------

def _covers(t, n, d, order):
    """Could solid t cover a surface in the plane (n, d)? It must be right in front of it, or
    have a side in the very same place (then the later piece's is drawn)."""
    for m, e in t.planes:
        c = dot(n, m)
        if c > 0.99999 and (e < d - EPS or abs(e - d) <= EPS and t.order < order):
            return False             # t ends before the surface's front (or is the earlier twin)
        if c < -0.99999 and -e > d + EPS:
            return False             # t begins further on
    return True


def _uncovered(poly, n, t):
    """A polygon minus the part that t covers, as convex pieces."""
    left, rest = [], poly
    for m, e in t.planes:
        if abs(dot(n, m)) > 0.99999:
            continue                 # looked at in _covers
        rest, outside = cut(rest, m, e)
        if outside and area(outside) > 1:
            left.append(outside)
        if not rest:
            return [poly]            # t covers nothing of it: in one piece, please
    return left if area(rest) > 1 else [poly]


def _rect(poly, axis):
    """(u0, v0, u1, v1) if the polygon is a rectangle along the axes, else None."""
    i, j = [k for k in range(3) if k != axis]
    us, vs = [p[i] for p in poly], [p[j] for p in poly]
    r = (min(us), min(vs), max(us), max(vs))
    edge = lambda p: min(abs(p[i] - r[0]), abs(p[i] - r[2])) < EPS and min(abs(p[j] - r[1]), abs(p[j] - r[3])) < EPS
    return r if len(poly) == 4 and all(edge(p) for p in poly) else None


def _from_rect(r, axis, coord):
    i, j = [k for k in range(3) if k != axis]
    out = []
    for u, v in ((r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3])):
        p = [0.0, 0.0, 0.0]
        p[axis], p[i], p[j] = coord, u, v
        out.append(tuple(p))
    return out


def _touch(t, lo, hi):
    """Is this box within 1 cm of the box lo..hi?"""
    a, b = t.lo, t.hi
    return a[0] <= hi[0] + 1 and b[0] >= lo[0] - 1 and a[1] <= hi[1] + 1 and b[1] >= lo[1] - 1 and \
        a[2] <= hi[2] + 1 and b[2] >= lo[2] - 1


def visible(solids, where):
    """The seen surfaces of all pieces: yields (polygon, normal, solid, side number, room)."""
    for s in solids:
        skip = getattr(s, "ignore", ())                    # the steps under an invisible ramp
        beside = [t for t in solids if t is not s and t.hides and id(t) not in skip and _touch(t, s.lo, s.hi)]
        around = [sp for sp in where if _touch(sp, s.lo, s.hi)]
        for side, poly in enumerate(s.polys):
            if not poly:
                continue
            n, d = s.planes[side]
            axis = max(range(3), key=lambda k: abs(n[k]))
            flat = abs(n[axis]) > 0.99999
            lo = [min(p[k] for p in poly) for k in range(3)]
            hi = [max(p[k] for p in poly) for k in range(3)]
            near = [t for t in beside if _touch(t, lo, hi) and _covers(t, n, d, s.order)]
            for sp in around:
                front = [0.0, 0.0, 0.0]
                if flat:
                    front[axis] = FRONT * n[axis]          # the space it faces, not the one it lies on
                    if not sp.lo[axis] <= lo[axis] + front[axis] <= sp.hi[axis]:
                        continue
                if any(k != axis or not flat for k in range(3) if sp.lo[k] >= hi[k] - EPS or sp.hi[k] <= lo[k] + EPS):
                    continue
                part = poly
                for k in range(3):
                    if part and not (flat and k == axis):
                        e = tuple(1.0 if c == k else 0.0 for c in range(3))
                        part = cut(part, e, sp.hi[k])[0]
                        part = part and cut(part, tuple(-c for c in e), -sp.lo[k])[0]
                if not part:
                    continue
                rect = _rect(part, axis) if flat else None
                if rect:
                    i, j = [k for k in range(3) if k != axis]
                    holes = [(t.lo[i], t.lo[j], t.hi[i], t.hi[j]) for t in near if t.box]
                    parts = [_from_rect(r, axis, part[0][axis]) for r in subtract(rect, holes)
                             if (r[2] - r[0]) > EPS and (r[3] - r[1]) > EPS]
                    others = [t for t in near if not t.box]
                else:
                    parts, others = [part], near
                for t in others:
                    parts = [q for p in parts for q in _uncovered(p, n, t)]
                turned = _turns(part, n)
                for p in join(parts, n):
                    p = p if _turns(p, n) == turned else p[::-1]     # round the way the side had it
                    if area(p) <= 1:
                        continue
                    if sp.gap:                             # a gap may run through another room
                        c = tuple(sum(q[k] for q in p) / len(p) + n[k] * FRONT for k in range(3))
                        if any(o.holds(c) for o in where if not o.gap):
                            continue
                    yield p, n, s, side, sp.room


# ---- the openings between rooms --------------------------------------------------------------------

def openings(rooms, solids):
    """Where two rooms are open to each other: [(room a, room b, axis, near, coord, rect)].
    Their shared face is divided at the pieces' edges, and the free cells that touch each
    other make one opening: its rectangle goes round all of them."""
    out = []
    for a in rooms:
        for b in rooms:
            for axis in range(3):
                gap = b.lo[axis] - a.hi[axis]
                if a is b or not 0 <= gap <= MAX_WALL:
                    continue
                i, j = [k for k in range(3) if k != axis]
                rect = (max(a.lo[i], b.lo[i]), max(a.lo[j], b.lo[j]), min(a.hi[i], b.hi[i]), min(a.hi[j], b.hi[j]))
                if rect[2] - rect[0] < 1 or rect[3] - rect[1] < 1:
                    continue
                near, coord = a.hi[axis], b.lo[axis]
                block = [t for t in solids if t.hides and t.lo[axis] < coord + 1 and t.hi[axis] > near - 1 and
                         t.lo[i] < rect[2] and t.hi[i] > rect[0] and t.lo[j] < rect[3] and t.hi[j] > rect[1]]
                # looked at every few cm through the wall, and just before and after it
                depths = [near - 0.5] + [near + gap * k / 6 for k in range(1, 6) if gap] + [coord + 0.5]
                us, vs = _grid_lines(block, rect, i, j)
                free = set()
                for x in range(len(us) - 1):
                    for y in range(len(vs) - 1):
                        p = [0.0, 0.0, 0.0]
                        p[i], p[j] = (us[x] + us[x + 1]) / 2, (vs[y] + vs[y + 1]) / 2
                        here = [t for t in block if t.lo[i] < p[i] < t.hi[i] and t.lo[j] < p[j] < t.hi[j]]
                        if not any(t.holds((*p[:axis], dep, *p[axis + 1:])) for t in here for dep in depths):
                            free.add((x, y))
                while free:
                    todo, group = [free.pop()], []
                    while todo:
                        x, y = todo.pop()
                        group.append((x, y))
                        for q in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                            if q in free:
                                free.remove(q)
                                todo.append(q)
                    xs, ys = [g[0] for g in group], [g[1] for g in group]
                    r = (us[min(xs)], vs[min(ys)], us[max(xs) + 1], vs[max(ys) + 1])
                    if r[2] - r[0] >= 2 and r[3] - r[1] >= 2:
                        out.append((a, b, axis, near, coord, r))
    return out


def _grid_lines(block, rect, i, j, step=25):
    """Where to divide a shared face: at every edge of a straight piece; finely over a turned one."""
    out = []
    for k, lo, hi in ((i, rect[0], rect[2]), (j, rect[1], rect[3])):
        lines = {lo, hi}
        for t in block:
            lines.update((t.lo[k], t.hi[k]))
            if not t.box:
                lines.update(p[k] for poly in t.polys if poly for p in poly)
                lines.update(t.lo[k] + s * step for s in range(1, int((t.hi[k] - t.lo[k]) / step) + 1))
        inside = sorted(c for c in lines if lo <= c <= hi)
        out.append([c for n, c in enumerate(inside) if n == 0 or c - inside[n - 1] > EPS])
    return out
