# Stage files: what the custom maps exporter needs to know

Research for the custom maps mod (`docs/plans/custom-maps.md`), step 0, 2026-12-01.
The readers and writers are in `tools/maps/pdmap/`. `tools/maps/check_vanilla.py` checks them against the 16 vanilla arenas, and `tools/maps/metrics.py` measures those arenas.

## How to get the vanilla files
```
tools\models\pdunpack\pdunpack.exe pack game\DataFiles\PackedSegFile all C:\pd-unpack\files
python -I tools\maps\check_vanilla.py C:\pd-unpack\files
python -I tools\maps\metrics.py C:\pd-unpack\files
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

**The sky:** the no-fog table (0x825C14F0, 0x38 bytes per stage) has entries for all our slots, and a runtime patch of the slot's entry does land in memory. But even a copy of Villa's whole entry leaves the sky black on our slots: XBLA doesn't draw the sky from that table there. Custom maps therefore keep ceilings everywhere (open to the sky = black). The fog table is at 0x825C12B4 (0x2C bytes per entry).
