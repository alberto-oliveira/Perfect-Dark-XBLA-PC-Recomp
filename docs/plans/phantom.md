# The Phantom (reworking the Cuckoo on branch `claude-weapon`)

## Context

The user tried the Cuckoo and didn't like it: the concept didn't work and the theme was too silly. What they liked was forcing melee on the victim, passing the effect on, and a "buff with a drawback". Their new design is the **Phantom**: whoever is hit becomes a **ghost**, a strong but doomed melee hunter. The ghost has to gather **souls** (kills) before its clock runs out. If it does, it survives and the last soul becomes the next ghost.

The user's answers:
- One ghost at a time.
- The secondary is **Exorcise**.
- 2 souls needed by default.
- Rework the `claude-weapon` branch: the Cuckoo becomes the Phantom.

The ideas are the user's. Claude adds the small extras marked (+) below, and each one can be turned off.

**Working conditions (user, 2026-12-16):** development on every other mod is paused, so the Phantom has the PC to itself.
- No other worktree or branch runs copies. Claude builds, starts and stops test copies freely, with the same rules as for the Cuckoo: it commits each step once its scripted test passes, goes through the steps without waiting, and leaves the user's hands-on test to the end.
- Before each run, Claude still checks that no `perfect_dark` process is left over from its own last run.
- The Tower map work in `pd-wt` stays paused, untouched.
- Step 0 writes this into the CLAUDE.md Phantom section and into the memory.

## The design

**The Phantom (weapon 0x43, from the Devastator)**
- **Primary, "Haunt":** a slow, glowing orb.
  - Hard to hit on purpose: no auto-aim, 1 round in the clip, a long reload, and a pickup gives only 1 orb.
  - An orb that hits a player makes them the ghost.
  - An orb that hits a wall, or a hit while a ghost already exists, fizzles with no effect.
  - The orb reuses the egg's synced thrown-object code. Nests, Brood and sticking to walls are removed.
- **Secondary, "Exorcise":** a hitscan beam that only affects the ghost.
  - It kills the ghost in one hit, and the shooter gets the kill.
  - Anyone else it hits takes no damage.
  - It uses the whole clip.
  - It's the only quick answer to a ghost, which is otherwise shielded and blast-proof.

**The ghost**
- **Wraith Hands (weapon 0x45, the Clock slot reused):** forced into the hands, can't be put away, punch only.
  - Punches are stronger (a setting).
  - A landed punch sets off a small blast, recoloured: Phoenix type 22 by default.
- **Speed:** faster movement (default 130%).
- **Shield:** full shield on becoming the ghost.
- **Explosions:** immune to all of them, including its own punch blasts.
- **Cloak:** a partial cloak that stays on, even while punching. On top of it:
  - a pale spectral tint;
  - no name tag;
  - (+) always shown on everyone's radar, so the cloak doesn't make it impossible to hunt.
- **Seeing through walls:** walls turn see-through but keep their textures (probe P3; fallback below).
- **Phasing:** walks through walls (probe P2), never through floors, never out of the stage.
- **Clock:** 60 s by default.
  - When the time runs out, the ghost dies, and the kill goes to whoever made it a ghost (the "applier").
  - (+) Each soul adds time: +10 s by default; 0 turns it off.
- **Souls:**
  - Each kill by the ghost is a soul.
  - At 2 souls (the default) the ghost is cured: weapons back, all effects end.
  - The player who gave the last soul respawns as the new ghost, and the old ghost becomes their applier.
  - Optional: each soul also gives the applier +1 kill (probe P4; dropped if it doesn't sync).
- **Shot dead:** the ghost can still be killed by bullets (and by Exorcise). Its death ends the ghost; nobody new becomes the ghost.
- **What players see:**
  - The ghost: `SOULS 1/2  42 s`, a cold-tinted view, and (+) a vignette that pulses faster as time runs low.
  - Everyone else: `A GHOST WALKS: <name>  42 s`.

## How it works online (reusing the Cuckoo model)

- **Who is the ghost:** every PC can tell, because the weapon a player holds is sent to all PCs. A player holding Wraith Hands is the ghost.
  - One at a time: a PC only accepts an orb hit on its own player if nobody holds Wraith Hands.
  - In the rare case two hits land at the same moment, the ghost whose name sorts higher is cured quietly. Names are the same on every PC, so every PC agrees.
- **Each PC decides for its own player.** The host also decides for simulants.
  - The victim's PC sees the orb hit, as it did with the egg.
  - The ghost's PC runs the clock and the death when it runs out. That death is credited to the applier with chr_damage_by_dizziness plus the attacker's prop, as Chronos did.
- **Damage rules:** the PC that works out the damage applies them, and every PC knows who the ghost is.
  - Blast immunity: at the chr_damage entry (sub_82128200), skip when the "explosion" argument is set and the chr is the ghost. The decomp's chr_damage_by_explosion passes gset NULL and explosion=true.
  - Exorcise: in the same hook, the Exorcise gset does 0 damage to anyone but the ghost, and a lethal amount to the ghost.
  - Punch blast: the puncher's PC sees its punch land (the Clock code), then creates the explosion as owner, at the victim.
- **Souls:** every PC counts the ghost's kills from the same death events (P4 finds the hook). So:
  - the ghost's PC knows when its player is cured;
  - the victim's PC knows its player was the last soul and becomes the ghost when it respawns.
- **Settings:** the host's settings reach the other PCs as before. New blob key "PHNT"; the cvars are renamed `pd_phantom_*`.

## Steps (each committed once its scripted test passes, no waiting between steps)

0. **Docs and memory.**
   - Write `docs/plans/phantom.md` (it replaces `docs/plans/cuckoo.md`).
   - Update the CLAUDE.md section: the Cuckoo becomes the Phantom; the design is now the user's, refined together; all other mods are paused, so the Phantom has the PC to itself.
   - Update the memory.
1. **Static research** (decomp at `F:\Workspace\git\perfect_dark` plus `tools/re`). Find the XBLA addresses for:
   - `bwalk_try_delta_nopush` (bondwalk.c: the end, where `result` is decided);
   - `bwalk_update_vertical`;
   - the chr_damage stack argument for `explosion`;
   - the death and kill event every PC sees, and how `mpchr->killcounts` gets synced;
   - the explosion sprite colour (explosions.c, `gSPColor` at about line 1345);
   - the BG room render path in the XBLA renderer;
   - whether Unarmed (weapon 1) can be copied for real punch animations. Otherwise keep the Knife copy with the blade removed.
2. **Probes** (scripted, 2 copies, TEMP_PHANTOM logs and screenshots). Each one is go or no-go, and a no-go switches to its fallback:
   - **P1, shield and blast immunity:** the ghost's full shield holds against the other PC's shots, and a blast does nothing to the ghost.
   - **P2, phasing:**
     - Force NOCOLLISION in `bwalk_try_delta_nopush` for the ghost, but only if there is ground (cd_find_ground) at the destination, or within a "max wall thickness" further along the move.
     - Vertical movement is untouched, so floors still hold.
     - Rooms come from the game's own exhaustive room lookup in that function. Check that drawing and sync stay right after passing through a wall.
     - While a ghost, keep a "last clear position". On a cure inside a wall, put the player back there.
     - Fallback: no phasing.
   - **P3, see-through walls:** draw the BG with alpha only on the ghost's PC. Fallback: "soul sight", meaning players are marked through walls (Chameleon's sonar markers).
   - **P4, soul counting and the extra kill:** check that the death event and its killer show on every PC. Check whether a +1 to `killcounts` shows on the scoreboard of every PC. If not, drop the extra kill (the user said it's optional).
3. **R1, the core:**
   - strip the Cuckoo-only code (nests, Brood, pass, strike, revenge);
   - the orb primary;
   - the ghost state: forced Wraith Hands, speed, clock, the death when time runs out with the applier's credit, one at a time.
4. **R2, ghost powers:** shield, blast immunity, stronger punches plus the recoloured blast, the permanent partial cloak plus tint (PdHookCustomObjectColour, prop type 6), no name tag, and the radar (radar cloak hook 0x821F5FBC).
5. **R3, souls:** counting, the cure, the hand-off (the victim becomes the ghost on respawn), time per soul, the HUD for everyone, and the applier kill if P4 is a go.
6. **R4, Exorcise:** a hitscan funcdef, a white beam (beam render reused from Carom and Chronos), and the gset rule in the chr_damage hook.
7. **R5, phasing and wall sight** (or their fallbacks), behind settings `pd_phantom_phase` and `pd_phantom_wallsight`.
8. **R6:** all settings in the weapon settings block and in the F8 menu, plus the host blob.
9. **Simulants** (the host's): a simulant ghost gets the forced hands, melee and the souls rule. No phasing, no wall sight. Simulants never fire Exorcise. Kept simple.
10. **Models:** `make_phantom.py`, reworked from `make_cuckoo.py`.
    - Same Devastator base, same file ids and texture slots.
    - Dark gunmetal with pale cyan glowing parts, the drum turned into a glass soul chamber with wisps inside.
    - The orb: a glowing sphere in vertex colours.
    - Wraith Hands: no blade, a faint cyan wisp in the fist.
    - Remove the Cuckoo meshes.
11. **Hands-on scenario `phantom-handson`** (2 copies, no simulants), then the request to the user. The Cuckoo scenarios are removed or replaced by `phantom-*`.
12. **After the user's OK:** cleanup (TEMP_PHANTOM and the dev-only scenarios go to `tools/debug-bank/phantom.cpp`; note there that the Cuckoo's code is at b82488c), then the PR to the fork's `dev`.

## Files

- `src/pd_cuckoo.h` becomes `src/pd_phantom.h`: rules, blob, ghost state, souls, the egg-model setup reused for the orb.
- `src/main.cpp`: "The Cuckoo" section becomes "The Phantom".
- `src/perfect_dark_hooks.cpp` and `perfect_dark_config.toml`: keep the hooks for the forced weapon, the no-drop and the hit relabel. Add new ones for chr_damage, walk collision, cloak alpha and uncloak, radar, and explosion colour.
- `src/pd_custom_weapons.h`: names "Phantom" and "Wraith Hands".
- `src/perfect_dark_app.h`: the HUD and the vignette.
- `src/pd_weapon_settings.h`: the settings.
- `tools/models/make_phantom.py`.
- `tools/test-scripts/phantom-*`.
- Docs: `docs/plans/phantom.md`, `docs/research/custom-weapons.md`, `tools/test-scripts/README.md`, `packaging/modpack.txt`.

## Settings (defaults)

| Setting | Default |
|---|---|
| Ghost time | 60 s |
| Souls needed | 2 |
| Time per soul | +10 s |
| Speed | 130% |
| Punch damage | ×3 an unarmed punch |
| Punch reach | 90 |
| Punch blast | 22 (Phoenix) |
| Blast colour | cyan |
| Cloak strength | 60% |
| Orbs per pickup | 1 (max 2) |
| Orb reload | long |
| Applier kill per soul | on (if P4 is a go) |
| Phasing | on |
| Max wall thickness | 80 |
| Wall sight | on |

## Verification

- Every step has its own `phantom-*` scenario (2 copies; 3 for the hand-off and race checks). It is checked from `[phantom]` log lines and F12 screenshots. Before each run, check that no `perfect_dark` process is left over from the last run (nothing else runs while the other mods are paused); close with `Stop-Process -Name perfect_dark -Force`.
- **Key log checks:**
  - "ghost: X (applier Y)" appears on every PC;
  - the shield value after a hit;
  - a blast hit skipped;
  - the souls 1/2 and 2/2 count on every PC, then "cured" and "the new ghost is Z" on its respawn;
  - "time's up" credited to the applier;
  - Exorcise kills the ghost and doesn't hurt others;
  - phasing: positions before and after a wall, never below the floor, and the move refused at the stage edge.
- **Screenshots:** the cloak and tint on the other PC, the wall sight on the ghost's PC, the models.
- **The user's hands-on test comes last:** `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Scenario phantom-handson -ExtraArgs pd_file_override`. It covers feel, balance, the look, and whether phasing is fun or breaks maps.

## Refinements after the first hands-on (2026-12-17)

The user's verdict: most of the weapon is solid; these parts need work. Same working conditions as above (Claude builds, tests, commits each step after its scripted test; the user's hands-on at the end).

1. **The Wraith Hands look like the Combat Knife again** ("less is more"): the knife's own blade is kept but recoloured as a spectral, glowing cyan blade (full-white vertex colours, so it looks lit from inside whatever the room's light; the renderer has no real emissive channel or bloom). The wisp and the collar go.
   - **No second function:** the function button does nothing while holding the Hands. The port has its own function button, handled in the input tick (sub_820F2988), which sets the function bit directly (not through bgun_consider_toggle_gun_function). So the Hands' function bit is cleared just before the input tick calls bgun_tick_gameplay (0x820F418C): the gun never sees a switch, and the knife's flip never plays.
   - Test: `phantom-skin` screenshots (first and third person), plus a B press while holding the Hands (the log shows the function unchanged, a screenshot shows no flip).
2. **The launcher's grenade cache:** the Devastator's eight round grenades in the side window are taken off the mesh; one glowing cell (a box filling the window) takes their place. The rest of the model stays.
   - Test: `phantom-skin` screenshots.
3. **The Haunt shot becomes a slow ray:**
   - The orb keeps its synced thrown object (each PC sees the hit on its own player as before), but:
     - it flies **straight** (PROJECTILEFLAG_POWERED: no gravity) and **slower** (`pd_phantom_orb_speed`, a host rule, in units a second; default 700, the remote mine's throw is 1300). The throw's velocity is set to "aim direction x speed" in bgun_create_thrown_projectile (sub_8217EEA8, just before the projectile is made at 0x8217F328; the aim direction is on its stack). Every PC replays the throw, so every PC gets the same velocity. FUNCFLAG_CALCULATETRAJECTORY is dropped (no lob).
     - its ball is hidden (OBJFLAG2_INVISIBLE, on every PC);
     - each PC draws a **wide cyan laser streak** behind it, its head at the orb (a Laser beam of our own, recreated each frame; the beam colour hook gives it the Phantom's cyan and its width).
   - Local look settings: `pd_phantom_ray_length` (default 300 units), `pd_phantom_ray_width` (default 400% of the Laser's).
   - Test: `phantom-r1` (the orb still makes the client the ghost) and `phantom-skin` (the ray in flight, on both PCs).
4. **The ghost's view:** the Slayer rocket's interlace picture, recoloured to the Phantom's cyan, on the ghost's own PC. The level render checks `visionmode == 2` at 0x8218BA40 (sub_8218AB68): a hook jumps into that branch for this PC's ghost (only the drawing; visionmode itself is untouched, so nothing else behaves as a Slayer rocket). Its two band colours (yellow, pale yellow at 0x82156A50/0x82156A5C in sub_82156898) become cyan and pale cyan for the ghost.
   - Setting `pd_phantom_ghost_view`: `slayer` (default), `xray` (the X-ray view in cyan: the Chameleon's colour hook with ecol 16/8/16, epcol 2/1/0), `off`.
   - Fallback if the interlace doesn't draw in this port: `xray`.
   - Test: a screenshot on the ghost's PC (`phantom-r1`'s r1-client-ghost).
5. **Phasing through walls:** left for later, once 1-4 are done (the user's call).

### Status (2026-12-17)

- 1 and 2 done (c1e0eca). The function button turned out to be handled in the input tick, not in bgun_consider_toggle_gun_function: the Hands' bit is cleared before the gun tick instead (see 1).
- 3 done (f30c0d2). Two findings on the way: the network message of a throw takes its velocity from f29-f31, not from the stack (both are set); and the game launches a thrown object to the muzzle on its first tick (nextsteppos, from the muzzle copy at 144(r1)), so the orb starts at the eye along the crosshair line, and the ray's tail is drawn from the gun. One's own ray is drawn from 150 units ahead of the eye.
- 4 done (bf09315): the Slayer interlace draws in this port (Plume); the xray fallback works too.
- Regression: phantom-r1 passes (ghost, soul, hand-off, time-up).

## Rebase on the Rocket Launcher, doors and the phase step (2026-12-17, second hands-on)

The user's verdict on the refinements: it looks great, the ray's effect and colour work. Still to do:
the shot leaves from a hard-to-read spot (a blob at the crosshair in one's own view), the added parts'
textures are too flat, and walking through walls is too buggy to tune. Decided: **the Phantom is
rebased on the Rocket Launcher** (its rocket becomes the shot), and **B+C** for the ghost's movement
(B: through doors, glass and objects; C: a phase step on the Hands' function button). Same working
conditions as above.

1. **Rebase (code):** the Phantom becomes a Rocket Launcher underneath (weapon 0x18: its hand
   position, animations, noise; ammo = rockets, a clip of 1: one rocket is one orb). Haunt keeps the
   remote mine's throw (sticky, synced), with the Rocket Launcher's noise and fire animation; Exorcise
   keeps the Falcon's bullet with the launcher's fire animation.
   - **The shot leaves from the muzzle** (the throw's own spawn point, no longer the eye) and is aimed
     at the crosshair's target: a line test from the eye along the aim (walls, doors, objects, players)
     gives the point, and the velocity points from the muzzle at it. Nothing in front: a point far
     along the aim. Every PC still replays the same velocity (f29-f31).
   - The ray is drawn from the orb back towards the muzzle; the eye gap and the tail offset go.
   - Test: `phantom-r1` (the orb still makes the client the ghost); `phantom-skin` screenshots of the
     shot leaving the gun, in one's own view and from the side.
2. **Models (tools/models/make_phantom.py):** first person from the Rocket Launcher's (N64 file 0x388,
   mesh 0x9E0, atlas 0x14C3), third person from model 0x108 (0x35B, 0x83E, atlas 0xF7E); gunmetal
   with cyan glowing parts; the loaded rocket (sub 2) cyan. Added parts get painted texture patches of
   their own (shaded metal with darker edges, an energy swirl for the glowing bits), not flat colours.
   The Hands stay as they are.
   - **The orb is the rocket**, in glowing cyan (model 0x11F's file 0x372 / mesh 0x83F, recoloured):
     shown again, its throw spin stopped (projectile->mtx = identity) and turned to point along its
     flight (realrot, obj+0x1C) on every PC; the cyan ray trails behind it.
   - Test: `phantom-skin` screenshots (the gun in both views, the rocket in flight).
3. **B: through doors, glass and objects:** bwalk_try_delta_nopush (sub_82102520) gets the collision
   types to test in r7 (`checktypes`): for this PC's ghost, doors, objects and path blockers (glass)
   are taken out, so only the level's walls stop it. A closed door isn't opened (it is walked through).
   Doors and windows sit on portals, so the rooms stay right. Wall phasing (PdHookPhantomPhase,
   pd_phantom_phase / pd_phantom_wall_depth and the cured-inside-a-wall teleport) goes.
   - Setting `pd_phantom_pass_doors` (host, default on).
   - A ghost cured inside a door or an object is moved out to the nearest spot with room (the Swap
     Mine's search, PdSwapFindSpot).
   - Test: `phantom-doors` (on the Atrium): living, the manual door stops the host; as the ghost it
     walks through the closed door into the tunnel, and off the balcony through its glass into the
     courtyard; cured inside the door, it is moved out. `phantom-rules`: the new rules reach the
     client. (`phantom-phase`, the wall-phasing scenario, is gone.)
4. **C: the phase step:** the function button with the Hands (the press is seen where its bit is
   cleared, PdHookPhantomKeepFunction) moves the ghost `pd_phantom_step` units (default 200, 0 = off)
   straight ahead, through whatever is there, if the far side has a floor near the feet's height and
   room for a player (the Swap Mine's checks and teleport, TestTeleport, with the floor's room);
   otherwise a little shorter (down to half), else nothing. Then a cooldown,
   `pd_phantom_step_cooldown` (host, default 4 s). The ghost's own PC moves its player (as the Swap
   Mine does); its HUD shows "PHASE" ready / the cooldown.
   - Test: `phantom-step` (on the Atrium): a step through the courtyard's north wall into the hall,
     a second press during the cooldown (nothing), a step at the outer wall with nothing behind it
     (refused). The HUD's "PHASE" / "phase N s" (an ImGui overlay, not in the game's screenshots)
     is left to the hands-on.
5. The host blob becomes version 3 (pass_doors, step, step_cooldown replace phase and wall_depth).
6. Then the second round of the user's hands-on (`phantom-handson`).

### Status (2026-12-17, evening)

- 1 done (f47cd4c): the Rocket Launcher underneath, the orb aimed from the muzzle at the crosshair's
  target (phantom-skin, phantom-r1).
- 2 done (831c122): the launcher recoloured with its own detail (no added parts), the WARNING panel an
  energy window; the orb the cyan rocket, 2.5x, nose first, the ray from its tail (ray width now 250%).
- 3 done (1acc1ed): through doors, glass and objects (phantom-doors); cured inside one, moved out.
- 4 done (c3073e3): the phase step (phantom-step). Third hands-on requested.

## Third hands-on (2026-12-17, night)

The user's verdict: the effect and the model are great. Changes:
1. **The ghost's view is the X-ray by default** (cyan), seeing through walls only as far as
   `pd_phantom_xray_range` (this PC's setting, default 1000; the Chameleon's is 2000): the
   Chameleon's range hook (PdHookChamXrayRange) also serves the ghost. `slayer` stays an option.
2. **The orb's end:** hidden the moment it stops (the game turned a stuck rocket to its surface),
   and its pop (already sent to every PC with the orb's sync id) is now a harmless burst: the
   CamSpy's self-destruct explosion (type 2, never used in a multiplayer match) with its damage,
   damage radius and push radius set to 0 at install, a little bigger, tinted as the ghost's
   blasts. (The fire texture is orange with no blue, so the tint makes it a green-cyan, as the
   punch blasts.)
3. **Exorcise's tracer:** bgun_create_fx's tracer switch (0x82174E38) takes the Phantom for the
   Falcon (PdHookBeamAsBase), and its beams are drawn as cyan Laser beams (the Chameleon's tracer
   mechanism), `pd_phantom_exorcise_width` wide (this PC, default 200%). Seen on both PCs.
- Tests: phantom-skin (burst screenshots skin-host-burst-1..3; the ghost's X-ray), phantom-exorcise
  (ex-host-tracer, ex-client-tracer-1..4), phantom-r1.

## Fourth hands-on (2026-12-18)

The user's notes: the rocket still turned nose down when it hit something, and it bounced off the
floor. And could the fire of select explosions be replaced, to colour it properly?
1. **Impact** (611b0e9): the projectile tick turns a stuck orb to its surface and bounces one
   that meets the floor at a shallow angle (no gravity: it flew off); our frame code saw it a few
   frames later. A hook right after the projectile tick (0x822284B4, in the object tick
   sub_82227B30) catches a change of speed, or a lost projectile (stuck on a wall), in the same
   tick: hidden, nose first, stopped, popped the next frame. Test: `phantom-impact` (floor, wall
   and a glancing floor shot, which bounced before).
2. **Cyan fire**: explosion_render draws the flames from 50 frames (textures 0xE1F-0xE50, the
   table at *0x826499A4, pairs of u32 texture numbers). make_phantom.py turns them cyan (hue only)
   into texture slots 0xD50-0xD83 (0xD72 and 0xD74 skipped: resident), and the Phantom's
   explosions (the orb's burst, the ghost's punch blasts) take a table of our own (hooks after
   the table's two loads, 0x8214A504 / 0x8214A520). Findings on the way:
   - The game's fire frames are resident; a streamed slot is loaded only when asked for with
     tex_request sub_82263688(0x82655BE0, number) (the mesh loader's way). Drawing it doesn't, and
     sub_8224B5F0's byte table is only the remaster's texture-use recorder. Ours are asked for at
     the end of the stage's texture setup (0x8224B4F0) and for each new Phantom explosion.
   - The renderer scales N64 texture coordinates by the record's N64 size (+12/+16): a slot must
     take its donor's, or the fire tiles many times over.
   - texpack.py encodes DXT3 now (frame 0xE4E).
   Without make_phantom.py's files the old tint stays. Tests: `phantom-impact` (the burst,
   impact-client-3/5), `phantom-r1` (the punch blast: "drawn in cyan fire" on both PCs).

## Cleanup (2026-12-19)

The user's verdict on the fourth round: it works. TEMP_PHANTOM code (test cvars, probe and
diagnostic logs) moved to `tools/debug-bank/phantom.cpp`, the development scenarios to
`tools/debug-bank/phantom-scenarios/`; the Cuckoo's scenarios removed (in the history at
b82488c). `phantom-handson` and `phantom-rules` stay. Findings in
`docs/research/custom-weapons.md` "Phantom".
