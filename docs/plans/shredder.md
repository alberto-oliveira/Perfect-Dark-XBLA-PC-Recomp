# The Shredder (replaces the Carom LX)

## Context

A friend noticed that the Carom LX plays like the Shredder from Turok 2. This mod turns it into that weapon: a futuristic shotgun with two kinds of ricocheting shot, its own model made from scratch in Blender, and blue beams that make a round energy wave wherever they hit a surface. Unlike the Carom, whose shots grow stronger with each bounce, the Shredder's grow **weaker**.

## How it plays

| | 1st function: Explosive shell | 2nd function: Normal shell |
|---|---|---|
| Shot | One strong beam that ricochets until its energy is gone | One beam; where it hits a surface it splits into 8 smaller, weaker shards, and each ricochets on its own |
| Direct hit (full health = 8) | 4.5: two hits kill | 3 |
| After ricochets | -25% per bounce, up to 8 bounces | Shards 1.0 each, -35% per bounce, up to 5 bounces |
| Cost | 2 shells | 1 shell |

- **Only the beams hurt.** The energy wave is a visual effect.
- **Ammo:** the Shotgun's shells, 9-shell clip, reload and pump. With 1 shell left, the explosive function reloads instead of firing.
- **Kept from the Carom:** ricochets can hit the shooter. A beam that hits a player stops there and doesn't split.
- **Gone:** the damage growth, the "kills after N bounces" rule and the Stream.
- **Simulants** use both functions.
- All numbers are host settings (`pd_shred_*`, also in F8). Beam colour, width and length, and wave size, are each player's own.

## The look of the shot

**The Mauler's bolt in blue, not the Laser's stripe.** What the game's textures show:

| Beam | Texture | Shape |
|---|---|---|
| Mauler, Callisto, Phoenix, Reaper, Farsight | 0x085A, **all the same one** | Comet: bright rounded head, tapering tail, soft glow. Green |
| Cyclone | 0x0007 | The same comet, **already blue** |
| Laser (the Carom's) | 0x0009 | Flat stripe, the same along its whole length: the look you don't like |

- The Mauler and Callisto differ only in size (the Mauler's grows as it charges), so "Callisto with some scaling" and "Mauler" are the same starting point.
- Tinting can't make the green one blue: a tint multiplies, and pure green times blue is black. So the blue has to be in the texture.
- **Three candidates**, each at several lengths and widths, screenshotted side by side in step 2:
  - **A (my pick to start):** the Cyclone's blue comet at the Mauler's scale and longer. No new files.
  - **B:** the Mauler's texture recoloured to a deeper, electric blue, in a slot of our own. Better if A looks too pale or see-through (the game draws the Cyclone's at half opacity).
  - **C:** B with a longer, whiter core, if stretching makes the comet look thin.
- I show you the screenshots and go on with the best one. `pd_shred_beam_look` in F8 switches between them, so you can choose while playing.

The rest of the look:

- **Movement:** a constant speed, so you can follow the beam around a room. Shards are thinner and shorter. Beams get dimmer as they lose energy.
- **Around corners:** today each bounce is a separate streak that waits for the one before. The new beam is one comet bent over the wall: its tail is still arriving while its head leaves. This needs our own drawing code, the same as the wave's; if that fails, each stretch is its own comet.
- **Energy wave:** a ring lying flat on the surface that expands and fades in about 0.4 s, in the beam's colour. Large for the explosive beam, small for shards, smaller with each bounce.
- **Muzzle flash:** blue.

## Proven and new

| Piece | Status |
|---|---|
| Ricochets off any visible wall, hits, frag credit, host rules | Proven (Carom LX) |
| Own copies of a gun's functions and ammo (`src/pd_weapon_tuning.h`), messages to every PC (`src/pd_net_msg.h`) | Proven (Chronos, Drone) |
| Gun modelled and baked in Blender | Proven (Gemini) |
| **The energy wave**: our own textured ring drawn in the world | **New: probe first.** Fallback: a ring of 16 short beams |
| **Shotgun as the base** (the Carom's was the Laser), 2 shells per shot | **New: probe first** |
| Splitting into shards, identical on every PC | New, low risk |

## How it works (code)

- **`src/pd_shredder.h` (new, header-only):** rules, energy loss, shard pattern, trails, waves, messages.
- **`src/pd_ricochet.h`:** keeps only the shared geometry (`Vec`, `Reflect`, `SegmentDistance2`), because other weapons use it. The wall finders in `src/main.cpp` (`RicoFirstWall`, `RicoFindWallVisible`, `FirstChr`) are reused as they are.
- **Registry (`src/pd_custom_weapons.h`):** the Carom's entry becomes the Shredder: same number 0x52, name text 0x4CE5, function bit and model number 0x116; base and look become the Shotgun (19).
- **One shot, not six:** the game fires 6 pellets only when the weapon number is exactly 19 (`0x821FCB88`). Ours is 0x52, so it should fire one; the probe confirms it.
- **Ricochets become live projectiles.** Each has a position, direction, energy and recent path, and finds its next wall when it gets there. The Carom's 64 beams, reserved at firing time, would run out with 8 shards bouncing 5 times.
- **Same picture on every PC:** the shooter's PC (the host for simulants) sends one message per shot: first wall point, its normal, direction, function and a seed for the shards. Every PC then follows the same paths. Only the shooter's PC deals damage.
- **Settings:** `pd_rico_*` is replaced by `pd_shred_*` in `src/pd_weapon_settings.h` and `packaging/mod_settings.toml` (the release's 15 bounces and kill rule go).

## The model

**Not a copy: the Shredder as a Perfect Dark gun.** Recognisable at a glance, but built and painted like the guns next to it.

| Kept from the Shredder (what makes it recognisable) | Free to change for Perfect Dark |
|---|---|
| Large angular housing at the front, heavier than the rear | Proportions, so it sits well in Joanna's hands and on screen |
| Olive panels in a dark metal frame with bright edges | Finer shapes: chamfers, vents, screws, a sight rail |
| Red lettering on the housing, recessed slot below it | The marking itself: a Perfect Dark style one instead of Turok's |
| Row of ribbed dark cylinders under the housing | They can read as energy cells, with a little of the shot's blue |
| Exposed dark barrel, olive pump, small rear block, slanted grip | Grip and trigger follow the Shotgun's, so the hands fit |

**Shape:** new `tools/models/blender/shredder_model.py` and `tools/models/make_shredder.py`, following `gemini_model.py` / `make_gemini.py`. About 1500-2000 triangles (the Shotgun has 1558), on the Shotgun's skeleton, with the pump on its moving part so the pump and reload animations work.

**Texture (where most of the work goes).** The game's guns have simple shapes; their quality is in the paint. My guides are the Shotgun's texture (0x15C9) and above all the SuperDragon's (0x14C4), which already has worn olive, dark metal, bright edges and a red strip. Both are 1024x1024, so ours is too.
1. **Four distinct materials:** worn olive paint, dark gunmetal, bright brushed steel, black ribbed rubber on the grip. Each has its own grain and shine.
2. **Painted light, as the game does it:** the engine has no normal maps, so highlights along edges and tubes and the shadows in recesses are in the texture. They are baked in Cycles from a detailed version of the model.
3. **Wear that makes sense:** paint chipped to metal on corners and where hands touch, scratches along the pump's travel, grime in the seams, soot at the muzzle. No even noise over everything.
4. **Small details at readable size:** panel lines, screws, vents, the red marking, a warning label. No text mirrored by accident.
5. **Space where it is seen:** the left side, top and rear, which fill the first-person view, get the most texture area.
6. **Reflection per part,** as the Shotgun does (strong on steel, none on rubber).

**Checks before it goes in the game:** the flat texture beside the SuperDragon's, then renders beside the Shotgun and SuperDragon in the first-person view, in bright and dark light. I redo the texture until it holds up next to them, at least two rounds, and show you the renders. Then in-game screenshots, as the game's lighting differs from Blender's.

Third person and pickup: a lighter version with the same texture.

**New file numbers:** 0x2A8-0x2AB and texture slots from 0xD24 (all empty today, confirmed in step 1). The Carom's files stay in the shared `override` folder, because the worktree and the mods.5 release still use them.

**Reference pictures that would help** (Turok 2, any resolution; nothing waits for them until step 6):
- the first-person view in the game: the most important one, as it is what you will see most
- the other side, and the top or back
- a clear view of the red lettering
- a frame of each shot in flight, and of the wave

## Status (2026-12-24)

Steps 0-7 are done and tested with scripted copies; step 8 (the hands-on, scenario `shred-handson`) was OK with a few changes (below), and the second one was OK as it was. Step 9 (cleanup, PR) done: the mod is complete.

What came out differently from the plan, or was learned on the way:
- The bolt is the Mauler's comet painted electric blue (`pd_shred_beam_look` 1; 0 = the Cyclone's, 2 = a whiter core). Our own drawing works, so no fallback was needed.
- The marking is "S-52" (0x52 is the gun's number). The texture took three rounds, the last against the SuperDragon in the game.
- With one shell left, the reload loads two and stops when the trigger forced it: the Shotgun's double shot does the same.
- An override texture smaller than the slot's old picture needs the old one's room (`src/pd_file_override.h`): the game unpacks the old one first.
- A gun's flash textures must also be in its model file's texture list, or they are never loaded.
- Simulants pick a shell at random for each shot, pay for it, and wait as long as a player's pump. The game's simulant tick sometimes runs twice a frame, which halves that wait, as with every gun.
- Now and then one PC draws a shard differently, when it passes very close to someone moving. Only the shooter's PC decides damage.
- Cost with three players firing (30 bolts): at most about 3.3 ms a frame to move them, 0.5 ms to draw them.

**After the first hands-on (2026-12-24):** "overall, fantastic work", with these changes:
- The functions swapped places and got new names: the 1st is **Scatter** (the "normal shell" of this plan, 1 shell), the 2nd is **Ricochet** (its "explosive shell", 2 shells). The rest of the plan keeps the old names.
- A flash of its own, a flat round burst facing the player. The Shotgun's is a cone 575 units long that comes out along the bolt, so the two were hard to tell apart. In the slots 0xD2A-0xD2D the game takes a 32-high texture as 64 high, so the flash's vertical texture coordinates are doubled.
- A sound of its own: the Shotgun's blast at a higher pitch (`pd_shred_pitch`; Ricochet's is 15% lower than Scatter's) with an energy gun's shot over it (`pd_shred_sound`: 0 none, 1 the Laser, 2 the Mauler, 3 the Phoenix, 4 the Callisto). Both are each player's own, in F8.

## The second model (2027-01-01, branch `shredder-model`): complete

**Asked for:** closer to Turok 2's Shredder, above all in first person: its round drum, and its bulkier front before the barrel. The paint stays as it was. If possible, the drum turns and the barrel recoils when it fires.

**The shape** (front to back): a short barrel; the eight-sided housing, with its vents, red "S-52" and slot; the ribbed pump under it; a 10-sided drum with two rows of olive plates and a ring of blue lights; the receiver; the small rear block. A bar runs along the top. 2068 triangles in the hands, 1350 in third person. The materials, the wear and the texture slot (0xD28) are the first model's, baked again for the new shape. No new numbers are used.

**What moves** (`ShredPoseGun` in `src/main.cpp`, its numbers in `src/pd_shredder.h`), in the player's own view only:

| Part | Joint | How |
|---|---|---|
| Drum | 35 | A shot spins it 5 chambers and it slows to a stop as the gun settles back into view; each shell loaded turns it one. One quick turn would be over while the Shotgun's animation has the gun off the screen |
| Barrel, housing, top bar | 36 | Back 4.5 units in the first 2.5 frames, then home by frame 20 |
| Pump | 34 | The Shotgun's stroke made shorter, so that it stays clear of the drum |
| Left arm | 17-32 | Goes with the pump, and a little lower; where it fetches the shells, it is where the game has it |

Joint 36 is also where the shot starts. With the front on it, the shot still starts at the muzzle (64 units ahead of the eye, measured).

How a part gets a joint of its own: `docs/research/gun-models.md`, "XBLA mesh format".

**Checked by script** (`shred-gun`, `shred-floor`, 2 copies; now in `tools/debug-bank/shredder-scenarios/`): idle, both functions, the pump, the reload, another player's view from three sides, the gun on the floor.

**Hands-on round 1 (2027-01-01):** "looks great, a pretty good recreation", but too chunky: Turok 2's first-person view makes every gun look fat, and the drum was fatter than the rest.

| Asked for | Done |
|---|---|
| Slimmer parts, a sleeker gun | Same length. Housing 11.4 wide -> 8.0, barrel 5.1 -> 3.9, pump, breech, rear block and top bar slimmer, the bar lower |
| The drum not fatter than the rest | Radius 5.9 -> 4.2, a little less than the housing's; 1.2 shorter |
| No "half circle" before the barrel; try an octagon | The housing is a regular octagon round the barrel. On each side: vents and "S-52" on the upper slope, the blue slot on the upright wall, the red stripes below |

**Hands-on round 2 (2027-01-01):** "looks great now", with one thing to adjust: the barrel could not be seen in first person.

Tried: a housing 3.6 shorter and 2.5 further back, and a barrel that stands out 13.5 instead of 4.2, with a wider muzzle. It was in sight, but **rejected in round 3: the barrel became too long.** The eye is above and to the left of the gun, so the housing's front edge hides anything short. The final model is round 1's, with the barrel out of sight in first person.

**Every PC needs this build and these model files together:** the old build draws the new model with its drum and front out of place.

## Steps

Branch `shredder` from `origin/dev` (79d2e27, with Gemini merged), in the main clone. Each step is committed once its scripted test passes.

| # | Step | Test (scenario, copies) |
|---|---|---|
| 0a | **First, right after approval:** schedule the 04:55 message (Working rules) | The scheduled job is listed |
| 0b | Fetch; branch; plan to `docs/plans/shredder.md`; CLAUDE.md section | Build |
| 1 | **Probe: Shotgun base.** One shot, both functions, 2-shell cost, reload and pump. Confirm the free numbers | `shred-base` (2) |
| 2 | **Probe: the shot's look.** The energy wave on walls, floors and slopes, and the three beam candidates next to a real Mauler, Callisto and Laser. If our own drawing fails, use the fallbacks | `shred-wave` (2) and `shred-beams` (2), screenshots for you |
| 3 | Explosive shell: live projectile, bent trail, waves, energy loss, message, host rules | `shred-bounce` (3): paths equal on every PC, damage per bounce |
| 4 | Normal shell: split, shards | `shred-split` (3): same shards everywhere, damage, frame time with 3 players firing |
| 5 | Final beam look, flash, sounds, settings in F8 | `shred-look` (2), screenshots |
| 6a | Model: the shape, on the Shotgun's skeleton | Blender renders, then `shred-model` (2): in hand, pump, reload |
| 6b | Texture, in rounds against the SuperDragon and the Shotgun | Renders for you, then `shred-model`: in a bright and a dark room, other player's view, pickup |
| 7 | Simulants | `shred-sims` (2, MeatSims: strictly needed here) |
| 8 | `shred-handson` scenario, then **your hands-on** | |
| 9 | Fixes; cleanup; docs, `packaging/modpack.txt` and README; Carom scripts and scenarios removed; PR to `dev` | Build, `shred-bounce` and `shred-split` again |

**If step 1 fails,** I keep the Laser as the base with the Shotgun's look and ammo handled by the mod, and tell you. **If both versions of the wave fail,** I stop and report.

**Debug planned (`TEMP_SHRED`, to `tools/debug-bank/shredder.cpp` at cleanup):** `pd_temp_shred_log` (every segment, hit, split and message), `pd_temp_shred_wave` (a wave where you aim), `pd_temp_shred_slow` (slow projectiles, for screenshots).

## Working rules

- **Scheduled message, so work continues after the credits refresh.** One time, on 2026-12-24 at 04:55 (3 h 50 min after you asked, at 01:05), sent to this chat: "Continue were you left of; if there is not pending work, you can stop".
  - It is the first thing I do after approval (step 0a). If you approve after 04:55, I ask you for a new time.
  - It only works while this session stays open: closing VS Code or this chat cancels it.
  - So that work can resume from any point, I commit each finished step and keep the status in `docs/plans/shredder.md` and in memory up to date.

- I build, start and stop the test copies myself, commit and push each step, and don't wait for you between steps. Everything needing your eyes is in step 8.
- The worktree shares the test addresses, and you may be playing. Before each run I check the `perfect_dark` processes and their start times, close only my own copies, and wait if others are running.
- Your untracked files (`docs/research/mods-platform.md`, `examples/`, `models.json`) and the modified submodules stay out of my commits.

## Verification

Scripted, for example: `"tools\Build and Test.bat" -Copies 3 -Monitors 2,3,3 -MuteAll -Scenario shred-split -ExtraArgs pd_file_override`

**Your hands-on** (`shred-handson`, 3 copies, no simulants):
1. The model: in hand, pumping, reloading, held by others, as a pickup. Does it read as the Shredder, and does its texture hold up beside the SuperDragon and the Shotgun (both are given to you)?
2. Explosive shell in a corridor and a big room: which beam look do you prefer (F8), can you follow it, and does the wave read well?
3. Normal shell at a wall near a player: does the split look right, and is it dangerous but fair?
4. Does losing strength per bounce feel right, and is 2 shells a fair price?
5. Several players firing at once: is it still smooth and readable?
