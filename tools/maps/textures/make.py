"""Our own textures for the maps: draws the pictures and packs them for the game.

  python tools\\maps\\textures\\make.py

The game can't take new textures, so each one sits in the place of one that no match draws
(docs/research/gun-models.md, section 8; the numbers and what they hold: own.json):
  "like"  the game's texture whose size and format it gets (256 x 256 here)
  "n64"   the size the replaced one counts its texture coordinates in
Writes tex_XXXX.png here, and tex_XXXX.bin and .hdr to game/DataFiles/override, where the
game reads them. Everybody in a match needs those files.
"""
import json
import math
import os
import subprocess
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SIZE, FINE = 256, 4                              # drawn four times as large, then scaled down
S = SIZE * FINE


def plate(shade):
    """Dark metal, a little brighter in the middle."""
    im = Image.new("RGB", (S, S))
    d = ImageDraw.Draw(im)
    for r in range(S, 0, -8):
        f = 1 - 0.45 * r / S
        d.ellipse([S / 2 - r, S / 2 - r, S / 2 + r, S / 2 + r], fill=tuple(int(c * f) for c in shade))
    return im


def glowing(im, draw, colour, core, blur):
    """Shapes of light: draw(d, fill) twice, blurred in `colour` and sharp in `core`."""
    halo, sharp = Image.new("RGB", (S, S)), Image.new("RGB", (S, S))
    draw(ImageDraw.Draw(halo), colour)
    draw(ImageDraw.Draw(sharp), core)
    halo = halo.filter(ImageFilter.GaussianBlur(blur * FINE))
    im = ImageChops.add(im, halo)
    im = ImageChops.add(im, halo.filter(ImageFilter.GaussianBlur(blur * FINE)))
    return ImageChops.lighter(im, sharp)


def teleporter():
    """Rings round a bright core, with a broken outer ring: something that swallows you."""
    im, c = plate((40, 46, 66)), S / 2

    def rings(d, fill):
        for r, wide in ((0.43, 10), (0.31, 7), (0.2, 7)):
            box = [c - r * S, c - r * S, c + r * S, c + r * S]
            for k in range(6) if r > 0.4 else (0,):
                a = (k * 60 + 6, k * 60 + 54) if r > 0.4 else (0, 360)
                d.arc(box, *a, fill=fill, width=wide * FINE)
        for k in range(6):                       # spokes, pointing in
            a = math.radians(k * 60 + 30)
            p = lambda r, off: (c + math.cos(a + off) * r * S, c + math.sin(a + off) * r * S)
            d.polygon([p(0.39, -0.1), p(0.39, 0.1), p(0.33, 0)], fill=fill)
        d.ellipse([c - 0.1 * S, c - 0.1 * S, c + 0.1 * S, c + 0.1 * S], fill=fill)
    return glowing(im, rings, (70, 40, 190), (150, 205, 255), 9)


def jump_pad():
    """Three arrowheads, brighter and brighter: that way, and up. They point to the top."""
    im = plate((62, 52, 44))
    d = ImageDraw.Draw(im)
    for k in range(8):                           # hazard stripes along the two sides
        for x in (0.0, 0.9):
            y = k / 8
            d.polygon([(S * a, S * b) for a, b in ((x, y + 0.06), (x + 0.1, y), (x + 0.1, y + 0.06), (x, y + 0.12))], fill=(225, 165, 30))
    for k, (colour, core) in enumerate((((90, 25, 0), (200, 80, 15)), ((150, 50, 0), (255, 140, 30)), ((200, 80, 0), (255, 225, 130)))):
        y = 0.72 - 0.25 * k

        def arrow(d, fill, y=y):
            d.polygon([(S * a, S * b) for a, b in ((0.5, y - 0.16), (0.84, y + 0.1), (0.84, y + 0.22), (0.5, y - 0.04), (0.16, y + 0.22), (0.16, y + 0.1))], fill=fill)
        im = glowing(im, arrow, colour, core, 7)
    return im


# The pit's three looks: the liquid, what its veins add to it, and what the brightest veins add on top.
# The lamps in the pit (pd_light in the map's "abyss" layer) need the same colour.
PITS = {"toxic": ([3, 20, 8], [70, 215, 50], [150, 40, 110]),             # lamps 90 255 70
        "lava": ([26, 5, 2], [235, 75, 5], [30, 150, 70]),                # lamps 255 110 40
        "plasma": ([10, 4, 26], [130, 50, 225], [110, 170, 30])}          # lamps 150 90 255


def pit(look="toxic"):
    """Glowing veins on a dark liquid. It repeats without a seam: every distance and
    every wave goes round the picture's edges."""
    rng = np.random.default_rng(15)
    y, x = np.mgrid[0:SIZE * 2, 0:SIZE * 2] / (SIZE * 2)
    turn = 2 * math.pi
    u = x + 0.022 * np.sin(turn * (2 * y + x)) + 0.012 * np.sin(turn * (5 * y - 3 * x) + 1)
    v = y + 0.022 * np.sin(turn * (2 * x - y) + 2) + 0.012 * np.sin(turn * (4 * x + 3 * y))
    light = np.zeros_like(x)
    for cells, strength in ((26, 1.0), (70, 0.35)):
        far = np.full((2,) + x.shape, 9.0)                       # to the nearest two of some points
        for px, py in rng.random((cells, 2)):
            dx, dy = np.abs(u - px) % 1, np.abs(v - py) % 1
            d = np.hypot(np.minimum(dx, 1 - dx), np.minimum(dy, 1 - dy))
            far = np.sort(np.concatenate((far, d[None])), axis=0)[:2]
        edge = (far[1] - far[0]) * math.sqrt(cells)              # 0 half way between two points: a vein
        light += strength * np.exp(-(edge * 5.5) ** 1.2)
    light *= 0.62 + 0.38 * np.sin(turn * (x + y) + 0.5) * np.sin(turn * (x - y) + 1)          # not the same everywhere
    light = np.clip(light, 0, 1)[..., None]
    liquid, veins, brightest = (np.array(c) for c in PITS[look])
    colour = liquid + light * veins + light ** 3 * brightest
    return Image.fromarray(np.clip(colour, 0, 255).astype("uint8"))


def main():
    raw = os.path.join(REPO, "game", "DataFiles", "Textures.raw")
    for number, draw in (("0FA3", pit), ("0FA5", teleporter), ("0FA4", jump_pad)):
        about = json.load(open(os.path.join(HERE, "own.json"), encoding="utf-8"))[number]
        png = os.path.join(HERE, f"tex_{number}.png")
        draw().resize((SIZE, SIZE), Image.LANCZOS).convert("RGBA").save(png)
        out = os.path.join(REPO, "game", "DataFiles", "override", f"tex_{number}.bin")
        subprocess.run([sys.executable, os.path.join(REPO, "tools", "models", "texpack.py"), raw, number, png, "-o", out,
                        "--slot", about["like"]], check=True)


if __name__ == "__main__":
    main()
