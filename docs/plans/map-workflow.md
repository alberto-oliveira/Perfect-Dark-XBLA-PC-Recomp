# Map workflow: TrenchBroom converter + browser viewer with notes (pilot: the Tower)

## Status (2027-01-01)
Steps 1-6 are done. Step 7: round A brought six notes and then seven more, all worked in and OKed (the last one, the jump pads' place, fixed after their review). **Paused by the user on 2027-01-01**, before round B (they edit `tower.map` in TrenchBroom) and the hands-on.

| Step | What the check showed |
|---|---|
| 1 Tower merged | The game builds; `custom-tower` and `custom-atrium` pass |
| 2 Exporter | Corners where the picture jumps: Atrium 1474 -> 0, Spires 150 -> 0, Tower 125 -> 0. Overlays and mirrored textures seen right in the game (`overlay-check`) |
| 3 Viewer | Matches ten game screenshots of the Tower; notes, answers, refresh and walking tried in a hidden browser. Doors, glass and the sky are simplified |
| 4 Checks | The 16 arenas as the baseline; every planted fault found |
| 5 Converter | The Tower from `tower.map`: the same floors at all 66,650 places sampled, overlapping surfaces 203 -> 0, pictures the same but for the new 40 cm slabs; the five `custom-tower*` scenarios pass |
| 6 Textures | See below |

Step 6 on the Tower, before -> after (the arenas by Rare: 41-84%, Ravine 21%):
- outlines of surfaces that lie on an edge of the picture: 36% -> 61%
- surface at a size Rare never used for that texture: 80% -> 0%
- spread of texture sizes (log2): 0.30 -> 0.93 (Rare 0.61-1.17); surface off the axes: 0.4% -> 0.7% (Rare 2-31%)
- The first measure of this plan, triangle corners on picture corners, went down (40% -> 16%). It counts every corner cut around a crate or a pillar, so it says little about a wall; the outlines replace it.

The dressed Tower passes the five `custom-tower*` scenarios; the Atrium and Spires, rebuilt with the final tools, pass `custom-atrium`, `custom-atrium-bots`, `custom-spires` and `custom-spires-bots`.

Found on the way: a room's 64 light colours were chosen by rounding, which made pink and green patches. They are now chosen by clustering, for every map.

Hall 1 and Arena 1 were dressed by `tools/maps/maps/tower_dress.py`, and the whole Tower got the finer light (`pd_sun`).

### Round A (2027-01-01): six notes from the viewer
Worked in by `tools/maps/maps/tower_round1.py`. Routes, heights, doors and floors stay where they were.

| Note | What was done |
|---|---|
| The watchtowers are one long texture | Tan relief, a moulding at every floor, cut corners, a wide foot, a cap |
| The obelisk isn't what was meant | A needle pointed at both ends, as the one over Rare's Skedar arena (stage geometry there, not an object), and four claws under it |
| Parts connect poorly, all is blocky | The halls' and arenas' corners cut off, sloped cornices, balconies shaped to meet the diagonal bridges square on, with brackets |
| Hall 2's studs outside | Calm steel plates, framed windows; the outermost panes are narrower because of the cut corners |
| Arena 1's pillars should look like their feet | Dark carved shafts with cut corners, on the upper floors too. Hall 1 is dim: tan there |
| Bridges need rails and poles | Beams under the edges, slim spikes as posts, a low hanging rail on every bridge. Only drawn: you walk and fall through them |

What the tools learned from it:
- Surfaces with more than four corners are cut into lighting pieces too (before, a big one stayed whole and broke the build).
- Simulant points are placed over a whole floor, not each fragment of it (`_floor_samples`). Maps without turned pieces come out the same to the byte.
- The light is worked out faster (rooms in parallel, rays only against what is near them); thin `pd_detail` pieces cast no shadow.
- A note on glass, or a drawing over it, keeps its place.
- **The game draws at most 16,666 triangles in a frame** (50,000 corners; `sub_8226BA00`). Past that it writes beyond its buffer and logs "trap hit (type 22)" once per triangle. The first version of this round had 29,756 (12,998 before it) and fell to 7 fps on ring 2, while every scripted run still passed. Now 15,458, at 52-60 fps in all 16 views of `custom-tower-weight`, without a complaint. How:
  - Splinters from cutting round other pieces are joined again (`brushes.join`).
  - The light is still worked out finely, but a surface is only cut where the light really changes (`lit_pieces`).
  - Simpler trims: posts are spikes, trims are `pd_detail` (they don't cut the walls behind them) and stay inside one room.
  - Every build reports its triangles, and warns when there are too many. Atrium 9,510, Spires 13,914, Rare's arenas about 2,000.
- Slivers that round to a line are dropped from the drawing and the collision (`real()`); no harm from them was seen.
- The same floor in different fragments put the path points of a watchtower 30 cm from its walls, and a simulant stood there a whole match. A `.map` always samples whole floors now (`whole_floors`).

### Round A, second batch (2027-01-01): seven notes
Worked in by `tools/maps/maps/tower_round2.py`.

| Note | What was done |
|---|---|
| Bridges: all glass or all stone | One material per side of a ring, the same on opposite sides. Ring 1: stone N and S, glass E and W. Ring 2: stone NW and SE. Ring 3: stone NE and SW. Every watchtower keeps one solid way round. A spawn and a weapon moved to ring 1's south side, which is stone |
| A flying block | Arena 1's block hung over the stairs; it is on the floor beside them. No other piece hangs |
| Teleporters, jump pads | Low pads with pictures of our own: blue rings; arrows and a striped edge, pointing where the pad throws you |
| Bridges 20 cm over the floors | A short slope at every doorway and arena edge |
| Naked joints | Ring 1's bridges meet on stone landings with a border and a bracket; a carved point under each corner |
| The death plane | A glowing toxic pit, with green light on what stands in it. Lava and plasma are a word away (`PITS` in `tools/maps/textures/make.py`, and the colour of the five lamps) |

- **Our own textures on a stage work** (`tools/maps/textures/`): they take the place of 0x0FA3-0x0FA5, which no match draws. Everybody in a match needs the files.
- A `.map`'s islands of path points are joined by the shortest longer link one can walk (`LONG_LINK`).
- **Simulants hung in the watchtowers' ladder hatches** (up to two minutes, in round A's runs too): path points at a ladder's foot made them brush it and climb by accident. `pd_ladder` with `bots` 0 or down now keeps points away from its foot, and only the topmost ladders keep a way down. Gone in three matches of three minutes.
- Checked: the five `custom-tower*` scenarios end without a complaint; 15,370 triangles. After the ladder change only the simulant match was run again (nothing drawn or solid changed).
- Left, in `TODO.md`: simulants who stay put after being punched dizzy.
- Frame rate: the 52-60 fps and 7 fps above were measured while another game was open at times, so they are rough; the triangle limit doesn't depend on that. The last tour (32-57 fps) ran next to two copies of the worktree. To be measured again on a quiet PC.

## Context
Our custom arenas don't look like Perfect Dark, and judging one means entering the game. Measured on 2026-12-31:
- Textures start and end with their wall on 8-11% of our surface, against 33-62% in the arenas you like.
- 53% of our surface uses a texture scale outside the range Rare used for that same texture.

The TrenchBroom trial on the Atrium worked: I could read your edits and notes, and change the map without losing them. Two pieces are missing: a converter from `.map` to the game, and a viewer with the real light where you can annotate.

**The loop we want:** I write the first version → you look at it in the browser and leave notes, or edit it in TrenchBroom → I answer on the same `.map` → the game is only for feel, combat and simulants.

**Your choices:** notes are pins plus freehand drawing. I run my scripted tests without asking, for this mod. The pilot is the **Tower**, not the Atrium.

## What makes this feasible
- `tools/maps/pdmap/build.py` `build(m)` only needs a `Map` that gives it rooms, openings, objects and `faces()`. The converter is another way to fill that object. Light bake, collision, simulant waypoints and setup are reused.
- A full Atrium build with light takes 6.8 s, so the viewer can refresh by itself after you save.
- Rendering straight from `bg.bin` matched game screenshots at three viewpoints.
- The Tower has finished test scenarios (`custom-tower`, `-rings`, `-mech`, `-bots`, `-look`, `tower-handson`).

## Order: everything that doesn't need you comes first
- **Step 0, the moment you approve:** I create a one-time scheduled message for 3 hours later: "continue work from where you left off, if there is nothing pending you can stop". It lives in this session, so this window must stay open. It only fires while I'm idle; if I'm still working then, it waits. Your PC is set to never sleep on mains power.
- **Steps 1-6 run without you.** Your reviews (rounds A and B) no longer sit between steps; they wait together at the end, in step 7.
- **While you're away:**
  - I don't stop to ask. Where a choice is yours, I take the one that is easiest to undo and list it for you.
  - If a step gets stuck, I write down why, and go on with whatever doesn't depend on it.
  - I commit and push each finished step to `map-workflow`. No PR and no merge before your hands-on.
  - Scripted tests open game windows on monitor 1, muted. If you have copies open, I skip those runs and do them later.
  - If TrenchBroom is open, I don't touch its profile until it's closed.
- **When you're back** you get one summary: what is done, what each check showed, the choices I made for you, and what to open first.

## Steps
Branch `map-workflow` from `dev`, main clone. Each step is a commit (or a few) once its check passes.

### 1. Bring the Tower and its toolkit into the branch
- Merge `tower`. Four files conflict: `perfect_dark_config.toml`, `src/pd_player.h`, `src/perfect_dark_hooks.cpp`, `tools/maps/pdmap/geom.py`. `dev`'s light bake and Tower's new pieces must both survive.
- This also brings two fixes `dev` lacks: the padding rooms (a crash after shots on open maps) and the room of glass floors (players fell through).
- **Check:** game builds; Atrium, Spires and Tower export without new warnings; `check_vanilla.py` says `FAILURES: 0`; `custom-tower` and `custom-atrium` pass.

### 2. Exporter fixes (`pdmap/build.py`)
- **Mirrored textures:** shift by two repeats, not one, on a mirrored axis. Today 1,538 of the Atrium's 2,113 mirrored pieces are shifted by an odd number, which flips them.
- **See-through surfaces** (graffiti, grates, stains: 171 textures): a second draw list. All of them sit there in the 16 arenas; `room_bytes` writes none today.
- **Texture placement per face:** `Face` takes its own texture axes, so a `.map` side keeps exactly what you set in TrenchBroom.
- Re-export the Atrium and Spires; their current builds go to `custom_maps_off`.
- **Check:** before/after pictures; one scripted run showing an overlay in the game.

### 3. The viewer (`tools/maps/viewer/`)
`python tools\maps\view.py <map>` builds the map, opens the browser page and watches the file. A small server on this PC only (127.0.0.1).
- **Look:** walk or fly; the real geometry, textures and baked light. Doors, glass and lifts as simple shapes, a plain sky colour.
- **Modes:** textured, light only, collision, simulant paths, problems. Jump list of rooms, spawns and weapons.
- **Notes:** click a surface → pin + text. Draw over the current view with the pen. Each note saves its spot, camera, room, texture number and picture.
- **Conversation:** I answer on the note; you mark it OK or reopen it. Notes left in TrenchBroom (`pd_note`) appear too.
- **Refresh:** when you save in TrenchBroom the page rebuilds and keeps your position. If that takes over ~15 s on the Tower, show a quick version without shadows first.
- Notes and pictures go to `tools/maps/maps/<map>.notes/`, ignored by git (the pictures show the game's textures).
- **Check:** the viewer against Tower game screenshots from the same spots; I add, draw, answer and reload notes myself in a hidden browser.

### 4. Automatic checks (`tools/maps/checks.py`)
Run on every build; results in `report.txt` and in the viewer's problems mode, each with a spot to jump to:
- overlapping faces that flicker, holes that show the outside, backs of walls in view
- pieces outside every room, a room moved as a block since the last version (the trial's accident)
- texture scale outside Rare's range for that texture
- **Check:** vanilla arenas as the baseline (Felicity and G5 had 0-1 overlaps, Spires 42), and faults I plant on purpose are found.

### 5. The converter (`.map` → game)
New in `tools/maps/pdmap/`:
- `mapfile.py`: reads and writes `.map`, changing only what is asked (from the trial's prototype).
- `brushes.py`: pieces → visible faces: removes what is hidden, cuts at room limits, handles any angle.
- `mapsource.py`: a `Map` filled from the `.map`; `export.py` and `view.py` accept both kinds.

How a `.map` describes a stage:

| In TrenchBroom | Becomes |
|---|---|
| Ordinary pieces, one layer per room | walls, floors, props, with collision |
| `pd_room`: a see-through box, in a locked "Rooms" layer | the unit the game draws and lights |
| Gaps between rooms | found by the converter (the game's portals) |
| `pd_door`, `pd_glass` (also turned), `pd_lift`, `pd_ladder`, `pd_teleport`, `pd_jumppad`, `pd_zone` | the mechanics we already have |
| `pd_detail` | drawn, no collision |
| `pd_deadly`, `pd/barrier` and `pd/ramp` textures | death floor, invisible wall, smooth walking over stairs |
| `pd_light`, `pd_sun`, `pd_spawn`, `pd_weapon`, `pd_note` | as named |

- `to_map.py` turns a map script into the first `.map`. Halls and arenas get real 40 cm slabs between them (today a floor and the ceiling under it are one surface).
- `trenchbroom/install.py` updates your Perfect Dark profile; your maps folder and settings stay as they are.
- **Check, Tower by script vs Tower by `.map`:** same rooms, portals, floor area per room, simulant islands and pictures; then all five `custom-tower*` scenarios pass.
- From here `tools/maps/maps/tower.map` is the master and `tower.py` is no longer re-run.

### 6. Texture fitting, on the Tower
- `texrules.py` learns from Rare's stages, per texture: size, used on floor or wall, mirrored or single.
- A fitting tool sets each side to that size and snaps whole panels to the wall's edges. Sides you aligned by hand are left alone.
- Whole Tower by rule, then a detailed pass by me on **Hall 1 and Arena 1**: frames, trims, sloped bases, overlays, next to pictures of Ruins and Skedar.
- **Check:** the three measures from Context, before and after. The layout stays as it is: you haven't judged it yet, so I keep the detailed pass to these two rooms.

### 7. With you: reviews, final hands-on, cleanup, PR to `dev`
- Rounds A and B below, then rounds of notes and edits until you're happy; then your hands-on in the game.
- Cleanup: `TEMP_TOWER` code and probe scenarios to `tools/debug-bank/`. Update `tools/maps/README.md`, `stage-files.md`, `TODO.md`, `docs/handoff.md`. This plan goes to `docs/plans/map-workflow.md` at step 1.

**Left for later:** the kit of parts cut from the original arenas. This needs the converter first.

## Your tests

| Round | When | What | Players |
|---|---|---|---|
| A | when you're back | Walk the Tower in the browser, leave pins and drawings on layout and look. No game | - |
| B | after A | The same, plus edit `tower.map` in TrenchBroom and watch the page refresh | - |
| Final | step 7 | `"tools\Build and Test.bat" -Copies 2 -Mute -Scenario tower-handson`: flow, falls off open edges, lifts, glass, look. No simulants, no shields, pistols and automatics | 2 copies, you play the host |

Round A can still change the layout, which may undo part of step 6's detailed pass: the Tower has 5,025 m² of floor (target 1,000-3,500) and nobody has judged it yet.

## Scripted tests and debug code
- I run the scenarios without asking, close only the copies I started, and check first for copies you have open.
- `TEMP_TOWER` commands `ground` and `portals` come with the merge and stay until cleanup. No new game hooks are expected; the work is all in `tools/`.

## Risks
- **Gaps between rooms with odd shapes:** the portal becomes the rectangle around the gap. Safe, only draws a little more.
- **Too many small faces:** the game allows 5,461 vertices a room, and the Tower's air rooms are big. The report warns; larger lighting pieces or a split room fix it.
- **Turned or sloped walls blocking over their full height** (seen on Spires' ramps): cut into short pieces, as today.
- **Open maps lit by a sun may bake slowly:** hence the quick version in step 3.
- **If step 5's comparison fails on the rings or towers,** I leave the game on the script version, go on with what doesn't depend on it, and tell you. Steps 1-4 are useful on their own with map scripts.

## Verification, end to end
1. Move a crate in `tower.map` and save: the page refreshes with it moved and lit.
2. Pin a note with a drawing: I read its spot, texture and picture, answer, and you see the answer.
3. `python tools\maps\export.py tools\maps\maps\tower.map`, then the five `custom-tower*` scenarios and `custom-atrium`, `custom-spires` pass.
4. Your final hands-on.
