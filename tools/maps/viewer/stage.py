"""Build a stage and pack it for the viewer's page (one JSON object).

Run as its own process by server.py, so an error in a map script doesn't take the server
down, and a change in pdmap/ is picked up by the next build:

  python tools/maps/viewer/stage.py <map script, .map file or arena name> <out.json> [--quick]

--quick leaves out the slow parts (shadows, simulant paths).
"""
import base64
import json
import math
import os
import sys
import time
import traceback

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import checks  # noqa: E402
from pdmap import build as builder, materials  # noqa: E402
from pdmap.drawn import Drawn  # noqa: E402
from pdmap.pads import PadsFile  # noqa: E402
from pdmap.tiles import TilesFile, FLOOR1, FLOOR2, WALL, BLOCK_SHOOT, DIE, LADDER  # noqa: E402
from pdmap.stages import ARENAS, file_path  # noqa: E402

UNPACKED = os.environ.get("PD_UNPACK", "F:/Workspace/pd-unpack")   # the game's files, unpacked

# A plain sky (straight up, horizon, straight down) for each one a map can ask for (geom.SKIES).
SKY_COLOURS = {
    None: ("#000000", "#000000", "#000000"), "sunny": ("#2d8fd6", "#6fd6d2", "#02110f"),
    "aurora": ("#05080f", "#12352c", "#020604"), "sunset": ("#5b4a66", "#d98a4a", "#1c120c"),
    "storm_light": ("#4b5560", "#a9b2b8", "#15181a"), "storm": ("#3a4046", "#6d757b", "#0e1011"),
    "red_night": ("#1a0d10", "#4a2020", "#080303"), "smog": ("#4a3c2c", "#8a7556", "#14100b"),
    "night": ("#04060d", "#141d30", "#010204"), "blue_day": ("#3d78c9", "#c9dbea", "#1a2530"),
}


def b64(a):
    return base64.b64encode(np.ascontiguousarray(a).tobytes()).decode()


# ---- the drawn geometry --------------------------------------------------------------

def pack_drawn(d, mats, wrap=()):
    """The triangles sorted by (see-through, texture), and one group per texture."""
    order = np.lexsort((d.T, d.X))
    T, X = d.T[order], d.X[order]
    groups, start = [], 0
    for i in range(1, len(T) + 1):
        if i == len(T) or T[i] != T[start] or X[i] != X[start]:
            tex = int(T[start])
            w0 = mats[tex]["c0"][0] if tex in mats else 0
            if tex in wrap:
                w0 = builder.unclamp(w0)
            groups.append(dict(tex=f"{tex:04X}", first=start * 3, count=(i - start) * 3, xlu=bool(X[start]), cut=builder.is_cut(tex, mats),
                               wrap=[w0 >> builder.C0_S_SHIFT & 3, w0 >> builder.C0_T_SHIFT & 3]))
            start = i
    return dict(P=b64(d.P[order].astype("<f4")), U=b64(d.UV[order].astype("<f4")), C=b64(d.C[order]),
                room=d.R[order].tolist(), groups=groups)


# ---- the collision and the simulants' paths ------------------------------------------

def pack_tiles(tiles):
    """The collision polygons cut into triangles, each with its kind:
    0 floor, 1 wall, 2 deadly floor, 3 ladder, 4 invisible wall (stops people, not shots)."""
    P, kinds, rooms = [], [], []
    for room, t in tiles.all_tiles():
        if len(t.verts) < 3:
            continue
        if t.flags & LADDER:
            kind = 3
        elif t.flags & WALL:
            kind = 1 if t.flags & BLOCK_SHOOT else 4
        elif t.flags & (FLOOR1 | FLOOR2):
            kind = 2 if t.flags & DIE else 0
        else:
            continue
        for k in range(1, len(t.verts) - 1):
            P.append([t.verts[0], t.verts[k], t.verts[k + 1]])
            kinds.append(kind)
            rooms.append(room)
    return dict(P=b64(np.array(P, dtype="<f4")), kind=kinds, room=rooms)


def pack_paths(pads):
    """Waypoints and their links: [x, y, z] and [from, to, one way?]."""
    points = [list(map(round, pads.pads[w.pad].pos)) for w in pads.waypoints]
    near = [{n & 0x3FFF for n in w.neighbours} for w in pads.waypoints]
    links = []
    for i, js in enumerate(near):
        for j in js:
            if j < len(near) and (i < j or i not in near[j]):
                links.append([i, j, int(i not in near[j])])
    return dict(points=points, links=links)


# ---- doors, glass, lifts: simple shapes -----------------------------------------------

def box(lo, hi):
    """The 6 sides of a box, as quads."""
    (x0, y0, z0), (x1, y1, z1) = lo, hi
    return [[(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
            [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)], [(x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)],
            [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)]]


def pack_objects(m):
    """[{kind, label, quads, solid}]: solid ones are drawn opaque, the rest see-through."""
    from pdmap.objects import LIFT_HALF_X, LIFT_HALF_Z, CAB_HALF_ACROSS, CAB_HALF_ALONG, CAB_HEIGHT
    out = []

    def add(kind, label, quads, solid=False):
        out.append(dict(kind=kind, label=label, solid=solid, quads=[[[round(c, 1) for c in p] for p in q] for q in quads]))

    def in_opening(op, thick):
        """A box filling an opening, `thick` deep around its plane."""
        i, j = [k for k in range(3) if k != op.axis]
        lo, hi = [0, 0, 0], [0, 0, 0]
        lo[op.axis], hi[op.axis] = op.coord - thick / 2, op.coord + thick / 2
        lo[i], lo[j], hi[i], hi[j] = op.rect
        return box(lo, hi)
    for kind, a in m.objects:
        if kind in ("door", "door_a52"):
            add("door", "Area 52 door" if kind == "door_a52" else "rusty door" if a.get("rusty") else
                "automatic door" if a.get("automatic", True) else "door (action button)", in_opening(a["opening"], 20), True)
        elif kind == "glass":
            add("glass", "window", [a["opening"].polygon()])
        elif kind == "laser":
            add("laser", "laser gate", in_opening(a["opening"], 8))
        elif kind == "glass_strip":
            add("glass", "glass floor", [[(x, a["y"], z) for x, z in
                                          m.strip_corners(a["centre"], a["length"], a["width"], a["dir"])]])
        elif kind in ("glass_flat", "glass_pane"):
            (x0, y0, z0), (x1, y1, z1) = a["lo"], a["hi"]
            if y0 == y1 or kind == "glass_flat":
                add("glass", "skylight" if kind == "glass_flat" else "glass floor",
                    [[(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)]])
            else:
                add("glass", "glass pane", [[(x0, y0, z0), (x1, y0, z1), (x1, y1, z1), (x0, y1, z0)]])
    for L in m.lifts:
        for k, (x, y, z) in enumerate(L["stops"]):
            label = f"lift, stop {k + 1} of {len(L['stops'])}"
            if L.get("kind") == "elevator":
                hx, hz = (CAB_HALF_ALONG, CAB_HALF_ACROSS) if L["axis"] == 0 else (CAB_HALF_ACROSS, CAB_HALF_ALONG)
                add("lift", label, box((x - hx, y + 2, z - hz), (x + hx, y + CAB_HEIGHT, z + hz)))
            else:
                hx, hz = L.get("half", (LIFT_HALF_X, LIFT_HALF_Z))
                add("lift", label, box((x - hx, y - 10, z - hz), (x + hx, y + 2, z + hz)), k == 0)
    return out


# ---- the lists ------------------------------------------------------------------------

def pack_map(m):
    """What the page lists and marks: rooms, spawns, weapons, teleporters, portals..."""
    pt = lambda p: [round(c, 1) for c in p]
    rooms = [dict(n=r.index, name=r.name, lo=pt(r.lo), hi=pt(r.hi)) for r in m.rooms if not getattr(r, "padding", False)]
    return dict(rooms=rooms,
                spawns=[dict(at=pt(p), facing=f) for p, f in m.spawns],
                weapons=[dict(at=pt(p)) for p, _ in m.weapons],
                moves=[dict(kind="teleporter", at=pt(t["pos"]), to=pt(t["dest"])) for t in m.teleports] +
                      [dict(kind="jump pad", at=pt(j["pos"]), to=pt(j["target"]), apex=j["apex"]) for j in m.jumps],
                lights=[dict(at=pt(L.pos), colour=list(L.colour), radius=L.radius) for r in m.rooms for L in r.lights],
                portals=[[pt(p) for p in op.polygon()] for op in m.openings],
                mapnotes=[dict(at=pt(n["at"]), text=n["text"]) for n in getattr(m, "notes", [])],
                objects=pack_objects(m))


# ---- a map of ours, or one of the game's arenas ------------------------------------------

def find_arena(name):
    key = name.lower().replace(" ", "")
    return next((a for a in ARENAS if a.name.lower().replace(" ", "") == key), None)


def load_arena(a):
    """A vanilla arena, to look at next to ours: geometry, collision and paths only."""
    files = f"{UNPACKED}/files"
    read = lambda n: open(file_path(files, n), "rb").read()
    mats = materials.load()
    d = Drawn(read(a.bg), mats)
    rooms = []
    for r in sorted(set(d.R.tolist())):
        p = d.P[d.R == r].reshape(-1, 3)
        rooms.append(dict(n=r, name=f"room {r}", lo=p.min(0).round().tolist(), hi=p.max(0).round().tolist()))
    data = dict(name=a.name, ours=False, draw=pack_drawn(d, mats), tiles=pack_tiles(TilesFile.parse(read(a.tiles))),
                paths=pack_paths(PadsFile.parse(read(a.pads))), sky=SKY_COLOURS["storm"], report=[], warnings=[],
                spawns=[], weapons=[], moves=[], lights=[], portals=[], mapnotes=[], objects=[], rooms=rooms, problems=[])
    return data


def load_map(path, quick):
    from export import load_source
    m = load_source(path)
    if quick:
        m.bake = None
    mats = materials.load()
    files, report, extra = builder.build(m, mats=mats, paths=not quick)
    d = Drawn(files["bg.bin"], mats)
    problems = []
    if not quick:
        problems, lines = checks.run(d, m, extra["points"], extra["faces"])
        report.lines += lines
    data = dict(name=m.name, ours=True, draw=pack_drawn(d, mats, m.tex_wrap),
                tiles=pack_tiles(TilesFile.parse(files["tiles.bin"])),
                paths=pack_paths(PadsFile.parse(files["pads.bin"])), sky=SKY_COLOURS.get(m.sky, SKY_COLOURS["storm"]),
                report=report.lines, warnings=report.warnings, problems=problems, **pack_map(m))
    return data


def main(source, out, quick=False):
    t = time.time()
    try:
        arena = None if os.path.exists(source) else find_arena(source)
        data = load_arena(arena) if arena else load_map(source, quick)
        data["quick"] = quick
    except (Exception, SystemExit):          # shown on the page: a map script with a mistake
        data = dict(error=traceback.format_exc(limit=-4))
    data["seconds"] = round(time.time() - t, 1)
    with open(out + ".tmp", "w", encoding="utf-8") as f:
        json.dump(data, f)
    os.replace(out + ".tmp", out)            # whole or not at all: the server may be reading it


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    main(args[0], args[1], "--quick" in sys.argv)
