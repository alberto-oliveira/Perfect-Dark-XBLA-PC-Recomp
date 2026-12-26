# Perfect Dark Modding

This file describes the workflow for perfect dark modding using Claude Code. Some instructions within this file may contradict the current project memory; since this file is more recent, update the memory to consider changes in workflow.

## Starting on a new machine, or with no memory

- Read `docs/handoff.md` first: state of the work, machine setup, map of the code, IDs in use, lessons. Addresses are in `docs/research/re-findings.md` (grep it, don't read it whole).
- If something in them turns out wrong or out of date, fix it in the same PR.

## General Instructions
- Every mod will start with a thorough planning.
- The initial planning stage should try to anticipate all in-game testing that will be carried-out by me; however, I understand that new tests may be needed as development proceeds.
- The initial planning stage should try to anticipate all debug functions and hooks that should be added; however, I understand that new debug functions and hooks may be needed as development proceeds.
- No unit testing.
- When possible, prefer to have utility functionality within header files; examples of this pattern are the `pd_update.h` and `pd_handicap.h` files.
- Development focus is on netplay, you can disregard local play.
- Break-down your work in smaller steps to be commitable.
- You can commit and push the work yourself, but if any new functionality requires in-game debugging, don't commit before I confirm to you the results.
- I will open a feature branch for each mod, from `dev`; when done developing the mod, you can open a PR to `dev` for my review.
- I intend to learn from your mod development, so make sure your code is as straightforward as possible and contains comments to explain complex parts.
- When requiring in-game testing, provide me:
    - The build command
    - If the test requires more than 1 player, and how many it does require
    - Instructions of how to carry out the test
    - A summary of what has been done so far: modified files, why they have been modified, and what has been modified

## Test pipeline (2026-11-23)

- Test rounds use `tools\Build and Test.bat` (configure/codegen only when needed, build, copy, start) and, where possible, a scripted scenario from `tools\test-scripts\` (see its README), so the copies reach the match by themselves.
- Run commands put the host on monitor 2 and the clients on monitor 3: `-Monitors 2,3,3` (2 copies: `2,3`). Copies sharing a monitor are placed side by side.
- A test request names the command with its scenario, e.g. `"tools\Build and Test.bat" -Copies 3 -Monitors 2,3,3 -Mute -Scenario basic`. A mod that needs its own setup or in-match actions gets its own scenario in `tools\test-scripts\<name>\`.
- Claude may run a scenario itself when the result can be read from logs and screenshots, but asks me each time before starting or closing the copies. Copies are closed with exactly `Stop-Process -Name perfect_dark -Force` (allowed in my local settings). Anything that needs eyes or feel is still tested by me.
- New menu paths are recorded by starting the copies with `-TestPipe` and going through the menus by hand (the `[test]` lines in each log).
- Anything unclear from memory or from instructions, clarify and update this file and the memory file

## Clarifications (2026-11-12)

- The N64 poison work stays on the `handicap-mod` branch as part of the handicap mod.
- Debug code (hooks and functions tagged `TEMP_*`) is committed while a mod is in development. When it is removed in a cleanup, its code is first copied into the debug bank at `tools/debug-bank/`: plain source files kept only so the code can be recovered later. They are not built and don't need to compile. Each entry notes what it was for, the hook addresses and toml entries it used, and the commit it was removed in.
- The test-copy scripts in `tools/` are committed (on `main` and `dev`).
- Pull requests always target the fork's `dev` branch: `gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev` (on a fork, `gh` defaults to the parent repository).

## Branches (2026-11-18)

- `dev` is the integration branch: mod branches start from `dev`, and their PRs go to `dev`.
- `main` only receives `dev` when I decide to; Claude doesn't open PRs to `main`.

## Folder layout (2026-12-07)

- `F:\Workspace\git\pd`: the main clone. `F:\Workspace\git\pd-wt`: the git worktree.
- `F:\Workspace\pd-clients\`: the test clients, `pd-client` and `pd-client-2` for the clone, `pd-wt-client` and `pd-wt-client-2` for the worktree. Each client's `assets` is a junction to its checkout's `game` folder.
- `F:\Workspace\pd-models\`: the gun models exported for Blender (`.glb`, `.json`, `images`).
- `F:\Workspace\pd-unpack\`: the game's files and textures unpacked with pdunpack (`files`, `tex`, `png`, `sheets`), used by the model, map and face tools (moved from `C:\pd-unpack` on 2026-12-10).
- `F:\share\`: what goes to friends: the friends release ZIPs (`tools\Make Friends Release.bat` copies each new one there) and the installed copies used to test them.

## Custom maps mod (2026-11-30)

- Plan: `docs/plans/custom-maps.md`, branch `custom-maps`. Claude creates the branch from `dev` itself.
- For this mod, Claude runs test copies and scripted scenarios without asking first, and closes them with `Stop-Process -Name perfect_dark -Force`. This overrides "asks me each time" above.
- Claude commits each step once its own scripted test passes. My hands-on tests (visuals, how it feels, fun) all come at the end of development, before cleanup and the PR.
- Claude goes through the steps without waiting for me between them (2026-12-01).
- Map design follows the maps we like (Area 52, Complex, Felicity, Fortress, Temple, Villa, Warehouse, G5 Building, Grid) and avoids what makes the disliked ones bad (Base, Sewers, Car Park, Ruins, Pipes). Ravine and Skedar are OK.

## Spires map mod (2026-12-03)

- Plan: `docs/plans/spires.md`, branch `spires`, worked on in the main clone `F:\Workspace\git\pd` (test clients `F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).
- Same testing rules as the custom maps mod: Claude runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. My hands-on tests come at the end, before cleanup and the PR.
- Copies from the `pd-wt` worktree (swap gun) share addresses with this clone's: before a run, Claude checks that no `perfect_dark` process is running.

## Swap gun mod (2026-12-03)

- Plan: `C:\Users\Alberto\.claude\plans\hi-claude-we-are-atomic-feather-of-8ea0b653-23eb-4668-bc34-aeb3a34329c5.md`, branch `swap-gun`, worked on in the git worktree `F:\Workspace\git\pd-wt` (the main checkout keeps other work).
- Test copies for the worktree: host `pd-wt\out\build\win-amd64-release`, clients `F:\Workspace\pd-clients\pd-wt-client` and `F:\Workspace\pd-clients\pd-wt-client-2`, given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`. They use the same addresses as the main checkout's copies, so the two never run at the same time: Claude checks that no `perfect_dark` process is running before starting copies.
- As for the custom maps: Claude runs test copies and scripted scenarios without asking, commits each step once its scripted test passes, goes through the steps without waiting, and leaves my hands-on tests to the end.

## Sniper mod (2026-12-06)

- Plan: `C:\Users\Alberto\.claude\plans\hi-claude-we-are-breezy-flame-of-5f52a10f-e9cf-499d-95be-dcf4c6cc0335.md`, branch `sniper`, worked on in the main clone `F:\Workspace\git\pd` (test clients `F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).
- Same testing rules as the custom maps mod: Claude runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. My hands-on tests come at the end.
- Heat trails (Thermal extra) are built only if I decide so after the first hands-on.
- Before a run, Claude checks that no `perfect_dark` process is running (the `pd-wt` worktree shares the addresses).

## Aim sensitivity mod (2026-12-08)

- Plan: `docs/plans/aim-sensitivity.md`, branch `aim-sensitivity`, worked on in the main clone `F:\Workspace\git\pd` (test clients `F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).
- Claude tests everything itself: it builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Before a run, Claude checks that no `perfect_dark` process is running (the `pd-wt` worktree shares the addresses).

## Character customization mod (2026-12-10)

- Plan: `docs/plans/character-custom.md` (research: `docs/research/character-customization.md`), branch `character-custom`, worked on in the main clone `F:\Workspace\git\pd` (test clients `F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Before a run, Claude checks that no `perfect_dark` process is running (the `pd-wt` worktree shares the addresses).
- Photo faces are of real people: photos and face files stay out of git and ship only in the private friends ZIP.

## Ragdoll mod (2026-12-11)

- Plan: `docs/plans/ragdoll.md`, branch `ragdoll`, worked on in the git worktree `F:\Workspace\git\pd-wt` (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`).
- Scope: deaths only, floor + wall collision, cosmetic and computed on each PC (no network messages).
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Step 1 is a go/no-go probe (does the remastered body follow the N64 joint matrices?): if it fails, Claude stops and reports.
- Before a run, Claude checks that no `perfect_dark` process is running (the main clone shares the addresses).

## Mod menu (2026-12-11)

- Plan: `docs/plans/mod-menu.md`, branch `mod-menu`, worked on in the git worktree `F:\Workspace\git\pd-wt` (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`).
- An in-game overlay panel (key `pd_mod_menu_key`, default F8) for the weapon and simulant settings in `pd_weapon_settings.h`: changes apply live, `[host]` rows are read-only on clients, the toml is saved once when the panel closes.
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Before a run, Claude checks that no `perfect_dark` process is running (the main clone shares the addresses).

## Character refinements (2026-12-14, moved to the worktree 2026-12-17)

- Branch `character-refinements` (was `face-refinements`) from `dev`: photo face fixes (ADM's head), the dense-landmark warp for `make_face.py`, and custom outfits (`docs/plans/outfits.md`). One PR to `dev` at the end covers faces and outfits.
- Since 2026-12-17 worked on in the git worktree `F:\Workspace\git\pd-wt` (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`). The worktree's `game` folder is a junction to the main clone's, so both share the override folder (faces, outfits).
- Same testing rules as the character customization mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, and commits each step once its scripted test passes. My look at the faces and outfits comes at the end, before the PR.
- Before a run, Claude checks that no `perfect_dark` process is running (the main clone shares the addresses).

## Tower map mod (2026-12-15)

- Plan: `docs/plans/tower.md` (mockup: `tools/maps/mockups/tower/make_tower_v3_blend.py`), branch `tower`, worked on in the git worktree `F:\Workspace\git\pd-wt` (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`).
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Step 1 is a go/no-go probe (turned glass floors, unbreakable glass): if turned glass fails, Claude stops and reports.
- Before a run, Claude checks that no `perfect_dark` process is running (the main clone shares the addresses).

## The Phantom (2026-12-16; was Claude's own weapon, the Cuckoo, 2026-12-15)

- Claude's Cuckoo (designed alone) didn't work for me: the theme was too silly. It is being reworked into my design, the Phantom: whoever is hit becomes the ghost, a strong melee hunter on a clock that must gather souls (kills) to be cured. Refinements are discussed together now.
- Plan: `docs/plans/phantom.md`, same branch `claude-weapon` (the Cuckoo is reworked in place; its code stays in history at b82488c), worked on in the main clone `F:\Workspace\git\pd` (test clients `F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).
- Development of all other mods is paused, so the Phantom has the PC to itself (the Tower map in `pd-wt` stays untouched).
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the very end, before cleanup and the PR.
- Online first; simulants are welcome but must not hold back the mechanics.
- Before a run, Claude checks that no `perfect_dark` process is left over from its last run.

## Arena refresh (2026-12-19)

- The Phantom is merged (PR #35), so the pause on the other mods is over.
- Plan: `docs/plans/arena-refresh.md`, branch `arena-refresh` from `dev`, worked on in the git worktree `F:\Workspace\git\pd-wt` (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`).
- Scope:
  - Solo Missions: Carrington Villa (no doors, roof teleporters if possible), Chicago, Area 51 Infiltration, Carrington Institute.
  - Custom maps: only the Atrium and Spires. The Tower and the Sniper Range are parked in `game\DataFiles\custom_maps_off`.
  - Map atmospheres (Dusk, Night, Blackout, Fog, each can be Random) for any arena, picked in their own panel (not F8) that opens outside a match.
  - After my hands-on (2026-12-20): a Fog amount setting (10-100%, default 60), and Night/Blackout on a starfield sky (the starry night's skyline looked out of place on Villa).
- Done 2026-12-20: cleanup (TEMP_ATMO to `tools/debug-bank/arena-refresh.cpp`) and PR to `dev`.
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Before a run, Claude checks that no `perfect_dark` process is running (the main clone shares the addresses).

## Mechanics probes (2026-12-20)

- Bottom-up weapon design: the mechanics are built and proven first, the weapons designed together later. Plan: `docs/plans/mechanics-probes.md` (research: `docs/research/mechanics-probes.md`), branch `mechanics-probes`, worked on in the main clone `F:\Workspace\git\pd` (test clients `F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).
- Order: probes 1 (custom network message), 5 (shared function bit), 2 (vertical motion), 3 (zones), then the other research items in the order Claude sees fit.
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end.
- Parked 2026-12-20: all probes passed and my hands-on tour was OK. The probe code is in the debug bank (`tools/debug-bank/mechanics-probes/`, scenarios in `tools/debug-bank/mechanics-probes-scenarios/`), not in `dev`; it comes back when we design weapons from these mechanics.
- Before a run, Claude checks that no `perfect_dark` process is left over from its last run.

## Drone weapon (2026-12-20)

- Plan: `docs/plans/drone.md`, branch `drone` from `dev`, worked on in the git worktree `F:\Workspace\git\pd-wt` (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`).
- Design (final, 2026-12-21): autonomous only, the CamSpy on a Laptop sentry. The weapon is the Slayer recoloured (make_drone.py) with the remote mine's detonator in the left hand: 1st function Deploy, 2nd Change Mode (Patrol / Guard, only with a drone out). Patrol zips around where it was deployed, Guard escorts its owner; both fire the Laser's shot (own damage/rate/accuracy settings). Own ammo (1 a pickup), a new drone blows up the old one, `pd_drone_sees_cloaked` toggle, small HUD tag on the left. COMPLETE: PR to dev 2026-12-21; debug code in `tools/debug-bank/drone.cpp`.
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Before a run, Claude checks that no `perfect_dark` process is running (the main clone shares the addresses).

## Lighting (2026-12-21)

- Plan: `docs/plans/lighting.md` (research: `docs/research/lighting.md`), branch `lighting` from `dev`, worked on in the main clone `F:\Workspace\git\pd` (test clients `F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).
- Scope: probes first (go/no-go for ambient occlusion), Stage Looks (host setting in the F9 panel, default Classic: every enhancement starts Off, 2026-12-21; the Gunfire Light was removed after the first hands-on, 2026-12-22, for a renderer version later), Ambient Occlusion and Shadow Lift (local, Settings > Graphics, default Off), a better bake for the Atrium and Spires (in this mod).
- The new looks build on the atmospheres (`pd_atmosphere.h`): Night and Blackout stay dark, Stage Looks apply only with no atmosphere, Blackout keeps its own gunfire flash. Renderer effects leave special views (scopes, NV/IR, Farsight, menus) alone.
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, closes them with `Stop-Process -Name perfect_dark -Force`, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Before a run, Claude checks the `perfect_dark` processes' start times and closes only its own copies (I may be playing; the worktree shares the addresses).
- Done 2026-12-22: everything kept, all Off by default. Cleanup (TEMP_LIGHT to `tools/debug-bank/lighting.cpp`) and PR to `dev`.

## Pre-release fixes (2026-12-22)

- Plan: `docs/plans/pre-release-fixes.md`, branch `pre-release-fixes` from `dev`, worked on in the git worktree `F:\Workspace\git\pd-wt` (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`).
- Three fixes before friends release mods.5: the mod settings in their own `mod_settings.toml` that every release replaces (friends' own mod values may be lost), the Phantom's ghost view decided by the host (default X-ray), and the Detonator Crossbow's own blast strength (blast radius 120, damage radius 230, damage 1.5).
- Claude builds, tests everything itself with scripted scenarios, closes copies with `Stop-Process -Name perfect_dark -Force`, and commits each step once its test passes. Then my review, cleanup, PR to `dev`, and after the merge the friends release.
- Done 2026-12-23: cleanup (TEMP_XBOWCAL to `tools/debug-bank/pre-release-fixes.cpp`, scenario `xbow-blast` to `tools/debug-bank/pre-release-fixes-scenarios/`) and PR to `dev`.
- Before a run, Claude checks the `perfect_dark` processes' start times and closes only its own copies (the main clone shares the addresses).

## Gemini weapon (2026-12-23)

- Plan: `docs/plans/gemini.md`, branch `gemini` from `dev`, worked on in the git worktree `F:\Workspace\git\pd-wt` only (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`). The main clone is in use for the friends release v5: no branch switch, edit, build or commit there.
- Claude's design: a Maian instrument that binds two lives. Half the damage one bound player takes also reaches the other; a death sends a shock down the cord. Its model and textures are made from scratch in Blender.
- The `game` folder is shared with the main clone: only new override files are added, existing ones are never changed.
- Steps 1 (shared damage) and 2 (rough model on the Phoenix's skeleton) are go/no-go probes: if one fails, Claude stops and reports.
- Claude does all the development and testing itself: it builds, starts and stops test copies without asking, commits each step once its scripted test passes, and goes through the steps without waiting for me. Every test that needs me comes at the end, before cleanup and the PR.
- Before a run, Claude checks the `perfect_dark` processes' start times and closes only its own copies (I may be playing; the main clone shares the addresses).
- Done 2026-12-24: both hands-on tests OK, cleanup (TEMP_GEMINI to `tools/debug-bank/gemini.cpp`, its scenarios to `tools/debug-bank/gemini-scenarios/`) and PR to `dev`.

## The Shredder (2026-12-24)

- Plan: `docs/plans/shredder.md`, branch `shredder` from `dev`, worked on in the main clone `F:\Workspace\git\pd` (test clients `F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).
- Turok 2's Shredder replaces the Carom LX (weapon 0x52): Shotgun underneath, blue Mauler-like bolts that ricochet and lose energy, an energy wave at each ricochet; 1st function Scatter (1 shell, splits into shards), 2nd Ricochet (2 shells, one strong bolt). The model is the Shredder in Perfect Dark's style, not a copy; the texture matters most.
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- Before a run, Claude checks the `perfect_dark` processes' start times and closes only its own copies (I may be playing; the worktree shares the addresses).
- Done 2026-12-24: both hands-on tests OK, cleanup (TEMP_SHRED to `tools/debug-bank/shredder.cpp`, its scenarios to `tools/debug-bank/shredder-scenarios/`, the Carom LX's script and scenarios to the debug bank) and PR to `dev`.

## Charge Dart Rifle (2026-12-25)

- Plan: `docs/plans/charge-dart.md`, branch `charge-dart` from `dev`, worked on in the second PC's clone `D:\Workspace\git\pd` (test clients `D:\Workspace\pd-clients\pd-client`, `pd-client-2`).
- Turok 2's Charge Dart Rifle: hold to charge through five levels (stun, poison, damage, kill); 2nd function the Shock Coil from Metroid Prime Hunters (a beam that hurts in ticks and gives shield). A new weapon on the FarSight's body: its reload absorbs an orb, so the model has an electrical intake for it.
- Same testing rules as the aim sensitivity mod: Claude builds, runs test copies and scripted scenarios without asking, commits each step once its scripted test passes, and goes through the steps without waiting for me. All my hands-on tests come at the end, before cleanup and the PR.
- That PC has 6 GB of RAM: 2 copies, 3 build jobs, no build while copies run.
- Before a run, Claude checks the `perfect_dark` processes' start times and closes only its own copies (I may be playing).
- Done 2026-12-25: hands-on tests OK, cleanup (TEMP_DART to `tools/debug-bank/charge-dart.cpp`, its scenarios to `tools/debug-bank/charge-dart-scenarios/`) and PR to `dev`.

## The Riposte, "Warden" in the game (2026-12-25)

- Plan: `docs/plans/riposte.md`, branch `riposte` from `dev`, worked on in the second PC's clone `D:\Workspace\git\pd` (test clients `D:\Workspace\pd-clients\pd-client`, `pd-client-2`).
- Claude's own choice of mod: a carbine whose 2nd function raises a barrier that catches fire from the front and sends it back when let go. Nothing in the roster defended before it.
- After my first hands-on (2026-12-26): the game calls it the Warden (functions Pulse Shot and Barrier); its code, settings and files keep the old name. The barrier uses the clip's rounds. The model is approved.
- Same testing rules as the Charge Dart Rifle: Claude builds, runs test copies and scripted scenarios without asking, commits each step once its scripted test passes, and goes through the steps without waiting for me. My hands-on comes at the end, before cleanup and the PR.
- That PC has 6 GB of RAM: 2 copies, 3 build jobs, no build while copies run.
- Done 2026-12-26: hands-on tests OK, cleanup (TEMP_RIPOSTE to `tools/debug-bank/riposte.cpp`, its scenarios to `tools/debug-bank/riposte-scenarios/`) and PR to `dev`.

## Weapon visuals (2026-12-26)

- Plan: `docs/plans/weapon-visuals.md`, branch `weapon-visuals` from `dev`, worked on in the second PC's git worktree `D:\Workspace\git\pd-wt` (host `pd-wt\out\build\win-amd64-release`, clients given with `-Clients D:\Workspace\pd-clients\pd-wt-client,D:\Workspace\pd-clients\pd-wt-client-2`), because the Riposte isn't merged yet: no edit or commit in the main clone.
- New models made from scratch for three older weapons, and a new shot for the Phantom: Chronos ("Stasis"), the Chameleon (skeleton stealth pistol, judged in X-ray), the Phantom ("Soul cage" and a spirit instead of the missile, 1800 units a second). How they play doesn't change otherwise.
- After my first hands-on (2026-12-26): the Chameleon and the Phantom are Skedar guns (dark slate, green panels, like the Mauler, the Slayer and the Reaper); bone only round the Phantom's chamber; Chronos has a plain barrel end and a light that shows its charge. The Phantom's shot is final: no changes. The Chameleon is now called the Stalker in the game; its code, settings and files keep the old name.
- Third round (2026-12-26): darker, more metallic slate, engraved lines and shaded green panes on the Stalker and the Phantom. All three looks are approved.
- Done 2026-12-26: cleanup (TEMP_VISUALS to `tools/debug-bank/weapon-visuals.cpp`, its scenarios to `tools/debug-bank/weapon-visuals-scenarios/`) and PR to `dev`.
- The `game` folder is shared with the main clone. The three guns' files from before are in `D:\Workspace\pd-models\backup-weapon-visuals\`.
- Same testing rules as the Charge Dart Rifle: Claude builds, runs test copies and scripted scenarios without asking, commits each step once its scripted test passes, and goes through the steps without waiting for me. My hands-on comes at the end, before cleanup and the PR.
- That PC has 6 GB of RAM: 2 copies, 3 build jobs, no build or bake while copies run.
- Before a run, Claude checks the `perfect_dark` processes' start times and closes only its own copies (the main clone shares the addresses).

## PSG and Thunder Fence (2026-12-26)

- Plan: `docs/plans/psg.md` (both weapons; the fence's results go to `docs/plans/thunder-fence.md`), branches `psg` (from `dev`) and `thunder-fence` (from `psg`), worked on in the second PC's clone `D:\Workspace\git\pd` (test clients `D:\Workspace\pd-clients\pd-client`, `pd-client-2`). Two PRs to `dev`, the PSG's first.
- PSG (Portable Singularity Generator, the name after Turok 3's): hold to send an orb, let go to stop it, press again to call it back; 2nd function Collapse, a black hole that pulls everyone in, its owner too, then bursts. On the Reaper's skeleton.
- Thunder Fence: nodes that join into an electric fence that stops enemies only and lets shots through; 2nd function Overload, lightning along the fences that jumps between enemies. On the Devastator's skeleton.
- After my first hands-on (2026-12-26): the PSG's effect is final (only a trail behind the flying orb was added); its gyroscope became two prongs with the black hole pinned between them by two violet beams, in polished metal with glowing lights. The Thunder Fence's first gun (red insulators, brass) was scrapped: guns must look like Perfect Dark's own, sleek and metallic. Its emitters are small mines with an antenna, joined by one beam (no curtain); 3 out at most, 3 in a clip, a 4th blows up the others; an Overload pulls lightning down on each antenna, with a wave and an explosion.
- After my second hands-on (2026-12-27): the PSG's prongs turn round the black hole, and its burst kills everyone in its radius (its owner too). The Thunder Fence is called the Arclight MKII in the game; its code, settings and files keep the old name. Its look is final.
- Done 2026-12-27: cleanup (TEMP_PSG and TEMP_FENCE to `tools/debug-bank/psg.cpp` and `thunder-fence.cpp`, their scenarios to `psg-scenarios/` and `thunder-fence-scenarios/`) and two PRs to `dev`.
- Weapon design is judged on two things (2026-12-26): it explains itself through use, without reading anything, and it offers something new.
- Same testing rules as the Charge Dart Rifle: Claude builds, runs test copies and scripted scenarios without asking, commits each step once its scripted test passes, and goes through the steps without waiting for me. My hands-on comes at the end, before cleanup and the PRs.
- That PC has 6 GB of RAM: 2 copies, 3 build jobs, no build or bake while copies run.
- Before a run, Claude checks the `perfect_dark` processes' start times and closes only its own copies (I may be playing).

## Ground-rules

- While this project has been forked from another repository, this project is personal and UNDER NO CIRCUMSTANCES you should do anything that affects the project it has been forked from