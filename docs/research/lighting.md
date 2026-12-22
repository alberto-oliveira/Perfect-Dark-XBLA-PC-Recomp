# Lighting research (2026-12-20)

What could make Perfect Dark's lighting look better on the PC port: what the game does
today, the easy wins, the bigger projects, and the risks. Branch `lighting` (from `dev`).
Code-only so far: nothing here has been tried in game yet, apart from the findings marked
as coming from earlier work (arena refresh, mechanics probes).

## How the game lights a frame today

Perfect Dark XBLA is the N64 game's code (recompiled) drawing through a renderer 4J wrote
for the 360. Its lighting is still the N64's: almost all of it is worked out on the CPU
or baked into the data, and the GPU only multiplies colours together.

| Part | How it is lit | Where |
|---|---|---|
| Walls, floors (BG) | Mostly **baked vertex colours** (prelit by the level artists). Some BG pieces are **lit geometry** (normals + the room's N64 lights). | the stage's bg file; `lights_set_for_room` sub_821519C8 |
| A room's lit geometry | One N64 `Lights1`: a directional light from (77, 77, 46) with the room's brightness as its colour, plus an ambient light at brightness x 0.588 (the float at 0x82002F50) | sub_821519C8 builds it at r31: ambient bytes 0-2/4-6, diffuse 8-10/12-14 |
| Room brightness | `br_settled_regional` (room+75) + `br_flash` (room+82): gunfire adds ~57, falling by 8 a frame; explosions more | sub_82151418 |
| Lights you can shoot out, light switches | 34-byte light records (pointer 0x82629610); `room_set_lights_on` sub_821524B0 sets ROOMFLAG_LIGHTSOFF and makes the room's lighting be worked out again | mechanics probes (10) |
| Characters, objects, guns | Lit with normals (the colour tables are packed normals) + an env map (texgen), then the **shade colour** laid over them: the room's darkness as RGB + alpha | FogCol r9+6080..6092 (sub_822653B8); `pd_dark_room_object_visibility` |
| Distance fog | The stage's env entry (fog table 0x825C1288); the live env at 0x825C1180 is read every frame. BG only: the sky and objects are not fogged | arena refresh step 4 |
| Light glows | Lamp and sun glare drawn as sprites, each tested with an occlusion query (sub_82267468, called from the sky code sub_8223A220 and from sub_8224EBE0) | `pd_native_gpu.cpp` occlusion queries |
| XBLA extras | Meshes carry an env-map index and a reflection strength per sub-mesh (shiny guns and props) | re-findings, gun models phase 2 |
| The picture | 8-bit colour (B8G8R8A8), 4x MSAA, reversed depth (1 near, cleared to 0). The game copies (resolves) the scene into a texture, runs its own full-screen post pass on it, then the HUD | `pd_native_gpu.cpp` |

Two things already found that limit the "CPU side" levers:

- **The baked BG doesn't follow the room's light.** The arena refresh probes (on Villa) found
  that room brightness, the `Lights1` colour and the room colour floats (room+116..124)
  change only lit geometry, never the vertex-coloured house. Yet a light switch or a dark
  zone does darken the BG (mechanics probes, Felicity). So switching lights off goes
  through another path than the room brightness: probably the per-vertex colour
  recomputation of the N64's `lights_tick` (dirty rooms). Not found yet; it matters for
  anything that wants to light the BG from the CPU (coloured rooms, real gunfire light).
- **Fog is the one whole-map lever that works** (the atmospheres use it).

## What the arena refresh already learned (branch `arena-refresh`, not in `dev` yet)

The map atmospheres (Dusk, Night, Blackout, Fog; `src/pd_atmosphere.h` on `arena-refresh`,
probes TEMP_ATMO in commit 2cec1bf, notes in `docs/research/stage-files.md` "Atmosphere")
tried every stage-lighting lever on Villa, Complex, Area 51 and the Atrium. For this
research that means four working levers, with code, and three dead ends to skip.

**Working levers:**

| Lever | What it gives | Where (on `arena-refresh`) |
|---|---|---|
| **Live fog** | The live env at 0x825C1180 (f32 fog start/end at +0/+4, u8 r, g, b at +8) is read **every frame**. Each BG pixel is blended toward the fog colour by (depth - start) / (end - start), clamped to 0-1. The depth is the N64's perspective depth, 0-1000: about 600 right in front, 850 at 1 m, 970 at 5 m. A start below 600 tints even the nearest wall. So the fog is in fact a **distance-based colour grade of the BG**, changeable at any moment. | `PdAtmoTick` (main.cpp), every frame in a match |
| **Our own fog entry at level load** | Turns fog on for stages that have none: Deep Sea's override entry (0x825C1390) is written, then `env_choose_and_apply` (sub_820DCE20) is called with stage 0x2B and allowoverride 1. Stages convert the values differently (Villa (t+1000)/2, Complex t), so the live values are written every frame anyway. | `PdHookTempAtmoEnv` 0x820DCE2C (to be renamed) |
| **Object shade colour** | FogCol (r9+6080..6092, RGBA floats), at `PdHookShadeAlpha` 0x822672C4: objects, characters, held guns and the first-person gun are blended toward the RGB by A, per draw. The game uses it for darkness, but it can blend toward a **light** colour too. | `PdTempAtmoObjects` (main.cpp), hook in perfect_dark_hooks.cpp |
| **Sky donor** | Any stage can take another's skybox (`PdMapSky` 0x8223AFC8), so the sky can match a lighting mood. The skybox list with what each looks like is in stage-files.md. | `PdMapSky` |

Plus a **gunfire signal**: `br_flash` (s16 at room+82) jumps to about 57 when a gun fires in
the room (more for an explosion) and falls by 8 a frame. Blackout reads it for the
player's room each frame, and thins the black fog and the objects' shade with it. That is a
working "gunfire lights the room" effect today, made only from fog. Open: whether other
players' shots raise `br_flash` on this PC as well as one's own (the Blackout hands-on would show it).

**Dead ends** (tried, no visible change on the vertex-coloured BG):

- Room brightness (r3 at 0x821519F0): darkens lit geometry only (the Villa cellar's rock).
- The room's `Lights1` colour (TEMP hook `PdHookTempAtmoTint` 0x82151AA0): no visible change.
- The rooms' colour floats (room+116/120/124, set by `lights_tick` sub_821529D8): no visible change.

So **coloured room lights through the N64 lights are out** until P4 (below) finds how a
switched-off room darkens the BG.

**Limits it found:** the fog covers the BG only. The sky needs a swap, and objects need the
shade colour, to match. Every look is three separate levers tuned by hand from
screenshots, and objects are blended toward a colour, not lit. A pass in the renderer
covers the BG, objects and the sky alike. That is the strongest argument for the renderer
side (B1-B4).

On our side, the renderer (Plume, `src/pd_native_gpu.cpp`) is ours: every draw, the scene
target, its depth, the copies and the final output pass go through code we can change. That
is where the biggest visual gains can come from, and also where the risk sits.

## Easy wins

Each is small, local to one PC (nothing goes over the network), and off or at the
original look by default.

| # | What | How | Cost | Value |
|---|---|---|---|---|
| E1 | **Brightness / gamma / shadow lift** setting | The output pass (`kOutputShader`) already applies the game's gamma ramp, then Vivid Colours / Black Level. Add an exposure and a gamma (or a "lift shadows" curve) in the same pass. | small (D3D12 + the Vulkan copy in `pd_native_vk_out.cpp`) | PD is dark; on PC monitors it often looks muddy |
| E2 | **Readable characters in dark rooms** | `pd_dark_room_object_visibility` already caps how dark the shade colour makes objects and characters in a switched-off room. The same cap could apply (gently) in every room, so players never go near-black against a lit wall. The atmospheres' shade hook (FogCol) is the same place. | small | gameplay readability |
| E3 | **Subtle haze on every stage** | The atmospheres' live fog (0x825C1180) with a far start and a sky-matched colour, on stages with no fog: an aerial-perspective depth cue. It is Fog On at 10-20%, already built on `arena-refresh`. | tiny once `arena-refresh` is merged | depth, mood |
| E7 | **Gunfire flash in every room** (not only Blackout) | Blackout's trick turned around: while `br_flash` of the player's room is up, blend the BG a little toward a warm bright fog colour (low start, short), and the objects' shade colour toward warm white. Its only input is the room's flash on each PC, so no network message is needed. | small (the code exists in `PdAtmoTick` / `PdTempAtmoObjects`) | firefights feel lit; to check: a blend toward a colour can look like a flash of fog, not light |
| E8 | **Stage "moods" without new presets** | The atmosphere's Tint table (fog colour + start/end, shade colour, sky) is a per-stage colour grade. A gentle one per vanilla stage (warmer Villa, colder Area 51) is a table of numbers. | small | variety; easy to overdo |
| E4 | **Bigger, brighter light glows** | Find the glare sprite's size and alpha in sub_8224EBE0 / sub_8223A220 and scale them. | small RE + a hook | lamps read as light sources |
| E5 | **Shinier guns and props** | Raise the per-sub-mesh reflection strength byte (XBLA mesh word) when the model loads. | small RE | polish; easy to overdo |
| E6 | **Better baked light on our custom maps** | `tools/maps/pdmap/build.py` already bakes point lights + ambient into vertex colours. Add shadows (a ray test against the map's own faces), ambient occlusion at corners, and a sun. Offline Python, nothing changes in the game. | small-medium | big, at zero runtime risk |

## Bigger projects

| # | What | How | Cost | Main risk |
|---|---|---|---|---|
| B1 | **Screen-space ambient occlusion** | A pass of ours over the scene, before the game's copy, reading the depth. The TEMP_LIGHT probe's mode 3 is a crude first version. A good one: a half-resolution SSAO with normals rebuilt from the depth, plus a blur. | medium | halos, the HUD (see the probe), cost at Render Scale 2 + 4x MSAA |
| B2 | **Gunfire and explosions that light the room** | The flashes exist (`br_flash`) but through the N64 lights they reach lit geometry only. E7 fakes it with fog; the real one is a screen-space light, driven by the same `br_flash` (when and how bright): for each shot or explosion this frame, add light to the pixels near it in 3D (position rebuilt from depth + the camera matrices, world->camera at player+5992). Probe mode 4 is the flat "light at the camera" version. | medium-large | needs the camera's projection (near plane, FOV) per frame; the HUD; flashes from other players need their positions (the game has them: shots, explosions) |
| B3 | **Bloom** | Bright pixels (lamps, glows, muzzle flashes, the sky's sun) blurred and added back. Needs a copy of the colour, a downsampled blur chain and a final add, before the HUD. | medium | an 8-bit scene has little range: bloom on everything near white (walls in bright rooms) |
| B4 | **Colour grading per stage** | A 3D LUT (or a few curves) in the output pass, chosen per stage or per atmosphere. | small-medium | applies to the HUD too unless done before the copy |
| B5 | **Re-baking the vanilla stages** | `tools/maps/pdmap/bg.py` reads vanilla bg files. Multiply each vertex's colour by an offline AO / contact shadow term and write the file back through the file override (as custom maps do). | medium-large | the N64's vertices are sparse (AO comes out blobby); 64 colours per colour load; every stage is a big file to test |
| B6 | **Per-pixel lighting on characters and guns** | Their lighting is per vertex (N64 style) inside the translated shaders. `patch_hlsl` in `pd_native_shaders.cpp` can rewrite a shader by its hash, so the lit shaders could be moved to per-pixel lighting, a rim light, or a specular term. | large | needs the shaders read first (probe P2); every shader change re-translates the cache on every PC (a first-run hitch for friends) |
| B7 | **HDR scene** | Scene target in R16G16B16A16_FLOAT, tone-mapped in the output pass. Gives bloom and flashes real range. | large | the scene format is used for every copy, view and the shared output; the game's own shaders clamp anyway |
| B8 | **Real shadows / global illumination / ray tracing** | Would need the world as a scene (meshes, lights, materials). We only see a stream of draws; replaying them from a light's view is possible in principle but the cost and the fragility are out of proportion. | very large | not recommended |

## Risks (for all of the above)

- **The HUD.** The game draws the HUD after its copy of the scene, as far as the frame's
  structure shows (the copy, then the game's post pass into its own target, then the HUD).
  Not confirmed: probe mode 1 answers it. If the HUD is in the scene at that point, any
  effect there would darken or blur the crosshair and the text, and we would need to find
  the first HUD draw instead.
- **Fairness online.** Everything here is drawn on one PC only. A player who brightens
  their picture, or who has a gunfire light the others don't, sees more in dark rooms. The
  Blackout atmosphere and the dark zones depend on darkness. Effects that change visibility
  should be host settings (like the `[host]` rows of the mod menu) or leave dark rooms dark.
- **The atmospheres.** Night and Blackout are dark on purpose, made from fog, the shade
  colour and a sky. A brightness curve (E1), a gunfire light (E7, B2) or AO would fight
  them. Lighting effects should read the match's atmosphere (`pd::atmo::g_look`) and step
  aside, or join in (Blackout's flash could become B2's light). The lighting work should
  start from `dev` after `arena-refresh` is merged, so it can use both.
- **Menus, cut-scenes and special views.** The pass would run on every frame that copies a
  full-size scene: the Perfect Menu's blurred background, night vision, IR, the Farsight,
  the thermal view of the Longshot. A real effect needs "in a match, normal view" checks.
- **Depth.** Reversed, with an unknown near plane; the sky and the cleared pixels are 0;
  glass, water and smoke may or may not write depth. Screen-space effects must ignore the
  sky and handle transparent things.
- **Cost.** At Render Scale 2 with 4x MSAA the scene is 2560 x 1440 with 4 samples a pixel.
  A full-resolution pass with a dozen depth reads is fine on a desktop GPU; friends'
  laptops are the limit. A real SSAO or bloom runs at half resolution.
- **Two APIs.** Plume runs on D3D12 and Vulkan; every pass must work on both (the probe's
  shader compiles for both). Vulkan is untested with any mod. The Classic renderer
  (`gpu_native = false`) gets none of it.
- **The shader cache.** Changing the game's own shaders (B6) means a new cache version:
  every PC translates every shader again on its first run.
- **8-bit colour.** Bloom and bright flashes clip at white until the scene is HDR (B7).
- **Netplay.** No new network messages are needed: the light state (shot-out lights,
  switches) is already the game's own, and the effects are cosmetic. A setting that must
  match (fairness) goes in the host's settings blob as the other host settings do.

## Probe results (2026-12-21, scenario `light-probe`, D3D12, 1280x720, 4x MSAA)

**The frame, as traced (`gpu_native_trace_frame`, Felicity):**

| Draws | What | Depth |
|---|---|---|
| 0 | a full-screen quad of last frame's copy (40037E90) | off |
| 1-7 | the sky | off |
| 8-29 | the world: rooms, props, characters | tested, written (GREATER_EQUAL, reversed) |
| 30-32 | glows and sprites | tested, not written |
| 33 | **a full-screen quad that clears the depth**: written with ALWAYS, colour mask 0 | ALWAYS, written |
| 34-37 | the first-person gun | tested, written |
| 38-58 | the HUD (radar, name tags, crosshair, ammo) | off |
| then | the game's copy (resolve to 40037E90), its post pass into 40037F60, the swap | |

- **The HUD is drawn before the game's copy.** At the copy, the red tint covered the
  HUD too, and the depth read 0 everywhere, because draw 33 had already cleared it for
  the gun. The pass was therefore moved to **just before the depth-clearing quad**
  (`gpu_native_probe_light_at 1`, the default). It finds the quad by its state: depth
  written, compare ALWAYS, colour mask 0. If a frame has none, the pass runs before the
  first draw without depth after the world.
- **At that point** the world's depth is complete and readable (MSAA, sample 0; reversed:
  near is high, the sky and cleared pixels are 0). The gun and the HUD are drawn after the
  pass, so they are left alone. The pause menu's own drawing is also clean (the world
  behind it is affected).
- **Special views:** the Longshot's scope is the world zoomed, so the pass applies to it,
  which is fine for AO. The Farsight's X-ray view showed no tint. The thermal view
  (the Longshot's second function) wasn't tested.
- **Cost:** the probe's AO (12 depth reads a pixel, full resolution) took **0.17 ms** of
  GPU time (`gpu_native_profile_frame`, op "TEMP_LIGHT pass"), with a whole frame at
  1.7-2.5 ms.
- **The camera:** the projection is in the vertex shader constants **c2-c5**:
  c2.x = 0.974 (x scale), c3.y = 1.732 (y scale: a 60 degree vertical FOV),
  c4.z = -1.003 and c5.z = -3.0045. That gives a **near plane of about 3 and a far plane
  of about 1000** (view units; c6-c8 show a world-to-view scale of 0.1). The view
  distance of a pixel is near / depth for the reversed depth (the viewport is
  MinZ 1, MaxZ 0). Step 4 can use world-sized radii.
- **AO look (crude probe):** at strength 2 it darkens the corners and the edges of the
  panels and outlines a character slightly against the wall behind. It's subtle and
  without obvious halos in Felicity's corridors.
- **P2 (the game's HLSL)** wasn't run: nothing in the plan depends on it (per-pixel
  lighting, B6, is parked).

## The probe

### P1: TEMP_LIGHT, a pass of our own over the 3D scene (`src/pd_native_gpu.cpp`)

(Removed in the lighting cleanup, 2026-12-22. The code is in `tools/debug-bank/lighting.cpp`
and the scenario in `tools/debug-bank/lighting-scenarios/light-probe`. The AO pass grew out
of it and runs at the same point, `ao_before_draw`.)

`probe_light_pass` draws one full-screen triangle into the scene target just before the
game's first full-size copy of it each frame (`native_resolve_copy`). The scene's depth is
taken off the target for that pass and read as a texture; the pass only blends onto the
picture, so it needs no copy of the colour. Off by default.

| Setting | |
|---|---|
| `gpu_native_probe_light` | 0 off, 1 red tint, 2 depth view, 3 ambient occlusion, 4 a light at the camera |
| `gpu_native_probe_light_strength` | 0-4, default 1 |

What each mode answers:

1. **Red tint**: is the HUD drawn before or after the copy? A red picture under a normal
   HUD = the copy point is right for effects on the 3D world only.
2. **Depth**: can the depth be read at that point (the scene is 4x MSAA), and is it as
   expected (near is white, the sky black)?
3. **AO**: what a crude depth-only ambient occlusion looks like on PD's geometry (corners,
   characters against walls), and what it costs.
4. **Light**: what a fake light at the camera looks like (the start of B2): near surfaces
   at the centre of the view brighten, warm.

The C++ compiles; the shader was checked offline with the game's own `dxcompiler.dll`
(vertex and pixel shader, with and without MSAA, DXIL and SPIR-V). The log says
`TEMP_LIGHT probe mode N before the copy to <dest>: frame F, after draw D` every 600
passes.

Scenario: `tools/test-scripts/light-probe/` (2 copies, Felicity): the host stands 400
units from the client and screenshots each mode, then a wall close up.

```
"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario light-probe
```

### P2: read the game's shaders (no new code)

Set `gpu_native_keep_hlsl = true` and delete the shader cache folder (`native_shaders\v6`,
beside the exe) for one run: every shader is translated again and its HLSL kept beside
the DXIL. The cache on this PC holds about 70 shaders (all the game has drawn here), so
they can all be read. What to learn:
whether characters, guns and lit BG are lit per vertex (expected) or per pixel, how the
env maps and the reflection strength are applied, and what the game's post pass does.
That decides B6.

### P3: the frame's structure (no new code)

`gpu_native_trace_frame = <a frame number in a match>` logs every draw, clear, target
change and copy of that frame: where the scene copy falls, how many draws come after it
(the HUD), and which shader is the game's post pass.

### P4: the BG darkening path (RE, later)

Find what a switched-off room changes in the BG's colours (the N64's `lights_tick` and its
room colour recomputation). If the vertex colours are rewritten per room, coloured rooms
and a real gunfire light on the BG could be done on the CPU, with no renderer work.

## Suggested order

1. Run P1-P3 together (one session, scripted).
2. Easy wins that need no answer from the probe: E1 (brightness curve), E6 (better bake on
   custom maps). Once `arena-refresh` is in `dev`: E3 (haze), E7 (gunfire flash), E2
   (readable characters) and E8 (moods), all on the atmospheres' levers. E7 can be tried
   first with the TEMP_ATMO cvars (`pd_temp_atmo_live`, `pd_temp_atmo_obj`) for the look,
   before any new code.
3. If mode 1 shows the copy is before the HUD: B1 (SSAO, half resolution + blur), then B2
   (gunfire light) on the same pass.
4. B3/B4 (bloom, grading) if wanted after seeing B1 and B2.
5. B5 and B6 only after P2 and P4, if the look is still not there.
