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
- **Everyone else** sees who carries a clock (the carrier holds it in hand, with a pulsing orange
  overlay and a marker), and hears it tick.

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

### Name and look
- Launcher: **Cuckoo**. Its own model, built on the Devastator (weapon 0x17): walnut wood and brass,
  a clock face on the drum, a little gabled cuckoo-house roof on top, and two pine-cone weights
  hanging on chains under the barrel.
- Egg: a cream egg with brown speckles (its own small model).
- **Cuckoo Clock** (the carried item): a cuckoo-clock house held in the fist (first person: the
  Unarmed hands with the clock; third person: the clock in the carrier's hand).

## How it works online (who decides what)

The approach is the Swap Mine's, which is proven on 3 copies:
- Thrown objects are copied to every PC at the same address with the same sync id and land on the
  same spot (pd_swap.h). Eggs are thrown weapon objects of the Cuckoo's number.
- **The egg's owner's PC decides** direct hits, nest triggers and Brood hatches (its copy is the
  truth), and tells each victim's PC with a **marked hit** (a tiny chr_damage_by_laser hit sent
  as "disarm + blur code"; told apart from the Swap Mine/Chronos/sniper marks by the attacker
  holding the Cuckoo). A victim on the owner's own PC (itself, or a simulant on the host) is
  handled directly. An egg that is used up goes away on every PC with the explosion message's
  sync id (a small "pop"), or each PC deletes its copy.
- **The carrier's own PC** owns the carry: it forces the Clock, counts the fuse, boosts its
  player, and makes the explosion (credit = the giver's chr index, as the Swap Mine's blast).
- **The pass** is a real punch. The punch's hit reaches the victim's PC (melee hits are replayed
  there, research T2): a hit from a player who holds the Clock = "you got it". The passer's PC sees
  its own punch at chr_damage (attacker = its player, gset weapon = the Clock) = "I'm free". The
  no-pass-back rule is checked on both sides with facts both PCs have (who gave it to whom, and
  whether by egg or by punch).
- Everyone sees the carrier holding the Clock: the held weapon number is replicated, so every PC
  draws the overlay, marker and ticking from it.

## Ids (to check in step 1)
- Launcher: weapon 0x43 (Research Tape, solo only). Clock: weapon 0x45 (a keycard, solo only).
- Text ids, model numbers, files, texture slots: free ones found in step 1.
- Function bits: the next two spare (custom index 6, 7 -> weapons 42, 43).
- Host blob "CUCK", cvars `pd_cuckoo_*`, debug tag `TEMP_CUCKOO`, debug-bank file `tools/debug-bank/cuckoo.cpp`.

## Steps (each committed once its scripted test passes)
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

## Debug hooks and functions planned (TEMP_CUCKOO)
- Logs: egg made/stuck/parent, marked hit sent/received, carry start/end (cause, giver, fuse
  left), pass sent/received/refused, explosion (owner, credit), death drop skipped.
- Cvars: `pd_cuckoo_test_selfegg` (cuckoo own player at once), `pd_cuckoo_test_fuse` (override fuse),
  `pd_cuckoo_test_punch <player>` (scripts: face + punch), `pd_cuckoo_test_dump` (carry state).
- Test-script verbs from earlier work: give/equip/face/tp near/aimat/trig/btn/pos/log.

## Tests by the user at the end (hands-on)
2 copies (`cuckoo-handson`): the launcher's feel (egg speed, aim, Brood arc), the carry (the
pressure of the fuse, the boost, how readable the HUD is), passing by punching (reach), the
explosion size, the look of the launcher/egg/clock, the sounds, and whether hitting is worth more
than killing. Defaults to judge: fuse 12 s / pass 7 s, boost, explosion type, nest radius 120 /
life 20 s, Brood radius 250 / 1.5 s.
