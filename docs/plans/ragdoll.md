# Ragdoll mod: plan

## Context
On 2026-12-08 we studied ragdoll physics (memory `ragdoll-research`). The verdict was: feasible, medium-large, done as a cosmetic Verlet ragdoll that each PC computes on its own over the characters' joint matrices. The user now wants it built.

Decisions (2026-12-11):
- **Deaths only.** A dying human character goes limp from its current pose, pushed by the killing hit. Living characters keep their animations.
- **Floor + walls.** Joints rest on the floor and are stopped by walls and doors, using the game's own collision queries.
- **Per-PC.** No network messages. Bodies may lie slightly differently on each screen.
- **Worktree.** Work happens in `F:\Workspace\git\pd-wt` on branch `ragdoll`, created from `dev`.

What success looks like: simulants and players who die fall over in a physical way, slump against walls and settle on the floor. Their head, gun and hat follow the body. It costs no visible frame time with 8 simulants.

## Testing rules for this mod
These are the same rules as the aim-sensitivity and character-custom mods, applied to the worktree.
- Claude builds, runs the test copies and scripted scenarios without asking, and closes them with `Stop-Process -Name perfect_dark -Force`.
- Claude commits each step once its scripted test passes, and goes through the steps without waiting for the user.
- All of the user's hands-on tests come at the end, before cleanup and the PR.
- Copies:
  - host: `pd-wt\out\build\win-amd64-release`
  - clients: `-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`
  - monitors: `-Monitors 2,3`
- Before every run, Claude checks that no `perfect_dark` process is running, because the main clone's copies share the same addresses.
- Every hands-on request comes with a `ragdoll-handson` scenario that runs up to the start of the match.

## What we already know (static research, 2026-12-08 + today)

**The hook point**
- chr_tick is `sub_82111FE0`. It calls `model_set_matrices_with_anim` (`sub_82191098`) at `0x82112DE0`.
- We hook right after that call, at **`0x82112DE4`**:
  - `renderdata.rendermtx` (world-to-screen, from `sub_8214B718`) is at 96(r1);
  - `renderdata.matrices` (`nummatrices` × 64-byte Mtxf, big-endian, camera space, rebuilt every frame in gfx memory) is at 112(r1).
- In the N64 source (`f:\Workspace\git\perfect_dark\src\game\chr.c:2793-2830`), the following run **after** this call and read the joint matrices:
  - `chr_tick_child` (held guns, hats);
  - `model_get_screen_distance`.
  
  So whatever we write there is used by the attached objects and by the draw.
- chr_tick only builds matrices when the chr is on screen (`needsupdate`). The simulation therefore ticks on its own, from the per-frame game-thread dispatcher `PdTestPlayerTick` (`src/main.cpp:5750`). The hook only captures the pose and writes it back.

**Skeleton and death flow**
- The human skeleton `g_SkelChr` has 15 joints (`src/game/modeldata/chr.c`). The pairs listed there are left/right mirrors; the parents come from the model's POSITION nodes.
- `chr_handle_joint_positioned` uses joint 0 = neck, 1 = waist, 2/3 = shoulders.
- Skedar and other skeletons keep their death animation.
- Deaths:
  - Simulants: `chr_begin_death` → ACT_DIE 4 → ACT_DEAD 5 → fade 90 ticks → `bot_spawn`.
  - Players: a random death animation; the body is reused at `player_start_new_life` (hook `0x820FDB9C` already exists).

**Code to reuse**
- `src/pd_chr.h`:
  - `kMpNumChrs`/`kMpAllChrPtrs`, `IsDown()` (ACT_DIE/ACT_DEAD), `IsLiveChr`, `Plausible`;
  - chr offsets: +28 prop, +7 actiontype, +0xB8 ground, +236 lastshooter.
- `src/pd_player.h:81-128`: `LoadF32`/`StoreF32`/`LoadVec`/`StoreVec`/`LoadU32`.
- Calling the game's collision, with scratch memory at `ctx.r1 - 0x400` (pattern at `src/main.cpp:2311-2345`):
  - `sub_820E4E88` `cd_test_los_oobok_findclosest_autoflags` (0 = hit);
  - `sub_820DDDC0` obstacle position;
  - `sub_820E7070` obstacle normal;
  - `sub_820E7CE8` `cd_find_ground_at_cyl_ct` (f1 = ground, -100000 = none).
- The sniper found the line test too slow to run for every item every frame (`src/pd_sniper.h:637`), so its use is rationed (see step 5).
- Settings: a new section in `Sections()` of `src/pd_weapon_settings.h`, read through `REXCVAR_DEFINE_*`.
- Tools: `tools/re` (`fnaddr.py --grep`, `asm_index.py`, `modeldump.py`), and the asm index in `tools/re/out/asm.txt`.

## Design

### Files
| File | What |
|---|---|
| `src/pd_ragdoll.h` (new) | The whole mod, header-style like `pd_handicap.h`: per-chr ragdoll state, the skeleton map, the Verlet step, collision, the pose capture and write-back, settings |
| `src/perfect_dark_hooks.cpp` | `PdHookRagdollPose(r1, …)` glue for `0x82112DE4` |
| `perfect_dark_config.toml` | `[[midasm_hook]]` at `0x82112DE4` (grep the address first: no duplicates) |
| `src/main.cpp` | One call `ragdoll::Tick(ctx, base)` in `PdTestPlayerTick`; cvars |
| `src/pd_weapon_settings.h` | A "Ragdolls" section (per PC, not host) |
| `tools/test-scripts/ragdoll-*` | Scenarios |
| `docs/plans/ragdoll.md` | This plan, in the repo |

### How it works
1. **Capture.** When a tracked chr first enters ACT_DIE (or the player-death equivalent found in step 1), on its next on-screen frame the hook:
   - reads the animated matrices;
   - converts each to world space with `inverse(rendermtx)`, computed in C++ as a general 4x4 inverse;
   - builds 15 particles (joint positions) from them, plus the rest rotation of every joint.
   
   Every frame the hook also keeps the last animated joint positions of every live human chr (15 vec3 each). This gives the body's starting velocity: running bodies keep their momentum.
2. **Starting push.**
   - Direction: from the last shooter (chr+236 → its prop position) to the victim, applied mostly to the hit part's particle (`hitpart` if it is readable; the chest otherwise).
   - Strength comes from a setting. Explosion deaths get a stronger, upward push (the damage type is found in step 1).
   - Every PC can read this, so no messages are needed.
3. **Verlet step** (game thread, `lvupdate60` substeps):
   - gravity, damping;
   - 3-4 constraint iterations:
     - bone lengths (from the capture);
     - cross braces that keep the pelvis, chest and shoulders rigid;
     - limit braces (minimum distances that keep knees and elbows from folding backwards, and the head out of the chest).
4. **Collision.**
   - Floor: one `cd_find_ground_at_cyl_ct` per particle, refreshed every few frames or when the particle has moved more than a set distance. Particles below it are pushed up, with friction.
   - Walls and doors: a line test from the old to the new position, only for the particles that moved more than a threshold. On a hit, the particle is moved to the hit point plus the normal times a small offset.
   - Rooms come from the chr's prop.
   - A body whose movement stays below a threshold for 0.5 s **sleeps**: no more queries, and the pose is frozen.
5. **Rebuilding the joints.**
   - Each joint's new rotation = the shortest-arc rotation from its captured bone direction to its current one, applied to its captured rotation.
   - Pelvis and chest use the frame of three particles, so twist is kept.
   - The scale is kept, because the rotation is applied on top of the captured matrix.
6. **Write-back (hook).**
   - For each ragdoll joint j: `D_j = World_new_j × inverse(World_anim_j)`.
   - **Every** matrix of the model, not only the joint ones (head parts, gun hand, sub-nodes), is mapped to its nearest ragdoll ancestor j and rewritten as `rendermtx × D_j × World_anim`.
   - So the head (a separate modeldef attached to the body), photo faces, hats and the held gun follow the body for free.
7. **Lifetime.** The ragdoll ends when:
   - the chr leaves ACT_DIE/ACT_DEAD, or
   - it respawns (`player_start_new_life`, `bot_spawn`: a position jump), or
   - it stops being a live chr.
   
   Limits:
   - at most `ragdoll_max` bodies at once (the oldest is frozen first);
   - non-SKEL_CHR models are skipped.

### Settings (`perfect_dark.toml`, section "Ragdolls", per PC)
- `ragdoll_enabled` (true)
- `ragdoll_push` (100%)
- `ragdoll_max` (8)
- `ragdoll_gravity` (100%)

## Debug code (TEMP_RAGDOLL, moved to `tools/debug-bank/ragdoll.cpp` at cleanup)
- `TEMP_RAGDOLL_PROBE` (cvar): bends joint N of every human chr by a fixed angle, to check the remastered mesh.
- Log the joint/matrix map per body model once: matrix index, joint, parent, rest positions.
- `TEMP_RAGDOLL_FREEZE` (cvar): "statue" mode. It captures the pose at death and replays it unchanged, to check the capture and write-back while the camera moves.
- Per-ragdoll log of state changes: start, push vector, sleep, end with the reason.
- Frame cost: µs per tick, number of collision queries; logged every 2 s while any ragdoll is active.
- F3 dump: active ragdolls, particle positions, sleep state.
- Test-pipe verb `ragdolls`: logs the same as F3, so scenarios can read it.

## Steps (each is committed once its scripted test passes)

**0. Setup.**
- `pd-wt` is already on `dev` (e9d4d02, with the Chronos pickup fix merged in PR #29).
- Then:
  - `git pull`, then branch `ragdoll` from `dev` in `pd-wt`;
  - memory: the Chronos pickup fix is merged (`mods-platform-research`);
  - `docs/plans/ragdoll.md`;
  - a "Ragdoll mod" section in CLAUDE.md;
  - memory updated.

**1. Probe: the go/no-go gate.**
- Hook `0x82112DE4`. Confirm in the asm which registers and stack slots hold the chr, the model and renderdata at that point.
- With `TEMP_RAGDOLL_PROBE`, rotate the neck/waist joint of every chr by 60°. Scenario `ragdoll-probe`: host + 1 client + 2 simulants, camera aimed at a simulant, screenshots.
  - Pass: the **remastered** body bends, the head follows, and the client looks the same.
  - Fail: stop and report; a fallback plan is needed.
- In the same step, log:
  - the world-space joint positions against the prop position (the inverse must be right);
  - the model node tree → matrix/joint map;
  - actiontype and the death function on the client for simulants and for players;
  - where the hit direction, hitpart and damage type can be read at death.

**2. Skeleton map + statue.**
- The joint/parent/matrix map for every human body.
- Capture + world conversion + write-back with `TEMP_RAGDOLL_FREEZE`. Scenario `ragdoll-statue`: kill a simulant (the `gunfunc` pattern: `give`/`equip`/`tp near bot1`/`aimat`/`trig`), then move the camera around (`look`, `tp`) and take screenshots. The body stays in its death-start pose with no drift, and the gun and head stay attached.

**3. Verlet + flat floor.**
- Particles, constraints, joint rebuild, the floor at the chr's ground height (chr+0xB8), tick from `PdTestPlayerTick`.
- Scenario `ragdoll-fall`: a screenshot every 0.25 s after the kill. The body collapses and comes to rest on the floor, with no stretching and no explosion of parts. The log shows it going to sleep.

**4. Death detection for everyone, push, lifetime.**
- Simulants and remote players on every PC, and your own body in the death camera.
- Starting velocity from the animation; the push from the shooter's direction; explosion deaths.
- The end at respawn, fade and `bot_spawn`.
- Scenario `ragdoll-deaths`, 2 copies: the client kills the host player, and both kill simulants, with one grenade kill. Both PCs log the start, push and end for every death, and none is left over after the respawns.

**5. Floor + wall collision, joint limits, sleep, budget.**
- Per-particle ground queries, line tests against walls, limit braces, the sleep rule, a cap on the number of queries per frame.
- Scenario `ragdoll-walls`: kill simulants standing next to a wall, on stairs and at a ledge (positions via `tp`). Pass:
  - no particle goes through the wall in the screenshots;
  - bodies slide down the stairs and fall off the ledge;
  - the cost log stays under 0.5 ms per frame with 8 ragdolls.

**6. Settings + stress.**
- The "Ragdolls" section, `ragdoll_enabled = false` gives the original behaviour, and `ragdoll_max` is enforced.
- Scenario `ragdoll-stress`: 8 simulants killed with explosions. Log the cost; no crash on host or client.

**7. Hands-on by the user** (`ragdoll-handson`: host + 1 client + simulants, up to the start of the match):
- the look and feel of deaths by gun, explosion, fall and the give-up key;
- bodies near walls and on stairs;
- the push strength.

Then tuning from the user's feedback.

**8. Cleanup + PR.**
- TEMP code → `tools/debug-bank/ragdoll.cpp`, noting the hooks, toml entries and the commit.
- A friends-release note.
- PR to `dev` with `gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`.

## Risks
| Risk | Fallback |
|---|---|
| The remastered body mesh doesn't skin from the N64 matrices (step 1 fails) | Find the XBLA bone upload (what `sub_82269470` does for guns: bone matrices passed to the shader) and hook there instead; re-plan |
| The head is a separate model with its own matrices outside `renderdata.matrices` | Apply `D_neck` to the head model's matrices at its own set-matrices call |
| A remote player's death isn't ACT_DIE on clients (a puppet) | Detect it from the player's death flag / health instead; found in step 1 |
| Clients don't know the hit direction or hitpart | Use the shooter→victim direction only, or the death animation's root motion |
| Too many collision queries | Ration them: only moving particles, ground refresh every N frames, sleep, a per-frame cap |
| Bodies clip into slopes or thin railings | Accept small clipping; floor offset by the particle radius |
| Body dies off screen and is first seen mid-animation | Capture on the first visible frame; it simply starts from that pose |

## Verification
- Each step has its scripted scenario (2 copies, logs + screenshots) read by Claude, and is committed when it passes.
- Final hands-on by the user, step 7, run from `pd-wt`:
  `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -Mute -Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2 -Scenario ragdoll-handson`.
  2 players (host + 1 client) plus simulants. It comes with a summary of the modified files and why.

## Findings

### Step 1: probe (2026-12-11, scenario `ragdoll-probe`): GO
- **Skinning.** With every chr bent 60° at the waist (matrix 1 and all matrices under it), the remastered body bends and the head and arms follow, on the host and on the client. So the XBLA meshes are skinned from the N64 matrices.
- **Hook registers at 0x82112DE4:** r22 = model, r29 = chr (model+4 == chr was checked), r1+96 = renderdata.
  - `renderdata.matrices` has already moved past the model's block, so `model->matrices` (+0x0C) is used instead.
- **World positions.** `matrix * inverse(rendermtx)` puts the root matrix exactly on the prop position, with the feet about 90 units below it and the neck about 45 above.
- **Human body map** (every body has skel 9 and 19 matrices):

  | Joint | Matrix |
  |---|---|
  | root (CHRINFO, at the prop position) | 4 |
  | waist | 1 |
  | neck (HEADSPOT under it; the head's nodes have no matrices of their own) | 0 |
  | left / right shoulder | 2 / 3 |
  | elbows | 5 / 7 (extra matrices 15 / 16) |
  | hands | 6 / 8 |
  | hips (under the root) | 9 / 12 |
  | knees | 10 / 13 (extra matrices 17 / 18) |
  | feet | 11 / 14 |

  Which side is left and which is right is to be checked in step 2.
- **Death flow** (simulant shot by the host):
  - ACT_DIE (4) at frame 1749, then ACT_DEAD (5) at 1838, then action 1 at 1913 with a jump in position (the respawn).
  - The client sees the same 2-3 frames later.
  - While dead, the prop sinks about 70 units, to the floor.
- **No push data on the chr in multiplayer:**
  - `lastshooter` (chr+0xEC) stays -1 and `hitpart` (chr+0x2FD) stays 0;
  - chr+0x40 is not act_die's extraspeed (it is 16.0 left over from the previous action, and 0 on the client).
  
  Step 4 will take the push from the player-hit message (chr_damage's send `sub_822ABD68` / replay `sub_821274A0`: attacker and victim on every PC) or from the death animation's own motion.
- Players: action 25 at the start of the match; a player's death is checked in step 4.

### Step 2: statue (2026-12-11, scenario `ragdoll-statue`): PASS
- With `pd_ragdoll_freeze`, both PCs log `start`, then `capture` on the same frame (ACT_DIE), then `end ... up` at the respawn, about 5.4 s later. The captured root is at the prop position on both PCs, within 10 units.
- The screenshots show the body standing in its first death pose through the whole death animation. From three camera positions (host and client) it stays at the same spot with no drift, and the head stays attached.
- A simulant drops its gun when it dies, so there is no held gun to follow. The name tag shows over whatever the crosshair aims at, not over the body.
- Killing a moving simulant from a script takes several short bursts with re-aiming (`tp near bot0 110`, `face bot0`, `trig 0 255 450`, × 4).

### Step 3: Verlet + flat floor (2026-12-11, scenario `ragdoll-fall`): PASS
- **Body models.** Joint ids differ between them: elbow 5 hangs under shoulder 2 in one model and under 3 in another. So the physics uses slots: neck, waist and shoulders are fixed by the game (0, 1, 2, 3), the root is the CHRINFO node, and the limbs are found from the tree. The map is logged once per model (`skeleton ... ok slots ...`).
- **The run** (2 PCs, the kill on the same frame):
  - The body buckles, then lies face down on the floor, in one piece.
  - It sleeps about 2 s after the death, with its lowest joints at floor + 6 (chr+0xB8 ground = -763, root -755). The game's own prop ends within 25 units of it.
  - It ends at the respawn.
- **Flat-floor limit** (seen in an earlier run). A simulant killed on a raised spot (root at y -323) stays at the floor read at death (-376), while the game's prop falls to -745. Step 5's per-joint ground queries fix this.
- **Scripted kills.** Shooting a roaming simulant is unreliable: it sprints away, and a teleport can go through walls. The test verb `hurt bot0 here` (main.cpp, TEMP_RAGDOLL) leaves it one hit from death and stands it on the host's spot, facing the host's way. Then `tp near bot0 150`, `face bot0` and `trig` kill it at a known place. The client is the camera.

### Step 4: deaths for everyone, push, lifetime (2026-12-11, scenario `ragdoll-deaths`): PASS
- **Per-frame work** moved to a hook at chr_tick's start (0x82111FF4, `PdHookRagdollFrame`), run once per level frame. The player input step it used before does not run while this PC's player is dead.
- **Player deaths.** A player's chr stays in ACT_BONDMULTI (25); its `player->isdead` is at **player+0xE0** in XBLA (the N64's 0xD8 + 8: `player_die_by_shooter` sub_820FD1F0 stores 1 at +224). It is set on every PC, the remote one 3 frames later.
  - A body starts when isdead is set and ends when it clears (the respawn).
  - Floor: `player->vv_ground` (+120).
  - The test verb `giveup on|off` (holds the give-up key) gives a scripted player death.
- **Starting speed.** The game picks the death animation from the hit, the same on every PC. It plays for a lead-in of 8 on-screen frames, and the ragdoll keeps its joints' speed × `pd_ragdoll_push` (150 %).
  - Waist speeds seen: gun deaths 3-5 units per 60th, rocket deaths 7-9 (the body lands about 2 m away), give-up death about 0.
  - The knees always get a 1.5 units-per-step kick forward, so a body that dies standing still folds instead of toppling like a plank.
- **Results on both PCs.** Simulants (gun, rocket) and the host player (give-up) start, sleep on the floor and end at the respawn; no body is left over.
  - The client sees the host's body slumped against stairs with its rocket launcher still in hand.
  - A player never sees their own body: the multiplayer death camera is the dead player's own first-person view.
- **Ground fallback fixed.** A body blown into the air keeps the game's ground (believed down to 1000 units below the feet). Before, it was put at the feet, and such bodies stopped 77 units above the floor.

### Step 5: floors, walls, budget (2026-12-11, scenario `ragdoll-walls`): PASS
- **Floors.** Each joint has its own floor from `cd_find_ground_at_cyl_ct`, asked from 30 units above it, every 4 frames (in turn) or after moving 8 units.
- **Walls and doors.** A joint that moves more than 0.75 units in a step is line-tested (`cd_test_los_oobok_findclosest_autoflags`, walls/floors, doors and glass). On a hit it stops 2 units off the surface and loses its speed into it.
- **Rooms.** The body's rooms are refreshed from the waist every 15 frames (`sub_82108488`).
- **Budget.** 64 queries a frame for all bodies together.
- **Results** (2 PCs):

  | Death | Result |
  |---|---|
  | Against a wall | The body lies along the wall's base with no joint through it |
  | On the raised floor (-480) | It sleeps at -474 (floor + 6) instead of hanging where it died, crumpled against the wall there |

- **Cost.** 26-58 µs a frame on average, 200 µs at most, about 10 queries a frame with one body awake.
- **Not done:** one-way limits for knees and elbows (only minimum distances keep them from folding flat). To be judged in the hands-on.

### Step 6: settings + stress (2026-12-11, scenario `ragdoll-stress`): PASS
- The settings are `pd_ragdoll`, `pd_ragdoll_push`, `pd_ragdoll_gravity` and `pd_ragdoll_max`, in the section "Ragdolls (each PC its own)" (`host = false`).
- **Cap.** Beyond `pd_ragdoll_max` moving bodies, the oldest ones (by start frame) are set asleep where they are. The log says "stopped: more than N bodies moving". The client, with the cap at 2, logged 2 stops and never had more than 2 bodies awake.
- **Off.** With `pd_ragdoll false`, live bodies end with "off" and no new body starts, so deaths play the game's own animation.
- **Cost** with 4 bodies at once in a pile, killed by rockets: 115 µs a frame on average, 263 µs at most, 33 queries a frame. There was no crash on either PC.
- **Lobby limit.** The lobby keeps only 4 simulants with 2 players (8 were asked for), so the 8-body check is done by the cap rather than by 8 simulants.

### Step 7: hands-on round 1 (2026-12-11) and fixes
The user said it works within the game's limits, and reported four problems:
- **Hips twist too much.** The chest and the pelvis shared only the waist particle, so the chest could spin freely about the spine (screenshot: the chest turned about 180° from the legs). Fix: four shoulder-to-hip braces (same side 0.75-1.05 of their capture length, crossed 0.8-1.05). Bending is still free; twist is limited to about 30°.
- **Standing deaths fold into a heap of overlapping limbs.** Fixes:
  - spacing links with only a minimum: knees apart, feet apart, knees and feet off the neck and waist, hands off the root;
  - a backward push on the neck and shoulders (`kTopple` 1.0), against the knees' forward kick, so the body topples over its knees;
  - a knee hinge (`KneeHinge`): a knee behind its hip-foot line is moved forward. "Forward" is the pelvis frame's z, its sign fixed at the start from the root's forward.
- **The body "blinks" between the death pose and the ragdoll.** A simulant killed while running keeps sliding (its prop moves through the death animation), and past 300 units the old "moved" rule ended the body: the animation showed for a moment, then a new ragdoll started. Fixes:
  - a respawn is now a jump of more than 200 in a single frame, and only for simulants;
  - a player's respawn is the end of isdead, because a dead player's prop can also jump.
- **Clipping into walls.** Not changed: the game's own death animations clip too.
- **Not handled:** bodies lying through each other. There is no collision between bodies.

### Step 7: hands-on round 2 (2026-12-11): PASS
The user said it looks good. The hands-on scenario now uses 4 MeatSims and four weapons (Falcon 2, Shotgun, Grenade, Rocket Launcher).

### Step 8: cleanup (2026-12-11)
- The TEMP_RAGDOLL code is in `tools/debug-bank/ragdoll.cpp`: the probe, the freeze, the `[ragdoll]` logs, the cost log, and the test verbs `hurt` and `giveup`.
- The development scenarios are in `tools/debug-bank/ragdoll-scenarios/`.
- Both hooks stay, since they are the mod.
- The friends README has a RAGDOLLS section.
