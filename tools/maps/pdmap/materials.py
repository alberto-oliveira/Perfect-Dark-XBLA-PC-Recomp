"""Materials: how vanilla rooms draw each texture, so our rooms draw it the same way.

A room display list switches texture with a short block of commands, e.g.
(Felicity):

    E7000000 00000000   pipe sync
    BA001402 00100000   other mode (cycle type)
    B900031D 0C182078   render mode (opaque, z-buffered...)
    FC26A004 1F1093FF   combiner: texture x vertex colour
    BA001001 00010000   other mode (texture filter...)
    BB003001 FFFFFFFF   G_TEXTURE: on, scale 1.0, mip levels
    C0080002 0000024F   PD's "load texture 0x24F" (w0: wrap/shift/LOD bits)
    BA001102 00000000   other mode (texture LUT)
    BA000C02 00002000   other mode (texture detail)
    B7000000 00002000   geometry mode: cull back faces
    FB000000 000000FF   env colour

The values that depend on the texture (BB's mip levels, C0's bits, the render
mode for see-through textures) are copied from a vanilla room that uses that
texture, which is the safest way to make 4J's display-list interpreter happy.
`build_table` scans every stage's bg file once; the result is saved as
tools/maps/data/materials.json (texture -> its commands and N64 size).
"""
import json
import os
import struct
from collections import Counter, defaultdict

from .bg import BgFile, G_TEXCMD, G_COL, G_VTX, G_TRI4, G_ENDDL

DATA = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data", "materials.json")


def n64_sizes(textures_raw_path):
    """Texture number -> (N64 width, N64 height), from Textures.raw's 4J records."""
    with open(textures_raw_path, "rb") as f:
        head = f.read(4)
        count = struct.unpack(">I", head)[0]
        recs = f.read(52 * count)
    out = {}
    for n in range(count):
        r = recs[n * 52:(n + 1) * 52]
        out[n] = (struct.unpack(">I", r[12:16])[0], struct.unpack(">I", r[16:20])[0])
    return out


def build_table(files_dir, textures_raw_path):
    """Scan every bg file for the commands each texture is drawn with."""
    sizes = n64_sizes(textures_raw_path)
    seen = defaultdict(Counter)   # texture -> Counter(material tuple)
    stages = defaultdict(set)
    for fid in range(1, 0x3D):
        path = os.path.join(files_dir, f"file_{fid:04X}.bin")
        if not os.path.exists(path) or os.path.getsize(path) < 4096:
            continue
        try:
            bg = BgFile.parse(open(path, "rb").read())
        except Exception:
            continue
        for g in bg.room_gfx.values():
            for _, cmds in g.live_dls():
                state = {}           # the latest value of each kind of command
                for w0, w1 in cmds:
                    op = w0 >> 24
                    if op in (G_VTX, G_COL, G_TRI4, G_ENDDL):
                        continue
                    if op == 0xBA:   # other mode: keyed by which bits it sets
                        state[("BA", w0 & 0xFFFF00)] = (w0, w1)
                    elif op == G_TEXCMD:
                        tex = w1 & 0xFFF
                        material = tuple(sorted((k if isinstance(k, str) else f"{k[0]}{k[1]:06X}", v)
                                                for k, v in state.items()))
                        seen[tex][(w0, w1 & ~0xFFF, material)] += 1
                        stages[tex].add(fid)
                    else:
                        state[f"{op:02X}"] = (w0, w1)
    table = {}
    for tex, counter in seen.items():
        (c0w0, c0w1hi, material), uses = counter.most_common(1)[0]
        table[str(tex)] = {
            "n64": list(sizes.get(tex, (0, 0))),
            "c0": [c0w0, c0w1hi],
            "state": {k: list(v) for k, v in material},
            "uses": sum(counter.values()),
            "bg_files": sorted(stages[tex]),
        }
    return table


OWN = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "textures", "own.json")


def load():
    with open(DATA, encoding="utf-8") as f:
        table = {int(k): v for k, v in json.load(f).items()}
    # our own textures (textures/make.py) are drawn as the texture they were made like
    with open(OWN, encoding="utf-8") as f:
        for k, v in json.load(f).items():
            table[int(k, 16)] = dict(table[int(v["like"], 16)], n64=v["n64"], bg_files=[], uses=0)
    return table


if __name__ == "__main__":
    import sys
    t = build_table(sys.argv[1], sys.argv[2])
    os.makedirs(os.path.dirname(DATA), exist_ok=True)
    with open(DATA, "w", encoding="utf-8") as f:
        json.dump(t, f, indent=0, sort_keys=True)
    print(f"{len(t)} textures -> {DATA}")
