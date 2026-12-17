"""Design metrics of PD arenas: what the maps we like have in common.

Measures every vanilla arena (and, later, our own maps) from their files:

  floor m2      walkable floor area (all levels; 1 PD unit = 1 cm)
  footprint     the floors' extent seen from above (x by z, metres)
  levels        heights holding >= 8% of the floor area (200-unit bins)
  rooms         bg rooms (visibility cells, not gameplay areas)
  m2/room       floor area per room: low = chopped into small cells
  clear m       median distance from the floor to the nearest wall (metres)
  tight %       share of the floor within 1.5 m of a wall (corridors)
  spawns        intro spawn points
  path med/max  route length between spawn pairs along the bots' waypoint
                graph (metres): how far apart players start
  near %        share of spawn pairs within 15 m of each other along the route
  dead ends     share of waypoint GROUPS with one neighbour (bots' graph)
  loops/10      independent loops in the group graph per 10 groups
                (edges - nodes + components): high = many alternative routes
  light         mean vertex brightness of the drawn geometry (0-100%)
  dark %        share of the drawn area darker than 30%

Usage: python -I tools/maps/metrics.py [folder with file_XXXX.bin]
       python -I tools/maps/metrics.py --map game/DataFiles/custom_maps/<name>
         (one of our maps, against the targets in docs/research/stage-files.md)
"""
import heapq
import math
import os
import sys
from statistics import mean, median

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdmap.bg import BgFile  # noqa: E402
from pdmap.tiles import TilesFile, FLOOR1, FLOOR2, WALL, DIE  # noqa: E402
from pdmap.pads import PadsFile  # noqa: E402
from pdmap.setup import spawn_pads  # noqa: E402
from pdmap.stages import ARENAS, file_path  # noqa: E402


def _dist(a, b):
    return math.dist(a, b)


def _luma(rgba):
    r, g, b = (rgba >> 24) & 0xFF, (rgba >> 16) & 0xFF, (rgba >> 8) & 0xFF
    return (0.299 * r + 0.587 * g + 0.114 * b) / 255.0


def _tri_area(p):
    (ax, ay, az), (bx, by, bz), (cx, cy, cz) = p
    ux, uy, uz = bx - ax, by - ay, bz - az
    vx, vy, vz = cx - ax, cy - ay, cz - az
    return 0.5 * math.sqrt((uy * vz - uz * vy) ** 2 + (uz * vx - ux * vz) ** 2 + (ux * vy - uy * vx) ** 2)


def measure(bg, tiles, pads, spawns):
    m = {}

    # Floors.
    # (a death floor, the Tower's abyss, isn't floor anyone walks on)
    floors = [t for _, t in tiles.all_tiles() if t.flags & (FLOOR1 | FLOOR2) and not t.flags & (WALL | DIE)]
    area = sum(t.xz_area() for t in floors)
    m["floor m2"] = area / 1e4
    xs = [v[0] for t in floors for v in t.verts]
    zs = [v[2] for t in floors for v in t.verts]
    m["footprint"] = f"{(max(xs) - min(xs)) / 100:.0f}x{(max(zs) - min(zs)) / 100:.0f}"
    bins = {}
    for t in floors:
        y = sum(v[1] for v in t.verts) / len(t.verts)
        bins[int(y // 200)] = bins.get(int(y // 200), 0) + t.xz_area()
    m["levels"] = sum(1 for a in bins.values() if a >= 0.08 * area)
    m["rooms"] = bg.roomcount - 1
    m["m2/room"] = m["floor m2"] / m["rooms"]
    m["spawns"] = len(spawns)

    # Clearance: how far each floor tile's centre is from the nearest wall
    # (seen from above, walls within 2 m of its height). Low = tunnels.
    walls = []
    for _, t in tiles.all_tiles():
        if t.flags & WALL and len(t.verts) >= 2:
            ys = [v[1] for v in t.verts]
            pts = [(v[0], v[2]) for v in t.verts]
            # The wall's footprint: its two most distant points in XZ.
            a, b = max(((p, q) for p in pts for q in pts), key=lambda pq: math.dist(*pq))
            walls.append((a, b, min(ys), max(ys)))

    def seg_dist(p, a, b):
        (px, pz), (ax, az), (bx, bz) = p, a, b
        dx, dz = bx - ax, bz - az
        L = dx * dx + dz * dz
        t = 0.0 if L == 0 else max(0.0, min(1.0, ((px - ax) * dx + (pz - az) * dz) / L))
        return math.hypot(px - ax - t * dx, pz - az - t * dz)

    clear = []
    for t in floors:
        cx = sum(v[0] for v in t.verts) / len(t.verts)
        cy = sum(v[1] for v in t.verts) / len(t.verts)
        cz = sum(v[2] for v in t.verts) / len(t.verts)
        d = min((seg_dist((cx, cz), a, b) for a, b, y0, y1 in walls if y0 - 50 <= cy + 100 and y1 >= cy + 20), default=2000)
        clear.append((d / 100, t.xz_area()))
    clear.sort()
    half, acc = area / 2, 0.0
    for d, a in clear:
        acc += a
        if acc >= half:
            m["clear m"] = d
            break
    m["tight %"] = 100 * sum(a for d, a in clear if d < 1.5) / area

    # Waypoint graph: nodes = waypoints at their pads' positions.
    pos = [pads.pads[w.pad].pos for w in pads.waypoints]
    adj = [[(n & 0x3FFF) for n in w.neighbours] for w in pads.waypoints]

    def dijkstra(src):
        d = [math.inf] * len(pos)
        d[src] = 0.0
        q = [(0.0, src)]
        while q:
            dd, u = heapq.heappop(q)
            if dd > d[u]:
                continue
            for v in adj[u]:
                if v < len(pos):
                    nd = dd + _dist(pos[u], pos[v])
                    if nd < d[v]:
                        d[v] = nd
                        heapq.heappush(q, (nd, v))
        return d

    def nearest_wp(p):
        return min(range(len(pos)), key=lambda i: _dist(pos[i], p))

    starts = [nearest_wp(pads.pads[s].pos) for s in spawns if 0 <= s < len(pads.pads)]
    lengths = []
    for i, s in enumerate(starts):
        d = dijkstra(s)
        for t in starts[i + 1:]:
            if d[t] < math.inf:
                lengths.append(d[t] / 100)
    m["path med"] = median(lengths) if lengths else 0
    m["path max"] = max(lengths) if lengths else 0
    m["near %"] = 100 * sum(1 for x in lengths if x <= 15) / len(lengths) if lengths else 0

    # Waygroup graph: dead ends and loops.
    groups = pads.waygroups
    deg = [len({n & 0x3FFF for n in g.neighbours}) for g in groups]
    m["dead ends"] = 100 * sum(1 for d in deg if d <= 1) / len(groups)
    edges = {(min(i, n & 0x3FFF), max(i, n & 0x3FFF)) for i, g in enumerate(groups) for n in g.neighbours if (n & 0x3FFF) != i}
    parent = list(range(len(groups)))

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    for a, b in edges:
        if b < len(groups):
            parent[find(a)] = find(b)
    comps = len({find(i) for i in range(len(groups))})
    m["loops/10"] = 10 * (len(edges) - len(groups) + comps) / len(groups)

    # Lighting: area-weighted brightness of the drawn triangles.
    tot = lit = dark = 0.0
    for _, p, cols in bg.world_triangles():
        a = _tri_area(p)
        lu = mean(_luma(c) for c in cols)
        tot += a
        lit += a * lu
        if lu < 0.30:
            dark += a
    m["light"] = 100 * lit / tot
    m["dark %"] = 100 * dark / tot
    return m


COLUMNS = ["floor m2", "footprint", "levels", "rooms", "m2/room", "clear m", "tight %", "spawns", "path med",
           "path max", "dead ends", "loops/10", "light", "dark %"]


def fmt(v):
    return f"{v:8.1f}" if isinstance(v, float) else f"{v!s:>8}"


def main(folder):
    rows = []
    for a in ARENAS:
        bg = BgFile.parse(open(file_path(folder, a.bg), "rb").read())
        tiles = TilesFile.parse(open(file_path(folder, a.tiles), "rb").read())
        pads = PadsFile.parse(open(file_path(folder, a.pads), "rb").read())
        spawns = spawn_pads(open(file_path(folder, a.mpsetup), "rb").read())
        rows.append((a, measure(bg, tiles, pads, spawns)))

    print(f"{'arena':12s} {'taste':9s}" + "".join(f"{c:>9s}" for c in COLUMNS))
    for taste in ("liked", "ok", "disliked"):
        group = [(a, m) for a, m in rows if a.taste == taste]
        for a, m in group:
            print(f"{a.name:12s} {taste:9s}" + "".join(" " + fmt(m[c]) for c in COLUMNS))
        avg = {c: mean(m[c] for _, m in group) for c in COLUMNS if not isinstance(group[0][1][c], str)}
        print(f"{'  mean':12s} {taste:9s}" + "".join(" " + (fmt(avg[c]) if c in avg else f"{'':>8}") for c in COLUMNS))
        print()


# The targets for our maps (docs/research/stage-files.md): (low, high), None = open.
TARGETS = {"floor m2": (1000, 3500), "levels": (2, 4), "m2/room": (30, None), "loops/10": (2.5, 6),
           "spawns": (12, None), "path med": (33, 62), "path max": (75, 128)}


def main_map(folder):
    """Measures one of our exported maps and checks it against TARGETS."""
    def read(name):
        return open(os.path.join(folder, name), "rb").read()
    m = measure(BgFile.parse(read("bg.bin")), TilesFile.parse(read("tiles.bin")), PadsFile.parse(read("pads.bin")),
                spawn_pads(read("setup.bin")))
    print(os.path.basename(os.path.normpath(folder)))
    for c in COLUMNS:
        lo, hi = TARGETS.get(c, (None, None))
        v = m[c]
        bad = not isinstance(v, str) and ((lo is not None and v < lo) or (hi is not None and v > hi))
        target = f"  target {lo if lo is not None else ''}..{hi if hi is not None else ''}" if c in TARGETS else ""
        print(f"  {c:10s} {fmt(v)}{target}{'   <-- OUT' if bad else ''}")


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "--map":
        main_map(sys.argv[2])
    else:
        main(sys.argv[1] if len(sys.argv) > 1 else "F:/Workspace/pd-unpack/files")
