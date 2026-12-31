# Lighting: plan

Approved 2026-12-21 (Claude's plan file immutable-prancing-meteor-of-121b411c-c47e-45f8-9eb7-fc2a5849bf72.md). Status notes are added under each step as the work goes. Research: `docs/research/lighting.md`. Branch
`lighting` (dev merged in at 443b460, so the atmospheres, the Drone and the Phantom are in).
Worked on in the main clone `F:\Workspace\git\pd` (test clients
`F:\Workspace\pd-clients\pd-client`, `F:\Workspace\pd-clients\pd-client-2`).

## Context

The research found two kinds of lever:

- **The game's own levers**, which the arena refresh (PR #36) proved in game:
  - the live fog (0x825C1180), which is a distance-based colour grade of walls and floors;
  - the objects' shade colour (FogCol, `PdHookShadeAlpha`);
  - the sky donor (`PdMapSky`);
  - the room's gunfire flash (`br_flash`), already used by Blackout.

  They are cheap and already synced through the atmosphere's `ATMO` blob, but they can only
  blend toward a colour. They can't add real light.
- **Our renderer** (Plume, `pd_native_gpu.cpp`), where a pass over the 3D scene can add
  ambient occlusion or light. The TEMP_LIGHT probe is built for it (775aaeb), but hasn't
  been run yet.

This plan takes the cheap, proven levers first. It adds one renderer feature (ambient
occlusion) only if the probe shows it can be done cleanly. Bloom, grading LUTs, an HDR
scene, re-baking vanilla stages, per-pixel lighting and shadows stay parked (research
B3-B8). They are each a project of their own, with a worse cost-to-gain ratio.

### What the last PRs mean for this work

- **Arena refresh (#36):**
  - Every lighting look must respect the atmospheres. Night and Blackout are dark on
    purpose. Dusk and Fog have their own fog colour, sky and shade.
  - The new looks reuse its code: `pd::atmo::Look`, `PdAtmoTick`, `PdAtmoObjects`, the
    `ATMO` blob and the F9 Arena Modifiers panel. They are not a second system beside it.
  - The fog lever is fully used under an atmosphere. So the new looks apply to **Normal**
    time with **Lights Normal** and **Fog Off**, and step aside otherwise.
  - The one exception is the gunfire light, which joins in everywhere except Blackout.
    Blackout keeps its own flash.
- **The Drone (#39), the Phantom (#35), the Longshot (#22):**
  - These have their own glows, fires and special views: the launcher's orange glow, the
    Phantom's cyan fire and ghost, the Longshot's thermal scope.
  - Any renderer pass must leave special views alone: scopes, night vision, IR, the
    Farsight, and the Perfect Menu's blurred background.
  - The shade-colour changes must not undo the Chameleon's or the Phantom's own tints.
    The game's darker shade already wins in `PdAtmoObjects`; the same rule applies here.
- **Mechanics probes (#37):** the dark zones and the light switch are parked in the debug
  bank. Nothing here depends on them. A dark room (lights switched off) must stay dark:
  the gunfire light may light it for a moment, as the game itself does, and nothing more.
- **Fairness (online):** anything that changes what a player can see goes in the host's
  settings, as the atmospheres do. Purely cosmetic and personal settings (a brightness
  curve, ambient occlusion) are local, like Vivid Colours.

## Settings at a glance

| Setting | Where | Kind | Default |
|---|---|---|---|
| ~~Gunfire Light: Off / On~~ | removed after the hands-on (step 2) | | |
| Stage Looks: Classic / Enhanced | F9 Arena Modifiers | host (ATMO blob v3) | Classic |
| Ambient Occlusion: Off / Low / High | Settings > Graphics | local | Off |
| Shadow Lift: Off / Light / Normal / Heavy | Settings > Graphics, beside Black Level | local | Off |

## Steps

### 0. Setup (no build)
- Add a CLAUDE.md section, "Lighting (2026-12-21)", with the usual testing rules and the
  plan's path, and update the memory.
- dev is already merged into `lighting`.

### 1. Run the probes (P1, P2, P3): the go/no-go for the renderer track
- **P1:** run `light-probe`, the scenario already committed. Its screenshots answer four
  questions:
  - Mode 1 (red tint): **is the HUD drawn after our pass?** A red world under a clean HUD
    means yes.
  - Mode 2: can the depth be read there (4x MSAA), with near white and the sky black?
  - Mode 3: what a crude AO looks like on PD's geometry.
  - Mode 4: what a light at the camera looks like.
- **New:** the probe pass also logs its GPU time (a timestamp query pair, `[light] pass
  N us` every 600 frames), so step 4's cost is known.
- **P3:** `gpu_native_trace_frame` on one frame in the match. It shows the draws after the
  copy (the HUD) and the game's post pass.
- **P2:** one run with `gpu_native_keep_hlsl = true` and the shader cache moved aside. We
  read the post-pass shader and one lit-object shader. This is just reading: it decides
  nothing in this plan, but it is cheap while we're there.
- **Special views:** a second part of the scenario equips the Longshot (thermal) and the
  Farsight, opens the pause menu, and takes a shot of each with mode 1. This shows which
  of them our pass would touch.
- **Results:** they go into `docs/research/lighting.md`.
- **Go/no-go:** if mode 1 shows the HUD is already in the scene at that point, step 4 is
  dropped (or rethought around the first HUD draw) and I report it. Steps 2, 3, 5 and 6
  don't depend on it.

**Done 2026-12-21: go.** The HUD is drawn before the game's copy, and the depth is cleared for the gun just before it, so the pass moved to just before the depth-clearing quad (`gpu_native_probe_light_at 1`): the world's depth is complete there, and the gun and HUD come after. It costs 0.17 ms. The projection is in the VS constants c2-c5 (near about 3, far about 1000, 60 degree vertical FOV). Details: `docs/research/lighting.md` "Probe results". P2 skipped (nothing depends on it).

### 2. Gunfire Light: shots and explosions light the room (host setting) — REMOVED

**Removed 2026-12-22, after the user's first hands-on:** no difference could be seen from the game's own flash. The fog depth climbs steeply (about 970 at 5 m), so the turned-round fog at range 700 gave only about 4% at 5 m. Shorter ranges (200, 80) were visible but read as a flat beige wash, not light, and the game's own `br_flash` already brightens the room at each shot. The code is in `tools/debug-bank/lighting-gunfire.cpp`, and the scenario in `tools/debug-bank/lighting-scenarios/light-gunfire`. The ATMO blob is v4 (version, time, lights, fog, amount, looks), with v2 still read. A real muzzle light belongs in our renderer later: a pass that brightens pixels near the shot, from the depth. Every enhancement now starts Off (the user's call).

The original step, for the record:

Blackout's trick, generalised:
- While the player's room has a flash (`br_flash` > 0), the BG is blended a little toward
  a warm bright colour through the live fog: a low start, a short range, so near walls
  light up most. Objects' shade colour is blended toward warm white at the same time.
- **Code:**
  - The flash read, now in Blackout's branch of `PdAtmoTick`, becomes a small function
    used by both.
  - A new `pd::atmo::GunfireLook(look, flash)` in `pd_atmosphere.h` gives that frame's
    fog and shade, from the stage's own fog when there is no atmosphere fog.
- **The stage's own fog:** with no atmosphere, the stage's own fog values are read at level
  load from the live env, kept, and put back when the flash ends.
- **Stepping aside:**
  - under Blackout it does nothing (Blackout keeps its own flash);
  - under Night, Dusk and Fog it blends from that atmosphere's look, so a shot in the fog
    lights the fog warm;
  - in a switched-off room it is kept to the game's own flash size.
- **Settings:** host setting `pd_light_gunfire` (0 Off, 1 On), a new row in the F9 panel
  (Lights section), sent in the `ATMO` blob (version 3; the decoder keeps reading v2).
  Clients show it read-only.
- **The open question from the research:** do other players' shots raise `br_flash` on
  this PC? The scenario checks it.
  - If they do, this PC's light follows everyone's gunfire, and nothing goes on the network.
  - If they don't, I report it. The fallback is to raise the flash ourselves from the
    shots the game already shows (gun flashes on remote players), still with no message.
- **Risk:** a blend toward a colour may read as a "flash of fog" rather than light. The
  scenario's screenshots decide, and I'll tune the colour and range from them. If it can't
  be made to look like light, I report and offer the renderer version (mode 4 grown up)
  instead, as a separate step.
- **Debug:**
  - TEMP_LIGHT cvars `pd_temp_light_gunfire_lo`, `_hi` and `_rgb` to tune live;
  - a `[light] flash` log line (room, flash, fog values) every 30 frames while a flash is up.
- **New scenario `light-gunfire` (2 copies, Felicity and Complex):**
  - the host faces a wall and fires a burst (`trig 0 255 600`), taking screenshots at
    0, 2, 6 and 12 frames;
  - the client fires while the host watches, which answers the remote-flash question;
  - the same again with Night, and with Blackout (where the shots must look the same as
    today);
  - from the logs: `[light] flash` on both PCs, and the ATMO blob v3 decoded on the client.

**Done 2026-12-21.** On a stage with no visible fog, the flash is the BG fog turned round (start 1000, end 1000 - 700 / flash: full light right in front, none from depth 1000) in warm (255, 196, 140), and objects go 15% toward it. Where a fog shows (Dusk, Night, Fog) the flash moves its start a fifth of the way toward its end. Blackout is unchanged. Our fog entry is turned on at level load with a copy of the stage's own entry (or none to see), so the stage looks as before between flashes. **Other players' shots light the room on every PC** (br_flash is the game's own, so no message is needed). Panel row "Gunfire light" (no Random), ATMO blob v3 (v2 still read, as Off). Scenario `light-gunfire`; `arena-mods` updated; `atmo` regression passed (Villa Dusk + Fog).

### 3. Stage Looks: a gentle per-stage grade (host setting)
- A table in `pd_atmosphere.h`, one line per stage: haze colour and range, a slight object
  shade, and optionally a sky.
- **The stages:** the arenas we play and the solo ones: Skedar, Area 52, Warehouse, Car
  Park, Ravine, Complex, Temple, G5, Felicity, Grid, Fortress, Villa (arena), and the solo
  Villa, Chicago, Area 51 and CI.
- **The intent:** a far haze in the sky's colour, so distance reads (aerial perspective).
  For example, a warmer Villa and Felicity, a colder Area 51, Complex and G5, and a dusty
  Ravine. It stays subtle, about the strength of Fog On at 10-20% and far away only.
- **Custom maps** (Atrium, Spires) get no line: their bake does that job (step 6).
- **When it applies:** only with Time Normal, Lights Normal and Fog Off. Any atmosphere
  overrides it.
- **Settings:** host setting `pd_light_looks` (0 Classic, 1 Enhanced), an F9 row, in the
  ATMO blob v3.
- **Code:** a `StageLook` table plus a branch in `LookOf` when no atmosphere is chosen.
  The rest (fog entry at load, live fog, shade, sky) is already in place.
- **Debug:** the TEMP cvars from step 2 also take a stage look's values (`pd_temp_light_look
  = <stage>` applies that stage's line live), so I can tune each stage without a rebuild.
- **New scenario `light-looks` (2 copies, one run per stage, the stage as an argument, like
  `solo-pick`):**
  - Classic and Enhanced screenshots from the same spot;
  - matching `[atmo]` lines on host and client.
- Each stage's line is picked from those screenshots, and you get the final say at the
  hands-on.

**Done 2026-12-21.**
- **Built:** `kStageLooks` in `pd_atmosphere.h` (16 arenas and the 4 solo ones), the
  `pd_light_looks` F9 row (Classic/Enhanced), and byte 6 of the ATMO blob (v3 still reads 6
  bytes).
- **The haze:** start 972-978, end 1110-1130 (live units). It is visible on far walls of
  big spaces (a Villa courtyard, Ravine's rock) and nothing changes within a few metres.
  A start of 950-960 was already a fog.
- **Found: objects have a fog of their own.** With the fog on, the game shades each
  object toward the fog colour by its own fog amount (FogCol alpha up to 1), far stronger
  than the walls' haze: a crate 8 m away turned solid. A Stage Look writes its light shade
  in place of it, and the game's black shade (dark rooms, cloaks) still comes through.
  **Changed 2026-12-31:** that kept guns and objects bright in dark places (Felicity's
  ducts). A dark room's shade is black only at times: it is the floor's colour times the
  room's light, and the object fog had mixed the haze into it. Now the object fog is skipped
  (`PdHookObjectFog`), and the light shade is laid over the game's own, fading out as that
  gets darker (`pd::atmo::HazeOverShade`). Checked by hand on Felicity against Classic
  (scenario `dark-handson`).
- **Gunfire Light:** a far-only haze (start ≥ 950) counts as no visible fog, so a flash
  over a Stage Look is the turned-round light, and the haze comes back as it fades.
- **Skipped:** a custom map, or a stage with its own fog entry (none of the table's
  stages so far), gets no look; both are logged.
- **Debug (TEMP_LIGHT):** `pd_temp_light_look_rgb/_lo/_hi/_shade` override the line live
  (-1 = the line's value). Every 2 s, a `[light] tick` line logs the fog written and the
  game's object shade.
- **Scenario `light-looks`:** `-Vars stage,x,y,z,th,sw`. It shoots four ways, with the
  haze off and on, then sweeps the start at way `sw`. Passed on Felicity, Villa, Complex
  and Ravine; the `[atmo] ... looks 1` lines match on both PCs. `arena-mods` (6 rows) and
  `light-gunfire` (with `looks=1`) also passed.

### 4. Ambient Occlusion (renderer, local setting; only if step 1 says go)
The probe's mode 3 grown into a real pass:
- **The pass:**
  - half resolution (a resolve of the depth into a half-size R16F target);
  - normals rebuilt from the depth;
  - 8 to 12 samples in a hemisphere, with a radius in world units, so it doesn't shrink
    with distance (the near plane and FOV come from the camera; see risk below);
  - a depth-aware blur, then a multiply onto the scene before the game's copy.
- **The sky and far pixels** (depth 0, cleared) are skipped.
- **Guards** (it runs only in a normal view in a match):
  - a match is in progress;
  - no menu is open;
  - no scope, night vision, IR, thermal or Farsight view, using the flags step 1 found;
  - the frame's copy is the full-size scene;
  - Blackout and Night get half strength (corners are already black there).
- **Settings:** `pd_light_ao` (0 Off, 1 Low, 2 High), a row in Settings > Graphics, local,
  off by default. Off costs nothing (the pass isn't recorded).
- **Both APIs:**
  - D3D12 is tested by the scenario.
  - Vulkan compiles (the shader is checked offline as the probe's was) but stays untested,
    as for every mod. I'll say so.
- **Risk: the camera's projection.**
  - The pass needs the near plane and the FOV to turn depth into distance. The game hands
    its projection to the GPU in a shader constant; P2/P3 show which one.
  - If it can't be found reliably, the AO works in screen space with a fixed radius:
    worse at distance, still a gain up close.
- **Risk: halos** around characters against far walls. Handled by the depth-aware blur and
  a range check; tuned from screenshots.
- **Debug:**
  - `gpu_native_probe_light` stays as TEMP until cleanup, with a mode 5 that shows the raw
    AO term;
  - the GPU-time log from step 1;
  - a `[light] ao skipped: <why>` line when a guard trips (rate-limited).
- **New scenario `light-ao` (2 copies, Felicity, Complex, the solo Villa):**
  - Off / Low / High screenshots at a wall corner, a character against a wall, and an
    outdoor view;
  - the Longshot's scope and the pause menu, with AO on (both must be unchanged);
  - the GPU-time lines read for the cost at Render Scale 1 and 2.

**Done 2026-12-21.**
- **Built:** `src/pd_lighting.h` (the levels, and the strength handed from the game thread
  to the renderer), `ao_pass` in `pd_native_gpu.cpp`, `pd_light_ao` with a Settings >
  Graphics row after Black Level, and `PdLightFrame` in `main.cpp`.
- **Pass A** (half size, R16G16 float): the occlusion and the distance.
- **Pass B** (full size): a depth-aware 4x4 blur of A, multiplied onto the world just
  before the depth-clearing quad.
- **Guards** (game thread): none outside a match, in a zoomed view (fovy < 59) or a vision
  mode; half under Night/Blackout. A value older than 250 ms counts as Off, so the menus
  and lobby get none.
- **Tuned on Villa:** radius 2 near-plane units (about 60 world units), at most 40 pixels
  (at 720p, scaled with the Render Scale), factor 3 (High) / 1.8 (Low), bias 0.1.
  - It gives soft lines in corners and creases, under eaves, and around crates and a
    character standing at a wall.
  - With a 64-pixel cap and a looser falloff, a character got a body-wide halo on the wall.
- **Cost:** 0.28 ms GPU at 1280x720 with 4x MSAA (A 0.14, B 0.135). With the wide
  64-pixel radius it was 1 ms: the texture cache suffers.
- **Special views:** the scope and the Farsight log "zoomed" / "vision mode" and look as
  without AO; the pause menu is clean.
- **Not done:**
  - Render Scale 2 was not measured.
  - Vulkan is untested; its shader goes through the same compile path as the probe's.
  - The new Settings row's look is left for the hands-on (no scenario opens that menu).
- **TEMP_LIGHT:** `gpu_native_ao_radius/_power/_bias/_show`, the `light ao A/B` profile
  marks, and the `[light] ao:` and `ao pass` lines.

### 5. Shadow Lift (output pass, local setting)
- The output pass already does Vivid Colours and Black Level (which crushes blacks). A
  "lift" is the other way: it raises the dark end with a soft curve, so muddy rooms read
  better on PC monitors without washing out the bright end.
- **Code:** one more term in `kOutputShader` (D3D12) and its Vulkan copy, and a setting
  beside Black Level (`color_shadow_lift`, Off / Light / Normal / Heavy like its neighbours).
- **Atmospheres:** under Night and Blackout, the lift is scaled down to a quarter, so the
  darkness stays the host's choice. The output pass reads `pd::atmo::g_look` (same process).
- **Note:** it lifts the HUD too, harmlessly: the HUD is bright.
- **New scenario `light-lift` (1 copy):** screenshots at Off, Normal and Heavy in a dark corner of
  Complex, then under Night.

**Done 2026-12-21.**
- **Built:** in `kOutputShader`, `Y + L * (sqrt(Y) - Y) * (1 - Y)` on the brightness, with
  the colour scaled to keep its hue, after Black Level. One shader serves D3D12 and Vulkan
  (the unused `vibrance` constant became `shadow_lift`).
- **Settings:** the cvar `color_shadow_lift` is ours (in `pd_native_gpu.cpp`; the SDK's
  colour cvars stay untouched). The Settings > Graphics row "Shadow Lift" sits after Black
  Level: Light 0.2, Normal 0.35, Heavy 0.55.
- **Night / Blackout:** a quarter as much in a match (`pd::light::g_lift_scale` from
  `PdLightFrame`); all of it in the menus.
- **Scenario `light-lift`:** 2 copies, since a single copy's lobby has no Start. On
  Complex, the mean brightness was 68 Off, 78 / 85 / 95 at the first levels (0.25 / 0.45 /
  0.7; those looked washed out, so the levels went down). Under Night: 23 to 31, about a
  quarter. Screenshots include the output pass.

### 6. Better bake for the custom maps (offline, no game code)
- **The bake:** `tools/maps/pdmap/build.py` gets a sun (direction and colour per map) and
  shadows. Shadows are a ray test from each vertex toward each light and the sun, against
  the map's own faces.
- **Corner occlusion:** a few rays into the hemisphere per vertex. This adds dark corners
  and contact shadows where walls meet floors.
- **The map files:**
  - The map file format doesn't change.
  - The Atrium and Spires are rebuilt. Their old builds are kept beside them as
    `*_classic` until you OK the new ones.
  - Both are in the friends release (packaging/modpack.txt), so the next friends ZIP must
    carry them.
- **Risk:** sparse vertices on big faces make blobby shadows. The builder can subdivide
  large faces before baking, which raises the vertex count. The 64 colours per load limit
  is already handled by the builder.
- **The `[maps]` fingerprints:** both PCs must have the same build. The fingerprint already
  covers the map file, so a mismatch shows up in the log.
- **New scenario run:** `custom-atrium` and `custom-spires` (existing), plus screenshots
  before and after.

**Done 2026-12-21.**
- **Built:** `tools/maps/pdmap/bake.py`, `Map.bake = Bake(...)`, used in `build.py` when set
  (the other maps bake as before).
  - numpy Moller-Trumbore ray tests against the drawn triangles near each batch of rays.
  - Shadows from every light (a shadowed vertex keeps `shadow_keep` of it).
  - An optional sun.
  - 12 hemisphere rays of 160 units for corner occlusion.
  - Baking takes 7 s for the Atrium and 22 s for Spires.
- **No subdivision:** the big rooms are already at the 64 KB vertex limit (court 62 KB,
  chasm-W 64 KB), so shadows and corners are soft over a lighting piece (2.4 m / 3.6 m).
- **First bake:** about 20% darker on average, since light no longer goes through walls.
  `ambient_gain` gives it back: the report compares the average with the plain bake's.
- **Atrium:** a low sunset sun from the west (0.45), ambient x1.4. Average 139.9 (plain
  139.4).
- **Spires:**
  - The aurora's glow from above (0.12), shadows keep 0.4, corners 0.45, ambient x1.5.
    Average 119.0 (plain 120.1).
  - A stronger glow (0.25) tinted the roofs teal and darkened the walls.
- **Classic builds:** kept in `game/DataFiles/custom_maps_off/atrium_classic` and
  `spires_classic` (built maps aren't in git).
- **Checks:** `custom-atrium` and `custom-spires` load, with the same `[maps]` fingerprint on
  both PCs; side-by-side shots against the classic builds.
- **The friends ZIP:** must be rebuilt with the new maps once you OK them.

### 7. Your hands-on round (at the end)
I'll send the build command, player count, instructions and the summary of the changes,
with a `light-handson` scenario that stops at the match start (no simulants):
- the Gunfire Light on and off;
- Stage Looks Classic and Enhanced on a few stages you pick in F9;
- AO and Shadow Lift in Settings > Graphics;
- the rebaked Atrium and Spires.

You judge the look and feel, and whether each stays (and with what default).

**Done 2026-12-21/22.**
- The Settings > Graphics rows look fine.
- Every enhancement starts Off, so anyone who wants one picks what they like.
- The Gunfire Light couldn't be told from the game's own flash, so it was removed (step 2).
- The Phantom's black square at a burst's end was found with the `light-phantom` scenario.
  It appeared with every enhancement Off too: texpack wrote the fully transparent DXT1
  frames as solid black. It is fixed in `tools/models/texpack.py` (c857484), and
  `tex_0D82`/`tex_0D83` are reinstalled.
- Stage Looks, AO, Shadow Lift and the rebaked Atrium and Spires stay as built, all Off by
  default.

### 8. Cleanup and PR
- TEMP_LIGHT code (the probe pass, the tuning cvars, the debug logs) goes to
  `tools/debug-bank/lighting.cpp`, and the development scenarios to
  `tools/debug-bank/lighting-scenarios/`.
- Docs: `docs/research/lighting.md` (results), `docs/research/stage-files.md`
  ("Atmosphere": the Gunfire Light and the Stage Looks), the test-scripts README, and
  `tools/maps/README.md` (the bake).
- Memory and CLAUDE.md are updated.
- PR to the fork's `dev`: `gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`.

**Done 2026-12-22.**
- **Moved to `tools/debug-bank/lighting.cpp`:**
  - the probe pass and its cvars;
  - the AO tuning cvars, whose values are now the constants `kAoPower`, `kAoRadius` and
    `kAoBias`;
  - `gpu_native_ao_show`;
  - `gpu_native_profile_frame -1`;
  - the Stage Look tuning cvars;
  - the `[light] flash / tick / ao / ao pass` logs.
- **Hook rename:** `probe_light_before_draw` is now `ao_before_draw`.
- **Scenarios:** `light-probe`, `-looks`, `-ao` and `-phantom` joined `light-gunfire` in
  `tools/debug-bank/lighting-scenarios/`. `light-handson` and `light-lift` stay.
- **Kept logs:** `[light] ao ready` and `[light] stage look`, once a match.
- **Regression:** `light-handson` on Complex with Enhanced looks, AO High and lift 0.35. Both
  PCs log the same `[atmo] ... looks 1` and stage look, and `[light] ao ready`.

## Decisions (2026-12-21)

1. Gunfire Light and Stage Looks are host settings in the F9 panel: Gunfire Light On, Stage Looks Classic by default. (2026-12-22: the Gunfire Light was removed, and every enhancement starts Off.)
2. Ambient Occlusion and Shadow Lift are local settings in Settings > Graphics, Off by default.
3. The custom-map bake (step 6) is part of this mod.

## Critical files
- `src/pd_atmosphere.h`: GunfireLook, the StageLook table, LookOf, the ATMO blob v3, the
  panel rows.
- `src/main.cpp`: PdAtmoTick (the flash read, the stage's own fog kept), PdAtmoObjects,
  cvars.
- `src/pd_native_gpu.cpp`: the AO pass (from the TEMP_LIGHT probe), the shadow lift in
  `kOutputShader`; `src/pd_native_vk_out.cpp` for Vulkan's copy.
- `src/perfect_dark_app.h`: the F9 rows, the Settings > Graphics rows.
- `perfect_dark_config.toml`: new cvars.
- `tools/maps/pdmap/build.py`: the bake.
- `tools/test-scripts/`: `light-probe` (exists), `light-gunfire`, `light-looks`,
  `light-ao`, `light-lift`, `light-handson`.

## Verification
- **Each step:** build with `"tools\Build and Test.bat"`, then the step's scenario, e.g.
  `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario light-gunfire`.
  Results come from both logs (`[light]`, `[atmo]`, no crash) and the game's own
  screenshots (`shot`; no desktop capture).
- **Regression:** `atmo` and `arena-mods` (the atmospheres still look as before, and the
  ATMO blob still syncs), plus `basic`.
- **End:** your hands-on round (step 7).
