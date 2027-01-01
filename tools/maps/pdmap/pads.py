"""The pads file: named points (spawns, weapon spots, doors, lifts...) and the
bots' navigation graph (N64 pad.c, setupwaypoints.c; builder: the decomp's
tools/assetmgr/mkpads, whose layout this writer follows).

  0x00 u32 numpads, u32 numcovers, u32 waypoints offset, u32 waygroups offset,
       u32 covers offset
  0x14 u16 pad offsets[numpads], padded to 4, then the packed pads
  waypoints: 16 bytes each {s32 pad, u32 neighbours offset, s32 group, s32 step}
       ending with pad = -1, then each one's neighbour list (s32 waypoint index
       | flag bits 0x8000/0x4000, ending with -1)
  waygroups: 12 bytes each {u32 neighbours offset, u32 waypoints offset, s32
       step} ending with an all-zero record, then all groups' waypoint lists,
       then all groups' neighbour lists (each ending with -1)
  covers: 0x1C bytes each
  The file is padded to 16 bytes.

A packed pad is u32 {flags << 14 | room (10 bits, 0x3FF = find it at load) << 4
| lift number}, then its position (3 s16 + 2 pad bytes with INTPOS, else 3 f32),
its up vector (3 f32 unless an UPALIGN flag says it's an axis), its look vector
(3 f32 unless a LOOKALIGN flag), and its bbox (6 f32 xmin xmax ymin ymax zmin
zmax, only with HASBBOXDATA; the default is +-100).
"""
from .binio import u16, s16, u32, s32, f32, Writer, align
import struct

INTPOS = 0x0001
UPALIGNTOX, UPALIGNTOY, UPALIGNTOZ, UPALIGNINVERT = 0x0002, 0x0004, 0x0008, 0x0010
LOOKALIGNTOX, LOOKALIGNTOY, LOOKALIGNTOZ, LOOKALIGNINVERT = 0x0020, 0x0040, 0x0080, 0x0100
HASBBOXDATA = 0x0200
AIWAITLIFT, AIONLIFT, AIWALKDIRECT, AIDROP = 0x0400, 0x0800, 0x1000, 0x2000
AICROUCH, AIIGNOREY, AIDUCK = 0x4000, 0x8000, 0x10000

ROOM_UNKNOWN = 0x3FF   # "find the room at load" (setup_prepare_pads)


def _axis_vec(flags, x, y, z, inv):
    """The vector an *ALIGN flag stands for."""
    s = -1.0 if flags & inv else 1.0
    if flags & x: return (s, 0.0, 0.0)
    if flags & y: return (0.0, s, 0.0)
    if flags & z: return (0.0, 0.0, s)
    return None


class Pad:
    __slots__ = ("flags", "room", "lift", "pos", "up", "look", "bbox", "raw_floats")

    def __init__(self, pos=(0, 0, 0), up=(0.0, 1.0, 0.0), look=(0.0, 0.0, 1.0), bbox=None, flags=0, lift=0):
        self.pos = pos
        self.up = up
        self.look = look
        self.bbox = bbox          # (xmin, xmax, ymin, ymax, zmin, zmax) or None
        self.flags = flags        # only the AI flags matter on write; the rest are derived
        self.room = ROOM_UNKNOWN
        self.lift = lift
        self.raw_floats = None    # stored float bytes (keeps -0.0 etc. exact)


class Waypoint:
    __slots__ = ("pad", "group", "step", "neighbours")

    def __init__(self, pad, group=0, neighbours=None):
        self.pad = pad
        self.group = group
        self.step = 0
        self.neighbours = neighbours or []   # raw values: index | 0x8000/0x4000 flags


class Waygroup:
    __slots__ = ("waypoints", "neighbours", "step")

    def __init__(self):
        self.waypoints = []
        self.neighbours = []
        self.step = 0


def _list(data, o):
    out = []
    while True:
        v = s32(data, o)
        if v == -1:
            return out
        out.append(v)
        o += 4


class PadsFile:
    def __init__(self):
        self.pads = []
        self.waypoints = []
        self.waygroups = []
        self.covers = []      # raw 0x1C-byte records

    @classmethod
    def parse(cls, data):
        p = cls()
        npads, ncovers, wpoff, wgoff, cvoff = (u32(data, i * 4) for i in range(5))
        for i in range(npads):
            o = u16(data, 0x14 + i * 2)
            head = u32(data, o)
            flags = head >> 14
            pad = Pad(flags=flags)
            pad.room = (head >> 4) & 0x3FF
            pad.lift = head & 0xF
            o += 4
            start = o
            if flags & INTPOS:
                pad.pos = (s16(data, o), s16(data, o + 2), s16(data, o + 4))
                o += 8
            else:
                pad.pos = (f32(data, o), f32(data, o + 4), f32(data, o + 8))
                o += 12
            up = _axis_vec(flags, UPALIGNTOX, UPALIGNTOY, UPALIGNTOZ, UPALIGNINVERT)
            if up is None:
                up = (f32(data, o), f32(data, o + 4), f32(data, o + 8))
                o += 12
            look = _axis_vec(flags, LOOKALIGNTOX, LOOKALIGNTOY, LOOKALIGNTOZ, LOOKALIGNINVERT)
            if look is None:
                look = (f32(data, o), f32(data, o + 4), f32(data, o + 8))
                o += 12
            pad.up, pad.look = up, look
            if flags & HASBBOXDATA:
                pad.bbox = tuple(f32(data, o + k * 4) for k in range(6))
                o += 24
            pad.raw_floats = data[start:o]
            p.pads.append(pad)

        o = wpoff
        while s32(data, o) != -1:
            wp = Waypoint(s32(data, o), s32(data, o + 8), _list(data, u32(data, o + 4)))
            wp.step = s32(data, o + 12)
            p.waypoints.append(wp)
            o += 16

        o = wgoff
        while u32(data, o) != 0:
            g = Waygroup()
            g.neighbours = _list(data, u32(data, o))
            g.waypoints = _list(data, u32(data, o + 4))
            g.step = s32(data, o + 8)
            p.waygroups.append(g)
            o += 12

        p.covers = [data[cvoff + i * 0x1C:cvoff + (i + 1) * 0x1C] for i in range(ncovers)]
        return p

    # ---- writing ----

    @staticmethod
    def _pack_flags(pad):
        """Derive the layout flags from the pad's values (as mkpads does) and
        keep its AI flags."""
        flags = pad.flags & (AIWAITLIFT | AIONLIFT | AIWALKDIRECT | AIDROP | AICROUCH | AIIGNOREY | AIDUCK)
        if all(isinstance(c, int) for c in pad.pos):
            flags |= INTPOS
        for vec, (fx, fy, fz, finv) in ((pad.up, (UPALIGNTOX, UPALIGNTOY, UPALIGNTOZ, UPALIGNINVERT)),
                                        (pad.look, (LOOKALIGNTOX, LOOKALIGNTOY, LOOKALIGNTOZ, LOOKALIGNINVERT))):
            x, y, z = vec
            if abs(x) == 1 and y == 0 and z == 0: flags |= fx
            elif x == 0 and abs(y) == 1 and z == 0: flags |= fy
            elif x == 0 and y == 0 and abs(z) == 1: flags |= fz
            if flags & (fx | fy | fz) and x + y + z == -1: flags |= finv
        if pad.bbox is not None and tuple(pad.bbox) != (-100, 100, -100, 100, -100, 100):
            flags |= HASBBOXDATA
        return flags

    def write(self, keep_stored=False):
        """keep_stored: reuse each pad's stored flags and float bytes (for the
        round-trip test); otherwise derive them from the values."""
        w = Writer()
        n = len(self.pads)
        w.raw(bytes(0x14))
        table = w.tell()
        w.raw(bytes(2 * n))
        w.pad_to(4)
        for i, pad in enumerate(self.pads):
            w.put_u16(table + 2 * i, w.tell())
            flags = pad.flags if keep_stored else self._pack_flags(pad)
            # a room set by the builder (glass floors) is kept; the rest the game finds at load
            room = pad.room if keep_stored or pad.room != ROOM_UNKNOWN else ROOM_UNKNOWN
            w.u32((flags << 14) | (room << 4) | (pad.lift & 0xF))
            if keep_stored and pad.raw_floats is not None:
                w.raw(pad.raw_floats)
            else:
                if flags & INTPOS:
                    for c in pad.pos: w.s16(c)
                    w.u16(0)
                else:
                    for c in pad.pos: w.f32(c)
                if not flags & (UPALIGNTOX | UPALIGNTOY | UPALIGNTOZ):
                    for c in pad.up: w.f32(c)
                if not flags & (LOOKALIGNTOX | LOOKALIGNTOY | LOOKALIGNTOZ):
                    for c in pad.look: w.f32(c)
                if flags & HASBBOXDATA:
                    for c in pad.bbox: w.f32(c)
            w.pad_to(4)

        # Waypoints, then their neighbour lists.
        wp_start = w.tell()
        pos = wp_start + 16 * (len(self.waypoints) + 1)
        for wp in self.waypoints:
            w.s32(wp.pad); w.u32(pos); w.s32(wp.group); w.s32(wp.step)
            pos += 4 * (len(wp.neighbours) + 1)
        w.s32(-1); w.u32(0); w.u32(0); w.u32(0)
        for wp in self.waypoints:
            for v in wp.neighbours: w.s32(v)
            w.s32(-1)

        # Waygroups, then all waypoint lists, then all neighbour lists.
        wg_start = w.tell()
        wpos = wg_start + 12 * (len(self.waygroups) + 1)
        npos = wpos + sum(4 * (len(g.waypoints) + 1) for g in self.waygroups)
        for g in self.waygroups:
            w.u32(npos); w.u32(wpos); w.s32(g.step)
            npos += 4 * (len(g.neighbours) + 1)
            wpos += 4 * (len(g.waypoints) + 1)
        w.u32(0); w.u32(0); w.u32(0)
        for g in self.waygroups:
            for v in g.waypoints: w.s32(v)
            w.s32(-1)
        for g in self.waygroups:
            for v in g.neighbours: w.s32(v)
            w.s32(-1)

        cv_start = w.tell()
        for c in self.covers:
            w.raw(c)
        w.pad_to(16)
        w.put_u32(0x00, n)
        w.put_u32(0x04, len(self.covers))
        w.put_u32(0x08, wp_start)
        w.put_u32(0x0C, wg_start)
        w.put_u32(0x10, cv_start)
        return w.bytes()
