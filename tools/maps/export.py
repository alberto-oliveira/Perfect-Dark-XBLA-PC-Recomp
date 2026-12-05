"""Export a map script to a custom map folder the game loads.

  python -I tools/maps/export.py tools/maps/maps/hello.py [out folder]

The map script defines `MAP` (a pdmap.geom.Map). The default output folder
is game/DataFiles/custom_maps/<script name>. Writes bg.bin, tiles.bin,
pads.bin, setup.bin, map.txt, preview.png and report.txt, and checks the
result by reading the files back with pdmap's readers.
"""
import os
import runpy
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from pdmap import build as builder, preview  # noqa: E402
from pdmap.bg import BgFile  # noqa: E402
from pdmap.tiles import TilesFile  # noqa: E402
from pdmap.pads import PadsFile  # noqa: E402

REPO = os.path.dirname(os.path.dirname(HERE))


def export(script, out=None):
    name = os.path.splitext(os.path.basename(script))[0]
    out = out or os.path.join(REPO, "game", "DataFiles", "custom_maps", name)
    m = runpy.run_path(script)["MAP"]
    files, report, extra = builder.build(m)

    # Read everything back: the files must parse with the same readers that
    # round-trip the vanilla arenas.
    bg = BgFile.parse(files["bg.bin"])
    assert bg.roomcount == len(m.rooms) + 1, "bg: room count"
    assert bg.write() == files["bg.bin"], "bg: not stable through read/write"
    assert TilesFile.parse(files["tiles.bin"]).write() == files["tiles.bin"], "tiles: not stable"
    assert PadsFile.parse(files["pads.bin"]).write(keep_stored=True) == files["pads.bin"], "pads: not stable"

    os.makedirs(out, exist_ok=True)
    for fname, data in files.items():
        with open(os.path.join(out, fname), "wb") as f:
            f.write(data)
    with open(os.path.join(out, "map.txt"), "w", encoding="utf-8") as f:
        try:
            src = os.path.relpath(script, REPO)
        except ValueError:                       # a script on another drive
            src = os.path.abspath(script)
        f.write(f"# Made by tools/maps/export.py from {src}\n")
        f.write(f"name = {m.name}\n")
        for k, v in m.settings.items():
            f.write(f"{k} = {v}\n")
        for k, v in m.mechanics_settings().items():
            f.write(f"{k} = {v}\n")
    preview.render(m, extra["faces"], extra["points"], extra["links"], os.path.join(out, "preview.png"))
    text = "\n".join(report.lines + [f"WARNING: {w}" for w in report.warnings])
    with open(os.path.join(out, "report.txt"), "w", encoding="utf-8") as f:
        f.write(text + "\n")
    print(text)
    print(f"-> {out}")
    return out, report


if __name__ == "__main__":
    export(*sys.argv[1:])
