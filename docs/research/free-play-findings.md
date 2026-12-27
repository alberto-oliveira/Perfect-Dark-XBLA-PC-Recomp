# Free play: what it found

Bugs found by the autopilot's sessions (docs/plans/free-play.md, tools/freeplay/). They are reported here,
not fixed: each fix gets its own branch. How sure each one is:

- **Reproduced**: a scenario shows it every time.
- **Explained**: seen in a recording, and the code shows why.
- **Seen**: seen in a recording, the cause is a guess.

**The sessions so far (2026-12-27):** 71 matches on all 22 arenas, with 0 to 8 simulants, ended by the host, the time limit,
the score limit or with a client leaving and joining again; one chain of 16 matches without a restart; 10 matches with
simulated lag (60 ms, 15 ms jitter, 1% loss). The one crash is number 1. After it, a trial change for it was
in place so the sessions could go on (it is not in the code).

All 105 pairs of custom weapons met (both in use near each other for 2 seconds or more), and every weapon used both
functions and hit somebody. Thinnest: the Stalker's shots (4 hits from 66) and the Phantom's (8 from 118).

What it can't tell: how things feel, sound or look, and what happens between PCs with real connections.

## 1. Replacing your own Drone crashes the other PCs (reproduced)

- **What happens:** a player who already has a Drone out deploys another. The old one blows up, and the
  joined PCs crash at once (reading a null pointer, guest `lr 82154918`), the thrower's PC too if it is a
  client. The host stayed up every time.
- **Reproduce:** scenario `drone-replace` (3 copies, `-Vars stage=0x42 -ExtraArgs pd_file_override`).
  Crashed 2 of 2 there, and the only time it came up in free play (session 20261227-014248, match 5).
- **Why:** `PdDroneReplaceBlast` (main.cpp) puts the blast's position and room list in scratch memory 0x800
  below the game's stack. `explosion_create` (`821476E8`) reads the room list once more at its very end, for
  the message to the other PCs (`822ABB20`), after a dozen deeper calls have used that stack. By then the
  list holds zeros, and room 0 has no graphics data.
- **Checked:** with the scratch 0x4000 below, the same scenario ran without a crash (1 run), and so did every free
  play match after that. A proper fix would use
  memory that is not the game's stack at all.
- **Only the Drone:** the other explosions of our weapons (Swap Mine, Phantom, Scorpion, Pulsar) move the stack
  pointer below their scratch before the call, so they are safe. Here the game makes the call and ours is a hook.

## 2. Chronos: the haste is carried into the next match (explained)

- **What happens:** a shooter with stolen time left when a match ends starts the next match sped up, for up to
  10 seconds seen (in two sessions: 20261227-014248, match 4, and 20261227-030558, chain-02, match 2).
- **Why:** `PdSlowTick` clears the slow when no match runs, but not `g_haste60` (nor `g_shield_due`).

## 3. Phantom: a simulant's orb that only one PC sees (explained)

- **What happens:** a PC shows a spirit hanging in the arena for the rest of the match, which nobody else has.
- **Why:** only one of every 5 orbs of a simulant is kept, and each PC counts them for itself (`g_bot_orbs`).
  `PdPhantomFrame` calls `Reset()` at the end of a match only if an orb or a ghost is still there, so a PC where
  nothing was left keeps its old count into the next match, and then keeps other orbs than the rest.
  Someone who joins in the middle would start out of step too.

## 4. Phantom: an orb that flies out of the arena, and one thrown twice (seen)

- **What happens:** one of Zqclient's orbs on G5 Building was still there 27 seconds later, on all three PCs,
  until the match ended.
- **Again** on Carrington Institute (20261227-030334): the thrower's PC dropped it after 8 s, the others after 9 s and
  40 s, each by itself. Nothing announced its end.
- **Why, probably:** an orb flies straight, ends only when it hits something, and has no time limit.
  Harmless apart from the slot it holds.
- **Thrown twice, with simulated lag** (20261227-030558, chain-01, match 5, 03:13:04): the host made two orbs of one
  throw of Zqclient2, 0.5 s apart, at exactly the same place. The thrower only has one, so nobody ended the other
  and it hung there for 39 s, on the host only. Whether other thrown weapons can double like this isn't known.

## 5. Swap Mine: a simulant teleports under the level and falls for ever (explained in part)

- **What happens:** on G5 Building a simulant's teleport put it at y -40, under the floor. It fell to -99900 and
  stayed there for the rest of the match on all three PCs: out of the game, and impossible to kill.
  Session 20261227-015611, chain-02, match 1, 02:04:56.
- **Why:** its mine was stuck to another simulant. `PdSwapLandingFor` looks for the floor under that one, and
  when it finds none it takes the mine's height minus 160 as the feet. `PdSwapFindSpot` accepts a spot
  without a floor on purpose (mid-air landings), so one under the level passes too. Why no floor was
  found there isn't known.
- **Players:** the same code moves them; they have the give-up key (K), and the guard afterwards.

## 6. Area 51: simulants get stuck (seen)

- **What happens:** two of three simulants pushed against one spot for over a minute, to the end of the match:
  at (1240, -946, -8400), from about 50 s in, and at (2185, -355, -11785), from about 25 s in. The third one kept
  to one room. Session 20261227-015611, chain-02, match 3.
- **Again:** another session (20261227-023552, match 4) had a simulant stuck at (1231, -1343, -8420), the first
  spot's x and z on a lower floor. So the spot is worth a visit.
- **Why:** not looked into. Doors, or a waypoint link they can't walk, are the likely ones: the arena is built from the
  solo mission. The autopilots, on the same waypoints but pressing Use at doors, weren't stuck.

## 7. The renderer's memory grows with every match, a lot on Area 51 (explained)

- **What happens:** a copy starts at 1.23 GB and is at 1.4-1.6 GB after six matches. Two matches in a row on
  Area 51 with one simulant took the host from 1.3 to 2.3 GB (session 20261227-022703, matches 3 and 4), and it
  never goes down again. That is video memory: a friend's 4 GB card could run out in a long evening.
- **Why:** the vertex pool (`pool_alloc_impl` in `pd_native_gpu.cpp`, "PDNATIVE pools" in the log) keeps freed blocks
  in one list per size, and never joins or splits them. After the second Area 51 match it had 32 chunks of 32 MB, with
  1012 MB of them free. New geometry of another size still asked for new chunks.
- **Possible fixes:** give the chunks back when a match ends (nothing is in use then), or take a larger free block
  before making a chunk. Note that this is the port's own renderer, not one of the mods.

## Not bugs, but worth knowing

- **Warehouse:** the autopilot can't get from (566, 550, 1330) up to (195, 640, 951). It gives up and goes elsewhere.
