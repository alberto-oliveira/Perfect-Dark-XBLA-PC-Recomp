"""Puts the pictures of a "ragdoll-looks" run together, one row per death: python looks.py <out.png> [client|host] [death ...]"""
import os
import sys
from PIL import Image

out, who, deaths = sys.argv[1], (sys.argv[2:3] or ["client"])[0], [int(a) for a in sys.argv[3:]] or range(9)
folder, prefix = {"client": (r"F:\Workspace\pd-clients\pd-wt-client\screenshots", "looks-"),
                  "host": (r"F:\Workspace\git\pd-wt\out\build\win-amd64-release\screenshots", "looks-host-")}[who]
rows = []
for d in deaths:
    row = []
    for n in range(8):
        path = os.path.join(folder, f"{prefix}{d}-{n}.png")
        if os.path.exists(path):
            im = Image.open(path).convert("RGB")
            w, h = im.size
            row.append(im.crop((w * 12 // 100, h // 5, w * 88 // 100, h * 95 // 100)).resize((480, 266)))
    if row:
        rows.append(row)
per = 4 if who == "client" else 3
lines = [row[i:i + per] for row in rows for i in range(0, len(row), per)]
sheet = Image.new("RGB", (480 * per, 266 * len(lines)))
for y, line in enumerate(lines):
    for x, im in enumerate(line):
        # The game's pictures are dark: lifted, so that the body can be seen.
        sheet.paste(im.point([min(255, int(255 * (v / 255) ** 0.6)) for v in range(256)] * 3), (480 * x, 266 * y))
sheet.save(out)
