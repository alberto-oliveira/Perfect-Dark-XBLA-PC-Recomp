# Hijack: code research (branch `hijack`, 2026-12-29)

A gadget that turns the enemy's devices and guns against them. First thoughts: `next-weapons.md`, section 3.
Reading only: nothing here was run for this weapon.

**The design it has to serve** (the user's decisions)
- 1st function, **Turn**: a shot makes an enemy device yours, where it stands. On an enemy it makes their gun misfire or jam for a few seconds.
- 2nd function, **Snatch**: hold a beam on a device or an enemy's gun and it is pulled into yours. The next pull of the trigger launches it, and it works for you.
- A launched enemy gun hovers and fires at your enemies.
- Carrington Institute look. Name open.

Assumed, not confirmed by the user: the victim loses a snatched gun for good; one catch at a time.

**How sure:** **[tested]** by an earlier mod or probe, **[code]** read in the code, **[guess]** not checked.

**Decided after this research** (2026-12-29; where they differ from what follows, these count): a turned mine becomes a proximity
mine that goes off for anyone; bolts can't be captured; the victim loses the gun for good; one catch at a time; the body is the
Cyclone's, not the AR34's. The plan: `docs/plans/hijack.md`.

## The questions, the riskiest first

| # | Question | Answer | |
|---|---|---|---|
| 1 | Can an enemy's gun hang in the air and shoot for us? | Yes, probably: a free weapon object with that gun's model, moved as the Drone is; the shots are ours | [guess], the parts are [tested] or [code] |
| 2 | Can we launch a mine or a sentry without holding that weapon? | Yes: the game's own replay of a remote throw takes any weapon, place, speed and id | [code] |
| 3 | Does a mine that changes owner work for the thief? | **Not by itself.** A proximity mine never asks whose it is. It needs a rule of ours (section 1) | [code] |
| 4 | Who decides when two PCs act on the same device? | The PC of its current owner | [guess], as our orbs do |
| 5 | Can the gun be taken from a player? From a simulant? | Yes, both | [tested], [code] |
| 6 | Jam and misfire | Players: both. Simulants: jam; misfire not tried | [tested], [guess] |
| 7 | Which body? | The AR34's | [code] |
| 8 | Free numbers | Enough | [code] |

## 1. Turning a device where it stands

Changing the owner's number (obj+64, top 4 bits) and the copy bit (obj+91, 0x80) is enough for a sentry [tested]. For the rest, what
the new owner gets depends on what the device asks its owner for:

| Device | What the owner's number does in the game | After a plain change of owner |
|---|---|---|
| Laptop sentry | whom it shoots at | works at once [tested] |
| Proximity mine, Dragon on the floor | only who gets the kill. Anyone within 250 sets it off, its owner too (0x8221545C; the list is walked by `sub_8220D380`) [code] | **nothing visible changes** |
| Timed mine | only who gets the kill | nothing visible changes |
| Remote mine, Demolition Bow bolt | whose Detonate press it hears | silent, unless the thief carries that weapon |
| Swap Mine | who teleports to it | useless without a Swap Mine |
| Pulsar orb, Arclight emitter, Toxious mine | named by owner + number in our own lists | works; a small message each |
| Drone | its brain runs on its owner's PC | should start by itself on the new one [guess] |

**Suggested rule:** every turned explosive becomes a proximity mine that spares your side. It goes off when an enemy of the new owner comes near.
One rule for five devices, and it is what a player would expect from "it is mine now".

How: the mine's timer (obj+98) at -1 leaves it idle, and 0 sets it off, in all three kinds of mine [code]. So the new owner's PC parks it at -1, looks
for enemies itself, and writes 0. No new hook. The explosion then goes out from that PC, since only the copy with bit 0x80 clear explodes
(0x82214DE8, 0x82215004, 0x822155AC) [code].

**Fairness:** a turned sentry killed its old owner in under 0.6 s [tested]. It should hold its fire for about 1.5 s after turning, with a sound and a colour.

## 2. Snatching a device and launching it

**Taking it away.** Every kind already has a way to be removed on every PC: `XbowDeleteBolt`'s timer and deleting flag for mines and bolts, `PdDroneFreeObj` for sentries
and drones, a message for our own lists.

**Launching a mine or a sentry.** `sub_82170F28(place r3, turn r4, speed r5, thrower r6, weapon r7, function r8, sync id r9)` is what a PC runs when another
one throws [code]. It never looks at the weapon in the thrower's hands (only at a grenade's fuse). It calls the maker `sub_821709E8`, whose last argument
(r9) says "copy".
- The thief's PC calls the maker itself with r9 = 0 and takes a new id from `sub_82283F98`, as the local throw `sub_8217EEA8` does (0x8217F560).
- The others get our message and call the replay with that id. The same id is needed on every PC, because an explosion names the mine by it.
- `PdSwapMineMade` accepts a mine of our own player only from the local throw: a launch must set `g_local_throw_frame` too.

**Traps**
- A sentry lives in the slot of its owner, and the Drone uses the same slot. **Launching a snatched one blows up the one you already have.** The game does the same with a second Laptop Gun.
- `laptop_deploy` takes its rounds from the thrower's own Laptop ammo, so a thief's would be empty: write the old sentry's rounds (obj+169) after it is made.
- A sentry turned in place (section 1) stays in its first owner's slot, and blows up when they deploy another.
- Sentries land 200-300 units apart on different PCs [tested]: send the resting place once it lands, as the Drone's owner does.
- `src/pd_throws.h` drops repeated throws in the game's queue. Ours come by message, which needs its own check against repeats, as our other weapons have.

## 3. The hovering gun

**The object.** `sub_8221E980(model number r3, gset r4, chr r5)` makes a free weapon object with any model, belonging to nobody's hand [code]. It is the step the maker of
thrown things uses. The model number comes from `sub_821F4C68(weapon)`, which already answers for our custom weapons [tested]. So the game draws it, with the right light and rooms, and every
gun looks like itself.
- Place and turn it with `PdDronePlace` [tested on sentries, not on this kind of object].
- Set the "uncollectable" flag (0x00100000), or it is picked up by walking over it [tested on Swap Mines].
- Function 0 always: a Dragon with function 1 is a proximity mine.
- **Risk:** the game keeps a fixed number of these objects and reuses one when they run out, off-screen ones first (N64 `weapon_create`). A gun that vanishes that way must be noticed, as `MineLive` does, and made again.

**The shots** can't be the gun's own: a player's shots come from the gun code of whoever holds it. Ours instead, as the Drone's: the thief's PC picks the target (`PdDroneSees`,
`SimsEnemies`), every PC draws the tracer, and the damage is `PdRiposteHurt` with the thief as the killer [tested parts].

| What was snatched | What it fires | |
|---|---|---|
| Pistols, rifles, shotguns, snipers of the game | plain shots with that gun's damage (its function, +0x1C) and a rate by class | [code] |
| Our guns with a trigger of their own (PSG, Scorpion, Pulsar, Hydra...) | plain shots with a damage from a table: their function holds only a token damage | [code] |
| Launchers of the game | the same, slow and strong; real rockets would be a second step | [guess] |
| Something you throw (grenades, mines, knives) | doesn't hover: it is launched as a device, as in section 2 | [guess] |
| Fists, and this weapon itself | can't be snatched | |

It lasts until its clip is empty, or a time limit, or it is shot down (`PdPulsarNoteShot` as a pattern).

## 4. Taking the gun

| | How | |
|---|---|---|
| Player | on their own PC: `bgun_disarm` (`sub_8217FED0`) with r4 = 1, which removes the gun without dropping it | dropping (r4 = 0) is [tested] by the Swap Mine; r4 = 1 is [code] |
| Simulant | on the host: `bot_disarm` always drops. So its last steps alone: the held object's deleting flag, `sub_820CAF98` (out of its inventory), `sub_820CBC58` (fists) | [code] |

- `bgun_disarm` does nothing while the victim changes weapon: try again for a few frames, then give up and tell the thief.
- The rounds in the clip must be read before. They go along in the message.
- How it looks on a third PC is not known (does the gun leave the victim's hand at once?): needs three copies.

**Jam while the beam is on them:** the trigger at 0x820F4190 (r3 = 0) for a player [tested]; 0x820C88A8 (r5 = 0) for a simulant [tested]. Misfire is r3 = 1 now and then [tested]; r5 = 1 is a [guess].
Both hooks run before our own guns' triggers. `PdHookProbeBotFiring` was removed and comes back from the bank.

## 5. Who decides, and what is sent

| What | Which PC |
|---|---|
| What the beam or the shot is on | the thief's (the host for a simulant): only it knows the crosshair |
| Whether a device can still be taken | its current owner's: it says yes once. A mine that goes off at the same moment is gone, and the thief hears "no" |
| Taking a gun | the victim's (the host for a simulant) |
| A hovering gun's target, shots and end | the thief's |

**Names across PCs:** mines by sync id (prop+44); sentries and drones by the owner's gamertag; orbs, emitters and gas mines by owner + number. Demolition Bow bolts have no id: by owner and nearest place.

If the owner's PC doesn't answer within half a second, the theft fails. If the thief dies or leaves while holding something, it is lost.

## 6. The beam and the shot

- Beam and buzz: the Charge Dart Rifle's coil (`DartStrip`, `PdDartCoilSounds`) [tested].
- Aiming: mines are tiny, so a cone round the crosshair and `PdDroneSees` for walls and glass, not an exact hit. Among several, the nearest to the crosshair.
- Shots at someone with a raised Warden barrier should be stopped by it (`PdRiposteStopsMessage`).

## 7. The body

| Body | Reload | Fits? |
|---|---|---|
| **AR34** (0x11) | old magazine gone at frame 21, new one in hand at 50, seated at 72 | **Best.** Two hands, a long clear reload. Argos planned it and then moved to the Tranquilizer's body, so it is free |
| Dragon (0x0F) | the hand takes the magazine at 17 and it is back at 41 | The fallback |
| Laptop Gun (0x0E) | two magazines swapped between 40 and 85 | A Carrington gun, but the hands sit close together |

Rules underneath: the DY357's, with a trigger of our own, as in our last guns [tested].

## 8. Numbers

Argos (merged first, 2026-12-30) has 0x3A, menu index 64, ammo 0x16, channel 20, "ARGO". So:

| What | Number |
|---|---|
| Weapon | 0x3B (Explosives, solo only): the next of the "best five" |
| Menu index | 65 if Argos merges first |
| Ammo type | 0x20 (only the ECM Mine uses it, solo). It was the last free one: the next weapon with its own ammo needs step B of `next-weapons.md`, section 7 |
| Message channel | 21 |
| Rules key | "HIJK" |
| Function bit | the shared one |
| Files, model, textures, texts | chosen in the plan's first step, textures with `slot_users.py` |

## 9. Simulants

- **As victims:** guns taken and jammed by the host (section 4). They don't notice a turned mine, as they don't notice any mine.
- **As users:** 1st function yes, on enemies' guns only. Their owner numbers don't fit a sentry (4 and up never send its aim), so no devices, and no Snatch at first.

## Spiders, and players who leave (branch `rogue-spiders`, 2026-12-30) [tested]

- **Spiders** are ours (`pd_argos.h`), named across PCs by owner + number. The old owner's PC says yes and sends the spider's place
  and surface with it, because a running Hunter is a little apart on every PC. The new owner gives it a number of their own.
- **A player who left** keeps their body, name and number on the other PCs. The sign is: alive, with weapon 0 in the hands, for
  more than 4 seconds (`PdHasLeft`). The dead have weapon 0 too, so they don't count. One who leaves while dead isn't noticed.
- What they had turned or launched is then removed by our own code on every PC (`HijackTurnedTick`).
- **A late beam message:** after a snatch the last "beam" message could arrive after the answer, and the victim's next gun was then
  blocked for 1.5 s. The thief now says when the beam ends.
- **A hovering gun against the Warden:** the barrier must face the gun, not the thief, so its shots carry the gun's place.

## Probes: the first steps of the plan

| | Probe | Copies | If it fails |
|---|---|---|---|
| A | A gun object that hovers: drawn on every PC, stays put, isn't picked up, survives many dropped guns; a vanilla gun and a custom one | 2 | drawn by hand as the Pulsar's orb: one generic shape for every gun |
| B | A mine and a sentry launched by someone without those weapons; the mine's explosion removes every copy | 3 | our own flying point that turns into the object where it lands |
| C | A mine parked at -1, set off by our own rule, for the three kinds | 2 | our own explosion at its place |
| D | A gun taken without dropping, from a player and a simulant, seen from a third PC | 3 | dropped as the game does, then removed |
| E | A Drone that changes owner | 2 | drones can only be snatched, not turned |

## What the design should take from this

1. Turned explosives need the rule of section 1, or turning a mine does nothing anyone can see.
2. A turned sentry waits about 1.5 s before it fires.
3. One sentry or Drone a player: launching a snatched one costs you your own.
4. A hovering gun fires plain shots, as strong as the gun it was.
5. Snatched grenades and mines are thrown, not hovering.
6. Things in flight (rockets, grenades) stay out of the first version: the shooter's PC moves a rocket, and the thief sees it late.
