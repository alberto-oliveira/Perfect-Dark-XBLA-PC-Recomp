# Arena refresh: plan

Approved 2026-12-19 (Claude's plan file hi-claude-i-want-temporal-haven-of-b6bba194-a1ad-4da3-afca-4fa5d5af1c8b.md). Status notes are added under each step as the work goes.

## Context

The Arena list has grown with stages you don't play. You want:
- **Solo Missions:** keep Carrington Villa, Chicago and Carrington Institute. Add Area 51 Infiltration.
- **Carrington Villa:** remove every door. If possible, add teleporters up to the Villa's roof.
- **Custom maps:** keep only the Atrium and Spires.
- **Map atmospheres:** Dusk, Night, Blackout (lit only by gunfire) and Fog, as modifiers for any arena. They can be randomised and are picked in a menu of their own, separate from F8, that opens outside a match.

**Your decisions (2026-12-19):**
- A separate panel picks the modifiers. It opens in the menus and the lobby, works for every arena, and each modifier can be set to Random.
- All four presets are wanted. If a preset's engine check fails in step 4, it is dropped and I report it.
- The Tower and the Sniper Range are parked, not deleted.

**What exists today** (origin/dev bed1eaf; every PR is merged):
- **Solo Missions list:** `kSoloArenas` in [src/pd_stages.h:159](../../src/pd_stages.h#L159) holds 10 stages. The Arena list shows it as group 4, rows 17+ (`PdArenaListHandler` in `perfect_dark_app.h`). The custom maps follow it, at row 17 + the solo count (Atrium 27, Spires 28). `pd_solo_in_random` picks from the same list.
- **Area 51 Infiltration is stage 0x2F** (entry 6 of `g_SoloStages` 0x825D9D68, read from the image). Its files are bg 0x1B, tiles 0x176, pads 0x175 and setup 0x13B. `pd_solo_stages` already builds any solo stage, so it only needs to be listed.
- **Solo setups:** `CopySoloProps` ([src/pd_stages.h:472](../../src/pd_stages.h#L472)) builds them. It keeps doors (type 0x01) through `KeptType`, and it fixes up lift-door links and tags when their targets go.
- **Map mechanics:** teleporters, jump pads and zones live in `pd::mech` ([src/pd_map_mechanics.h](../../src/pd_map_mechanics.h)). Today they are read only from a custom map's `map.txt`, by stage. They already move both players and simulants (`MechBotTeleport`).
- **Atmosphere levers we already hook:**
  - Sky: `PdMapSky`, hook 0x8223AFC8, changes the skybox through `sub_822397C8(donor stage)`. It covers custom maps only. There are 9 skyboxes (table in `docs/research/stage-files.md`), including orange sunset (0x1C), clear starry night (0x30) and dark reddish night (0x19).
  - Wall and floor brightness: `PdHookRoomBrightness` 0x821519EC, inside `lights_set_for_room`.
  - Object, character and gun shading: `PdHookShadeAlpha` 0x822672C4, which writes FogCol RGBA.
  - The shader template still has `FogNearFar` and `FogCol`. Whether XBLA still draws N64 room fog is not known yet.
- **Syncing to clients:** host blobs (`netplay::SetHostBlob` / `LatestHostBlob`, as STGE/MAPS/weapons do), plus the clients' bounded wait at level load (the weapons blob).
- **Map folders:** they are not in git. `game` in `pd-wt` is a junction to the main clone's `game`, so parking a map affects both checkouts. Loaded today: atrium, spires, tower, zz_range, zz_tower_probe. The friends release already ships only atrium and spires (`packaging/modpack.txt`).
- **Villa (solo 0x2C, tiles 0x16A):** it has floor collision at y≈1005 in rooms 40 and 53–58. That is probably the upper storey; whether the roof is walkable is checked in step 3.

## Where and how

- **Worktree `F:\Workspace\git\pd-wt`, branch `arena-refresh` from `origin/dev`.**
  - I'll leave alone its untracked tower files and the local submodule changes.
- **Test copies:**
  - The host runs from `pd-wt\out\build\win-amd64-release`.
  - The clients are given with `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2` and `-Monitors 2,3`.
- **Testing rules:** I build, run copies and scripted scenarios without asking, close them with `Stop-Process -Name perfect_dark -Force`, and commit each step once its scripted test passes. I go through the steps without waiting. Your hands-on tests all come at the end.
- **Before each run:** I check `Get-Process perfect_dark` and its start times, and touch only copies I started myself.
- **Simulants:** none in a scenario unless needed. Where they are needed (bot navigation on Area 51 and through Villa's doorways), I use MeatSims.
- **Step 0 also:**
  - Adds a CLAUDE.md section, "Arena refresh (2026-12-19)", in the same style as the others. It notes that the Phantom pause is over.
  - Updates the memory.
  - Copies this plan to `docs/plans/arena-refresh.md`.

## Steps

### 0. Setup and parking (no build)
- Create the branch and add the docs as above.
- Move `tower`, `zz_range` and `zz_tower_probe` from `game\DataFiles\custom_maps` to `custom_maps_off`. This is data only: nothing changes in git.
- Move `snipe-handson` to `tools/debug-bank/sniper-scenarios/`. Its map, the Sniper Range, is now parked; the folder's note says so.

### 1. Solo list and Area 51
- **The list:** `kSoloArenas` becomes `{0x2C Villa, 0x1D Chicago, 0x2F Area 51 Infiltration, 0x2D Carrington Institute}`, in mission order. Menu rows: solo 17–20, Atrium 21, Spires 22.
- **Defection's layout line:** it stays in `pd_stage_layouts.h`, commented as "not listed", because it is the table's only example of the format.
- **New test-pipe verb `choosestage <list item> <stage>`:** it finds the Arena row for a stage number (vanilla, solo or custom). Scenarios stop hard-coding row numbers.
  - `custom-atrium`, `custom-atrium-bots`, `custom-leave`, `custom-quit`, `custom-spires`, `custom-spires-bots`, `atrium-handson`, `spires-handson` and `spires-sims-handson` switch to it.
  - The README is updated.
- **New scenario `solo-pick` (2 copies, one run per stage, the stage passed as an argument).** For each stage it checks:
  - the stage loads on both PCs;
  - the `[stages]` log shows the setup built, with identical fingerprints on host and client;
  - a few screenshots, and the player respawns.
- **New scenario `solo-a51-bots` (2 copies + 4 MeatSims) for Area 51.** It checks:
  - the props kept and dropped, the lifts and the doors left closed;
  - the simulants move (their positions change over 60 s) and use the lifts;
  - the match ends without a crash.
- **Regression:** `custom-atrium` and `custom-spires` pass at the new rows.
- **Area 51 risks I'll report:**
  - a stage too big for MP memory;
  - doors tied to objectives staying shut;
  - areas the auto spawns reach poorly. If so, I'll add an Area 51 line to the layout table using the mark keys.

### 2. Villa without doors
- **New per-stage tweaks table in `pd_stage_layouts.h`:** `StageTweaks {stage, no_doors, teleporters}`. `CopySoloProps` takes the stage's tweaks.
- **`no_doors`:** it drops every type 0x01 door. The existing link pass then drops their lift-door links and siblings. The `[stages]` log lists each dropped door's pad and position.
- **New scenario `villa-doors` (2 copies):** it teleports to each former door and takes screenshots from both sides. It checks:
  - the portal renders open, with nothing missing behind it;
  - the player walks through;
  - host and client builds match.
- **New scenario `villa-doors-bots` (MeatSims):** the simulants pass through former doorways.
- **If a door hides unbuilt space** (a fake door, or a void behind a locked one), I'll report it and propose keeping that door shut. I won't decide alone.

### 3. Villa roof teleporters (go/no-go probe first)
- **Probe:**
  - Find the roof's height and extent from Villa's bg and tiles (pdmap readers, a preview) and from screenshots.
  - Teleport onto it with `tp` and check that the player stands, using `pos`.
  - **If the roof has no floor collision**, the fallback is a patched tiles file for stage 0x2C, served through `pd_file_override`. It adds invisible flat floor tiles over the roof, written with pdmap `tiles.py`.
  - **If that fails too**, I stop this step, report, and move on to the atmospheres.
- **Teleporters:**
  - `pd::mech::For(stage)` also reads the `StageTweaks` teleporters, so solo stages get the same player and simulant teleport code.
  - About 3 teleporters go from the ground to the roof (front courtyard, terrace, dock side) and 1–2 come back down. Dropping off the roof's edge also works where the fall is short.
  - Each one sits on an existing pad, so the generated setup can put a visible marker prop on that pad. I pick the model in the probe.
  - Simulants take the teleporters only if the roof has waypoints. If not, the roof is for players only, and I'll say so.
- **New scenario `villa-roof`:** each teleporter both ways, `pos` on arrival, screenshots of the roof view, and a respawn on the roof.

### 4. Atmosphere probes (TEMP_ATMO, a go/no-go per lever)
Temporary cvars and test-pipe pokes on the Villa arena (outdoor) and Complex (indoor), with screenshots on both PCs:
- **a. Darkness:** scaling the room brightness in `PdHookRoomBrightness` darkens walls and floors. Objects follow through the shade alpha.
- **b. Blackout:** with every room at the lights-off level, a shot or an explosion still lights the room. Screenshots are timed during a burst of fire, using N64 room flash lighting. If gunfire light doesn't survive, Blackout falls back to "very dark" and I report it.
- **c. Sky:** `sub_822397C8`'s donor swap works on a vanilla stage (Villa → sunset, starry night).
- **d. Colour tint for walls and floors:** I look for where the room colour enters the draw (`lights_set_for_room`'s output, or a shader constant).
  - If it can't be found, Dusk and Night use only the sky, darkness and the tint on objects and characters.
- **e. Fog:** I find XBLA's `env_choose_and_apply` (the N64 fog table) and force a foggy stage's entry onto Villa, then check whether `FogNearFar` fog is drawn. If not, Fog is dropped and reported.
- **Output:** the findings go into `docs/research/stage-files.md` ("Atmosphere") and the memory.

### 5. Atmosphere core
- **New header `src/pd_atmosphere.h`** (header-only, commented):
  - three modifiers: **Time** (Normal / Dusk / Night / Random), **Lights** (Normal / Blackout / Random), **Fog** (Off / On / Random);
  - the preset values: sky donor, brightness scale, wall tint, object tint, fog colour and distances;
  - the Random pick (from the host's seed);
  - the `ATMO` blob encode and decode.
- **Settings:** `[host]` cvars `pd_atmo_time`, `pd_atmo_lights`, `pd_atmo_fog`.
- **Sync:** the host resolves any Random when the match starts, at the point where it sends the weapons blob, and sends `ATMO`. Clients wait for it at level load, bounded like the weapons blob. Each PC logs `[atmo]` with the resolved choice and shows a notice at match start ("Atmosphere: Night + Fog").
- **Hooks:**
  - `PdMapSky` is generalised: Time overrides any stage's skybox, and the custom map's `sky =` still applies under Normal.
  - `PdHookRoomBrightness` scales brightness. The dark-room floor still applies, except under Blackout.
  - `PdHookShadeAlpha` blends in the object tint.
  - The tint and fog hooks found in step 4.
- **Simulants:** they see as usual in Fog and Blackout (their AI doesn't use lighting). That is noted in the docs.
- **New scenario `atmo`** (2 copies, host cvars per combination). It checks:
  - screenshots on both PCs show the same look on Villa, Complex, a solo stage and the Atrium;
  - the `[atmo]` lines match;
  - Random gives a logged pick that both PCs agree on.

### 6. Arena Modifiers panel (separate from F8)
- **The panel:** a new overlay, `PdArenaModsDialog`, opened with `pd_arena_mods_key` (default F9). It reuses the F8 panel's model and drawing patterns (`pd_mod_menu.h`), but keeps its own short list:
  - Time, Lights, Fog;
  - a "Randomise all" row;
  - a one-line description of each preset.
- **Where it opens:** in the menus, in the lobby and in a match.
  - **On the host**, changes take effect at the next match start. The toml is saved when the panel closes.
  - **On a client**, the rows show the host's settings and are read-only, as F8's `[host]` rows are.
- **New scenario `arena-mods`:**
  - the panel opens in the lobby through the test pipe's key input;
  - it steps rows, then closes;
  - the toml holds the new values;
  - the next match uses them on both PCs.

### 7. Your hands-on round (at the end)
I'll send the build command, player count, instructions and a summary of the changes, with handson scenarios that stop at the match start:
- **`solo-handson`:** Area 51 and Villa (doors, roof teleporters).
- **`atmo-handson`:** each preset on an arena you like, chosen in the F9 panel.

You check the look, the feel and the fun.

### 8. Cleanup and PR
- TEMP_ATMO and TEMP_STAGES code goes to `tools/debug-bank/arena-refresh.cpp`, with its hooks, toml entries and commit.
- The development scenarios go to the debug bank.
- Docs: the test-scripts README, `docs/research/stage-files.md`, `tools/maps/README.md` (rows → `choosestage`).
- The memory and CLAUDE.md are updated.
- PR to the fork's `dev`: `gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`.

## Critical files
- [src/pd_stages.h](../../src/pd_stages.h): `kSoloArenas`, and `CopySoloProps` taking the tweaks.
- [src/pd_stage_layouts.h](../../src/pd_stage_layouts.h): the `StageTweaks` table (Villa: no doors, teleporters).
- [src/pd_map_mechanics.h](../../src/pd_map_mechanics.h): `For(stage)` also reads the stage tweaks.
- `src/pd_atmosphere.h` (new); [src/main.cpp](../../src/main.cpp): cvars, `PdMapSky`, the brightness and shade hooks, the `ATMO` blob.
- [src/perfect_dark_hooks.cpp](../../src/perfect_dark_hooks.cpp), [perfect_dark_config.toml](../../perfect_dark_config.toml): new hooks.
- [src/perfect_dark_app.h](../../src/perfect_dark_app.h): the `choosestage` verb, `PdArenaModsDialog`, the F9 key.
- `tools/test-scripts/`: new scenarios and row updates.

## Verification
- **Every step:** build with `"tools\Build and Test.bat"` from `pd-wt`, then run that step's scenario with `-Copies 2 -Monitors 2,3 -Mute -Clients ...pd-wt-client,...pd-wt-client-2 -Scenario <name>`. The results are read from both logs (`[stages]`, `[maps]`, `[atmo]`, fingerprints, no crash) and from screenshots.
- **Regression:** `basic`, `custom-atrium`, `custom-spires` and `custom-quit` pass after steps 1 and 5.
- **End:** your hands-on round (step 7).

## Outcome (2026-12-20)

- **Solo list:** Villa, Chicago, Area 51 Infiltration (0x2F) and Carrington Institute. Scenarios pick stages with `choosestage`.
- **Villa:** all 29 of its doors are left out. Three teleporters go up to the roof, each with a CI hub marker. A fall catch puts a player who drops off the north edge (no floor below) back on a path. Simulants don't take the teleporters.
- **Custom maps:** the Atrium and Spires; the Tower and the Sniper Range are parked in `custom_maps_off`.
- **Atmospheres:** Time (Normal/Dusk/Night), Lights (Normal/Blackout), Fog (Off/On) and a fog amount (10-100%, default 60), all host settings in the F9 Arena Modifiers panel.
  - Fog does the work: our own fog table entry at level load, and the live fog every frame.
  - Each atmosphere borrows another stage's skybox: Dusk the sunset (0x1C), Night and Blackout the starfield (0x34), Fog the grey storm (0x21). The clear starry night (0x30) was dropped because of its skyline.
  - Objects are blended toward a shade colour.
  - Blackout also turns the rooms' own light down to a tenth; gunfire thins the fog for a moment.
  - What didn't work: the room light tint and the room colour floats don't change the remastered walls and floors.
- **Found on the way:** a client crash on leaving a match while wearing a custom outfit (the outfits' model cache, PR #34), fixed by also clearing it at lv_init.
- Debug code: `tools/debug-bank/arena-refresh.cpp` and `tools/debug-bank/arena-refresh-scenarios/`.
