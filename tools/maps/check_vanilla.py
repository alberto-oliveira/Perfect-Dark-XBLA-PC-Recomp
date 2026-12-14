"""Check pdmap against the 16 vanilla arenas.

For each arena: parse bg, tiles and pads, write them back and compare the
bytes, and report what the display lists use (opcodes, texture numbers,
anything unusual). This is how we know the readers/writers understand the
formats exactly before the exporter makes new files with them.

Usage: python -I tools/maps/check_vanilla.py F:/Workspace/pd-unpack/files
"""
import os
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdmap.bg import BgFile, G_VTX, G_COL, G_TEXCMD  # noqa: E402
from pdmap.tiles import TilesFile  # noqa: E402
from pdmap.pads import PadsFile  # noqa: E402
from pdmap.stages import ARENAS, file_path  # noqa: E402


def _same_primary(a, b):
    """Room table (positions, lights), portals and their vertices match."""
    return ([(r.pos, r.light_min, r.light_max) for r in a.rooms] == [(r.pos, r.light_min, r.light_max) for r in b.rooms]
            and [(p.room1, p.room2, p.flags, p.vertices) for p in a.portals] == [(p.room1, p.room2, p.flags, p.vertices) for p in b.portals]
            and a.cmds_raw == b.cmds_raw and a.lights_raw == b.lights_raw)


def main(folder):
    all_ops = Counter()
    segs = Counter()
    failures = 0
    for a in ARENAS:
        bgdata = open(file_path(folder, a.bg), "rb").read()
        bg = BgFile.parse(bgdata)
        out = bg.write()
        if not bg.compressed:
            bg_ok = out == bgdata
        else:
            # Compressed parts come back raw, so compare the parsed contents.
            bg2 = BgFile.parse(out)
            bg_ok = (_same_primary(bg, bg2)
                     and all(bg2.room_gfx[r]._raw == g._raw for r, g in bg.room_gfx.items())
                     and (bg2.textures, bg2.bboxes, bg2.allocs, bg2.nlights) == (bg.textures, bg.bboxes, bg.allocs, bg.nlights))
        tdata = open(file_path(folder, a.tiles), "rb").read()
        tiles = TilesFile.parse(tdata)
        tiles_ok = tiles.write() == tdata
        pdata = open(file_path(folder, a.pads), "rb").read()
        pads = PadsFile.parse(pdata)
        pads_ok = pads.write() == pdata
        rooms_ok = sum(1 for r, g in bg.room_gfx.items() if g.write(bg.rooms[r].addr) == g._raw)
        ops = Counter()
        texs = set()
        for g in bg.room_gfx.values():
            ops += g.opcode_counts()
            texs.update(g.texture_numbers())
            for _, cmds in g.live_dls():
                for w0, w1 in cmds:
                    if w0 >> 24 in (G_VTX, G_COL):
                        segs[(w0 >> 24, w1 >> 24)] += 1
        all_ops += ops
        ok = bg_ok and tiles_ok and pads_ok and rooms_ok == len(bg.room_gfx)
        failures += not ok
        print(f"{a.name:12s} rooms {bg.roomcount - 1:3d}  portals {len(bg.portals):4d}  lights {sum(bg.nlights.values()):3d}"
              f"  cmds {len(bg.cmds_raw):5d}B  tex {len(texs):3d}  tris {sum(1 for _ in bg.world_triangles()):6d}"
              f"  | bg {'ok' if bg_ok else 'DIFF'}  rooms {rooms_ok}/{len(bg.room_gfx)}"
              f"{'  (rzip: ' + str(len(bg.compressed)) + ' parts)' if bg.compressed else ''}"
              f"  tiles {'ok' if tiles_ok else 'DIFF'}  pads {'ok' if pads_ok else 'DIFF'}")
    print()
    print("display-list opcodes (all arenas):", {f"{k:02X}": v for k, v in sorted(all_ops.items())})
    print("G_VTX/G_COL segments:", {f"{op:02X}/seg {seg:02X}": v for (op, seg), v in sorted(segs.items())})
    print("FAILURES:", failures)
    return failures


if __name__ == "__main__":
    sys.exit(1 if main(sys.argv[1] if len(sys.argv) > 1 else "F:/Workspace/pd-unpack/files") else 0)
