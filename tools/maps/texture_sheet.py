"""Contact sheets of the textures vanilla rooms use, for choosing map textures.

  python -I tools/maps/texture_sheet.py F:/Workspace/pd-unpack/png out_dir [bg file ids, hex, comma separated]

Writes sheet_N.png files: each texture with its number (hex) under it,
ordered by how often vanilla rooms use it. Only standard opaque textures.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdmap import materials, png  # noqa: E402

OPAQUE_B9 = 0x0C182078


def main(png_dir, out_dir, files=None):
    table = materials.load()
    want = {int(x, 16) for x in files.split(",")} if files else None
    texs = [t for t, m in table.items()
            if m["state"].get("B9", [0, 0])[1] == OPAQUE_B9
            and (want is None or want & set(m["bg_files"]))
            and os.path.exists(os.path.join(png_dir, f"tex_{t:04X}.png"))]
    texs.sort(key=lambda t: -table[t]["uses"])
    os.makedirs(out_dir, exist_ok=True)
    cols, size, per = 10, 96, 60
    for sheet in range((len(texs) + per - 1) // per):
        chunk = texs[sheet * per:(sheet + 1) * per]
        rows = (len(chunk) + cols - 1) // cols
        c = png.Canvas(cols * (size + 8), rows * (size + 20))
        for i, t in enumerate(chunk):
            x, y = (i % cols) * (size + 8), (i // cols) * (size + 20)
            try:
                c.blit(png.read(os.path.join(png_dir, f"tex_{t:04X}.png")), x, y, size)
            except Exception:
                continue
            c.text(x + 2, y + size + 4, f"{t:X}")
        path = os.path.join(out_dir, f"sheet_{sheet}.png")
        c.save(path)
        print(path, len(chunk))


if __name__ == "__main__":
    main(*sys.argv[1:])
