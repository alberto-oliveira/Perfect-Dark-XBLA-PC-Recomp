# Mod settings menu (in-game tuning panel): recovered plan

Recovered from `C:\Users\Alberto\.claude\plans\hi-claude-we-are-unified-bachman-of-e1852c25-e8b7-4246-a930-34bb11852994.md` (written 2026-12-08).

**Status on 2026-12-11:** COMPLETE. Scripted scenario mod-menu passed; the user's hands-on passed ("working perfectly"); PR to dev.

**Where the work happens: the worktree `F:\Workspace\git\pd-wt`.** The main clone stays on `character-custom`, which is waiting for your hands-on test.
- `pd-wt` is on `dev` (229d549, the ragdoll PR #30 merge, level with `origin/dev`). Step 1 runs `git fetch` and creates `mod-menu` from `dev` there.
- The submodules `rexglue-sdk`, `thirdparty/XenosRecomp` and `thirdparty/plume` show local changes in `pd-wt`. I leave them as they are and don't commit them.
- **Test copies:**
  - The host runs from `pd-wt\out\build\win-amd64-release`.
  - The clients are `F:\Workspace\pd-clients\pd-wt-client` and `F:\Workspace\pd-clients\pd-wt-client-2`.
  - Every run command is started from `pd-wt` and passes `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`.
- They share addresses with the main clone's copies, so I first check that no `perfect_dark` process is running.
- I edit CLAUDE.md and the memory in the main clone, the same way as for the swap gun mod. The CLAUDE.md section names the worktree, the branch and the clients.

## Context

To tune the custom weapons today, you close the game, edit `perfect_dark.toml` and restart. The goal is to change the settings in game, mid-match, and keep the changes. The main focus is the weapon settings.

**Feasibility: yes. Most of the machinery already exists.**
- **Weapon rules are read every frame.** The settings of every custom weapon (Crossbow, Carom, Chronos, Chameleon, Swap Mine, Sniper) and the simulant settings are re-read from their cvars every frame (`*OwnRules()` / `*RulesFrame` in `src/main.cpp`). Power, fire rate and clip are written into the guest weapon definitions every frame by `PdTuningFrame` and `tuning::Apply` (`src/pd_weapon_tuning.h`).
- **Host changes reach clients mid-match.** The host re-sends a weapon's rules blob on the frame its values change, and clients apply it within about 1 s. Handicaps already work this way.
- **The settings are already listed.** `Sections()` in `src/pd_weapon_settings.h` lists every weapon and simulant setting with its description and its `[host]` flag. The menu can be built from that list.
- **Saving already works.** `PerfectDarkApp::SavePcSettings()` (`perfect_dark_app.h`) saves the toml and keeps the commented weapons block.

**What can be changed live:**

| Mod | Live? |
|---|---|
| All custom weapons' settings (look + `[host]` rules) | Yes, from the next frame. On a client the `[host]` rules come from the host, so only the look settings apply there. |
| Simulant behaviours | Yes (host only). |
| Handicaps | Already editable in game (lobby menu). |
| Keep gun function | Yes (local). |
| Weapon slots / shuffle | Only from the next stage. Already editable in the Weapons menu. |
| Custom maps, file override (models) | No. A restart is needed. |

So the panel covers the settings in `Sections()`: the weapons and the simulants.

**Caveat:** changing a clip size mid-match changes the weapon definition, but a clip that is already loaded keeps its rounds until the next reload. That is acceptable, and the panel will note it.

**Your decisions (2026-12-08):**
- An overlay panel opened with a key, not the game's own menus.
- Everyone can open it, and it ships in the friends release. On a client, the `[host]` rows are read-only.
- Changes apply live. The toml is written once, when the panel closes.

## Design

**New header `src/pd_mod_menu.h`.** It is header-only, like `pd_handicap.h`, and holds the model, with no ImGui code.
1. **Value metadata.** `pd::weapon_settings::Setting` gets new fields:
   - `label`: a short row name; the toml keeps the long descriptions.
   - `Kind`: Number, Bool, Colour or Choice.
   - `min`/`max`/`step`.
   - A unit (`%`, `s`, `x`, `ms`, `°`).
   - A list of choices.

   All ~140 entries get filled in. Their ranges come from the descriptions and from the clamps in the code that reads the values.
   - Colour rows cycle through the named colours, plus `off` where it is allowed. A hand-set `#RRGGBB` is shown as it is until the first step.
   - Choice rows: `pd_xbow_explosion`, `pd_swap_blast`, `pd_cham_xray_colours`.
   - `Block()` output stays unchanged.
2. **Thread-safe edits.** The UI thread pushes `{name, value}` pairs into a mutex-guarded queue. `PdModMenuFrame()` runs on the game thread, called from `PdNoteGameFrame`. It drains the queue, calls `rex::cvar::SetFlagByName` and logs `[modmenu] name old -> new`. A `save` request calls `SavePcSettings()` on the game thread. The game thread also publishes a snapshot of the values, and the panel reads only that snapshot.
3. **Role.** `IsJoinedSession()` tells a client from a host or offline game. On a client, the `[host]` rows are dimmed with "host decides". You can reset one row or a whole section to its defaults (`flag->default_value`).

**Panel `PdModMenuDialog` in `src/perfect_dark_app.h`.** It is modelled on `PerfectDarkSettingsDialog` and reuses its look, its chevron rows and its `PollInput` logic.
- **Header:** `MOD SETTINGS`, with `< section >` to switch sections (LB/RB, Q/E or a click).
- **Rows:** a scrolling list of `label  < value >`. The selected row's description shows below the list.
- **Footer:** Reset row, Reset section and Close, plus a status line for the role (host, client or offline).
- **Input:**
  - Up/Down choose a row.
  - Left/Right change the value, and a held key repeats.
  - Esc/B closes.
  - On a pad: D-pad, A, B, LB/RB.
  - With the mouse: click a chevron, or use the wheel.
- It is a modal popup, so the game gets no input while it is open. The match keeps running.
- **Open key:** the new cvar `pd_mod_menu_key` (default `F8`; empty turns it off). It is read in `PerfectDarkInputTracker::OnDraw` and isn't gated by `enable_rexglue_menus`. The dev F8 look-scan gives way to it. Key names are parsed like `pd_giveup_key` (`pd_swap.h`), extended to F1-F12.
- **On close:** if anything changed, one save is queued.

**Test pipe:** a new verb `modmenu <open|up|down|left|right|next|prev|confirm|back>` in `pd_test_script.h` sends input to the real panel. ImGui isn't in the screenshots, so the results are read from the logs.

**Debug hooks:** none needed (2026-12-11). Each weapon's client branch already logs the host's rules when they change (`[rico] joined: the host's rules: 5 bounces ...`, `[slow] joined: ...`), and the `[modmenu]` lines (opened / section / `name old -> new` / refused / saved / closed) are kept as ordinary logs.

**Implementation notes (2026-12-11):**
- The row kind comes from the cvar's type (bool, number, string with or without `choices`), so `Setting` gets one `Menu` part (label, min/max/step, unit, choices) instead of a separate `Kind` field.
- The panel turns `mnk_mode` off while it is open (as the name entry does) and puts it back before the save.
- It closes only once every key is up, so the game never sees Esc or B still held.
- The panel saves the tomls of the copies. Around a scripted run, back up the three tomls and restore them afterwards: the test copies hold the user's own tuning.

## Steps (one commit each, branch `mod-menu` from `dev`)

1. **Branch, CLAUDE.md and memory:** in `pd-wt`, create `mod-menu` from `dev`, add a CLAUDE.md section with the testing rules and add a memory status file.
2. **Metadata:** fill in the new `Setting` fields for every entry. Diff the toml block from a start-up before and after: it must be unchanged.
3. **Model:** `pd_mod_menu.h` (queue, snapshot, step/clamp/format, reset), `PdModMenuFrame` and the `pd_mod_menu_key` cvar.
4. **Panel:** `PdModMenuDialog` and the open key.
5. **Test verb and the `mod-menu` scenario:**
   - The host opens the panel mid-match and changes Carom bounces from 3 to 5 and Chronos slow seconds from 15 to 20, then closes it.
   - The logs must show the host's changes and the clients' `heard` lines.
   - The host toml must hold `pd_rico_bounces = 5`.
   - A client tries to change a `[host]` row, and no change is logged.
6. **Hands-on scenario `mod-menu-handson`** (2 copies, runs up to the match start). You check:
   - the look and the controls (keyboard, mouse, pad);
   - live tuning on both PCs;
   - the client's look settings;
   - that the values are saved and still there after a restart.
7. **Cleanup and PR:** move TEMP_MODMENU to the debug bank, add a line about the key to the README and the friends-release README, and open the PR to `dev`.

**Testing rules (same as the last mods):**
- I build and run copies and scripted scenarios without asking. I close them with `Stop-Process -Name perfect_dark -Force`, after checking that no `perfect_dark` is running.
- I commit each step once its scripted test passes, and go through the steps without waiting.
- Your hands-on test comes at the end.

## Critical files
- `src/pd_weapon_settings.h`, `src/pd_mod_menu.h` (new), `src/perfect_dark_app.h`, `src/main.cpp`, `src/pd_test_script.h`
- `tools/test-scripts/mod-menu/`, `tools/test-scripts/mod-menu-handson/`

Line numbers from the 2026-12-08 plan are not repeated here. They will be checked again against `dev` in step 1.

## Verification (all from `F:\Workspace\git\pd-wt`)
- Build: `cmake --build --preset win-amd64-release`
- Scripted: `"tools\Build and Test.bat" -Copies 3 -Monitors 2,3,3 -MuteAll -Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2 -Scenario mod-menu`
- Hands-on (2 players): `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -MuteAll -Clients F:\Workspace\pd-clients\pd-wt-client -Scenario mod-menu-handson`
