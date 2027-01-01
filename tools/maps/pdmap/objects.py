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

# Grid's enclosed elevator (its mpsetup, offsets 0x1DA8..0x21FC): the cab (a lift,
# model 0xE5, 37 words), one of its lift doors (model 0x81, 55 words: two halves a
# floor, siblings) and a lift-door link (objtype 0x13, 5 words).
ELEVATOR = bytes.fromhex(
    "0100003000e500ce035204e800304300000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000003e8"
    "00000000000000000fff000000ce00cfffffffff0000000100000003000000000000000000000000"
    "000000000000071c0010aaaa16000000000000000000000000000000")
LIFT_DOOR = bytes.fromhex(
    "010000010081007c0400040000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000003e8"
    "00000000000000000fff00000000e666000100000001aaaa0001aaaa00000ccc0004000000000000"
    "0000012c000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000010000000000001200"
    "00000000ff000000000000000000000000000000")
# Area 52's automatic double door (its mpsetup, 0x1B70 and 0x1C4C): two halves
# that split across the middle, the top one rising (model 0x1A, automatic, sibling
# +1) and the bottom one sinking (model 0x19, sibling -1); door type 4 (vertical).
A52_TOP = bytes.fromhex(
    "01000001001a004f1000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000003e8"
    "00000000000000000fff00000000f3330000f333003200000008555500002aaa0010000400000000"
    "0000012c000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000010000000000000100"
    "00000000ff000000000000000000000000000000")
A52_BOTTOM = bytes.fromhex(
    "010000010019004e1000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000000003e8"
    "00000000000000000fff00000000f3330000f333003200000008555500002aaa0000000400000000"
    "0fffffff000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000ffffffff0000000000000000"
    "00000000ff000000000000000000000000000000")

assert len(DOOR) == 55 * 4 and len(LASER) == 55 * 4 and len(GLASS) == 24 * 4 and len(LIFT) == 37 * 4
assert len(ELEVATOR) == 37 * 4 and len(LIFT_DOOR) == 55 * 4 and len(A52_TOP) == 55 * 4 and len(A52_BOTTOM) == 55 * 4

# takes no damage, but on glass only the look: a shot pane stays drawn and loses its
# collision (Tower step 1 probe), so it is no bulletproof glass
OBJFLAG_INVINCIBLE = 0x00000004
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


def glass(pad, unbreakable=False):
    b = _with_pad(GLASS, pad)
    if unbreakable:
        _put32(b, 8, int.from_bytes(b[8:12], "big") | OBJFLAG_INVINCIBLE)
    return bytes(b)


def glass_floor(pad, unbreakable=False):
    b = _with_pad(GLASS, pad)
    _put16(b, 4, GLASS_FLOOR_MODEL)
    _put32(b, 8, GLASS_FLOOR_FLAGS | (OBJFLAG_INVINCIBLE if unbreakable else 0))
    return bytes(b)


def glass_strip_pad(centre, y, length, width, d):
    """A pad for a glass floor pane turned about y: Grid's glass floor pad
    (glass_floor_pad) with its vectors turned so that its x (up x look) runs
    along the strip, d = (dx, dz). look stays +y (the pane's zero thickness),
    and up x (0, 1, 0) = (-up_z, 0, up_x) = d gives up = (dz, 0, -dx): its y
    extent runs across the strip."""
    dx, dz = d
    return Pad(pos=(int(round(centre[0])), int(y), int(round(centre[1]))), up=(dz, 0.0, -dx), look=(0.0, 1.0, 0.0),
               bbox=(-length / 2, length / 2, -width / 2, width / 2, 0.0, 0.0))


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
    (waits[k] = (dx, dz) from the stop). A stop you can board from several
    sides (the Tower's lift towers: an inner door and two side doors) gives a
    list of offsets, [(dx, dz), ...]: one WAIT pad each. Returns [([wait pads],
    on pad)], one per stop. The links (build.py): every ON pad to every other,
    each WAIT pad to its own ON pad and to the floor around it."""
    out = []
    for (x, y, z), w in zip(stops, waits):
        offsets = w if isinstance(w[0], (tuple, list)) else [w]
        on = Pad(pos=(int(x), int(y) + 50, int(z)), flags=AIWALKDIRECT | AIONLIFT, lift=lift_number)
        waits_here = [Pad(pos=(int(x + dx), int(y) + 50, int(z + dz)), flags=AIWALKDIRECT | AIWAITLIFT,
                          lift=lift_number) for (dx, dz) in offsets]
        out.append((waits_here, on))
    return out


# ---- Grid's enclosed elevator ---------------------------------------------------------
# The cab's size, from Grid's pads 206/207: 2.64 m across, 3 m along its doors'
# axis, 2.25 m high (the model is scaled to the pad's box).
CAB_HALF_ACROSS, CAB_HALF_ALONG, CAB_HEIGHT = 132, 150, 225
# Its doors: two halves a stop, each 1 m wide and 2 m high, just outside the cab's
# end (Grid: 159 from the cab's centre).
LIFT_DOOR_HALF, LIFT_DOOR_HEIGHT = 100, 200


def cab_pad(x, y, z, axis):
    """A stop of the elevator: the cab's pad at floor height y. axis = the axis
    (0 x or 2 z) its doors face along: Grid's look +z, turned for x."""
    look = (0.0, 0.0, 1.0) if axis == 2 else (1.0, 0.0, 0.0)
    # 2 units up: a cab standing exactly on the room's floor flickered with it
    return Pad(pos=(int(x), int(y) + 2, int(z)), up=(0.0, 1.0, 0.0), look=look,
               bbox=(-CAB_HALF_ACROSS, CAB_HALF_ACROSS, 0.0, CAB_HEIGHT, -CAB_HALF_ALONG, CAB_HALF_ALONG))


def lift_door_pads(x, y, z, axis, sign, plane):
    """The two halves of a stop's door, in the plane `plane` units from the cab's
    centre on the `sign` side of `axis`. As Grid's: each half's pad sits near the
    doorway's edge with up pointing to the middle, and covers 1 m up to it."""
    out = []
    for edge in (-1, 1):                        # the left and the right half
        across = 2 if axis == 0 else 0
        pos = [0, int(y) + 55, 0]                # as Grid's: 55 up, the box from -55
        pos[axis] = int((z if axis == 2 else x) + sign * plane)
        pos[across] = int((x if axis == 2 else z) + edge * (LIFT_DOOR_HALF - 11))
        up = [0.0, 0.0, 0.0]
        up[across] = -float(edge)               # towards the middle
        out.append(Pad(pos=tuple(pos), up=tuple(up), look=(0.0, 1.0, 0.0),
                       bbox=(-10.0, 10.0, -11.0, LIFT_DOOR_HALF - 11.0, -55.0, LIFT_DOOR_HEIGHT - 55.0)))
    return out


def elevator(tag, stop_pads, door_pads, speed=1.0):
    """Grid's elevator as Grid writes it: the tag, the cab (a lift), the door
    halves (two a stop, siblings) and one link per half. Every reference is a
    RELATIVE command index, so the commands must stay together in this order.
    stop_pads: the cab's pad per stop; door_pads: (left, right) per stop.
    speed: times Grid's acceleration (+0x7C) and top speed (+0x80), both s32
    16.16 fixed point in the setup file (the game turns them into floats)."""
    n = len(stop_pads)
    tagcmd = bytes.fromhex("00000016") + tag.to_bytes(2, "big") + (1).to_bytes(2, "big") + bytes(8)
    cab = bytearray(ELEVATOR)
    _put16(cab, 6, stop_pads[0])
    stops = list(stop_pads) + [-1] * (4 - n)
    for k, pn in enumerate(stops):
        _put16(cab, 0x5C + 2 * k, pn)
    if speed != 1.0:
        for off in (0x7C, 0x80):
            _put32(cab, off, int(int.from_bytes(cab[off:off + 4], "big") * speed))
    # doors[4] (+0x64): each stop's first half, relative to the cab (Grid: 1, 3)
    for k in range(4):
        _put32(cab, 0x64 + 4 * k, 1 + 2 * k if k < n else 0)
    out = tagcmd + bytes(cab)
    for left, right in door_pads:
        for pn, sibling in ((left, 1), (right, -1)):
            b = _with_pad(LIFT_DOOR, pn)
            _put32(b, 0xBC, sibling)
            out += bytes(b)
    # links: half j (at cab + 1 + j) <-> the cab, at stop j // 2. A link sits at
    # cab + 1 + 2n + j, so the half is -2n away and the cab -(2n + 1 + j).
    for j in range(2 * n):
        out += (bytes.fromhex("00000013") + (-2 * n).to_bytes(4, "big", signed=True)
                + (-(2 * n + 1 + j)).to_bytes(4, "big", signed=True) + bytes(4) + (j // 2).to_bytes(4, "big"))
    return out


# ---- Area 52's automatic double door ---------------------------------------------------

def a52_door_pads(axis, coord, centre, y0, width, height):
    """The two halves of an Area 52 door in a doorway: both pads where the halves
    meet (mid-height), up along the wall, look +y (the top half) and -y (the
    bottom one); each covers the doorway's width and half its height."""
    along = (1.0, 0.0, 0.0) if axis == 2 else (0.0, 0.0, 1.0)
    pos = [0, int(y0 + height / 2), 0]
    pos[axis] = int(coord)
    pos[2 if axis == 0 else 0] = int(centre)
    box = (-10.0, 10.0, -width / 2, width / 2, 0.0, height / 2)
    return [Pad(pos=tuple(pos), up=along, look=(0.0, 1.0, 0.0), bbox=box),
            Pad(pos=tuple(pos), up=along, look=(0.0, -1.0, 0.0), bbox=box)]


def a52_door(top_pad, bottom_pad):
    """The pair, top half first (it is the automatic one; the bottom half follows
    it as its sibling)."""
    return bytes(_with_pad(A52_TOP, top_pad)) + bytes(_with_pad(A52_BOTTOM, bottom_pad))
