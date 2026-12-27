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
- **Checked:** with the scratch 0x4000 below, the same scenario ran without a crash (1 run). A proper fix would use
  memory that is not the game's stack at all.
- **Worth a look at the same time:** other places that hand scratch below the stack to a long call.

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
