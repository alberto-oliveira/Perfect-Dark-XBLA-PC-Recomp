# Stage files: what the custom maps exporter needs to know

Research for the custom maps mod (`docs/plans/custom-maps.md`), step 0, 2026-12-01.
The readers and writers are in `tools/maps/pdmap/`. `tools/maps/check_vanilla.py` checks them against the 16 vanilla arenas, and `tools/maps/metrics.py` measures those arenas.

## How to get the vanilla files
```
tools\models\pdunpack\pdunpack.exe pack game\DataFiles\PackedSegFile all F:\Workspace\pd-unpack\files
python -I tools\maps\check_vanilla.py F:\Workspace\pd-unpack\files
python -I tools\maps\metrics.py F:\Workspace\pd-unpack\files
```

## Verdict: XBLA reads the N64 formats unchanged
- **All 16 arenas round-trip:**
  - bg, every room, tiles and pads are parsed and written back identical.
  - Files that are stored raw match byte for byte. Those with rzip parts match field by field, because the writer emits them uncompressed.
- **Room display lists are plain N64 GBI.** Across all arenas they use only these opcodes:
  - `04` G_VTX, always segment 0E
  - `07` G_COL, always segment 0D
  - `B1` TRI4, `B6`/`B7` geometry mode, `B8` ENDDL, `B9`/`BA` othermode, `BB` texture, `C0` texture load, `E7` pipesync, `FB` envcolour, `FC` combine

  Nothing refers to remastered meshes, unlike guns (see `gun-models.md`). XBLA draws the N64 room geometry and only swaps textures by number.
- **Rzip ("1173") is mostly gone.** The archive's LZX layer compresses the files. Still, Pipes, G5 Building, Sewers, Base and Car Park have rzip rooms and sections, and Ravine has one rzip part. The engine inflates a bg block only if it starts with `11 73`, so **our writer always writes raw data**, and the reader inflates (`pdmap/rzip.py`). Tiles, pads and setup are stored raw.

## Layout rules found by the round trip (not obvious from the decomp)
- **Vertex = 12 bytes:** s16 x, y, z (relative to the room's pos); u8 flags; u8 colour; s16 s, t. The colour byte is a BYTE offset into the colours the last G_COL loaded (index × 4). Vanilla G_COL has w0 = `07000000` (no count): it loads from the offset onward.
- **Room gfx block order:**
  1. the 0x18-byte header
  2. the blocks (0x14 each)
  3. the parent plane coords (24 bytes each)
  4. zero-pad to 8, then an **empty display list** (`B8000000 00000000`)
  5. the vertices
  6. the colours (8-aligned)
  7. the display lists, back to back
- **Quirks to tolerate:**
  - A few vanilla rooms have 4 stray bytes after the vertices, which shifts everything after them by 4. The reader keeps such gaps; new rooms use 8-alignment.
  - Display lists can have leftover commands after their G_ENDDL. The engine copies "up to the next list", so they belong to the block.
  - **Orphan blocks:** leaf blocks that neither tree links to, sometimes pointing into other rooms. Only blocks reachable from `opablocks`/`xlublocks` are drawn.
- **Primary data order:**
  1. the 6-word header
  2. the room table (dummy 0, rooms 1..N-1, a sentinel whose address is the end of the last room, then an all-zero entry)
  3. the lights, 0x22 each, padded to 4
  4. the bg commands (every arena: just END, 8 bytes)
  5. the portals and the portal vertex groups

  The block is 4-aligned. A room's address = 0x0F000000 + its offset counted from the start of the inflated primary data. Stored raw, the rooms simply follow the primary data in the file.
- **roomcount** = the number of non-zero room-table entries from index 1. Real rooms are 1..roomcount-1, and entry roomcount is the end sentinel.
- **Lights:** only Ruins has any (15). Every other arena uses `light_min/max` and vertex colours only.
- **Tiles** (round-trip exact):
  - Each tile's six "extreme" bytes are the indices of the vertices with min x, y, z and max x, y, z (the first one wins on ties).
  - The file is padded to 16 bytes.
  - Vanilla flags:
    - walls `0x1C` (WALL | BLOCK_SIGHT | BLOCK_SHOOT)
    - floors `0x1B` (FLOOR1 | FLOOR2 | BLOCK_SIGHT | BLOCK_SHOOT)
    - stairs `0x201B` (+ STEP)
    - floors with an AI flag `0x81B`
    - ladders `0x44` / `0x5C` / `0x5E`
- **Pads** (round-trip exact even when the flags are derived from the values, as the decomp's `mkpads` does):
  - Every vanilla pad stores room `0x3FF`, which means "find the room at load".
  - The waypoint neighbour values carry flag bits 0x8000/0x4000; the index is `value & 0x3FFF`.
  - **Waypoints per room:** the game counts a room's waypoints in a u8 (struct room +0x09), which wraps past 255. No vanilla room comes close, but Spires' atria have 283–433. With the wrapped count, the closest-waypoint lookup (sub_821EF0F8) missed most of a room's waypoints and simulants got stuck under ramps and roofs. `src/pd_waypoints.h` keeps a u16 count of its own and puts it in the register wherever the game reads the u8, so maps no longer need a limit.

## Stage numbers and free slots (XBLA `g_Stages` 0x825C2790, 61 × 0x38)
- **Stage NUMBERS** are the entry's +0x00 field: N64 `STAGE_*`, as in `g_MpSetup+17`. They differ from the table index in the decomp's comments. Arenas:

| Arena | Stage |
|---|---|
| Ravine | 0x17 |
| Complex | 0x1F |
| G5 Building | 0x20 |
| Temple | 0x25 |
| Pipes | 0x29 |
| Skedar | 0x32 |
| Base | 0x39 |
| Area 52 | 0x3B |
| Warehouse | 0x3C |
| Car Park | 0x3D |
| Ruins | 0x41 |
| Sewers | 0x42 |
| Felicity | 0x43 |
| Fortress | 0x44 |
| Villa | 0x45 |
| Grid | 0x47 |

- **Free slots** (`pdmap/stages.py FREE_SLOTS`): test stages whose files are all stubs (bg 504 B, pads 48 B, tiles 624 B), each with files of its own and scale 1:

| Stage | bg | tiles | pads | setup | mp setup |
|---|---|---|---|---|---|
| **0x3A** (MP2) | 0x2A | 0x1E8 | 0x1E7 | 0x1E5 | 0x1E6 |
| 0x3E, 0x3F, 0x40, 0x46, 0x48–0x4B | see `stages.py` | | | | |

- **Avoid:**
  - 0x24 and 0x2B (they share files)
  - 0x36 (world scale 0.1)
  - 0x4C (bg→gfx scale 0.5)
  - 0x18/0x1A/0x23/0x28/0x4D/0x4E/0x50: they work too, but they're kept in reserve

**A room's vertices must stay under 64 KB** (5461 vertices of 12 bytes). Past that the game draws garbage: stretched, untextured triangles that use the room's first vertices in place of the later ones, so an offset is 16-bit somewhere between the display list (24-bit offsets) and the draw. Found on Spires (2026-12-04): the atria had 5500 to 7171 vertices; with `Map(cell=360)` (bigger lighting pieces) they're at 3100 to 4300 and draw cleanly. `build.py` warns when a room passes the limit.

**A frame holds at most 16,666 triangles** (2027-01-01, the Tower). Everything of the N64 kind that is in view (rooms, effects) goes through `sub_8226BA00` one triangle at a time, into an index list of 50,000 corners; `sub_8226BBC0` keeps the vertices, also 50,000. Each only logs `tw/td trap hit (type 22)` when it is full and writes on beyond the end. The flood of log lines (tens of thousands a second) is also slow: 7 to 50 fps. From one place a player saw up to 87% of the Tower, so an open map should stay below about 15,500 in all: `build.py` reports the number and warns. The same check is what many Argos spiders ran into.

## Engine addresses for the mechanics (XBLA)
- **Falling and gravity:** the walk tick `sub_821032A0` (N64 bondwalk.c ~953). Player fields:
  - +116 `vv_manground` (feet height)
  - +120 `vv_ground`
  - +124/+128/+132 `bdeltapos` (+128 = vertical speed in units per 60 Hz frame, negative = falling)

  The fall code runs while `vv_manground > vv_ground`: `newfall = fall - g_Vars+76 (lvupdate60freal) * gravity`.
  - Gravity is the f32 at 0x82002C7C (0.2778); the debug turbo value is at 0x82002C80.
  - **At 0x821039C0, f13 = gravity and r11 = the current player.** The new fall speed is computed at 0x821039C8. A midasm hook at 0x821039C0 that scales f13 gives low gravity.
  - A **jump pad** sets +128 to an upward speed and lifts +116 one unit above the ground, so the fall code takes over.
  - Falling for more than 4 s kills the player (N64 `TICKS(240)`), so arcs must stay shorter.
  - The sideways push tops out at about 11.7 units per 60th (Spires R4: asking for 12.8 or 14 flew the same ~1890 units in 161 frames). A jump longer than about 1500 units needs a longer flight, i.e. a higher apex: Spires' roof pads fly 1950 with an apex of 1150 (182 frames). One host crash (lr 0x820D8644, in sub_820D8548) happened once during that work and didn't come back on the next run.
- **DIE floors:** a player dies when standing within 20 units of a DIE tile (N64 bondwalk.c:945); this also applies to AI chrs and hoverbikes.
- **Still open:**
  - the env (fog/sky) choice for a stage number (N64 `env_choose_and_apply`, env.c:302; step 5)
  - a chr position setter for bots crossing teleporters (step 6)

  Without an env entry, a custom stage gets the default no-fog sky (stage −1 entry, sky `0x001040`).

## Design metrics: liked vs disliked arenas
`tools/maps/metrics.py` (definitions are in its docstring):

| Arena | Taste | Floor m² | Levels | Rooms | m²/room | Clear m | Tight % | Path med | Path max | Dead ends % | Loops/10 | Light | Dark % |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| G5 Building | liked | 1014 | 4 | 35 | 29 | 1.4 | 56 | 37 | 80 | 8 | 3.3 | 26 | 72 |
| Warehouse | liked | 2594 | 3 | 48 | 54 | 1.4 | 54 | 61 | 106 | 0 | 4.5 | 49 | 19 |
| Grid | liked | 1340 | 2 | 32 | 42 | 1.0 | 63 | 43 | 81 | 13 | 3.0 | 63 | 24 |
| Area 52 | liked | 3445 | 2 | 41 | 84 | 1.9 | 28 | 62 | 127 | 5 | 3.2 | 57 | 22 |
| Felicity | liked | 1438 | 2 | 39 | 37 | 1.0 | 79 | 33 | 84 | 24 | 2.6 | 45 | 35 |
| Fortress | liked | 4721 | 4 | 118 | 40 | 1.6 | 39 | 50 | 86 | 0 | 6.2 | 31 | 56 |
| Villa | liked | 3192 | 4 | 70 | 46 | 1.5 | 39 | 80 | 128 | 3 | 4.7 | 52 | 19 |
| Temple | liked | 3150 | 4 | 25 | 126 | 1.5 | 11 | 54 | 104 | 0 | 4.4 | 34 | 70 |
| Complex | liked | 1105 | 2 | 44 | 25 | 0.9 | 69 | 42 | 75 | 10 | 6.0 | 58 | 11 |
| **liked mean** | | **2444** | **3** | **50** | **54** | **1.4** | **49** | **51** | **97** | **7** | **4.2** | **46** | **37** |
| Skedar | ok | 4371 | 3 | 66 | 66 | 1.8 | 36 | 67 | 145 | 4 | 3.8 | 59 | 25 |
| Ravine | ok | 3869 | 5 | 41 | 94 | 2.9 | 20 | 61 | 100 | 3 | 3.1 | 33 | 52 |
| Pipes | disliked | 2122 | 4 | 76 | 28 | 1.4 | 52 | 41 | 75 | 8 | 7.5 | 45 | 20 |
| Sewers | disliked | 1079 | 3 | 85 | 13 | 0.7 | 87 | 40 | 69 | 0 | 3.7 | 50 | 17 |
| Ruins | disliked | 1772 | 3 | 103 | 17 | 1.2 | 63 | 59 | 108 | 0 | 3.6 | 52 | 19 |
| Base | disliked | 2252 | 4 | 52 | 43 | 1.3 | 52 | 58 | 115 | 0 | 8.0 | 47 | 32 |
| Car Park | disliked | 2779 | 6 | 40 | 70 | 2.2 | 27 | 58 | 97 | 0 | 8.6 | 33 | 51 |
| **disliked mean** | | **2001** | **4** | **71** | **34** | **1.3** | **56** | **51** | **93** | **2** | **6.3** | **45** | **28** |

**What the numbers say:**
- **Size is not the problem.** The disliked maps are no bigger by floor area or spawn distances. Car Park's dislike is about its six repetitive levels, not its area.
- **The disliked maps are chopped up:** 34 m² of floor per room on average, against 54. Sewers (13) and Ruins (17) are the extremes: small cells and twisting passages.
- **The disliked maps have too many alternative paths:** 6.3 loops per 10 waypoint groups against 4.2. Base (8.0), Car Park (8.6) and Pipes (7.5) read as mazes.
- **Dead ends aren't disliked as such.** Felicity has the most (24%).
- **Vertex lighting doesn't separate them.** The darkness of Sewers, Pipes and Ruins is in their textures and fog, which these numbers don't see. G5 and Temple are vertex-dark and liked.
- **Corridor share ("tight %") doesn't separate them either.**

**Targets for our maps** (the liked range, with the disliked signals avoided):

| Metric | Target | Why |
|---|---|---|
| Floor area | 1,000–3,500 m² | the pilot may be smaller |
| Levels | 2–4 | each joined by at least 2 routes |
| Floor per room | ≥ 30 m², never < 20 | room = visibility cell, so mostly open spaces with few, large cells |
| Loops per 10 groups | 2.5–6 | some alternatives, not a maze |
| Spawns | 12 | the vanilla count, except G5/Complex/Pipes |
| Spawn routes | median 33–62 m, max 75–128 m | |
| Readability | not measured | bright, distinct-looking textures, a landmark per area (the guidelines in the plan) |

## Engine mechanics (step 5, 2026-12-01)
Setup objects are vanilla commands copied byte for byte, with the pad, model and flags patched (`tools/maps/pdmap/objects.py`). Their command lengths come from the jump table of `sub_821FD198` at 0x821FD1CC, which maps each type to `li r3, <words>`.

| Mechanic | Template | Notes |
|---|---|---|
| Sliding door | Grid's door, model 0x81, 55 words | Needs three changes: clear **sibling** (+0xBC; Grid's door is half of a double door, and a stale sibling index crashed the game on load); clear **keyflags** (+0x74 = 0x2000 asks for a key, which the game checks even for automatic doors); add DOORFLAG_AUTOMATIC 0x10 (+0x70) and OBJFLAG_DOOR_HASPORTAL 0x10000000. |
| Laser beam | a solo stage's laser (stage 0x27, model 0x9C) | Door type 11, door flags 0xC00 (damage on contact, unblockable). A gate is 4 beams stacked across a doorway. The waypoints treat it as a wall. |
| Glass | Grid's glass, model 4, flags 0x04000B62 | Breakable. |
| Lift | Base's lift, model 0x2E | Plus a tag (objtype 0x16, `tagnum`, relative command offset 1) and `activate_lift(n, tag)` in AI list 0x1001. The bots need four waypoints in a chain: wait (0x1405) – on (0x1805) – on – wait, each with the lift number. |

**Pads** place and size objects. The bbox is in pad axes: x = up × look, y = up, z = look.
- Doors and lasers: the thickness is on x and the width on up.
- Glass: the width is on x and the thickness on up.
- The door pad must lie inside a room, at floor height, in the wall plane. The game finds the door's portal by a line along x through the pad's centre.

**Ladders, manual doors, flat glass (2026-12-03, the Atrium rework):**
- Ladders (Warehouse's, copied): a vertical quad of collision tile with flags 0x5E (LADDER 0x40 | BLOCK_SHOOT | BLOCK_SIGHT | WALL | FLOOR2), a few units in front of a wall, and a drawn quad on the same plane with texture 0xE3 (rails and a rung on a transparent background), mapped at 0.64 texels per unit from the ladder's edge (one texture width across 100 units, a rung every 50). Walking into it climbs it; at the top the player steps forward onto the floor behind. Vanilla links a waypoint at the foot to one at the top, both ways, and the simulants climb.
- A sliding door without DOORFLAG_AUTOMATIC opens with Use (A on a pad, E on the keyboard). Grid's door takes a few seconds to open. The simulants open such doors.
- Grid's glass object lies flat when its pad's up (the pane's thickness) is (0, 1, 0) and its look is horizontal: a tinted see-through skylight that breaks when shot. It needs no portal.
- Breakable glass in a window takes several Falcon shots (3 not enough, 8 enough); once broken the opening is passable.

**Open sides, glass floors, sticky doors, 3-stop lifts (2026-12-04, Spires step 1; spike map and `spires-spike` scenarios):**
- **Open sides** (`Map.room(open_sides="ns")`): the wall is left out and replaced by an invisible collision quad with tile flags WALL (0x04) only, without BLOCK_SIGHT or BLOCK_SHOOT. The player stops 30 units short of it, the sky shows through it, and shots pass through it.
- **Grid's glass floor** is not its window glass. It is the same glass command (type 0x2A, 24 words) with **model 0xE3** and **flags 0x04000068** (OBJFLAG_00000008 | YTOPADBOUNDS | ZTOPADBOUNDS). There are 9 panes of 333 x 333 in a 3 x 3 grid. Each pad has up = (0, 0, -1) and look = (0, 1, 0), so x is the width, the pad's y runs along -z, and the bbox z (zero thick, at -133) puts the pane 133 below the pad. Without XTOPADBOUNDS (0x10) the setup code (N64 setup.c) keeps the model's own width; we add it, and a 5 m pane stretches without gaps. Players stand on it, walk across it, and fall through when it is shot out (8 Falcon shots from above). The waypoints don't see objects, so pdmap adds the panes (merged into rows) as floors for the bots only, with no tiles. The simulants cross it.
- **Ruins' doors** (mp_setupmp9.c: model 0x6E, double doors) differ from Grid's door in model, speed (accel/decel 0x2AAA instead of 0x1AAAA, max speed 0x2C5 instead of 0xCCC), autoclose (300 instead of 600), sound type (+0xC6 = 4) and **flags3 0x4 = OBJFLAG3_DOOR_STICKY**. The flag alone makes a door "rusty". In N64 door_calc_intended_frac, a sticky door that is opening or closing has, on frames where `lvframenum % (random() % 64 + 30) == 0`, its speed zeroed, sparks made, and half the time its mode set to IDLE: it stops and needs another push. `Map.door(rusty=True)` is Grid's manual door plus this flag. In the spike test, 2 of 6 tries left the door shut after Use and 3 s. Host and client showed the same door state on every try.
- **Lifts with 3 stops**: Ravine's lift (mp_setuparec.c, model RAVINELIFT) has stop pads 0xBC, 0xBB, 0xBA. Its bots' pads: one ON pad (flags 0x1985 = AIONLIFT | AIWALKDIRECT | ...) per stop, all linked to each other, and one WAIT pad (0x1585, AIWAITLIFT) per stop, linked to its own ON pad and to the floor around it. `Map.lift(rooms, x, z)` builds 2 to 4 stops this way. Base's lift model stops at each floor and runs bottom-middle-top-middle-bottom; the simulants ride it between all three levels.
- **Grid's enclosed elevator** (`Map.elevator`, R7 spike 2026-12-05): a tag (type 0x16), the lift (type 0x30, cab model 0xE5, flags 0x035204E8, pad bbox x ±132, y 0..225, z ±150, doors[4] at +0x64 as relative indices), two door halves a stop (model 0x81, flags 0x04000400, siblings +0xBC = 1 / −1, pads 55 up and 159 from the cab's centre, up pointing to the middle) and one link (type 0x13) per half. How it behaves (N64 lift_tick and door_call_lift, the same in XBLA): the cab cycles between its stops by itself, leaving as soon as its doors are closed; on arrival the doors open by themselves and close again about 5 s later (autoclose 300). Use on a stop's door calls the cab there unless someone is inside; it arrives and opens 5-6 s later. Use on a door that is open closes it. **A player touching a lift door blocks it**: the halves can't slide through him, so a door you push against stays shut, or stuck a little open, and the cab waits. Stand about 1 m back and walk in once it opens.
- **Area 52's automatic double door** (`Map.door(a52=True)`): two halves, model 0x1A (door flags 0x10 automatic, sibling +1) above 0x19 (sibling −1), door type 4, OBJFLAG_DOOR_HASPORTAL; both pads where the halves meet (mid-height), look +y and −y. The top half rises and the bottom one sinks. It opens for players and bots and shuts its portal.
- **A lift without doors doesn't wait at its stops** (N64 lift_tick: at its aim stop with no door, it picks the next stop at once). Base's platform as an outside lift (Spires R11) bounces between its stops: a player steps on as it arrives, and holds forward on the way up to step off into a doorway as the floor lines up. Several doorless lifts started together stay in step. A lift's prop sits at its stop's floor (+14 at the bottom, −3 at the top, as `lifts` logs it).
- **Ladders up through a hatch**: the climber faces the wall. Where the wall stops at the top (an open tower top), he walks straight over its edge; where the wall goes on up (a parapet, or the end buildings' outer walls), he stops at the top standing in the hatch, and can turn and step off. A hatch 140 deep from the wall let a player who stepped off fall back down it now and then; 100 deep works.

**Turned glass, slabs, doorless elevator rooms, invincible glass (2026-12-15/16, Tower step 1; probe map `tools/test-scripts/tower-probe/zz_tower_probe.py`, scenarios `tower-probe`, `-b` .. `-e`):**
- **A glass floor pane turned about y** (`Map.glass_strip`): Grid's glass floor pad with its up vector turned, so the pad's x runs along the strip. A 45 degree pane 45 m long, spanning two rooms, is drawn from both, is walkable end to end at the ledges' height, and breaks when shot (the player on it falls). The bots walk across it (2 MeatSims: one crossed it end to end).
- **A slab turned 45 degrees cut across two rooms** (`Map.place_slab`): walkable across the cut, its sides are walls, no flicker at the cut. Bots that try to step from a ledge onto a slab end left 115 units off it fall: keep slabs touching what they join.
- **Grid's elevator through a doorless room** (`Map.elevator(sides=[..., None, ...])`): the cab passes the room between its stops; the shaft is closed there.
- **A doorless lift with 4 stops** (`Map.lift_at`) runs bottom to top and back without pausing at the middle stops (as all doorless lifts).
- **OBJFLAG_INVINCIBLE (0x4) on glass is no bulletproof glass.** The pane takes no visible damage, but after a few shots it loses its collision: a player standing on a floor pane falls through (from above, about 4 Falcon shots, and also when shot from the ledge beside it), and walking onto it later he falls again; an upright pane that stopped a player at x 1730 before being shot lets him walk through after 8 shots. Glass's collision is dropped by the damage code apart from the break effect, so a solid bulletproof pane would need a C++ hook (`obj_damage`'s glass branch at 0x82220CF0).
- **Bots on ladders** (Spires R12 bot runs): the simulants climbed the ladders whose top is stepped off forwards, and stalled on the others: at the foot of a ladder on a wall that goes on up (its top waypoint was behind the climber), or up a tower they had climbed by walking into its ladder while fetching a weapon at its foot, where no waypoint led down. The end buildings' ladders now stand on a post under the hatch's inner edge, facing the outer wall, so the climber steps forward off the slab onto the roof; the towers' ladders give the bots only a one-way drop link from the top to the foot (`ladder(bots="down")`). A bot that can see a player through glass it can't get past (no weapon to break it) may stand at the glass for a long time.
- **Waypoints and glass windows**: a glazed window's sill (the floor of its tunnel through the wall) got waypoints linked to the floors on both sides, and the bots walked into the glass to reach them. pdmap now leaves the sills out and treats the glass as a blocker for links.
- **Momentum after a teleport**: a player who walks onto a teleporter keeps moving at the other end. Leave 2 m or more in front of the arrival point before an edge.

**Glass floor rooms and the light transfer table (2026-12-16, Tower step 3; scenario `custom-tower-rings`):**
- **A glass floor pane gets its room from the builder.** With the room left for the game to find at load (pad room 0x3FF), panes lying 20 over a level boundary (the Tower's ring 2) got the room *below*: the game registers a pane only in the rooms its flat box reaches from that room through portals (`obj_find_rooms`, `bg_find_entered_rooms`), so never back up, and a player standing on it, in the rooms above, wasn't held by it and fell through. `build.py` now writes the room of the pane's level into its pad (`glass_floor_room`). Diagnosed with the test pipe's `ground x y z <last room>` (the floor each room alone sees below a point): the E pieces showed up only in `arena1-air` rooms, the W pieces in `hall2-air` ones.
- **Maps whose rooms all see each other need light padding rooms.** At load `lights_reset_2` packs each room's row of the room-to-room light transfer table into a scratch buffer, one row of g_NumRooms bytes per room (func0f177a54: a byte per non-zero entry, 2 per run of zeros, 2 to end). A row with many neighbours mixed with rooms it doesn't reach takes more than g_NumRooms bytes and runs into the next row, which is packed next and overwrites its end, so that room's list names rooms that don't exist. A shot's muzzle flash marks the listed rooms (`g_Rooms[n].flags |= ROOMFLAG_BRIGHTNESS_DIRTY_TEMP`, dlights.c), and the write to `g_Rooms[51]` (the Tower had 31 rooms) landed in the rooms' portal lists right after g_Rooms (entry 234, portal 82 became 0x452 = 1106). Seconds or minutes later, when the camera's portal traversal reached that room, `bg_get_portal_screen_bbox` read a portal past the table and the game crashed: lr 0x820D179C (writing 0x70190000, in portal_convert_coordinates sub_820D16F8) or lr 0x820D8644 (NULL+8, in sub_820D8548). It hit the client in 6 of 18 Tower runs, the host now and then, usually after shooting; Spires' single host crash at 0x820D8644 was most likely the same. Vanilla rows are mostly zeros and fit. Fix: `build.py` appends empty rooms (half as many as the real ones, +4), 40-unit boxes 20000 below the map with no openings and no waypoints: every row gets longer but packs no longer (a row's trailing zeros aren't stored). XBLA addresses: g_BgPortals pointer 0x82629328, g_PortalCameraCache 0x8262932C, g_Rooms 0x82629620 (140 bytes a room), g_RoomPortals 0x82629638, g_PortalXluFracs 0x82629E94, g_BgQueue 0x82648BF8, bg_add_to_queue sub_820D5AB0, the room traversal sub_820DB3C8, portal_set_xlu_frac sub_820E8BD0 / frac2 sub_820E8B90. The test pipe's `portals [tag]` checks the portal table and the rooms' portal lists.

**The sky (solved 2026-12-03):** XBLA doesn't draw the N64 sky from the env tables. Its sky renderer (sub_8223B0C8, which still holds the N64 "sky appears to cover two opposite corners" string) takes the classic path only when the byte at 0x82656744 is set. Otherwise it draws the remastered skybox that the pointer at 0x82644720 points to (one or two models, sub_82238A68 / sub_822390E0). lv_init (sub_8218A528) sets that pointer once per level: sub_8223AF80 stores the stage at 0x826446A4, then stores the result of sub_822397C8, a switch on the stage number (9 to 79, jump table 0x822397EC), at 0x8223AFC8. There are 9 skyboxes (0x825E9F58 to 0x825E9F98, 8 bytes apart). 36 stages fall to the default 0x82644750 (no model = black), our custom slots among them.

Experiments (Villa's own files as a custom map, from the same open-air point):
- On Villa's stage the sky is blue; on a custom slot it is black.
- Copying Villa's no-fog env entry into the slot's entry before the level loads: the live env then matches Villa's, and the sky is still black. Zeroing the env sky on Villa mid-match changes nothing either. The env is not what decides the XBLA sky.
- Fix: a hook at 0x8223AFC8 (PdMapSky) replaces the skybox with the one sub_822397C8 gives for the map's `sky = <stage>`. The sky then draws, identical to Villa's, on both PCs.

| Skybox | Look | Stages |
|---|---|---|
| 0x825E9F58 | bright day: sun glare, blue, a few stars (one model) | 0x16 0x2A 0x32 |
| 0x825E9F60 | space night: a dark starfield, faint green aurora and nebula, nothing on the horizon | 0x34 |
| 0x825E9F68 | orange sunset clouds | 0x1C |
| 0x825E9F70 | storm clouds with a break of light | 0x31 |
| 0x825E9F78 | grey storm clouds | 0x21 0x27 |
| 0x825E9F80 | dark reddish night clouds | 0x09 0x19 0x2F 0x35 0x3B |
| 0x825E9F88 | brown smoggy overcast | 0x17 0x1D 0x1F 0x20 0x29 0x39 0x3C 0x3D 0x41-0x44 0x47 |
| 0x825E9F90 | clear starry night, with a moon and a city skyline in its texture | 0x22 0x30 0x37 |
| 0x825E9F98 | blue day with clouds | 0x25 0x26 0x2C 0x2D 0x45 0x4F |

Map scripts pick one with `MAP.sky = "<name>"` (pdmap/geom.py SKIES).

**Moving platforms, drop links (2026-12-04, Spires refinement R1; test map `zz-shuttle`, scenarios in `tools/debug-bank/spires-scenarios/`):**
- **Base's lift needs XTOPADBOUNDS.** Its flags (0x835204E8) fit the model to the pad's y and z extents only. Along x the platform sat about 70 units off its pad: a sideways platform stopped short of the deck it should meet, and a lift's platform stuck out of its hole on one side. With OBJFLAG_XTOPADBOUNDS (0x10) added, the platform is fitted to the pad's box on all three axes, so any size works (`Map.shuttle(size=)`).
- **A lift moves along the straight line between its stop pads, sideways too.** Stops at the same height with different x: the platform shuttles back and forth (about a 6 s cycle over 3.6 m).
- **The bots ride a sideways platform, but players aren't carried sideways.** A tracked player on it rose with it (the stops were at different heights) but kept the same x while it slid away, then fell. The engine only carries a player up and down. With both stops at the same height, the bots also walked into the gap while the platform was away.
- **A lift in a gap** works for both: a platform as big as the gap, rising between the heights of the two bridge halves. In 10 walk-on tries, 7 ended on the far deck; the rest walked in while the platform was up, or had just died. In 90 s of bots, one bot fell once.
- **Drop links** (`Map.drop`, a one-way waypoint link off an edge, like a teleporter's): the bots spawned on a ledge whose only way down is the drop, and they came down onto the deck.

## Atmosphere (arena refresh step 4, 2026-12-19)

Probes (TEMP_ATMO, scenarios atmo-probe, atmo-live, atmo-flash) on Villa (0x2C) and Complex (0x1F) for the map atmospheres. What changes how a stage looks:

| Lever | Where | Verdict |
|---|---|---|
| Room brightness | `lights_set_for_room` sub_821519C8, the brightness (r3) at 0x821519F0; the room is r29 | Darkens only LIT geometry (the Villa cellar's rock), not the vertex-coloured BG (the house): no use for a whole-map darkness |
| Room light colour | the Lights1 it builds at r31 (ambient bytes 0-2/4-6, diffuse 8-10/12-14), before 0x82151AA0 | No visible change |
| Room colour floats | room+116/120/124 (`g_Rooms` at *0x82629620, 140 B a room), set by lights_tick sub_821529D8 from the brightness | No visible change on the BG |
| Object shade colour | FogCol (r9+6080..6092, RGBA floats), written by sub_822653B8 before 0x822672C4 | **Works**: objects, characters' guns, pickups and the first-person gun blend toward the RGB by A |
| Sky | `PdMapSky` (0x8223AFC8): any stage takes a donor stage's skybox | **Works** on vanilla and solo stages |
| Fog at level load | env_choose_and_apply sub_820DCE20(stage r3, allowoverride r4); fog table 0x825C1288, 44 B entries | **Works**: a donor stage's env, or our own entry |
| Live fog | the live env at 0x825C1180 | **Works, read every frame**: fog can change during a match |

- **Fog table entry** (N64 envtype1): s16 stage at +0, s16 near/far at +2/+4, s16 fogmin/fogmax (0-1000) at +0x0C/+0x0E, u8 r, g, b at +0x10. A fogmax past 1000 means no visible fog (Villa: 981..1047, sky blue). Entries with stage + 900 (0x3A5, 0x3AF) are override variants, found only with allowoverride set. Deep Sea's override entry (0x3AF, entry 6 at 0x825C1390) is never used in multiplayer, so it can hold our own values: write it, then call with stage 0x2B and allowoverride 1. That works on stages with no fog entry too (Complex).
- **Live env** (0x825C1180): f32 fog min/max at +0/+4, as (table value + 1000) / 2 (Villa 990.5/1023.5), u8 r, g, b at +8. Min 978 = light distance fog, 900 = heavy, 700 = very heavy, 0 = the whole view in the fog colour.
- **The fog is distance fog on the BG only.** The skybox isn't fogged (an atmosphere swaps it too), and objects aren't fogged: they keep their own shading (a couch glows in black fog). An atmosphere darkens them with the object shade colour.
- **Gunfire light:** the s16 `br_flash` of a room (room+82) jumps to about 57 at a shot and falls by 8 a frame; an explosion gives more. Thinning the fog of the player's room by it lights the room for a moment (Blackout).
  - The lighting mod tried a Gunfire Light for every atmosphere: the fog turned round (start past end) in a warm colour. It was removed (not visible, `tools/debug-bank/lighting-gunfire.cpp`). The fog depth climbs steeply, about 970 at 5 m, so a fog-made light is either faint or a flat wash.
- **Stage Looks** (lighting mod, `pd_light_looks`, host): with no atmosphere, each vanilla or solo arena in `pd::atmo::kStageLooks` gets a far haze in its sky's colour, through our fog entry and the live env. Objects get a light shade over the room's own; the game's object fog, far stronger than the walls' haze, is skipped (`PdHookObjectFog`). Stages with their own fog entry and the custom maps (their light is baked) are skipped.
- **Skyboxes for the presets** (table above): orange sunset (0x1C) for Dusk, the space night (0x34) for Night and Blackout, grey storm clouds (0x21) for Fog. The clear starry night (0x30) was used at first, but its skyline looks out of place on Villa. The skyline is in its texture: blanking its second model (0x825E9F94) leaves it. The dark reddish night (0x19) has a bright red horizon. A skybox entry is two pointers to model descriptions (the bright day's second is 0), 0x825E9F58 to 0x825E9F98.
