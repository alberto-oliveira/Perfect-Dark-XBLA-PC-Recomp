"""Map scripts: describe a map with rooms, openings and solids; get faces.

A map is a set of ROOMS: axis-aligned boxes of open space. Rooms touching
each other on a face can share an OPENING (a doorway, or a hole in a floor
to the room below): the opening is cut out of both rooms' faces and becomes
a PORTAL, so the game draws a room only when the camera can see into it
through its openings. Inside a room, SOLIDS add geometry: blocks (pillars,
crates, platforms), ramps and stairs.

Coordinates are PD units (1 unit ~ 1 cm); y is up. A player is about 160
units tall (eyes ~ 160 above the floor when standing) and fits through
~100 units wide; the game's floors are usually 250-450 units apart.

Example (tools/maps/maps/hello.py):

    m = Map("Hello Room")
    hall = m.room("hall", (-800, 0, -800), (800, 400, 800),
                  floor=0x723, wall=0x24F, ceiling=0x960)
    hall.light((0, 350, 0), (255, 240, 220), 1500)
    hall.block((-100, 0, -100), (100, 120, 100), tex=0x186)
    m.spawn((-600, 0, -600), 45)
    m.weapon((0, 0, 500))

Faces are convex polygons whose corners run counter-clockwise seen from the
side that is drawn (the game culls back faces; N64 convention, checked on
the vanilla floors).
"""
import math

# Collision kinds of a face (the tiles file's flags are chosen from these).
FLOOR, WALL, NOCOLLIDE = "floor", "wall", None
LADDER = "ladder"     # a wall you climb (tile flags 0x5E, as Warehouse's ladder)
BARRIER = "barrier"   # an invisible wall on a room's open side: stops people, not bullets

AXES = {"x": 0, "y": 1, "z": 2}


def _sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def _cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def _dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _norm(v):
    n = math.sqrt(_dot(v, v)) or 1.0
    return (v[0] / n, v[1] / n, v[2] / n)


class Face:
    """A convex polygon to draw and/or collide with."""

    def __init__(self, pts, tex, normal, collide, room, kind, step=False, die=False, floortype=0, uv=None,
                 texmap=None):
        self.normal = _norm(normal)
        # uv: (texels per unit, origin point) for a face mapped on its own (a ladder:
        # one texture width across); None = the map's density from the world origin.
        self.uv = uv
        # texmap: the texture's own placement, ((x, y, z, offset) for s, the same for t) in
        # texels: a side of a .map file, as it was set in TrenchBroom (pdmap/mapsource.py).
        self.texmap = texmap
        # Put the corners counter-clockwise as seen from the normal's side.
        if len(pts) >= 3 and _dot(_cross(_sub(pts[1], pts[0]), _sub(pts[2], pts[0])), self.normal) < 0:
            pts = list(reversed(pts))
        self.pts = [tuple(p) for p in pts]
        self.tex = tex
        self.collide = collide
        self.room = room
        self.kind = kind
        self.step = step
        self.die = die
        self.floortype = floortype
        self.detail = False              # only drawn: you walk through it
        self.thin = False                # a rail, a post: too thin to cast a shadow (pdmap/bake.py)


def _side_letter(axis, sign):
    """A room wall's letter for Map.room(open_sides=...)."""
    return {(0, 1): "e", (0, -1): "w", (2, 1): "n", (2, -1): "s"}.get((axis, sign), "")


def fit_texture(lo, hi, axis, sign, tex, repeats=(1, 1)):
    """Face.texmap that puts the texture `repeats` times over the rect lo..hi, upright and
    reading the right way round for someone facing it (axis, sign: the side it is seen from)."""
    w, h = _texture_size(tex)
    # s runs to the viewer's right, t down. The game's world is a mirror image of a usual
    # one: facing north (+z), +x is on your left.
    if axis == 1:
        (sa, sd), (ta, td) = (0, -1), (2, -1)
    else:
        (sa, sd), (ta, td) = ((2, -sign) if axis == 0 else (0, sign)), (1, -1)
    out = []
    for (a, d), texels in (((sa, sd), w * repeats[0]), ((ta, td), h * repeats[1])):
        k = texels / (hi[a] - lo[a]) * d
        row = [0.0, 0.0, 0.0, -k * (lo[a] if d > 0 else hi[a])]
        row[a] = k
        out.append(tuple(row))
    return tuple(out)


def _texture_size(tex, _sizes={}):
    """A texture's size in texels (the N64's, which texture coordinates count in)."""
    if not _sizes:
        from . import materials
        _sizes.update({t: tuple(m["n64"]) for t, m in materials.load().items() if m.get("n64")})
    return _sizes.get(tex, (32, 32))


def _on_floor(f, x, y, z):
    """Is (x, z) on flat floor face f at height y?"""
    if any(abs(p[1] - y) > 1 for p in f.pts):
        return False
    xs = [p[0] for p in f.pts]
    zs = [p[2] for p in f.pts]
    return min(xs) <= x <= max(xs) and min(zs) <= z <= max(zs)


# ---- rectangles -------------------------------------------------------------

def subtract(rect, holes):
    """rect = (u0, v0, u1, v1) minus holes (same form) -> list of rects covering
    the rest. Cuts at every hole edge, keeps the cells outside all holes, then
    merges cells back into larger rectangles."""
    u0, v0, u1, v1 = rect
    holes = [(max(h[0], u0), max(h[1], v0), min(h[2], u1), min(h[3], v1)) for h in holes]
    holes = [h for h in holes if h[0] < h[2] and h[1] < h[3]]
    if not holes:
        return [rect]
    us = sorted({u0, u1, *[h[0] for h in holes], *[h[2] for h in holes]})
    vs = sorted({v0, v1, *[h[1] for h in holes], *[h[3] for h in holes]})
    cells = []
    for j in range(len(vs) - 1):
        row = []
        for i in range(len(us) - 1):
            cu, cv = (us[i] + us[i + 1]) / 2, (vs[j] + vs[j + 1]) / 2
            inside = any(h[0] <= cu <= h[2] and h[1] <= cv <= h[3] for h in holes)
            if not inside:
                # merge with the previous cell in this row when adjacent
                if row and row[-1][2] == us[i]:
                    row[-1] = (row[-1][0], vs[j], us[i + 1], vs[j + 1])
                else:
                    row.append((us[i], vs[j], us[i + 1], vs[j + 1]))
        cells.append(row)
    # merge rows: a rect continues upward if the next row has the same u-span
    out = []
    open_rects = {}
    for row in cells:
        nxt = {}
        for r in row:
            key = (r[0], r[2])
            if key in open_rects and open_rects[key][3] == r[1]:
                prev = open_rects.pop(key)
                nxt[key] = (prev[0], prev[1], prev[2], r[3])
            else:
                nxt[key] = r
        out.extend(open_rects.values())
        open_rects = nxt
    out.extend(open_rects.values())
    return out


def split(rect, size):
    """Cut a rect into pieces at most `size` wide (for vertex lighting)."""
    u0, v0, u1, v1 = rect
    nu = max(1, math.ceil((u1 - u0) / size))
    nv = max(1, math.ceil((v1 - v0) / size))
    out = []
    for i in range(nu):
        for j in range(nv):
            out.append((u0 + (u1 - u0) * i / nu, v0 + (v1 - v0) * j / nv,
                        u0 + (u1 - u0) * (i + 1) / nu, v0 + (v1 - v0) * (j + 1) / nv))
    return out


def plane_pts(axis, coord, rect):
    """Corners of a rect lying on plane axis = coord; rect in the other two
    axes (in x, y, z order)."""
    i, j = [a for a in range(3) if a != axis]
    out = []
    for (u, v) in ((rect[0], rect[1]), (rect[2], rect[1]), (rect[2], rect[3]), (rect[0], rect[3])):
        p = [0.0, 0.0, 0.0]
        p[axis], p[i], p[j] = coord, u, v
        out.append(tuple(p))
    return out


def _clip(poly, k, bound, keep):
    """Sutherland-Hodgman: clip polygon poly = [(x, z, cut)] to the half plane
    keep * (p[k] - bound) >= 0 (k: 0 = x, 1 = z). cut marks an edge that starts
    at that corner and lies on a clipping line."""
    out = []
    n = len(poly)
    for i in range(n):
        p, q = poly[i], poly[(i + 1) % n]
        pin = keep * (p[k] - bound) >= 0
        qin = keep * (q[k] - bound) >= 0
        if pin:
            out.append(p)
        if pin != qin:
            t = (bound - p[k]) / (q[k] - p[k])
            x = (p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t)
            # Leaving the half plane: the edge from here runs along the clipping
            # line (to where the outline comes back in): a cut. Coming back in:
            # the edge from here is the rest of the original edge p-q.
            out.append((x[0], x[1], True if pin else p[2]))
    return out


# ---- the map ------------------------------------------------------------------

class Light:
    def __init__(self, pos, colour, radius):
        self.pos, self.colour, self.radius = pos, colour, radius


# Rooms may stand apart by up to this much (a wall's or a floor slab's thickness):
# an opening between them then runs through the wall as a short tunnel.
MAX_WALL = 120


class Opening:
    """A hole between two rooms: a rect on the plane axis = coord.

    Rooms either touch (near == coord) or stand a wall's thickness apart along
    `axis`. Then the opening is a short tunnel through the wall from the near
    room's face (`near`, owned by room `owner`) to the far room's face
    (`coord`), and the PORTAL lies on the far face: a player in the tunnel is
    in the owner room."""

    def __init__(self, a, b, axis, coord, rect, near=None, owner=None):
        self.a, self.b, self.axis, self.coord, self.rect = a, b, axis, coord, rect
        self.near = coord if near is None else near
        self.owner = owner or a

    def polygon(self):
        return plane_pts(self.axis, self.coord, self.rect)

    def plane_of(self, r):
        """The plane (on self.axis) where room r has this hole."""
        return self.near if r is self.owner else self.coord


class Room:
    def __init__(self, m, name, lo, hi, floor, wall, ceiling, ambient, floortype, lit, wall_lower=None,
                 open_sides=""):
        self.map, self.name = m, name
        self.lo, self.hi = tuple(lo), tuple(hi)
        self.floor_tex, self.wall_tex, self.ceiling_tex = floor, wall, ceiling
        self.wall_lower = wall_lower   # (texture, height): the walls' lower band, or None
        self.ambient = ambient
        self.floortype = floortype
        self.lights = []
        self.solids = []       # (kind, args)
        self.index = 0         # bg room number, set by Map.rooms order (1-based)
        self.lit = lit         # vertex light strength scale (1 = normal)
        self.layer = None      # to_map.py: the layer for its pieces (None = one named after it)
        self.cell = None       # its own max piece size for lighting (None = the map's)
        self.open_sides = open_sides  # walls left out ("n", "s", "e", "w"): see Map.room

    def light(self, pos, colour=(255, 245, 230), radius=1200):
        self.lights.append(Light(tuple(pos), colour, radius))
        return self

    def block(self, lo, hi, tex=None, top=None, die=False, collide=True, skip=()):
        """A solid box (pillar, crate, platform). Its top is walkable floor.
        Faces lying on the room's own walls, floor or ceiling are left out
        (never seen), so a box can stand against a wall (a pilaster) or hang
        from the ceiling (a beam: its bottom is drawn). collide=False: drawn
        only (beams and girders overhead). skip: faces to leave out, as
        (axis, sign) pairs: where a block cut at a room boundary carries on
        in the next room (Map.place_block)."""
        self.solids.append(("block", dict(lo=tuple(lo), hi=tuple(hi), tex=tex or self.wall_tex,
                                          top=top or tex or self.floor_tex, die=die, collide=collide,
                                          skip=tuple(skip))))
        return self

    def slab(self, pts, y, thick, tex=None, top=None, cut=()):
        """A flat slab of any convex outline: pts = its corners (x, z) in order,
        its top at y (walkable floor), `thick` deep. Its edges are walls, its
        underside is drawn only. cut: the indices of edges (pts[i] to
        pts[i + 1]) whose side is left out: where the slab carries on in the
        next room (Map.place_slab). For floors that aren't axis-aligned (the
        Tower's diamond rings)."""
        self.solids.append(("slab", dict(pts=[tuple(p) for p in pts], y=y, thick=thick, tex=tex or self.wall_tex,
                                         top=top or tex or self.floor_tex, cut=tuple(cut))))
        return self

    def ramp(self, lo, hi, up="+x", tex=None, top=None, stairs=False, step=25, back=None, thick=None):
        """A wedge rising from lo's y to hi's y towards `up` (+x, -x, +z, -z).
        With stairs=True it is drawn as steps (collision is still the slope).
        back: the wall under its high end. None (default) = only when no floor
        carries on at the top (a wall whose top is a floor's edge stops the
        bots there); True/False to choose.
        thick: a SLAB of that thickness instead of a solid wedge, for a ramp
        hanging in the air between two ledges (an open atrium): its underside
        is drawn, parallel to the slope, and there is no wall under it."""
        self.solids.append(("ramp", dict(lo=tuple(lo), hi=tuple(hi), up=up, tex=tex or self.wall_tex,
                                         top=top or tex or self.floor_tex, stairs=stairs, step=step, back=back,
                                         thick=thick)))
        return self

    def pit(self, lo, hi, tex=None):
        """A deadly floor area (GEOFLAG_DIE) at the given rect (y = lo's y)."""
        self.solids.append(("pit", dict(lo=tuple(lo), hi=tuple(hi), tex=tex or self.floor_tex)))
        return self

    def decal(self, lo, hi, tex):
        """A patch of floor with its own texture (marks a pad, a strip...)."""
        self.solids.append(("pit", dict(lo=tuple(lo), hi=tuple(hi), tex=tex, die=False)))
        return self

    def overlay(self, lo, hi, tex, face):
        """A picture laid on a wall or a floor, drawn only: a graffiti, a stain, a grate.
        lo..hi is its rect (one axis is constant: the surface it lies on), face the side
        it is seen from ("+x", "-x", "+y", ...). The texture is fitted to it once. Use a
        see-through texture (build.is_xlu): the game draws those after the surface
        behind, so the two don't flicker."""
        self.solids.append(("overlay", dict(lo=tuple(lo), hi=tuple(hi), tex=tex, face=face)))
        return self

    def ladder(self, lo, hi, top, tex=0xE3, face=None, bots=True):
        """A ladder: a vertical rect from lo to hi (one horizontal axis is
        constant: the ladder's plane, a few units in front of a wall), climbed
        by walking into it. top = where you step off at the top (x, y = that
        floor, z); bots climb it too (a bottom and a top waypoint, linked).
        0xE3 is Warehouse's ladder (rails and a rung, see-through between).
        face: the side the climber stands on ("+x", "-x", "+z", "-z"); by
        default away from the room's nearer wall. Give it for a ladder on a
        block standing in the room (a post).
        bots=False: no waypoints, the bots leave it alone. bots="down": only a
        one-way link from the top to the foot, as a drop down the hatch it
        climbs through: the bots never go up, but one that got up there anyway
        (it walked into the ladder, or a teleporter put it there) gets down.
        (Spires: bots routed up ladders whose top is stepped off backwards
        through a hatch stalled at the foot or at the top.)"""
        lo, hi = tuple(lo), tuple(hi)
        axis = 0 if lo[0] == hi[0] else 2
        if face is not None:
            if AXES[face[1]] != axis:
                raise ValueError("ladder: face must be across the ladder's plane")
            sign = 1 if face[0] == "+" else -1
        else:
            # it faces into the room: away from the nearer wall
            sign = -1 if abs(lo[axis] - self.hi[axis]) < abs(lo[axis] - self.lo[axis]) else 1
        self.solids.append(("ladder", dict(lo=lo, hi=hi, tex=tex, axis=axis, sign=sign, top=tuple(top), bots=bots)))
        bottom = [(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2]
        bottom[axis] += sign * 70
        if bots == "down":
            self.map.drop(top, bottom)
            self.map.drops[-1]["ladder"] = True
        elif bots:
            self.map.ladders.append(dict(bottom=tuple(bottom), top=tuple(top)))
        return self

    def teleporter(self, pos, dest, facing=0, radius=60, tex=0xDA7):
        """Step on it at pos (on this room's floor) and you appear at dest
        (x, y = floor, z), facing `facing` (map degrees: 0 = +z, 90 = +x).
        Bots use it too (a one-way waypoint link)."""
        x, y, z = pos
        self.decal((x - radius, y, z - radius), (x + radius, y, z + radius), tex)
        self.map.teleports.append(dict(pos=tuple(pos), dest=tuple(dest), facing=facing, radius=radius))
        return self

    def jump_pad(self, pos, target, apex=250, radius=60, tex=0x95C):
        """Step on it and you fly to target (x, y = floor, z), `apex` units above
        the higher end. Players only (bots take other ways)."""
        x, y, z = pos
        self.decal((x - radius, y, z - radius), (x + radius, y, z + radius), tex)
        self.map.jumps.append(dict(pos=tuple(pos), target=tuple(target), apex=apex, radius=radius))
        return self


# The XBLA skyboxes a map can borrow (Map.sky), by the stage that has each one: XBLA
# draws a sky as one of 9 remastered models chosen per stage number (src/main.cpp
# PdMapSky; screenshots in docs/research/stage-files.md). Without one, open-roofed
# rooms show black.
SKIES = {
    "sunny": 0x16,        # bright day: sun glare, blue sky, a few stars
    "aurora": 0x34,       # space night with green aurora (Attack Ship)
    "sunset": 0x1C,       # orange sunset clouds (Crash Site)
    "storm_light": 0x31,  # storm clouds with a break of light (Air Force One)
    "storm": 0x21,        # grey storm clouds
    "red_night": 0x09,    # dark reddish night clouds
    "smog": 0x1D,         # brown smoggy overcast (Chicago)
    "night": 0x30,        # clear starry night (Defection)
    "blue_day": 0x45,     # blue day with clouds (Villa)
}


class Map:
    def __init__(self, name, density=0.4, cell=240):
        self.name = name
        self.rooms = []
        self.openings = []
        self.spawns = []       # (pos, facing degrees)
        self.weapons = []      # pos (location order = the weapon slots' order)
        self.settings = {}     # extra map.txt lines
        # For to_map.py, which turns a script into a TrenchBroom map: the layer that what is
        # made from here on goes to (None = its room's), and place_block's and place_slab's
        # pieces as they were asked for, before they were cut at the rooms' limits.
        self.layer = None
        self.placed = []
        self.density = density # texels per unit
        self.cell = cell       # max face piece size for lighting
        self.keep_off = []    # (x0, z0, x1, z1, y0, y1): places without waypoints for the bots
        self.glow = set()      # textures that shine by themselves: no light falls on them
        self.even_light = False  # True: cut only where the light changes (pdmap/build.py lit_pieces)
        self.objects = []      # engine mechanics: (kind, dict) for build.py / objects.py
        self.lifts = []
        self.ladders = []      # (bottom, top) waypoint pairs for the bots
        self.teleports = []    # our mechanics (src/pd_map_mechanics.h), written to map.txt
        self.jumps = []
        self.drops = []        # one-way waypoint links off an edge (Map.drop)
        self.zones = []
        self.sky = None        # a SKIES name: the sky seen through open roofs (None = black)
        self.bake = None       # a bake.Bake: shadows, a sun and corner occlusion in the vertex colours
        # Textures whose clamped directions are drawn wrapping (tiled): some clamp
        # (a band, a Skedar floor tile mapped once per face in vanilla rooms), and
        # over our bigger faces their edge texels smear into long streaks.
        self.tex_wrap = set()

    def room(self, name, lo, hi, floor, wall, ceiling=None, ambient=(70, 70, 76), floortype=2, lit=1.0,
             wall_lower=None, open_sides=""):
        """A room: a box of open space. ceiling=None leaves it open to the sky
        (Map.sky). wall_lower=(texture, height) gives the walls a lower band.
        open_sides: the walls to leave out, as letters: "n" (+z), "s" (-z),
        "e" (+x), "w" (-x). An open side shows the sky (or the void) and has
        an invisible barrier instead: nobody walks or falls out, but shots
        fly through it."""
        r = Room(self, name, lo, hi, floor, wall, ceiling, ambient, floortype, lit, wall_lower, open_sides)
        self.rooms.append(r)
        r.index = len(self.rooms)
        return r

    def connect(self, a, b, lo, hi):
        """An opening between rooms a and b where they touch. lo/hi bound the
        opening (any extra extent is clipped to both rooms' shared face)."""
        for axis in range(3):
            for first, second in ((a, b), (b, a)):
                gap = second.lo[axis] - first.hi[axis]
                if 0 <= gap <= MAX_WALL:
                    i, j = [k for k in range(3) if k != axis]
                    rect = (max(lo[i], a.lo[i], b.lo[i]), max(lo[j], a.lo[j], b.lo[j]),
                            min(hi[i], a.hi[i], b.hi[i]), min(hi[j], a.hi[j], b.hi[j]))
                    if rect[0] >= rect[2] or rect[1] >= rect[3]:
                        continue
                    # The tunnel through a wall belongs to the lower room (`first`);
                    # the portal is on the upper room's face.
                    op = Opening(a, b, axis, second.lo[axis], rect, near=first.hi[axis], owner=first)
                    self.openings.append(op)
                    return op
        raise ValueError(f"rooms {a.name} and {b.name} do not touch (or no overlap for this opening)")

    def door(self, a, b, at, width=220, height=260, bottom=None, slider=False, auto=True, rusty=False, a52=False):
        """A doorway in the wall rooms a and b share: centred at `at` along the
        wall, `width` wide, from `bottom` (default: the higher of the two
        floors) up `height`. slider=True puts a sliding door in it (it closes
        the portal when shut): automatic, or with auto=False one you open by
        pressing the action button. rusty=True: a sliding door that sticks, as
        Skedar Ruins' doors (OBJFLAG3_DOOR_STICKY): while it moves it now and
        then jams with sparks, and half the time it stops dead and has to be
        pushed again. a52=True: Area 52's automatic double door instead (it
        splits across the middle, the halves opening up and down)."""
        op = self._doorway(a, b, at, width, height, bottom)
        if a52:
            # Area 52's automatic double door: it splits across the middle (the
            # top half rises, the bottom half sinks)
            self._object("door_a52", dict(opening=op))
            self._a52_frame(op, height)
        elif slider or rusty:
            self._object("door", dict(opening=op, automatic=auto and not rusty, rusty=rusty))
        return op

    def _object(self, kind, about):
        """One of the engine's mechanics, for objects.py."""
        about["layer"] = self.layer
        self.objects.append((kind, about))

    def _a52_frame(self, op, height, jamb=40, depth=20):
        """A frame round an Area 52 door, in the room whose face the door's pad is
        on. The pad must lie in a room (in the wall's middle the door wasn't drawn
        from one side), so the 20-thick door stands 10 out of that face: the
        frame's jambs and lintel hide its edges, also with the top half up."""
        r = op.a if op.a.lo[op.axis] == op.coord else op.b
        if op.axis == 0:
            y0, w0, y1, w1 = op.rect
        else:
            w0, y0, w1, y1 = op.rect
        top = min(r.hi[1], y1 + height / 2 + 20)

        def piece(a0, a1, b0, b1):
            lo, hi = [0, b0, 0], [0, b1, 0]
            lo[op.axis], hi[op.axis] = op.coord, op.coord + depth
            k = 2 if op.axis == 0 else 0
            lo[k], hi[k] = a0, a1
            r.block(tuple(lo), tuple(hi))               # in the room's wall texture
        piece(w0 - jamb, w0, y0, top)
        piece(w1, w1 + jamb, y0, top)
        if top > y1:
            piece(w0, w1, y1, top)

    def glass_window(self, a, b, at, width, height, bottom, unbreakable=False):
        """A window between rooms a and b, glazed with breakable glass
        (unbreakable=True: OBJFLAG_INVINCIBLE. NOT a bulletproof pane: it
        looks whole when shot but loses its collision, Tower step 1)."""
        op = self._doorway(a, b, at, width, height, bottom)
        self._object("glass", dict(opening=op, unbreakable=unbreakable))
        return op

    def flat_glass(self, lo, hi):
        """A breakable glass pane lying flat (a skylight), over the rect lo..hi
        at height lo[1]: Grid's glass object with its pad turned so that its
        thickness points up. Tinted and see-through (the sky shows through);
        shooting it breaks it, as in a window."""
        self._object("glass_flat", dict(lo=tuple(lo), hi=tuple(hi)))

    def glass_pane(self, lo, hi, walkable=True, unbreakable=False):
        """A free-standing breakable glass pane over the box lo..hi; it needs
        no opening or wall around it.
          flat (lo[1] == hi[1]): a floor you can walk on, Grid's glass floor
            object (model 0xE3). Shoot it and it breaks: whoever stands on it
            falls. walkable=False keeps the bots off it.
          upright (lo and hi share x or z): a pane of window glass (a railing
            or a screen), from lo[1] up to hi[1].
        unbreakable=True: OBJFLAG_INVINCIBLE. NOT bulletproof: shot, it still
        looks whole but players fall or walk through it (Tower step 1)."""
        lo, hi = tuple(lo), tuple(hi)
        flat = lo[1] == hi[1]
        if not flat and lo[0] != hi[0] and lo[2] != hi[2]:
            raise ValueError("glass_pane: flat (same y) or upright (same x or z)")
        self._object("glass_pane", dict(lo=lo, hi=hi, flat=flat, walkable=flat and walkable,
                                                unbreakable=unbreakable))

    def glass_strip(self, centre, y, length, width, angle, walkable=True, unbreakable=False):
        """A walkable glass floor pane turned about y: centred at centre = (x, z),
        at height y, `length` along the direction `angle` (map degrees: 0 = +z,
        90 = +x) and `width` across it. Grid's glass floor with its pad's
        vectors turned (the Tower's diamond rings)."""
        a = math.radians(angle)
        d = (math.sin(a), math.cos(a))                   # along the strip (x, z)
        self._object("glass_strip", dict(centre=tuple(centre), y=y, length=length, width=width, dir=d,
                                                 walkable=walkable, unbreakable=unbreakable))

    @staticmethod
    def strip_corners(centre, length, width, d):
        """The four corners (x, z) of a strip, in order round it."""
        (cx, cz), (dx, dz) = centre, d
        px, pz = -dz, dx                                 # across it
        hl, hw = length / 2, width / 2
        return [(cx + sx * hl * dx + sw * hw * px, cz + sx * hl * dz + sw * hw * pz)
                for sx, sw in ((-1, -1), (1, -1), (1, 1), (-1, 1))]

    def laser_gate(self, a, b, at, width=220, height=220, beams=4, bottom=None):
        """A doorway closed by laser beams: see and shoot through it, but
        touching it hurts and it can't be crossed."""
        op = self._doorway(a, b, at, width, height, bottom)
        self._object("laser", dict(opening=op, beams=beams))
        return op

    def lift(self, rooms, x, z, wait=(0, 200)):
        """A lift at (x, z) through 2 to 4 rooms stacked on top of each other
        (`rooms`, bottom first): a hole in each upper room's floor and a
        platform stopping at every room's floor. wait = where the bots wait
        for it on each floor, as (dx, dz) from the lift: one for all floors, or
        a list with one per floor. (Ravine's lift has 3 stops: the engine and
        the bots handle up to 4.)"""
        from .objects import LIFT_HALF_X, LIFT_HALF_Z
        if not 2 <= len(rooms) <= 4:
            raise ValueError("lift: 2 to 4 rooms")
        waits = list(wait) if isinstance(wait[0], (tuple, list)) else [wait] * len(rooms)
        hx, hz = LIFT_HALF_X + 25, LIFT_HALF_Z + 25
        for lower, upper in zip(rooms, rooms[1:]):
            y = upper.lo[1]
            self.connect(lower, upper, (x - hx, y, z - hz), (x + hx, y, z + hz))
        # stops: where the platform stands at each floor; exclude: (x0, z0, x1, z1),
        # the shaft, where no generated waypoints go
        self.lifts.append(dict(stops=[(x, r.lo[1], z) for r in rooms], waits=waits,
                               exclude=(x - hx, z - hz, x + hx, z + hz)))

    def lift_at(self, x, z, ys, wait=(0, 200), half=None):
        """A platform lift at (x, z) stopping at the heights ys (2 to 4, bottom
        first) in open space: no rooms to cut holes through (a shaft that is
        all air, as the Tower's lift towers, built from blocks). wait = where
        the bots wait at each stop, (dx, dz) from the lift: one for all stops
        or one per stop, where a stop boarded from several sides gives a list
        of them. half = (half x, half z) of the platform."""
        from .objects import LIFT_HALF_X, LIFT_HALF_Z
        if not 2 <= len(ys) <= 4:
            raise ValueError("lift_at: 2 to 4 stops")
        waits = list(wait) if isinstance(wait[0], (tuple, list)) else [wait] * len(ys)
        hx, hz = half or (LIFT_HALF_X, LIFT_HALF_Z)
        self.lifts.append(dict(stops=[(x, y, z) for y in ys], waits=waits, half=(hx, hz),
                               exclude=(x - hx - 25, z - hz - 25, x + hx + 25, z + hz + 25)))

    def join_open(self, rooms):
        """Open every face two of these rooms share where they touch (no wall
        between): open air made of several boxes, an arena's open edge. Each
        pair gets one opening over their whole common face."""
        out = []
        for i, a in enumerate(rooms):
            for b in rooms[i + 1:]:
                for axis in range(3):
                    if a.hi[axis] == b.lo[axis]:
                        lower, upper = a, b
                    elif b.hi[axis] == a.lo[axis]:
                        lower, upper = b, a
                    else:
                        continue
                    i_, j_ = [k for k in range(3) if k != axis]
                    rect = (max(a.lo[i_], b.lo[i_]), max(a.lo[j_], b.lo[j_]),
                            min(a.hi[i_], b.hi[i_]), min(a.hi[j_], b.hi[j_]))
                    if rect[0] < rect[2] and rect[1] < rect[3]:
                        op = Opening(lower, upper, axis, upper.lo[axis], rect)
                        self.openings.append(op)
                        out.append(op)
        return out

    def place_block(self, lo, hi, rooms=None, **kw):
        """A block anywhere: put into each of `rooms` (default: all) it
        crosses, cut at their boundaries. The cut faces are left out (it
        carries on in the next room)."""
        lo, hi = [min(a, b) for a, b in zip(lo, hi)], [max(a, b) for a, b in zip(lo, hi)]
        placed = False
        self.placed.append(("block", dict(lo=lo, hi=hi, **kw), self.layer, rooms))
        for r in rooms or self.rooms:
            ilo = [max(lo[k], r.lo[k]) for k in range(3)]
            ihi = [min(hi[k], r.hi[k]) for k in range(3)]
            if any(ilo[k] >= ihi[k] for k in range(3)):
                continue
            skip = [(k, -1) for k in range(3) if ilo[k] > lo[k]] + [(k, 1) for k in range(3) if ihi[k] < hi[k]]
            r.block(tuple(ilo), tuple(ihi), skip=skip, **kw)
            r.solids[-1][1]["placed"] = True
            placed = True
        if not placed:
            raise ValueError(f"place_block: {lo}..{hi} is in no room")

    def place_slab(self, pts, y, thick, rooms=None, **kw):
        """A convex slab (Room.slab) anywhere: its outline is clipped to each
        of `rooms` (default: all) it crosses; the edges made by the clipping
        are left out (it carries on in the next room)."""
        placed = False
        self.placed.append(("slab", dict(pts=pts, y=y, thick=thick, **kw), self.layer, rooms))
        for r in rooms or self.rooms:
            if not (r.lo[1] < y <= r.hi[1] or r.lo[1] < y - thick < r.hi[1]):
                continue
            poly = [(x, z, False) for x, z in pts]       # (x, z, the edge FROM here is a cut)
            for axis, bound, keep in ((0, r.lo[0], 1), (0, r.hi[0], -1), (2, r.lo[2], 1), (2, r.hi[2], -1)):
                poly = _clip(poly, 0 if axis == 0 else 1, bound, keep)
                if len(poly) < 3:
                    break
            if len(poly) < 3:
                continue
            r.slab([(p[0], p[1]) for p in poly], y, thick, cut=[i for i, p in enumerate(poly) if p[2]], **kw)
            r.solids[-1][1]["placed"] = True
            placed = True
        if not placed:
            raise ValueError(f"place_slab: {pts} at {y} is in no room")

    def elevator(self, rooms, x, z, sides, axis="z", wait=160, tex=None, speed=1.0):
        """Grid's enclosed elevator at (x, z) through 2 to 4 stacked rooms (bottom
        first): a cab (2.64 x 3 m, 2.25 m high) in a shaft. The shaft's walls are
        blocks standing in each room, from its floor to its ceiling (the next
        room's floor slab); each stop has a doorway with Grid's sliding double
        door, which the game opens only while the cab is there. sides[k] = the
        side of the shaft stop k's doorway is on, "+" or "-" along `axis` ("z":
        the doors face north/south, "x": east/west); None: the shaft only passes
        through that room (closed, no stop: the Tower's arenas), so `rooms` can
        be longer than the 4 stops the engine takes. The bots wait `wait` units
        in front of each doorway and ride it. speed: times Grid's cab speed and
        acceleration (a tall shaft: Grid's pace took 35 s up the Tower)."""
        from .objects import CAB_HALF_ACROSS, CAB_HALF_ALONG, CAB_HEIGHT, LIFT_DOOR_HALF, LIFT_DOOR_HEIGHT
        nstops = len([sd for sd in sides if sd is not None])
        if not 2 <= nstops <= 4 or len(sides) != len(rooms):
            raise ValueError("elevator: 2 to 4 stops, one side (or None) per room")
        ax = AXES[axis]
        ac = 0 if ax == 2 else 2                       # the across axis
        c = {0: x, 2: z}
        ha, hl = CAB_HALF_ACROSS + 8, CAB_HALF_ALONG + 5   # the shaft's inside
        T = 20                                         # its walls
        DW = 40                                        # the doorway's end: deeper
        # the doors' plane: the middle of the doorway's end, so a door half,
        # open or shut, is inside the wall (in its 20-unit-thin wall at Grid's
        # 159 an open half stood in front of the jamb, seen from the cab)
        plane = hl + DW / 2
        wing = 2 * LIFT_DOOR_HALF + 20                 # an open half slides out to 2 x LIFT_DOOR_HALF

        def box(a0, a1, l0, l1, y0, y1):
            lo, hi = [0, y0, 0], [0, y1, 0]
            lo[ac], hi[ac] = c[ac] + a0, c[ac] + a1
            lo[ax], hi[ax] = c[ax] + l0, c[ax] + l1
            return tuple(lo), tuple(hi)
        for k, r in enumerate(rooms):
            y0 = r.lo[1]
            top = k + 1 == len(rooms)
            # up to the ceiling; the top stop's shaft is a hut with a roof
            y1 = min(r.hi[1], y0 + CAB_HEIGHT + 60) if top else r.hi[1]
            tex_ = tex or r.wall_tex
            if sides[k] is None:
                # passing through: a closed shaft, four walls from floor to ceiling
                r.block(*box(-ha - T, -ha, -hl - T, hl + T, y0, y1), tex=tex_)
                r.block(*box(ha, ha + T, -hl - T, hl + T, y0, y1), tex=tex_)
                r.block(*box(-ha, ha, -hl - T, -hl, y0, y1), tex=tex_)
                r.block(*box(-ha, ha, hl, hl + T, y0, y1), tex=tex_)
                continue
            door_sign = 1 if sides[k] == "+" else -1
            # along the axis, the shaft runs from the far end's outer face to
            # the doorway's end's inner face (hl on the door's side)
            if door_sign > 0:
                far, inner, outer = (-hl - T, -hl), hl, hl + DW
            else:
                far, inner, outer = (hl, hl + T), -hl, -hl - DW
            if top:
                r.block(*box(-wing, wing, min(far[0], outer), max(far[1], outer), y1, y1 + T), tex=tex_)
            # the two side walls, from the far end to the doorway's end
            l0, l1 = sorted((far[0] if door_sign > 0 else far[1], inner))
            r.block(*box(-ha - T, -ha, l0, l1, y0, y1), tex=tex_)
            r.block(*box(ha, ha + T, l0, l1, y0, y1), tex=tex_)
            # the far (closed) end wall
            r.block(*box(-ha, ha, far[0], far[1], y0, y1), tex=tex_)
            # the doorway's end: DW deep, as wide as an open door needs (wings past
            # the shaft's sides, so the halves slide into it), and a lintel
            l0, l1 = sorted((inner, outer))
            r.block(*box(-wing, -LIFT_DOOR_HALF, l0, l1, y0, y1), tex=tex_)
            r.block(*box(LIFT_DOOR_HALF, wing, l0, l1, y0, y1), tex=tex_)
            if y1 > y0 + LIFT_DOOR_HEIGHT:
                r.block(*box(-LIFT_DOOR_HALF, LIFT_DOOR_HALF, l0, l1, y0 + LIFT_DOOR_HEIGHT, y1), tex=tex_)
        for lower, upper in zip(rooms, rooms[1:]):
            lo, hi = box(-ha, ha, -hl, hl, upper.lo[1], upper.lo[1])
            self.connect(lower, upper, lo, hi)
        self.add_elevator(x, z, [r.lo[1] for r, sd in zip(rooms, sides) if sd is not None],
                          [sd for sd in sides if sd is not None], axis, wait, speed)

    def add_elevator(self, x, z, ys, sides, axis="z", wait=160, speed=1.0):
        """The cab, its doors and the bots' pads, in a shaft that is already there: its stops
        at the heights ys, each with its doors on side "+" or "-" along `axis`."""
        from .objects import CAB_HALF_ALONG, LIFT_DOOR_HALF
        ax = AXES[axis]
        hl, DW, wing = CAB_HALF_ALONG + 5, 40, 2 * LIFT_DOOR_HALF + 20      # as in elevator()
        plane = hl + DW / 2
        waits = []
        for sd in sides:
            w = [0.0, 0.0]
            w[0 if ax == 0 else 1] = (1 if sd == "+" else -1) * (plane + wait)
            waits.append(tuple(w))
        hx, hz = (hl + DW, wing) if ax == 0 else (wing, hl + DW)
        self.lifts.append(dict(kind="elevator", stops=[(x, y, z) for y in ys], waits=waits, axis=ax,
                               sides=[1 if sd == "+" else -1 for sd in sides], plane=plane, speed=speed, wait=wait,
                               exclude=(x - hx, z - hz, x + hx, z + hz)))

    def shuttle(self, a, b, size=(280, 160), wait=150, waits=None):
        """A moving platform (Base's lift) running back and forth between stops
        a and b, given as the platform's centre (x, y = the floor it is flush
        with, z): it bridges a gap, e.g. between the two halves of a broken
        bridge. It moves along a straight line between the stops (sideways, or
        up and sideways). size = (length along the run, width across), so the
        platform can be as wide as the bridge; place the stops so that it slides
        a little INTO each deck's end (a drawer): a platform that stops short
        leaves a gap people fall through. Nothing is cut out of the map. The
        bots wait `wait` units back from each stop's end, on the side away from
        the other stop, and ride it. (Give the two stops different heights: the
        bots seem to judge "the platform is here" by its height.)
        Sideways runs carry the bots but NOT players (the engine only carries a
        player up and down): for a gap people cross, use a lift IN the gap (the
        stops above each other, size = the gap) and give `waits`, one (dx, dz)
        from each stop's centre: where the bots wait for it on each side."""
        a, b = tuple(a), tuple(b)
        dx, dz = b[0] - a[0], b[2] - a[2]
        n = math.hypot(dx, dz) or 1.0
        ux, uz = dx / n, dz / n
        back = size[0] / 2 + wait
        if waits is None:
            waits = [(-ux * back, -uz * back), (ux * back, uz * back)]
        along_x = abs(dx) >= abs(dz)
        hx, hz = (size[0] / 2, size[1] / 2) if along_x else (size[1] / 2, size[0] / 2)
        self.lifts.append(dict(stops=[a, b], waits=waits, half=(hx, hz),
                               exclude=(min(a[0], b[0]) - hx, min(a[2], b[2]) - hz,
                                        max(a[0], b[0]) + hx, max(a[2], b[2]) + hz)))

    def drop(self, frm, to):
        """A place where the bots may step off an edge and drop onto the floor
        below: a ONE-WAY waypoint link from frm (on the upper floor, at its
        edge) to `to` (on the lower floor, below), each given as (x, y = the
        floor, z). Players need nothing: they just walk off."""
        self.drops.append(dict(frm=tuple(frm), to=tuple(to)))

    def zone(self, kind, lo, hi, factor):
        """A box where players move differently: kind "gravity" (factor x the
        game's gravity: 0.4 = floaty jumps and falls) or "speed" (factor x
        the walking speed)."""
        self.zones.append(dict(kind=kind, lo=tuple(lo), hi=tuple(hi), factor=factor))

    def mechanics_settings(self):
        """The map.txt lines for our mechanics (and the sky)."""
        out = {}
        if self.sky:
            out["sky"] = f"0x{SKIES[self.sky]:02X}"
        for i, t in enumerate(self.teleports, 1):
            (x, y, z), (tx, ty, tz) = t["pos"], t["dest"]
            out[f"teleport{i}"] = f"{x} {y} {z} {t['radius']} {tx} {ty} {tz} {t['facing']}"
        for i, j in enumerate(self.jumps, 1):
            (x, y, z), (tx, ty, tz) = j["pos"], j["target"]
            out[f"jump{i}"] = f"{x} {y} {z} {j['radius']} {tx} {ty} {tz} {j['apex']}"
        for i, zn in enumerate(self.zones, 1):
            out[f"zone{i}"] = f"{zn['kind']} {' '.join(str(c) for c in zn['lo'] + zn['hi'])} {zn['factor']}"
        return out

    def _doorway(self, a, b, at, width, height, bottom):
        for axis in (0, 2):
            for first, second in ((a, b), (b, a)):
                if 0 <= second.lo[axis] - first.hi[axis] <= MAX_WALL and \
                        first.lo[1] < second.hi[1] and second.lo[1] < first.hi[1]:
                    other = 2 if axis == 0 else 0
                    y0 = max(a.lo[1], b.lo[1]) if bottom is None else bottom
                    lo = [0, y0, 0]
                    hi = [0, y0 + height, 0]
                    lo[other], hi[other] = at - width / 2, at + width / 2
                    lo[axis] = hi[axis] = first.hi[axis]
                    return self.connect(a, b, lo, hi)
        raise ValueError(f"rooms {a.name} and {b.name} share no wall")

    def spawn(self, pos, facing=0):
        """A player spawn point on the floor at pos; facing in degrees (0 = +z)."""
        self.spawns.append((tuple(pos), facing))

    def weapon(self, pos, crate=(70, 0)):
        """A weapon spawn on the floor at pos (slots in the order given, at most
        16); crate = where its ammo crate goes, as an (x, z) offset from pos, or
        None. The game fills a crate from the weapon spawn listed before it."""
        crate_pos = None if crate is None else (pos[0] + crate[0], pos[1], pos[2] + crate[1])
        self.weapons.append((tuple(pos), crate_pos))

    # ---- faces ----

    def faces(self):
        out = []
        for r in self.rooms:
            out.extend(self._room_faces(r))
            for kind, a in r.solids:
                out.extend(getattr(self, "_" + kind + "_faces")(r, **a))
        for op in self.openings:
            out.extend(self._tunnel_faces(op))
        return self.drop_ramp_backs(out)

    @staticmethod
    def drop_ramp_backs(out):
        """A ramp's back wall goes when a floor carries on at its top (auto mode)."""
        floors = [f for f in out if f.collide == FLOOR and f.kind != "stairs-collision"]
        keep = []
        for f in out:
            if f.kind == "ramp-back" and getattr(f, "auto_back", False):
                cx = sum(p[0] for p in f.pts) / len(f.pts) + f.normal[0] * 20
                cz = sum(p[2] for p in f.pts) / len(f.pts) + f.normal[2] * 20
                top = max(p[1] for p in f.pts)
                if any(_on_floor(g, cx, top, cz) for g in floors):
                    continue
            keep.append(f)
        return keep

    def room_openings(self, r):
        return [op for op in self.openings if op.a is r or op.b is r]

    def _tunnel_faces(self, op):
        """The sides of an opening through a wall (or a floor slab), from the
        near face to the far one, owned by op.owner: door jambs, the lintel
        and the sill (or a shaft's four walls)."""
        if op.coord == op.near:
            return []
        r, axis = op.owner, op.axis
        i, j = [k for k in range(3) if k != axis]
        u0, v0, u1, v1 = op.rect
        faces = []
        for k, c, sign in ((i, u0, 1), (i, u1, -1), (j, v0, 1), (j, v1, -1)):
            # the side lies on plane k = c, spans the other in-plane axis and the
            # wall's depth along `axis`; it faces into the opening
            o = j if k == i else i
            olo, ohi = (v0, v1) if k == i else (u0, u1)
            pts = []
            for (a_, b_) in ((op.near, olo), (op.coord, olo), (op.coord, ohi), (op.near, ohi)):
                p = [0.0, 0.0, 0.0]
                p[axis], p[o], p[k] = a_, b_, c
                pts.append(tuple(p))
            normal = [0, 0, 0]
            normal[k] = sign
            if k == 1 and sign > 0:      # the sill / tunnel floor
                faces.append(Face(pts, r.floor_tex, tuple(normal), FLOOR, r, "floor", floortype=r.floortype))
            elif k == 1:                 # the lintel
                faces.append(Face(pts, r.wall_tex, tuple(normal), NOCOLLIDE, r, "lintel"))
            else:
                faces.append(Face(pts, r.wall_tex, tuple(normal), WALL, r, "jamb"))
        return faces

    def _room_faces(self, r):
        faces = []
        lo, hi = r.lo, r.hi
        for axis in range(3):
            for sign in (-1, 1):
                coord = lo[axis] if sign < 0 else hi[axis]
                i, j = [k for k in range(3) if k != axis]
                holes = [op.rect for op in self.room_openings(r) if op.axis == axis and op.plane_of(r) == coord]
                if axis == 1 and sign < 0:
                    # Pits and floor patches replace the floor where they are (one
                    # floor tile per spot, so the game finds the deadly one; and no
                    # two surfaces on one plane, which flicker).
                    holes += [(a["lo"][0], a["lo"][2], a["hi"][0], a["hi"][2])
                              for kind, a in r.solids if kind == "pit" and a["lo"][1] == coord]
                if axis == 1:
                    tex = r.floor_tex if sign < 0 else r.ceiling_tex
                    if tex is None:
                        continue       # no ceiling (shows black: XBLA draws no sky for our slots)
                    kind, collide = ("floor", FLOOR) if sign < 0 else ("ceiling", NOCOLLIDE)
                elif _side_letter(axis, sign) in r.open_sides:
                    tex, kind, collide = None, "barrier", BARRIER   # not drawn: the sky shows
                else:
                    tex, kind, collide = r.wall_tex, "wall", WALL
                normal = [0, 0, 0]
                normal[axis] = -sign      # faces point into the room
                for rect in subtract((lo[i], lo[j], hi[i], hi[j]), holes):
                    for rect2, tex2 in self._wall_bands(r, axis, rect, tex):
                        faces.append(Face(plane_pts(axis, coord, rect2), tex2, tuple(normal), collide, r, kind,
                                          floortype=r.floortype))
        return faces

    @staticmethod
    def _wall_bands(r, axis, rect, tex):
        """A wall rect split at the room's lower band (wall_lower), if any."""
        if axis == 1 or not r.wall_lower or tex is None:
            return [(rect, tex)]
        band_tex, height = r.wall_lower
        cut = r.lo[1] + height
        # y is the rect's first coordinate on x walls (y, z) and its second on z walls (x, y)
        yi = 0 if axis == 0 else 1
        y0, y1 = rect[yi], rect[yi + 2]
        if cut <= y0:
            return [(rect, tex)]
        if cut >= y1:
            return [(rect, band_tex)]
        lower, upper = list(rect), list(rect)
        lower[yi + 2] = cut
        upper[yi] = cut
        return [(tuple(lower), band_tex), (tuple(upper), tex)]

    def _block_faces(self, r, lo, hi, tex, top, die, collide=True, skip=(), placed=False):
        faces = []
        for axis in range(3):
            for sign in (-1, 1):
                if (axis, sign) in skip:
                    continue          # the block carries on in the next room
                coord = lo[axis] if sign < 0 else hi[axis]
                i, j = [k for k in range(3) if k != axis]
                if (sign < 0 and coord <= r.lo[axis]) or (sign > 0 and coord >= r.hi[axis]):
                    # On (or past) the room's own wall, floor or ceiling: never seen,
                    # unless an opening there shows it (a bridge railing's end in
                    # the bridge's doorway).
                    rect = (lo[i], lo[j], hi[i], hi[j])
                    if not any(op.axis == axis and op.plane_of(r) == coord and
                               op.rect[0] < rect[2] and rect[0] < op.rect[2] and
                               op.rect[1] < rect[3] and rect[1] < op.rect[3]
                               for op in self.room_openings(r)):
                        continue
                normal = [0, 0, 0]
                normal[axis] = sign       # faces point out of the block
                is_top = axis == 1 and sign > 0
                kind_collide = FLOOR if is_top else (WALL if axis != 1 else NOCOLLIDE)
                faces.append(Face(plane_pts(axis, coord, (lo[i], lo[j], hi[i], hi[j])),
                                  top if is_top else tex, tuple(normal),
                                  kind_collide if collide else NOCOLLIDE, r,
                                  "top" if is_top else "side", die=die and is_top, floortype=r.floortype))
        return faces

    def _slab_faces(self, r, pts, y, thick, tex, top, cut=(), placed=False):
        y0 = y - thick
        n = len(pts)
        cx = sum(p[0] for p in pts) / n
        cz = sum(p[1] for p in pts) / n
        faces = [Face([(x, y, z) for x, z in pts], top, (0, 1, 0), FLOOR, r, "top", floortype=r.floortype),
                 Face([(x, y0, z) for x, z in pts], tex, (0, -1, 0), NOCOLLIDE, r, "side")]
        for i in range(n):
            if i in cut:
                continue
            (x0, z0), (x1, z1) = pts[i], pts[(i + 1) % n]
            nx, nz = z1 - z0, -(x1 - x0)                 # perpendicular to the edge...
            if nx * ((x0 + x1) / 2 - cx) + nz * ((z0 + z1) / 2 - cz) < 0:
                nx, nz = -nx, -nz                        # ...pointing out of the slab
            faces.append(Face([(x0, y0, z0), (x1, y0, z1), (x1, y, z1), (x0, y, z0)], tex, (nx, 0, nz), WALL, r,
                              "side"))
        return faces

    def _ladder_faces(self, r, lo, hi, tex, axis, sign, top=None, bots=True):
        other = 2 if axis == 0 else 0
        pts = plane_pts(axis, lo[axis], (min(lo[1], hi[1]), min(lo[other], hi[other]),
                                         max(lo[1], hi[1]), max(lo[other], hi[other])) if axis == 0 else
                        (min(lo[0], hi[0]), min(lo[1], hi[1]), max(lo[0], hi[0]), max(lo[1], hi[1])))
        normal = [0, 0, 0]
        normal[axis] = sign
        width = abs(hi[other] - lo[other])
        # one texture width (64 texels) across the ladder, the same density up it
        # (a rung every 50 units on a 100-wide ladder, as Warehouse's)
        origin = (min(lo[0], hi[0]), min(lo[1], hi[1]), min(lo[2], hi[2]))
        return [Face(pts, tex, tuple(normal), LADDER, r, "ladder", uv=(64.0 / width, origin))]

    def _overlay_faces(self, r, lo, hi, tex, face):
        axis, sign = AXES[face[1]], 1 if face[0] == "+" else -1
        i, j = [k for k in range(3) if k != axis]
        normal = [0, 0, 0]
        normal[axis] = sign
        return [Face(plane_pts(axis, lo[axis], (lo[i], lo[j], hi[i], hi[j])), tex, tuple(normal), NOCOLLIDE, r,
                     "overlay", texmap=fit_texture(lo, hi, axis, sign, tex))]

    def _pit_faces(self, r, lo, hi, tex, die=True):
        # On the room's floor the floor has a hole for it (_room_faces); anywhere
        # else (a block's top) it sits a little above, so the two don't flicker.
        y = lo[1] if lo[1] == r.lo[1] else lo[1] + 1.5
        return [Face(plane_pts(1, y, (lo[0], lo[2], hi[0], hi[2])), tex, (0, 1, 0), FLOOR, r,
                     "pit" if die else "decal", die=die)]

    def _ramp_faces(self, r, lo, hi, up, tex, top, stairs, step, back=True, thick=None):
        axis = AXES[up[1]]           # the axis it rises along (0 x or 2 z)
        sign = 1 if up[0] == "+" else -1
        other = 2 if axis == 0 else 0
        y0, y1 = lo[1], hi[1]
        a0, a1 = lo[axis], hi[axis]
        low_end, high_end = (a0, a1) if sign > 0 else (a1, a0)

        def P(a, o, y):
            p = [0.0, y, 0.0]
            p[axis], p[other] = a, o
            return tuple(p)
        faces = []
        o0, o1 = lo[other], hi[other]
        slope = [P(low_end, o0, y0), P(low_end, o1, y0), P(high_end, o1, y1), P(high_end, o0, y1)]
        # the slope's normal: up and back towards the low end
        run, rise = abs(a1 - a0), (y1 - y0)
        n = [0.0, run, 0.0]
        n[axis] = -sign * rise
        if stairs:
            # Drawn as steps; collision: an invisible slope (STEP) for smooth climbing.
            faces.append(Face(slope, None, tuple(n), FLOOR, r, "stairs-collision", step=True))
            count = max(1, round(rise / step))
            for k in range(count):
                s0 = low_end + (high_end - low_end) * k / count
                s1 = low_end + (high_end - low_end) * (k + 1) / count
                h0 = y0 + rise * k / count
                h1 = y0 + rise * (k + 1) / count
                # riser (vertical, facing the low end) and tread (flat)
                riser_n = [0.0, 0.0, 0.0]
                riser_n[axis] = -sign
                faces.append(Face([P(s0, o0, h0), P(s0, o1, h0), P(s0, o1, h1), P(s0, o0, h1)], tex,
                                  tuple(riser_n), NOCOLLIDE, r, "riser"))
                faces.append(Face([P(s0, o0, h1), P(s0, o1, h1), P(s1, o1, h1), P(s1, o0, h1)], top,
                                  (0, 1, 0), NOCOLLIDE, r, "tread"))
                for o, on in ((o0, -1), (o1, 1)):
                    side_n = [0.0, 0.0, 0.0]
                    side_n[other] = on
                    if h1 > y0:
                        faces.append(Face([P(s0, o, y0), P(s1, o, y0), P(s1, o, h1), P(s0, o, h1)], tex,
                                          tuple(side_n), NOCOLLIDE, r, "stair-side"))
        else:
            faces.append(Face(slope, top, tuple(n), FLOOR, r, "ramp"))
        if thick:
            # A slab: the underside (the slope moved down by `thick`), its two
            # long edges and its low end. The high end meets a ledge's edge.
            under = [(p[0], p[1] - thick, p[2]) for p in slope]
            faces.append(Face(under, tex, tuple(-v for v in n), NOCOLLIDE, r, "ramp-under"))
            # Each long edge in short pieces: the game tests a wall tile against
            # its whole height range, so one slanted strip from y0 to y1 was an
            # invisible wall under the ramp's high part. A piece rises <= 40.
            pieces = max(1, math.ceil((y1 - y0) / 40))
            for o, on in ((o0, -1), (o1, 1)):
                side_n = [0.0, 0.0, 0.0]
                side_n[other] = on
                for k in range(pieces):
                    sa = low_end + (high_end - low_end) * k / pieces
                    sb = low_end + (high_end - low_end) * (k + 1) / pieces
                    ya = y0 + (y1 - y0) * k / pieces
                    yb = y0 + (y1 - y0) * (k + 1) / pieces
                    faces.append(Face([P(sa, o, ya - thick), P(sb, o, yb - thick), P(sb, o, yb),
                                       P(sa, o, ya)], tex, tuple(side_n), WALL, r, "ramp-side"))
            end_n = [0.0, 0.0, 0.0]
            end_n[axis] = -sign
            if y0 - thick > r.lo[1]:
                faces.append(Face([P(low_end, o0, y0 - thick), P(low_end, o1, y0 - thick), P(low_end, o1, y0),
                                   P(low_end, o0, y0)], tex, tuple(end_n), WALL, r, "ramp-end"))
            return faces
        # The two sides (triangles) and the high end, as walls.
        for o, on in ((o0, -1), (o1, 1)):
            side_n = [0.0, 0.0, 0.0]
            side_n[other] = on
            faces.append(Face([P(low_end, o, y0), P(high_end, o, y0), P(high_end, o, y1)],
                              None if stairs else tex, tuple(side_n), WALL, r, "ramp-side"))
        if back is not False:
            back_n = [0.0, 0.0, 0.0]
            back_n[axis] = sign
            f = Face([P(high_end, o0, y0), P(high_end, o1, y0), P(high_end, o1, y1),
                      P(high_end, o0, y1)], tex, tuple(back_n), WALL, r, "ramp-back")
            f.auto_back = back is None   # Map.faces() drops it if a floor carries on at the top
            faces.append(f)
        return faces
