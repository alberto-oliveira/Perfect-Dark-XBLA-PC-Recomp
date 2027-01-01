"""Turn a map script into a first TrenchBroom map. From then on the .map is the master.

  python tools\\maps\\to_map.py tower            maps/tower.py -> maps/tower.map
  (--again: overwrite a .map that is already there, and lose what was changed in it)

Walls and floors become real pieces: a wall between two rooms is one piece with each room's
texture on its side, and a floor right on top of another room's ceiling becomes a slab of
40 cm, hanging into the room below.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from export import load_source  # noqa: E402
from pdmap.build import uv_axes  # noqa: E402
from pdmap.geom import subtract, plane_pts, _sub, _cross, _dot, MAX_WALL, NOCOLLIDE  # noqa: E402
from pdmap.mapfile import MapFile, Brush, Side, Entity, UNIT, to_tb, num, text  # noqa: E402
from pdmap import mapsource, materials  # noqa: E402
from pdmap.objects import LIFT_HALF_X, LIFT_HALF_Z, CAB_HALF_ACROSS, CAB_HALF_ALONG, CAB_HEIGHT  # noqa: E402

SHELL = 20           # cm: a wall or floor with nothing behind it
SLAB = 40            # cm: a floor on top of another room's ceiling
SIDES = {(2, 1): "north", (2, -1): "south", (0, 1): "east", (0, -1): "west"}


class Writer:
    def __init__(self, m):
        self.m = m
        self.f = MapFile()
        self.mats = materials.load()
        import json
        with open(mapsource.SIZES, encoding="utf-8") as h:
            self.png = {int(k, 16): v for k, v in json.load(h).items()}
        self.layers = {}
        self.names = 0

    # ---- pieces ----

    def side(self, pts, normal, tex, texmap=None):
        """One side. tex: a texture number, or a working texture's name ("skip")."""
        p = [to_tb(q) for q in pts[:3]]
        n = (-normal[0], normal[2], normal[1])
        if _dot(_cross(_sub(p[2], p[0]), _sub(p[1], p[0])), n) < 0:
            p = [p[0], p[2], p[1]]
        if texmap is None:                                 # the script's: one scale, from the world's middle
            (ua, us), (va, vs) = uv_axes(normal)
            dens = self.m.density
            texmap = [tuple(k * dens if a == c else 0.0 for c in range(3)) + (0.0,) for a, k in ((ua, us), (va, vs))]
        number = isinstance(tex, int)
        size = (self.mats[tex]["n64"] if number and tex in self.mats else None) or (64, 64)
        png = self.png.get(tex, size) if number else (64, 64)
        axes = []
        for row, texels, pixels in zip(texmap, size, png):
            w = [UNIT * pixels / texels * c for c in (-row[0], row[2], row[1])]
            length = math.sqrt(_dot(w, w))
            axes.append((tuple(c / length for c in w) + (row[3] * pixels / texels,), 1 / length))
        name = f"pd/tex_{tex:04X}" if number else f"pd/{tex}"
        return Side(p, name, axes[0][0], axes[1][0], 0.0, axes[0][1], axes[1][1])

    def prism(self, pts, depth, normal, tex, back="skip", edge=None, texmap=None):
        """A flat polygon and the solid of `depth` behind it. edge: the texture of its rims."""
        n = len(pts)
        under = [tuple(p[k] - normal[k] * depth for k in range(3)) for p in pts]
        mid = [sum(p[k] for p in pts + under) / (2 * n) for k in range(3)]
        sides = [self.side(pts, normal, tex, texmap), self.side(under, tuple(-c for c in normal), back)]
        for i in range(n):
            a, b, c = pts[i], pts[(i + 1) % n], under[(i + 1) % n]
            m = _cross(_sub(b, a), _sub(c, a))
            length = math.sqrt(_dot(m, m)) or 1.0
            m = tuple(v / length for v in m)
            if _dot(m, _sub(mid, a)) > 0:
                m = tuple(-v for v in m)
            sides.append(self.side([a, b, c], m, edge if edge is not None else tex))
        return Brush(sides)

    def box(self, lo, hi, tex, **other):
        """A box: tex on all sides, except top=, bottom= and faces={(axis, sign): tex}."""
        per = dict(other.get("faces", {}))
        if "top" in other:
            per[(1, 1)] = other["top"]
        if "bottom" in other:
            per[(1, -1)] = other["bottom"]
        sides = []
        for axis in range(3):
            i, j = [k for k in range(3) if k != axis]
            for sign in (-1, 1):
                n = [0, 0, 0]
                n[axis] = sign
                t = per.get((axis, sign), tex)
                sides.append(self.side(plane_pts(axis, hi[axis] if sign > 0 else lo[axis], (lo[i], lo[j], hi[i], hi[j])), tuple(n), t))
        return Brush(sides)

    # ---- where things go ----

    def layer(self, name):
        if name not in self.layers:
            self.layers[name] = self.f.add_layer(name, locked=name == "Rooms")
        return self.layers[name]

    def put(self, layer, brush):
        self.layer(layer).brushes.append(brush)

    def entity(self, layer, cls, brushes=(), **props):
        e = Entity({"classname": cls}, list(brushes))
        for k, v in props.items():
            if v is not None:
                e.props[k.strip("_") if k != "_color" else k] = v if isinstance(v, str) else num(v)
        e.props["_tb_layer"] = self.layer(layer).get("_tb_id")
        self.f.entities.append(e)
        return e

    def name(self, what):
        self.names += 1
        return f"{what}{self.names}"


def at(p):
    return text(to_tb(p))


def angle(facing):
    return num((facing + 90) % 360)


# ---- the rooms' walls and floors ---------------------------------------------------------

class Wall:
    """One rectangle of a room's wall, floor or ceiling that still needs a piece behind it."""

    def __init__(self, f):
        self.axis = max(range(3), key=lambda k: abs(f.normal[k]))
        self.sign = 1 if f.normal[self.axis] > 0 else -1
        i, j = [k for k in range(3) if k != self.axis]
        self.coord, self.tex, self.room = f.pts[0][self.axis], f.tex, f.room
        self.rest = [(min(p[i] for p in f.pts), min(p[j] for p in f.pts), max(p[i] for p in f.pts), max(p[j] for p in f.pts))]


def layer_of(r):
    return r.layer or r.name


def shells(w, m):
    walls, pairs = [], []
    for r in m.rooms:
        kept, r.solids = r.solids, [s for s in r.solids if not (s[0] == "pit" and not s[1].get("die", True))]
        walls += [Wall(f) for f in m._room_faces(r)]       # floor patches lie on the floor here, not in it
        r.solids = kept
    for op in m.openings:                                  # a doorway's floor, through the wall
        level = max(op.a.lo[1], op.b.lo[1]) + 1            # (a window's sill is its wall piece's top)
        walls += [Wall(f) for f in m._tunnel_faces(op) if f.kind == "floor" and op.axis != 1 and f.pts[0][1] <= level]
    for a in walls:                                        # facing up, north or east...
        for b in walls:                                    # ...and the wall at its back
            gap = a.coord - b.coord
            if a.sign < 0 or b.sign > 0 or a.axis != b.axis or not 0 <= gap <= MAX_WALL or a.room is b.room or a.tex is None or b.tex is None:
                continue
            for ra in a.rest:
                for rb in b.rest:
                    r = (max(ra[0], rb[0]), max(ra[1], rb[1]), min(ra[2], rb[2]), min(ra[3], rb[3]))
                    if r[0] >= r[2] or r[1] >= r[3]:
                        continue
                    lo_c, hi_c = b.coord, a.coord
                    if gap == 0 and a.axis == 1:
                        lo_c -= SLAB
                    elif gap == 0:
                        lo_c, hi_c = lo_c - SHELL / 2, hi_c + SHELL / 2
                    i, j = [k for k in range(3) if k != a.axis]
                    lo, hi = [0, 0, 0], [0, 0, 0]
                    lo[a.axis], hi[a.axis], lo[i], lo[j], hi[i], hi[j] = lo_c, hi_c, *r
                    inner = b.room if layer_of(a.room) == "outside" else a.room
                    rim = b.tex if a.axis == 1 else b.room.wall_tex
                    faces = {(1, 1): inner.floor_tex, (a.axis, 1): a.tex, (a.axis, -1): b.tex}
                    pairs.append((layer_of(inner), w.box(lo, hi, rim, faces=faces)))
                    a.rest = [q for x in a.rest for q in subtract(x, [r])]
                    b.rest = [q for x in b.rest for q in subtract(x, [r])]
    # Where two pieces lie in one place, the later one is drawn. So first the ceilings' shells
    # (they stick 20 cm up into the foot of the wall above), then the pairs, then the rest.
    alone = {True: [], False: []}
    for a in walls:
        for r in a.rest:
            n = [0, 0, 0]
            n[a.axis] = a.sign
            pts = plane_pts(a.axis, a.coord, r)
            if a.tex is None:
                piece = "barriers", w.prism(pts, SHELL, tuple(n), "barrier", "barrier")
            else:
                piece = layer_of(a.room), w.prism(pts, SHELL, tuple(n), a.tex, edge=a.room.wall_tex)
            alone[a.axis == 1 and a.sign < 0].append(piece)
    for layer, piece in alone[True] + pairs + alone[False]:
        w.put(layer, piece)


# ---- the solids ------------------------------------------------------------------------------

def detail(w, layer, brush):
    w.entity(layer, "pd_detail", [brush])


def solid(w, layer, kind, a):
    """A block, a slab or a ramp, as one piece (stairs: one per step, and the ramp over them)."""
    if kind == "block":
        b = w.box(a["lo"], a["hi"], a["tex"], top=a.get("top", a["tex"]))
        if a.get("collide", True):
            w.put(layer, b)
        else:
            detail(w, layer, b)
        if a.get("die"):
            (x0, _, z0), (x1, y, z1) = a["lo"], a["hi"]
            w.entity(layer, "pd_deadly", [w.box((x0, y - 10, z0), (x1, y + 10, z1), "zone")])
    elif kind == "slab":
        w.put(layer, w.prism([(x, a["y"], z) for x, z in a["pts"]], a["thick"], (0, 1, 0), a.get("top", a["tex"]), a["tex"], a["tex"]))


def ramp(w, layer, m, r, a):
    faces = m._ramp_faces(r, **a)
    slope = next(f for f in faces if f.collide == "floor")
    low, high = min(p[1] for p in slope.pts), max(p[1] for p in slope.pts)
    if a["thick"]:
        # a slab hanging between two ledges: the slope, and the same moved down
        base = [(p[0], p[1] - a["thick"], p[2]) for p in slope.pts]
        sides = [w.side(slope.pts, slope.normal, a["top"]), w.side(base, tuple(-c for c in slope.normal), a["tex"])]
        mid = [sum(p[k] for p in slope.pts + base) / 8 for k in range(3)]
        for i in range(4):
            p, q, u = slope.pts[i], slope.pts[(i + 1) % 4], base[i]
            n = _cross(_sub(q, p), _sub(u, p))
            length = math.sqrt(_dot(n, n))
            n = tuple(c / length * (-1 if _dot(n, _sub(mid, p)) > 0 else 1) for c in n)
            sides.append(w.side([p, q, u], n, a["tex"]))
        w.put(layer, Brush(sides))
        return

    def wedge(tex, top):
        """The solid under the slope: its bottom, its high end and its two sides."""
        lo, hi = a["lo"], a["hi"]
        b = w.box(lo, hi, tex, top=top)
        b.sides = [s for s in b.sides if s is not b.sides[3]]          # the box's top (axis 1, +) goes...
        axis, sign = (0 if a["up"][1] == "x" else 2), (1 if a["up"][0] == "+" else -1)
        drop = axis * 2 + (0 if sign > 0 else 1)                       # ...and the side at the low end
        b.sides = [s for k, s in enumerate(b.sides) if k != (drop if drop < 3 else drop - 1)]
        b.sides.append(w.side(slope.pts, slope.normal, top))
        return b
    if not a["stairs"]:
        w.put(layer, wedge(a["tex"], a["top"]))
        return
    for f in (f for f in faces if f.kind == "tread"):
        xs, zs, y = [p[0] for p in f.pts], [p[2] for p in f.pts], f.pts[0][1]
        w.put(layer, w.box((min(xs), low, min(zs)), (max(xs), y, max(zs)), a["tex"], top=a["top"]))
    w.put(layer, wedge("ramp", "ramp"))


def placed(w, m):
    """Blocks that run through several rooms, written whole. Before the rooms' own walls and
    floors: where a pillar's top is level with a floor, the later piece (the floor) is drawn."""
    for kind, a, layer, _ in m.placed:
        mid = [(a["lo"][k] + a["hi"][k]) / 2 for k in range(3)] if kind == "block" else None
        r = mid and next((r for r in m.rooms if all(r.lo[k] <= mid[k] <= r.hi[k] for k in range(3))), None)
        solid(w, layer or (layer_of(r) if r else "outside"), kind,
              dict(a, tex=a.get("tex") or (r or m.rooms[0]).wall_tex, top=a.get("top") or a.get("tex") or (r or m.rooms[0]).floor_tex))


def room_solids(w, m):
    for r in m.rooms:
        layer = layer_of(r)
        for kind, a in r.solids:
            if a.get("placed"):
                continue                                   # written whole, above
            if kind in ("block", "slab"):
                solid(w, layer, kind, a)
            elif kind == "ramp":
                ramp(w, layer, m, r, a)
            elif kind == "pit":
                (x0, y, z0), (x1, _, z1) = a["lo"], a["hi"]
                if a.get("die", True):
                    w.entity(layer, "pd_deadly", [w.box((x0, y - 10, z0), (x1, y + 10, z1), "zone")])
                    w.put(layer, w.box((x0, y - SHELL, z0), (x1, y, z1), a["tex"]))
                else:                                      # a patch: 1 TrenchBroom unit high
                    detail(w, layer, w.box((x0, y, z0), (x1, y + UNIT, z1), a["tex"]))
            elif kind == "overlay":
                f = m._overlay_faces(r, **a)[0]
                raised = [tuple(p[k] + f.normal[k] * 1 for k in range(3)) for p in f.pts]
                detail(w, layer, w.prism(raised, 1, f.normal, f.tex, edge="skip", texmap=f.texmap))
            elif kind == "ladder":
                f = m._ladder_faces(r, **a)[0]
                (ua, us), (va, vs) = uv_axes(f.normal)
                dens, o = f.uv
                texmap = [tuple(k * dens if c == q else 0.0 for c in range(3)) + (-o[q] * k * dens,) for q, k in ((ua, us), (va, vs))]
                mid = [(a["lo"][0] + a["hi"][0]) / 2, a["lo"][1], (a["lo"][2] + a["hi"][2]) / 2]
                bots = {"down": "down", True: "1", False: "0"}[a["bots"]]
                w.entity(layer, "pd_ladder", [w.prism(f.pts, 4, f.normal, f.tex, texmap=texmap, edge="skip")],
                         face=SIDES[(a["axis"], a["sign"])], bots=bots, top=at(_sub(a["top"], mid)))


# ---- rooms, mechanics, lights... ---------------------------------------------------------------

def entities(w, m):
    for r in m.rooms:
        w.entity("Rooms", "pd_room", [w.box(r.lo, r.hi, "room")], name=r.name, ambient=text(r.ambient), lit=r.lit,
                 floortype=r.floortype, sky="1" if r.ceiling_tex is None else None)
        for L in r.lights:
            w.entity(layer_of(r), "pd_light", origin=at(L.pos), _color=text(L.colour), radius=L.radius)
    for kind, d in m.objects:
        layer = d.get("layer") or "doors and glass"
        if kind in ("glass_pane", "glass_flat"):
            lo, hi = [min(a, b) for a, b in zip(d["lo"], d["hi"])], [max(a, b) for a, b in zip(d["lo"], d["hi"])]
            thin = next(k for k in (1, 0, 2) if lo[k] == hi[k])
            lo[thin] -= 5
            hi[thin] += 0 if thin == 1 else 5
            w.entity(layer, "pd_glass", [w.box(lo, hi, "glass")], skylight="1" if kind == "glass_flat" else None,
                     walkable=None if kind == "glass_flat" or d["walkable"] or not d["flat"] else "0",
                     unbreakable="1" if d.get("unbreakable") else None)
        elif kind == "glass_strip":
            pts = [(x, d["y"], z) for x, z in m.strip_corners(d["centre"], d["length"], d["width"], d["dir"])]
            w.entity(layer, "pd_glass", [w.prism(pts, 5, (0, 1, 0), "glass", "glass", "glass")],
                     walkable=None if d["walkable"] else "0", unbreakable="1" if d["unbreakable"] else None)
        else:                                              # in an opening: across its tunnel's middle
            op = d["opening"]
            i, j = [k for k in range(3) if k != op.axis]
            lo, hi = [0, 0, 0], [0, 0, 0]
            lo[op.axis], hi[op.axis] = (op.near + op.coord) / 2 - 5, (op.near + op.coord) / 2 + 5
            lo[i], lo[j], hi[i], hi[j] = op.rect
            cls = {"glass": "pd_glass", "laser": "pd_laser"}.get(kind, "pd_door")
            w.entity(layer, cls, [w.box(lo, hi, "glass" if cls == "pd_glass" else "door")],
                     kind="a52" if kind == "door_a52" else "rusty" if d.get("rusty") else None,
                     automatic="0" if d.get("automatic") is False and not d.get("rusty") else None,
                     beams=d.get("beams"), unbreakable="1" if d.get("unbreakable") else None)
    for L in m.lifts:
        (x, y, z), stops = L["stops"][0], " ".join(num(s[1] / UNIT) for s in L["stops"])
        if len({(s[0], s[2]) for s in L["stops"]}) > 1:
            print("a shuttle (a platform that moves sideways) can't be written yet: left out")
        elif L.get("kind") == "elevator":
            hx, hz = (CAB_HALF_ALONG, CAB_HALF_ACROSS) if L["axis"] == 0 else (CAB_HALF_ACROSS, CAB_HALF_ALONG)
            w.entity("lifts", "pd_lift", [w.box((x - hx, y, z - hz), (x + hx, y + CAB_HEIGHT, z + hz), "zone")], kind="elevator",
                     stops=stops, axis="east-west" if L["axis"] == 0 else "north-south",
                     sides=" ".join("+" if s > 0 else "-" for s in L["sides"]), speed=L["speed"], wait=L["wait"])
        else:
            hx, hz = L.get("half", (LIFT_HALF_X, LIFT_HALF_Z))
            waits = "|".join(";".join(f"{num(-dx / UNIT)} {num(dz / UNIT)}" for dx, dz in (o if isinstance(o[0], (tuple, list)) else [o]))
                             for o in L["waits"])
            w.entity("lifts", "pd_lift", [w.box((x - hx, y - 10, z - hz), (x + hx, y, z + hz), "zone")], stops=stops, waits=waits)

    def pair(cls, dest, a, b, what, facing=None, **props):
        name = w.name(what)
        w.entity("ways", cls, origin=at(a), target=name, **props)
        w.entity("ways", dest, origin=at(b), targetname=name, angle=None if facing is None else angle(facing))
    for t in m.teleports:
        pair("pd_teleport", "pd_teleport_dest", t["pos"], t["dest"], "teleport", t["facing"], radius=t["radius"])
    for j in m.jumps:
        pair("pd_jumppad", "pd_jump_dest", j["pos"], j["target"], "jump", apex=j["apex"], radius=j["radius"])
    for d in m.drops:
        if not d.get("ladder"):
            pair("pd_drop", "pd_drop_dest", d["frm"], d["to"], "drop")
    for z in m.zones:
        w.entity("ways", "pd_zone", [w.box(z["lo"], z["hi"], "zone")], kind=z["kind"], factor=z["factor"])
    for p, facing in m.spawns:
        w.entity("spawns and weapons", "pd_spawn", origin=at(p), angle=angle(facing))
    for p, crate in m.weapons:
        c = "none" if crate is None else f"{num(-(crate[0] - p[0]) / UNIT)} {num((crate[2] - p[2]) / UNIT)}"
        w.entity("spawns and weapons", "pd_weapon", origin=at(p), crate=None if c == "-28 0" else c)
    if m.bake:
        b = m.bake
        w.entity("spawns and weapons", "pd_sun", origin=at((0, m.rooms[0].hi[1] + 300, 0)), direction=b.sun and text((-b.sun[0], b.sun[2], b.sun[1])),
                 _color=text(b.sun_colour), strength=b.sun_strength, shadow_keep=b.shadow_keep, corners=b.ao, corner_size=b.ao_dist,
                 ambient=b.ambient_gain)


def convert(m):
    w = Writer(m)
    w.f.world.props.update({"pd_name": m.name, "pd_cell": num(m.cell)})
    if m.sky:
        w.f.world.props["pd_sky"] = m.sky
    w.layer("Rooms")
    placed(w, m)
    shells(w, m)
    room_solids(w, m)
    entities(w, m)
    return w.f


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    src = args[0] if os.path.exists(args[0]) else os.path.join(HERE, "maps", args[0] + ".py")
    out = args[1] if len(args) > 1 else os.path.splitext(src)[0] + ".map"
    if os.path.exists(out) and "--again" not in sys.argv:
        raise SystemExit(f"{out} is already there (--again overwrites it, and what was changed in it)")
    f = convert(load_source(src))
    f.save(out)
    print(f"{out}: {sum(len(e.brushes) for e in f.entities)} pieces, {len(f.entities)} entities, {len(f.layer_names())} layers")


if __name__ == "__main__":
    main()
