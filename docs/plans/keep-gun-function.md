# Remembered gun functions (branch `keep-gun-function`)

**Goal.** As on the N64, each weapon keeps the function (1st or 2nd) a player last chose
for it, after dying and after losing the weapon and picking it up again.

## How the game stores the choice

One bit per weapon in the player config (`g_PlayerConfigsArray`, 0x82641950, 216 bytes
each): `gunfuncs`, 6 bytes at +199, bit `weapon - 1`, set = the 2nd function (N64:
`mpchrconfig.gunfuncs[6]`, read by `bgun_is_using_secondary_function`, the port's
sub_821775F0). The N64 clears the bits only for a new profile and at boot. The port (4J)
adds clears (verified in the game image, `tools/re`):

| Where | Function | Clears | Mod |
|---|---|---|---|
| 0x820FDAF4..0x820FDAFC | bondstartnewlife sub_820FDA68 (respawn) | all 6 bytes | skipped |
| 0x82172BFC..0x82172C04 | sub_82172B00 (gun reset; from the death sub_820FD1F0 and the dead player's tick sub_820FF678) | all 6 bytes | skipped |
| 0x82107064 | inv_remove_item sub_82106FE8 | the HELD weapon's bit, whenever any weapon leaves the inventory | skipped |
| 0x821817A0 | sub_821810C8 from lv_init sub_8218A528 (match start) | all 6 bytes | kept: every match starts on the 1st functions |

Not touched: the config/profile setup at boot (sub_821D1028, sub_821D28A0) and the toggles
themselves (sub_820F2988, sub_8217D148, sub_821807A0).

## Changes

- `perfect_dark_config.toml`: three midasm hooks, each with `jump_address_on_true` past
  the clearing store(s).
- `src/perfect_dark_hooks.cpp`: `PdHookKeepGunFuncRespawn/Death/Remove` -> `KeepGunFunc`,
  with a `TEMP_GUNFUNC` log line (site, player, the 6 bytes kept).
- Found in the first `gunfunc` run: a remote player's gun sync (sub_821807A0) sends
  `held weapon | 0x80 (2nd function)` (word at 84(r1)), but the receiver applies the flag
  to the weapon ITS copy of the player holds, which lags a switch by ~15 frames. With the
  bits kept, the host's Falcon 2 choice landed on Unarmed's bit on the client (`03`).
  `PdHookGunFuncSyncWeapon` (0x82180B68, after `lbz r9,5544(r11)`) makes r9 the sent
  weapon, so the flag lands on the right bit (`02`).
- `src/main.cpp`: setting `pd_keep_gun_function` (default on, multiplayer only).

## Tests

- Scripted `gunfunc` (2 copies): the host chooses the Falcon 2's 2nd function, the client
  kills it, the host respawns and picks the Falcon 2 again; host and client peek the
  host's bits (`02` expected). Baseline with `-ExtraArgs no-pd_keep_gun_function` (`00`).
- Hands-on `gunfunc-handson` (2 copies): die with 2nd functions chosen and check them
  after respawn and after picking the weapons up again; get disarmed (Unarmed's 2nd
  function) and pick the weapon up; the next match starts on the 1st functions.

## Cleanup

Remove the `TEMP_GUNFUNC` log (into `tools/debug-bank/`), then the PR to `dev`.
