"""A Map (geom.py) read from a TrenchBroom .map file.

The builder, the light, the simulants' paths and the checks don't know the difference: this
fills the same rooms, openings, objects and faces that a map script does.

How a .map describes a stage (trenchbroom/pd.fgd lists every entity and its settings):
  ordinary pieces    walls, floors, props: drawn, and solid
  pd_room            a box: the unit the game draws and lights. Pieces may run through several
  pd_detail          pieces that are drawn but not solid, and hide nothing behind them
  texture pd/barrier an invisible wall: stops people, not shots
  texture pd/ramp    an invisible slope laid over stairs: people walk up it smoothly
  texture pd/skip    a side nobody ever sees: not drawn
  pd_door, pd_glass, pd_laser, pd_lift, pd_ladder, pd_teleport, pd_jumppad, pd_zone,
  pd_deadly, pd_light, pd_sun, pd_spawn, pd_weapon, pd_note
The doorways, windows and hatches between rooms (the game's portals) are not drawn by
anyone: they are found, wherever two rooms touch and no piece is in between.
"""
import json
import math
import os

from . import brushes, materials
from .bake import Bake
from .brushes import Solid, unit, dot
from .geom import Map, Opening, Light, Face, FLOOR, WALL, BARRIER, LADDER, NOCOLLIDE, SKIES
from .mapfile import MapFile, UNIT, to_game, dir_to_game, numbers

SIZES = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data", "texsizes.json")
THIN = 30            # cm: a piece that is only drawn and thinner than this casts no shadow
STEP = 45            # cm: the highest step the stairs under a pd/ramp may have
FACES = {"north": (2, 1), "south": (2, -1), "east": (0, 1), "west": (0, -1)}     # axis, sign


def _problem(text, at=None, room=None):
    return dict(kind="map", text=text, at=None if at is None else [round(c, 1) for c in at], normal=None, room=room)


def _flag(e, key, default):
    return e.get(key, default) not in ("0", "", "no", "false")


def _facing(e):
    """TrenchBroom's angle (0 = +x in its view, counter-clockwise) -> ours (0 = north, 90 = east)."""
    return (e.num("angle") - 90) % 360


class MapFromFile(Map):
    def __init__(self, path):
        self.file = f = MapFile.load(path)
        w = f.world
        super().__init__(w.get("pd_name") or os.path.splitext(os.path.basename(path))[0],
                         cell=w.num("pd_cell", 240))
        self.sky = w.get("pd_sky") or None
        if self.sky and self.sky not in SKIES:
            raise ValueError(f"pd_sky \"{self.sky}\": use one of {', '.join(SKIES)}")
        self.problems, self.notes = [], []
        self.glow = {int(t, 16) for t in (w.get("pd_glow") or "").split()}     # textures drawn at full brightness
        self.even_light = True                             # pdmap/build.py lit_pieces
        self.whole_floors = True                           # pdmap/waypoints.py _floor_samples
        self._mats = materials.load()
        with open(SIZES, encoding="utf-8") as h:
            self._png = {int(k, 16): v for k, v in json.load(h).items()}
        self.solids = []
        self._read_rooms(f)
        self._read_pieces(f)
        for a, b, axis, near, coord, rect in brushes.openings(self.rooms, [s for s in self.solids if s.role == "solid"]):
            self.openings.append(Opening(a, b, axis, coord, rect, near=near, owner=a))
        self._read_entities(f)
        self._faces, self._own = None, len(self.rooms)

    def _say(self, text, at=None):
        r = self._room_at(at) if at else None
        self.problems.append(_problem(text, at, r.name if r else None))

    # ---- rooms ----

    def _read_rooms(self, f):
        for e in f.entities:
            if e.cls != "pd_room":
                continue
            boxes = [self._solid(b, 0) for b in e.brushes]
            name = e.get("name") or f"room {len(self.rooms) + 1}"
            if len(boxes) != 1 or not boxes[0].ok or not boxes[0].box:
                self._say(f"pd_room {name}: must be one box along the axes")
                continue
            r = self.room(name, boxes[0].lo, boxes[0].hi, floor=0, wall=0, ceiling=None if _flag(e, "sky", "0") else 0,
                          ambient=numbers(e.get("ambient"), (70, 70, 76)), floortype=int(e.num("floortype", 2)),
                          lit=e.num("lit", 1.0))
            r.cell = e.num("pd_cell", 0) or None           # its own size of lighting pieces
            for o in self.rooms[:-1]:
                if all(min(r.hi[k], o.hi[k]) - max(r.lo[k], o.lo[k]) > 1 for k in range(3)):
                    self._say(f"rooms {o.name} and {r.name} overlap", [(max(r.lo[k], o.lo[k]) + min(r.hi[k], o.hi[k])) / 2 for k in range(3)])
        if not self.rooms:
            raise ValueError("the map has no pd_room")

    def _room_at(self, p):
        inside = [r for r in self.rooms if all(r.lo[k] - 1 <= p[k] <= r.hi[k] + 1 for k in range(3))]
        return min(inside, key=lambda r: math.prod(r.hi[k] - r.lo[k] for k in range(3)), default=None)

    # ---- pieces ----

    def _solid(self, brush, order, **about):
        planes, sides = [], []
        for s in brush.sides:
            a, b, c = (to_game(p) for p in s.pts)
            n = unit(brushes.cross(brushes.sub(c, a), brushes.sub(b, a)))
            if n:
                planes.append((n, dot(n, a)))
                sides.append(s)
        return Solid(planes, order, sides=sides, brush=brush, **about)

    def _read_pieces(self, f):
        order = 0
        for e in f.entities:
            if e.cls not in ("worldspawn", "func_group", "pd_detail"):
                continue
            for b in e.brushes:
                order += 1
                names = {s.tex for s in b.sides}
                role = "detail" if e.cls == "pd_detail" else "barrier" if names == {"pd/barrier"} else \
                    "ramp" if names == {"pd/ramp"} else "solid"
                clear = any(self._number(n) is not None and self._see_through(self._number(n)) for n in names)
                s = self._solid(b, order, role=role, hides=role == "solid" and not clear)
                if not s.ok:
                    self._say("a piece that isn't a closed solid was left out", to_game(b.sides[0].pts[0]))
                    continue
                self.solids.append(s)
        # the builder's own padding rooms take their textures from the rooms: any real one
        real = next((self._number(t.tex) for s in self.solids for t in s.sides if self._number(t.tex) is not None), 0)
        for r in self.rooms:
            r.floor_tex = r.wall_tex = real
            r.ceiling_tex = None if r.ceiling_tex is None else real
        # Stairs: what lies under a pd/ramp is only looked at, the ramp is walked on.
        for r in self.solids:
            if r.role == "ramp":
                top = max(r.planes, key=lambda p: p[0][1] if p[0][1] < 0.999 else -1)     # the slope
                r.slope = top[0]
                r.ignore = {id(s) for s in self.solids if s.role == "solid" and
                            all(s.lo[k] >= r.lo[k] - 2 and s.hi[k] <= r.hi[k] + (STEP if k == 1 else 2) for k in range(3))}
        self._steps = set().union(*[r.ignore for r in self.solids if r.role == "ramp"])

    @staticmethod
    def _number(name):
        """"pd/tex_0715" -> 0x715; None for the working textures (pd/skip...)."""
        return int(name[-4:], 16) if "tex_" in name else None

    def _see_through(self, tex):
        from .build import is_xlu, is_cut
        return is_xlu(tex, self._mats) or is_cut(tex, self._mats)

    # ---- the texture of a side ----

    def _texels(self, tex):
        return tuple((self._mats[tex]["n64"] if tex in self._mats else None) or (32, 32))

    def _texmap(self, side, tex):
        """Where TrenchBroom puts the picture, as Face.texmap: texels from a game point.
        It counts in the PNG's pixels, from a point p: pixel = p . axis / scale + offset."""
        size, png = self._texels(tex), self._png.get(f"{tex:04X}") or self._png.get(tex) or self._texels(tex)
        rows = []
        for axis, scale, texels, pixels in ((side.u, side.sx, size[0], png[0]), (side.v, side.sy, size[1], png[1])):
            k = texels / pixels
            f = k / (UNIT * (scale or 1.0))
            rows.append((-axis[0] * f, axis[2] * f, axis[1] * f, axis[3] * k))
        return tuple(rows)

    def _wraps(self, face):
        """Does this face run past the edge of a texture the game would smear there?"""
        m = self._mats.get(face.tex)
        if not m:
            return False
        from .build import C0_S_SHIFT, C0_T_SHIFT, C0_CLAMP
        for row, size, shift in zip(face.texmap, self._texels(face.tex), (C0_S_SHIFT, C0_T_SHIFT)):
            if (m["c0"][0] >> shift) & 3 == C0_CLAMP:
                v = [(p[0] * row[0] + p[1] * row[1] + p[2] * row[2] + row[3]) / size for p in face.pts]
                if max(v) - math.floor(min(v) + 0.02) > 1.02:
                    return True
        return False

    # ---- faces ----

    def faces(self):
        """The builder asks more than once: the slow part is done once. Rooms it adds itself
        (its padding, far away) have no pieces: their walls are made as for a script's rooms."""
        if self._faces is None:
            self._faces = self._make_faces()
        return self._faces + [f for r in self.rooms[self._own:] for f in self._room_faces(r)]

    def _make_faces(self):
        out, skipped = [], {}
        for poly, n, s, side, room in brushes.visible(self.solids, brushes.spaces(self.rooms[:self._own])):
            up = n[1] > 0.7
            if s.role == "barrier":
                if abs(n[1]) < 0.7:
                    out.append(Face(poly, None, n, BARRIER, room, "barrier"))
                continue
            if s.role == "ramp":
                out.extend(self._ramp_face(poly, n, s, room))
                continue
            tex = self._number(s.sides[side].tex)
            if tex is None:
                if s.role == "detail":                     # left out on purpose, and nothing to fall through
                    continue
                c = brushes.sub(tuple(sum(p[k] for p in poly) / len(poly) for k in range(3)), (0, 0, 0))
                old = skipped.get(room.name, (0, None))
                skipped[room.name] = (old[0] + brushes.area(poly), old[1] or c)
            c = tuple(sum(p[k] for p in poly) / len(poly) for k in range(3))
            solid = s.role == "solid" and id(s) not in self._steps
            collide = NOCOLLIDE if not solid or n[1] < -0.3 else FLOOR if up else WALL
            face = Face(poly, tex, n, collide, room, "floor" if up else "side", floortype=room.floortype,
                        die=up and any(d.holds(c, 15) for d in self._deadly),
                        texmap=self._texmap(s.sides[side], tex) if tex is not None else None)
            # a rail's or a post's shadow is narrower than what the light is worked out for
            face.detail = s.role == "detail"
            face.thin = face.detail and min(s.hi[k] - s.lo[k] for k in range(3)) < THIN
            if tex is not None and self._wraps(face):
                self.tex_wrap.add(tex)
            if collide == WALL and not self._upright(poly):
                # drawn as it is, but the game tests a wall over its whole height range:
                # a slanted edge needs short pieces, each rising little
                face.collide = NOCOLLIDE
                out.extend(Face(q, None, n, WALL, room, "side") for q in self._strips(poly, n))
            out.append(face)
        for name, (a, at) in skipped.items():
            if a > 100:
                self._say(f"{a / 1e4:.1f} m2 of sides with the texture pd/skip can be seen in {name}", at)
        for r, a in self._ladders:
            out.extend(self._ladder_faces(r, **a))
        return self.drop_ramp_backs(out)

    def _ramp_face(self, poly, n, s, room):
        if n[1] > 0.3:
            return [Face(poly, None, n, FLOOR, room, "stairs-collision", step=True, floortype=room.floortype)]
        if abs(n[1]) > 0.3:
            return []
        flat = unit((s.slope[0], 0.0, s.slope[2]))
        if flat and dot(n, flat) < -0.9:                   # the high end: goes if a floor carries on there
            f = Face(poly, None, n, WALL, room, "ramp-back")
            f.auto_back = True
            return [f]
        return [Face(q, None, n, WALL, room, "ramp-side") for q in self._strips(poly, n)]

    @staticmethod
    def _upright(poly):
        """Are all its edges level or straight up?"""
        for i, p in enumerate(poly):
            q = poly[(i + 1) % len(poly)]
            if abs(p[1] - q[1]) > 1 and math.hypot(p[0] - q[0], p[2] - q[2]) > 1:
                return False
        return True

    @staticmethod
    def _strips(poly, n, rise=40):
        """A wall with slanted edges cut into upright strips, each rising at most `rise`."""
        along = unit((n[2], 0.0, -n[0]))
        if not along or MapFromFile._upright(poly):
            return [poly]
        at = [dot(along, p) for p in poly]
        slant = max((abs(p[1] - poly[(i + 1) % len(poly)][1]) for i, p in enumerate(poly)
                     if abs(at[i] - at[(i + 1) % len(poly)]) > 1), default=0)
        count, out, rest = max(1, math.ceil(slant / rise)), [], poly
        for k in range(1, count):
            part, rest = brushes.cut(rest, along, min(at) + (max(at) - min(at)) * k / count)
            if part:
                out.append(part)
            if not rest:
                break
        return out + ([rest] if rest else [])

    # ---- everything else ----

    def _boxes(self, e):
        """An entity's pieces as solids (most have one)."""
        out = [s for s in (self._solid(b, 0) for b in e.brushes) if s.ok]
        if not out:
            self._say(f"{e.cls} without a piece", None)
        return out

    def _in_opening(self, s):
        """The opening a door or a window stands in: (opening like it, but of its own size)."""
        mid = [(s.lo[k] + s.hi[k]) / 2 for k in range(3)]
        for op in self.openings:
            i, j = [k for k in range(3) if k != op.axis]
            lo, hi = sorted((op.near, op.coord))
            if lo - 25 <= mid[op.axis] <= hi + 25 and op.rect[0] - 1 <= mid[i] <= op.rect[2] + 1 and \
                    op.rect[1] - 1 <= mid[j] <= op.rect[3] + 1 and s.hi[op.axis] - s.lo[op.axis] < 60:
                rect = (max(s.lo[i], op.rect[0]), max(s.lo[j], op.rect[1]), min(s.hi[i], op.rect[2]), min(s.hi[j], op.rect[3]))
                return Opening(op.a, op.b, op.axis, op.coord, rect, near=op.near, owner=op.owner)
        return None

    def _read_entities(self, f):
        self._deadly, self._ladders = [], []
        targets = {e.get("targetname"): e for e in f.entities if e.get("targetname")}
        for e in f.entities:
            read = getattr(self, "_" + e.cls, None) if e.cls.startswith("pd_") else None
            if read:
                try:
                    read(e, targets)
                except (KeyError, ValueError, IndexError) as x:
                    self._say(f"{e.cls}: {x}", e.origin() if e.get("origin") else None)
            elif e.cls not in ("worldspawn", "func_group", "pd_room", "pd_detail", "pd_teleport_dest", "pd_jump_dest",
                               "pd_drop_dest"):
                self._say(f"unknown entity {e.cls}", e.origin() if e.get("origin") else None)

    def _target(self, e, targets):
        t = targets.get(e.get("target"))
        if t is None:
            raise ValueError(f"its target \"{e.get('target')}\" doesn't exist")
        return t

    def _pd_door(self, e, _):
        for s in self._boxes(e):
            op = self._in_opening(s)
            if op is None:
                self._say("a pd_door stands in no opening between two rooms", s.lo)
            elif e.get("kind") == "a52":
                self.objects.append(("door_a52", dict(opening=op)))
            else:
                rusty = e.get("kind") == "rusty"
                self.objects.append(("door", dict(opening=op, automatic=_flag(e, "automatic", "1") and not rusty, rusty=rusty)))

    def _pd_laser(self, e, _):
        for s in self._boxes(e):
            op = self._in_opening(s)
            if op is None:
                self._say("a pd_laser stands in no opening between two rooms", s.lo)
            else:
                self.objects.append(("laser", dict(opening=op, beams=int(e.num("beams", 4)))))

    def _pd_glass(self, e, _):
        """A window (in an opening), a pane standing free, or a floor, straight or turned. A
        floor's glass lies at its piece's top."""
        unbreakable, walkable = _flag(e, "unbreakable", "0"), _flag(e, "walkable", "1")
        for s in self._boxes(e):
            size = [s.hi[k] - s.lo[k] for k in range(3)]
            if size[1] <= 30:                              # lying flat
                top = max((p for p in s.polys if p), key=lambda p: min(c[1] for c in p))
                if _flag(e, "skylight", "0"):
                    self.flat_glass((s.lo[0], s.hi[1], s.lo[2]), (s.hi[0], s.hi[1], s.hi[2]))
                elif s.box:
                    self.glass_pane((s.lo[0], s.hi[1], s.lo[2]), (s.hi[0], s.hi[1], s.hi[2]), walkable, unbreakable)
                elif len(top) == 4:
                    edge = [math.hypot(top[1][0] - top[0][0], top[1][2] - top[0][2]), math.hypot(top[2][0] - top[1][0], top[2][2] - top[1][2])]
                    k = 0 if edge[0] >= edge[1] else 1     # the longer edge is the strip's length
                    d = (top[k + 1][0] - top[k][0], top[k + 1][2] - top[k][2])
                    centre = (sum(p[0] for p in top) / 4, sum(p[2] for p in top) / 4)
                    self.glass_strip(centre, s.hi[1], edge[k], edge[1 - k], math.degrees(math.atan2(d[0], d[1])), walkable, unbreakable)
                else:
                    self._say("a glass floor must have four corners", s.lo)
                continue
            op = self._in_opening(s)
            if op:
                self.objects.append(("glass", dict(opening=op, unbreakable=unbreakable)))
            elif s.box:
                axis = 0 if size[0] < size[2] else 2
                lo, hi = list(s.lo), list(s.hi)
                lo[axis] = hi[axis] = (s.lo[axis] + s.hi[axis]) / 2
                self.glass_pane(tuple(lo), tuple(hi), False, unbreakable)
            else:
                self._say("upright glass must stand along the axes", s.lo)

    def _pd_lift(self, e, _):
        """Its piece is the platform (or the cab) at the first stop. stops: the floors'
        heights, as the editor shows them. waits: where the simulants wait at each stop, from
        the lift's middle ("x y", several with ";", the next stop after "|")."""
        s = self._boxes(e)[0]
        x, z = (s.lo[0] + s.hi[0]) / 2, (s.lo[2] + s.hi[2]) / 2
        ys = [c * UNIT for c in numbers(e.get("stops"))]
        if not 2 <= len(ys) <= 4:
            raise ValueError("stops: 2 to 4 heights")
        if e.get("kind") == "elevator":
            sides = e.get("sides").split() or ["+"] * len(ys)
            self.add_elevator(x, z, ys, sides, "x" if e.get("axis") == "east-west" else "z", e.num("wait", 160), e.num("speed", 1.0))
            return
        half = ((s.hi[0] - s.lo[0]) / 2, (s.hi[2] - s.lo[2]) / 2)
        if e.get("waits"):
            offset = lambda t: (lambda v: (-v[0] * UNIT, v[1] * UNIT))(numbers(t))
            waits = [[offset(t) for t in stop.split(";")] for stop in e.get("waits").split("|")]
            if len(waits) != len(ys):
                raise ValueError("waits: one group per stop, with | between them")
        else:                                              # nobody said: wherever there is floor beside it
            waits = [self._beside(x, y, z, half) for y in ys]
        self.lift_at(x, z, ys, wait=waits, half=half)

    def _beside(self, x, y, z, half):
        out = []
        for dx, dz in ((0, half[1] + 120), (0, -half[1] - 120), (half[0] + 120, 0), (-half[0] - 120, 0)):
            p = (x + dx, y - 5, z + dz)
            if any(s.role == "solid" and s.holds(p) for s in self.solids):
                out.append((dx, dz))
        return out or [(0, half[1] + 120)]

    def _pd_ladder(self, e, _):
        """A thin piece in front of a wall. face: the side the climber stands on. top: where you
        step off, from the middle of its foot. bots: 1 climb it, down = only drop down it, 0."""
        s = self._boxes(e)[0]
        axis, sign = FACES[e.get("face", "north")]
        lo, hi = list(s.lo), list(s.hi)
        lo[axis] = hi[axis] = s.hi[axis] if sign > 0 else s.lo[axis]
        mid = [(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2]
        front = list(mid)
        front[axis] += sign * 20
        room = self._room_at(front)
        if room is None:
            raise ValueError("is in no room")
        tex = next((self._number(d.tex) for d in s.sides if self._number(d.tex) is not None), 0xE3)
        self._ladders.append((room, dict(lo=tuple(lo), hi=tuple(hi), tex=tex, axis=axis, sign=sign)))
        bots = e.get("bots", "1")
        if bots != "1":
            # No path points where the ladder is climbed: a bot that only crosses the room would
            # brush it, go up without meaning to and hang in the hatch.
            a, b = list(lo), list(hi)
            a[axis], b[axis] = sorted((lo[axis], lo[axis] + sign * 140))
            a[2 - axis] -= 50
            b[2 - axis] += 50
            self.keep_off.append((a[0], a[2], b[0], b[2], lo[1] - 30, lo[1] + 30))
        if bots == "0":
            return
        step = to_game(numbers(e.get("top"))) if e.get("top") else None
        top = tuple(mid[k] + step[k] for k in range(3)) if step else \
            tuple(hi[1] if k == 1 else mid[k] - (sign * 90 if k == axis else 0) for k in range(3))
        bottom = list(mid)
        bottom[axis] += sign * 70
        if bots == "down":
            self.drop(top, tuple(bottom))
        else:
            self.ladders.append(dict(bottom=tuple(bottom), top=top))

    def _pd_teleport(self, e, targets):
        t = self._target(e, targets)
        self.teleports.append(dict(pos=self._whole(e), dest=self._whole(t), facing=round(_facing(t)), radius=round(e.num("radius", 60))))

    def _pd_jumppad(self, e, targets):
        self.jumps.append(dict(pos=self._whole(e), target=self._whole(self._target(e, targets)),
                               apex=round(e.num("apex", 250)), radius=round(e.num("radius", 60))))

    def _pd_drop(self, e, targets):
        self.drop(self._whole(e), self._whole(self._target(e, targets)))

    @staticmethod
    def _whole(e):
        return tuple(round(c) for c in e.origin())

    def _pd_zone(self, e, _):
        for s in self._boxes(e):
            self.zone(e.get("kind", "speed"), [round(c) for c in s.lo], [round(c) for c in s.hi], e.num("factor", 1.0))

    def _pd_deadly(self, e, _):
        self._deadly += self._boxes(e)

    def _pd_light(self, e, _):
        r = self._room_at(e.origin())
        if r is None:
            raise ValueError("is in no room: it lights nothing")
        r.lights.append(Light(e.origin(), tuple(numbers(e.get("_color"), (255, 245, 230))), e.num("radius", 1200)))

    def _pd_sun(self, e, _):
        """Turns the finer light on: shadows, dark corners and (with a direction) a sun."""
        d = dir_to_game(numbers(e.get("direction"))) if e.get("direction") else None
        self.bake = Bake(sun=d, sun_colour=tuple(numbers(e.get("_color"), (255, 230, 200))), sun_strength=e.num("strength", 1.0),
                         shadow_keep=e.num("shadow_keep", 0.25), ao=e.num("corners", 0.55), ao_dist=e.num("corner_size", 160.0),
                         ambient_gain=e.num("ambient", 1.0))

    def _pd_spawn(self, e, _):
        self.spawn(self._whole(e), round(_facing(e)))

    def _pd_weapon(self, e, _):
        c = e.get("crate", "-28 0")                         # the ammo crate, beside it
        crate = None if c in ("none", "0") else (lambda v: (round(-v[0] * UNIT), round(v[1] * UNIT)))(numbers(c))
        self.weapon(self._whole(e), crate)

    def _pd_note(self, e, _):
        self.notes.append(dict(at=e.origin(), text=e.get("text") or "(empty note)"))


def moved_layers(old, new):
    """Layers whose pieces moved together since the last version: in the editor it is easy to
    drag a whole room along with a crate. Returns the findings, for the checks."""
    def pieces(f):
        out = {}
        for e in f.entities:
            if e.cls in ("worldspawn", "func_group"):
                for b in e.brushes:
                    pts = [p for s in b.sides for p in s.pts]
                    lo = [min(p[k] for p in pts) for k in range(3)]
                    size = tuple(round(max(p[k] for p in pts) - lo[k], 2) for k in range(3))
                    out.setdefault(f.layer_of(e), []).append((size, tuple(round(c, 2) for c in lo)))
        return out
    a, b, out = pieces(old), pieces(new), []
    for layer, now in b.items():
        before = a.get(layer, [])
        gone, come = set(before) - set(now), set(now) - set(before)
        shifts = {}
        for size, lo in come:
            for v in {tuple(round(lo[k] - l2[k], 1) for k in range(3)) for s2, l2 in gone if s2 == size}:
                shifts[v] = shifts.get(v, 0) + 1
        if shifts:
            v, n = max(shifts.items(), key=lambda s: s[1])
            if n >= 4 and n >= 0.5 * len(before):
                g = to_game(v)
                out.append(_problem(f"the layer {layer} moved as a whole: {n} of its {len(before)} pieces, by "
                                    f"{g[0] + 0.0:.0f}, {g[1] + 0.0:.0f}, {g[2] + 0.0:.0f} cm. On purpose?", to_game(next(iter(come))[1]), layer))
    return out
