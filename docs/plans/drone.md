# Drone weapon: plan (branch `drone`, worktree pd-wt, 2026-12-20)

## Context

The mechanics session (PR #37, merged into `dev` 2026-12-20: research docs plus the probe
code parked in `tools/debug-bank/mechanics-probes/`; `src` in `dev` has none of it; last
commit with the code in place: 129e86c) proved a flying drone:
a thrown Laptop sentry that the owner's PC flies and syncs over our net channel 7. It
targets players, chases them and loses them when outrun. Open items from that probe:
the drone can't be hit while it flies, it has no attack of its own, there is no second
function, and it still looks like a laptop on a pole.

The user's design (2026-12-20):
- **Autonomous only.** Primary = **Patrol**: the drone zips around where it was deployed,
  locks onto enemies that come close, chases them (slower than a running player) and
  loses them when outrun. Secondary = **Guard**: it escorts its owner and attacks
  whoever comes near the owner.
- **Attacks follow the Laser:** Patrol fires the Laser's **stream** (its 2nd function: a
  short continuous beam); Guard fires the Laser's **blast** (its 1st function: pulses).
  The drone's beams get a colour of their own.
- **One drone per player; once it is shot down, a new one can be deployed after a
  cooldown** (host setting).
- Look: the single-player **CamSpy**.

### What the CamSpy gives (N64 decomp, `bondeyespy.c`, `playerreset.c`, `chr.c`, `lv.c`)
- It is a **chr** (PROPTYPE_EYESPY, BODY_EYESPY 0x6C, MODEL_CHREYESPY 0x1A0, file
  PCHREYESPY 0x771), created for the *local* player only (`player_init_eyespy`), and it
  is not networked. Hits on it use a chr hit radius of 12 and make electrical sparks. Its
  "darts" are `projectile_create(..., WEAPON_TRANQUILIZER)` (DrugSpy mode).
- Its hover: height 80–160 above ground, a bob of ±0.025/frame flipping every 120 ticks,
  speed capped at 9.5 forward and 15 sideways, velocity damped by 0.96 a frame.
- **Decision: keep the Laptop sentry as the carrier** (already networked, one per player,
  owner credited for kills) and borrow from the CamSpy only its **model** and its
  **hover feel**. A real eyespy chr would take one of the 12 chr slots (8 simulants
  online leaves none) and exists only on its owner's PC.

## Setup (step 0)

1. **Scheduled message first:** a one-shot CronCreate at ~17:10 today (4 h 30 min after
   the session start; check the clock with `date`) with the prompt
   "Continue from were your left off; if there is no work pending, you can stop".
2. Worktree `F:\Workspace\git\pd-wt`, which is on `dev` and behind. Pull `dev` (which
   now includes PR #37), then create branch `drone` from it. Also update the memory entry
   for the mechanics probes: PR #37 is merged. Check that no `perfect_dark` process is left over.
   The submodules there show `m`: they stay as they are.
3. Bring back from the debug bank (now in `dev` through PR #37) only what the drone needs:
   `src/pd_net_msg.h`, `src/pd_motion.h` (PutF32/GetF32, TestFindGround),
   `src/pd_status.h` (the kDamage part), `src/pd_drone.h`, plus their main.cpp/toml hook
   lines from `tools/debug-bank/mechanics-probes/mechanics-probes.patch`. Where the
   patch no longer applies cleanly on today's `dev`, take the code from 129e86c. The
   `drone-probe`/`drone-hit` scenarios come back from
   `tools/debug-bank/mechanics-probes-scenarios/`. Build, then rerun `drone-probe` as a
   baseline (the drone flies and syncs as it did in the mechanics session).
   `pd_net_msg.h` becomes permanent mod code (not TEMP), so the drone's channels (7 and
   new ones for beams and hits) are documented in it.
4. `docs/plans/drone.md` (this plan, in the repo), a CLAUDE.md "Drone weapon" section
   (same testing rules as the aim sensitivity mod, worktree host/clients) and a memory
   entry.

Test copies: host `pd-wt\out\build\win-amd64-release`, clients
`-Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2`,
`-Monitors 2,3,3 -MuteAll`. No simulants in any scenario unless strictly needed (then
MeatSims). Claude runs everything itself, commits each step when its scripted test
passes, and leaves the user's hands-on to the end.

## Steps

Each step lists its scripted test (scenario in `tools/test-scripts/drone-*`). Results are
read from `[test]`/`TEMP_DRONE` log lines and screenshots.

### 1. Probe: the CamSpy look on the sentry
- Load MODEL_CHREYESPY (0x1A0) in a multiplayer match (find modelmgr load/instantiate in
  the XBLA image via tools/re, starting from the N64 `body_instantiate_eyespy` callees),
  and draw it in place of the sentry's model on every PC, scaled and offset so the hover
  height looks right (the sentry is drawn ~18–58 above its prop position).
- **Fallback** if a chr model can't be put on an object: convert the CamSpy mesh into
  override files for the sentry's own model with the gun-model pipeline (`tools/models`,
  as the Remote Turret's model 0x19F). Same result for the players, more work.
- Also check where the hit sphere must sit (the model's centre against prop pos).
- Test `drone-look`: deploy, screenshot from both PCs at fixed spots.
- Hooks: TEMP_DRONE model-swap log.

### 2. The weapon
- A custom weapon in `pd_custom_weapons.h`: a free solo-only number (0x46–0x4E range,
  check the table and the MP weapon list), base/look = Laptop Gun 14, functions named
  **Patrol** / **Guard**, throw without DISCARDWEAPON (the gun stays: the Remote Turret's
  `ammoindex >= 0` path). Simulants don't pick it as a weapon (`IsCustomNoBot`-style list,
  line 195). Optional, after the hands-on: a recoloured gun look.
- Trigger: deploys a drone if none is alive and the cooldown is over; otherwise a click
  and a HUD message ("Drone ready in N s"). One drone per player.
- Function toggle: sets the live drone's mode (Patrol ↔ Guard). Only the owner's PC needs
  the mode, since it alone drives the drone. A new drone starts in the selected function.
- A plain Laptop sentry keeps working: every hook checks that the object is a drone (a
  set of drone props per owner gamertag).
- Settings block `pd_drone_*` in `pd_weapon_settings.h` (host: cooldown 20 s, HP,
  ranges, speeds, damage) and rows in the F8 mod menu.
- Test `drone-deploy`: deploy, cooldown refused, toggle, plain Laptop throw still a
  normal sentry.

### 3. Flight: hover and patrol
- Reuse pd_drone.h's moves (owner's PC decides, channel 7, every PC moves its copy,
  `obj_onmoved` sub_822123D0, flight ended on first move).
- CamSpy feel: height above ground (TestFindGround) kept within 80–160, the bob above,
  smooth acceleration and damping instead of straight-line zips, yaw turned toward
  travel/target (real rot +0x1C).
- Patrol: random points within a radius of the deploy point, kept only with a clear line
  (RicoFindWallVisible plus 40 past it).
- Test `drone-patrol`: position logs on both PCs agree within a few units; it never
  leaves the level or enters a wall over 60 s.

### 4. Targets: lock, chase, lose, guard
- Own targeting on the owner's PC: the nearest enemy (players and simulants, team-aware)
  within lock range with a clear line. The native autogun stays silent (hook 0x82207B08
  firing = 0) and its own aim is not used.
- Patrol: lock → chase at ~4/frame (players run ~6) → lost when farther than the lose range
  or out of sight for N s → patrol again around the last point.
- Guard: follow the owner (behind/above, keeping a clear line), engage enemies within the
  guard radius of the owner, then return to the owner. Owner dead → Patrol at that spot
  until they respawn, then go back to the owner.
- Test `drone-chase` (client = target, pushed with `track`/teleports) and `drone-guard`.

### 5. Attacks: stream and blast
- Patrol = **stream**: a short beam (Laser stream range 300) drawn from the drone to its
  target on every PC while locked and in range. Damage ticks credited to the owner
  (pd_status kDamage, owner gamertag; proven in mechanics step 8).
- Guard = **blast**: pulses at the Laser's fire rate drawn as travelling beams
  (beam_create sub_82182130 / Carom's beam-between-two-points), with hits decided on the
  owner's PC by a line test at fire time.
- Damage and rate default to the Laser's own values (read the Laser's funcdefs:
  gset_get_damage sub_821864A8), and are host settings.
- Colour: the drone's beams get their own colour via the beam colour join at 0x82182C90
  (as the Carom's tint). Default: amber; the user judges it at the hands-on (setting).
- Sounds: the Laser's fire/stream sounds at the drone via pd_sound.h (ps_create).
- The beams are sent on a channel with {owner, kind, from, to}; every PC draws them.
- Test `drone-attack`: damage reaches the target, a kill credits the owner, beams
  visible in screenshots on both PCs, no damage to teammates/owner.

### 6. Toughness: shot down
- Hit sphere (radius from step 1) at the drone on every PC. On the shooter's PC each shot
  (Carom's fire-time ray hook) is tested against the spheres of other players' drones;
  a hit sends {owner, damage} to the owner. Explosions: the owner's PC tests each new
  explosion against its own drone.
- Sparks on hit (sparks_create electrical, as the CamSpy). The owner keeps HP (host
  setting) and at 0 destroys it for everyone: a small explosion (the Laptop's type 3,
  since the Phantom has made type 2 harmless), every copy removed (the Remote Turret's
  sync-id handling of deactivated sentries), cooldown starts, HUD "Drone destroyed".
  Destroying an enemy drone is credited in a HUD message only, not as a kill.
- Test `drone-shoot`: Falcon shots from the client bring it down after N hits; an
  explosion nearby damages it.

### 7. Edge cases (3 copies)
- Owner dies (the drone stays), owner leaves (drone removed), match end/restart (state
  cleared at lv_init), two players' drones at once, re-deploy after cooldown, team match
  (no teammate targets), a simulant as a target (MeatSim, only here).
- Test `drone-edge` with `-Copies 3`.

### 8. Hands-on scenario and docs
- `drone-handson` scenario (up to the match start, weapon given, no simulants) +
  `tools/test-scripts/README.md` entry; research notes into
  `docs/research/custom-weapons.md` ("Drone"), addresses into memory/re-findings.
- Then the user's hands-on: look, hover feel, patrol/guard behaviour, beam colour, damage,
  toughness, cooldown, name. After the OK: TEMP_DRONE code → `tools/debug-bank/drone.cpp`
  (+ scenarios), PR to `dev`
  (`gh pr create --repo alberto-oliveira/Perfect-Dark-XBLA-PC-Recomp --base dev`).

## Critical files
- `src/pd_drone.h` (new from the bank: flight, targeting, attacks, hits),
  `src/pd_net_msg.h`, `src/pd_motion.h`, `src/pd_status.h` (restored)
- `src/pd_custom_weapons.h` (registry entry, no-bot list), `src/pd_weapon_settings.h`
  (settings + mod menu rows), `src/main.cpp` (hooks), `perfect_dark_config.toml` (hook
  table)
- Reused: Carom beams/ray (`pd_ricochet*`/`RicoFindWallVisible`), Remote Turret findings
  (deploy without discard, sentry sync id, explosion message), Phantom explosion tint.
- `tools/test-scripts/drone-*`, `docs/plans/drone.md`, `docs/research/custom-weapons.md`

## Verification
- Every step: `"tools\Build and Test.bat" -Copies 2 -Monitors 2,3 -MuteAll -Clients
  F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2 -Scenario
  drone-<step>` (3 copies for step 7); pass = `[test] done:` on all copies, the
  TEMP_DRONE checks in the logs, and screenshots.
- Regression: a plain Laptop sentry, the Carom LX beam colour and the Phantom's orb burst
  are unchanged.
- Final: the user's hands-on with `drone-handson`.

## Status (2026-12-21): COMPLETE

The user's seventh hands-on was OK ("perfect"). Cleanup: the TEMP_DRONE code is in
`tools/debug-bank/drone.cpp`, the development scenarios in
`tools/debug-bank/drone-scenarios/` (`drone-handson` stays); PR to dev.

Steps 0-8 done, each with its scripted test (README: "The Drone"); step 8's scenario and
notes are in (docs/research/custom-weapons.md "Drone").

### First hands-on (2026-12-20) and its fixes (step 9)

The user's findings, and what changed:

- **The stream went through walls; the drone saw players in other rooms and flew through
  walls and doors.** Sight and flight now use the game's collision test (cd_test_los
  through PdSwapLineClear, walls and doors), not the Carom's visible-geometry test. Every
  step of the flight is line-tested first (its size past it): blocked, it stops there.
- **The stream was drawn to the wrong player on the other PC** (each PC numbers its own
  player first). Attacks now name the target by gamertag (a simulant by "#" and its
  number), and each PC finds that chr itself.
- **In-hand look and single use:** the Drone is held as an N-Bomb, the function is picked
  before the throw, and the throw takes it from the hand (no cooldown any more). A new one
  comes from a pickup; throwing one while a drone is out replaces it (the game frees the
  old sentry; the new one may reuse its object, so a new flight marks a new throw).
- **Easier to see:** drawn at twice the CamSpy's size.
- **Guard higher:** 240 above the owner's floor (lower under a low ceiling).
- **The beam's green outline** from the owner's view: the Laser's glow texture is blue, so
  amber turned green at the edges; the colour is now red-orange (0xFF5A1E).
- **Patrol moves in X, Y and Z:** each patrol point gets a random height (60-240 over the
  floor).
- **Guard fires too often, with perfect aim:** one blast every 1.5 s, and only
  `pd_drone_blast_accuracy` (60%) hit; a miss flies past the target and does no damage.

Open points for the next hands-on:

- The beams' colour from the owner's view; how easy the drone is to see.
- The stream's sound: the Laser's stream has no shot sound, so the blast's repeats; the
  real looping hum (0x8065) needs a handle to stop it.
- "One per life" was read as: a new Drone only from a pickup (the arena's weapon slots or
  a crate); respawning does not give one.
- A team match: teammates should never be targets (the game's chr_compare_teams decides;
  not tried, the Teams menu path isn't recorded).
- After that: TEMP_DRONE code to tools/debug-bank/drone.cpp, PR to dev.

### Second hands-on (2026-12-20) and the rework (plan steps 1-10)

The user's findings and wishes, and what changed:

- **It tended to disappear, mostly in another room than its victim.** The prop kept the
  rooms it was thrown in, and the game draws a prop only when one of its rooms is on
  screen. PdDronePlace now re-registers the prop (prop_deregister_rooms sub_821FA2F8,
  prop_register_rooms sub_821FA350) whenever a room at its spot is missing from its list.
- **Hard to see:** the CamSpy repainted a light, cool steel with a glowing red-orange lens
  (make_drone.py: file 0x299, mesh 0x29A, slot 0xD18), drawn at 2.5x.
- **The weapon is the Slayer** (the user's pick): Deploy (1st function: the Laptop's deploy
  throw, the Slayer shot's noise and animation, the gun kept) and Change Mode (2nd: the
  remote mine's Detonate, the detonator in the left hand). Its own ammo type (0x1D), one
  drone a pickup; rockets never refill it. The empty Drone stays while its drone is out;
  with none out and none left it leaves the inventory. With no drones left the game keeps
  the 2nd function selected (as the remote mines' detonator): the trigger is Change Mode by
  itself, and Deploy again once a drone comes. A new drone starts in the last mode chosen.
- **The shot vanishes, the smoke stays:** every PC hides a new drone for 0.5 s and puts a
  smoke plume and the Slayer's sound where it was launched.
- **A new drone blows up the old one:** the game already does it (one Laptop explosion where
  the old one was; drone-replace).
- **Patrol fires the Laser's shot**, not the stream: both modes blast, each with its own
  damage, rate and accuracy (`pd_drone_patrol_*`, `pd_drone_blast_*`; rules blob v3).
- **Cloaked targets: a toggle**, `pd_drone_sees_cloaked` (host, default on).
- **The HUD**: a small tag on the left (DRONE PATROL/GUARD, NOT DEPLOYED, NO DRONE OUT,
  DRONE DESTROYED).
- **The launcher in the CamSpy's colours** (make_drone.py): gunmetal with red-orange glass,
  the loaded rocket in the drone's steel, the detonator to match; model 0x1B1 for the third
  person and pickup.
- Found on the way: the game loads a drone into the left hand's clip too (the Swap Mine's
  issue); it is moved into the right hand's clip once that and the reserve are empty.

Open points for the third hands-on:

- How the launcher and the drone look in lit and dark arenas; the HUD tag (screenshots
  don't hold the overlay, only its TEMP log was checked).
- drone-walls: the drone once locked on a player 1400+ away in the next room for 3 s (also
  before the rework): probably a real sight line through a far doorway.
- A team match (not tried).
- After that: TEMP_DRONE code to tools/debug-bank/drone.cpp, PR to dev.


### Third hands-on (2026-12-20) and its fixes

The user liked the drone's look. Found:

- **It still shot through walls** (a Guard drone in Felicity's room 1, the client in the
  corridor next to it). The game's line test (cd_test_los_oobok_findclosest_autoflags) only
  checks the walls of the rooms it walks through from its start, so from the drone's side
  it missed walls of the rooms beyond. A TEMP sweep (`pd_drone_temp_sweep`,
  drone-sightprobe) found 261 of 418 lines around that spot clear one way only.
  `PdDroneSees` now needs a clear line both ways: no lock from behind the wall, a lock in
  the open room (drone-sightprobe).
- **The launch smoke**: darker and smaller (smoke type 1, small dark-grey puffs, was 3).
- **Blocky orange on the launcher**: make_drone.py's glow is now a blurred, soft-edged mask
  blended over the metal (it was a per-texel cut on the Slayer's noisy texture).
- **The launcher smaller**: the first-person gun and rocket are scaled by 0.85 about the
  right hand's grip (the rocket stays seated, the reload fits: drone-gunlook reload shots).

Open: the drone-walls lock 1400 away from room 13 down into room 11 is clear both ways too:
probably a real view across Felicity's hall.

### Fourth hands-on (2026-12-20): it clipped into walls

All good but for the drone sinking into walls. Its flight line-tested only one line ahead
of its centre (its sides, ~50 across, and its bob were not), and from its own side only.
Now `PdDroneKeepClear` (main.cpp) measures the nearest wall in 10 directions (4 sides, 4
diagonals, up, down; each line both ways, the hit from cd_get_obstacle_pos) and pushes it
out to kClearSide 32 / kClearUpDown 24, every frame and on the Guard point (behind an owner
backed up to a wall). drone-walls with a TEMP nearest-wall log: old flight 9 s of 54 within
20 of a wall (3 under 10), new flight none.

### Fifth hands-on (2026-12-20): explosions in the wrong place

- **Two explosions when a new drone replaces the old one.** laptop_deploy (sub_8221E5C8)
  blows up the old sentry at its prop's position (the explosion call at 0x8221E678, r4 pos,
  r5 rooms, r11 prop), but on the thrower's PC the new throw has sometimes already moved the
  old object to the launch point: a blast at the new drone and its owner
  (drone-replace-near: host at the old drone, owner at the launch point). The hook
  `PdHookDroneReplaceBlast` puts a drone's blast where that PC last drew it (`g_last_pos`,
  recorded each frame) in that spot's rooms.
- **The game's own damage count** (obj+0x4C, limit 1000) rose on every PC's copy when a
  blast went off near it (247 on a copy): at the limit that PC's game would blow the drone
  up by itself, wherever its copy was. It is kept at 0 on every PC; the drone's health is
  the owner's brain's.
- Copies of a moving drone differ by a few frames of network lag (~25 units at patrol speed).

### Sixth hands-on (2026-12-20): the shot-down blast rooms away

The replacement blast was right. The shot-down blast still went off elsewhere after a chase
across rooms: the explosion's position was right (both PCs logged it at the drone), but its
rooms were the prop's registered list, which only grew ([1 3 23 24] over room 24:
obj_onmoved adds rooms, and PdDronePlace re-registered only when one was missing). The
game placed the blast by the list's first room, 1. PdDronePlace now re-registers whenever
the list differs from the rooms at the drone's spot (drone-walls: 56 of 56 TEMP room lines
match).
