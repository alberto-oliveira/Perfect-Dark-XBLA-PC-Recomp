# Lighting: the development scenarios

Moved here in the lighting cleanup (2026-12-22), beside `tools/debug-bank/lighting.cpp`.
`light-probe`, `light-looks` and `light-ao` need the TEMP_LIGHT cvars from that file
(`gpu_native_probe_light*`, `pd_temp_light_look_*`, `gpu_native_ao_show/_radius/_power`),
which are no longer in the build; `light-gunfire` needs the Gunfire Light
(`tools/debug-bank/lighting-gunfire.cpp`).

- `light-probe/`: step 1's go/no-go: each probe mode (tint, depth, crude AO, camera light,
  depth-read check) at the game's copy and before the depth-clearing quad; a frame traced
  and GPU-timed; the Longshot's scope, the Farsight and the pause menu with the tint.
- `light-looks/`: step 3, the Stage Looks: `-Vars stage=<n>,x,y,z,th,sw`; Classic and
  Enhanced shots four ways, then a sweep of the haze start.
- `light-ao/`: step 4, Ambient Occlusion: `-Vars stage=<n>,x,y,z,th,verta`; Off / Low /
  High, the occlusion shown, a radius and factor sweep, a GPU-timed frame, the scope,
  the Farsight and the pause menu.
- `light-phantom/`: the Phantom's black square at a burst's end (`-ExtraArgs
  pd_file_override`, `-Vars ao,looks,tag`): it was texpack's DXT1 frames, not the lighting.
  Needs only real settings.
- `light-gunfire/`: step 2, the removed Gunfire Light.

To use one again, put the code back and copy its folder into `tools\test-scripts\`.
