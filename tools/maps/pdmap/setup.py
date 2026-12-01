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
