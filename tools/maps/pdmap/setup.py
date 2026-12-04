"""The setup file (N64 struct stagesetup): only the parts the tools read.

  +0x0C intro: s32-word commands, e.g. spawn(pad) = {0, pad, flags}, ending
        with 12 (INTROCMD_END)
  +0x10 props: objects (doors, lifts, weapons...), built by the game's own
        setup code; the C++ side (src/pd_stages.h) writes these.
"""
from .binio import u32, s32

# Words per intro command (as N64 playerreset.c steps over them).
_INTRO_WORDS = [3, 4, 4, 8, 2, 2, 10, 3, 2, 3, 3, 2]
INTRO_SPAWN = 0
INTRO_END = 12


def spawn_pads(data):
    """The pads of the intro's spawn(pad) commands."""
    out = []
    o = u32(data, 0x0C)
    while o + 4 <= len(data):
        cmd = s32(data, o)
        if cmd == INTRO_END:
            break
        if cmd == INTRO_SPAWN:
            out.append(s32(data, o + 4))
        o += 4 * (_INTRO_WORDS[cmd] if 0 <= cmd < 12 else 1)
    return out


# ---- writing (a port of src/pd_stages.h SetupWriter) -------------------------------

OBJ_WEAPON, OBJ_AMMOCRATEMULTI, OBJ_END = 0x08, 0x14, 0x34
OBJFLAG_FALL = 0x00000001          # drops to the floor below its pad
MODEL_MULTI_AMMO_CRATE = 0x00C1

# AI list 0x1000, run once when the stage starts (every arena has it): puts the
# simulants into the level and sorts their teams, then idles.
START_SIMULANTS = bytes([0x01, 0x85,               # mp_init_simulants
                         0x01, 0x45,               # rebuild_teams
                         0x01, 0x46,               # rebuild_squadrons
                         0x00, 0x05, 0xFD, 0x00, 0x00,  # set_ailist(CHR_SELF, GAILIST_IDLE)
                         0x00, 0x04])              # endlist


def _words(*ws):
    return b"".join(int(w & 0xFFFFFFFF).to_bytes(4, "big") for w in ws)


def generic_object(obj_type, model, pad, maxdamage=1000):
    """{scale << 16 | type, model << 16 | pad, flags, flags2, flags3, 14 zeros,
    maxdamage, 0, 0, 0x0fff0000} (N64 props.h)."""
    return _words(0x0100 << 16 | obj_type, model << 16 | (pad & 0xFFFF), OBJFLAG_FALL, 0, 0,
                  *([0] * 14), maxdamage, 0, 0, 0x0FFF0000)


class SetupWriter:
    def __init__(self):
        self.spawn_pads = []
        self.props = b""
        self.lifts = []            # (lift number, tag) for the bots' lift list

    def add_weapon(self, pad, location):
        """A weapon spawn: location 0-15 = the weapon set's slot (240 + location)."""
        self.props += (generic_object(OBJ_WEAPON, 0, pad) + bytes([240 + location, 0, 0, 0])
                       + bytes([0, 0xFF, 0xFF, 0xFF]) + bytes(4))

    def add_ammo_crate(self, pad):
        """An ammo crate the game fills from the weapon spawn before it."""
        self.props += (generic_object(OBJ_AMMOCRATEMULTI, MODEL_MULTI_AMMO_CRATE, pad)
                       + bytes([0xFF, 0xFF, 0, 0]) * 19)

    def build(self):
        out = bytearray(0x20)
        intro = len(out)
        for pad in self.spawn_pads:
            out += _words(INTRO_SPAWN, pad, 0)
        out += _words(INTRO_END)
        props = len(out)
        out += self.props + _words(OBJ_END)
        paths = len(out)
        out += _words(0, 0)
        lists = [(0x1000, START_SIMULANTS)]
        if self.lifts:
            body = b"".join(bytes([0x01, 0x8D, n, tag]) for n, tag in self.lifts)
            lists.append((0x1001, body + bytes([0x00, 0x05, 0xFD, 0x00, 0x00, 0x00, 0x04])))
        ailists = len(out)
        off = ailists + (len(lists) + 1) * 8
        for lid, body in lists:
            out += _words(off, lid)
            off += (len(body) + 3) // 4 * 4
        out += _words(0, 0)
        for lid, body in lists:
            out += body + bytes((-len(body)) % 4)
        for at, v in ((0x0C, intro), (0x10, props), (0x14, paths), (0x18, ailists)):
            out[at:at + 4] = v.to_bytes(4, "big")
        return bytes(out)
