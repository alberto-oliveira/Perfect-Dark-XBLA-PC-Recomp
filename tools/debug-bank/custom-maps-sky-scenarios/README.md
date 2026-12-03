# Custom maps: the sky investigation (2026-12-03)

Scenarios used to find why open roofs on custom slots showed a black sky (answer and
skybox table: docs/research/stage-files.md, "The sky"). Not run by anything; kept so
the experiments can be repeated.

- `sky-probe`: logs the Arena table (g_MpArenas 0x825DD560, 17 x 6 bytes) from the lobby.
- `sky-ref`: vanilla Villa (Arena row 11), from the open-air point (-4264, -633, -2339):
  screenshots up and around, peeks of the env struct 0x825C1180, env globals
  0x82629D00, stage index 0x825C1150, g_Stages 0x825C2790, fog table 0x825C1288 and
  no-fog table 0x825C14F0; then zeroes the env sky mid-match (the sky stays).
- `sky-copy`: the same on Villa's files as a custom map (row 29 then), then all 9
  skyboxes in turn by poking the pointer at 0x82644720 (screenshots skybox-*.png).

To rerun: move `game/DataFiles/custom_maps_off/villa-copy` (made with
`python -I tools/maps/copy_arena.py Villa game/DataFiles/custom_maps/villa-copy`, plus
`sky = 0x45` in its map.txt) into `game/DataFiles/custom_maps/`, and fix the Arena row
in `sky-copy` (custom maps are listed in folder order from row 27).
