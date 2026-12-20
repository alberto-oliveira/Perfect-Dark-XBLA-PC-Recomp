# Arena refresh: the development scenarios

Moved here in the cleanup that added `tools/debug-bank/arena-refresh.cpp`. Most need the
TEMP_ATMO cvars from that file (`pd_temp_atmo_*`), which are no longer in the build.

- `villa-roof-probe/`: step 3's probe of Villa's roof: tp onto the roof's parts, `pos`
  and screenshots, to find where the player can stand (rooms 77 and 101).
- `atmo-probe/`: step 4's go/no-go for each atmosphere lever (room brightness, Lights1
  tint, room colour floats, object shade, sky donor, env donor and our own fog entry),
  shots on Villa and Complex.
- `atmo-live/`: the live env (0x825C1180) written every frame (`pd_temp_atmo_live`,
  `fogmin:fogmax:r:g:b`), to tune the presets' fog in live units.
- `atmo-flash/`: Blackout's gunfire light: bursts of fire with shots timed during them.
- `arena-mods-look/`: holds the F8 mod menu and the F9 panel open, to look at them by hand
  (overlays are in neither `shot` nor a window capture).
- `night-sky/`: Night on Villa with another stage's skybox (`-Vars sky=<decimal stage>`,
  `pd_temp_atmo_sky` winning over the preset's), four shots from the roof. Chose 0x34
  over 0x30 (a city skyline in its texture).

To use one again, put the TEMP_ATMO code back and copy its folder into `tools\test-scripts\`.
