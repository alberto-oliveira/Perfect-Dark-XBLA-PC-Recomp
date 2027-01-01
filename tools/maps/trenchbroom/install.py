"""Install (or update) the Perfect Dark profile for TrenchBroom, in the user's games folder.

  python tools\\maps\\trenchbroom\\install.py          (with TrenchBroom closed)

Writes the game's settings, the entities (pd.fgd) and the textures. The maps folder there and
TrenchBroom's own preferences are not touched. In TrenchBroom, once: Preferences > Games >
Perfect Dark > Game Path = the folder this prints.

The textures come from F:\\Workspace\\pd-unpack (README.md, "The viewer"). The game mirrors some of them as
they repeat and TrenchBroom can't, so those are saved twice as wide (or high), with their
mirror image in the second half. Their sizes as unpacked go to data/texsizes.json: a side's
numbers in a .map count in these pixels.
"""
import json
import os
import shutil
import subprocess
import sys
from multiprocessing import Pool

from PIL import Image, ImageDraw, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from pdmap import materials  # noqa: E402
from pdmap.build import C0_S_SHIFT, C0_T_SHIFT, C0_MIRROR  # noqa: E402

PNG = [os.path.join(os.path.dirname(HERE), "textures"), r"F:\Workspace\pd-unpack\png-alpha", r"F:\Workspace\pd-unpack\png"]     # ours, then the see-through ones
OUT = os.path.join(os.environ["APPDATA"], "TrenchBroom", "games", "PerfectDark")
SIZES = os.path.join(os.path.dirname(HERE), "data", "texsizes.json")

# The textures that say what a piece is for, not how it looks: name -> colour, see-through?
WORKING = {"skip": (90, 30, 90), "door": (50, 90, 150), "glass": (150, 215, 255), "zone": (255, 170, 60),
           "barrier": (220, 60, 60), "ramp": (90, 190, 90), "room": (90, 200, 120)}

CONFIG = {
    "version": 9, "name": "Perfect Dark", "icon": "Icon.png",
    "fileformats": [{"format": "Valve", "initialmap": "initial_valve.map"}],
    "filesystem": {"searchpath": ".", "packageformat": {"extension": ".pak", "format": "idpak"}},
    "materials": {"root": "textures", "format": {"extensions": [".png"], "format": "image"}},
    "entities": {"definitions": ["pd.fgd"], "defaultcolor": "0.6 0.6 0.6 1.0"},
    "tags": {
        "brush": [{"name": n, "attribs": ["transparent"], "match": "classname", "pattern": c} for n, c in (
            ("Rooms", "pd_room"), ("Glass", "pd_glass"), ("Zones", "pd_zone"), ("Deadly", "pd_deadly"),
            ("Lifts", "pd_lift"), ("Lasers", "pd_laser"))],
        "brushface": [{"name": "Never seen", "attribs": [], "match": "material", "pattern": "skip"},
                      {"name": "Invisible walls", "attribs": ["transparent"], "match": "material", "pattern": "barrier"},
                      {"name": "Invisible ramps", "attribs": ["transparent"], "match": "material", "pattern": "ramp"}]},
    "faceattribs": {"defaults": {"scale": [0.125, 0.125]}, "surfaceflags": [], "contentflags": []},
}


def texture(job):
    """Save one texture for TrenchBroom; returns its size as unpacked."""
    number, twice_s, twice_t = job
    path = next((p for p in (os.path.join(d, f"tex_{number:04X}.png") for d in PNG) if os.path.exists(p)), None)
    if path is None:
        return number, None
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    big = Image.new("RGBA", (w * (1 + twice_s), h * (1 + twice_t)))
    big.paste(im, (0, 0))
    if twice_s:
        big.paste(ImageOps.mirror(im), (w, 0))
    if twice_t:
        big.paste(ImageOps.flip(big.crop((0, 0, big.width, h))), (0, h))
    if big.getextrema()[3][0] == 255:
        big = big.convert("RGB")
    big.save(os.path.join(OUT, "textures", "pd", f"tex_{number:04X}.png"), compress_level=1)
    return number, [w, h]


def main():
    if "trenchbroom" in subprocess.run(["tasklist"], capture_output=True, text=True).stdout.lower():
        raise SystemExit("TrenchBroom is open: close it first")
    os.makedirs(os.path.join(OUT, "textures", "pd"), exist_ok=True)
    jobs = []
    for number, m in sorted(materials.load().items()):
        w0 = m["c0"][0]
        jobs.append((number, (w0 >> C0_S_SHIFT) & 3 == C0_MIRROR, (w0 >> C0_T_SHIFT) & 3 == C0_MIRROR))
    with Pool(4) as pool:
        sizes = {n: size for n, size in pool.map(texture, jobs, chunksize=16) if size}
    with open(SIZES, "w", encoding="utf-8", newline="\n") as f:
        f.write("{" + ",\n ".join(f'"{n:04X}": {json.dumps(size)}' for n, size in sizes.items()) + "}\n")
    for name, colour in WORKING.items():
        im = Image.new("RGB", (64, 64), colour)
        draw = ImageDraw.Draw(im)
        draw.rectangle((0, 0, 63, 63), outline=tuple(c * 2 // 3 for c in colour), width=3)
        draw.text((8, 26), name, fill=(0, 0, 0))
        im.save(os.path.join(OUT, "textures", "pd", name + ".png"))
    icon = Image.new("RGBA", (32, 32), (20, 24, 40, 255))
    ImageDraw.Draw(icon).text((8, 10), "PD", fill=(90, 200, 255, 255))
    icon.save(os.path.join(OUT, "Icon.png"))
    shutil.copy(os.path.join(HERE, "pd.fgd"), OUT)
    with open(os.path.join(OUT, "GameConfig.cfg"), "w", newline="\n") as f:
        json.dump(CONFIG, f, indent=4)
    with open(os.path.join(OUT, "initial_valve.map"), "w", newline="\n") as f:
        f.write('// Game: Perfect Dark\n// Format: Valve\n// entity 0\n{\n"classname" "worldspawn"\n"mapversion" "220"\n}\n')
    print(f"{len(sizes)} textures -> {OUT}")


if __name__ == "__main__":
    main()
