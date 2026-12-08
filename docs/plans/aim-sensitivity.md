# Aim sensitivity mod — plan

## Context

Mouse look turns the view by a fixed number of degrees per mouse count
(`kMouseLookDegreesPerCount 0.08 × mnk_sensitivity`, `src/perfect_dark_app.h` `OnMouseLookDelta`),
whatever the player is doing. Two problems for netplay matches:
- there is no way to aim slower while aiming (holding RMB) for fine shots;
- zoomed views (Longshot 6°/2°/1.2°, Farsight, the small aim zoom of some guns) turn
  just as many degrees per count as the 60° view, so on screen the mouse is 10-50× too fast.

Intended outcome (choices confirmed with the user, 2026-12-08):
- **while aiming** the mouse uses an **Aim Sensitivity**, given as a **% of Mouse Sensitivity**;
- **zoom-matched** on top: the turn is scaled by the current zoom, so a scope feels like the
  unzoomed view at the aim sensitivity;
- configurable with a **menu row** under Settings > Keyboard & Mouse, saved in perfect_dark.toml.

Mouse only (a gamepad's right stick goes through the game's own aim code, untouched). It is a
purely local change: in Combat Simulator netplay each PC runs its own player
(`NetLookApply` "not lockstep" path, unquantised `local_look_theta_`), so nothing new crosses
the network and no host setting is needed.

## Testing rules for this mod (user, 2026-12-08)

- Claude tests everything itself: it builds, runs the test copies and the scripted scenarios
  without asking first, reads the results from logs and screenshots, and closes the copies with
  `Stop-Process -Name perfect_dark -Force`. Before a run it checks that no `perfect_dark` process
  is running (the `pd-wt` worktree's copies share the addresses).
- Claude commits each step once its own scripted test passes and goes on to the next step
  without waiting for the user.
- Every hands-on test (the menu row as seen, how aiming feels) is left to the end, after all the
  steps, before the cleanup and the PR. The hands-on request comes with its
  `aim-sens-handson` scenario.
- These rules go into the CLAUDE.md "Aim sensitivity mod" section in step 0, like the sniper
  mod's.

## Design

Turn per mouse count while in a match (`OnMouseLookDelta`, guest thread, once per input poll):

```
step = 0.08 × mnk_sensitivity × slow-gun factor × AimFactor
AimFactor = (aiming ? pd_aim_sensitivity / 100 : 1) × (pd_aim_zoom_match ? ZoomFactor : 1)
ZoomFactor = tan(fovy/2) / tan(30°)      (1 unzoomed, ~0.09 at 6°, ~0.018 at 1.2°)
```

- *aiming* = the local player's `insightaimmode` (player+296, `pd::sniper::Aiming`); local
  player = `pd::player::Player(base, 0)` (players[0] on every PC).
- *fovy* = `zoominfovy` (player+6256, `pd::sniper::ViewFovY`, 60 unzoomed; falls back to 60 when
  out of range). The tangent ratio keeps a mouse move covering the same share of the screen at
  any zoom (fov/60 would be almost the same; the comment will explain the choice). Zoom matching
  follows the fov even in the frames of the zoom-out after the aim is released, so there is no
  jump.
- The menu pointer path at the top of `OnMouseLookDelta` and the radial menu are not touched.
- `AddLookTurn` (the Slow Gun's sway) is not scaled: it is not the mouse.

Settings (defined in `src/main.cpp` beside the other `pd_*` cvars, declared in perfect_dark_app.h):
- `pd_aim_sensitivity` int, percent of Mouse Sensitivity, default 100, range 10-300.
  Menu presets: 10 % to 150 % in steps of 10 (first 25 / 50 / ... / 150; made finer at the
  user's request, along with Mouse Sensitivity: 0.1 to 3.0 in steps of 0.1, was 0.5 / 1.0 /
  1.5 / 2.0 / 3.0); a toml value off the presets shows the nearest.
- `pd_aim_zoom_match` bool, default true (toml only).

## Files

- **new `src/pd_aim_sens.h`** (utility header pattern, like `pd_handicap.h`): the presets table,
  `ZoomFactor(fovy)`, `AimFactor(base)` reading the cvars + player state, comments on the maths.
  Reuses `pd::sniper::Aiming`, `pd::sniper::ViewFovY` (`src/pd_sniper.h`), `pd::player::Player`
  (`src/pd_player.h`).
- **`src/perfect_dark_app.h`**:
  - `OnMouseLookDelta` (~4527): multiply `step` by `pd::aimsens::AimFactor(base)`.
  - Keyboard & Mouse page (~8373-8387): a third spinner row "Aim Sensitivity" after Mouse
    Sensitivity: label thunk + handler (`PdAimSensHandler`, same op protocol as
    `PdMouseSensHandler` ~3634: 1 count, 3 label, 6 set + `SavePcSettings`, 7 current index).
    Label and the six option strings go in a `SystemHeapAlloc` block (pattern: `color_strings_`
    "Vivid Colours", ~7963), not in the fixed 0x82675xxx scratch. Bind rows have their own
    handlers, so inserting a row shifts nothing.
  - Test pipe: a `mouse <dx> <dy>` command (a `pd::player` request carried out on the game
    thread, calling `OnMouseLookDelta(dx, dy)` as the MnK driver does) that logs aim mode, fovy,
    AimFactor and the view's theta before.
  - `#include "pd_aim_sens.h"`.
- **`src/pd_player.h`**: the new request action for `mouse` (pattern: `kLook`).
- **`src/main.cpp`**: the two cvar definitions; the `mouse` action's game-thread side if it lives
  with the other actions there.
- **`tools/test-scripts/README.md`** (+ the `mouse` command), new scenarios `aim-sens/`,
  `aim-sens-handson/`.
- **`packaging/README.txt`** (Keyboard and Mouse section) and `packaging/perfect_dark.toml` if
  defaults are listed there.
- `docs/plans/aim-sensitivity.md` (this plan), CLAUDE.md section, memory status file.

No toml hooks / codegen needed: everything is native code.

## Debug code

- `TEMP_AIMSENS`: a log line (rate-limited, ~every 30 polls with movement, only when
  `pd_dev_hotkeys` or the test pipe is on) in `OnMouseLookDelta`: aiming, fovy, AimFactor, step.
  Moved to `tools/debug-bank/aim-sensitivity.cpp` in the cleanup.
- The `mouse` test-pipe command stays (general test tool, like `look`).

## Steps (each committed once its scripted test passes; no waiting between steps)

0. **Setup**: `git fetch`, branch `aim-sensitivity` from `origin/dev` (leave the untracked
   `examples/`, `models.json` alone); copy this plan to `docs/plans/aim-sensitivity.md`; add an
   "Aim sensitivity mod" section to CLAUDE.md (same testing rules as the sniper mod) and a memory
   status file + MEMORY.md line. Commit.
1. **Core**: `pd_aim_sens.h`, cvars, `OnMouseLookDelta` change, TEMP_AIMSENS log, `mouse`
   command, scenario `aim-sens`. Build: `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -MuteAll -Scenario aim-sens`.
2. **Menu row**: Aim Sensitivity spinner + strings + save. Scripted check: the `[menu_patch] PC
   Controls: N row(s)` log line shows one more row; run `aim-sens` again with the setting changed
   through `cvar` to confirm the handler's cvar path. (Seeing and using the row is hands-on.)
3. **Docs**: README.txt Keyboard and Mouse section (Aim Sensitivity row, zoom matching,
   `pd_aim_zoom_match`), test-scripts README.
4. **Hands-on (user)**, scenario `aim-sens-handson`.
5. **Cleanup**: TEMP_AIMSENS -> debug bank; PR to dev
   (`gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`).

## Verification

**Scripted `aim-sens`** (2 copies, Combat Simulator netplay via the lobby scripts, host and client
both run it; Claude runs it without asking, checks no `perfect_dark` process runs first, closes
with `Stop-Process -Name perfect_dark -Force`). On each copy, after match start:
1. `cvar pd_aim_sensitivity 50`; `give 2` (Falcon 2), `look 0 0`, `mouse 100 0`, `wait 300`,
   `pos unaimed` -> theta ≈ 100 × 0.08 × sens (12° at 1.5).
2. `trig 255 0 4000` (hold aim), `wait 800`, `peek` player+296 = 1, `look 0 0`, `mouse 100 0`,
   `pos aimed` -> theta ≈ 6° × ZoomFactor(logged fovy).
3. `give 0x42` (Longshot), aim, zoom levels (pd_sniper zoom presses), `mouse 100 0` at each level
   -> turn = 6° × tan(fovy/2)/tan(30°) for fovy 6 / 2 / 1.2.
4. Release aim, `wait 800`, `mouse 100 0` -> back to 12°.
5. `cvar pd_aim_zoom_match false`, aim with the Longshot -> 6° whatever the zoom.
Pass = every logged turn within 2% of the expected value, on host and client; screenshots at each
step; no crash.

**Hands-on by the user (at the end)**, 2 copies, `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -MuteAll -Scenario aim-sens-handson`
(runs up to match start with a Longshot, Falcon 2 and Farsight given):
- Settings > Keyboard & Mouse: the Aim Sensitivity row shows, cycles 10-150 %, survives a restart
  (toml), Mouse Sensitivity and the bind rows still work.
- Feel: aiming with the Falcon 2 / Longshot at each zoom / Farsight; releasing aim gives no jump;
  normal look unchanged; gamepad stick unchanged.
