# Simulant behaviour research

How hard would it be to give simulants (the multiplayer bots) new behaviours, which ones
are worth doing, and what has to happen so they behave well online?

This is the first, **static** pass: the answers come from the game's code (`tools/re`,
`generated/default`) and the N64 decomp (`src/game/bot*.c`, `chr.c`). Nothing has been
tested in game yet. The open questions that need a test round are listed at the end.

Each address is marked **(verified)** when the code shows it plainly (a structural
match with the N64 function, a debug string, or an earlier test) or **(guess)** otherwise.

## Summary

- **The host runs every simulant's brain; the joined PCs show puppets.** On a joined
  PC, `bot_tick_unpaused` (the whole AI) never runs (verified, 0x820C9248).
- So **any change to what a simulant decides** (whom to attack, where to go, which
  weapon, when to shoot, how fast it turns) runs on the host only, and the joined PCs
  see the result through what the game already syncs: position, facing, held weapon,
  firing, cloak, hits and deaths. These behaviours are **easy to make work online**.
- **New body actions** (sidestepping, crouching in cover, a taunt animation) are
  harder: the puppets work out their animation from how they move, and only position,
  velocity and one facing angle are synced. Whether a strafing simulant looks right on a
  joined PC needs a test.
- **New effects** (a simulant detonating mines, a custom ability) need our own sync:
  the host blob (192 bytes per key, twice a second) or the hit message's flag bits,
  as the custom weapons already do.
- The vanilla AI is simple in ways that are easy to improve: simulants **stand still**
  when at a good distance from their target, **never sidestep**, ignore who is shooting
  them while they chase someone else, and only 12 fixed personalities exist. They also
  **chase a target they can't see straight to its real position** (`bot_choose_general_target`
  keeps the target, and ADVANCE runs `chr_go_to_prop` to it): they cannot be lost or
  ambushed.

## How a simulant works (N64 decomp, matches XBLA)

Each simulant is a chr with an aibot (chr+724; the layout is the N64 `struct aibot`,
see `src/pd_chr.h`). Its settings are in its simulant config (116 bytes each at
0x826414F8): **personality at +111 (0x6F)** and **difficulty at +112 (0x70)**
(verified, read by `bot_calculate_max_speed` sub_820C3A08).

Every frame, `bot_tick` (sub_820C9150, verified) does:

1. `bot_tick_unpaused` (sub_820C6268, verified): the brain. It
   - reloads, switches weapons, turns the cloak on and off;
   - for a team with no human, picks a scenario command every 20-60 s (King of the
     Hill, Capture the Case, ...);
   - when it needs a new task (`myaction == MA_AIBOTMAINLOOP`), chooses one:
     fetch a weapon, follow, attack, defend a spot, go to a position or a prop;
   - checks that the current task is still valid;
   - `bot_choose_general_target`: picks the target it looks at;
   - `botinv_tick`: may switch to a better weapon;
   - decides whether each hand fires (target in sight, in a 45° cone, and the
     difficulty's shoot delay has passed).
2. Turns towards the target (or along its path), with the difficulty's aim error
   ("zeroing").
3. `bot_apply_movement` + `chr_tick`: moves and animates the body.

**Tasks** (`chr->myaction`): GETITEM, ATTACK, FOLLOW, DEFEND, GOTOPOS, GOTOPROP,
DOWNLOAD. Everything a simulant does is one of these plus the firing decision.

**Distance keeping** (`botcmd_tick_dist_mode`, XBLA sub_820CA5E8 (guess)): while
attacking or following, the simulant compares its distance to the target with the
held weapon's range band (`g_BotDistConfigs`):

| Mode | When | What it does |
|---|---|---|
| BACKUP | too close | runs away from the target (`chr_run_from_pos`) |
| OK | in range and in sight | **stops** (`chr_try_stop`) and shoots |
| ADVANCE / GOTO | too far or out of sight | runs to the target (`chr_go_to_prop`) |

**Movement.** `bot_tick` sets `speedmultforwards` to 1 while the simulant runs a path
and to 0 otherwise; `speedmultsideways` is **always 0**. `bot_update_lateral`
(called from the chr movement code, N64 chr.c ~608) turns both into a move, and the
normal chr collision then applies, like for a player. The third-person animation is
chosen by `player_choose_third_person_animation`, the same function players use, which
has strafe animations. So the engine supports a sidestepping simulant; the AI just
never asks for it.

**Personalities** (config +111):

| # | Name | What the code does |
|---|---|---|
| 0 | General | default |
| 1 | PeaceSim | `bot_passes_peace_check` (sub_820C4538, guess): never targets |
| 2 | ShieldSim | fetches a shield before fighting |
| 3 | RocketSim | prefers explosive weapons (weapon scores) |
| 4 | KazeSim | attacks on sight, no distance keeping |
| 5 | FistSim | Unarmed only |
| 6 | PreySim | attacks the enemy with the least health |
| 7 | CowardSim | `bot_passes_coward_check` (sub_820C45D8, guess): fights only weaker weapons |
| 8 | JudgeSim | attacks the leader |
| 9 | FeudSim | attacks its first killer for the whole match |
| 10 | SpeedSim | runs at 14 instead of 7.6-11.2 |
| 11 | TurtleSim | runs at 3.5, double shield |
| 12 | VengeSim | attacks its last killer |

They are short `if (type == N)` checks spread through the code (XBLA personality
reads in `bot_tick_unpaused` at 0x820C6698, 0x820C6B54, 0x820C761C). A value above 12
falls through to General everywhere, which leaves room for new ones.

**Difficulty** (config +112): `g_BotDifficulties` at **0x825C07B8** (verified; 32-byte
rows, the N64 values unchanged):

| | shoot delay | zero speed min-max (rad) | zero time | turn unzero | dizzy amount |
|---|---|---|---|---|---|
| Meat | 90 | 0.26-0.52 | 600 | 10 | 1000 |
| Easy | 60 | 0.12-0.24 | 360 | 10 | 1000 |
| Normal | 30 | 0.07-0.14 | 180 | 4 | 1500 |
| Hard | 15 | 0.03-0.07 | 90 | 2 | 2500 |
| Perfect | 0 | 0-0.03 | 45 | 1 | 4000 |
| Dark | 0 | 0 | 0 | 0 | 4000 |

Difficulty also sets run speed (`bot_calculate_max_speed` sub_820C3A08: constants at
0x82001084-0x82001094), the minimum attack distance, and the punch cooldowns.

## Online: who runs what

### The host owns every simulant

`bot_tick` (sub_820C9150) starts with an ownership test (verified, code):

- 0x820C91B4 `sub_820C8E50(chr)`: online, the simulant must have its network object
  ready, or it is not ticked at all.
- 0x820C91E0-0x820C9220: on a joined PC (`sub_82283D90`, "this PC is a client")
  `r21` = 0.
- **0x820C9248**: owner -> 0x820C9254 (the brain, `bot_tick_unpaused` at
  0x820C926C); not owner -> **0x820C97DC** (the puppet path).

`sub_821CF2C0(chr)` = "this PC owns this chr" and `sub_821CF200(mp number)` = "this
chr is remote" (verified). The game asks them in `chr_damage`, `chr_die`, `chr_shoot`,
`bot_disarm`, `botinv_drop`, the pickup code and more: those only act on the owner.

Our existing `pd::chr::RunsSimulants` gives the same answer from C++.

### What the game syncs for a simulant

Simulants are network "players" 8-15 (8 + config slot), so they use the same
replicated-variable objects as human players (`sub_82288380(net, mp number)` finds
it). Each field has a sync accessor: the owner writes, the others read.

| What | Accessor | Fields | Notes |
|---|---|---|---|
| Position, velocity, facing | `sub_822901B0`, called from the chr tick (0x82111234) | +1284 pos, +1368 velocity, +1452/+1536 two angles as 16-bit, +1620 flags | verified: owner writes 0x822902B0-0x822903E4. For a chr only the first angle is set (theta); the second is 0 (guess: a player's vertical look) |
| Held weapon, gunfunc, firing, dual | `sub_822884A8` (bot_tick 0x820C97D4 owner / 0x820C97F0 puppet) | +2936 firing, +3020 dual, +3104 weapon (7 bits) + 0x80 secondary | verified |
| Cloak | `sub_82288618` (from sub_82108BD0) | +3272 bool | guess: next to `chr_uncloak_temporarily` |
| Hits | the player-hit message (`sub_822ABD68` send) | attacker/victim mp numbers, flag bits | verified in the custom-weapons work |
| Deaths, pickups, drops, disarm | messages naming the mp number (`sub_82288EE0` gets its id) | | guess from the callers |

**What a puppet does itself** (puppet path 0x820C97DC-0x820C99D0, verified):

- reads weapon/firing/dual and calls `botinv_switch_to_weapon` and `chr_set_hand_firing`
  every frame (that is the ~30 calls a second seen in `bots-switch`);
- `chr_shoot` runs on the puppet too, for the visuals; only the host deals damage;
- `loadedammo` is set to 999 (the puppet never reloads);
- **animation**: at 0x820C99E0-0x820C9A1C it sets `speedmultforwards` to 1 if the
  prop moved since the last frame (more than a small distance), else 0. So a puppet
  plays "run" or "stand", facing the synced angle. Nothing else of the body is synced:
  no animation number, no crouch height (guess: not in the field list), no movement
  direction.

### Who decides a hit on a simulant

Gunfire is decided on the shooter's PC (custom-weapons research). When a joined player
shoots a simulant, the hit test runs against **the puppet on that player's PC**, then
the hit is sent to the host. What a player sees is what they hit, even if the host's
simulant is a little elsewhere. When a simulant shoots, the host tests against its own
copies of the players.

### Our own sync channels

- **Host blob** (`netplay::SetHostBlob`/`LatestHostBlob`): up to 192 bytes per key,
  the joined PCs poll it twice a second. Used by the weapons mod, the handicaps, the
  Detonator explosion, Carom bounces, Chronos settings. Fine for state that changes
  every few seconds (a simulant's current "mood", which simulant has which personality);
  too slow for anything frame-exact.
- **Hit message flags** (+136..+139): ride along with a hit. Used by Chronos and the
  Swap Mine.

## How hard is it?

### What makes it easy

- **One place, host only.** Every decision is in `bot_tick_unpaused`, which only the
  host runs. A hook right after it (0x820C9270, still on the owner path) can read the
  aibot and change its task, target or movement, and the joined PCs follow without any
  new network code.
- **The task machinery is reusable.** To make a simulant go somewhere, set
  `aibot->gotopos/gotorooms` and `myaction = MA_AIBOTGOTOPOS` (or call
  `chr_go_to_room_pos`); to make it hold a spot, use the DEFEND task; to make it fight
  someone, set `attackingplayernum`. Pathfinding, doors, lifts and ladders come free.
- **We already call game functions from hooks** (`CallGuest` in main.cpp, Chronos's
  rewind calls `chr_move_to_pos`).
- **The data is there.** The aibot keeps, for every chr: distance, in sight, last seen
  time, room (`chrdistances`, `chrsinsight`, `chrslastseen60`, `chrrooms`), plus a
  path to the target (`waypoints`) and per-weapon kill statistics.

### What makes it hard

- **The AI is one 2600-instruction function** with many small branches. Changing a
  single rule deep inside means a midasm hook at the exact compare (as the custom
  weapons did); a whole new task is easier done as an override after it.
- **Body actions don't sync.** A new movement verb is fine (position syncs), but
  anything that needs a specific animation or height on the joined PCs needs our own
  sync plus a puppet-side hook, and the puppet path re-decides run/stand every frame.
- **Map knowledge is thin.** Simulants know waypoints and pads, not "cover", "high
  ground" or "danger". Ideas such as ambushes need us to find good spots ourselves
  (from pads, or from the custom maps' own data).
- **Testing feel.** Whether a behaviour is fun can only be judged by playing; scripts
  can check that it happens and that the joined PC sees it.

## Ideas

Rated for **effort** (S/M/L) and **online risk** (how much new sync it needs).

### A. Brain only (host decides, existing sync shows it): low risk

| Idea | What | Effort |
|---|---|---|
| **Fight on the move** | In distance mode OK, sidestep left/right at random intervals instead of standing still (`speedmultsideways = ±1`, check for a floor before stepping). The single biggest change to how simulants feel. | M (needs the strafe test) |
| **Lose track** | When the target leaves sight, go to where it was last seen and search there, instead of running to its real position (vanilla knows it through walls). Makes hiding, cloak and ambushes work. | S-M |
| **React to being shot** | Switch target to whoever hit it last if it can't see its current target (VengeSim generalised, short memory). | S |
| **Retreat when hurt** | Below a health threshold, BACKUP/flee and pick up a shield or better weapon before coming back. | S-M |
| **Situational weapons** | Score weapons against distance: shotgun up close, sniper/Farsight far away, explosives into groups; use secondaries more (proximity mines at chokepoints). Hooks in `botinv_score_weapon` (sub_820CB318). | M |
| **Adaptive difficulty** | Per target: a player far behind in score gets slower zeroing/longer shoot delay; a leader gets the harder settings. Fits the handicaps mod: mixed-skill friends stay competitive. Done by swapping the difficulty row the brain reads per target. | M |
| **Team tactics** | In team games: spread out, flank (different path seeds, `nav_set_seed`), focus the same enemy, regroup with a hurt teammate. | M-L |
| **New personalities** | e.g. *Sniper* (holds a spot with long-range weapons), *Hunter* (tracks one player across the map, using its last known position), *Bodyguard*, *Scavenger* (goes for disarm punches), *Trapper* (mines at chokepoints). Personality numbers 13+, with menu entries (the simulant type list needs research) or set by name in the toml (as handicaps by gamertag). | M each, plus menu work |

### B. Body actions (need a test, maybe our own sync): medium risk

| Idea | What | Effort |
|---|---|---|
| Strafing animation on puppets | If joined PCs show a strafing simulant running forwards (or moonwalking), sync a small "move direction" per simulant and fix the animation on the puppet path. | M |
| Crouch behind cover | Height is set from the task's crouch flags (N64 chr.c ~620). Likely not synced: a puppet would stand while the host's simulant crouches (but hits are judged on the shooter's PC, so it stays fair). | M-L |
| Taunts, emotes after a kill | Needs an animation sync (host blob: simulant, animation, start time) and starting it on the puppet. | L |

### C. New abilities (new effects, our own sync): higher risk

| Idea | What | Effort |
|---|---|---|
| Detonate Detonator bolts / remote mines | Already on the to-do list (custom-weapons.md). Host decides when; the explosion goes through the Detonator's existing blob sync. | M |
| Use the custom weapons cleverly | Carom bank shots around corners, Chronos rewind when low, Chameleon ambushes from cloak. Builds on the custom-weapons code. | M-L each |

## Ranking (most gain for the least effort, 2026-12-05)

1. React to being shot (S, high gain)
2. Fight on the move (M, very high gain)
3. ~~Adaptive difficulty~~ (M; dropped by the user)
4. Retreat when hurt (S-M, medium)
5. Lose track (S-M, medium)
6. Situational weapons (M, medium)
7. Strafe animation on puppets (M, only if the test shows it is needed)

New personalities and team tactics wait until these have been played.
The implementation happens on branch `simulant-behaviours`.

## Suggested order

1. **Test round** (2 copies, scripted, with `TEMP_SIMS` probe pipe commands): answer
   the open questions below.
2. **Framework** (`src/pd_sims.h`): a host-only tick right after `bot_tick_unpaused`
   with per-simulant state; settings in `perfect_dark.toml` (on/off per behaviour,
   tuning numbers), sent to joined PCs as a host blob only if they need them; `bots`
   pipe commands for tests.
3. **Behaviours**, one per step, in the order you choose: the low-risk ones (A) first,
   starting with "react to being shot" and "fight on the move".

## Open questions (need a test round)

1. **Strafing on the puppet.** With `speedmultsideways` forced on the host, how does the
   simulant look on the joined PC: a sidestep, a forward run sideways, or stand-and-slide?
   And on the host itself?
2. **Ledges.** Does a sidestepping simulant fall off edges (Spires, Skedar), and does
   the chr collision stop it at walls without getting stuck?
3. **Crouch.** Is a simulant's crouch height visible on the joined PC?
4. **Forced tasks.** Does setting `myaction`/`gotopos` from our hook drive the simulant
   reliably (no fighting with the main loop), and does the joined PC see it move?
5. **Sync quality.** How far behind is a puppet (position lag in units at running
   speed), and does a fast SpeedSim look smooth?
6. **Animations.** Does an animation started on the host (`chr_start_anim`-style) show
   on the joined PC at all? (Expected: no.)
7. **Simulant menu.** Where is the personality list (texts and count), so new
   personalities can be chosen in Game Setup > Simulants?

## Probe results (2026-12-05, scenario `sims-probe`, Felicity, host + 1 client + 1 simulant)

- **Sideways movement works.** `speedmultsideways` set at 0x820C9A2C (just before
  `bot_apply_movement`) moves the simulant sideways on the host, about 300 units/s at
  0.7. The chr collision stops it at walls.
- **The puppet follows.** On the joined PC the simulant moves sideways with its run
  animation (stills only: how it looks in motion is for the hands-on, which decides
  whether rank 7, a real strafe animation, is needed). Lag: none measurable. The
  client's position matched the host's track for the same moment within ~10 units.
- **Ledges.** The first ledge guard let a simulant walk off a ledge. Two causes:
  - `cd_find_ground_at_cyl_ct` gives the highest floor anywhere in the cylinder, so
    a test cylinder as wide as the simulant still touched the upper floor.
  - `chr_find_entered_rooms_at_pos` (sub_82108488) walks out from the rooms already
    in its list, so an empty (-1) list finds nothing.
  The fixed guard tests a thin (5 unit) cylinder just past the simulant's edge,
  starting from its own rooms, every 4 frames, and allows a 40 unit step down.
- **`bot_tick` runs twice a frame** for a simulant (same level frame, lvupdate60freal 1
  each, from the two branches in `props_tick` sub_821FAC50). The speeds are reset by
  each call, so ours are written every call. Our timers advance once per level frame.
- **Forced tasks.** GOTOPOS set by us sticks while the simulant is armed. An unarmed
  simulant's critical-pickup check replaces it with GETITEM. The game's go-to can
  stall short of the spot (no route): lose track gives up after a second without
  progress or after 8 s.
- **Hits.** `lastshooter` (chr+0xEC) is never set on XBLA. On the host, the host's own
  hits arrive through `chr_damage` (r3 victim, r7 attacker prop). A joined player's
  hits arrive through the player-hit message, sub_821274A0 (r3/r4 = attacker/victim
  mp numbers, simulants 8+). Both are hooked.
- **A held simulant** (probe `simprobe hold`): personality PeaceSim + our idle task
  (MA 45, unused by the game) keeps it standing without a target.

## What was built (branch `simulant-behaviours`, 2026-12-06)

The behaviours are in `src/pd_sims.h` and `main.cpp` (PdSimsBotsTick, PdSimsMove,
PdSimsScoreWeapon). They run on the host only, and each one has its own setting:

| Setting | Behaviour |
|---|---|
| `pd_sims_retaliate` | Turns on whoever shot it, if that player is closer than its target or the target is out of sight. |
| `pd_sims_sidestep` (`_min_difficulty`, `_speed`) | Sidesteps while it stands and shoots. A ledge guard checks for walls and drops on that side. |
| `pd_sims_retreat` (`_health`, `_seconds`) | Runs away for a while when it's low on health and its target is in sight. |
| `pd_sims_lose_track` (`_search_seconds`) | Once its target is out of sight, goes to where it last saw the target and searches there, instead of chasing the target's real position. |
| `pd_sims_weapons` | Scores its weapons by range: shotguns close up, sniper rifles far away. |
| `pd_sims_log` | Logs each decision (`[sims]` lines). |

**Stuck on big rooms (Spires).** A room's waypoint count is a u8 (struct room +0x09),
and Spires' atria have 283–433 waypoints. With the count wrapped, `waypoint_find_closest_to_pos`
missed most of a room's waypoints and sent simulants under ramps and roofs.
`src/pd_waypoints.h` keeps a u16 count of its own and swaps it in wherever the game reads
the u8. The map generator (`tools/maps/pdmap/waypoints.py`) also had two faults:
- It made links from the ground up onto the side of a ramp. A step up is now refused, and
  a step down becomes a one-way link.
- It placed points under low ramps. It now checks headroom.

The debug code (`simprobe`, the stuck detector) and the dev scenarios are in
`tools/debug-bank/simulant-behaviours.cpp` and `simulant-behaviours-scenarios/`. The
hands-on scenarios are `sims-handson` (Felicity) and `spires-sims-handson`.

## Addresses

| Address | What |
|---|---|
| 0x820C9150 | `bot_tick` (verified) |
| 0x820C9248 | owner / puppet branch (verified) |
| 0x820C926C / 0x820C9270 | call of `bot_tick_unpaused` / its return (verified) |
| 0x820C97DC | puppet path (verified) |
| 0x820C99E0 | puppet run/stand from movement (verified) |
| 0x820C9A2C | just before the `bot_apply_movement` call, both paths: our movement hook (verified) |
| 0x821FAC50 | `props_tick`: calls `bot_tick` from two branches (verified) |
| 0x82122948 | `chr_can_jump_in_direction(chr, side, f1 dist)` (verified) |
| 0x82108488 | `chr_find_entered_rooms_at_pos(chr or 0, pos, rooms in/out)` (verified) |
| 0x820E7CE8 | `cd_find_ground_at_cyl_ct(pos, f1 radius, rooms, 0, 0)`, f1 = ground, -100000 none (verified) |
| 0x82122AA8 | `chr_go_to_room_pos(chr, pos, rooms, 2 = run)` (verified) |
| 0x82126DB8 | `chr_run_from_pos(chr, flags, f1 dist, r6 pos)` (verified) |
| 0x82120608 | `chr_stand` (verified) |
| 0x820C3FD0 | `bot_set_target(chr, propnum)` (verified) |
| 0x8211DB50 | `chr_compare_teams(chr1, chr2, 2 = enemies)` (verified) |
| 0x820C6268 | `bot_tick_unpaused` (verified) |
| 0x820C3A08 | `bot_calculate_max_speed` (verified) |
| 0x820C4538 / 0x820C45D8 | `bot_passes_peace_check` / `bot_passes_coward_check` (guess) |
| 0x820C46C0 | `bot_choose_general_target` (guess) |
| 0x820CA5E8 | `botcmd_tick_dist_mode` (guess) |
| 0x820CB318 / 0x820CC318 | `botinv_score_weapon` / `botinv_tick` (verified, custom-weapons) |
| 0x825C07B8 | `g_BotDifficulties`, 6 x 32 bytes (verified) |
| 0x826414F8 | simulant configs, 116 bytes; +111 personality, +112 difficulty (verified) |
| 0x822901B0 | chr movement sync (verified) |
| 0x822884A8 | simulant weapon/firing sync (verified) |
| 0x82288618 | cloak sync (guess) |
| 0x82288380 | network object of an mp number (verified) |
| 0x821CF2C0 / 0x821CF200 | "this PC owns the chr" / "mp number is remote" (verified) |
| 0x82283D90 | "this PC is a client" (guess) |
| 0x821EF0F8 | `waypoint_find_closest_to_pos(pos, rooms)`; reads the room count at 0x821EF1EC and 0x821EF478 (verified) |
| 0x821F06A0 | `setup_load_waypoints`; counts at 0x821F08C0..C8, r30 = room (verified) |
| 0x820CDAB0 | botroom's defend-pad search; reads the room count at 0x820CDBDC (verified) |
