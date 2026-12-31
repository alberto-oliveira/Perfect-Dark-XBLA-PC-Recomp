# Build checklist

Read before writing weapon code. Names move: to see every place that a finished weapon touches, grep a recent one (`gas`, `hydra`, and its number, e.g. `0x39`) in `src`, `tools` and `packaging`.

**Contents:** where a weapon is registered; patterns to reuse; traps in weapon code; traps in test scripts.

## Where a weapon is registered

| Place | What goes there |
|---|---|
| `src/pd_<name>.h` | Rules, state, messages and constants, with a header comment that explains the weapon. Header-only |
| `src/pd_custom_weapons.h` | Its row in `kList`, before the Wraith Hands (weapons not offered must come last) and with the shared function bit; `BotAs`; `BotPrimaryOnly` or `BotNever` |
| `src/pd_weapon_settings.h` | One row a setting: text, `[host]` flag, F8 range |
| `src/pd_net_msg.h` | Its channel, in the list in the header comment |
| `src/main.cpp` | Glue: install, tick, hits, drawing, simulants |
| `src/perfect_dark_app.h` | Function, ammo and HUD texts |
| `src/perfect_dark_hooks.cpp`, `perfect_dark_config.toml` | New hooks only. Grep the address first: with two hooks on one address, codegen silently keeps the later |
| `src/pd_weapons.h` | Crates, when its ammo type has no slot in a crate (`kCrateAsPickup`) |
| `tools/models/make_<name>.py`, `blender/<name>_model.py` | The model |
| `packaging/modpack.txt`, `packaging/mod_settings.toml` | Its override files; settings only where the release differs |
| `tools/test-scripts/<name>-*` | Scenarios, listed in the README there |

The autopilot has places of its own (`src/pd_autopilot_weapons.h`, `tools/freeplay/run.py` and `analyze.py`, `PdRecorderTick`). They are filled in when its tests are made, from `docs/plans/<name>-autopilot.md`.

`kList`'s order is the menu index and saved slots use it, so never reorder it.

## Patterns to reuse

- **One PC decides, all PCs draw.** The shooter's PC (the host for simulants) decides hits, sticking and endings, and sends each as an event with its exact place. Every PC runs the same movement in between.
- **Things in the world** (orbs, emitters, clouds) are ours, not game objects: named by owner and number, the same on every PC. The Pulsar, the Arclight and the Toxious N5 do this.
- **Damage** is dealt by the PC of whoever is hurt, or by the host for simulants, with the kill credited to the owner.
- **Messages** may arrive twice: number them and ignore repeats. Name players by gamertag, never by player number, because each PC calls its own player 0.
- **Every state needs an end without its owner:** the owner dies, switches weapon, is disarmed or leaves the match.
- **What is drawn and what counts use the same data,** so that what players see is what hits them.
- **A Warden's barrier** should stop the shot. Check it for each new kind of hit.

## Traps in weapon code

More in `docs/handoff.md`, sections 3 and 9.

- The trigger hook (0x820F4190) can't call the game: leave an order there, and let the tick carry it out.
- About 64 beams in one frame overflowed the drawing buffers and crashed the host. Draw through the `DrawRoomFor` guard.
- `ShredWantTextures` always reads three textures; passing fewer crashes. Repeat one.
- The game allows six explosions at once. Use one for the look and deal the damage yourself.
- The DY357's weapon flag 0x4000 skips the equip animation, and can leave a gun with another body invisible. Take the flags of the body's weapon.
- A clip as large as all the ammo a player carries leaves no spares, and the gun can't be loaded. `SpareMost` in `pd_pulsar.h` is the fix.
- The game draws once for each player: an effect meant for this PC's view must check whose view it is. State reset in another player's turn makes things blink.
- Third-person model numbers must be below 0x1BB.
- A saved setting keeps its old value when its default changes. If everybody should get the new one, rename the setting.

## Traps in test scripts

- `trig` returns at once, `stick` and `rstick` wait: a `wait` after `trig` must include the hold.
- `equip` needs `give` first, and the first change of function after `give` is ignored.
- Hands-on scenarios on Felicity start in the main corridor (places in `CLAUDE.md`). In its ducts (z -1035), used by older scripted tests, test from about x -1225. At x -1450 you are outside the map, and a wall at x -1332 stops shots.
- Hits near a wall prove nothing about movement. Test pushes, stuns and pulls in the open.
- `tp near bot` can put someone inside an effect or out of its reach. Check positions before calling a rule broken.
- A long `-ExtraArgs` loses its end without a word: the game reads 255 characters of its command line.
