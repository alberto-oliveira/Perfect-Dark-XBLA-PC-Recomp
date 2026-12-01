"""The 16 vanilla multiplayer arenas: stage numbers and file ids.

File ids are the N64 ones (src/include/files.h in the decomp), which XBLA
keeps: file id N = PackedSegFile entry N-1, extracted by
tools/models/pdunpack as file_XXXX.bin.

"stage" is the stage NUMBER (g_MpSetup+17, g_Stages entry +0x00; N64
STAGE_* constants), not the table index the decomp's comments show.

"taste" records what we think of each arena (2026-11-30); the metrics
compare our maps against the liked ones.
"""
from collections import namedtuple

Arena = namedtuple("Arena", "name stage bg pads tiles mpsetup taste")

ARENAS = [
    Arena("Skedar",      0x32, 0x001E, 0x0177, 0x0178, 0x0118, "ok"),
    Arena("Pipes",       0x29, 0x0016, 0x015B, 0x015C, 0x010A, "disliked"),
    Arena("Ravine",      0x17, 0x0004, 0x014F, 0x0150, 0x0104, "ok"),
    Arena("G5 Building", 0x20, 0x000D, 0x015D, 0x015E, 0x010B, "liked"),
    Arena("Sewers",      0x42, 0x0032, 0x0207, 0x0208, 0x0206, "disliked"),
    Arena("Warehouse",   0x3C, 0x002C, 0x01EF, 0x01F0, 0x01EE, "liked"),
    Arena("Grid",        0x47, 0x0037, 0x021B, 0x021C, 0x021A, "liked"),
    Arena("Ruins",       0x41, 0x0031, 0x0203, 0x0204, 0x0202, "disliked"),
    Arena("Area 52",     0x3B, 0x002B, 0x01EB, 0x01EC, 0x01EA, "liked"),
    Arena("Base",        0x39, 0x0029, 0x01E3, 0x01E4, 0x01E2, "disliked"),
    Arena("Felicity",    0x43, 0x0033, 0x020B, 0x020C, 0x020A, "liked"),
    Arena("Fortress",    0x44, 0x0034, 0x020F, 0x0210, 0x020E, "liked"),
    Arena("Villa",       0x45, 0x0035, 0x0213, 0x0214, 0x0212, "liked"),
    Arena("Car Park",    0x3D, 0x002D, 0x01F3, 0x01F4, 0x01F2, "disliked"),
    Arena("Temple",      0x25, 0x0012, 0x016D, 0x016E, 0x0113, "liked"),
    Arena("Complex",     0x1F, 0x000C, 0x017D, 0x017E, 0x011B, "liked"),
]


# Free stage slots for custom maps: test stages whose files are all stubs
# (bg 504 bytes, pads 48, tiles 624), each with files of its own, scale 1.
# (stage, bg, tiles, pads, solo setup, mp setup) from XBLA's g_Stages.
Slot = namedtuple("Slot", "stage bg tiles pads setup mpsetup")
FREE_SLOTS = [
    Slot(0x3A, 0x002A, 0x01E8, 0x01E7, 0x01E5, 0x01E6),   # N64 STAGE_TEST_MP2
    Slot(0x3E, 0x002E, 0x01F8, 0x01F7, 0x01F5, 0x01F6),   # MP6
    Slot(0x3F, 0x002F, 0x01FC, 0x01FB, 0x01F9, 0x01FA),   # MP7
    Slot(0x40, 0x0030, 0x0200, 0x01FF, 0x01FD, 0x01FE),   # MP8
    Slot(0x46, 0x0036, 0x0218, 0x0217, 0x0215, 0x0216),   # MP14
    Slot(0x48, 0x0038, 0x0220, 0x021F, 0x021D, 0x021E),   # MP16
    Slot(0x49, 0x0039, 0x0224, 0x0223, 0x0221, 0x0222),   # MP17
    Slot(0x4A, 0x003A, 0x0228, 0x0227, 0x0225, 0x0226),   # MP18
    Slot(0x4B, 0x003B, 0x022C, 0x022B, 0x0229, 0x022A),   # MP19
]


def file_path(folder, file_id):
    return f"{folder}/file_{file_id:04X}.bin"
