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

On our side, the renderer (Plume, `src/pd_native_gpu.cpp`) is ours: every draw, the scene
target, its depth, the copies and the final output pass go through code we can change. That
is where the biggest visual gains can come from, and also where the risk sits.

## Easy wins

Each is small, local to one PC (nothing goes over the network), and off or at the
original look by default.

| # | What | How | Cost | Value |
|---|---|---|---|---|
| E1 | **Brightness / gamma / shadow lift** setting | The output pass (`kOutputShader`) already applies the game's gamma ramp, then Vivid Colours / Black Level. Add an exposure and a gamma (or a "lift shadows" curve) in the same pass. | small (D3D12 + the Vulkan copy in `pd_native_vk_out.cpp`) | PD is dark; on PC monitors it often looks muddy |
| E2 | **Readable characters in dark rooms** | `pd_dark_room_object_visibility` already caps how dark the shade colour makes objects and characters in a switched-off room. The same cap could apply (gently) in every room, so players never go near-black against a lit wall. | small | gameplay readability |
| E3 | **Subtle haze on every stage** | The atmospheres' live fog (0x825C1180), with a far start, on stages with no fog: an aerial-perspective depth cue. | small (the code exists on `arena-refresh`) | depth, mood |
| E4 | **Bigger, brighter light glows** | Find the glare sprite's size and alpha in sub_8224EBE0 / sub_8223A220 and scale them. | small RE + a hook | lamps read as light sources |
| E5 | **Shinier guns and props** | Raise the per-sub-mesh reflection strength byte (XBLA mesh word) when the model loads. | small RE | polish; easy to overdo |
| E6 | **Better baked light on our custom maps** | `tools/maps/pdmap/build.py` already bakes point lights + ambient into vertex colours. Add shadows (a ray test against the map's own faces), ambient occlusion at corners, and a sun. Offline Python, nothing changes in the game. | small-medium | big, at zero runtime risk |

## Bigger projects

| # | What | How | Cost | Main risk |
|---|---|---|---|---|
| B1 | **Screen-space ambient occlusion** | A pass of ours over the scene, before the game's copy, reading the depth. The TEMP_LIGHT probe's mode 3 is a crude first version. A good one: a half-resolution SSAO with normals rebuilt from the depth, plus a blur. | medium | halos, the HUD (see the probe), cost at Render Scale 2 + 4x MSAA |
| B2 | **Gunfire and explosions that light the room** | The flashes exist (`br_flash`) but only reach lit geometry. A screen-space light: for each shot or explosion this frame, add light to the pixels near it in 3D (position rebuilt from depth + the camera matrices, world->camera at player+5992). Probe mode 4 is the flat "light at the camera" version. | medium-large | needs the camera's projection (near plane, FOV) per frame; the HUD; flashes from other players need their positions (the game has them: shots, explosions) |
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

## The probe (code only, not run yet)

### P1: TEMP_LIGHT, a pass of our own over the 3D scene (`src/pd_native_gpu.cpp`)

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
   custom maps), E3 (haze), E2 (readable characters).
3. If mode 1 shows the copy is before the HUD: B1 (SSAO, half resolution + blur), then B2
   (gunfire light) on the same pass.
4. B3/B4 (bloom, grading) if wanted after seeing B1 and B2.
5. B5 and B6 only after P2 and P4, if the look is still not there.
