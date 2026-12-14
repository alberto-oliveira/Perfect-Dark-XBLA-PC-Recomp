# Spires: a custom map of three towers over a chasm

## Context
You asked for a second custom map inspired by G5 Building: three buildings in a row with deep chasms between them, joined by bridges at some levels but not all. The bridges are solid, partly glass or all glass. Floors are joined by stairs, ladders and lifts. Teleports link the two end buildings and lead to balconies over the bridges. The sky is the Attack Ship's.

Your choices (2026-12-03):
- **Name:** Spires.
- **Chasm:** a deep dark canyon, with a deadly floor about 25 m below the lowest level.
- **Extra ideas (all four):**
  - breakable glass bridge floors
  - a jump pad across a chasm
  - a hidden catwalk under a bridge, plus a sniper nest on the roof
  - blast doors at the bridge ends, plus a laser gate

The custom maps toolkit (`tools/maps/pdmap`, PR #16) already covers most of this:
- rooms with thick walls and doorways
- stairs, ladders, 2-stop lifts, teleporters, jump pads, speed and gravity zones
- automatic and manual doors, laser gates, glass windows, flat breakable glass, deadly pits
- skies (`aurora` = 0x34, the Attack Ship's)
- bot waypoints, metrics, and the scenario pipeline

Four things are missing; step 1 builds and checks them:
1. **Open sides:** the chasm has to be open to the sky on its two long sides.
2. **Free-standing glass:** railings, and **glass that can be walked on**. You confirmed glass objects can be walked on: Grid has a glass floor. Its object becomes the template for the glass bridge floors.
5. **Ruins' "rusty" door** (your suggestion): a door that sometimes takes more than one try to open. It goes between a bridge and a building.
3. **A lift with 3 stops** (bottom, middle, upper).
4. **A very tall room:** the chasm is about 38 m from its deadly floor to the roofline.

Testing follows the custom-maps rules:
- I run copies and scenarios myself without asking, and close them with `Stop-Process -Name perfect_dark -Force`.
- I commit each step once its scripted test passes, and go through the steps without waiting for you.
- Your hands-on test comes at the end.

## Layout (draft; tuned against `metrics.py --map` and the previews in step 2)
Coordinates: +x = east, +z = north, 1 unit = 1 cm.

```
   x: -3400   -2000   -1000     1000    2000     3400
       | WEST  | chasm W |  MIDDLE  | chasm E |  EAST  |      z: -1000..1000 (20 m deep)
       | 14 m  |  10 m   |   20 m   |  10 m   |  14 m  |
```

**Levels:**

| Level | Floor y | Ceiling y |
|---|---|---|
| bottom | 0 | 400 |
| middle | 440 | 840 |
| upper | 880 | 1280 |
| Middle building's roof | 1320 | open sky |

Slabs and walls are 40 thick, as in the Atrium.

**Chasms:** each chasm is two rooms stacked on top of each other:
- `chasm-X` (the play space, y −400 to the roofline, open to the sky above and on its north and south ends)
- `chasm-X-depths` (y −2500 to −400: a dark, coarsely lit canyon with a deadly floor at the bottom)

Lights: a cold aurora green and blue from above. The buildings' interiors are bright.

**Buildings** (each with its own look, so you always know where you are):

| Building | Look | Interior |
|---|---|---|
| West | warm stone and offices | per level: a facade hall along the chasm, plus 2–3 rooms behind it |
| Middle (hub) | steel and blue | per level: a central lift tower (3 stops) with a ring of rooms around it, and facade halls on both chasms |
| East | white and green lab | per level: a facade hall along the chasm, plus 2–3 rooms behind it |

Textures are picked from contact sheets (`texture_sheet.py`) and checked on screenshots.

**Bridges** (each chasm has bridges at some levels only):

| Chasm | Level | Bridge |
|---|---|---|
| W | bottom | **solid**, covered (deck, parapets and roof, like G5), **automatic blast doors** at both ends |
| W | between middle and upper (y≈640) | **hidden catwalk**: narrow, no railings, hung under the glass bridge. At each end a ladder runs down to a middle-level balcony (open doorway from the building). From below you see players on the glass and can shoot it out from under them. |
| W | upper | **all glass**: glass floor panes on a thin steel frame, glass railings |
| E | bottom | **partly glass**: solid deck edges, a glass floor strip down the middle, glass railings |
| E | middle | **solid**, open, with low railings and pillars for cover. A **rusty door** (from Ruins) at its east end into the East building: sometimes it takes more than one try to open, so whoever is chased across this bridge has a reason to sweat. The west end is a plain doorway. |
| E | upper | no bridge; the jump pad crosses here |

**Vertical routes** (every level joined by at least 2 routes):

| Building | bottom → middle | middle → upper | other |
|---|---|---|---|
| West | stairs | ladder | 2-stop lift bottom → upper (express) |
| Middle | stairs | stairs | 3-stop lift tower; a ladder up to the roof nest |
| East | 2 ladders | stairs | 2-stop lift bottom → middle |

**Teleports:**
- **End to end:** West bottom → East upper, and East bottom → West upper.
- **To the balconies:**
  - Middle building bottom → the **east balcony** (East's upper facade, over chasm E's middle bridge).
  - Middle building bottom → the **west balcony** (West's upper facade, over the glass bridge).
  - Each balcony is left by a **manual door** into its building, or by dropping onto the bridge below (players).

**Extras:**
- **Jump pad:** on a ledge on the Middle building's east facade (upper level), across chasm E onto the east balcony (players only; bots take the bridges).
- **Roof nest:** a small parapeted platform on the Middle building's roof, open to the sky, reached by a ladder through a hatch from the upper level. It overlooks both chasms and holds the sniper rifle. It is a deliberate single-exit nook (the rule's one exception).
- **Laser gate:** across a wide window from the Middle building's upper west hall onto chasm W, looking down on the glass bridge and the catwalk. You can shoot through it, out at the glass bridge, but nobody can walk or fall through it.
- **12 spawns** (spread over all three buildings and all levels). **Weapon spots** on the bridges, the balconies, the catwalk ends and the roof nest.

Targets (`docs/research/stage-files.md`):
- floor area about 2,500 m² (within 1,000–3,500)
- 3 levels
- at least 30 m² of floor per room
- 2.5–6 loops per 10 waypoint groups
- spawn routes: median 33–62 m, max 75–128 m

The linear layout should lift the max path above the Atrium's 69 m.

## Steps (each committed once its scripted test passes)

**0. Branch and records**
- From a clean tree: `git fetch origin`, `git switch dev`, `git pull --ff-only`, `git switch -c spires`, `git push -u origin spires` (fork only).
- This plan goes to `docs/plans/spires.md`.
- A "Spires map mod (2026-12-03)" section in CLAUDE.md records the same testing rules as the custom maps mod.
- A new memory file `spires-status.md`.

**1. Toolkit additions + spike map** (`tools/maps/maps/spike.py`, a TEMP test map, parked in `game/DataFiles/custom_maps_off/` afterwards)
- `Map.room(..., open_sides="ns")`: those walls are not drawn. Instead there is an invisible barrier (collision tile, no texture) so nobody walks into the void. I try the tile flags WALL only, without BLOCK_SHOOT/SIGHT, so bullets fly out into the sky instead of sparking in mid-air.
  - Files: `pdmap/geom.py` (`_room_faces`), `pdmap/tiles.py`/`build.py` (a "barrier" collision kind).
- `Map.glass_pane(lo, hi)`: free-standing breakable glass, vertical (railings) or flat (floors).
  - It generalises `Map.flat_glass` and `objects.wall_pad` (`pdmap/objects.py`); no portal is needed.
  - `walkable=True` adds the pane's top to the waypoint floors (`pdmap/waypoints.py`), so the bots cross glass bridges.
- **Grid's glass floor as the template:**
  - Read Grid's setup with `pdmap/setup.py` and find its glass floor object: model, flags, how its pad lies.
  - The floor panes copy that object. They may differ from the window glass `flat_glass` uses now.
  - Check: stand on a pane, walk across it, shoot it, fall through.
- **Ruins' rusty door:**
  - Read Ruins' setup (stage 0x41) to find its door objects, and compare their bytes with Grid's door (the `objects.DOOR` template).
  - What could make a door rusty: its door type, a flag, a sound, or a chance in the open code. Whatever it is, I write it down in `docs/research/stage-files.md`.
  - Add `objects.rusty_door` and `Map.door(..., rusty=True)`.
  - If rusty comes from Ruins' AI scripts rather than from the object itself, I look for the smallest way to reproduce it and tell you what it costs before building it.
  - Check: Use on the door several times; the log/screens show failed tries and then the door opening. The bots get through it too.
- `Map.lift_shaft(room, x, z, stops=[y0, y1, y2])`: a lift platform inside one tall shaft room, stopping at doorways on each level.
  - The lift object already takes up to 4 stops (`objects.lift`). What's left: the bots' pad chain for 3 stops (`objects.lift_ai_pads` only builds 2-stop chains).
  - I read a vanilla setup to see how its lifts with more than 2 stops are written.
  - Fallback: two 2-stop lifts in the tower.
- **Tall room check:**
  - the chasm's room size and the gfx budget (export report)
  - a fall from a bridge into the depths dies on the deadly floor (about 2 s)
  - no waypoints get generated in the depths
- Scenario `spires-spike` (TEMP):
  - screenshots: the open sides and the sky, the depths
  - pos: standing on glass, breaking it, falling through, dying in the depths
  - the lift stopping at all 3 levels
  - bots riding the lift and crossing glass
- `check_vanilla.py` must still report FAILURES: 0, and the Atrium's scenarios must still pass.

**2. Spires shell:**
- the three buildings, all rooms and levels, stairs, ladders, lifts
- both chasms with their depths
- the solid bridges, the sky and the lights

Script `tools/maps/maps/spires.py`, written in the Atrium's style: helpers place repeated pieces, and the comments explain the layout.
- Export, previews, `metrics.py --map`; I adjust sizes until the targets are met.
- Scenario `custom-spires` (2 copies):
  - walks each stair, ladder and lift, and crosses each solid bridge
  - screenshots per building and per chasm
  - a fall into the chasm kills

**3. Glass and the catwalk:**
- the all-glass and partly-glass bridges (glass floor panes and railings)
- the hidden catwalk and its ladders
- the middle-level balconies
- the blast doors
- the laser window

Scenario `custom-spires` grows to cover:
- crossing each glass bridge
- shooting a floor pane out from under the player, who falls and dies
- railings blocking
- climbing to and crossing the catwalk
- the blast doors opening
- the laser window blocking but letting shots through

**4. Teleports, the jump pad, the roof nest, spawns and weapons:**
- end-to-end and balcony teleports, manual balcony doors
- the jump pad's landing (on the balcony, not the chasm; tuned via `apex`)
- the roof ladder
- 12 spawns, the weapon spots

The scenario adds each teleport, the jump pad's landing position and the roof climb.

**5. Bots:** scenario `custom-spires-bots` (host + client + simulants), modelled on `custom-atrium-bots`.
- Bots reach all three buildings and all levels; they use the lifts (including the 3-stop one), the ladders and the teleports, and cross the glass bridges.
- Nobody gets stuck.
- No crash when the client quits the match (as `custom-quit`).

**6. Your hands-on round:**
- Scenario `spires-handson` runs up to the match start.
- I bring the build command, the player count, a checklist and a summary of the changes.

**7. Cleanup and PR:**
- The spike map goes to `custom_maps_off/`, and the TEMP scenarios go to `tools/debug-bank/spires-scenarios/`.
- `tools/maps/README.md` gets the new primitives and the lessons; `docs/research/stage-files.md` gets the glass, lift and open-side findings.
- The release build includes the map, and the MODS page gets a line.
- PR to `dev`: `gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`.

## Slot and loading
Custom maps load in folder order. `spires` sorts after `atrium`, so it lands on Arena row 28 and stage 0x3E. Its name comes from `map.txt` (`pd_custom_maps.h` borrows the second text id). The scenarios pick row 28. No C++ changes are expected unless the 3-stop lift or open-side barriers need engine help. Any debug C++ would be tagged `TEMP_SPIRES`.

## Debug aids planned
- The export report (room tris and bytes, waypoint islands) and `metrics.py --map spires`.
- Scenario `pos`/`shot` checkpoints at every route.
- The existing mechanics/teleport logs and the bot position log used by `custom-atrium-bots`; I recover pieces from `tools/debug-bank/custom-maps-dev-scenarios/` if needed.
- If glass or the lift misbehaves: a TEMP log of the glass object's state and the lift's stop and position, removed at cleanup into `tools/debug-bank/spires.cpp`.

## Risks
| Risk | Fallback |
|---|---|
| Grid's glass floor needs something our setup doesn't copy (for example its own room or portal) | Copy it as Grid places it: a pane in a floor opening between two rooms |
| The rusty door's behaviour lives in Ruins' AI script | A small AI list for the door, or an ordinary manual door (I'll ask you first) |
| Bots stall on 3-stop lifts | Two 2-stop lifts |
| The invisible barrier still stops bullets | Accept the mid-air sparks, or leave the barrier out and let the void kill |
| The tall chasm room exceeds room/gfx budgets | More rooms stacked vertically |
| The jump pad's landing overshoots (seen on the pilot) | Tune `apex` and the target; the balcony's back wall catches overshoots |

## Verification
- `python -I tools\maps\export.py tools\maps\maps\spires.py`, then read the report, previews and `metrics.py --map`.
- `python -I tools\maps\check_vanilla.py F:\Workspace\pd-unpack\files` must report FAILURES: 0.
- `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario custom-spires` (steps 2–4).
- Bots: `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario custom-spires-bots`.
- Regression: `custom-atrium` and `custom-quit` still pass.
- Hands-on (yours, at the end): `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario spires-handson`. 2 players plus simulants. Checklist:
  - the looks: sky, chasm depth, each building's theme
  - glass bridges: the feel, and breaking them
  - the catwalk
  - the rusty door
  - the jump pad
  - the lifts
  - the roof nest
  - the balconies
  - whether it's fun


---

# Refinement (2026-12-04, after the first look)


### Context
Steps 2–6 of `docs/plans/spires.md` built Spires as three buildings full of rooms, with one or two bridges per chasm. After the hands-on, the user wants it closer to G5 Building:
- Wider gaps between the buildings, and wider buildings.
- Many thin bridges at different heights, with most of the combat on them.
- No railings on the bridges or the roofs, so players can drop from a higher bridge onto a lower one. Dropping is the only "jump": the game has no jump button.
- Some bridges broken by a moving platform or a jump pad.
- Roof tops with jump pads and teleporters.
- Fewer rooms: open spaces with ramps instead of solid stairs.
- Some glass walls.
- Kept: the details (vents, pipes) and the variety of ways between levels.

**The references** are `examples/spires_top.drawio.svg` and `examples/spires_side.drawio.svg`. Both parsed fine (the draw.io data is embedded, so the geometry is exact).
- **Top view:** three buildings in a row. The middle one is 210 deep and the outer ones 120; all are 840 wide. Between them are chasms 350–360 wide.
  - Bridges are 40 wide, about 1.3 player widths. There are 6 over one chasm and 7 over the other.
  - Some bridges overlap in plan: they are stacked at different heights.
  - There are 3 towers: one standing in each chasm, and one on the middle building.
- **Side view:** buildings 840 tall, about 2.4 times the chasm width. Each chasm has 4–5 bridges at staggered heights:
  - left chasm: about 24 %, 51 %, 68 % and 90 % of the building height
  - right chasm: 11 %, 33 %, 60 % and 83 %
- **Towers in the side view:**
  - The left chasm's tower rises above the roofs.
  - The right chasm's tower stops at about 70 % of the building height.
  - The middle building's tower rises about 30 % above the roof.

Branch `spires`, main clone. This rework replaces the current layout and comes before the old step 7 (cleanup and the PR).

### The new layout (proposal; numbers are starting values)
x runs across the chasms and z along them. 1 unit = 1 cm.

| Part | Extent |
|---|---|
| All buildings and chasms, along z | −2000..2000 (40 m; now 20 m) |
| West building | x −3400..−2400 (10 m deep) |
| Chasm W | x −2400..−800 (16 m; now 10 m) |
| Middle building | x −800..800 (16 m) |
| Chasm E | x 800..2400 (16 m) |
| East building | x 2400..3400 (10 m) |

- **Height** (the user chose 20 m with 4 bridges per chasm, 2026-12-04):
  - Roofs at y 2000, which is 20 m (now 13 m).
  - Deadly canyon floor at y −2500.
  - Tower tops: the W chasm tower at 2600, the E chasm tower at 1400, the roof tower at 2600.
  - I'm keeping the buildings lower than the sketch's 2.4:1 so routes stay short. Path targets: median 33–62 m, max 75–128 m.
- **Bridge heights**, staggered as in the side view, 4 per chasm:
  - W: 0, 600, 1100, 1700
  - E: 300, 900, 1400, 2000 (the last one runs roof to roof)
- **Bridges in plan:**
  - Each chasm gets 5–6 bridges spread along z, at about −1600, −900, −300, 300, 900 and 1600.
  - Two or three per chasm are stacked over each other, so you can drop from one onto the one below.
  - Bridges are 160 wide (1.6 m; now 3 m), solid decks with no railings. Some decks have a breakable glass section (`Map.glass_pane`).
- **Broken bridges:**
  - Chasm W at 1100: a 5 m gap in the middle, crossed by a **moving platform** that shuttles between the two halves.
    - **R1 result (2026-12-04):** a sideways platform carries the bots but not players. The engine only carries a player up and down. So the moving platform is a **lift in the gap**: the bridge's two halves are at different heights, and a platform as big as the gap rises and falls between them. While it is away, the gap is open to the canyon.
  - Chasm E at 900: a gap crossed by a **jump pad** on each side, one per direction.
- **Buildings as open atria**, one big room per building with few side rooms:
  - **End buildings:** galleries (ledges) along the chasm facade, one at each of that chasm's bridge heights. Long **ramps** join them: no stairs, no corridors.
  - **Middle building:** west galleries at the W heights and east galleries at the E heights. Ramps zig-zag across between them, so climbing it alternates sides. The current 3-stop lift stays in the middle as a quick way up.
  - One small side room per building, for a weapon and a teleporter, so there is still some cover.
- **Glass walls:**
  - Parts of the facades are breakable glass windows (`Map.glass_window`) instead of open holes, so you see the bridges from inside and can shoot the glass out.
  - The atria's north and south end walls get glass panels with the sky behind them.
- **Roofs:**
  - Open to the sky, with no parapets. You can fall off the chasm edges; invisible barriers stay only on the map's outer edges.
  - Vents and pipes as cover, as now.
  - Jump pads go roof to roof, both ways, across each chasm.
  - Teleporters on the roofs:
    - W roof → the top of the W chasm tower (a sniper perch; teleport back from it)
    - E roof → the middle building's roof tower
- **Towers:**
  - **W chasm tower:** a pillar about 3 × 3.5 m standing in the chasm. Its top is reached by teleport only. A 1100 bridge passes it and has a ledge at the tower.
  - **E chasm tower:** its top at 1400 is on the E 1400 bridge's route: the bridge goes building → tower → building.
  - **Roof tower:** on the middle building's roof, with a ladder up.
- **Kept:**
  - the canyon, the aurora sky, the textures per building, the vents and pipes, the 3-stop lift
  - ladders (the roof tower; one per end building between galleries)
  - teleporters from the bottom floors up
  - The user chose these extras on 2026-12-04:
    - the rusty door at one bridge end
    - the laser window on one gallery (shots pass, people don't)
    - glass sections in some bridge decks
    - **full glass bridges**: one per chasm, all-glass decks with no railings, e.g. W 1700 and E 300
    - the **covered bridge with blast doors**: the W bottom bridge at 0, as now but thin. Its roof is drawn only, so whoever drops onto it falls through onto the deck.
    - **glass walls inside the buildings too**: upright breakable panes (`Map.glass_pane`) as partitions between the atrium and its side room, and along some gallery edges. The bots get them as waypoint blockers, as the current railings do.
- **Dropped:** the room grid, solid stairs, railings, the catwalk and its balconies.

### Steps (each one commits after its scripted test passes)
**How I work through them** (the user, 2026-12-04): no pauses between steps. I keep going and run every test myself: test copies, scenarios, logs and screenshots. A failure gets fixed and re-run within the step. Only tests that need the user's eyes or feel wait for the end, in R6. If a decision only the user can make comes up, I note it and carry on with a sensible default, and the open questions go to the user with R6.

### Step R1: spike for the moving platform and drop links
- **Moving platform:** test whether Base's lift (`objects.lift`, model 0x2E) can move **horizontally**, with stop pads at the same y and a different x. We don't know whether the engine interpolates x and z between stops, whether a player standing on it is carried along, or whether the bots ride it.
- New `Map.shuttle(room, a, b, wait)` in `pdmap/geom.py`: two stops, no floor hole. It reuses `lift_pad`, `lift` and `lift_ai_pads`.
- **Fallback** if the lift won't move sideways or doesn't carry players: replace that gap with a jump pad pair, and record the finding.
- **Drop links:** new `Map.drop(from_pos, to_pos)`, a one-way waypoint link that uses the teleporter's one-way path in `pdmap/waypoints.py`. Without it the bots never drop from bridge to bridge.
- **Test map:** a small temporary map, not named "spike". It is moved to `tools/debug-bank/spires-scenarios/` when the step is done, so no stray stage stays in the game.
- **Scenario:** a player rides the shuttle (`track`) and the bots are watched riding it and taking a drop link.

### Step R2: the shell
- Rewrite `tools/maps/maps/spires.py`: the new extents, the open atria with galleries and ramps, the chasms and the canyon, the roofs (open, with edge openings into the chasms).
- Also an early check that a 40 m chasm room with many faces builds and loads.
- **Scenario:** rework `custom-spires`. It covers screenshots per building and chasm, and a walk up every ramp in each atrium. `check_vanilla` must report FAILURES 0.

### Step R3: the bridges
- All bridges at their heights: thin, no railings, some stacked.
- Glass sections, the two full glass bridges, the covered bridge with its blast doors, the shuttle gap, the jump pad gap, the rusty door, the laser window, the glass facade windows, the glass walls inside the buildings.
- **Scenario:**
  - cross every bridge
  - drop from an upper bridge onto the one under it (alive)
  - fall off into the canyon (dead)
  - ride the shuttle, use both jump pads
  - shoot out a glass section, a full glass bridge (the player falls) and a facade window
  - drop onto the covered bridge's roof: the player lands on its deck
  - go through the blast doors

### Step R4: towers and roofs
- The three towers, the roof jump pads and teleporters, the ladders, the vents and pipes.
- **Scenario:** every teleporter and jump pad, the tower ladder, a drop off the roof onto a bridge.

### Step R5: spawns, weapons, bots, metrics
- **Spawns:** 12, in the buildings and on wide landings, never on a bridge.
- **Weapons:** the strong weapons on the bridges and towers, to pull the fights out there.
- **Bots:** `custom-spires-bots` reworked; the bots must use the bridges, the drops and the shuttle without falling much. Rails don't exist any more, so watch for falls.
- **Metrics:** `metrics.py --map` within the targets. Floor area may run past 3,500 m² because of the bridges; I'll trim the bridge count if routes get too long.

### Step R6: the hands-on
- Rework `spires-handson`; it still reaches the match start with 4 simulants.
- Hand over the command, the checklist and a summary of the changes.

### Then
The old step 7 as planned: README and stage-files.md findings, the release build with the MODS line, the PR to `dev`.

### Files
- `tools/maps/maps/spires.py`: rewritten.
- `tools/maps/pdmap/geom.py`: `Map.shuttle`, `Map.drop`.
- `tools/maps/pdmap/build.py`, `tools/maps/pdmap/waypoints.py`: drop links, the shuttle's AI pads.
- `tools/maps/pdmap/objects.py`: reused as it is.
- `tools/test-scripts/custom-spires*`, `spires-handson`.
- `docs/plans/spires.md`: a "Refinement" section.
- Memory: `spires-status.md`.

### Verification
- **Every step:** `python tools/maps/export.py` for spires and `check_vanilla.py` (FAILURES 0, the Atrium still byte-identical).
- **Tests:** run with `cmd //c "tools\\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario custom-spires`, then the `-bots` scenario. Read the `pos` / `track` / `bots` lines and the screenshots in the host and client logs.
- **Before each run:** check that no `perfect_dark` process is running. Close the copies with `Stop-Process -Name perfect_dark -Force`.
- **At the end:** the user's hands-on: `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario spires-handson`.

### Risks
- Horizontal lifts may not work. The fallback is jump pads, decided in R1 before any layout work.
- Very large rooms mean many faces. If a file limit shows up, split the chasm rooms along z, with openings between the pieces.
- The bots on railing-less bridges may fall a lot. Bridge waypoints stay on the deck's centre line; if needed, add hidden waypoint blockers along the edges.

## Refinement 2 (after the hands-on of 2026-12-05)

**What the user asked for:**
- The covered bridge: you clip through its roof when dropping onto it. Make the roof glass you can stand on. You get off it only by breaking it (the user's choice).
- Some divisions inside each building, making rooms and corridors (not too many).
- Hollow towers, tight (room for two at most), with ladders inside and windows at different heights.
- Scrap the broken W 1100 bridge with the gap lift: a conventional bridge instead.
- Small platform lifts outside the buildings, close to some bridges.
- Grid's enclosed elevator in the Middle, replacing the open express lift.
- Area 52's automatic double doors on doorways of the new rooms. The rusty door and the blast doors stay as they are.

**What Grid and Area 52 use** (their mpsetup files, sizes from sub_821FD198's table):
- **Grid's elevator:**
  - a tag (type 0x16, 4 words), then the lift itself (type 0x30, cab model 0xE5, flags 0x035204E8)
  - 4 lift doors: model 0x81, flags 0x04000400, two halves a floor linked as siblings (+0xBC = 1 / −1)
  - 4 links (type 0x13, 5 words: the door and the lift as relative object indices, then the stop number: 0, 0, 1, 1)
- **Area 52's automatic doors:** pairs of halves, model 0x1A with door flags 0x10 (automatic) and sibling +1, then model 0x19 with sibling −1. Door type 4, flags 0x10000000 (has portal).

### Steps (no pauses; each commits once its scripted test passes)

**R7: spikes on a zz- test map** (moved to the debug bank when done):
- A52 double door: a new `Map.door(..., a52=True)` writing the pair. Test:
  - it opens for a player and for a bot, and shuts the portal
  - no crash on load
- Grid elevator: a new `Map.elevator(rooms, x, z)` writing the tag, the cab, a door pair per stop and the links. Test:
  - ride it up and down
  - the doors open only at the cab's stop
  - the bots ride it
  - no falling into the shaft
- If the elevator can't be made to work, keep the open express lift and note why.

**R8: the bridges:**
- **Covered bridge:** a roof of walkable glass (Grid's glass floor). Bots stay off it (walkable=False); the drop link from W 600 is removed.
- **W 1100:** a conventional bridge, building to building, passing **through** chasm W's tower.
- The gap lift goes; the jump pad gap on E 900 stays.
- Test:
  - drop from W 600 onto the glass roof: the player stands on it
  - shoot it: the player falls onto the deck
  - cross W 1100 through the tower

**R9: hollow towers:**
- Built from wall blocks, about 2.2 m inside, with intermediate floors.
- Ladders inside, with holes in the floors; windows (wall gaps) at two or three heights.
- **W tower:** entered from W 1100, a ladder up to its top (the teleporter perch stays).
- **E tower:** E 1400 passes through it; it now rises to 1800, with a ladder up to a lookout.
- **Roof tower:** a door at roof level, a ladder up to its top.
- Test:
  - climb every ladder
  - stand at a window
  - check that two players fit

**R10: rooms inside the buildings:**
- Each end building's ground floor: a corridor along the outer wall and two back rooms. Area 52 doors on some doorways; a glass partition here and there.
- The Middle's ground floor: north and south rooms, and the elevator hall in the centre.
- The Grid elevator replaces the open express lift: ground floor to the roof, with a stop at a gallery if the spike allows more than two stops.
- Test:
  - walk the new routes
  - the doors open for players and bots
  - ride the elevator

**R11: outside lifts:**
- Three or four small platform lifts on the facades, next to bridge ends. Each runs from a bridge's level up to a ledge with a doorway into a higher gallery.
- Test: ride each one both ways; the bots use them.

**R12: re-check and hands-on:**
- Every room stays under the 64 KB vertex limit; metrics; spawns and weapons re-checked; the walk-through; the bots.
- Then the hands-on: `spires-handson`, no simulants.

### Refinement 2: what was done (2026-12-05)

- **R7** (ec37598): the elevator and the Area 52 door work. The scripted elevator test had failed because a player pushing against a lift door blocks it; the doors open by themselves at the cab's stop.
- **R8** (13fdee7): the covered bridge's roof is walkable glass (bots keep off; you get down only by shooting it out). W 1100 is a plain bridge at z −875 through chasm W's tower; the gap lift is gone.
- **R9** (03e48d6): hollow towers (`hollow_tower()`):
  - W: two ladders, 1100 → 1850 → the top perch.
  - E: E 1400 passes through; a ladder up to a lookout at 1800.
  - The Middle's roof tower: a doorway and an inside ladder.
  - A parapet over each top hatch, so climbers don't walk over the edge.
- **R10** (b30210c): the atria stay open; the rooms are built on.
  - A corridor and two back rooms behind each end building; a room off each end of the Middle.
  - Area 52 doors on some doorways, and a glass partition.
  - Grid's elevator in the Middle, ground floor to roof, doors north at both stops; the ride takes ~10 s.
  - No gallery stop: the Middle's galleries are at its sides, not at the shaft.
- **R11** (8f89abf): four platform lifts on the facades (A–D), next to bridge ends, up to a gallery doorway or the Middle's roof. A lift without doors doesn't wait at its stops: step on as it arrives, hold forward to step off.
- The test pipe gained `waitpos`, `until … end`, `lifts` and `waitlift` (tools/test-scripts/README.md).
- **R12** (7ee4120, dd2057b): the walk-through (`custom-spires`) covers everything above and passes. The bots runs found four traps, now fixed:
  - Bots walked into the facade glass to reach waypoints on the window sills: the sills have none now, and the glass blocks links.
  - Lift C let bots off onto the covered bridge's glass roof: it now runs from W 600 (south) to the Middle's 1100 gallery.
  - The end buildings' roof ladders stopped climbers in the hatch: they now stand on a post facing the outer wall, and you step off forwards.
  - Bots that got onto a tower perch couldn't get down: the tower ladders give them a one-way drop. The perches stay the players' (bots don't go up).
  - Metrics: floor 7967 m², path median 67.7 (target 33–62), loops 6.0: over target, like Refinement 1, because the map is bigger by request.
