# Custom maps: feasibility and plan

Status (2026-12-01): approved, in development on branch `custom-maps`.

## Context
You want new multiplayer maps for online play: their layouts designed by me (Claude), built from existing PD textures and props, with interesting mechanics. This replaces the authoring part of `docs/plans/stage-editor.md` (2026-11-21), which assumed you would draw maps in TrenchBroom. Now I write each map as a Python **map script**, and a Python exporter turns it into PD stage files.

Your choices (2026-11-30):
- **Mechanics:** the engine's own (lifts, deadly pits, laser doors, breakable glass, doors, lighting, fog) plus new ones: jump pads, teleporters, gravity and speed zones.
- **Spoilers:** no restrictions. Previews and layouts are shown freely.
- **Scope:** a pilot map plus one finished map.
- **Bots:** required on every map from the start.

## Design guidelines from the maps you like and dislike
- **Liked:** Area 52, Complex, Felicity, Fortress, Temple, Villa, Warehouse, G5 Building, Grid.
- **Disliked:** Base, Sewers, Car Park, Ruins, Pipes.
- **OK:** Ravine, Skedar.

What I read from this (step 0 checks it with measurements):

| The liked maps... | The disliked maps... |
|---|---|
| are **compact**; you meet people often | are big or sprawling (Car Park, Base, Ruins), with long empty walks |
| are built on **loops**, with 2–3 ways out of every area | are mazes with dead ends and samey corridors (Pipes, Sewers, Base) |
| have **distinct areas** you can name (Temple's centre, Felicity's courtyard, Complex's pillar room) | look the same everywhere, so you lose your bearings (Pipes, Car Park) |
| are **well lit and readable** | are dark or murky (Sewers, Ruins, Pipes) |
| have **height that matters**, with stairs, lifts, balconies and glass (Grid, Fortress, G5, Felicity) | have height that is a chore: repetitive ramps (Car Park) or cliffs that kill (Ruins) |
| mix open and tight spaces: an open hub plus close-quarters routes | have one kind of space throughout |

**Rules for my maps:**
- **Size** close to Complex or Felicity, not Car Park.
- **No dead ends:** every room has at least 2 exits, except a deliberate power-weapon nook.
- **A landmark per area:** its own texture theme, light colour or shape.
- **Bright by default.** Dark rooms only as a small, deliberate accent.
- **2–3 levels**, each joined by at least 2 routes.
- **Deadly pits used sparingly** and clearly marked, never along a normal route.
- **Mechanics serve the routes** (shortcuts, flanking) and are not puzzles.

**Measured, not guessed:** in step 0 the exporter's readers compute metrics from the vanilla files, for the liked maps and the disliked ones:
- walkable floor area
- rooms, and exits per room
- dead ends
- the waypoint path length between spawns (a stand-in for time to contact)
- height levels
- light levels

These give **target ranges**. The exporter's check report compares every new map against them, and warns when a map drifts towards the disliked maps' numbers.

## Verdict: feasible, high effort; the exporter is the core
The research (N64 decomp plus our code) supports it:
- **The formats are fully documented** in the decomp: the bg file (rooms, portals, GBI display lists with the 0xC0 texture command, vertex and colour tables, lights), tiles, pads and setup. The decomp even has Python builders for tiles and pads (`F:\Workspace\git\perfect_dark\tools\assetmgr\mktiles`, `mkpads`) to learn from.
- **Room blocks and bg sections can be stored uncompressed.** Tiles, pads and setup must be rzip (`11 73` + 3-byte size + raw DEFLATE), which Python's `zlib` makes.
- **Serving files already works.** `src/pd_file_override.h` (`file_XXXX.bin` in the override/modpack folder, size table patch, serve hook, fingerprint sent to joined PCs) serves a test slot's file ids with no new hooks.
- **Textures decode offline already.** `tools/models/pdunpack` and `textures.py` turn `Textures.raw` into PNGs by texture number. `pdunpack pack` extracts vanilla bg, tiles, pads and setup as reference files.
- **Already built by the solo-stages mod:** the Arena menu groups (`PdArenaListHandler`, `src/perfect_dark_app.h`), the setup builder (`PdSoloStageSetup` in `src/main.cpp`; `SetupWriter`, `CopySoloProps`, `ChooseSpawns`, `ChooseWeaponSpawns` in `src/pd_stages.h`), `StageLayout` (`src/pd_stage_layouts.h`) and the STGE fingerprint.
- **Teleporting already works:** `TestTeleport()` in `src/main.cpp` (rooms, ground, prop re-register), as used by Chronos's rewind.
- **There is a per-frame player hook:** `PdTestPlayerTick` (0x820F29A4).
- **Speed zones:** the haste clock in `src/pd_slow.h` gives speed changes.

### Main risks (settled early)
1. **XBLA's bg may differ from N64.** XBLA swapped gun models for remastered meshes; rooms might do the same. Step 0 checks this on the dumped vanilla files.
2. **4J's GBI interpreter** may not accept display lists we build ourselves. To avoid this, copy the exact combiner and render-mode commands from vanilla rooms.
3. **Jump pads and low gravity** need the fall-speed variable in bondwalk, which isn't found yet. The N64 code is `bondwalk.c:953-1043`, with gravity 0.2778 per frame². PD has no jumping, so the pad sets an upward fall speed.
4. **Bots** pathfind over waypoints only. Mechanics have to be in the waypoint graph as one-way links, and the mechanic code has to act on bot chrs (on the host) as well as on players.
5. **XBLA limits** on rooms, room memory and gfx memory are unknown. The pilot measures them.

## Design

**Map scripts** (`tools/maps/maps/<name>.py`): I write each map as Python using a small library (`tools/maps/pdmap/`):
- **Geometry:** `box`, `ramp`, `stairs`, `pillar`, `hole`, all axis-aligned, plus `room(...)` with its bounds.
- **Surfaces:** `texture=<number>`, per face if needed.
- **Lighting:** `light(pos, colour, radius)`, room ambient, `fog`/`sky`.
- **Entities:** `spawn`, `weapon_spot`, `ammo_spot`, `door`, `laser_door`, `glass`, `lift(stops)`, `pit` (DIE floor), `jump_pad(target)`, `teleporter(dest)`, `zone(kind, box)`.

**The exporter** (`tools/maps/export.py <map>`) writes:
- **bg:** per room, it triangulates the brushes (removing hidden faces), bakes vertex colours from the lights, and emits 16-vertex `G_VTX` batches, `G_COL`, `G_TRI4`, 0xC0 texture commands and up to 49 display lists. It also writes portals (on room box faces), section 3 (bboxes, sizes, light counts) and the texture preload list.
- **tiles:** floors as convex XZ polygons (FLOOR1, with floortype for the footstep sounds), walls (WALL|BLOCK_SIGHT|BLOCK_SHOOT), STEP on stairs, SLOPE on steep ramps, DIE in pits.
- **pads:** spawn, weapon, door, lift and mechanic pads, plus **auto waypoints**. It samples the walkable floor, links points that see each other within step height, and groups them by room. Lift stops and mechanics get one-way links.
- **setup:** objects in solo-setup form (doors, lifts, glass), which the existing runtime builder copies with `CopySoloProps`.
- **`map.json`:** spawns, weapon spots and mechanic records (kind, pad or box, target, strength).
- **Checks and previews:**
  - checks: leaks, collision gaps, unreachable spawns, waypoint islands, triangles and batches per room, room memory size; also the design metrics against the targets (size, dead ends, exits per room, path length between spawns, light levels)
  - previews: a **top-down PNG per floor** and an **OBJ/glTF** of the whole map, which I look at myself and you can open in Blender.
- **Output:** `file_XXXX.bin` for the slot's bg, tiles, pads and setup file ids, into the override folder (in a release, the modpack).

**Game side** (`src/pd_custom_maps.h` plus small hooks):
- **Slots:** each map takes a free test slot in `g_Stages` (0x18, 0x1A, 0x23, 0x3A, 0x48–0x4C; the file ids are checked in step 0).
- **Menu:** a "Custom" group in the Arena list, with names from `map.json`.
- **Setup:** the slot is treated like a solo stage, so `PdSoloStageSetup` builds the MP setup, with spawns and weapons from `map.json` through `StageLayout`.
- **Online:** the GUNM override fingerprint and the STGE setup fingerprint already warn about mismatched files.
- **Fog and sky:** a hook on the env choice for the slot's stage number, with values from `map.json`.

**Mechanics** (`src/pd_map_mechanics.h`, called from the per-frame tick):

| Mechanic | Who runs it | How |
|---|---|---|
| Teleporter | each PC, for its local player; the host for bots | `TestTeleport`, with a short cooldown |
| Jump pad | each PC, for its local player; the host for bots | upward fall speed plus a horizontal velocity, computed to land on the target |
| Gravity zone | each PC, for its local player; the host for bots | scale the gravity term |
| Speed zone | each PC, for its local player; the host for bots | haste clock factor, as in pd_slow |

Positions already sync, because each PC owns its player and the host owns the bots.

## Branch and working copy
The weapon fixes and the custom weapon behaviour are merged into `dev`, so nothing blocks the start.

**Creating the branch** (first action after approval, in this working copy):
1. `git status` must be clean. If something unexpected is left over, I stop and ask you.
2. `git fetch origin`, then `git switch dev` and `git pull --ff-only`.
3. `git switch -c custom-maps`, then `git push -u origin custom-maps`. That pushes to the fork only, never the upstream.

When development ends, the PR goes from `custom-maps` to `dev`:
`gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`

## Testing policy for this mod (your instruction, 2026-11-30)
- **I run the test copies myself, without asking first**, start and close them, and read logs and screenshots.
  - Copies are closed only with `Stop-Process -Name perfect_dark -Force`.
  - This overrides, for this mod, the CLAUDE.md rule "asks me each time"; I'll record it in CLAUDE.md and the memory.
- **Steps 1–6 are checked by my scripted tests** (scenario `tools/test-scripts/custom-map/`). I commit each step once its scripted test passes.
- **Your hands-on tests all come at the end** (step 7b), before cleanup and the PR. Anything that needs eyes or feel waits for that round, where you test the pilot and the finished map together:
  - visual quality
  - how the jump pads, gravity and speed feel
  - whether the map is fun
- **Scripted tests can check:**
  - the stage loads on host and client, with the same fingerprints
  - screenshots from set points (`tp` + `shot`)
  - collision, by walking scripted routes and comparing `pos` with the expected positions, and falls through the floor
  - mechanics: logged triggers and the positions before and after
  - bots: simulants' positions over time and rooms visited, from a TEMP log
  - no crashes or errors in the logs

## Steps (each committed once my scripted test passes; branch from `dev`, e.g. `custom-maps`)

**0. Reference and research** (offline, plus static RE)
- Extract the vanilla bg, tiles, pads and setup of all 16 arenas.
- `tools/maps/pdmap/` readers: parse them and check they match the N64 layout. Look for remastered-mesh references in rooms.
- `tools/maps/metrics.py` measures every arena; I write down the liked and disliked ranges and the target ranges in `docs/research/stage-files.md`.
- Round trip: read, write and compare bytes.
- Find the XBLA addresses of: the fall speed and gravity in bondwalk, the env (fog/sky) choice, the chr position setter for bots, and the test slots' file ids.
- No game test; I report the findings.

**1. Loader, proven with vanilla data**
- Felicity's re-written files are served into a test slot as the "Custom" arena.
- **Scripted test 1** (host + client, `-Scenario custom-map`): the map loads, plays and syncs; fingerprints pass; vanilla arenas and solo stages are unaffected.

**2. Exporter: hello room**
- One box room with 2 textures, baked lights, spawns and a weapon.
- **Scripted test 2** (1 copy): screenshots for textures and lighting; a scripted walk for collision; scripted shots at the walls for bullet impacts.

**3. Pilot map** (several rooms, portals, two floors, stairs and ramps)
- **Scripted test 3** (host + client): portal culling (screenshots plus the TEMP room log), scripted walks with no collision holes, the same fingerprints on both PCs, and limits measured.

**4. Bots:** auto waypoints and the waypoint checks.
- **Scripted test 4** (host + client + 4 simulants): the TEMP bot log shows the bots reaching every room, using the stairs, taking weapons and not getting stuck.

**5. Engine mechanics in the pilot:** lift, DIE pit, laser door, breakable glass, automatic door, dark and bright rooms, fog/sky.
- **Scripted test 5** (host + client + simulants): doors, lift and glass in the same state on both PCs (logs and screenshots), death in the pit, damage from the laser door, and bots riding the lift.

**6. New mechanics:** teleporter, jump pad, gravity zone, speed zone, for players and bots.
- **Scripted test 6** (host + client + simulants): each mechanic triggers (log), the landing spots are right, the other PC sees the same position, and bots use the teleporters and jump pads. How they feel is checked in 7b.

**7. The finished map.** I design it (concept, previews), build it, then we tune it.
- It follows the design guidelines and meets the metric targets.
- Concepts to pick from at that point, all compact and built on loops:
  - **"Reactor"** (Temple-like): a bright ring hall on two levels around a central core. The core platform is reached by jump pads or a lift, and has low gravity above it. A guarded pit edge is the only hazard.
  - **"Atrium"** (Felicity/G5-like): an open glass-roofed courtyard ringed by two floors of offices. Glass balconies can be broken. Teleporters link opposite corners, and a speed corridor runs around the back.
  - **"Hangar"** (Grid/Warehouse-like): a big hall with crates and catwalks on three heights, a lift and jump pads between the catwalks, and side rooms that each loop back to the hall.
- **Scripted test 7:** the same checks as steps 3–6, run on the new map.

**7b. Your hands-on round** (the only one; host + client + simulants, friends if you like)
- You play the pilot and the finished map.
- You check the visuals and how the mechanics feel, and whether the map is fun.
- I bring the build command, the player count, a checklist and the summary of changes.
- Fixes from it are tuned and re-tested by script, then handed back to you until you're happy.

**7c. The Atrium rework** (from your feedback on the first version, 2026-12-03). DONE: R1 50280e8, R2 d0ace01, R3 2b24ecb, R4 085ea3d; after your hands-on, the railing fix f560808.

What you asked for, and how:

| Feedback | Change |
|---|---|
| Walls and ceilings are paper-thin | Rooms get a gap between them: walls 40 units thick, a 40-unit slab between floors. Every opening becomes a short tunnel (sides, lintel, sill) owned by one room, with the portal at the far face, so doors and holes get real frames. |
| Ground-floor textures change in every room | One floor texture and two wall textures (a lower band and an upper part) for the whole ground floor. The upper floor keeps its look. |
| The fountain can't be reached and has a blue flicker | The fountain goes. The flicker was a texture patch drawn on the same plane as the surface under it; patches on floors are now cut into the floor (no overlap). |
| Too small | Two L-shaped outer tunnels round the office ring (north + east with the speed strip; south + west plain). Each has two tall sections with a LADDER up into the upper side room. Short corridors join the ground-floor rooms instead of direct doors. About 45 x 45 m and ~40 rooms (Felicity has 39). |
| Doors | Automatic sliding doors on one courtyard doorway per side; manual doors (press to open) at the tunnel entrances. |
| Boxes in the middle | Crates and stacks of varied sizes in the courtyard. |
| Flat, boxy walls | Pilasters along the courtyard and hall walls, beams under the ceilings, a cornice round the top of the courtyard; the thick-wall door frames help too. |
| Glass roof with a view | The courtyard is open to the sunset sky (8f39a02), under a lattice of roof girders. Flat breakable glass panes are a separate experiment (glass objects may not lie flat); the lattice is the fallback. |
| Bridges between upper rooms | Two bridges at upper-floor level, north-south and east-west, crossing over the courtyard centre. They pass through an opening in the middle of each balcony, with glass panes on both sides. Columns go down to the courtyard floor for cover. |

Steps (each committed when its scripted test passes):
- **R1 Toolkit:**
  - Thick openings (gap tunnels, vertical shafts through slabs).
  - Room bounding boxes from their faces.
  - Blocks drop faces flush with a room's boundary; hanging blocks (beams) get their bottom face.
  - Floor patches cut into the floor.
  - Wall bands (`wall_lower`).
  - Manual doors (`Map.door(..., slider=True, auto=False)`).
  - The pilot stays as it is (rooms that touch get no tunnel).
  - Test: the pilot's scenarios still pass.
- **R2 Ladders:** `Room.ladder(...)`: a ladder face with the vanilla tile flags (0x5E, as Warehouse's), plus a linked bottom and top waypoint, as vanilla does.
  - Test: a scripted climb (the player's height rises; they step out at the top), and bots climbing.
- **R3 The new Atrium:**
  - Layout, textures, doors, boxes, detail, bridges, tunnels, ladders, sky and mechanics.
  - Test: `custom-atrium` covers doors (automatic and manual), both stairs, all four ladders, walking across both bridges, the balcony glass drop, teleporters, the speed strip and the sky (screenshots).
  - Also `custom-atrium-bots` (bots use the bridges, ladders and doors; nobody stuck) and `metrics.py --map`.
- **R4 Glass roof experiment** (time-boxed): can glass objects lie flat? If yes, glass panes go in the lattice; if not, it stays open.
- Then your hands-on round with `atrium-handson`.

Risks: bots and manual doors (if they don't open them, the tunnel doors become automatic); ladder climbing needs the right tile flags and geometry (copied from Warehouse); a portal set back by the wall thickness must still match its room (to be checked in game).

**8. Cleanup and release**
- TEMP code goes to `tools/debug-bank/custom-maps.cpp`.
- `tools/Make-Release.ps1` includes the map files, and the MODS page gets a section.
- Docs: `docs/research/stage-files.md`, plus a note in `docs/plans/stage-editor.md` that this plan replaces it.
- PR to `dev`.

## Debug hooks planned (TEMP_MAPS)
- Served-file log: id, size, fingerprint.
- `bg_reset` result log: rooms, portals, sections, room allocation sizes.
- Where-am-I key: room, nearest pad and waypoint, using `MarkPad` / `pd_solo_mark_keys`.
- Mechanic log: trigger, who, from and to.
- Optional waypoint-link dump for bots that get stuck.

## Files
- **New:**
  - `tools/maps/pdmap/` (geometry, bg/tiles/pads/setup writers and readers, waypoints, light baking, previews)
  - `tools/maps/export.py`, `tools/maps/maps/*.py`
  - `src/pd_custom_maps.h`, `src/pd_map_mechanics.h`
  - `tools/test-scripts/custom-map/`
- **Changed:**
  - `src/main.cpp` (the setup path for custom slots, the per-frame mechanics call)
  - `src/perfect_dark_app.h` (the Custom group)
  - `src/pd_stages.h` (slot helpers)
  - `perfect_dark_config.toml` (gravity, env and bot hooks)
  - `src/perfect_dark_hooks.cpp`

## Verification
- **Build and run:** `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario custom-map` (3 copies with `-Monitors 2,3,3` where needed). Use `-ExtraArgs` with `pd_file_override` in dev builds.
- **Export:** `python -I tools\maps\export.py tools\maps\maps\<name>.py`, then read its check report and preview PNGs.
- **Scripted checks** (I run them without asking): `tp` to set points, `shot` screenshots, `pos`, logs.
- **Once the plan is approved:** I add the testing policy for this mod to CLAUDE.md and the memory, and mark `docs/plans/stage-editor.md` as replaced by this plan.
- **Every step:** check that a vanilla arena and a solo stage still load.
