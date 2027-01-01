"""How Hall 1 and Arena 1 of the Tower were dressed: run ONCE on maps/tower.map, 2027-01-01.

Kept as an example of changing a .map by code: take pieces out, write new ones, and leave the
texture sizes to fit.py. The layout is the same as before; only the look changed. The recipe
is Rare's, from Ruins and Skedar:
  walls    a dark carved foot with a sloped top, a panel band with a blue line as high as
           the windows, and tan relief above it; black-edged pilasters divide them
  doors    a frame that stands out of the wall
  pillars  a foot and a head, so they don't just run into the floor and the ceiling
  light    a sun, with shadows and dark corners (pd_sun)
  floors   star tiles, and where Arena 1 ends in the air, a border of tan slabs
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from pdmap.mapsource import MapFromFile  # noqa: E402
from to_map import Writer  # noqa: E402

TILE, FOOT, PANEL, TAN = 0x28A, 0x2EA, 0x2EF, 0x28E       # the floor, and a wall from its foot up
PILASTER, FRAME, DARK, CEILING = 0x28C, 0x2E1, 0x291, 0x291
CARVED, SLAB = 0x2E0, 0x2DA                               # crates and blocks: dark, and tan
DOOR, WINDOWS = (-120, 120), ((-1050, -750), (750, 1050))
Y0, SILL, HEAD, TOP = 1200, 1320, 1480, 1800              # Hall 1's floor, window sills, window heads, ceiling
H = 1600                                                  # both rooms reach from -1600 to 1600


def turn_over(brush, *textures):
    """Hang these textures upside down, as Rare did (the blue line low, the rusty rail on top)."""
    for s in brush.sides:
        if s.tex in {f"pd/tex_{t:04X}" for t in textures}:
            s.v = tuple(-c for c in s.v[:3]) + (0.0,)
    return brush


class Dress:
    def __init__(self, path):
        self.m = MapFromFile(path)
        self.f = self.m.file
        self.w = Writer(self.m)
        self.layers = {e.get("_tb_name"): e for e in self.f.entities if e.get("_tb_name")}
        self.solids = {id(s.brush): s for s in self.m.solids}

    def pieces(self, layer):
        """[(piece, its lowest corner, its highest corner)] of a layer."""
        return [(b, *(tuple(round(c) for c in e) for e in (self.solids[id(b)].lo, self.solids[id(b)].hi)))
                for b in self.layers[layer].brushes if id(b) in self.solids]

    def drop(self, layer, which):
        gone = {id(b) for b, lo, hi in self.pieces(layer) if which(lo, hi)}
        self.layers[layer].brushes = [b for b in self.layers[layer].brushes if id(b) not in gone]
        return len(gone)

    def put(self, layer, brush):
        self.layers[layer].brushes.append(brush)

    def paint(self, layer, which, tex, top=None):
        """New textures for the pieces that are there: the sides, and the tops."""
        for b, lo, hi in self.pieces(layer):
            if which(lo, hi):
                for s, (n, _) in zip(self.solids[id(b)].sides, self.solids[id(b)].planes):
                    if "tex_" in s.tex:                    # not pd/skip, nor the pd/ramp over the stairs
                        self.repaint(s, n, top if n[1] > 0.7 and top else tex)
                b.changed()

    def repaint(self, s, normal, tex):
        pts = [(-p[0] * 2.5, p[2] * 2.5, p[1] * 2.5) for p in s.pts]
        new = self.w.side(pts, normal, tex)                # placed as on a new piece: fit.py does the rest
        s.tex, s.u, s.v, s.rot, s.sx, s.sy = new.tex, new.u, new.v, 0.0, new.sx, new.sy


def on_wall(axis, sign, a0, a1, y0, y1, d0, d1):
    """A box on one of a room's four walls: a0..a1 along it, d0..d1 out of it into the room
    (negative: into the wall). Returns (lo, hi)."""
    c = sorted((sign * (H - d0), sign * (H - d1)))
    return ((c[0], y0, a0), (c[1], y1, a1)) if axis == 0 else ((a0, y0, c[0]), (a1, y1, c[1]))


def leaning(w, axis, sign, a0, a1, y0, y1, depth, tex, head=False):
    """A wedge on a wall: `depth` deep at y0 and nothing at y1 (head: the other way up)."""
    near, far = sign * (H - depth), sign * H
    deep, thin = (y1, y0) if head else (y0, y1)
    p = lambda a, y, c: (c, y, a) if axis == 0 else (a, y, c)
    ends = [[p(a, deep, far), p(a, deep, near), p(a, thin, far)] for a in (a0, a1)]
    return hull(w, ends, tex)


def hull(w, ends, tex):
    """The solid between two equal polygons facing each other."""
    from pdmap.brushes import cross, dot, sub, unit
    from pdmap.mapfile import Brush
    mid = [sum(q[k] for e in ends for q in e) / (2 * len(ends[0])) for k in range(3)]
    faces = ends + [[ends[0][i], ends[0][(i + 1) % len(ends[0])], ends[1][(i + 1) % len(ends[0])]] for i in range(len(ends[0]))]
    sides = []
    for f in faces:
        n = unit(cross(sub(f[1], f[0]), sub(f[2], f[0])))
        sides.append(w.side(f, n if dot(n, sub(f[0], mid)) > 0 else tuple(-c for c in n), tex))
    return Brush(sides)


def hall(d):
    w = d.w
    # ---- the walls, new: three bands, with the doors and windows where they were ----
    d.drop("hall1", lambda lo, hi: lo[1] >= Y0 and (lo[0] >= H or hi[0] <= -H or lo[2] >= H or hi[2] <= -H))
    # the shells at the building's four corners: the new walls reach round them
    d.drop("outside", lambda lo, hi: Y0 <= lo[1] and lo[1] != 1780 and hi[1] <= TOP and min(abs(lo[0]), abs(hi[0])) >= H and
           min(abs(lo[2]), abs(hi[2])) >= H and max(map(abs, (lo[0], hi[0], lo[2], hi[2]))) <= 1640)
    openings = [(*DOOR, Y0, 1460)] + [(*a, SILL, HEAD) for a in WINDOWS]
    for axis, sign in ((0, 1), (0, -1), (2, 1), (2, -1)):
        holes = [o for o in openings if not (axis == 2 and sign > 0 and o[0] == -1050)]     # the stairs: no window there
        ends = (-1640, 1640) if axis == 0 else (-1600, 1600)
        # tan relief outside, also on the ends that make the building's corners
        outside = {(axis, sign): TAN, **({(2, 1): TAN, (2, -1): TAN} if axis == 0 else {})}
        for y0, y1, tex in ((Y0, SILL, PANEL), (SILL, HEAD, PANEL), (HEAD, TOP, TAN)):
            at = ends[0]
            cuts = sorted(o for o in holes if o[2] < y1 and o[3] > y0)
            for a0, a1, _, top in cuts + [(ends[1], ends[1], 0, 0)]:
                if a0 > at:
                    lo, hi = on_wall(axis, sign, at, a0, y0, y1, -40, 0)
                    d.put("hall1", turn_over(w.box(lo, hi, tex, top=DARK, faces=outside), PANEL))
                if y0 < top < y1:                          # over the door, up to the band's edge
                    lo, hi = on_wall(axis, sign, a0, a1, top, y1, -40, 0)
                    d.put("hall1", turn_over(w.box(lo, hi, DARK, faces=outside), PANEL))
                at = a1
        # ---- the foot, 20 out of the wall, with a sloped top (too steep to stand on) ----
        for a0, a1 in ((-H + 20, -160), (160, H - 20)) if axis == 2 else ((-H, -160), (160, H)):
            lo, hi = on_wall(axis, sign, a0, a1, Y0, 1290, 0, 20)
            d.put("hall1", turn_over(w.box(lo, hi, FOOT, top=DARK), FOOT))
            d.put("hall1", leaning(w, axis, sign, a0, a1, 1290, SILL, 20, DARK))
        # ---- the door's frame ----
        for a0, a1 in ((-160, -120), (120, 160)):
            d.put("hall1", w.box(*on_wall(axis, sign, a0, a1, Y0, 1460, 0, 30), FRAME))
        d.put("hall1", w.box(*on_wall(axis, sign, -160, 160, 1460, 1500, 0, 30), DARK))
        # ---- pilasters, between the door and the windows and beyond them ----
        for a in (-1300, -500, 500, 1300):
            if not (axis == 2 and sign > 0 and a < 0):     # the stairs run along there
                d.put("hall1", w.box(*on_wall(axis, sign, a - 80, a + 80, Y0, TOP - 30, 0, 30), PILASTER))
    # ---- the ceiling: beams from pilaster to pilaster ----
    for z in (-500, 500):
        d.put("hall1", w.box((-H, 1720, z - 40), (H, 1760, z + 40), DARK))
    # ---- floor, stairs, crates, the lift's shaft ----
    floor = lambda lo, hi: hi[1] == Y0
    d.paint("hall1", floor, CEILING, top=TILE)
    d.paint("hall1", lambda lo, hi: lo[1] == Y0 and lo[2] == 1260 and hi[2] == 1500, CARVED, top=TILE)
    d.paint("hall1", lambda lo, hi: lo[1] == Y0 and hi[1] == 1340, CARVED, top=TILE)
    d.paint("hall1", lambda lo, hi: lo[1] == Y0 and hi[1] == 1300 and lo[0] == 1150 and lo[2] == -1350, SLAB)
    d.paint("hall1", lambda lo, hi: abs(lo[0]) <= 220 and abs(hi[0]) <= 220 and abs(lo[2]) < 200 and hi[1] == TOP, PANEL)


def arena(d):
    w = d.w
    d.paint("arena1", lambda lo, hi: lo[1] == 1760 and hi[1] == 1800, CEILING, top=TILE)
    for lo, hi in (((-H, -H), (H, -H + 100)), ((-H, H - 100), (H, H)), ((-H, -H + 100), (-H + 100, H - 100)), ((H - 100, -H + 100), (H, H - 100))):
        d.put("arena1", w.box((lo[0], 1780, lo[1]), (hi[0], 1800, hi[1]), SLAB))
    d.paint("arena1", lambda lo, hi: lo[1] == 1800 and hi[1] == 1920, SLAB)
    d.paint("arena1", lambda lo, hi: lo[1] == 1800 and hi[1] == 1910, CARVED, top=SLAB)


def pillars(d):
    """The four pillars, storey by storey, with a foot and a head in Hall 1 and Arena 1."""
    w = d.w
    for b, lo, hi in d.pieces("pillars"):
        d.layers["pillars"].brushes.remove(b)
        for y0, y1, tex in ((0, 1180, 0x222), (1180, 1780, PILASTER), (1780, 2380, PILASTER), (2380, 4100, 0x222)):
            d.put("pillars", w.box((lo[0], y0, lo[2]), (hi[0], y1, hi[2]), tex))
        for y0, y1 in ((1200, 1760), (1800, 2360)):
            for flat, out in (((y0, y0 + 40), 20), ((y1 - 40, y1), 20)):
                d.put("pillars", w.box((lo[0] - out, flat[0], lo[2] - out), (hi[0] + out, flat[1], hi[2] + out), DARK))
            # the slope between the wide part and the pillar
            for wide, thin in ((y0 + 40, y0 + 70), (y1 - 40, y1 - 70)):
                ring = lambda y, o: [(lo[0] - o, y, lo[2] - o), (hi[0] + o, y, lo[2] - o), (hi[0] + o, y, hi[2] + o), (lo[0] - o, y, hi[2] + o)]
                d.put("pillars", hull(w, [ring(wide, 20), ring(thin, 0)], DARK))


def light(d):
    """The finer light, for the whole map: an afternoon sun, shadows and dark corners."""
    d.w.f, d.w.layers = d.f, d.layers                      # write entities into this map
    d.w.entity("spawns and weapons", "pd_sun", origin="0 0 660", direction="-0.45 0.35 0.8", _color="255 236 205",
               strength=0.8, shadow_keep=0.35, corners=0.55, corner_size=160, ambient=1.5)


if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "tower.map")
    dress = Dress(path)
    hall(dress)
    arena(dress)
    pillars(dress)
    light(dress)
    dress.f.save(path)
    print("dressed; now: python tools\\maps\\fit.py", path)
