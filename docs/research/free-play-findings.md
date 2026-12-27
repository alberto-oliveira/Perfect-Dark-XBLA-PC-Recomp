# Free play: what it found

Bugs found by the autopilot's sessions (docs/plans/free-play.md, tools/freeplay/). They are reported here,
not fixed: each fix gets its own branch. How sure each one is:

- **Reproduced**: a scenario shows it every time.
- **Explained**: seen in a recording, and the code shows why.
- **Seen**: seen in a recording, the cause is a guess.

## 1. Replacing your own Drone crashes the other PCs (reproduced)

- **What happens:** a player who already has a Drone out deploys another. The old one blows up, and the
  joined PCs crash at once (reading a null pointer, guest `lr 82154918`), the thrower's PC too if it is a
  client. The host stayed up both times.
- **Reproduce:** scenario `drone-replace` (3 copies, `-Vars stage=0x42 -ExtraArgs pd_file_override`).
  Crashed 1 of 1 there, and the only time it came up in free play (session 20261227-014248, match 5).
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
  10 seconds seen.
- **Why:** `PdSlowTick` clears the slow when no match runs, but not `g_haste60` (nor `g_shield_due`).

## 3. Phantom: a simulant's orb that only one PC sees (explained)

- **What happens:** a PC shows a spirit hanging in the arena for the rest of the match, which nobody else has.
- **Why:** only one of every 5 orbs of a simulant is kept, and each PC counts them for itself (`g_bot_orbs`).
  `PdPhantomFrame` calls `Reset()` at the end of a match only if an orb or a ghost is still there, so a PC where
  nothing was left keeps its old count into the next match, and then keeps other orbs than the rest.
  Someone who joins in the middle would start out of step too.

## 4. Phantom: an orb that flies out of the arena never ends (seen)

- **What happens:** one of Zqclient's orbs on G5 Building was still there 27 seconds later, on all three PCs,
  until the match ended.
- **Why, probably:** an orb flies straight, ends only when it hits something, and has no time limit.
  Harmless apart from the slot it holds.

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
