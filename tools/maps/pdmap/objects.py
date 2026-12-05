"""Setup objects for the engine's own mechanics: doors, laser beams, glass, lifts.

Each object is a vanilla command copied byte for byte (so every field the
game reads has a value it is used to) with only its pad, model and flags
changed. Templates:

  door   Grid's sliding door (model 0x81), 55 words
  laser  a laser beam from a solo stage (stage 0x27, model 0x9C), 55 words:
         a door of type 11 (laser) with DAMAGEONCONTACT; never opens
  glass  Grid's breakable glass pane (model 0x04), 24 words
  glass floor  Grid's glass floor (model 0xE3, flags 0x04000068): the same
         command with another model and flags
  lift   Base's lift platform (model 0x2E), 37 words, plus its tag (4 words,
         objtype 0x16) so the bots' AI list can switch it on (activate_lift)

An object is placed and SIZED by its pad: position, two direction vectors
(up, look) and a bbox in the pad's own axes (x = up x look, y = up, z = look).
The helpers below build those pads for objects standing in our axis-aligned
walls.
"""
from .pads import Pad, AIWAITLIFT, AIONLIFT, AIWALKDIRECT

DOOR = bytes.fromhex(
    "01000001008100800000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000003e8"
    "00000000000000000fff00000000e666000100000001aaaa0001aaaa00000ccc0004000000000020"
    "00000258000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000010000000000000000"
    "00000000ff000000000000000000000000000000")
LASER = bytes.fromhex(
    "01000001009c01680600040022000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000003e8"
    "00000000000000000fff000000011999000119997fffffff7fffffff7fffffff0c00000b00000000"
    "00004650000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000ff000000000000000000000000000000")
GLASS = bytes.fromhex(
    "0100002a000400d004000b6200000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000003e8"
    "00000000000000000fff000000000000")
LIFT = bytes.fromhex(
    "01000030002e004c835204e800304300000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000003e8"
    "00000000000000000fff0000004c004dffffffff0000000000000000000000000000000000000000"
    "00000000000015550032000000000000000000000000000000000000")

assert len(DOOR) == 55 * 4 and len(LASER) == 55 * 4 and len(GLASS) == 24 * 4 and len(LIFT) == 37 * 4

OBJFLAG_DOOR_HASPORTAL = 0x10000000
OBJFLAG_XTOPADBOUNDS = 0x00000010   # stretch the model across the pad's x extent
OBJFLAG3_DOOR_STICKY = 0x00000004   # Skedar Ruins' doors: jam now and then (N64 door_calc_intended_frac)
DOORFLAG_AUTOMATIC = 0x0010

# Grid's glass floor: model 0xE3 with flags 0x04000068 (its window glass is
# model 4, 0x04000B62). Grid scales it on y and z only, so every pane keeps
# the model's own width (3.33 m); XTOPADBOUNDS lets ours take any width.
GLASS_FLOOR_MODEL = 0x00E3
GLASS_FLOOR_FLAGS = 0x04000068 | OBJFLAG_XTOPADBOUNDS

# The lift platform's size, from its vanilla pad: x +-71 across, z +-53 deep,
# 19 thick (the model is scaled to it).
LIFT_HALF_X, LIFT_HALF_Z, LIFT_THICK = 71, 53, 19


def _put16(b, at, v):
    b[at:at + 2] = (v & 0xFFFF).to_bytes(2, "big")


def _put32(b, at, v):
    b[at:at + 4] = (v & 0xFFFFFFFF).to_bytes(4, "big")


def _with_pad(template, pad):
    b = bytearray(template)
    _put16(b, 6, pad)
    return b


def wall_pad(axis, coord, centre, y0, width, height, thickness, kind):
    """A pad for an object standing in the wall plane axis = coord (0 = x, 2 = z),
    centred at `centre` along the wall, from y0 up `height`.

    Doors and lasers put the thickness on the pad's x axis and the width on
    its y axis (up); glass puts the width on x and the thickness on y."""
    look = (0.0, 1.0, 0.0)                              # pad z axis: height
    along = (1.0, 0.0, 0.0) if axis == 2 else (0.0, 0.0, 1.0)
    across = (0.0, 0.0, 1.0) if axis == 2 else (1.0, 0.0, 0.0)
    pos = [0, int(y0), 0]
    pos[axis] = int(coord)
    pos[2 if axis == 0 else 0] = int(centre)
    if kind == "glass":
        up = across                                     # pad y: thickness
        bbox = (-width / 2, width / 2, -thickness / 2, thickness / 2, 0.0, float(height))
        # x = up x look must run along the wall: flip `up` if it doesn't
        x = (up[1] * look[2] - up[2] * look[1], up[2] * look[0] - up[0] * look[2], up[0] * look[1] - up[1] * look[0])
        if abs(x[0] - along[0]) + abs(x[2] - along[2]) > 0.5:
            up = tuple(-c for c in up)
    else:
        up = along                                      # pad y: width
        bbox = (-thickness / 2, thickness / 2, -width / 2, width / 2, 0.0, float(height))
    return Pad(pos=tuple(pos), up=up, look=look, bbox=bbox)


def door(pad, portal=True, automatic=True, sticky=False):
    b = _with_pad(DOOR, pad)
    # Grid's door is one half of a double door: its sibling field (+0xBC, a
    # relative command index) points at the other half. Ours is single.
    _put32(b, 0xBC, 0)
    # Its keyflags (+0x74) ask for a key: none here (the game checks it even
    # for automatic doors).
    _put32(b, 0x74, 0)
    flags = int.from_bytes(b[8:12], "big")
    if portal:
        flags |= OBJFLAG_DOOR_HASPORTAL
    _put32(b, 8, flags)
    if automatic:
        _put16(b, 0x70, int.from_bytes(b[0x70:0x72], "big") | DOORFLAG_AUTOMATIC)
    if sticky:
        # flags3 (+0x10): the only thing that makes Ruins' doors stick (their
        # other differences are a slower speed, a model and a sound)
        _put32(b, 0x10, int.from_bytes(b[0x10:0x14], "big") | OBJFLAG3_DOOR_STICKY)
    return bytes(b)


def laser(pad):
    return bytes(_with_pad(LASER, pad))


def glass(pad):
    return bytes(_with_pad(GLASS, pad))


def glass_floor(pad):
    b = _with_pad(GLASS, pad)
    _put16(b, 4, GLASS_FLOOR_MODEL)
    _put32(b, 8, GLASS_FLOOR_FLAGS)
    return bytes(b)


def glass_floor_pad(lo, hi):
    """A pad for a glass floor pane over the rect lo..hi at height lo[1], set
    as Grid's: up (the pad's y) = -z, so its y extent runs along z; look (its
    z) = +y, the pane's (zero) thickness; x = up x look = +x, the width."""
    (x0, y, z0), (x1, _, z1) = lo, hi
    w, d = abs(x1 - x0), abs(z1 - z0)
    return Pad(pos=(int((x0 + x1) / 2), int(y), int((z0 + z1) / 2)), up=(0.0, 0.0, -1.0), look=(0.0, 1.0, 0.0),
               bbox=(-w / 2, w / 2, -d / 2, d / 2, 0.0, 0.0))


def lift_pad(x, y, z, half_x=LIFT_HALF_X, half_z=LIFT_HALF_Z):
    """A lift stop: the platform's pad at floor height y. The platform is
    fitted to the pad's box (XTOPADBOUNDS etc.), so half_x / half_z size it."""
    return Pad(pos=(int(x), int(y), int(z)), up=(0.0, 1.0, 0.0), look=(0.0, 0.0, -1.0),
               bbox=(-half_x, half_x, 0.0, LIFT_THICK, -half_z, half_z))


def lift(tag, stop_pads):
    """The tag (tag number, pointing at the next command) + the lift itself,
    standing at its first stop, moving between up to 4 stops."""
    tagcmd = bytes.fromhex("00000016") + tag.to_bytes(2, "big") + (1).to_bytes(2, "big") + bytes(8)
    b = _with_pad(LIFT, stop_pads[0])
    # Base's flags (0x835204E8) fit the model to the pad's y and z extents but
    # not x: the platform then stood ~70 units off its pad along x (it left a
    # gap at a sideways shuttle's stops, and stuck out of a lift's hole).
    # XTOPADBOUNDS centres it on the pad across x too.
    flags = int.from_bytes(b[8:12], "big") | OBJFLAG_XTOPADBOUNDS
    _put32(b, 8, flags)
    stops = list(stop_pads) + [-1] * (4 - len(stop_pads))
    for k, pn in enumerate(stops):
        _put16(b, 0x5C + 2 * k, pn)
    return tagcmd + bytes(b)


def lift_ai_pads(lift_number, stops, waits):
    """The bots' pads for a lift, as Base's (2 stops) and Ravine's (3): at each
    stop (x, y, z) an ON pad on the platform and a WAIT pad next to it
    (waits[k] = (dx, dz) from the stop). Returns [(wait pad, on pad)], one per
    stop. The links (build.py): every ON pad to every other, each WAIT pad to
    its own ON pad and to the floor around it."""
    out = []
    for (x, y, z), (dx, dz) in zip(stops, waits):
        on = Pad(pos=(int(x), int(y) + 50, int(z)), flags=AIWALKDIRECT | AIONLIFT, lift=lift_number)
        wait = Pad(pos=(int(x + dx), int(y) + 50, int(z + dz)), flags=AIWALKDIRECT | AIWAITLIFT, lift=lift_number)
        out.append((wait, on))
    return out
