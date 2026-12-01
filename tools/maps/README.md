# tools/maps: custom map tools

The custom maps mod (`docs/plans/custom-maps.md`). The file formats and design metrics are in `docs/research/stage-files.md`.

| File | What it does |
|---|---|
| `pdmap/` | Reads and writes PD stage files: `bg.py` (rooms, portals, display lists), `tiles.py` (collision), `pads.py` (pads, bot waypoints), `setup.py` (spawns), `rzip.py` (Rare's compression), `stages.py` (the arenas and the free stage slots), `binio.py` (big-endian helpers). |
| `check_vanilla.py [files dir]` | Round-trips the 16 vanilla arenas through `pdmap` and lists what their display lists use. It must say `FAILURES: 0` after any change to `pdmap`. |
| `metrics.py [files dir]` | Design metrics of the vanilla arenas (size, levels, floor per room, loops, routes between spawns, light), grouped by the arenas we like and dislike. |

Setup, once:
```
tools\models\pdunpack\pdunpack.exe pack game\DataFiles\PackedSegFile all C:\pd-unpack\files
```
Then run the scripts with `python -I tools\maps\<script>.py C:\pd-unpack\files`.
