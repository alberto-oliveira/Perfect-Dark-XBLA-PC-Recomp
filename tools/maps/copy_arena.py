"""Make a custom map folder from a vanilla arena (a loader test).

Reads the arena's files, writes them back through pdmap's writers (so the
copy also tests the writers in the game) and saves them as a custom map:

  python -I tools/maps/copy_arena.py Felicity game/DataFiles/custom_maps/felicity-copy

The game then offers it in Game Setup > Arena > Custom Maps, on a free stage
slot, as "<arena> Copy".
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdmap.bg import BgFile  # noqa: E402
from pdmap.tiles import TilesFile  # noqa: E402
from pdmap.pads import PadsFile  # noqa: E402
from pdmap.stages import ARENAS, file_path  # noqa: E402


def main(arena_name, out, files="F:/Workspace/pd-unpack/files"):
    arena = next(a for a in ARENAS if a.name.lower() == arena_name.lower())
    read = lambda fid: open(file_path(files, fid), "rb").read()  # noqa: E731
    os.makedirs(out, exist_ok=True)
    outputs = {
        "bg.bin": BgFile.parse(read(arena.bg)).write(),
        "tiles.bin": TilesFile.parse(read(arena.tiles)).write(),
        "pads.bin": PadsFile.parse(read(arena.pads)).write(),
        "setup.bin": read(arena.mpsetup),   # the arena's own multiplayer setup, as is
    }
    for name, data in outputs.items():
        with open(os.path.join(out, name), "wb") as f:
            f.write(data)
    with open(os.path.join(out, "map.txt"), "w", encoding="utf-8") as f:
        f.write(f"# A copy of {arena.name} (tools/maps/copy_arena.py), to test the custom map loader.\n")
        f.write(f"name = {arena.name} Copy\n")
    print(f"{arena.name} -> {out}: " + ", ".join(f"{n} {len(d)} B" for n, d in outputs.items()))


if __name__ == "__main__":
    main(*sys.argv[1:])
