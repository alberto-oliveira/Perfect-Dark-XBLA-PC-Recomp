"""TrenchBroom map files (Valve 220 format): read, change, write.

Writing gives back the file as it was, except for the brushes and entities that were
changed: the user's own work in the editor is never rewritten.

Two coordinate systems. TrenchBroom is z-up and looks best on a grid of whole numbers:
  game (x, y, z) in cm  ->  TrenchBroom (-x, z, y) / 2.5
so 1 TrenchBroom unit is 2.5 cm, our 20 and 40 cm steps lie on its grids of 8 and 16, and
north (+z) is up in its top view. It is a turn, not a mirror image.
"""
import re

UNIT = 2.5           # cm per TrenchBroom unit


def to_game(p):
    return (-p[0] * UNIT, p[2] * UNIT, p[1] * UNIT)


def to_tb(p):
    return (-p[0] / UNIT, p[2] / UNIT, p[1] / UNIT)


def dir_to_game(v):
    """A direction (no scale)."""
    return (-v[0], v[2], v[1])


def num(x):
    """A number as TrenchBroom writes it: no trailing zeros."""
    x = round(float(x), 5)
    return str(int(x)) if x == int(x) else repr(x)


def text(p):
    return " ".join(num(c) for c in p)


def numbers(s, default=()):
    """"1 2 3" -> (1.0, 2.0, 3.0)."""
    return tuple(float(c) for c in s.replace(",", " ").split()) if s else tuple(default)


# ---- one side of a brush --------------------------------------------------------------

_N = r"(-?[\d.]+(?:e-?\d+)?)"
_SIDE = re.compile(r"\( {0} {0} {0} \) \( {0} {0} {0} \) \( {0} {0} {0} \) (\S+) "
                   r"\[ {0} {0} {0} {0} \] \[ {0} {0} {0} {0} \] {0} {0} {0}".format(_N))


class Side:
    """pts: 3 points on the plane, clockwise seen from outside. u, v: the texture's axes and
    offsets (x, y, z, offset); rot is only for the editor's display; sx, sy: units per pixel."""
    __slots__ = ("pts", "tex", "u", "v", "rot", "sx", "sy")

    def __init__(self, pts, tex, u, v, rot=0.0, sx=1.0, sy=1.0):
        self.pts, self.tex, self.u, self.v, self.rot, self.sx, self.sy = pts, tex, u, v, rot, sx, sy

    @classmethod
    def parse(cls, line):
        m = _SIDE.match(line)
        if not m:
            raise ValueError(f"not a Valve 220 brush side: {line[:120]}")
        g = m.groups()
        f = [float(c) for c in g[:9] + g[10:]]
        return cls([tuple(f[0:3]), tuple(f[3:6]), tuple(f[6:9])], g[9], tuple(f[9:13]), tuple(f[13:17]), *f[17:20])

    def line(self):
        return (" ".join(f"( {text(p)} )" for p in self.pts) + f" {self.tex} [ {text(self.u)} ] [ {text(self.v)} ] "
                f"{num(self.rot)} {num(self.sx)} {num(self.sy)}")


class Brush:
    def __init__(self, sides, raw=None):
        self.sides = sides
        self.raw = raw              # its lines in the file, until it is changed

    def changed(self):
        self.raw = None

    def lines(self):
        return self.raw or ["{"] + [s.line() for s in self.sides] + ["}"]


class Entity:
    def __init__(self, props, brushes=None):
        self.props, self.brushes = props, brushes or []

    @property
    def cls(self):
        return self.props.get("classname", "")

    def get(self, key, default=""):
        return self.props.get(key, default)

    def num(self, key, default=0.0):
        try:
            return float(self.props[key])
        except (KeyError, ValueError):
            return default

    def origin(self):
        """Its place, in game units."""
        return to_game(numbers(self.props.get("origin", "0 0 0")))


class MapFile:
    def __init__(self, entities=None):
        self.entities = entities if entities is not None else [Entity({"classname": "worldspawn", "mapversion": "220"})]

    @classmethod
    def load(cls, path):
        ents, props, brushes, sides, raw, depth = [], {}, [], [], [], 0
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith("//"):
                    continue
                if line == "{":
                    depth += 1
                    if depth == 1:
                        props, brushes = {}, []
                    else:
                        sides, raw = [], ["{"]
                elif line == "}":
                    if depth == 2:
                        brushes.append(Brush(sides, raw + ["}"]))
                    else:
                        ents.append(Entity(props, brushes))
                    depth -= 1
                elif line.startswith('"'):
                    k, v = re.match(r'"((?:[^"\\]|\\.)*)"\s+"((?:[^"\\]|\\.)*)"', line).groups()
                    props[k] = v
                elif line.startswith("("):
                    sides.append(Side.parse(line))
                    raw.append(line)
                else:
                    raise ValueError(f"{path}: can't read {line[:80]}")
        if depth:
            raise ValueError(f"{path}: ends in the middle of an entity (still being written?)")
        return cls(ents)

    def save(self, path):
        out = ["// Game: Perfect Dark", "// Format: Valve"]
        for i, e in enumerate(self.entities):
            out += [f"// entity {i}", "{"] + [f'"{k}" "{v}"' for k, v in e.props.items()]
            for j, b in enumerate(e.brushes):
                out += [f"// brush {j}"] + b.lines()
            out.append("}")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(out) + "\n")

    # ---- layers: how a map is kept tidy in the editor (one per room, mostly) ----

    @property
    def world(self):
        return self.entities[0]

    def layer_names(self):
        return {e.get("_tb_id"): e.get("_tb_name") for e in self.entities if e.get("_tb_type") == "_tb_layer"}

    def layer_of(self, e):
        """The name of the layer an entity is in (through its groups, if it is in one)."""
        names, groups = self.layer_names(), {g.get("_tb_id"): g for g in self.entities if g.get("_tb_type") == "_tb_group"}
        for _ in range(20):
            if e.get("_tb_type") == "_tb_layer":
                return e.get("_tb_name")
            if e.get("_tb_layer"):
                return names.get(e.get("_tb_layer"), "")
            if e.get("_tb_group") not in groups:
                break
            e = groups[e.get("_tb_group")]
        return "Default Layer"

    def add_layer(self, name, locked=False):
        """A new layer; returns its entity (brushes put in it are ordinary pieces). A locked
        one is also hidden, until its eye is clicked in the editor's layer list."""
        ids = [int(e.get("_tb_id")) for e in self.entities if e.get("_tb_id").isdigit()]
        order = sum(e.get("_tb_type") == "_tb_layer" for e in self.entities)
        e = Entity({"classname": "func_group", "_tb_type": "_tb_layer", "_tb_name": name, "_tb_id": str(max(ids, default=0) + 1),
                    "_tb_layer_sort_index": str(order)})
        if locked:
            e.props["_tb_layer_locked"] = e.props["_tb_layer_hidden"] = "1"
        self.entities.append(e)
        return e
