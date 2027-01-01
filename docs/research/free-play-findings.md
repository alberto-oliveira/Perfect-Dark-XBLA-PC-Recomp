# Free play: what it found

Bugs found by the autopilot's sessions (docs/plans/free-play.md, tools/freeplay/). All seven, and an
eighth found on the way, were fixed on 2026-12-27, on branch `free-play-fixes`, one commit each; the last line of each
says how. How sure each one was:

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
- **Fixed:** the block is now the mod's own memory, not the game's stack. `drone-replace` runs to its end on all 3 PCs.

## 2. Chronos: the haste is carried into the next match (explained)

- **What happens:** a shooter with stolen time left when a match ends starts the next match sped up, for up to
  10 seconds seen (in two sessions: 20261227-014248, match 4, and 20261227-030558, chain-02, match 2).
- **Why:** `PdSlowTick` clears the slow when no match runs, but not `g_haste60` (nor `g_shield_due`).
- **Fixed:** both are cleared when no match runs.

## 3. Phantom: a simulant's orb that only one PC sees (explained)

- **What happens:** a PC shows a spirit hanging in the arena for the rest of the match, which nobody else has.
- **Why:** only one of every 5 orbs of a simulant is kept, and each PC counts them for itself (`g_bot_orbs`).
  `PdPhantomFrame` calls `Reset()` at the end of a match only if an orb or a ghost is still there, so a PC where
  nothing was left keeps its old count into the next match, and then keeps other orbs than the rest.
  Someone who joins in the middle would start out of step too.
- **Fixed:** everything of the Phantom is reset once as a match ends, whatever was left.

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
- **Why it was thrown twice (found while fixing):** the game sends a message again every 0.3-0.5 s until its receipt
  comes, and a PC that gets it twice handles it twice. With 15% simulated loss, 14-17% of our own messages came twice.
  So any thrown weapon could double.
- **Fixed:** each PC drops its copy of an orb that flew farther than any arena is wide, or lay still for 3 s. A throw that
  arrives again (same thrower, weapon and sync id) is skipped (`pd_throws.h`), for every thrown weapon.
- **Still open:** the game's other messages, such as hits, probably repeat in the same way. Not looked into.

## 5. Swap Mine: a simulant teleports under the level and falls for ever (explained in part)

- **What happens:** on G5 Building a simulant's teleport put it at y -40, under the floor. It fell to -99900 and
  stayed there for the rest of the match on all three PCs: out of the game, and impossible to kill.
  Session 20261227-015611, chain-02, match 1, 02:04:56.
- **Why (corrected while fixing):** the mine was on a wall, and the landing spot was right, on the floor. But
  `chr_move_to_pos` looks for the floor only in the rooms it is given, and it got the mine's room, which has none there.
  Moving a simulant to that spot with that room makes it fall every time.
- **Players:** the same code moves them; they have the give-up key (K), and the guard afterwards.
- **Fixed:** `PdSwapMoveBot` passes a room that has a floor under the spot; with none, the simulant stays and the mine
  blows up. The Chronos' rewind of a simulant does the same.

## 6. Area 51: simulants get stuck (seen)

- **What happens:** two of three simulants pushed against one spot for over a minute, to the end of the match:
  at (1240, -946, -8400), from about 50 s in, and at (2185, -355, -11785), from about 25 s in. The third one kept
  to one room. Session 20261227-015611, chain-02, match 3.
- **Again:** another session (20261227-023552, match 4) had a simulant stuck at (1231, -1343, -8420), the first
  spot's x and z on a lower floor. So the spot is worth a visit.
- **Why (found while fixing):** both spots are where the waypoints say "wait for the lift", for lifts 1 and 5. Those are
  not in this mission (Infiltration): they belong to the other Area 51 missions, which share its waypoints. And lifts 2, 3
  and 4 have points on three floors, but stop at only two here: one simulant waited 65 s for lift 3 on the bottom floor.
- **Fixed:** the ways through lifts, or lift stops, that a stage doesn't have are cut as it loads (`CutMissingLifts`,
  `pd_stages.h`). The rest of the net stays in one piece, but for 15 points on the surface, which only lift 4's missing
  stop led to (nobody was ever there in any recording).

## 7. The renderer's memory grows with every match, a lot on Area 51 (explained)

- **What happens:** a copy starts at 1.23 GB and is at 1.4-1.6 GB after six matches. Two matches in a row on
  Area 51 with one simulant took the host from 1.3 to 2.3 GB (session 20261227-022703, matches 3 and 4), and it
  never goes down again. That is video memory: a friend's 4 GB card could run out in a long evening.
- **Why:** the vertex pool (`pool_alloc_impl` in `pd_native_gpu.cpp`, "PDNATIVE pools" in the log) keeps freed blocks
  in one list per size, and never joins or splits them. After the second Area 51 match it had 32 chunks of 32 MB, with
  1012 MB of them free. New geometry of another size still asked for new chunks.
- **Possible fixes:** give the chunks back when a match ends (nothing is in use then), or take a larger free block
  before making a chunk. Note that this is the port's own renderer, not one of the mods.
- **Fixed:** free pieces are joined, fit any size, and an empty chunk goes back to the graphics card. In five Area 51 matches in a
  row the host went up to 14 chunks (1.7 GB in all) in a busy moment and came back to 2 (1.31 GB).

## 8. A busy frame writes past its drawing buffers and crashes the game (explained)

Found while the fixes for the first seven were tested.

- **What happens:** the host and a client crashed at the same moment on Area 51 with 4 simulants, in 2 chains of 5
  (session 20261227-103333, match 2, 10:36:46; guest `lr 821A89F8`).
- **Not new:** the same crash is in a log of 2026-12-16 and in one of the Hydra's tests.
- **Why:** the game collects a frame's corners and its drawing commands in buffers of 160 KB each (with three players)
  and never checks whether they are full. The rest goes over the memory behind them, such as the message list on the
  screen. On Area 51 with 4 simulants a frame reached 541 KB, 464 KB of it before the first weapon effect, so
  leaving out weapon effects when it is full (`DrawRoomFor`, from the Hydra) is not enough.
- **Fixed:** the buffers are 1 MB each (`PdDrawingBuffers`), 4 MB of the stage's memory, which still had at least
  12 MB free in every match measured. After it, 5 matches there in a row, and 2 with 8 simulants on Area 51 and on
  Villa, played without a crash.

## Second round: the Hydra and the stress matches (2026-12-27, branch `free-play-hydra`)

Nothing crashed. Bugs 9, 10 and most of 12 were then fixed on branch `bolt-mine-fixes`; the last line of each says how.

**The Hydra's session:** 15 matches with 0 to 8 simulants (seed 41: 10; seed 42: 5 with 60 ms and 3% loss). It was held for
about 1060 s, hit 86 times, killed 8 times and met all 15 other custom weapons. All three PCs counted the same marks (9, 9
and 8 with lag). Not covered: team games, which the autopilot can't set up, and a simulant's shot at a raised Warden barrier.

**The stress matches** (`run.py --stress --seconds 300 --seed 7`, session 20261227-174749): one 5-minute match for each
weapon on Felicity, 3 players and 8 simulants, all 16 pickups that weapon. The Stalker and the Longshot were left out, as
they are close to normal guns. The CMP150 is the match to compare with. Three copies share one PC here, so a frame rate
under 60 means "heavier than the others", not what a player would see.

| Weapon | Median fps, worst PC | Slowest 5% under | Fullest drawing buffer (of 1 MB) | Fewest free props | Memory at most |
|---|---|---|---|---|---|
| CMP150 (to compare) | 60 | 60 | 74 KB | 147 | 1.24 GB |
| Demolition Bow | 60 | 60 | 121 KB | 113 | 1.24 GB |
| Pulsar DD-4E | 60 | 45 | 486 KB | 171 | 1.64 GB |
| Scorpion | 60 | 60 | 375 KB | 170 | 1.38 GB |
| Arclight MKII | 59 | 47 | 702 KB | 172 | 1.78 GB |
| Hydra | 60 | 60 | 63 KB | 171 | 1.24 GB |
| PSG | 60 | 60 | 327 KB | 153 | 1.32 GB |
| Shredder | 60 | 60 | 101 KB | 172 | 1.31 GB |
| Drone | 60 | 60 | 62 KB | 178 | 1.24 GB |
| Swap Mine | 60 | 60 | 93 KB | 159 | 1.24 GB |
| Gemini | 45 | 34 | 385 KB | 192 | 1.25 GB |
| Phantom | 60 | 60 | 508 KB | 173 | 1.50 GB |
| Charge Dart Rifle | 60 | 60 | 247 KB | 171 | 1.31 GB |
| Warden | 60 | 60 | 248 KB | 161 | 1.37 GB |
| Chronos | 60 | 60 | 63 KB | 166 | 1.24 GB |

- The memory rises in the first minute or two and then stays level: not a leak.
- Six of these weapons filled more than 320 KB of a drawing buffer (the Arclight 702 KB). The game's own buffers had 160 KB,
  so bug 8's fix is needed here too.
- The Drone was tested least: simulants never use it, and a player has one at a time, so at most 3 were out.

### 9. Demolition Bow: a simulant's bolts are plain crossbow bolts on the host (explained)

- **What happens:** with 8 simulants the clients knew 65-70 Demolition Bow bolts, the host 5-25: only the players'.
- **Why:** a bolt is marked as the Demolition Bow's by the weapon that the fire path remembered (`g_firing_weapon`). The
  player's own shot and the replay of somebody else's do so. Simulants shoot on the host through a third one, `chr_shoot`
  (`8212EEF0`, the bolt made near `8212F658`), which doesn't.
- **What it changes:** on the host, which decides a simulant's hits, its bolts miss the bow's own hit damage, can make dizzy
  as the plain crossbow does, and have no glow. The clients show the glow.
- **Beside it:** simulants never detonate their bolts (already in TODO.md), so they pile up to about 70.
- **Fixed:** `chr_shoot` has the same two hooks as the players' fire paths. The host now counts the simulants' bolts
  too: 32, 27 and 13 against the clients' 28, 27 and 12 early in three matches. Later the counts level off, at about 48 and
  68: the game reuses the oldest objects by then, and our list doesn't notice, so those numbers aren't bolts in the arena.

### 10. Swap Mine: a mine that is gone on one PC stays on the others (seen)

- **What happens:** a simulant's mine that goes within about a second of its throw stays on the clients. Counted on both
  clients, 35 of 126 such mines stayed; of the 954 that lived longer, 1. By the end a client showed up to 8 mines for a simulant that may have 3.
- **Players' mines too, but rarely:** none in the stress match, one in the session with the reworked weapons
  (20261227-192323, chain-01, match 3, 19:27:54, no lag). The owner's PC dropped the mine 5 s after the throw, and the
  other two kept it to the end of the match.
- **Why, probably:** on the PC that runs the thrower these mines vanish without a blast in the log, so nothing tells the others. What removes
  them isn't known. Whether a left-over mine can do anything, or is only a picture, wasn't tested.

- **Fixed:** the thrower's PC (the host, for simulants) names every mine of theirs that is gone, and the others delete their
  copy a second later (`pd_swap.h`, "Mines that are gone"). In a minute with 8 simulants and 5% loss each client deleted
  about 10. A copy that is lost while the thrower's mine is still there is not made again.

### 11. Gemini: many bonds at once cost frame rate (fixed)

- **What happens:** the median fell from 60 with one bond out to 49 with two and 39 with three (three copies on one PC).
- **Why, probably:** the cord between the two. It is up to 160 short beams, each drawn by its own call of the game's
  `beam_render`, up to 480 in a picture (`PdGeminiRender`). The drawing data stops growing at three bonds (169, 239, 281,
  281 KB for one to four), and so does the slowdown (60, 49, 39, 37 fps). 
- **Proven (2026-12-28):** a stress match that hid the cord every other 15 s: 39 fps with it and three bonds out, 60 without.
- **Fixed:** a mark over each head instead of the cord, and everything Gemini draws goes in batches (`docs/plans/gemini-rework.md`).

### 12. Demolition Bow: bolts that differ between the PCs with lag (fixed)

- **What happens:** with 3% loss the host once made a second bolt 0.5 s after the first, which no client had.
- **Why, probably:** the shot's message came twice and was handled twice, as with bug 4. The filter in `pd_throws.h` covers
  throws, not shots.
- **Another kind:** without simulants, a bolt of Zqclient2's went on the other two PCs after 1.5 s and stayed on its own for
  the rest of the match (20261227-193500, match 1, 19:36:31). The two later matches had differences of one bolt too. Cause unknown.
- **Fixed, the first kind:** a shot that makes a projectile and comes again with the same shooter, weapon, place and directions,
  0.3 to 2.2 s later, is skipped (`pd_throws.h`). With 5% loss, 55 of 1061 such messages came twice, all of them 0.46 to 0.54 s
  later. This holds for rockets and grenades too.
- **Fixed, the second kind** (2026-12-28): the owner's PC tells the others how many bolts it has left, and the ones too many go
  (`pd_crossbow.h`, "What the owner tells the other PCs"). The same message ends a larger bug a hands-on found: set off with the
  shortcut (E+R, pad A+X), the bolts stayed on every other PC, because the game replays only the trigger's Detonate there.

### 13. A joined PC crashes on an object that is gone (explained in part)

- **What happens:** a client crashed 6 s into a match with 5% loss (20261227-195839, chain-02, 20:01:53), the only time in
  any log. It read a null pointer in `82293DF0`, which keeps objects in step between the PCs every frame.
- **Why:** it finds an object's prop by its network id, but the prop can have no object any more. The function's first loop checks
  for that, the one at `82294780` doesn't. Which object it was isn't known.
- **Fixed:** the missing check (`PdHookSyncNoObject`), which skips it as the first loop does. Four more matches with 5% loss
  ran without a crash, but the check never fired in them (it logs `a prop to sync has no object`), so it is not proven yet.

### 14. Swap Mine: a simulant falls under the level after a teleport, again (seen)

- **What happens:** as bug 5, on Felicity: teleported to (1840, -763, 393), it was at y -99895 a moment later and walked on down
  there until the match ended (20261227-195030, chain-01, 19:52:27). The only time in all sessions since bug 5 was fixed.
- **Change:** for half a second after a move, a simulant that is far under the level is put back where it was
  (`PdSwapFallenTick`). It has not met the case yet.
- **Seen again**, and the net missed it (Grid, 20261231-213648, chain-01, match 4, 21:43:57): #10, who had a mine out, came back to life high up, at
  (1813, 2729, -5485), fell past the level at 1409 a second after that, and on for ever. The net had probably stopped watching by then. Whether a mine moved it wasn't looked at.

### 15. A player's height runs away (fixed 2026-12-30)

- **What happens:** the height at which a PC has a player grows about threefold every frame, until it isn't a number any more. Nobody
  can see or hit them there, and on their own PC they fall and die over and over.
- **Seen three times on 2026-12-30**, in two sessions, and in none of the 74 chains recorded before:
  - 20261230-213831, chain-01, match 2 (Complex, 60 fps), 21:44:04: the host has Zqclient at 228, 2519, 2 x 10^11... while they walk, for 99 s.
    Client 2 had the same for 4 s.
  - 20261230-213301, chain-01 (Felicity, 9 fps), 21:36:45: Zqclient on their own PC, from the frame in which they died, for 83 s and through
    several lives. Client 2 had it for themselves for 1 s.
- **Why:** a glitch of the original game, not of a weapon. A player's height includes that of a head animation. When a new one starts in
  the middle between two keyframes, the game works out the height at the keyframe before by dividing by what is left to the next one.
  Close to the next one the result is anything, a later frame can land on it, and the next start goes on from there. One minute on
  Complex gave -1105 to 5079, when normal is 98 to 109. On a player's own PC an earlier fix (the sinking view) hid it until they died;
  other PCs' copies of them had no protection.
- **Fixed:** `SaneHeadStart` in `src/pd_game_fixes.h` keeps that height near the next keyframe's, for every player on every PC.
- `analyze.py` skipped such lines without a word; it now reports them as `height runs away`.

### 16. Phantom: the last match's ghost shows for a second (seen)

- Whoever is the ghost when a match ends is shown as the ghost on the other PCs during the first second of the next one. Seen in both
  cases where it could happen (20261230-201143, match 3; 20261230-201718, match 2).

### 17. Swap Mine: a simulant's mine is missing on a joined PC (seen)

- 20261230-201143, match 1, G5 Building, no lag: 2 mines on two PCs, 1 on client 2, for 70 s. The limit removed one there that the others kept.

### Not counted as bugs

- Simulants stood still for a while at two spots on Felicity, in several matches: (-712, -382, -326) and (-394, -660, 448).
- The Chronos' haste lasted up to 63 s. Its limit is 30 s of stolen time, and in that match everybody kept stealing more.

**The weapons of the last-looks branch:** `drone-replace` with its three Drones ran to its end on all 3 PCs. Then 9 matches with
only the Drone, Swap Mine, Demolition Bow and Longshot (seed 51: 6 matches, two of them with 8 simulants; seed 52: 3 with
60 ms and 3% loss). No crash, median 60 fps, and every function of the four was used. The only differences between the PCs that
lasted are in 9, 10 and 12. This says nothing about how the new models look.

## Not bugs, but worth knowing

- **Warehouse:** the autopilot can't get from (566, 550, 1330) up to (195, 640, 951). It gives up and goes elsewhere.
