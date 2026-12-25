# Weapon visuals: Chronos, the Chameleon and the Phantom

## Context

The Shredder, the Charge Dart Rifle and the Riposte were modelled from scratch in Blender with baked textures. The three older weapons are recoloured game guns with small stretches, and they now look weak beside them:

- **Chronos** is a violet Magnum with a longer barrel.
- **The Chameleon** differs from the Falcon mostly by its texture, which X-ray hides.
- **The Phantom** is a recoloured Rocket Launcher. Its missile is slow and ugly, its trail is a flat laser stripe, and the rocket vanishes during the reload.

The goal is to bring all three to the level of the last three weapons. How they play doesn't change, except that the Phantom's shot flies faster.

Your choices: **Stasis**, **Skeleton stealth pistol**, **Soul cage**, **A spirit**.

## The designs

### Chronos: Stasis
- **Barrel:** armour plates hang apart, at slightly different angles, around a violet core, as if frozen the instant they flew off. Thin struts hold them, so it still reads as a machine. The gaps show from behind, where you see it.
- **Cylinder:** a drum of six glowing cells. It still swings out, and the six loose rounds of the reload become the same cells.
- **Paint:** dark gunmetal, worn steel edges, violet light, a few small acid-green marks. No clock, dial or numerals.
- **Kept:** the Magnum's grip position, hammer, firing rate, animations and violet flash (moved to the new muzzle).

### Chameleon: skeleton stealth pistol
- **Silencer:** a long six-sided cage with the inner tube showing through its openings.
- **Top:** a tall split rail with a gap down the middle, which gives a clear outline from behind.
- **Slide:** raised, overlapping scale plates that are real geometry, not paint. The green-teal-orange colours stay.
- **Judged in X-ray first.** Each version is checked in the game's X-ray view before I spend time on its texture.

### Phantom: soul cage
- **Gun:** dark metal and pale, bone-like ceramic. Long curved ribs form an open cage from the loading chamber to a flared mouth, with cyan light between them.
- **Ammo:** the rocket becomes a small caged capsule with a soul glowing inside.
- **Reload:** the capsule goes into the open chamber, the ribs light up from there to the mouth, and it **stays visible until you fire**. An empty launcher is dark.
- **Shot, a spirit:** no solid object. A white-hot head in a cyan glow trails wavy ribbons that drift apart and fade like smoke. It bursts into wisps, together with today's cyan fire.
- **Speed:** 700 → **1800** units a second, still a host setting (200-3000).
- **Unchanged:** the Wraith Hands, Exorcise's beam, the ghost's view, all other rules.

## How it works

| Piece | How | Status |
|---|---|---|
| Models and textures | A Blender script per gun, using the tools in `tools/models/blender/shredder_model.py`, `dart_model.py` and `gemini_model.py`; then `glb2xbla.py` and `texpack.py`, as in `make_dart.py` | Proven |
| Skeletons | Magnum: joints 33 body, 38 hammer, 34 cylinder, 46 rounds. Falcon: 33, 37, 40 slide, 38/41 magazines, silencer in its own group. Rocket Launcher: 33 body, 34/36 the chamber's two sides, 37 the rocket in the hand | Measured |
| Why the rocket vanishes | The reload script (0x825D0900) shows part 0x28 at frame 24 and hides it at 76, when the round loads. The closing sounds only come at 106-135 | Found |
| **The capsule stays** | The Phantom gets its own copy of the ammo definition and script (as `pd::dart::InstallAmmo`) without the hide. Once seated, its joint follows the gun's body instead of the hand, until the shot | **New: probe** |
| The spirit | Every PC keeps each shot's recent path and draws ribbons and a head along it with `ShredDrawQuads` / `DartBillboard`. The thrown object is hidden, so hits and network messages stay as they are | Drawing proven, look new |
| Chamber light, ribs lighting up | Drawn over the held gun, as `PdDartGunRender` and `DartGunPoint` do | Proven |
| **Faster shot** | The setting is renamed `pd_phantom_shot_speed`, because saved values would keep the old 700 | **Check that it can't pass through a player or a thin wall** |

**If the capsule probe fails:** the script hides it only once the chamber has closed, and a glowing soul drawn by our code takes its place.

**Numbers:** the guns keep their file and model numbers. New textures reuse each gun's first slot (0xD07, 0xD0B, 0xD13) at 1024x1024. The spirit takes 0xD8A-0xD8B, because the Riposte has 0xD88-0xD89.

## Files

- **New:** `tools/models/blender/gun_kit.py` (shared shapes), `chronos_model.py`, `chameleon_model.py`, `phantom_model.py`; the scenarios below; `docs/plans/weapon-visuals.md`.
- **Rewritten:** `tools/models/make_slowgun.py`, `make_chameleon.py`, `make_phantom.py` (its Wraith Hands and cyan fire parts stay).
- **Changed:** `src/pd_phantom.h`, `src/main.cpp` (`PdPhantomRenderRays`, `PdPhantomOrbMade`, the drawing on the held gun), `src/pd_weapon_settings.h`, `packaging/modpack.txt`, `packaging/mod_settings.toml` if it lists a renamed setting, `perfect_dark_config.toml` only if a new hook is needed, `CLAUDE.md`, `docs/handoff.md`, `docs/research/custom-weapons.md`.
- **Settings:** `pd_phantom_ray_length` / `_ray_width` become `pd_phantom_spirit_length` / `_spirit_size` (each player's own, in F8).

## Steps

Branch `weapon-visuals` from `dev`, in `D:\Workspace\git\pd-wt`. Each step is committed and pushed once its scripted test passes.

| # | Step | Check (2 copies) |
|---|---|---|
| 0 | Branch, plan in `docs/plans/`, CLAUDE.md section. Worktree setup: `pdunpack.exe`, clients `pd-wt-client` and `-2`, each copy's toml, the first full build. **Back up the current override files** to `D:\Workspace\pd-models\backup-weapon-visuals\` | Build; `basic` |
| 1 | **Probe:** the capsule stays in the chamber (still with the old model) | `phantom-reload`: screenshots through the reload, turning, firing, switching weapon, dying |
| 2 | The spirit and the new speed | `phantom-spirit`: from behind, from the side, from the victim's PC, impact; hits at 1800 and 3000 on a player, a wall and a door |
| 3 | Phantom model: shape, then texture, chamber light and ribs | Blender renders, then `phantom-model` |
| 4 | Chronos model: shape, then texture | Renders, then `chronos-model`: idle, shot, full charge, reload with the drum out |
| 5 | Chameleon model: shape judged in X-ray, then texture | Renders, then `cham-model`: X-ray, normal view, others' view |
| 6 | All three side by side with the Shredder, Dart Rifle and SuperDragon; second texture round | Renders and game screenshots |
| 7 | Old checks again: ghost, souls, Exorcise, simulants; Chronos and Chameleon hits | `phantom-r1`, `phantom-exorcise`, `phantom-bots`, `slow-r1`, `cham-r1` (from the debug bank) |
| 8 | `visuals-handson`, run once by me, then **your hands-on** | |
| 9 | Fixes; debug code to `tools/debug-bank/weapon-visuals.cpp`; docs; PR to `dev` | Build, step 7 again |

Every model gets at least two texture rounds, and is checked in hand, held by others and as a pickup.

**Debug code (`TEMP_VISUALS`):**
- `pd_temp_visuals_log`: the capsule's joint, the reload frame, the shot's path and hit.
- `pd_temp_visuals_slow`: a slow spirit, for screenshots.
- `pd_temp_visuals_plain`: the Chameleon without cloak and X-ray (from `tools/debug-bank/chameleon.cpp`).

## Results (2026-12-26): steps 0-7 done, the user's hands-on is next

- **Capsule:** stays from the reload to the next shot, through turning, looking round and switching weapon.
- **Spirit:** at 1800 it was stopped by a wall and stuck in a player; at 3000 by a wall, a door and a player. Both PCs agree each time.
- **Models:** each baked at full size and checked in hand, in the reload and held by the other player. The Phantom was also seen lying on the floor; Chronos and the Chameleon weren't.
- **Old checks:** `phantom-r1`, `phantom-exorcise` and `phantom-bots` pass by their logs (in `phantom-bots` only the part where simulants throw: the first part needs a debug setting that is gone). `slow-r1` and `cham-r1` were read from pictures, since their debug lines are gone: both guns hit.
- **Not tested:** dying in the middle of a reload.
- Done in step 9: TEMP_VISUALS is in `tools/debug-bank/weapon-visuals.cpp`, the scenarios above `visuals-handson` in `tools/debug-bank/weapon-visuals-scenarios/`.

## Second round (2026-12-26), after the user's first hands-on

- **Chronos:** the barrel ends in a plain sleeve with a sight and a crown; the plates hang apart only behind it. The Mauler's colour blend hardly shows on the dark metal, so our code draws the charge: light fills the core from the drum to the muzzle, and motes are drawn in, slower and slower, until they stand still at a full charge (`PdSlowGunRender`; colour: `pd_slow_charge_tint`).
- **Chameleon**, renamed **Stalker** (a Skedar name, like Mauler, Slayer, Reaper; the code, settings and files keep `cham`): a Skedar pistol: slate, plates in two dark metallic greens, swept blades at the back, a hooked heel, a plain angular silencer. No cage, no orange or teal.
- **Phantom:** a Skedar launcher: slate armour with green panels and four metal blades round the mouth. Bone only at the ribs over the chamber and in the capsule. The reload and the shot are unchanged.
- The Skedar look (`facet`, `inlay`, `skedar_materials` in `gun_kit.py`) was matched against renders of the game's own Mauler, Reaper and Slayer meshes (0xA2D, 0xA2A, 0xA2F).

## Third round (2026-12-26), after the second hands-on

Chronos is approved and stays as it is, like the Phantom's shot. The Stalker and the Phantom, with the Slayer's own texture as the guide:
- **Metal:** darker blue-grey slate, scratched, with bright edges and a stronger reflection.
- **Lines:** engraved grooves with a lit lip: borders that follow the plates, circuit traces that bend and end in small lights, chevrons. On the Stalker also on its back end, which is what the player sees.
- **Green:** glass panes let into the metal behind raised bars, dark at the rim and brighter towards one end.
- These are shared tools in `gun_kit.py` (`inlay`, `lines`, `border`, `circuit`). The two guns are baked at twice the texture's size and shrunk (`fine`), which keeps thin lines whole.

## Working rules

- As in the last mods: I build, start and close my own copies without asking, go through the steps without waiting, and leave everything that needs you to step 8. Approving this plan approves that.
- **The `game` folder is shared with the main clone.** Once installed, the new guns also show when you run the Riposte build there. The Riposte's own files aren't touched. The backup restores the old look at any time.
- Both checkouts use the same network addresses. Before each run I check for `perfect_dark` processes and never close one I didn't start.
- **6 GB of RAM:** 2 copies, 3 build jobs, no build or bake while copies run.
- **Keeping waits short:** the first full build is the long one (about 25 minutes, from the main clone's build log), so I write the model scripts during it. After that, a code change rebuilds in about a minute. Shapes are tried with `--quick` bakes, and scenarios stay around a minute each.
- The branch doesn't contain the Riposte. When you merge it, I bring `dev` into this branch before the PR.
- Model files aren't in git: the main PC needs the new override files copied, or the three `make_*.py` scripts run there.

## Verification

Example, from `D:\Workspace\git\pd-wt`:

`"tools\Build and Test.bat" -Copies 2 -MuteAll -Scenario phantom-model -Clients D:\Workspace\pd-clients\pd-wt-client,D:\Workspace\pd-clients\pd-wt-client-2 -ExtraArgs pd_file_override`

I read both PCs' logs (same shot, path and hit on both) and the screenshots.

**Your hands-on** (`visuals-handson`, 2 copies, no simulants):
1. **Chronos:** does Stasis read as frozen time without looking silly? Is it interesting in hand, and does the drum look right in the reload?
2. **Chameleon:** can you tell it from a Falcon in X-ray at a glance? And in the hands of a revealed player?
3. **Phantom, the gun:** the shape, the texture, and the reload. Does the capsule sit convincingly and stay until you fire?
4. **Phantom, the shot:** does the spirit look good from behind, from the side and coming at you? Is 1800 too fast, too slow or fair (F8)?
5. All three as pickups and held by the other player.
