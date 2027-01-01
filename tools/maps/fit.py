"""Fit the textures of a .map to its walls, at the sizes Rare used.

  python tools\\maps\\fit.py tower             changes maps/tower.map (TrenchBroom: File > Reload)
  python tools\\maps\\fit.py tower --dry       only says what it would do

A wall looks built, not wallpapered, when its picture starts and ends with it: a whole number
of panels from corner to corner and from floor to ceiling. For each wall (floor, crate side...)
this picks that number, so that a panel comes out as large as Rare usually drew that texture
(data/texrules.json); a wall too small for one panel gets a piece of it, at the smallest size Rare used.

Sides that somebody aligned by hand stay as they are. Which are those? Every side whose
texture is neither as the editor puts it on a new piece, nor as this tool left it (it
remembers that in <map>.fitted.json). To have a side fitted again: reset it in
TrenchBroom (Face tab, "Reset").
"""
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import texrules  # noqa: E402
from pdmap import brushes  # noqa: E402
from pdmap.build import mirrored, uv_axes  # noqa: E402
from pdmap.brushes import dot, unit, cross, sub  # noqa: E402
from pdmap.mapfile import UNIT  # noqa: E402
from pdmap.mapsource import MapFromFile  # noqa: E402

SLACK = 1.05         # a panel may be this much over or under Rare's usual range
LITTLE = 5           # m2: a texture Rare hardly used says little about its size
NEW = 0.125          # the scale the editor gives a new piece (trenchbroom/install.py)


def mapping(side):
    """A side's texture placement, as something to compare and remember. (5 digits first:
    what the file keeps.)"""
    return " ".join([side.tex] + [f"{round(c, 5) + 0.0:.3f}" for c in (*side.u, *side.v, side.sx, side.sy)])


def untouched(side, normal, density, texels, png):
    """Is it as the editor (or to_map.py) put it: along the world's axes, from its middle?"""
    (ua, _), (va, _) = uv_axes(normal)
    along = lambda axis, k: abs((-axis[0], axis[2], axis[1])[k]) > 0.999        # a TrenchBroom axis, in ours
    flat = (ua, 2 - ua) if ua != 1 and abs(abs(normal[0]) - abs(normal[2])) < 0.01 else (ua,)    # at 45 degrees either will do
    if abs(side.u[3]) > 0.01 or abs(side.v[3]) > 0.01 or not any(along(side.u, k) for k in flat) or not along(side.v, va):
        return False
    script = [t / (p * UNIT * density) for t, p in zip(texels, png)]
    return any(abs(side.sx - a) < 1e-4 and abs(side.sy - b) < 1e-4 for a, b in (script, (NEW, NEW)))


class Patch:
    """Sides that make one surface: in one plane, with one texture, touching."""

    def __init__(self, normal, tex):
        self.normal, self.tex, self.sides, self.polys = normal, tex, [], []

    def frame(self):
        """The directions the picture's width and height follow. Upright on walls. On floors along
        the world's axes, or for a turned piece along its longest edge."""
        n = self.normal
        (ua, _), _ = uv_axes(n)
        if abs(n[1]) < 0.7:
            u = unit(cross((0.0, 1.0, 0.0), n))
            u = u if u[ua] > 0 else tuple(-c for c in u)
        else:
            edges = [(p[(i + 1) % len(p)][0] - p[i][0], p[(i + 1) % len(p)][2] - p[i][2]) for p in self.polys for i in range(len(p))]
            dx, dz = max(edges, key=lambda e: math.hypot(*e))
            if abs(dx) < abs(dz):
                dx, dz = dz, -dx
            s = math.copysign(1.0, dx)
            u = unit(sub((s * dx, 0.0, s * dz), tuple(c * dot((s * dx, 0.0, s * dz), n) for c in n)))
        v = cross(u, n)
        if (v[2] if abs(n[1]) >= 0.7 else -v[1]) < 0:
            v = tuple(-c for c in v)
        return u, v


def patches(m):
    """The map's visible surfaces, by patch."""
    found = {}
    for poly, n, s, side, room in brushes.visible(m.solids, brushes.spaces(m.rooms)):
        tex = m._number(s.sides[side].tex)
        if tex is None or s.role in ("barrier", "ramp"):
            continue
        found.setdefault((id(s), side), (s.sides[side], n, tex, s, []))[4].append(poly)
    planes = {}
    for side, n, tex, s, polys in found.values():
        key = (*(round(c, 3) + 0.0 for c in n), round(dot(n, polys[0][0])), tex)
        planes.setdefault(key, []).append((side, s, polys, [min(p[k] for q in polys for p in q) - 0.6 for k in range(3)],
                                           [max(p[k] for q in polys for p in q) + 0.6 for k in range(3)]))
    out = []
    for key, todo in planes.items():
        while todo:
            group, grow = [], [todo.pop()]
            while grow:
                a = grow.pop()
                group.append(a)
                near = [b for b in todo if all(a[3][k] <= b[4][k] and b[3][k] <= a[4][k] for k in range(3))]
                todo = [b for b in todo if b not in near]
                grow += near
            p = Patch(key[:3], key[4])
            for side, s, polys, _, _ in group:
                p.sides.append((side, s))
                p.polys += polys
            out.append(p)
    return out


def panels(length, low, usual, high):
    """The size of one repeat for a wall of this length, and whether it ends with the wall:
    whole repeats if they come out at a size Rare used, else half ones, else just a piece."""
    for part in (1, 2):
        count = [n for n in range(max(1, math.floor(length * part / (high * SLACK))), math.ceil(length * part / (low / SLACK)) + 1)
                 if low / SLACK <= length * part / n <= high * SLACK]
        if count:
            return length * part / min(count, key=lambda n: abs(math.log(length * part / n / usual))), True
    return low, False                                      # too small for a panel: a sharp piece of one


def fit(path, dry=False):
    m = MapFromFile(path)
    rules = texrules.load()
    store = os.path.splitext(path)[0] + ".fitted.json"
    ours = set(json.load(open(store, encoding="utf-8"))) if os.path.exists(store) else set()
    done, hand, unknown, whole = set(), 0, set(), [0.0, 0.0]
    for p in patches(m):
        texels, png = m._texels(p.tex), m._png.get(p.tex) or m._texels(p.tex)
        free = [(side, s) for side, s in p.sides
                if mapping(side) in ours or untouched(side, p.normal, m.density, texels, png)]
        hand += len(p.sides) - len(free)
        rule = rules.get(p.tex)
        if not rule or not rule["s"] or not rule["t"] or rule["m2"] < LITTLE:
            unknown.add(p.tex)
            continue
        if len(free) < len(p.sides):
            continue                                       # somebody is working on this wall
        # a picture that was turned over (Rare hung some panels upside down) stays that way
        flip = lambda axis, now: tuple(-c for c in axis) if dot((-now[0], now[2], now[1]), axis) < -0.5 else axis
        u, v = p.frame()
        u, v = flip(u, free[0][0].u), flip(v, free[0][0].v)
        rows = []
        for axis, sizes, pixels, twice in zip((u, v), (rule["s"], rule["t"]), png, mirrored(p.tex, m._mats)):
            at = [dot(axis, q) for poly in p.polys for q in poly]
            size, ends = panels(max(at) - min(at), *sizes)
            # from the left; on walls from the bottom, where the eye looks for the seam
            start = max(at) if axis is v and v[1] < -0.3 else min(at)
            tb = (-axis[0], axis[2], axis[1])
            offset = (-start / size * pixels) % (pixels * (2 if twice else 1))
            rows.append(((*tb, offset), size / (UNIT * pixels), ends))
        a = sum(brushes.area(q) for q in p.polys) / 1e4
        whole[0] += a
        whole[1] += a if rows[0][2] and rows[1][2] else 0
        for side, s in free:
            side.u, side.sx, side.v, side.sy, side.rot = rows[0][0], rows[0][1], rows[1][0], rows[1][1], 0.0
            s.brush.changed()
            done.add(mapping(side))
    print(f"{sum(whole[:1]):.0f} m2 fitted to Rare's sizes: {100 * whole[1] / max(whole[0], 1):.0f}% of it in whole panels")
    print(f"{hand} sides aligned by hand left alone" + (f"; no rule for {', '.join(f'{t:04X}' for t in sorted(unknown))}" if unknown else ""))
    if not dry:
        m.file.save(path)
        with open(store, "w", encoding="utf-8", newline="\n") as f:
            json.dump(sorted(done), f, indent=0)
    return m


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    fit(args[0] if os.path.exists(args[0]) else os.path.join(HERE, "maps", args[0] + ".map"), "--dry" in sys.argv)
