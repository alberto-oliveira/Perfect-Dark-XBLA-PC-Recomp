"""Export a map to a custom map folder the game loads.

  python tools/maps/export.py tools/maps/maps/tower.map [out folder]

The map is a TrenchBroom .map, or a script that defines `MAP` (a pdmap.geom.Map). The
default output folder is game/DataFiles/custom_maps/<file name>. Writes bg.bin, tiles.bin,
pads.bin, setup.bin, map.txt, preview.png and report.txt, and checks the
result by reading the files back with pdmap's readers.
"""
import os
import runpy
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from pdmap import build as builder, preview  # noqa: E402
from pdmap.bg import BgFile  # noqa: E402
from pdmap.tiles import TilesFile  # noqa: E402
from pdmap.pads import PadsFile  # noqa: E402

try:
    import checks
    from pdmap.drawn import Drawn
except ImportError:      # python -I hides a numpy installed with pip --user
    checks = None

REPO = os.path.dirname(os.path.dirname(HERE))


def load_source(path):
    """The Map a file describes: a script's MAP, or a TrenchBroom .map."""
    if path.lower().endswith(".map"):
        from pdmap.mapsource import MapFromFile
        return MapFromFile(path)
    return runpy.run_path(path)["MAP"]


def compare_with_last(path, out):
    """Was a whole room moved since the last export? A copy of the .map is kept beside the
    game's files, to compare the next one with."""
    from pdmap.mapfile import MapFile
    from pdmap.mapsource import moved_layers
    last = os.path.join(out, "source.map")
    found = moved_layers(MapFile.load(last), MapFile.load(path)) if os.path.exists(last) else []
    shutil.copy(path, last)
    return found


def export(script, out=None):
    name = os.path.splitext(os.path.basename(script))[0]
    out = out or os.path.join(REPO, "game", "DataFiles", "custom_maps", name)
    m = load_source(script)
    files, report, extra = builder.build(m)

    # Read everything back: the files must parse with the same readers that
    # round-trip the vanilla arenas.
    bg = BgFile.parse(files["bg.bin"])
    assert bg.roomcount == len(m.rooms) + 1, "bg: room count"
    assert bg.write() == files["bg.bin"], "bg: not stable through read/write"
    assert TilesFile.parse(files["tiles.bin"]).write() == files["tiles.bin"], "tiles: not stable"
    assert PadsFile.parse(files["pads.bin"]).write(keep_stored=True) == files["pads.bin"], "pads: not stable"

    os.makedirs(out, exist_ok=True)
    if script.lower().endswith(".map"):
        m.problems += compare_with_last(script, out)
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
    found = []
    if checks:
        found, lines = checks.run(Drawn(bg), m, extra["points"], extra["faces"])
        report.lines += lines
    preview.render(m, extra["faces"], extra["points"], extra["links"], os.path.join(out, "preview.png"))
    text = "\n".join(report.lines + [f"WARNING: {w}" for w in report.warnings] +
                     [f"CHECK {p['kind']}: {p['text']}, {p['room']}, at {p['at']}" for p in found])
    with open(os.path.join(out, "report.txt"), "w", encoding="utf-8") as f:
        f.write(text + "\n")
    print(text)
    print(f"-> {out}")
    return out, report


if __name__ == "__main__":
    export(*sys.argv[1:])
