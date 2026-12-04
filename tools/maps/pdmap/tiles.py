"""The tiles file: a stage's collision (N64 tilesreset.c, collision.c).

  u32 numrooms, then u32 offsets[numrooms + 1] (from the file start; the last
  one is the end). Room r's geometry runs from offsets[r] to offsets[r + 1].
  Room numbers are the bg's; room 0 is empty.

Each piece of geometry starts with {u8 type, u8 numvertices, u16 flags}:
  type 0 TILE_I  (stage collision): +4 u16 floortype, +6..+0x0B the INDICES of
                 the vertices with the smallest/largest x, y, z, +0x0C u16
                 floorcol, +0x0E s16 vertices[n][3] in WORLD coordinates. The
                 polygon must be convex in XZ.
  type 1 TILE_F  (built at runtime for doors/lifts): 0x10 + 12n bytes
  type 2 BLOCK   0x4C bytes
  type 3 CYL     0x18 bytes
"""
from .binio import u16, s16, u32, Writer

GEO_TILE_I, GEO_TILE_F, GEO_BLOCK, GEO_CYL = 0, 1, 2, 3

# Collision flags (N64 constants.h GEOFLAG_*).
FLOOR1 = 0x0001
FLOOR2 = 0x0002
WALL = 0x0004
BLOCK_SIGHT = 0x0008
BLOCK_SHOOT = 0x0010
LIFTFLOOR = 0x0020
LADDER = 0x0040
RAMPWALL = 0x0080
SLOPE = 0x0100
UNDERWATER = 0x0200
AIBOTCROUCH = 0x0800
AIBOTDUCK = 0x1000
STEP = 0x2000
DIE = 0x4000
LADDER_PLAYERONLY = 0x8000

# Floor types: footstep sounds only.
FLOOR_DEFAULT, FLOOR_WOOD, FLOOR_STONE, FLOOR_CARPET, FLOOR_METAL, FLOOR_MUD, FLOOR_WATER, FLOOR_DIRT, FLOOR_SNOW = range(9)


class Tile:
    """A TILE_I polygon (the only kind stage files contain in practice)."""
    __slots__ = ("flags", "floortype", "floorcol", "verts", "bbox_idx", "type", "raw")

    def __init__(self, verts=None, flags=0, floortype=0, floorcol=0):
        self.type = GEO_TILE_I
        self.verts = verts or []      # [(x, y, z)] world coordinates, s16
        self.flags = flags
        self.floortype = floortype
        self.floorcol = floorcol
        self.bbox_idx = None          # stored extreme-vertex indices (None = compute)
        self.raw = None               # other geo types: kept raw

    def extremes(self):
        """Indices of the vertices with min x, min y, min z, max x, max y, max z
        (first one wins on ties, as Rare's tool seems to do; the round trip
        checks it)."""
        idx = []
        for axis in range(3):
            vals = [v[axis] for v in self.verts]
            idx.append(vals.index(min(vals)))
        for axis in range(3):
            vals = [v[axis] for v in self.verts]
            idx.append(vals.index(max(vals)))
        return idx

    def is_floor(self):
        return bool(self.flags & (FLOOR1 | FLOOR2))

    def is_wall(self):
        return bool(self.flags & WALL)

    def xz_area(self):
        """Area of the polygon seen from above (shoelace formula)."""
        a = 0.0
        n = len(self.verts)
        for i in range(n):
            x0, _, z0 = self.verts[i]
            x1, _, z1 = self.verts[(i + 1) % n]
            a += x0 * z1 - x1 * z0
        return abs(a) / 2.0


class TilesFile:
    def __init__(self):
        self.rooms = []   # list (index = room number) of [Tile]

    @classmethod
    def parse(cls, data):
        t = cls()
        n = u32(data, 0)
        offs = [u32(data, 4 + 4 * i) for i in range(n + 1)]
        t.header_pad = data[4 + 4 * (n + 1):offs[0]] if n else b""
        for r in range(n):
            o, end = offs[r], offs[r + 1]
            geos = []
            while o < end:
                typ, nv, flags = data[o], data[o + 1], u16(data, o + 2)
                if typ == GEO_TILE_I:
                    size = 0x0E + 6 * nv
                    g = Tile([(s16(data, o + 0x0E + 6 * k), s16(data, o + 0x10 + 6 * k), s16(data, o + 0x12 + 6 * k)) for k in range(nv)],
                             flags, u16(data, o + 4), u16(data, o + 0x0C))
                    g.bbox_idx = list(data[o + 6:o + 0x0C])
                else:
                    size = {GEO_TILE_F: 0x10 + 12 * nv, GEO_BLOCK: 0x4C, GEO_CYL: 0x18}[typ]
                    g = Tile(flags=flags)
                    g.type = typ
                    g.raw = data[o:o + size]
                geos.append(g)
                o += size
            t.rooms.append(geos)
        return t

    def write(self):
        w = Writer()
        n = len(self.rooms)
        w.u32(n)
        table = w.tell()
        w.raw(bytes(4 * (n + 1)))
        offs = []
        for geos in self.rooms:
            offs.append(w.tell())
            for g in geos:
                if g.raw is not None:
                    w.raw(g.raw)
                    continue
                w.u8(g.type)
                w.u8(len(g.verts))
                w.u16(g.flags)
                w.u16(g.floortype)
                for i in (g.bbox_idx if g.bbox_idx is not None else g.extremes()):
                    w.u8(i)
                w.u16(g.floorcol)
                for x, y, z in g.verts:
                    w.s16(x); w.s16(y); w.s16(z)
        offs.append(w.tell())
        for i, o in enumerate(offs):
            w.put_u32(table + 4 * i, o)
        w.pad_to(16)   # the stored files are padded to 16 bytes
        return w.bytes()

    def all_tiles(self):
        for r, geos in enumerate(self.rooms):
            for g in geos:
                if g.raw is None:
                    yield r, g
