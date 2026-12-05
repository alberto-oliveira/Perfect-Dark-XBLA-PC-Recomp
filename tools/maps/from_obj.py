"""from_obj.py <mockup.obj> [out.py] [--name "Map Name"]: a starter map script from a
Blender mockup.

The mockup follows tools/maps/BLENDER.md: axis-aligned boxes in metres, each object
named for what it is ("room:hall", "door:a52", "spawn:face=n" ...), materials named
for how they look. Exported as OBJ with Blender's defaults (Forward -Z, Up Y),
"Objects as OBJ Objects" and "Write materials" on, normals and UVs off.

The output is a pdmap map script (like tools/maps/maps/hello.py) that builds as it
is, with placeholder textures; it is a starting point to refine by hand, not a
finished map. Everything it could not place is listed at the end of the run and as
TODO comments in the script.

Axes: Blender (x east, y north, z up), metres -> game units (1 m = 100), game y up,
game +z = Blender north, game -x = Blender east. In the game, facing north, +x is on
your left (pdmap/preview.py), so the map looks as it does in Blender's top view, not
mirrored. Compass letters in names (n, e, s, w) are as seen in Blender's top view.
"""
import math
import os
import re
import sys

SCALE = 100                     # game units per metre
MAX_WALL = 120                  # pdmap.geom.MAX_WALL: rooms at most this far apart can share a doorway

# compass (Blender's top view) -> the toolkit's axis strings and open-side letters
AXIS = {"n": "+z", "s": "-z", "e": "-x", "w": "+x"}
SIDE = {"n": "n", "s": "s", "e": "w", "w": "e"}
# map degrees for spawns and teleporters: 0 = +z, 90 = +x (= Blender west: in the game,
# facing north, +x is on your left; the test pipe's player theta turns the other way)
FACING = {"n": 0, "w": 90, "s": 180, "e": 270}
COLOURS = {"white": (255, 245, 230), "warm": (255, 236, 205), "cold": (200, 225, 255),
           "red": (255, 60, 45), "green": (90, 255, 120), "blue": (80, 140, 255), "cyan": (60, 200, 255),
           "amber": (255, 165, 60), "violet": (190, 90, 255), "teal": (60, 230, 200)}
# placeholder textures, handed out to the materials in turn (all seen in our maps)
PLACEHOLDERS = [0x723, 0x24F, 0x271, 0x63F, 0x256, 0x89E, 0x11E, 0x2A8, 0x960, 0x71B, 0x715, 0x13E]
FLAGS = {"sky", "nocollide", "stairs", "auto", "manual", "a52", "rusty", "floor", "roof", "wall", "glass",
         "stop", "dest", "target", "wait"}


class Obj:
    def __init__(self, name):
        self.raw = name
        self.name = re.sub(r"\.\d{3}$", "", name)       # Blender's duplicate suffix
        parts = self.name.split(":")
        self.kind = parts[0].strip().lower()
        self.params, self.flags, self.label = {}, set(), None
        for p in parts[1:]:
            p = p.strip()
            if "=" in p:
                k, v = p.split("=", 1)
                self.params[k.strip().lower()] = v.strip()
            elif p.lower() in FLAGS:
                self.flags.add(p.lower())
            elif self.label is None:
                self.label = p
        self.verts, self.material = [], None

    def box(self):
        xs, ys, zs = zip(*self.verts)
        return (min(xs), min(ys), min(zs)), (max(xs), max(ys), max(zs))

    def centre(self):
        lo, hi = self.box()
        return tuple((a + b) / 2 for a, b in zip(lo, hi))

    def foot(self):
        """The centre of its bottom: where a marker stands."""
        (x0, y0, z0), (x1, y1, z1) = self.box()
        return ((x0 + x1) / 2, y0, (z0 + z1) / 2)


def read_obj(path):
    """The objects of an OBJ file, their vertices turned into game units and axes."""
    verts, objs, cur, mat = [], [], None, None
    for line in open(path, encoding="utf-8", errors="replace"):
        t = line.split()
        if not t:
            continue
        if t[0] in ("o", "g") and len(t) > 1:
            cur = Obj(" ".join(t[1:]))
            objs.append(cur)
        elif t[0] == "v":
            ox, oy, oz = (float(v) for v in t[1:4])
            # OBJ (Forward -Z, Up Y) is (bx, bz, -by); the game: (-bx, bz, by)
            verts.append((-ox * SCALE, oy * SCALE, -oz * SCALE))
        elif t[0] == "usemtl":
            mat = t[1] if len(t) > 1 else None
            if cur is not None and cur.material is None:
                cur.material = mat
        elif t[0] == "f" and cur is not None:
            for v in t[1:]:
                i = int(v.split("/")[0])
                cur.verts.append(verts[i - 1] if i > 0 else verts[i])
    return [o for o in objs if o.verts]


def r(v):
    return int(round(v))


def pt(p):
    return "(" + ", ".join(str(r(c)) for c in p) + ")"


def ident(name):
    s = re.sub(r"\W+", "_", name).strip("_").lower() or "room"
    return s if not s[0].isdigit() else "r_" + s


def inside(p, lo, hi, pad=1):
    return all(lo[i] - pad <= p[i] <= hi[i] + pad for i in range(3))


def overlap(alo, ahi, blo, bhi):
    v = 1.0
    for i in range(3):
        d = min(ahi[i], bhi[i]) - max(alo[i], blo[i])
        if d <= 0:
            return 0.0
        v *= d
    return v


def build(objs, name):
    out, todo = [], []
    rooms = [o for o in objs if o.kind == "room"]
    byid = {}
    for o in objs:
        if o.kind != "room" and o.label:
            byid.setdefault((o.kind, o.label), []).append(o)

    def owner(o):
        """The room o stands in: the one holding its centre (else the most overlap)."""
        c = o.centre()
        lo, hi = o.box()
        best = [rm for rm in rooms if inside(c, *rm.box())]
        if best:
            return min(best, key=lambda rm: overlap(*rm.box(), *rm.box()))   # the smallest
        scored = sorted(rooms, key=lambda rm: -overlap(lo, hi, *rm.box()))
        return scored[0] if scored and overlap(lo, hi, *scored[0].box()) > 0 else None

    mats = sorted({o.material or "default" for o in objs})
    tex = {m: PLACEHOLDERS[k % len(PLACEHOLDERS)] for k, m in enumerate(mats)}

    def T(o):
        return f'TEX["{o.material or "default"}"]'

    out.append(f'"""{name}: made from a Blender mockup by tools/maps/from_obj.py.')
    out.append("")
    out.append("A starting point: the textures are placeholders (pick real ones: tools/maps/texture_sheet.py),")
    out.append('the lights are one per room, and the TODO comments list what still needs doing."""')
    out.append("from pdmap.geom import Map")
    out.append("")
    out.append("TEX = {                                         # the mockup's materials: placeholders")
    for m in mats:
        out.append(f'    "{m}": 0x{tex[m]:03X},')
    out.append("}")
    out.append("")
    out.append(f'MAP = Map("{name}")')
    if any("sky" in rm.flags for rm in rooms):
        out.append('MAP.sky = "blue_day"                           # TODO: pick a sky (geom.SKIES)')
    out.append("")

    # ---- rooms
    out.append("# ---- rooms ----")
    names = {}
    for rm in rooms:
        v = ident(rm.label or "room")
        while v in names.values():
            v += "_"
        names[id(rm)] = v
        lo, hi = rm.box()
        sky = "sky" in rm.flags
        args = [f'"{rm.label or v}"', pt(lo), pt(hi), f"floor={T(rm)}", f"wall={T(rm)}",
                f"ceiling={'None' if sky else T(rm)}"]
        if "open" in rm.params:
            args.append(f'open_sides="{"".join(SIDE.get(c, "") for c in rm.params["open"].lower())}"')
        out.append(f"{v} = MAP.room({', '.join(args)})")
        c = rm.centre()
        size = max(hi[0] - lo[0], hi[2] - lo[2])
        out.append(f"{v}.light({pt((c[0], hi[1] - 60, c[2]))}, (255, 245, 230), {r(min(2400, max(800, size * 0.8)))})")
    out.append("")

    def rv(o):
        return names[id(o)]

    # ---- solids in rooms
    out.append("# ---- solids ----")
    for o in objs:
        lo, hi = o.box()
        if o.kind in ("block", "ramp", "light", "ladder"):
            rm = owner(o)
            if rm is None:
                todo.append(f"{o.raw}: in no room")
                continue
            if o.kind == "block":
                extra = ", collide=False" if "nocollide" in o.flags else ""
                out.append(f"{rv(rm)}.block({pt(lo)}, {pt(hi)}, tex={T(o)}{extra})")
            elif o.kind == "ramp":
                up = AXIS.get(o.params.get("up", "").lower())
                if up is None:
                    todo.append(f"{o.raw}: a ramp needs up=n/e/s/w")
                    up = "+z"
                extra = ", stairs=True" if "stairs" in o.flags else ""
                out.append(f'{rv(rm)}.ramp({pt(lo)}, {pt(hi)}, up="{up}", tex={T(o)}{extra})')
            elif o.kind == "light":
                col = o.label or "white"
                if re.fullmatch(r"\d+,\d+,\d+", col):
                    rgb = tuple(int(c) for c in col.split(","))
                else:
                    rgb = COLOURS.get(col.lower(), COLOURS["white"])
                radius = float(o.params.get("r", 6)) * SCALE
                out.append(f"{rv(rm)}.light({pt(o.centre())}, {rgb}, {r(radius)})")
            elif o.kind == "ladder":
                face = o.params.get("face", "").lower()
                if face not in AXIS:
                    todo.append(f"{o.raw}: a ladder needs face=n/e/s/w (the side the climber stands on)")
                    continue
                ax, sign = AXIS[face][1], 1 if AXIS[face][0] == "+" else -1
                k = 0 if ax == "x" else 2
                plane = hi[k] if sign > 0 else lo[k]
                a, b = list(lo), list(hi)
                a[k] = b[k] = plane
                top = list(o.centre())
                top[1] = hi[1]
                top[k] = plane - sign * 80          # stepped off forwards, over the wall's top
                out.append(f'{rv(rm)}.ladder({pt(a)}, {pt(b)}, top={pt(top)}, face="{AXIS[face][0]}{ax}")'
                           f"   # TODO: check the top (the floor the climber steps onto)")

    # ---- openings between rooms
    out.append("")
    out.append("# ---- doorways, windows, lasers ----")
    for o in objs:
        if o.kind not in ("door", "window", "laser"):
            continue
        lo, hi = o.box()
        k = 0 if hi[0] - lo[0] < hi[2] - lo[2] else 2       # the wall's thin axis
        w = 2 if k == 0 else 0
        mid = (lo[k] + hi[k]) / 2
        near = [rm for rm in rooms
                if rm.box()[1][k] <= mid + 1 and mid - rm.box()[1][k] <= MAX_WALL
                and rm.box()[0][w] < hi[w] and rm.box()[1][w] > lo[w]
                and rm.box()[0][1] < hi[1] and rm.box()[1][1] > lo[1]]
        far = [rm for rm in rooms
               if rm.box()[0][k] >= mid - 1 and rm.box()[0][k] - mid <= MAX_WALL
               and rm.box()[0][w] < hi[w] and rm.box()[1][w] > lo[w]
               and rm.box()[0][1] < hi[1] and rm.box()[1][1] > lo[1]]
        if not near or not far:
            todo.append(f"{o.raw}: not between two rooms (rooms must be at most {MAX_WALL / 100} m apart there)")
            continue
        a = max(near, key=lambda rm: rm.box()[1][k])
        b = min(far, key=lambda rm: rm.box()[0][k])
        at, width = (lo[w] + hi[w]) / 2, hi[w] - lo[w]
        bottom, height = lo[1], hi[1] - lo[1]
        geo = f"{rv(a)}, {rv(b)}, {r(at)}, width={r(width)}, height={r(height)}, bottom={r(bottom)}"
        if o.kind == "door":
            kind = ""
            if "a52" in o.flags:
                kind = ", a52=True"
            elif "rusty" in o.flags:
                kind = ", rusty=True"
            elif "manual" in o.flags:
                kind = ", slider=True, auto=False"
            elif "auto" in o.flags:
                kind = ", slider=True"
            out.append(f"MAP.door({geo}{kind})")
        elif o.kind == "window":
            out.append(f"MAP.glass_window({geo})")
        else:
            out.append(f"MAP.laser_gate({geo})")

    # ---- glass panes, lifts, elevators, teleporters, jump pads
    out.append("")
    out.append("# ---- glass, lifts, teleporters, jump pads ----")
    for o in objs:
        lo, hi = o.box()
        if o.kind == "glass":
            if "wall" in o.flags:
                k = 0 if hi[0] - lo[0] < hi[2] - lo[2] else 2
                a, b = list(lo), list(hi)
                a[k] = b[k] = (lo[k] + hi[k]) / 2
                out.append(f"MAP.glass_pane({pt(a)}, {pt(b)})")
            else:
                y = hi[1]
                walk = "" if "roof" not in o.flags else ", walkable=False"
                out.append(f"MAP.glass_pane({pt((lo[0], y, lo[2]))}, {pt((hi[0], y, hi[2]))}{walk})")
        elif o.kind == "lift" and not o.flags & {"stop", "wait"}:
            stops = byid.get(("lift", o.label), [])
            stops = [s for s in stops if "stop" in s.flags]
            if len(stops) != 1:
                todo.append(f"{o.raw}: a lift needs one lift:{o.label}:stop marker (its other stop)")
                continue
            a = (o.centre()[0], hi[1], o.centre()[2])
            b = stops[0].foot()
            size = (r(hi[0] - lo[0]), r(hi[2] - lo[2]))
            out.append(f"MAP.shuttle({pt(a)}, {pt(b)}, size={size}, waits=[(0, -{r(size[1] / 2 + 100)}), "
                       f"(0, -{r(size[1] / 2 + 100)})])   # TODO: where the bots wait at each stop (dx, dz)")
        elif o.kind == "elevator":
            c = o.centre()
            stack = sorted([rm for rm in rooms if rm.box()[0][0] <= c[0] <= rm.box()[1][0]
                            and rm.box()[0][2] <= c[2] <= rm.box()[1][2]
                            and rm.box()[0][1] < hi[1] and rm.box()[1][1] > lo[1]], key=lambda rm: rm.box()[0][1])
            doors = o.params.get("doors", "n").lower()
            ax = AXIS.get(doors, "+z")
            if len(stack) < 2:
                todo.append(f"{o.raw}: an elevator's box must reach through 2 to 4 rooms stacked up")
                continue
            sides = [ax[0]] * len(stack)
            out.append(f"MAP.elevator([{', '.join(rv(rm) for rm in stack)}], {r(c[0])}, {r(c[2])}, "
                       f'sides={sides}, axis="{ax[1]}")')
        elif o.kind == "teleport" and not o.flags & {"dest"}:
            dest = [d for d in byid.get(("teleport", o.label), []) if "dest" in d.flags]
            rm = owner(o)
            if len(dest) != 1 or rm is None:
                todo.append(f"{o.raw}: a teleporter needs one teleport:{o.label}:dest marker, and to be in a room")
                continue
            face = FACING.get(dest[0].params.get("face", "n").lower(), 0)
            out.append(f"{rv(rm)}.teleporter({pt(o.foot())}, {pt(dest[0].foot())}, facing={face})")
        elif o.kind == "jumppad" and not o.flags & {"target"}:
            tgt = [d for d in byid.get(("jumppad", o.label), []) if "target" in d.flags]
            rm = owner(o)
            if len(tgt) != 1 or rm is None:
                todo.append(f"{o.raw}: a jump pad needs one jumppad:{o.label}:target marker, and to be in a room")
                continue
            apex = r(float(o.params.get("apex", 2.5)) * SCALE)
            out.append(f"{rv(rm)}.jump_pad({pt(o.foot())}, {pt(tgt[0].foot())}, apex={apex})")

    # ---- spawns and weapons
    out.append("")
    out.append("# ---- spawns and weapons ----")
    for o in objs:
        if o.kind == "spawn":
            face = FACING.get(o.params.get("face", "n").lower(), 0)
            out.append(f"MAP.spawn({pt(o.foot())}, {face})")
        elif o.kind == "weapon":
            out.append(f"MAP.weapon({pt(o.foot())})")

    known = {"room", "block", "ramp", "light", "ladder", "door", "window", "laser", "glass", "lift",
             "elevator", "teleport", "jumppad", "spawn", "weapon", "note"}
    for o in objs:
        if o.kind not in known:
            todo.append(f"{o.raw}: not a known kind (left out)")
    spawns = sum(1 for o in objs if o.kind == "spawn")
    if spawns < 4:
        todo.append(f"only {spawns} spawn(s): a match wants 8 to 12")
    if todo:
        out.append("")
        out.append("# ---- TODO (from_obj.py) ----")
        out.extend("# " + t for t in todo)
    return "\n".join(out) + "\n", todo, len(rooms)


def main(argv):
    args = [a for a in argv if not a.startswith("--")]
    name = None
    if "--name" in argv:
        name = argv[argv.index("--name") + 1]
        args.remove(name)
    if not args:
        print(__doc__)
        return 1
    src = args[0]
    base = os.path.splitext(os.path.basename(src))[0]
    dst = args[1] if len(args) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "maps",
                                                     base + ".py")
    objs = read_obj(src)
    text, todo, nrooms = build(objs, name or base.replace("_", " ").title())
    with open(dst, "w", encoding="utf-8") as f:
        f.write(text)
    print(f"{len(objs)} objects, {nrooms} rooms -> {dst}")
    for t in todo:
        print("TODO:", t)
    print(f"next: python -I tools/maps/export.py {dst}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
