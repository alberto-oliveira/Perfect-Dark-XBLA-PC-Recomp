# Tower: a custom map of stacked arenas over an abyss

## Context
You drew a tower of three halls stacked on top of each other, each smaller than the one below, with open arenas on their roofs, glass rings around them and towers at the sides. Its look comes from the Skedar and Ruins arenas. After two Blender rounds the design is the v3 mockup, `tools/maps/mockups/tower/make_tower_v3_blend.py` (`tower_v3.blend` / `.obj`, branch `tower`, worktree `F:\Workspace\git\pd-wt`).

Your choices (2026-12-14 / 15):
- **Look:** walls and doors in the Skedar and Ruins styles.
  - The sky is the Skedar arena's: `sunny`, the same skybox as stage 0x32.
- **Four towers:**
  - W and S are ladder towers.
  - E and N are lift towers.
- **Rings:**
  - Ring 1 (level 12) is a square that touches the towers.
  - Rings 2 and 3 (levels 24 and 35) are diamonds turned 45 degrees. Their corners land on stone balconies by doors in the towers' sides.
- **Ring pieces:** each ring has 8 pieces. A hand-picked scatter of them is stone or bulletproof glass, and the rest is breakable glass.
- **Windows:** breakable windows in Halls 1 and 3. Hall 2's walls are all bulletproof glass.
- **Testing:** the aim sensitivity rules.
  - I build, run copies and scenarios without asking, close them with `Stop-Process -Name perfect_dark -Force`, and commit each step once its scripted test passes.
  - Your hands-on tests come at the end, before cleanup and the PR.
  - The `pd` clone shares the copies' addresses: no `perfect_dark` may be running before a run.

## Layout
Coordinates are as in the map scripts: 1 unit = 1 cm, +x = east, +z = north, y up. Blender's +Y is the game's +z, and Blender's height is y.

| Floor y | Central room | Half width | Around it |
|---|---|---|---|
| 0 | the abyss (deadly floor) | | tower bases, pillars |
| 1200 | Hall 1 (Ruins) | 1600 | ring 1 (square, 2000..2240 out), bridges |
| 1800 | Arena 1 (Hall 1's roof) | 1600 | open edge |
| 2400 | Hall 2 (bulletproof glass walls) | 1200 | ring 2 (diamond), bridges |
| 3000 | Arena 2 | 1200 | open edge |
| 3500 | Hall 3 (Skedar) | 800 | ring 3 (diamond), bridges |
| 4100 | the Crown (open to the sky) | 800 | crystal above, elevator hut |
| 4600 | tower tops (perches) | | |

The four rock pillars stand at (±700, ±700) from the abyss to the Crown.

## How it is built (`tools/maps/maps/tower.py`)

**Rooms (31):**
- **The 6 central rooms**, stacked and touching each other (no slab gaps).
  - Arena 1 and Arena 2 have a ceiling texture: what stays of it after the openings to the air above is the underside of the hall above.
  - The Crown has no ceiling.
- **The abyss:** one room (±3200, y 0..1200) with a deadly floor. Its ceiling, under Hall 1, is Hall 1's underside.
- **The outside air:** for each of the 6 levels, the ring of space between the central room and the map's edge (±3200), made of 4 boxes.
  - The N and S boxes run the full width, and the E and W boxes fit between them.
  - Their inner wall is the hall's facade, 40 out (the wall's thickness) at the hall levels, or touching at the open arena levels.
  - Their outer sides are open (invisible barriers far out at ±3200).
  - The top level has no ceiling.
- **Openings:** every pair of touching air rooms, and every arena or Crown edge, is joined over the whole face they share, by a helper (`join_open`). Nothing walls off a fall: you walk off an edge and drop to the ring below or to the abyss.

**Solids across rooms:**
- A helper `place_block(lo, hi, ...)` puts a block into whichever air rooms it crosses, cut at their boundaries. The cut faces are not drawn: a new `skip=` on `Room.block`.
- `place_slab(polygon, y, thick, ...)` does the same for a flat slab of any convex outline (the diamonds' stone pieces).
  - It clips the outline to each room's box.
  - Its top is floor, its sides are walls, its bottom is drawn only.
  - It needs a new `Room.slab` solid.

**Towers:**
- They are hollow, built from blocks inside the air rooms, like Spires' chasm towers:
  - 4 x 4 m, walls 40 thick
  - a doorway towards the middle at every level it serves
  - side doorways onto the balconies at 2400 and 3500 (and the E tower's south side at 1200)
- **Ladder towers (W, S):**
  - A floor at each level and a hatch at the back.
  - The ladder sits on a post under the hatch's inner edge, facing the back wall, as on Spires' roof ladders. The climber steps forward off the top, and the bots can climb it.
  - A parapet guards the top hatch.
- **Lift towers (E, N):** a shaft with a platform lift stopping at 1200, 2400, 3500 and 4600.
  - The lift needs a new `Map.lift_at`: a lift with no rooms to cut holes through, because the shaft is all air.
  - The bots wait for it on the bridge at each door and on the perch at the top.

**Rings:**
- **Breakable glass:** Grid's glass floor (`Map.glass_pane`).
- **Diamond glass panes:** the same object turned 45 degrees (new: `Map.glass_pane(..., angle=)`; the pad's up vector turned about y).
- **Stone pieces:** blocks (ring 1) or `place_slab` (the diamonds).
- **Bulletproof pieces and Hall 2's walls:** step 1 showed that glass made unbreakable with OBJFLAG_INVINCIBLE loses its collision when shot, so the steel fallback applies:
  - the "bulletproof" ring pieces are steel grating (a solid slab, like the stone pieces with a metal texture);
  - Hall 2's walls are a waist-high steel band with breakable glass above it.

**Bot paths on diagonal floors:**
- Waypoints on a floor that isn't axis-aligned are sampled along the face's own axes and kept 70 from its edges. Now they use the bounding box, which would miss a thin diagonal strip.
- The diagonal glass panes join the bots' floors as polygons.
- Axis-aligned faces keep today's sampling, so the Atrium and Spires export unchanged.

**The elevator:**
- Grid's elevator from Hall 1 up through Arena 1, Hall 2, Arena 2 and Hall 3 to the Crown.
- It stops at 4 rooms (the engine's limit); the shaft is closed where it passes the arenas.
- It needs a new `Map.elevator(..., through=)`: rooms the shaft passes with no doors.

**Mechanics:**
- **Stairs:**
  - Hall 1 → Arena 1 along the north wall's west half.
  - Hall 2 → Arena 2 along the south wall's west half.
- **Ladder:** Hall 3 → the Crown, on a post, beside the north door.
- **Teleporters:**
  - T1: Hall 1's north-west corner → Arena 2, north side.
  - T2: Hall 2's east side → the Crown.
- **Jump pads:** on the E tower's south balconies (1200, 2400, 3500), each throwing you up to the level above: Arena 1, Arena 2, the Crown.
- **Crystal:** a floating Skedar crystal over the Crown: stacked blocks that don't collide, lit violet.

**Spawns and weapons:**
- 13 spawns, as in v3.
- 16 weapon spots (the engine's limit; v3 had 18, and the N and S tower tops lose theirs).
- Spots 4, 5, 10 and 11 hold the strong weapons (slots 5 and 6), so they go out on the rings and the towers.

**Textures:**

| Where | Textures |
|---|---|
| Hall 1, towers (Ruins) | sandstone walls (0x2E7/0x2E9), stone-brick floors (0xA5), dark carved metal bands (0x2EF), carved grey ceilings (0x28A) |
| Arenas, Hall 3, Crown (Skedar) | carved sand floors (0x28E/0x290/0x28F), dark carved walls (0x28D/0x28B) |
| Rock pillars | Ruins' rock (0x28C) |

These are picked from the contact sheets and checked on screenshots in step 6.

**Slot:** `custom_maps/tower`:
- Tower takes Arena row 29 and stage 0x3F.
- The Sniper Range (`zz_range`) moves to row 30 and stage 0x40, so `snipe-handson` is updated.

## Steps
Each step ends with an export (`report.txt` free of new warnings) and a scripted run. I commit it when the run passes.

1. **Probe: the new pieces, on a small test map** (`zz_tower_probe`, a script in `tools/debug-bank/`; its folder isn't shipped). Scenario `tower-probe` (2 copies):
   - **a.** A glass floor pane turned 45 degrees between two rooms: stand on it, walk its length (by `pos`), shoot it out from beside it (the player falls).
   - **b.** Unbreakable glass: a floor pane and a window with OBJFLAG_INVINCIBLE.
     - Shot with the Falcon and the Dragon's grenade, they stay; logged with `pos`/screenshots.
     - Does a shot pass through or stop? (screenshot of the impact)
     - The other copy sees it unbroken.
   - **c.** A diagonal stone slab cut across two rooms: walk on it, walk into its sides (a wall), no flicker at the cut.
   - **d.** The elevator through two doorless rooms between stops, and a 4-stop lift in one tall room.
   - **e.** Bots (2 MeatSims) cross the diagonal glass and the slab (`bots` positions over time).

   **Go/no-go:**
   - If a turned glass pane doesn't work (wrong place or size, can't stand on it), I stop and report. The fallback is diamonds made of stone slabs only.
   - If (b) fails, the steel fallback above applies, and I tell you.

   **Results (2026-12-15/16, scenarios `tower-probe`, `tower-probe-b` .. `-e`): GO.**
   - a: PASS. The turned pane is walkable end to end (y stays at the ledges'), drawn from both rooms, and shot out the player falls.
   - b: FAIL. OBJFLAG_INVINCIBLE glass keeps its look but loses its collision when shot: a player on the floor pane falls through, and a player walks through the upright pane after 8 shots. The steel fallback applies.
   - c: PASS. The slab is walkable across the cut, with no flicker (its 0x28E top looks streaky: step 6).
   - d: PASS. The elevator passes the doorless room. The 4-stop doorless lift runs bottom to top without pausing at the middle stops (as Spires' outside lift): players step off at a doorway as it passes.
   - e: PASS. A MeatSim crossed the turned glass end to end. Bots fell off the probe slab's ends, which hang 115 off the ledges: the Tower's slabs touch their balconies.
2. **The shell:**
   - the abyss, the central rooms, the air rooms and their openings
   - the halls' walls, doors, windows and Hall 2's glass walls
   - the pillars, the stairs and hatches, the sky
   - Scenario `custom-tower` (2 copies): screenshots from every level inside and out, a walk off the Arena 1 edge onto ring 1's level, a fall into the abyss.
3. **The towers:** both kinds, the balconies, the bridges and the three rings with their piece kinds.
   - Scenario: up every ladder tower storey, the lifts' 4 stops, across each ring side (diagonals by `tp` to the balcony, then walking).
   - Shoot out a breakable ring piece (the player falls).
   - Shoot at a bulletproof one (it stays).

   **Results (2026-12-16, scenario `custom-tower-rings`): PASS.**
   - Every storey of the W and S ladder towers; the E lift's step-off at 24 m onto Hall 2's bridge; the N lift to the perch; Hall 2 -> the E tower over the bridge; ring 1 all round; every side of rings 2 and 3; ring 1's N-w glass shot out (the player falls into the abyss); ring 1's E-s steel shot at (it stays).
   - Every outside floor (balconies, bridges, ring pieces) lies 20 over its level's floor (`UP`): floors exactly on an air room's level boundary were unreliable.
   - Two engine problems found and fixed in the toolkit (`docs/research/stage-files.md`, "Glass floor rooms and the light transfer table"):
     - ring 2's E-side glass let players through: the game had given those panes the room below. The builder now sets each glass floor pane's room.
     - the copies crashed now and then after shots, the client in 6 of 18 runs: the game's light transfer table overflowed (all the Tower's rooms see each other) and a muzzle flash wrote into the rooms' portal lists. The builder now adds empty padding rooms (the Tower: 31 rooms + 19).
   - Test tools: `tp` now lands on the highest floor below the point (storeys and balconies), `pos` lists all of a player's rooms, and the TEMP_TOWER `ground` and `portals` commands and portal hooks (debug bank at cleanup).
4. **The mechanics:**
   - the elevator (4 stops), the Crown ladder, the teleporters, the jump pads
   - spawns, weapons, the crystal, the lights
   - Scenario: each of them.
   - Done (`custom-tower-mech`): every mechanic lands on its level. The jump pads land 1.5-2 m short of their targets, still on the right floor.
5. **Bots:** `custom-tower-bots` (2 copies, 4 MeatSims, a few minutes).
   - No still stretches; no islands in the report.
   - `metrics.py --map tower` against the arenas we like.
   - Done. What the bots runs found, and the fixes:
     - The NE side of rings 2 and 3 runs between the two lift towers, and a lift's stop had one wait point (the inner door), so for the bots the side doors led nowhere. The toolkit now takes several wait points per stop (`lift_at`: a list per stop); the lift towers have them at the inner door and at each side door.
     - On every ladder storey, the climber's place behind the post could only be reached through a 30-wide gap between the post and the hatch from below: nobody could walk in (the step 3 scenario had teleported onto the ladders). Now the post (s 100..160), hatch (s 45..160) and a narrow ladder (s 110..150) keep to the outer part of each half, leaving a 145-wide passage. A ladder tower's side doors moved to its front half, clear of the posts and hatches.
     - Bots routed up these ladders still climbed the ladder's edge beside the hatch, or stood at the post. As on Spires, the W/S ladders are now `bots="down"`. Every storey has its own door, and the lift towers reach the perches, so the bots miss nothing but the W/S perches.
     - Grid's elevator took 35 s from Hall 1 to the Crown: `Map.elevator(speed=)` scales the cab's acceleration and top speed, 2.5 here (28 s; the door stops are most of it).
     - The ring 1 spawns faced the hall: a new simulant that saw someone through a window ran off the inner edge. They now face along the ring.
   - Left as they are, for your hands-on:
     - Still stretches are lift and elevator waits (up to ~40 s at Hall 1's elevator door).
     - Bots still fall: 2-6 falls in 3 minutes for 4 bots, off ring 1's open edges, the glass bridges' sides and the balconies' backs, often while fighting. Open edges are part of the design.
   - Metrics: floor 5,025 m² (target 1,000-3,500), 5 levels (2-4): the stacked design. Spawn paths median 52.6 m, max 78.6 m, loops 5.6 per 10 groups: in range. The metrics now leave out death floors (the abyss).
6. **Look pass:** textures and lights from screenshots.
   - The `tower-handson` scenario: it takes you to the match start, with no simulants.
   - Then your hands-on test (visuals, flow, fun), with the friends release in mind.
   - Done (`custom-tower-look`, 16 screenshots):
     - The Skedar textures and the carved band clamp (PD's C0 texture command: bits 22-23 for s and 20-21 for t, 1 = clamp, 2 = mirror). Vanilla rooms map them once per face; tiled over our faces, their edges smeared into long streaks (the Crown's floor, the ladder posts). The new `Map.tex_wrap` (a set of texture numbers) makes a texture's clamped directions wrap. Other maps are unchanged.
     - The sandstone walls 0x2E7/0x2E9 have a white fringe on one edge, so tiled they made white stripes every metre. The towers are now 0xA9 (plain sandstone). Hall 1 is 0x2CC (carved glyphs, mirrored), so it stands apart from the towers.
     - The rock pillars: 0x222 (rough sandy rock). 0x28C is a narrow column with dark edges and striped them.
7. **Cleanup and PR to `dev`:**
   - The probe map and scenario go to `tools/debug-bank/`.
   - `BLENDER.md` / `README.md` gain the new primitives (turned glass, slabs, `lift_at`, elevator `through`, unbreakable glass).
   - `snipe-handson` moves to row 30.

## Risks
- **The turned glass object:**
  - The game may place or collide a pad turned about y differently.
  - A long pane spanning two air rooms may be drawn only from one: then the panes are cut at room boundaries.
  - Step 1 checks both.
- **Unbreakable glass:** confirmed in step 1: OBJFLAG_INVINCIBLE doesn't keep glass solid. A C++ hook in the glass branch of `obj_damage` (0x82220CF0) could, but only with your OK; until then, steel.
- **Many rooms visible at once:** from outside, most of the 31 rooms are visible together. The frame rate and the room-draw limit are checked on screenshots and in the log in step 2. If it's a problem, the air levels can be merged into taller boxes.
- **Vertex limit per room:** about 5,400 vertices, a problem for the air rooms full of tower blocks. `Map(cell=360)` as in Spires, and the report warns.
