"""The Tower after the user's first notes: run ONCE on maps/tower.map, 2027-01-01.

Like tower_dress.py, an example of changing a .map by code. The routes, the heights and where
things lie stay; the shapes change, because the stage looked built from boxes:
  #1 towers     tan relief, cut corners, a moulding at every storey, a flared foot, a cap
  #2 obelisk    a needle pointed at both ends, as over Rare's Skedar arena, and four claws
  #3 corners    halls and arenas lose theirs; balconies are shaped to meet the diagonal
                bridges square on, and rest on brackets
  #5 Hall 2     calm steel plates outside, with framed windows
  #6 pillars    dark carved shafts like their feet on the upper floors, all with cut corners (Hall 1
                is dim: its pillars stay tan)
  #7 bridges    beams under the edges, pointed posts and a low rail that hangs between them.
                The rails are only drawn: you walk (and fall) through them, as before
"""
import math
import os
import sys
from itertools import combinations

from tower_dress import Dress, HERE, TAN, PANEL, DARK, FOOT, PILASTER, turn_over
from pdmap.brushes import cross, dot, sub, unit
from pdmap.mapfile import Brush

CARVED, SLAB, STONE = 0x28D, 0x2DA, 0x0A5                 # dark relief, tan slabs, the towers' floors
STEEL, STEEL_BAND, STEEL_IN, PLATE, STEEL_FLOOR = 0x733, 0x734, 0x11E, 0x719, 0x89E
R2 = math.sqrt(2)
WALL = 40

# The halls and the arenas on them: half width inside, floor, roof, and how far their corners
# are cut, as the line |x| + |z| = K along the outside. One corner of Halls 1 and 2 holds the
# stairs' foot: cut less there.
HALLS = {
    "hall1": dict(w=1600, y0=1200, y1=1800, cut=2880, stairs=((-1, 1), 3120)),
    "hall2": dict(w=1200, y0=2400, y1=3000, cut=2180, stairs=((-1, -1), 2400)),
    "hall3": dict(w=800, y0=3500, y1=4100, cut=1480, stairs=(None, 0)),
}
CORNERS = ((1, 1), (-1, 1), (-1, -1), (1, -1))


def cut_of(h, corner):
    return h["stairs"][1] if h["stairs"][0] == corner else h["cut"]


# ---- solids from points --------------------------------------------------------------------

def hull(w, pts, tex, top=None, faces=None):
    """The convex solid round some points. top: the texture of what faces up. faces: a function
    (normal) -> texture or None, asked first."""
    pts = list(dict.fromkeys(tuple(round(c, 2) for c in p) for p in pts))
    mid = tuple(sum(p[k] for p in pts) / len(pts) for k in range(3))
    sides, seen = [], []
    for a, b, c in combinations(pts, 3):
        n = unit(cross(sub(b, a), sub(c, a)))
        if n is None:
            continue
        if dot(n, sub(a, mid)) < 0:
            n = tuple(-k for k in n)
        d = dot(n, a)
        if any(dot(n, p) > d + 0.05 for p in pts) or any(dot(n, m) > 0.9999 and abs(d - e) < 0.1 for m, e in seen):
            continue
        seen.append((n, d))
        t = (faces and faces(n)) or (top if top is not None and n[1] > 0.7 else tex)
        sides.append(w.side((a, b, c), n, t))
    return Brush(sides)


def slab(w, plan, y0, y1, tex, **kw):
    """A flat piece: a convex polygon of (x, z), from y0 to y1."""
    return hull(w, [(x, y, z) for x, z in plan for y in (y0, y1)], tex, **kw)


def octagon(half, cuts):
    """A square with cut corners, seen from above. cuts: |x| + |z| at each of CORNERS."""
    out = []
    for (sx, sz), k in zip(CORNERS, cuts):
        two = [(sx * half, sz * (k - half)), (sx * (k - half), sz * half)]
        out += two if sx * sz > 0 else two[::-1]
    return out


def grown(plan, by):
    """The same outline, `by` further out on every side."""
    lines = []
    for i, p in enumerate(plan):
        q = plan[(i + 1) % len(plan)]
        n = (q[1] - p[1], p[0] - q[0])
        length = math.hypot(*n)
        n = (n[0] / length, n[1] / length)
        lines.append((n, n[0] * p[0] + n[1] * p[1] + by))
    out = []
    for i in range(len(plan)):
        (a, d), (b, e) = lines[i - 1], lines[i]
        det = a[0] * b[1] - a[1] * b[0]
        out.append(((d * b[1] - e * a[1]) / det, (a[0] * e - b[0] * d) / det))
    return out


def moulding(w, plan, profile, tex, **kw):
    """A band round an outline. profile: [(y, how far out)], from the bottom up."""
    rings = [(y, grown(plan, out) if out else plan) for y, out in profile]
    for i in range(len(plan)):
        j = (i + 1) % len(plan)
        pts = [(r[k][0], y, r[k][1]) for y, r in rings for k in (i, j)]
        pts += [(plan[k][0], y, plan[k][1]) for y in (profile[0][0], profile[-1][0]) for k in (i, j)]
        away = unit((plan[j][1] - plan[i][1], 0.0, plan[i][0] - plan[j][0]))
        short = math.dist(plan[i], plan[j]) < 60 and profile[-1][1] < 30
        # only what shows gets a texture: not its back, its ends, which meet its neighbours, or the shelf over a small corner
        yield hull(w, pts, tex, faces=lambda n, away=away: "skip" if abs(n[1]) < 0.01 and dot(n, away) < 0.5 or short and n[1] > 0.95 else None, **kw)


def cut_plane(w, solid, normal, d, tex):
    """One more side for a piece: it ends at the plane normal.p = d. Returns False if nothing
    of it is left."""
    inside = [dot(normal, p) - d for poly in solid.polys if poly for p in poly]
    if max(inside) <= 0.1:
        return True
    if min(inside) >= -0.1:
        return False
    on = tuple(c * d for c in normal)
    a = unit(cross(normal, (0.0, 1.0, 0.0)))
    b = cross(normal, a)
    far = lambda v: tuple(on[k] + 100 * v[k] for k in range(3))
    solid.brush.sides.append(w.side((on, far(a), far(b)), normal, tex))
    solid.brush.changed()
    return True


class Round(Dress):
    def details(self, layer, brushes):
        """Pieces that are only drawn, in one entity."""
        self.w.f, self.w.layers = self.f, self.layers
        self.w.entity(layer, "pd_detail", list(brushes))

    def again(self):
        """Read the pieces as they are now (after cutting some)."""
        for layer in self.layers.values():
            for b in layer.brushes:
                self.solids[id(b)] = self.m._solid(b, 0)


# ---- #3: the corners of the halls and arenas -------------------------------------------------

def corners(d):
    w = d.w
    for name, h in HALLS.items():
        out = h["w"] + WALL
        for layer in (name, "outside", "abyss", "arena1", "arena2", "crown"):
            keep = []
            for b in d.layers[layer].brushes:
                s, ok = d.solids[id(b)], True
                if max(-s.lo[0], s.hi[0], -s.lo[2], s.hi[2]) <= out + 1 and s.lo[1] >= h["y0"] - WALL - 1 and s.hi[1] <= h["y1"] + 1:
                    for c in CORNERS:
                        if ok:
                            s = d.m._solid(b, 0)
                            tex = next((t.tex for t in b.sides if "tex_" in t.tex), "pd/skip")
                            ok = cut_plane(w, s, (c[0] / R2, 0.0, c[1] / R2), cut_of(h, c) / R2, int(tex[-4:], 16) if "tex_" in tex else "skip")
                if ok:
                    keep.append(b)
            d.layers[layer].brushes = keep
    d.again()


def across(h, c, out, deep):
    """The plan of a wall across corner c: from `out` outside the cut line's wall, `deep` thick."""
    w, k = h["w"] + WALL, cut_of(h, c) + out * R2
    pts = [(w, k - w), (k - w, w), (k - deep * R2 - w, w), (w, k - deep * R2 - w)]
    return [(c[0] * x, c[1] * z) for x, z in pts]


def corner_walls(d):
    """The walls that close the cut corners, dressed like the walls beside them."""
    w = d.w
    bands = {
        "hall1": ([(1200, 1320, PANEL), (1320, 1480, PANEL), (1480, 1760, TAN)], TAN),
        "hall2": ([(2400, 2500, STEEL_BAND), (2500, 2960, STEEL_IN)], STEEL),
        "hall3": ([(3500, 3610, 0x28B), (3610, 4060, CARVED)], CARVED),
    }
    for name, (rows, outside) in bands.items():
        h = HALLS[name]
        for c in CORNERS:
            facing_out = lambda n, c=c, o=outside: o if max(n[0] * c[0], n[2] * c[1]) > 0.7 else None
            for y0, y1, tex in rows:
                d.put(name, turn_over(slab(w, across(h, c, 0, WALL), y0, y1, tex, faces=facing_out), PANEL))
    # Hall 1's foot goes round the corner too; where the cut is wide, a pilaster stands in it
    h = HALLS["hall1"]
    for c in CORNERS:
        k, far = cut_of(h, c) - WALL * R2, h["w"]
        plan = lambda deep: [(c[0] * x, c[1] * z) for x, z in ((far, k - far), (k - far, far), (k - deep * R2 - far, far), (far, k - deep * R2 - far))]
        d.put("hall1", turn_over(slab(w, plan(20), 1200, 1290, FOOT, top=DARK), FOOT))
        d.put("hall1", hull(w, [(x, 1290, z) for x, z in plan(20)] + [(x, 1320, z) for x, z in plan(0)[:2]], DARK))
        if h["stairs"][0] != c:
            m, t = (k / 2, k / 2), (60 / R2, 30 / R2)
            pts = [(m[0] + s * t[0] - e * t[1], m[1] - s * t[0] - e * t[1]) for s in (-1, 1) for e in (0, 1)]
            d.put("hall1", slab(w, [(c[0] * x, c[1] * z) for x, z in pts], 1200, 1770, PILASTER))
    # the tan border of Arena 1 carries on along the cuts
    for c in CORNERS:
        k, far = cut_of(h, c), h["w"]
        pts = [(far, k - far), (k - far, far), (k - 100 * R2 - far, far), (far, k - 100 * R2 - far)]
        d.put("arena1", slab(w, [(c[0] * x, c[1] * z) for x, z in pts], 1780, 1800, SLAB))


def cornices(d):
    """A sloped cornice under each arena's edge, and Hall 1's underside narrowing downwards."""
    w = d.w
    for name, tex in (("hall1", DARK), ("hall2", PLATE), ("hall3", 0x28B)):
        h = HALLS[name]
        plan = octagon(h["w"] + WALL, [cut_of(h, c) for c in CORNERS])
        d.details("outside", moulding(w, plan, [(h["y1"] - 110, 0), (h["y1"] - 50, 45), (h["y1"] - 10, 45)], tex))
    h = HALLS["hall1"]
    plan = octagon(h["w"] + WALL, [cut_of(h, c) for c in CORNERS])
    d.put("abyss", hull(w, [(x, 1160, z) for x, z in plan] + [(x, 980, z) for x, z in grown(plan, -320)], CARVED))
    for b in moulding(w, grown(plan, -WALL), [(1160, WALL), (1200, WALL)], CARVED, top=0x28A):
        d.put("abyss", b)                                  # the gap between the floor's edge and the walls' feet


def hall1_ramp(d):
    """tower_dress.py painted over the invisible ramp on Hall 1's stairs: it is one again."""
    for b, lo, hi in d.pieces("hall1"):
        if lo == (-1500, 1200, 1260) and hi == (-300, 1800, 1500) and not d.solids[id(b)].box:
            for s in b.sides:
                s.tex = "pd/ramp"
            b.changed()
            return
    raise SystemExit("no ramp on Hall 1's stairs")


def drop_pilasters(d):
    """Hall 1's outermost pilasters stood where the corners are cut now."""
    def gone(lo, hi):
        if not (lo[1] == 1200 and hi[1] == 1770):
            return False
        mid = ((lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2)
        c = (1 if mid[0] > 0 else -1, 1 if mid[1] > 0 else -1)
        return min(abs(mid[0]), abs(mid[1])) == 1300 and HALLS["hall1"]["stairs"][0] != c
    return d.drop("hall1", gone)


# ---- #5: Hall 2's walls, new -------------------------------------------------------------------

def hall2_walls(d):
    w, (Y, SILL, HEAD, TOP), H = d.w, (2400, 2500, 2800, 3000), 1200
    d.drop("hall2", lambda lo, hi: lo[1] >= Y and (lo[0] >= H or hi[0] <= -H or lo[2] >= H or hi[2] <= -H))
    d.drop("outside", lambda lo, hi: Y <= lo[1] and hi[1] <= TOP and lo[1] != 2980 and max(map(abs, (lo[0], hi[0], lo[2], hi[2]))) <= 1240)
    glass = [e for e in d.f.entities if e.cls == "pd_glass"]
    frames = []
    for axis, sign in ((0, 1), (0, -1), (2, 1), (2, -1)):
        def box(a0, a1, y0, y1, c0, c1, tex, **kw):
            """a: along the wall; c: out from the room's edge."""
            c = sorted((sign * (H + c0), sign * (H + c1)))
            lo, hi = ((c[0], y0, a0), (c[1], y1, a1)) if axis == 0 else ((a0, y0, c[0]), (a1, y1, c[1]))
            return w.box(lo, hi, tex, **kw)
        # the panes: a wide and a narrow one each side of the door, clear of the cut corners
        panes = []
        for s in (-1, 1):
            if axis == 2 and sign < 0 and s < 0:
                continue                                   # the stairs
            end = 1100 if axis == 0 and sign < 0 and s < 0 else 860
            panes += [tuple(sorted((s * 200, s * 650))), tuple(sorted((s * 700, s * end)))]
            a0, a1 = sorted((s * 190, s * (end + 10)))
            bars = [(a0, a1, SILL - 14, SILL), (a0, a1, HEAD, HEAD + 14)]
            bars += [(*sorted((s * p, s * q)), SILL, HEAD) for p, q in ((190, 200), (650, 700), (end, end + 10))]
            for b in bars:                             # their ends meet: no need to draw them
                lying = b[1] - b[0] > b[3] - b[2]
                ends = [(1, 1), (1, -1)] if not lying else [(2 - axis, 1), (2 - axis, -1)]
                frames.append(box(*b, WALL, WALL + 12, PLATE, faces={e: "skip" for e in ends}))
        for e in glass:                                    # the two outer panes of the trial were wider
            s = d.m._solid(e.brushes[0], 0)
            if s.lo[1] == SILL and s.hi[1] == HEAD and sign * s.lo[axis] > H and s.hi[2 - axis] - s.lo[2 - axis] == 450:
                mid = (s.lo[2 - axis] + s.hi[2 - axis]) / 2
                if abs(mid) == 925:
                    a0, a1 = next(p for p in panes if p[0] * mid > 0 and max(map(abs, p)) not in (650,))
                    new = box(a0, a1, SILL, HEAD, 15, 25, PLATE)
                    for t, old in zip(new.sides, e.brushes[0].sides):
                        t.tex = old.tex
                    e.brushes[0] = new
        holes = [(-120, 120, Y, 2660)] + [(*p, SILL, HEAD) for p in panes]
        for y0, y1, tex in ((Y, SILL, STEEL_BAND), (SILL, 2660, STEEL_IN), (2660, HEAD, STEEL_IN), (HEAD, TOP, STEEL_IN)):
            at = -H - (WALL if axis == 0 else 0)
            last = -at
            for a0, a1, *_ in sorted(o for o in holes if o[2] < y1 and o[3] > y0) + [(last, last)]:
                if a0 > at:
                    # the steel plates outside, also on the ends that make the building's corners
                    faces = {(axis, sign): STEEL, **({(2, 1): STEEL, (2, -1): STEEL} if axis == 0 else {})}
                    for q in [q for q in (holes if y0 >= SILL else []) if q[1] == at]:
                        faces.pop((2, -1), None)           # a pane's reveal is not the outside
                    d.put("hall2", box(at, a0, y0, y1, 0, WALL, tex, top=STEEL_FLOOR, faces=faces))
                at = a1
    d.details("outside", frames)
    d.paint("hall2", lambda lo, hi: hi[1] - lo[1] > 20 and max(map(abs, (lo[0], hi[0], lo[2], hi[2]))) <= 1160 and lo[1] == Y and hi[1] <= TOP and
            not (abs(lo[0]) <= 220 and abs(hi[0]) <= 220), PLATE, top=STEEL_FLOOR)
    d.again()


# ---- #1 and #3: the towers and their balconies --------------------------------------------------

IN, OUT, HALF = 2240, 2640, 200                            # from the middle; and half as wide
STOREYS = (1820, 2420, 3020, 3520, 4120)
TOWERS = {"W": (-1, 0), "S": (0, -1), "E": (1, 0), "N": (0, 1)}
LANDING = ((2170, 330), (2340, 500))                       # where a diagonal bridge meets a balcony: as wide as it, and square to it


def frame(out):
    """(a, s) -> (x, z): a = out from the map's middle, s = across."""
    return lambda a, s: (out[0] * a - out[1] * s, out[1] * a + out[0] * s)


def bracket(w, p, q, top, drop, tex, thick=34):
    """A wedge under a balcony: deep at p (on the tower), nothing at q."""
    l = math.dist(p, q)
    n = ((q[1] - p[1]) / l * thick / 2, (p[0] - q[0]) / l * thick / 2)
    return hull(w, [(x + s * n[0], y, z + s * n[1]) for s in (-1, 1) for (x, z), y in ((p, top), (p, top - drop), (q, top), (q, top - 25))], tex)


def towers(d):
    w = d.w
    for key, out in TOWERS.items():
        layer, at = f"tower {key}", frame(out)
        mid = at((IN + OUT) / 2, 0)
        across_out = lambda lo, hi: max(abs(c - m) for m, e in ((mid[0], (lo[0], hi[0])), (mid[1], (lo[2], hi[2]))) for c in e) > HALF + 1
        d.drop(layer, across_out)                          # the square balconies
        for b in d.layers[layer].brushes:
            s = d.solids[id(b)]
            for t, (n, _) in zip(s.sides, s.planes):       # the bark-like rock goes
                if t.tex == "pd/tex_00A9":
                    d.repaint(t, n, TAN)
                    b.changed()
            for c in CORNERS:                              # 40 off each corner
                s = d.m._solid(b, 0)
                cut_plane(w, s, (c[0] / R2, 0.0, c[1] / R2), (c[0] * mid[0] + c[1] * mid[1] + 2 * HALF - 40) / R2, TAN)
        plan = [(x + mid[0], z + mid[1]) for x, z in octagon(HALF, [2 * HALF - 40] * 4)]
        # a moulding under every storey's floor, all of it below the line between two rooms (the
        # rooms change 20 under each floor): a piece in two rooms is drawn in two halves
        trims = []                                         # only drawn: as solid pieces they would cut up the walls behind them
        for y in STOREYS:
            trims += moulding(w, plan, [(y - 95, 0), (y - 25, 20)], DARK)
        trims += moulding(w, plan, [(4470, 0), (4595, 40)], DARK)
        foot = lambda y, by: [(x, y, z) for x, z in (grown(plan, by) if by else plan)]
        d.put(layer, hull(w, foot(0, 170) + foot(900, 0), 0x222))                  # it stands on a wide foot
        # the balconies
        ways = [(y, sd, True) for y in (2420, 3520) for sd in (1, -1)] + ([(1220, -1, False)] if key == "E" else [])
        wedges = []
        for y, sd, diagonal in ways:
            pts = [(IN, 160), (OUT, 160), (OUT, 460), (2600, 500)] + (list(LANDING) if diagonal else [(IN, 500)])
            d.put(layer, slab(w, [at(a, sd * s) for a, s in pts], y - 20, y, TAN, top=STONE))
            for p, q in (((2585, 195), (2585, 440)), ((2290, 195), (2262, 400)) if diagonal else ((2420, 195), (2420, 470))):
                wedges.append(bracket(w, at(p[0], sd * p[1]), at(q[0], sd * q[1]), y - 20, 210, CARVED))
        d.details(layer, trims + wedges)


# ---- the diagonal bridges, and #7: rails on all of them --------------------------------------------

SIDE = (2500 + 2840) / 4                                   # the middle of a diagonal side: (SIDE, SIDE)
SHORT = math.dist((SIDE, SIDE), [sum(c) / 2 for c in zip(*LANDING)])       # from there to the balcony
DIAGONALS = ((1, 1), (-1, 1), (-1, -1), (1, -1))


def strip(q, a0, a1, half=120):
    """The plan of a piece of a diagonal bridge. a: along it from its middle, towards N or S."""
    o, t = (q[0] / R2, q[1] / R2), (-q[0] / R2, q[1] / R2)
    return [(q[0] * SIDE + t[0] * a + o[0] * b, q[1] * SIDE + t[1] * a + o[1] * b) for a, b in ((a0, -half), (a1, -half), (a1, half), (a0, half))]


def diagonals(d):
    """Each of the eight sides is two pieces: shorten them to the new balconies."""
    w = d.w
    for layer, y in (("ring 2", 2422), ("ring 3", 3522)):
        glass = [e for e in d.f.entities if e.cls == "pd_glass" and e.get("_tb_layer") == d.layers[layer].get("_tb_id")]
        for holder in [d.layers[layer]] + glass:
            for i, b in enumerate(holder.brushes):
                s = d.m._solid(b, 0)
                mid = [(s.lo[k] + s.hi[k]) / 2 for k in (0, 2)]
                q = (math.copysign(1, mid[0]), math.copysign(1, mid[1]))
                north = abs(mid[1]) > SIDE
                plan = strip(q, 0, SHORT) if north else strip(q, -SHORT, 0)
                top, side = (next(t.tex for t, (n, _) in zip(s.sides, s.planes) if (n[1] > 0.7) == up) for up in (True, False))
                num = lambda t: int(t[-4:], 16) if "tex_" in t else t[3:]
                side = {0xA9: TAN, 0x715: PLATE}.get(num(side), num(side))
                holder.brushes[i] = slab(w, plan, s.lo[1], s.hi[1], side, top=num(top))
    d.paint("ring 1", lambda lo, hi: True, TAN, top=STONE)
    for b, lo, hi in d.pieces("ring 1"):                   # its east piece is steel
        if lo[0] == 2000 and hi[2] <= 0:
            d.paint("ring 1", lambda l, h: l == lo and h == hi, PLATE, top=STEEL_FLOOR)


def bar(w, p, q, wide, high, tex):
    """A straight bar between two points (x, y, z), its top at their height; a thin one is three-sided."""
    n = unit((q[2] - p[2], 0.0, p[0] - q[0]))
    return hull(w, [(e[0] + s * n[0] * wide / 2, e[1] - h, e[2] + s * n[2] * wide / 2) for e in (p, q) for s, h in ((-1, 0), (1, 0), (0, high)) + (((-1, high), (1, high)) if wide > 10 else ())], tex,
                faces=lambda m: "skip" if abs(m[0] * n[2] - m[2] * n[0]) > 0.9 else None)          # its ends don't show


def post(w, x, z, t, y, high, wide, tex):
    """A post turned along t: a slim spike, as the obelisk. Four triangles; there are many posts."""
    n = (t[1], -t[0])
    foot = [(x + (a * t[0] + b * n[0]) * wide / 2, y, z + (a * t[1] + b * n[1]) * wide / 2) for a in (-1, 1) for b in (-1, 1)]
    yield hull(w, foot + [(x, y + high, z)], tex, faces=lambda m: "skip" if m[1] < -0.9 else None)


def railing(w, p, q, y, away, inset=(8, 8)):
    """Along one edge of a bridge, from p to q (x, z), its floor at y. away: which way is off the
    bridge. A beam carries the edge (it stays when the glass breaks); the rail hangs from the
    tall end posts down to knee height."""
    length = math.dist(p, q)
    t = ((q[0] - p[0]) / length, (q[1] - p[1]) / length)
    point = lambda a: (p[0] + t[0] * a + away[0] * 7, p[1] + t[1] * a + away[1] * 7)
    at3 = lambda a, h: (point(a)[0], y + h, point(a)[1])
    a0, a1 = inset[0], length - inset[1]
    yield bar(w, at3(a0 - 8, 4), at3(a1 + 8, 4), 14, 23, CARVED)    # (23: it ends above the floor below, which is another room)
    count = max(2, round((a1 - a0) / 900))
    stops = [a0 + (a1 - a0) * k / count for k in range(count + 1)]
    for k, a in enumerate(stops):
        end = k in (0, count)
        yield from post(w, *point(a), t, y + 4, 125 if end else 62, 20 if end else 14, CARVED)
    for k in range(count):
        hang = lambda j: 90 if j in (0, count) else 42
        yield bar(w, at3(stops[k], hang(k)), at3(stops[k + 1], hang(k + 1)), 7, 7, PLATE)


def rails(d):
    w, found = d.w, {"bridges": [], "ring 1": [], "ring 2": [], "ring 3": []}
    # from the halls and arenas to ring 1 and the towers
    for key, out in TOWERS.items():
        at = frame(out)
        spans = [(1220, 1640, 2000), (2420, 1240, IN), (3520, 840, IN)]
        if key in "WS":
            spans += [(1820, 1640, IN), (3020, 1240, IN), (4120, 840, IN)]
        for y, a0, a1 in spans:
            for sd in (1, -1):
                away = tuple(b - a for a, b in zip(at(0, 0), at(0, sd)))
                found["bridges"] += railing(w, at(a0, sd * 120), at(a1, sd * 120), y, away, inset=(26, 8))
    # ring 1: open where a bridge, a tower or the E tower's balcony joins it
    for key, out in TOWERS.items():
        at = frame(out)
        for sd in (1, -1):
            first = 520 if key == "E" and sd < 0 else 225
            found["ring 1"] += railing(w, at(2000, sd * 150), at(2000, sd * 1975), 1220, (-out[0], -out[1]))
            found["ring 1"] += railing(w, at(IN, sd * first), at(IN, sd * 2215), 1220, out)
    for layer, y in (("ring 2", 2422), ("ring 3", 3522)):
        for q in DIAGONALS:
            e = strip(q, -SHORT, SHORT)
            o = (q[0] / R2, q[1] / R2)
            found[layer] += railing(w, e[0], e[1], y, (-o[0], -o[1]), inset=(14, 14))
            found[layer] += railing(w, e[3], e[2], y, o, inset=(14, 14))
            for a in (-SHORT, SHORT):                      # a doorstep over the joint with the balcony
                found[layer].append(slab(w, strip(q, a - 12, a + 12, 119), y - 30, y + 3, DARK))
    for layer, brushes in found.items():
        d.details(layer, brushes)


# ---- #6: the pillars, #2: the obelisk ---------------------------------------------------------------

def pillars(d):
    w = d.w
    d.layers["pillars"].brushes = []
    collars = []
    for sx, sz in CORNERS:
        ring = lambda y, out: [(sx * 700 + x, y, sz * 700 + z) for x, z in octagon(100 + out, [160 + out * R2] * 4)]
        d.put("pillars", hull(w, ring(0, 0) + ring(1180, 0), 0x222))
        for y0, y1, shaft, foot in ((1180, 1780, PILASTER, DARK), (1780, 2380, CARVED, DARK), (2380, 2980, STEEL_BAND, PLATE),
                                    (2980, 3480, CARVED, DARK), (3480, 4100, CARVED, DARK)):
            d.put("pillars", hull(w, ring(y0 + 20, 0) + ring(min(y1, 4080) - 20, 0), shaft))
            for flat, thin in ((y0 + 20, y0 + 90), (min(y1, 4080) - 20, min(y1, 4080) - 90)):
                s = 1 if thin > flat else -1
                collars.append(hull(w, ring(flat, 24) + ring(thin, 0), foot, faces=lambda n: "skip" if abs(n[1]) > 0.95 else None))
    d.details("pillars", collars)


def obelisk(d):
    w = d.w
    old = [e for e in d.f.entities if e.cls == "pd_detail" and e.get("_tb_layer") == d.layers["crown"].get("_tb_id")]
    for e in old:
        d.f.entities.remove(e)
    square = lambda y, r: [(r, y, 0), (0, y, r), (-r, y, 0), (0, y, -r)]           # on its corner, as Rare's
    parts = [hull(w, [(0, 7200, 0)] + square(6070, 135), 0x28B), hull(w, square(5830, 135) + [(0, 4760, 0)], 0x28B),
             turn_over(hull(w, square(5835, 120) + square(6065, 120), PANEL, faces=lambda n: "skip" if abs(n[1]) > 0.9 else None), PANEL)]
    for y in (5820, 6050):
        parts.append(hull(w, square(y, 150) + square(y + 30, 150), DARK))
    # four claws on the lift's hut, leaning in under its point
    for sx, sz in CORNERS:
        x, z = sx * 175, sz * 140 + 10
        parts.append(hull(w, [(x + sx * 35, 4405, z + sz * 25), (x - sx * 45, 4405, z + sz * 25), (x + sx * 35, 4405, z - sz * 45),
                              (sx * 75, 4800, sz * 70 + 5)], 0x28B))
    d.details("crown", parts)


if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "tower.map")
    d = Round(path)
    hall1_ramp(d)
    drop_pilasters(d)
    hall2_walls(d)
    corners(d)
    corner_walls(d)
    cornices(d)
    towers(d)
    diagonals(d)
    rails(d)
    pillars(d)
    obelisk(d)
    # Lighting pieces: the game draws at most 16,666 triangles in a frame, and from ring 2 nearly
    # the whole Tower is in view. Small pieces only where lamps make pools of light.
    d.f.world.props["pd_cell"] = "600"
    cells = {"hall1": "420", "hall2": "420", "abyss": "1600"}
    for e in d.f.entities:
        if e.cls == "pd_room" and e.get("name") in cells:
            e.props["pd_cell"] = cells[e.get("name")]
    d.f.save(path)
    print("changed; now: python tools\\maps\\fit.py", path)
