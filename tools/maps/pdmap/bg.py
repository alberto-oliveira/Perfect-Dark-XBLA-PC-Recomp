"""The bg file: a stage's visible geometry (rooms), portals, lights.

Layout (N64 bg.c bg_reset / bg_build_tables / bg_load_room):

  0x00  u32 primary inflated size
  0x04  u32 section 1 size (primary data + every room's gfx block)
  0x08  u32 primary stored size (== inflated size: XBLA stores it raw)
  0x0C  primary data, then each room's gfx block, back to back
  sec2  u16 size (bit 15 ignored), u16 stored size, then u16 texture numbers
        the stage preloads
  sec3  u16 size, u16 stored size, then per room 1..N-1:
        6 x s16 bbox (relative to the room's pos), then u16 gfx alloc size/16,
        then u8 light count

The primary data and the rooms use VIRTUAL ADDRESSES 0x0F000000 + offset
into the primary data (the room blocks follow the primary data, so a room's
address is also an offset from the start of the primary data).
"""
import struct
from collections import Counter
from .binio import u8, s8, u16, s16, u32, s32, f32, align, Writer
from . import rzip

VBASE = 0x0F000000

# GBI opcodes PD uses in room display lists (F3DEX-like, plus PD's own).
G_VTX = 0x04
G_COL = 0x07          # PD-specific: load colours for the next vertices
G_TRI1 = 0xBF
G_TRI4 = 0xB1
G_ENDDL = 0xB8
G_TEXTURE = 0xBB
G_TEXCMD = 0xC0       # asset-only: "load texture N", expanded at room load
G_SETOTHERMODE_H = 0xBA
G_SETOTHERMODE_L = 0xB9
G_SETCOMBINE = 0xFC
G_SETGEOMETRYMODE = 0xB7
G_CLEARGEOMETRYMODE = 0xB6
G_SETPRIMCOLOR = 0xFA
G_SETENVCOLOR = 0xFB

VTX_SIZE = 12


# --------------------------------------------------------------------------
# Room gfx data
# --------------------------------------------------------------------------

class Block:
    """A roomblock: a leaf (one display list) or a parent (two children,
    drawn front to back relative to a plane)."""
    __slots__ = ("off", "type", "next", "gdl", "vertices", "colours", "child", "coords")

    def __init__(self):
        self.off = 0          # offset in the room data
        self.type = 0         # 0 leaf, 1 parent
        self.next = 0         # offset of the next block (0 = none)
        self.gdl = 0          # leaf: offset of its display list
        self.vertices = 0     # leaf: offset of its vertices
        self.colours = 0      # leaf: offset of its colours
        self.child = 0        # parent: offset of the first child
        self.coords = 0       # parent: offset of 2 coords (point, normal)


class RoomGfx:
    """One room's gfx block, parsed (offsets are relative to its start)."""

    def __init__(self):
        self.vertices_off = 0
        self.colours_off = 0
        self.opablocks = 0
        self.xlublocks = 0
        self.lightsindex = -1
        self.numlights = 0
        self.blocks = []      # Block, in stored order
        self.vertices = []    # (x, y, z, flags, colour byte offset, s, t)
        self.colours = []     # u32 RGBA
        self.dls = []         # (offset, [(w0, w1), ...])
        self.vertex_gap = None
        self.colour_gap = None
        self.size = 0

    # ---- reading ----

    @classmethod
    def parse(cls, data, base):
        """data = the room's bytes; base = its virtual address."""
        g = cls()
        g.size = len(data)

        def rel(v):
            return 0 if v == 0 else v - base

        g.vertices_off = rel(u32(data, 0x00))
        g.colours_off = rel(u32(data, 0x04))
        g.opablocks = rel(u32(data, 0x08))
        g.xlublocks = rel(u32(data, 0x0C))
        g.lightsindex = s16(data, 0x10)
        g.numlights = s16(data, 0x12)

        # Blocks start at 0x18 and stop before the first vertex or plane
        # coords (the same rule as bg_load_room).
        end = g.vertices_off
        off = 0x18
        while off + 0x14 <= end:
            b = Block()
            b.off = off
            b.type = data[off]
            b.next = rel(u32(data, off + 4))
            if b.type == 0:
                b.gdl = rel(u32(data, off + 8))
                b.vertices = rel(u32(data, off + 0x0C))
                b.colours = rel(u32(data, off + 0x10))
            else:
                b.child = rel(u32(data, off + 8))
                b.coords = rel(u32(data, off + 0x0C))
                if b.coords and b.coords < end:
                    end = b.coords
            g.blocks.append(b)
            off += 0x14

        # Vertices (N64 Vtx, 12 bytes): s16 x, y, z (relative to the room's
        # pos); u8 flags; u8 colour (byte offset into the colours the last
        # G_COL loaded, so colour index * 4); s16 s, t (texture coords).
        g.vertices = [(s16(data, o), s16(data, o + 2), s16(data, o + 4), data[o + 6], data[o + 7],
                       s16(data, o + 8), s16(data, o + 10))
                      for o in range(g.vertices_off, g.colours_off - 11, VTX_SIZE)]
        # Bytes between the last vertex and the colours (kept for the round trip).
        g.vertex_gap = data[g.vertices_off + VTX_SIZE * len(g.vertices):g.colours_off]

        # Only blocks reachable from the opaque/translucent trees are drawn.
        # Vanilla rooms also hold ORPHAN blocks (stale leftovers from Rare's
        # tools, sometimes pointing into other rooms): keep them for the
        # round trip but ignore their display lists.
        by_off = {b.off: b for b in g.blocks}
        g.reachable = set()

        def walk(o):
            while o and o in by_off and o not in g.reachable:
                b = by_off[o]
                g.reachable.add(o)
                if b.type == 1:
                    walk(b.child)
                o = b.next
        walk(g.opablocks)
        walk(g.xlublocks)

        # Display lists: each drawn leaf's gdl; each runs to the next gdl
        # (or the end of the room data).
        # Orphans' lists that lie inside this room are kept too (their bytes
        # are part of the room), but marked as not drawn.
        drawn = {b.gdl for b in g.blocks if b.type == 0 and b.off in g.reachable}
        gdls = sorted({b.gdl for b in g.blocks if b.type == 0 and 0 < b.gdl < len(data)})
        g.drawn_dls = drawn
        first_dl = gdls[0] if gdls else len(data)
        for o in range(g.colours_off, first_dl - 3, 4):
            g.colours.append(u32(data, o))
        g.colour_gap = data[g.colours_off + 4 * len(g.colours):first_dl]
        for i, start in enumerate(gdls):
            stop = gdls[i + 1] if i + 1 < len(gdls) else len(data)
            # Keep every command up to the next list: some vanilla lists
            # have leftover commands after their G_ENDDL, which still belong
            # to the block (the engine copies "up to the next list").
            cmds = [(u32(data, o), u32(data, o + 4)) for o in range(start, stop - 7, 8)]
            g.dls.append((start, cmds))
        g._raw = data
        return g

    # ---- analysis helpers ----

    def live_dls(self):
        """The drawn lists, each cut at its G_ENDDL: (start, cmds)."""
        for start, cmds in self.dls:
            if start not in self.drawn_dls:
                continue
            live = []
            for w0, w1 in cmds:
                live.append((w0, w1))
                if w0 >> 24 == G_ENDDL:
                    break
            yield start, live

    def opcode_counts(self):
        c = Counter()
        for _, cmds in self.live_dls():
            for w0, _ in cmds:
                c[w0 >> 24] += 1
        return c

    def texture_numbers(self):
        """Texture numbers the room's 0xC0 commands load (12 bits each)."""
        out = []
        for _, cmds in self.live_dls():
            for w0, w1 in cmds:
                if w0 >> 24 == G_TEXCMD:
                    out.append(w1 & 0xFFF)
        return out

    def triangles(self, with_tex=False):
        """World-independent triangles: yields (v0, v1, v2) vertex tuples
        (with_tex=True: ((v0, v1, v2), texture number last loaded, or None)).

        Follows the display lists: G_VTX loads up to 16 vertices into slots
        from this leaf's vertex array; G_TRI1/G_TRI4 draw from the slots.
        """
        leaf_vtx = {b.gdl: b.vertices for b in self.blocks if b.type == 0}
        leaf_col = {b.gdl: b.colours for b in self.blocks if b.type == 0}
        for start, cmds in self.live_dls():
            vbase = leaf_vtx.get(start, self.vertices_off)
            cbase = leaf_col.get(start, self.colours_off)
            slots = [None] * 16
            loaded = []          # the colours the last G_COL loaded
            tex = None
            for w0, w1 in cmds:
                op = w0 >> 24
                if op == G_TEXCMD:
                    tex = w1 & 0xFFF
                elif op == G_COL:
                    # w1 = segment 0D + offset from this leaf's colours.
                    # Vanilla rooms store w0 = 0x07000000 (no count), so take
                    # every colour from there on.
                    first = (cbase + (w1 & 0xFFFFFF) - self.colours_off) // 4
                    loaded = self.colours[first:]
                elif op == G_VTX:
                    n = ((w0 >> 20) & 0xF) + 1
                    v0 = (w0 >> 16) & 0xF
                    seg_off = w1 & 0xFFFFFF   # offset from this leaf's vertices
                    first = (vbase + seg_off - self.vertices_off) // VTX_SIZE
                    for k in range(n):
                        idx = first + k
                        if 0 <= idx < len(self.vertices) and v0 + k < 16:
                            v = self.vertices[idx]
                            ci = v[4] // 4
                            # Each slot: the vertex + its RGBA colour (index 7).
                            slots[v0 + k] = v + (loaded[ci] if ci < len(loaded) else 0,)
                elif op == G_TRI4:
                    # 4 triangles; 4-bit indices: w0 low 16 bits hold the z's,
                    # w1 the x's and y's (gbiex.h gSPTri4).
                    for t in range(4):
                        x = (w1 >> (t * 8 + 0)) & 0xF
                        y = (w1 >> (t * 8 + 4)) & 0xF
                        z = (w0 >> (t * 4)) & 0xF
                        if x == y == z == 0:
                            continue
                        tri = (slots[x], slots[y], slots[z])
                        if all(tri):
                            yield (tri, tex) if with_tex else tri

    # ---- writing ----

    def write(self, base):
        """Rebuild the room's bytes in the standard order: header, blocks,
        parent plane coords, vertices, colours, display lists."""
        raw = self._raw
        w = Writer()
        w.raw(bytes(0x18))
        # Blocks keep their stored order and offsets (they start at 0x18).
        coords = sorted({b.coords for b in self.blocks if b.type == 1 and b.coords})
        blocks_end = 0x18 + 0x14 * len(self.blocks)
        w.raw(bytes(blocks_end - 0x18))
        # Parent plane coords (2 x 3 f32 each), copied as stored.
        for c in coords:
            w.raw(raw[c:c + 24])
        # Rare's tools put an empty display list (just G_ENDDL), 8-aligned,
        # between the blocks and the vertices.
        w.pad_to(8)
        w.u32(G_ENDDL << 24)
        w.u32(0)
        new_vertices = w.tell()
        for v in self.vertices:
            w.s16(v[0]); w.s16(v[1]); w.s16(v[2]); w.u8(v[3]); w.u8(v[4]); w.s16(v[5]); w.s16(v[6])
        if self.vertex_gap is not None:
            w.raw(self.vertex_gap)   # a vanilla room's own gap (4 stray bytes in a few rooms)
        else:
            w.pad_to(8)              # new rooms: colours start 8-aligned
        new_colours = w.tell()
        for c in self.colours:
            w.u32(c)
        if self.colour_gap is not None:
            w.raw(self.colour_gap)   # vanilla: whatever the file had (usually nothing)
        else:
            w.pad_to(8)              # new rooms: display lists 8-aligned
        dl_map = {}
        for start, cmds in self.dls:
            dl_map[start] = w.tell()
            for w0, w1 in cmds:
                w.u32(w0); w.u32(w1)
        # Moves: everything after the blocks keeps its position only if the
        # stored file used this same order; the round-trip test checks that.
        def ptr(o, mapping=None):
            if o == 0:
                return 0
            return base + (mapping[o] if mapping and o in mapping else o)

        shift_v = new_vertices - self.vertices_off
        shift_c = new_colours - self.colours_off

        def vptr(o): return 0 if o == 0 else base + o + shift_v
        def cptr(o): return 0 if o == 0 else base + o + shift_c

        w.put_u32(0x00, vptr(self.vertices_off))
        w.put_u32(0x04, cptr(self.colours_off))
        w.put_u32(0x08, ptr(self.opablocks))
        w.put_u32(0x0C, ptr(self.xlublocks))
        w.put_u16(0x10, self.lightsindex)
        w.put_u16(0x12, self.numlights)
        # 0x14/0x16 numvertices/numcolours are computed by the engine; keep
        # what was stored.
        w.buf[0x14:0x18] = raw[0x14:0x18]
        for b in self.blocks:
            o = b.off
            w.buf[o] = b.type
            w.buf[o + 1:o + 4] = raw[o + 1:o + 4]
            w.put_u32(o + 4, ptr(b.next))
            if b.type == 0:
                w.put_u32(o + 8, ptr(b.gdl, dl_map))
                w.put_u32(o + 0x0C, vptr(b.vertices))
                w.put_u32(o + 0x10, cptr(b.colours))
            else:
                w.put_u32(o + 8, ptr(b.child))
                w.put_u32(o + 0x0C, ptr(b.coords))
                w.buf[o + 0x10:o + 0x14] = raw[o + 0x10:o + 0x14]
        return w.bytes()


# --------------------------------------------------------------------------
# Primary data
# --------------------------------------------------------------------------

class BgRoom:
    __slots__ = ("addr", "pos", "light_min", "light_max", "pad")

    def __init__(self, addr, pos, light_min, light_max, pad=b"\0\0"):
        self.addr, self.pos, self.light_min, self.light_max, self.pad = addr, pos, light_min, light_max, pad


class Portal:
    __slots__ = ("vindex", "room1", "room2", "flags", "pad", "vertices")

    def __init__(self):
        self.vindex = 0       # 1-based index of its vertex group
        self.room1 = self.room2 = 0
        self.flags = 0
        self.pad = b"\0\0\0"
        self.vertices = []    # [(x, y, z)], filled from the vertex groups


class BgFile:
    def __init__(self):
        self.header_words = [0] * 6   # primary header (pointers rebuilt on write)
        self.rooms = []               # BgRoom, index 0 = the dummy entry
        self.portals = []
        self.portal_groups = []       # [(count, [(x, y, z)])] in stored order
        self.cmds_raw = b""           # bg commands (kept raw)
        self.lights_raw = b""         # 0x22 bytes per light (kept raw)
        self.room_gfx = {}            # room number -> RoomGfx
        self.room_raw = {}            # room number -> stored bytes
        self.textures = []            # section 2: preloaded texture numbers
        self.bboxes = {}              # section 3: room -> (6 s16)
        self.allocs = {}              # section 3: room -> u16 (alloc size / 16)
        self.nlights = {}             # section 3: room -> u8

    @property
    def roomcount(self):
        """The engine's g_Vars.roomcount: non-zero entries from index 1.
        Real rooms are 1..roomcount-1; entry roomcount is the end sentinel."""
        n = 0
        for r in self.rooms[1:]:
            if r.addr == 0:
                break
            n += 1
        return n

    @classmethod
    def parse(cls, data):
        bg = cls()
        bg.raw = data
        inflated, sec1, primstored = u32(data, 0), u32(data, 4), u32(data, 8)
        bg.compressed = []    # which parts were rzip-compressed (for reports)
        prim = data[0x0C:0x0C + primstored]
        if rzip.is_rzip(prim):
            prim = rzip.inflate(prim)
            bg.compressed.append("primary")
        bg.prim = prim
        # Room addresses count from the END of the inflated primary data, but
        # the rooms sit right after the STORED primary data in the file.
        room_file_base = 0x0C + primstored - inflated
        words = [u32(prim, i * 4) for i in range(6)]
        bg.header_words = words

        def poff(v): return v - VBASE

        # Rooms table: 0x14-byte entries until an entry with address 0.
        o = poff(words[1])
        while True:
            addr = u32(prim, o)
            pos = (f32(prim, o + 4), f32(prim, o + 8), f32(prim, o + 12))
            bg.rooms.append(BgRoom(addr, pos, prim[o + 16], prim[o + 17], prim[o + 18:o + 20]))
            o += 0x14
            if addr == 0 and len(bg.rooms) > 1:
                break

        # Portals: 8-byte entries until verticesoffset 0, then vertex groups.
        o = poff(words[2])
        bg.portals_off = o
        while True:
            p = Portal()
            p.vindex = u16(prim, o)
            p.room1, p.room2 = s16(prim, o + 2), s16(prim, o + 4)
            p.flags = prim[o + 6]
            p.pad = prim[o + 7:o + 8]
            o += 8
            if p.vindex == 0:
                bg.portal_term = p
                break
            bg.portals.append(p)
        while True:
            count = prim[o]
            pad = prim[o + 1:o + 4]
            o += 4
            if count == 0:
                bg.portal_groups.append((0, pad, []))
                break
            verts = [(f32(prim, o + k * 12), f32(prim, o + k * 12 + 4), f32(prim, o + k * 12 + 8)) for k in range(count)]
            o += count * 12
            bg.portal_groups.append((count, pad, verts))
        bg.portals_end = o
        for p in bg.portals:
            if 1 <= p.vindex <= len(bg.portal_groups):
                p.vertices = bg.portal_groups[p.vindex - 1][2]

        # Section 2 (texture preload list) and section 3 (bboxes, allocs, lights).
        def section(at, name):
            size, stored = u16(data, at) & 0x7FFF, u16(data, at + 2)
            body = data[at + 4:at + 4 + stored]
            if rzip.is_rzip(body):
                body = rzip.inflate(body)
                bg.compressed.append(name)
            return body[:size], stored

        s2 = 0x0C + sec1
        bg.s2_header = data[s2:s2 + 4]
        sec2, s2stored = section(s2, "section2")
        bg.textures = [u16(sec2, i * 2) for i in range(len(sec2) // 2)]
        s3 = s2 + s2stored + 4
        bg.s3_header = data[s3:s3 + 4]
        sec3, s3stored = section(s3, "section3")
        n = bg.roomcount
        o = 0
        for r in range(1, n):
            bg.bboxes[r] = tuple(s16(sec3, o + k * 2) for k in range(6))
            o += 12
        for r in range(1, n):
            bg.allocs[r] = u16(sec3, o)
            o += 2
        for r in range(1, n):
            bg.nlights[r] = sec3[o]
            o += 1
        bg.sections_end = s3 + 4 + s3stored
        bg.tail = data[bg.sections_end:]

        # Bg commands and lights: kept raw, from their pointers to whatever
        # follows them in the primary data.
        total_lights = sum(bg.nlights.values())
        if words[4]:
            lo = poff(words[4])
            bg.lights_raw = prim[lo:lo + total_lights * 0x22]
        if words[3]:
            co = poff(words[3])
            ends = sorted(x for x in (poff(words[1]), bg.portals_off, poff(words[4]) if words[4] else None, len(prim)) if x is not None and x > co)
            bg.cmds_raw = prim[co:ends[0]]

        # Rooms' gfx blocks: stored bytes kept for the round trip; parsed
        # after inflating if they are compressed.
        for r in range(1, n):
            a, b = bg.rooms[r].addr, bg.rooms[r + 1].addr
            start = room_file_base + (a - VBASE)
            raw = data[start:start + (b - a)]
            bg.room_raw[r] = raw
            if rzip.is_rzip(raw):
                raw = rzip.inflate(raw)
                bg.compressed.append(f"room {r}")
            bg.room_gfx[r] = RoomGfx.parse(raw, a)
        return bg

    # ---- writing ----

    def write(self, room_bytes=None):
        """Assemble a bg file.

        Primary data order (as in the vanilla files): the 6-word header, the
        room table, the lights, the bg commands, the portals and their vertex
        groups. Then each room's gfx block, then sections 2 and 3.
        room_bytes: {room: bytes} to use instead of the stored rooms.
        """
        n = self.roomcount
        rooms = room_bytes if room_bytes is not None else self.room_raw
        p = Writer()
        p.raw(bytes(0x18))
        rooms_off = p.tell()
        p.raw(bytes(0x14 * (n + 2)))     # dummy 0, rooms 1..n-1, sentinel n, end n+1
        lights_off = p.tell()
        p.raw(self.lights_raw)
        p.pad_to(4)   # lights are 0x22 bytes each; the commands start 4-aligned
        cmds_off = p.tell()
        p.raw(self.cmds_raw)
        portals_off = p.tell()
        for pt in self.portals:
            p.u16(pt.vindex); p.s16(pt.room1); p.s16(pt.room2); p.u8(pt.flags); p.raw(pt.pad)
        p.raw(bytes(8))                  # terminator (verticesoffset 0)
        for count, pad, verts in self.portal_groups:
            p.u8(count); p.raw(pad)
            for v in verts:
                for c in v: p.f32(c)
        p.pad_to(4)   # vanilla primary data ends 4-aligned
        prim_size = p.tell()

        # Room addresses: the blocks follow the primary data, back to back.
        addr = VBASE + prim_size
        addrs = {}
        body = Writer()
        for r in range(1, n):
            addrs[r] = addr
            body.raw(rooms[r])
            addr += len(rooms[r])
        addrs[n] = addr                  # sentinel: where the last room ends

        words = [0, VBASE + rooms_off, VBASE + portals_off,
                 VBASE + cmds_off if self.header_words[3] else 0,
                 VBASE + lights_off if self.header_words[4] else 0,
                 self.header_words[5]]
        for i, wv in enumerate(words):
            p.put_u32(i * 4, wv)
        for r in range(0, n + 2):
            o = rooms_off + 0x14 * r
            src = self.rooms[r] if r < len(self.rooms) else BgRoom(0, (0.0, 0.0, 0.0), 0, 0)
            a = addrs.get(r, 0)
            p.put_u32(o, a)
            struct_pos = struct.pack(">fff", *src.pos)
            p.buf[o + 4:o + 16] = struct_pos
            p.buf[o + 16] = src.light_min
            p.buf[o + 17] = src.light_max
            p.buf[o + 18:o + 20] = src.pad

        out = Writer()
        out.u32(prim_size)
        out.u32(prim_size + len(body.buf))
        out.u32(prim_size)
        out.raw(p.bytes())
        out.raw(body.bytes())
        # Section 2: the textures to preload.
        s2 = Writer()
        for t in self.textures: s2.u16(t)
        out.u16(len(s2.buf)); out.u16(len(s2.buf)); out.raw(s2.bytes())
        # Section 3: bboxes, gfx alloc sizes, light counts.
        s3 = Writer()
        for r in range(1, n):
            for c in self.bboxes[r]: s3.s16(c)
        for r in range(1, n):
            s3.u16(self.allocs[r])
        for r in range(1, n):
            s3.u8(self.nlights[r])
        out.u16(len(s3.buf)); out.u16(len(s3.buf)); out.raw(s3.bytes())
        out.raw(self.tail)
        return out.bytes()

    # ---- analysis ----

    def world_triangles(self):
        """All rooms' triangles in world coordinates: (room, (p0, p1, p2), (rgba0, rgba1, rgba2))."""
        for r, g in self.room_gfx.items():
            px, py, pz = self.bg_pos(r)
            for tri in g.triangles():
                pts = tuple((v[0] + px, v[1] + py, v[2] + pz) for v in tri)
                yield r, pts, tuple(v[7] for v in tri)

    def bg_pos(self, r):
        return self.rooms[r].pos

    def room_graph(self):
        """Room adjacency from portals: {room: set(neighbour rooms)}."""
        adj = {r: set() for r in range(1, self.roomcount)}
        for p in self.portals:
            if p.room1 in adj and p.room2 in adj:
                adj[p.room1].add(p.room2)
                adj[p.room2].add(p.room1)
        return adj
