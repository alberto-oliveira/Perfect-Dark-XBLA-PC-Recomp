# The Cuckoo: plan

Branch `claude-weapon` from `dev` (65befac), main clone `F:\Workspace\git\pd`, test clients
`F:\Workspace\pd-clients\pd-client`, `pd-client-2`. Designed by Claude alone (the user asked for
a weapon with no input from them, tested by them only at the end).

## The idea

The **Cuckoo** is an egg launcher. A cuckoo lays its egg in someone else's nest, and that bird is
then stuck raising it. Here the egg is a clock bomb.

- **Hit someone with an egg ("cuckooed"):** their weapons are gone. They are holding a ticking
  **Cuckoo Clock** (a forced weapon they can't switch away from), they run faster (combat boost),
  and they have 12 s before it strikes.
- **Pass it on:** the only thing the Clock can do is punch. A punch that lands passes the clock to
  the player it hits, who gets a fresh 7 s and the boost. The passer is free and gets their
  weapons back. You can't hand it straight back to whoever just handed it to you, but the first
  victim *can* pass it back to the player who shot the egg (revenge).
- **When it strikes:** a large explosion where the carrier is. The carrier and anyone near them
  are hit, and the kills go to whoever handed the clock over (the egg's shooter for the first
  carrier). A carrier killed early (shot by anyone) blows up on the spot, with the same credit.
- **Everyone else** sees who carries a clock: the carrier holds it in hand, and a brass dial
  marker floats over them. The carrier has a walnut and brass countdown box on screen.

**Why not just kill?** One egg takes the victim's guns away at once (a sniper or a Chronos
player is neutralised mid-fight), turns them into a missile aimed at everyone *else*, and usually
ends in several kills credited to you. In a crowd it's chaos: the carrier dives into the group,
everyone scatters, someone gets punched and the clock moves on. Shooting a carrier who is next to
your enemies is a play in itself. In a 1v1 it becomes a chase: the victim, boosted, must catch
you before the clock strikes; if they do, you're stuck with it and can't pass it back.

### Functions
- **Primary "Egg":** an aimed sticky egg (the throw path, made fast and aimed at the crosshair).
  On a player it cuckoos them. On a surface it sits as a **nest** for 20 s: the first player who
  comes close is cuckooed (by the egg's owner). At most 3 nests per player; a 4th removes the oldest.
- **Secondary "Brood":** a lobbed egg that bounces, then hatches after 1.5 s. Every player in its
  radius with a clear line to it is cuckooed, the shooter too (risk). It costs 2 eggs.

### Name and look (built: tools/models/make_cuckoo.py)
- Launcher: **Cuckoo**, built on the Devastator (weapon 0x17): walnut wood with a grain and brass,
  its grenade rounds cream eggs, a clock face on each side, a low gable roof on top with the
  bird on its ridge, and two pine-cone weights hanging on chains under the front.
- Egg: a cream egg with brown speckles, in place of the remote mine look the thrown eggs had.
- **Cuckoo Clock** (the carried item, from the Combat Knife): the blade is taken off and a small
  cuckoo-clock house with a dial on each of its four sides stands on the handle.

## How it works online (as built)

- **Eggs** are thrown-weapon objects (copies of the remote mine's throw), made on every PC at the
  same object and sync id; they land on the same spot. obj+95 says which throw made it (0 Egg,
  1 Brood).
- **Each PC decides for its own player** (and the host for the simulants): "an egg is stuck in
  me", "a nest is near me", "a Brood that hatched sees me". The PC that uses an egg up pops it
  everywhere with an explosion message (blast type 15, carrying the egg's sync id); a Brood
  hatches on every PC from its own copy, which then deletes it.
- **The pass** is a real punch (the Clock's slash, 0.02 damage): the game runs chr_damage on both
  the puncher's and the victim's PCs (gset weapon = the Clock), so the puncher's PC says "I'm
  free" and the victim's PC says "I have it". The pass-back rule is checked on both PCs from facts
  both have (who gave it to whom, and how).
- **The strike** is an explosion owned by the carrier's own PC: the game applies an explosion's
  damage to players only on the PC whose player owns it, so the carrier's PC makes it and, for
  1.5 s, relabels the player-hit messages it sends (attacker = itself) as coming from the giver
  (hook at 0x8212A598). The carrier dies by chr_damage_by_dizziness with the giver as the shooter,
  so the kill is the giver's.
- **Simulants** (the host's): a cuckooed simulant is given the Clock, locked to it
  (botinv_tick hook), runs at someone and punches. Its eggs break on impact instead of sticking,
  so a simulant's egg that breaks within 70 units of a body cuckoos that body.
- The Clock never drops as a pickup (death drop hook at 0x82221C94); a loose one is deleted.

## Ids (as built)
- Launcher: weapon 0x43 (the Research Tape, solo only), MP table index 53; name text 0x4CDC
  (the AutoSurgeon's). Clock: weapon 0x45 (a keycard, solo only), index 54, not offered in the
  slots; name text 0x4CDD (the Skedar Bomb's). Function texts: 0x4C8E "Egg", 0x4C8F "Brood",
  0x4C90 "Pass It On". Function bits: weapons 42 and 43.
- Model files 0x28F-0x298, texture slots 0xD13-0xD17, borrowed model numbers 0x1A4 (launcher),
  0x1A6 (egg), 0x1A2 (Clock): solo-only objects of a gun's scale, in no weapon's third-person
  table entry and no MP pickup (0x197/0x198 looked free but are third-person models).
- Host blob "CUCK" (13 values), cvars `pd_cuckoo_*`, debug tag `TEMP_CUCKOO`, debug-bank file
  `tools/debug-bank/cuckoo.cpp`.

## Steps (each committed once its scripted test passes; all done up to the hands-on, 2026-12-16)
0. Branch, this plan, CLAUDE.md section, memory.
1. Static research: free ids; the throw from a Devastator look (fire animation, muzzle), throw
   speed/aim (CALCULATETRAJECTORY), the replay of a remote throw; inventory give/equip/remove;
   lock weapon switching; the death drop (the Clock must never drop as a pickup); punches online.
2. **P1 probe** (2 copies, `cuckoo-probe`): the egg weapon throws from the launcher on both PCs
   (same object, same landing spot); a punch from a custom Unarmed weapon reaches the victim's
   hit entry and the attacker's chr_damage. Go/no-go for the pass channel.
3. **R1 egg + carry** (`cuckoo-r1`, 2 copies): eggs stick to players and walls; a direct hit
   cuckoos the victim (marked hit); the carrier gets the Clock, locked, boosted; the fuse runs
   out and explodes with the shooter's credit; early death explodes too; weapons back afterwards.
4. **R2 pass** (`cuckoo-pass`, 3 copies): a punch passes the clock; credit goes to the last giver;
   no pass back to the giver; revenge pass to the planter allowed.
5. **R3 nests + Brood** (`cuckoo-nest`): nest proximity triggers (owner's PC), nest limit and
   lifetime, Brood hatch with line-of-sight, self-cuckoo.
6. **R4 show + rules** (`cuckoo-rules`): overlay, markers and HUD for carriers and bystanders,
   ticking, host blob and settings section, the F8 mod menu rows.
7. **Simulants** (`cuckoo-bots`, MeatSims): simulants fire eggs; a cuckooed simulant carries,
   chases and punches; their passes and blasts work.
8. **Models** (`cuckoo-skin`): launcher (first/third person, pickup), egg, Clock (first/third person).
9. **Hands-on** scenario `cuckoo-handson` (2 copies, no simulants, everyone given the Cuckoo),
   docs notes, the user's test. Then cleanup (TEMP_CUCKOO -> debug bank) and PR to dev.

## Debug code (TEMP_CUCKOO, to the debug bank at cleanup)
- Logs: "TEMP egg gone" (an egg that left the list), "TEMP death of X: the game's shooter is Y"
  (in PdSwapCredit). The `[cuckoo]` lines (cuckooed by, passed, refused, the clock strikes, the
  Clock left the inventory) stay: one line per event.
- The `cuckoo-botwatch` scenario. No test cvars were needed: the scripts aim and fire with the
  existing verbs (give/equip/tp near/aimat/trig/pos/shot).

## Known limits
- Simulants' eggs break on impact instead of sticking (handled by the 70-unit rule above); a
  cuckooed simulant gets no speed boost.
- The Clock shows no ticking sound.

## Tests by the user at the end (hands-on)
2 copies (`cuckoo-handson`): the launcher's feel (egg speed, aim, Brood arc), the carry (the
pressure of the fuse, the boost, how readable the HUD is), passing by punching (reach), the
explosion size, the look of the launcher/egg/clock, and whether hitting is worth more than
killing. Defaults to judge: fuse 12 s / pass 7 s, speed 130%, strike blast type 12, punch reach
110, nest radius 110 / life 20 s / 3 a player, Brood radius 260 / 1.5 s / 2 eggs, 4 eggs a
pickup (all in the Cuckoo section of the weapon settings and the F8 menu).
