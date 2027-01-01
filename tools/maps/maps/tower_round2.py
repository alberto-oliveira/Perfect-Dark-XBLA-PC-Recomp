"""The Tower after the user's second notes: run ONCE on maps/tower.map, 2027-01-01.

Like tower_round1.py (whose shapes it uses), an example of changing a .map by code:
  #9  bridges     each side of a ring is all glass or all stone, opposite sides the same. The
                  glass can be shot out, so each tower keeps one solid way round
  #10 block       the one that hung over Arena 1's stairs stands beside them
  #11 teleporters a low pad with its own texture (textures/make.py)
  #12 jump pads   the same, with arrows that point where it throws you
  #13 doorways    the bridges lie 20 higher than the floors they start at: a small slope and a sill
  #14 junctions   ring 1 gets a stone landing where a bridge, the ring and a tower meet
  #15 the pit     toxic green, and its light on what stands in it
"""
import math
import os
import sys

from tower_dress import DARK, HERE, TAN
from tower_round1 import (CARVED, DIAGONALS, HALF, IN, R2, SHORT, STONE, TOWERS, Round, frame, hull,
                          octagon, railing, slab, strip)

TELEPORTER, JUMP_PAD, ACID = 0xFA5, 0xFA4, 0xFA3
Y1 = 1220                                                  # ring 1's floor
LAND, WIDE = 1940, 200                                     # a landing: from here out to the tower, and half its width
STONE_SIDES = {"ring 1": "NS", "ring 2": ((-1, 1), (1, -1)), "ring 3": ((1, 1), (-1, -1))}


def lay(w, brush, tex, across, along, middle, size):
    """Place a picture on a piece's top: `size` cm wide and high (None, None: as large as it is),
    its middle at `middle`, its right side towards `across` and its top towards `along` (x, z)."""
    n64 = w.mats[tex]["n64"]
    rows = []
    for (x, z), texels in ((across, n64[0]), ((-along[0], -along[1]), n64[1])):
        k = texels / size
        rows.append((x * k, 0.0, z * k, texels / 2 - k * (x * middle[0] + z * middle[1])))
    for s in brush.sides:
        if s.tex == f"pd/tex_{tex:04X}":
            new = w.side([(-p[0] * 2.5, p[2] * 2.5, p[1] * 2.5) for p in s.pts], (0.0, 1.0, 0.0), tex, rows)
            s.u, s.v, s.rot, s.sx, s.sy = new.u, new.v, 0.0, new.sx, new.sy
    brush.changed()
    return brush


def glass(d, layer, plan, y):
    """A pane to walk on, as wide and long as its plan; its top at y."""
    d.w.f, d.w.layers = d.f, d.layers
    d.w.entity(layer, "pd_glass", [slab(d.w, plan, y - 5, y, "glass")])


def drop_entities(d, cls, layer, which=lambda s: True):
    """Take out the entities of a class in a layer. which: asked for each one's first piece."""
    there = d.layers[layer].get("_tb_id")
    d.f.entities[:] = [e for e in d.f.entities if not (e.cls == cls and e.get("_tb_layer") == there and
                                                      e.brushes and which(d.m._solid(e.brushes[0], 0)))]


# ---- #9 and #14: ring 1 ------------------------------------------------------------------------

def ring1(d):
    w = d.w
    d.layers["ring 1"].brushes = []
    for cls in ("pd_glass", "pd_detail"):
        drop_entities(d, cls, "ring 1")
    # the bridges from Hall 1 end at the landings
    drop_entities(d, "pd_glass", "bridges", lambda s: s.hi[1] == Y1)
    drop_entities(d, "pd_detail", "bridges", lambda s: s.hi[1] < 1400)
    trims, near_hall = [], []
    for key, out in TOWERS.items():
        at = frame(out)
        plan = lambda pts: [at(a, s) for a, s in pts]
        glass(d, "bridges", plan([(1640, -120), (LAND, -120), (LAND, 120), (1640, 120)]), Y1)
        # the landing, cut towards the bridge, with a border, on a corbel that grows out of the tower
        land = plan([(LAND, -120), (LAND, 120), (2000, WIDE), (IN, WIDE), (IN, -WIDE), (2000, -WIDE)])
        d.put("ring 1", slab(w, land, Y1 - 20, Y1, CARVED, top=TAN))
        inner = plan([(LAND + 40, -95), (LAND + 40, 95), (2030, 165), (IN, 165), (IN, -165), (2030, -165)])
        trims.append(slab(w, inner, Y1, Y1 + 1, STONE, faces=lambda n: "skip" if n[1] < 0.7 else None))
        corbel = [(x, 1200, z) for x, z in plan([(LAND + 20, -90), (LAND + 20, 90), (IN, 170), (IN, -170)])]
        trims.append(hull(w, corbel + [(x, 1000, z) for x, z in plan([(IN, 60), (IN, -60)])], CARVED,
                          faces=lambda n: "skip" if n[1] > 0.9 else None))
        for sd in (1, -1):
            end = 2240 if key in "NS" else 2000            # the N and S sides run through the corners
            side = plan([(2000, sd * WIDE), (2240, sd * WIDE), (2240, sd * end), (2000, sd * end)])
            if key in STONE_SIDES["ring 1"]:
                d.put("ring 1", slab(w, side, Y1 - 20, Y1, TAN, top=STONE))
                # a pendant under each corner, as if it carried it
                c = [at(a, s) for a in (2010, 2230) for s in (sd * 2010, sd * 2230)]
                tip = at(2120, sd * 2120)
                trims.append(hull(w, [(x, 1200, z) for x, z in c] + [(tip[0], 1010, tip[1])], CARVED,
                                  faces=lambda n: "skip" if n[1] > 0.9 else None))
            else:
                glass(d, "ring 1", side, Y1)
            first = 520 if key == "E" and sd < 0 else 225
            trims += railing(w, at(2000, sd * WIDE), at(2000, sd * 1975), Y1, (-out[0], -out[1]))
            trims += railing(w, at(IN, sd * first), at(IN, sd * 2215), Y1, out)
            away = tuple(b - a for a, b in zip(at(0, 0), at(0, sd)))
            near_hall += railing(w, at(1640, sd * 120), at(LAND, sd * 120), Y1, away, inset=(26, 8))
    d.details("ring 1", trims)
    d.details("bridges", near_hall)
    # what stood on the sides that are glass now: to the stone side in the south
    for e in d.f.entities:
        if e.cls == "pd_spawn" and e.get("origin") == "848 -400 488":
            e.props.update(origin="400 -848 488", angle="180")
        if e.cls == "pd_weapon" and e.get("origin") == "-848 -400 488":
            e.props["origin"] = "-400 -848 488"


def split_rails(d):
    """Round 1 put the rails of all the bridges in one entity: take apart ring 1's, which change."""
    there = d.layers["bridges"].get("_tb_id")
    for e in [e for e in d.f.entities if e.cls == "pd_detail" and e.get("_tb_layer") == there]:
        low = [b for b in e.brushes if d.m._solid(b, 0).hi[1] < 1400]
        e.brushes = [b for b in e.brushes if b not in low]
        d.details("bridges", low)


# ---- #9: rings 2 and 3 ---------------------------------------------------------------------------

def diamonds(d):
    for layer, y in (("ring 2", 2422), ("ring 3", 3522)):
        d.layers[layer].brushes = []
        drop_entities(d, "pd_glass", layer)
        for q in DIAGONALS:
            if q in STONE_SIDES[layer]:
                d.put(layer, slab(d.w, strip(q, -SHORT, SHORT), y - 22, y, TAN, top=STONE))
            else:                                          # two panes: shooting out one leaves the other
                glass(d, layer, strip(q, -SHORT, 0), y)
                glass(d, layer, strip(q, 0, SHORT), y)


# ---- #13: from the floors up to the bridges --------------------------------------------------------

def doorways(d):
    w = d.w
    for layer, y, edge, keys, walls in (("hall1", 1200, 1600, "NESW", True), ("hall2", 2400, 1200, "NESW", True), ("hall3", 3500, 800, "NESW", True),
                                        ("arena1", 1800, 1600, "WS", False), ("arena2", 3000, 1200, "WS", False), ("crown", 4100, 800, "WS", False)):
        for key in keys:
            at = frame(TOWERS[key])
            foot, top, end = (edge - 70, edge, edge + 40) if walls else (edge - 40, edge + 30, edge + 40)
            up = [(*at(top, s), y + 20) for s in (-120, 120)] + [(*at(end, s), y + 20) for s in (-120, 120)]
            low = [(*at(a, s), y) for a in (foot, end) for s in (-120, 120)]
            d.put(layer, hull(w, [(x, h, z) for x, z, h in up + low], DARK))


# ---- #10, #11, #12, #15 ------------------------------------------------------------------------------

def block(d):
    for b, lo, hi in d.pieces("arena1"):
        if lo == (-1100, 1800, 1350) and hi == (-700, 1910, 1450):
            sides = [next(t.tex for t, (n, _) in zip(d.solids[id(b)].sides, d.solids[id(b)].planes) if (n[1] > 0.7) == up) for up in (True, False)]
            top, side = (int(t[-4:], 16) for t in sides)
            d.layers["arena1"].brushes.remove(b)
            d.put("arena1", d.w.box((-1100, 1800, 1120), (-700, 1910, 1220), side, top=top))
            return
    raise SystemExit("the flying block is gone already")


def pads(d):
    w = d.w
    old = lambda s: s.hi[1] - s.lo[1] <= 3 and any(t.tex[-4:] in ("0DA7", "095C") for t in s.sides)
    for e in d.f.entities:
        if e.cls == "pd_detail":
            e.brushes = [b for b in e.brushes if not old(d.m._solid(b, 0))]
    d.f.entities[:] = [e for e in d.f.entities if e.cls != "pd_detail" or e.brushes]
    targets = {e.get("targetname"): e for e in d.f.entities if e.get("targetname")}
    hide = lambda n: "skip" if n[1] < -0.9 else None
    made = []
    for e in d.f.entities:
        if e.cls not in ("pd_teleport", "pd_jumppad"):
            continue
        x, y, z = e.origin()
        if e.cls == "pd_jumppad":                          # wholly on its balcony, which ends at z = -500
            x, z = x - 20, z + 40
            e.props["origin"] = f"{-x / 2.5:g} {z / 2.5:g} {y / 2.5:g}"
        if e.cls == "pd_teleport":
            tex, cuts, way = TELEPORTER, [115] * 4, (0.0, 1.0)
        else:
            t = targets[e.get("target")].origin()          # the arrows: along the nearest axis, to match the balcony
            way = (math.copysign(1.0, t[0] - x), 0.0) if abs(t[0] - x) > abs(t[2] - z) else (0.0, math.copysign(1.0, t[2] - z))
            tex, cuts = JUMP_PAD, [140] * 4
        rim = [(x + a, z + b) for a, b in octagon(80, [c * 80 / 75 for c in cuts])]
        plate = [(x + a, z + b) for a, b in octagon(70, [c * 70 / 75 for c in cuts])]
        made.append((lay(w, hull(w, [(a, y, b) for a, b in rim] + [(a, y + 6, b) for a, b in plate], DARK, top=tex, faces=hide),
                         tex, (-way[1], way[0]), way, (x, z), 160)))
    d.details("ways", made)
    return len(made)


def pit(d):
    w = d.w
    for b, lo, hi in d.pieces("abyss"):
        if hi[1] == 0 and hi[0] - lo[0] > 6000:
            for s, (n, _) in zip(d.solids[id(b)].sides, d.solids[id(b)].planes):
                if n[1] > 0.7:
                    d.repaint(s, n, ACID)
            lay(w, b, ACID, (1.0, 0.0), (0.0, 1.0), (0, 0), 800)
    d.w.f, d.w.layers = d.f, d.layers
    for x, z in ((0, 0), (1500, 1500), (-1500, 1500), (-1500, -1500), (1500, -1500)):       # its light, from below
        d.w.entity("abyss", "pd_light", origin=f"{-x / 2.5:g} {z / 2.5:g} 60", _color="90 255 70", radius=1700)
    for e in d.f.entities:                                 # room for the new pieces among the 16,666 triangles
        if e.cls == "pd_room" and e.get("name") in ("hall1", "hall2"):
            e.props["pd_cell"] = "480"
    d.f.world.props["pd_glow"] = f"{ACID:04X} {TELEPORTER:04X} {JUMP_PAD:04X}"


# ---- the simulants and the watchtowers' ladders --------------------------------------------------------

def ladders(d):
    """Every storey has a door, so the simulants leave the ladders alone. Only the topmost of each
    tower keeps its way down: a perch has no door."""
    for e in d.f.entities:
        if e.cls == "pd_ladder" and e.get("bots") == "down" and d.m._boxes(e)[0].lo[1] < 4100:
            e.props["bots"] = "0"


if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "tower.map")
    d = Round(path)
    split_rails(d)
    ring1(d)
    diamonds(d)
    doorways(d)
    block(d)
    print(pads(d), "pads")
    pit(d)
    ladders(d)
    d.f.save(path)
    print("changed; now: python tools\\maps\\fit.py", path)
