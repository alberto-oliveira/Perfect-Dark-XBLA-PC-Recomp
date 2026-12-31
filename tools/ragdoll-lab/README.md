# Ragdoll lab

Runs the ragdolls' physics (`src/pd_ragdoll_physics.h`) outside the game: hundreds of deaths in a few
seconds, drawn as pictures or summed up as numbers. Change the physics, look here first, then in the game.
Plan: [docs/plans/ragdoll-rework.md](../../docs/plans/ragdoll-rework.md).

Needs `clang++`, Python with `numpy` and `Pillow`. Everything it makes goes to `out/ragdoll-lab/`, which
is not in git: the mesh and the poses come from the game.

| File | What it does |
|---|---|
| `lab.cpp` | the lab: worlds made of boxes (`flat`, `wall`, `corner`, `stairs`, `slope`, `ledge`, `crate`), a body dying in them |
| `sheet.sh <name> <scene> [push] [first] [rows] [turn]` | builds it and draws `<name>.png`: a row per death, a column per moment, the last one from above |
| `stats.sh [push] [count]` | many deaths in every scene; how many look wrong and why (still moving, inside a box, a leg in the air, limbs through each other, a joint pulled apart, a jump) |
| `stack.py <out> <name> ...` | puts pictures under each other |
| `export.py` | makes the lab's input: `mesh` from an unpacked body, `starts` from poses recorded in the game; `angles` prints how far each joint goes in them |
| `film.py <seconds> <out.png>` | in the game: follows a running `ragdoll-auto` match and takes pictures of the bodies |
| `looks.py <out.png> [client\|host] [death ...]` | in the game: the pictures of a `ragdoll-looks` run on one sheet |

`sheet.sh` also reads `LAB_PICK="39 100"` (only these deaths), `LAB_SHAPES=1` (the capsules instead of the
body) and `LAB_TRACE=1` (which part still moves, and what pushes it).

The poses were recorded with a probe that is no longer in the game (`ProbePose` in
`tools/debug-bank/ragdoll-rework.cpp`). They are in `out/ragdoll-lab/starts.txt`.
