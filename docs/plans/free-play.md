# Free play: an autopilot that plays the mods and reports bugs

## Context

There are 15 custom weapons, mostly tested one at a time with short scripts. Bugs are most likely when they are combined in normal play, and the user rarely gets to play with friends, so those evenings should not go to finding bugs. The goal is unattended matches in which the three test copies play by themselves with the real controls, record what happens, and leave a report.

Claude can't aim in real time, because each decision takes seconds. So there are two layers:
- **Autopilot** (C++, in the game): moves, aims, fires and uses each weapon, every frame.
- **Director** (Claude, or a session script): picks weapons, arena, lag and goals, and reads the results.

**Decided by the user**
- Built in the worktree `pd-wt`, on branch `free-play`, which Claude creates from `dev`.
- Claude may start and close its own copies at any time: muted, only copies it started, and never while other copies of the same checkout are running.
- All 15 weapons get a playbook, in three groups.
- Sessions play **several matches in a row** in the same running copies, to catch crashes between matches.
- Matches are played **with and without simulants**, some with as many as 8.
- The **arena is random** for each match, from every arena in the list.
- Bugs found are **reported, not fixed**. The user picks which to fix, on separate branches.

## What already exists and is reused

| Need | Existing piece |
|---|---|
| Per-frame tick on the game thread | `PdTestPlayerTick` in `src/main.cpp` (hook 0x820F29A4) |
| Pad input without window focus | `pd::TestInputDriver` in `src/pd_test_input.h` |
| Turning through the real mouse path | `PerfectDarkApp::OnMouseLookDelta`, as the `mouse` test command does |
| Live commands during a match | `TickTestPipe` in `src/perfect_dark_app.h`: reads `test_cmd.txt` every 200 ms |
| Is there a wall between two points | `PdDartWall` in `src/main.cpp` |
| Map points and their positions | `pd::stages::PadsFile` in `src/pd_stages.h`; waypoints at 0x82643828 |
| Players, simulants, pickups, crates | `src/pd_player.h`, `src/pd_chr.h`, `g_pickups` / `g_crates` in `src/pd_weapons.h` |
| Hits and deaths | Existing hooks on `chr_damage` (0x82128200), the player-hit function (0x821274A0) and `player_die_by_shooter` (0x820FD1F0) |
| Live weapon state | `g_orbs`, `g_nodes`, `g_bonds`, `g_salvos`, `g_mines`, `g_ghost`, `g_wall` in each weapon's header |
| Internet-like conditions | `net_sim_latency`, `net_sim_jitter`, `net_sim_loss`, `net_sim_burst_ms` in the SDK |

(Earlier I said real internet lag could not be covered. These settings can simulate it.)

## Design

### 1. Autopilot: `src/pd_autopilot.h`, with its glue in `main.cpp`
Header-only and commented for learning. It only runs with the test pipe on and `auto on` given, so nothing changes in normal play or in the friends build.

- **Navigation.** Reads the simulants' waypoint graph and finds its own route (A*). It does not call the game's route builder, which keeps its search state in the shared waypoints and could disturb the simulants. It respects one-way links.
- **Getting unstuck.** With no progress for 1.5 s: press Use (doors), then sidestep, then take another route. After 10 s it logs a `stuck` event and moves on.
- **Fighting.** Only targets it can see. It has a reaction delay, a limited turning speed and an aim error, set by a `skill` value, so fights last long enough to exercise the weapons.
- **Goals:** `roam`, `hunt <player>`, `goto <x y z>`, `collect <weapon>`, `hold`.
- **Mischief.** A set share of actions (15% to start) is deliberately odd: switching weapon mid-charge, reloading mid-action, firing at a wall point-blank, running into another player's trap. Interruptions are where combination bugs are likely.
- **Seeded randomness.** The seed is logged. A match won't replay exactly, but the same plan can be run again.

### 2. Playbooks: `src/pd_autopilot_weapons.h`
One small state machine per weapon. Each says what it wants (hold or release the trigger, change function, preferred distance, where to aim), and the autopilot carries it out.

| Group | Weapons | What they must do |
|---|---|---|
| A: aim and fire | Shredder, Stalker, Longshot, Gemini, Scorpion, Detonator Crossbow | Both functions; scope; bind two enemies; guide a salvo; detonate near an enemy |
| B: hold and release | Chronos, Charge Dart Rifle, Warden, PSG | Every charge level; keep the coil on; raise the barrier under fire and return the lance; stop, recall and collapse the orb |
| C: placed or lasting | Swap Mine, Drone, Arclight MKII, Pulsar DD-4E, Phantom | Throw and teleport; deploy and change mode; three emitters across a passage, then Overload; timed and proximity orbs; play as the ghost |

Any other gun gets plain fire with both functions.

### 3. Recorder: `src/pd_flight_recorder.h`
Each copy writes one JSON line per event to `logs\freeplay-<match>.jsonl`. All copies run on one PC, so the system clock lines them up.
- **Events:** playbook steps, shots, hits, deaths, pickups, weapon changes, bonds, stuns, ghosts.
- **Snapshot four times a second:** every player as this copy sees them (position, weapon), its own health, ammo and active effects, counts of orbs, emitters, mines and drones, and frame time.
- (Planned: the last 30 s in full detail and a screenshot when something looks wrong. Not needed: four snapshots a second are small enough, about 100 KB a minute, to keep all of them.)

### 4. Checks and report: `tools/freeplay/analyze.py`
Reads the three recordings and logs and writes `report.md`:

| Check | Flags |
|---|---|
| Alive | Crash line, copy gone, no snapshot for 5 s while playing, or a phase between matches that takes far too long |
| Between matches | Effects or objects left over from the last match; a copy that doesn't reach the next one |
| Movement | Player or simulant stuck, fallen out of the map, not respawned after 20 s |
| Effects | Stun, slow, bond, ghost or barrier lasting past its own setting plus a margin |
| Copies agree | Position, weapon held, orb/emitter/bond counts or kill totals that differ for more than 2 s |
| Weapons | Trigger used but nothing fired, ammo negative or above the maximum |
| Performance | Frame-time spikes and what was active; memory growth from match to match |
| Coverage | Arenas played, and which of the 105 weapon pairs really met: both in use within a few seconds and near each other |

Each finding gives the time, copy, weapons involved, evidence lines and how often it happened. Values that are only right on the victim's own PC (health, shield) are never compared between copies.

### 5. Sessions: `tools/freeplay/run.py` and scenario `tools/test-scripts/free-play/`
- Each player gets two custom weapons and a regular gun at every spawn. Six custom weapons a match give up to 15 pairs, so covering all 105 once should take about 10-12 matches: about an hour at 5 minutes each. The simulant mix and the ways of ending a match are spread over several such rounds.
- See "Between matches" and "Simulants" below for what changes from match to match.
- A watchdog notices a crashed or frozen copy, saves its files, restarts the set and carries on.
- It backs up the copies' toml files first, closes only the process ids it started, and stops if the disk runs low.
- Output: `out\freeplay\<date-time>\` (not in git).
- **Random arenas:** each match draws from the whole Arena list: the game's own 16, the four solo stages (Villa, Chicago, Area 51, Carrington Institute), Atrium and Spires, 22 in all.
  - Drawn like a shuffled deck: no arena repeats until all have been played, so 22 matches cover every one. Pure chance would leave some out for a long time.
  - The shuffle comes from the session's seed, which is logged, so the same order can be run again. `--arena <stage>` fixes one arena, to chase a bug found there.
  - Weapons and simulant counts are drawn separately, so they meet different arenas in each round.

**Between matches.** Leaving a match has crashed before (freed characters and models still in use), so this is tested on purpose, not just passed through:
- The same copies play a chain of at least 5 matches before they restart. One long chain of 15 or more looks for slow leaks.
- Each match ends in one of these ways: time limit, score limit, the host ending it, or a client leaving and joining again.
- Some end at a bad moment: orbs, emitters, drones or mines out, a bond or stun running, a ghost alive, a player dead or mid-charge.
- The next match has another arena, and usually other weapons and another number of simulants. Now and then the same match is played twice in a row, because loading the same arena again is a case of its own.
- The recorder marks each phase (`ending`, `game over`, `lobby`, `loading`, `playing`), so a crash or freeze is reported with its phase and with the matches before and after it.
- At the start of each match, everything from the last one must be gone: no orbs, emitters, bonds, ghost, stun or mines left over on any copy.

**Simulants.** Every session mixes these; the count is set through the lobby menus between matches:

| Matches | Simulants | Looks for |
|---|---|---|
| About 40% | None | Player against player, the cleanest evidence |
| About 35% | 1-4, mixed difficulties | Custom weapons used by and against simulants |
| About 25% | 8 (11 fighters with the 3 players; the engine's limit is 12) | Crashes under load, full lists, frame time, simulants missing on a client |

- Simulants pick up and use the custom weapons too, except the Drone, which they never use.
- The recorder also logs each simulant (position, weapon, health on the host, effects), and the checks cover them: same number and same positions on every copy, none stuck, none keeping an effect too long.

### 6. Director commands
New test-pipe commands: `auto on|off`, `auto goal ...`, `auto weapon <n>`, `auto skill <0-100>`, `auto mischief <percent>`, `auto status`. A small helper writes the command file under another name and renames it, so the game never reads half a file.

## Steps (one commit each, after its test)

**First action once the plan is approved: schedule the user's message.** `CronCreate`, one time only (`recurring: false`), for **2026-12-27 03:04** local time (two hours after the user asked, at 01:04), cron `4 3 27 12 *`, with exactly this prompt:

> Continue from where you left off; if there is no work pending, you can stop

- If the plan is approved after 03:04, schedule it for two hours after the approval instead, and tell the user.
- It lives only in this session: it is lost if the session is closed, and it waits if Claude is busy at that moment.

| # | Work | Done when |
|---|---|---|
| 0 | Branch `free-play` in `pd-wt`; this plan as `docs/plans/free-play.md`; build check | The build runs `basic` |
| 1 | `auto` commands, route finding, walking, getting unstuck | **Go/no-go:** 1 host + 1 client roam 10 minutes each on Felicity (closed), G5 Building (vertical) and Villa (open), at least 90% of goals reached, no unresolved stuck. Then 2 minutes on each of the other 19, to list where walking fails |
| 2 | Seeing, aiming, plain fire, reload, pickups, death and respawn | Two copies fight with Falcon 2 and CMP150 for 10 minutes, with kills on both sides |
| 3 | Recorder and `analyze.py` | It catches faults made on purpose (a player held still, one moved on one copy only, a copy closed) and stays quiet on a clean Falcon match |
| 4 | Sessions, watchdog, chains of matches, simulants set from the lobby | One hour unattended with regular guns: chains of 5 matches, every way of ending one, and 0, 4 and 8 simulants; and a report |
| 5 | Playbooks A | Each weapon's log shows both functions used and their effects landing |
| 6 | Playbooks B | The same, including every charge level |
| 7 | Playbooks C | The same, including becoming the ghost and being cured |
| 8 | Mischief, all 105 pairs, the whole arena deck at least once, the full simulant mix, matches ended at bad moments, one chain of 15 or more; then again with lag (60 ms, 15 ms jitter, 1% loss) | Coverage table full; findings sorted into real bugs and false alarms |
| 9 | Findings report; README, `docs/handoff.md`; PR to `dev` | The user reviews |

**If step 1 fails** on an arena (lifts, ladders, manual doors), those links are left out of the graph and that arena is played in part. It stays in the deck, and the report says which parts were not reached. If walking is unreliable everywhere, I stop and come back to the user before building the rest.

**Time:** roughly 4-7 hours of my own time, a loose guess. Nearly all of it is builds and matches playing out, not writing.

## Files

- **New:** `src/pd_autopilot.h`, `src/pd_autopilot_weapons.h`, `src/pd_flight_recorder.h`, `tools/freeplay/run.py`, `tools/freeplay/`, `tools/test-scripts/free-play/`, `docs/plans/free-play.md`
- **Changed:** `src/main.cpp` (one call in `PdTestPlayerTick`, recorder calls in the hit and death hooks), `src/perfect_dark_app.h` (the `auto` commands), `tools/test-scripts/README.md`, `docs/handoff.md`
- **Hooks:** none expected. If one is needed, check first that its address is free in `perfect_dark_config.toml`: only one hook fits per address.
- **Debug code:** the autopilot and recorder are permanent tools, off by default. One-off probes are tagged `TEMP_AUTO` and moved to `tools/debug-bank/` in step 9.

## Verification

**By Claude:** the "Done when" column, from logs and game screenshots. Before each run, list the `perfect_dark` processes and start times. After the last step, run `basic` and `sims-leave` to confirm that nothing changes with the autopilot off.

**By the user**, both optional for the PR:
1. **Watch** (0 players): a 5-minute match on monitor 2. Does the play look varied and sensible?
   `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario free-play -ExtraArgs pd_file_override`
2. **Play** (1 player): scenario `free-play-handson`, where the user is the host against two autopilots. Do they use the weapons as a person would, and what do they never try?

## Limits

- It can't judge feel, sound, HUD overlays or most visual glitches.
- Simulated lag is not a real connection between three different PCs.
- It finds what the checks look for, plus crashes. New kinds of bug found by hand should become new checks.
- The Arclight simulant leak is already known. Matches with simulants will probably show it again: the report lists it as known, not as new.
- With 8 simulants, three copies on one PC may run slowly for that reason alone. Frame times are compared with a regular-guns match with 8 simulants, not with an empty one.
- The three-copy sessions also cover the pending check of the Charge Dart Rifle, Warden, PSG and Arclight MKII with a third PC watching.

## Results (2026-12-27)

What was built follows the plan, with these differences:

- The sessions are run by `tools/freeplay/run.py` (Python), and the scripts for the copies are written for each
  session by `make_session.py`. The two fixed scenarios are `free-play` (to watch) and `free-play-handson`.
- Everything is recorded four times a second, so there is no separate "last 30 seconds".
- A pilot left with its fists for a second gets one of its own weapons back, with ammo. Without this a third of
  a match was boxing.
- `run.py` saves the copies' settings files with each session, and plays about one match in ten twice in a row.
- Not as planned: the walking test was not 10 minutes per arena. Every arena was walked during the sessions instead;
  the report's table "Arena (stage)" shows how it went.

The bugs are in `docs/research/free-play-findings.md`.
