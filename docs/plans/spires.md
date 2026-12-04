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
- `python -I tools\maps\check_vanilla.py C:\pd-unpack\files` must report FAILURES: 0.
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
