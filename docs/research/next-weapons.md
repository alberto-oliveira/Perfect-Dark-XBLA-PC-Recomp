# Next weapons: research (branch `mechanics-research`, 2026-12-28)

What the engine allows for five weapon ideas the user picked. Research only: the weapons are designed later, together.

**How sure each claim is**
- **[tested]**: proven in a match by an earlier mod or probe.
- **[code]**: read in the game's code (XBLA assembly beside the N64 source), not run yet.
- **[guess]**: not checked.

## Summary

| Idea | Verdict | Biggest open point |
|---|---|---|
| Hanging Volley + Echo Gun | Feasible, nearly all from parts we have | How an echo looks and how it is balanced |
| Hijack (devices + enemy guns) | Feasible | Each kind of device needs its own small piece |
| Flammable gas | Feasible. **Name tags can be hidden, and the same hook blinds simulants** | How the cloud looks at full size (frame rate) |
| Don't look (spider) | Feasible. The trap is easy; the walking spider is the work | Moving over floors and stairs |
| Blackout | Works; one good partner found ("Flash", below) | How dark it should be |

Chronos already rewinds its victim, so "rewind" is not a new mechanic. Dropped from the list.

## 1. The find: one function decides who sees whom

`sub_821183F0(viewer chr, target chr, room*)` is the N64's `chr_has_los_to_chr`. It is called from three places: [tested] for the name tags and the simulants (section 8)

| Caller | What for |
|---|---|
| `sub_820C0DB0` | **The name tags.** It goes over every character and draws a tag for each one the local player's character sees. This is why doors and objects hide tags |
| `sub_820C46C0` | A simulant's scan of everybody: the answer goes to `chrsinsight[]` (aibot+384) |
| `sub_82118508` | `chr_has_los_to_target`: does a character see its target |

At **0x821184E8** the answer is ready: r27 = seen (0/1), r31 = the viewer, r29 = the target. A hook there that sets r27 to 0
when a cloud lies between them hides the tag **and** makes simulants lose their target. The test is cheap: how near the line
between the two passes to the cloud's middle.

What it does not cover:
- **The crosshair** still reacts to someone in the cloud. It reads `player+5708`, the prop aimed at (`lookingatprop`), set in the
  level render `sub_8218AB68`. All paths meet at 0x8218B460 with r11 = the player: clear the field there. [code]
- **A simulant already shooting** checks its aim with another function (N64 `chr_has_los_to_entity`; not looked up on XBLA). It should
  stop anyway, since `targetinsight` turns false. [guess]
- **Auto-aim** has a test of its own. Not looked at.

The Blackout can use the same hook: in a dark room, a simulant sees only what is near.

## 2. Hanging Volley + Echo Gun

**Hanging Volley** (shots stop in the air, then all fly to the crosshair)

| Part | From | |
|---|---|---|
| Points that fly, stop and hang, the same on every PC | Pulsar orbs (`pd_pulsar.h`: `Step`, its messages) | [tested] |
| Flying to a point under the crosshair | Scorpion, Guided Salvo | [tested] |
| Hitting players and simulants, kill credit | `FirstChr` + `chr_damage_by_laser` | [tested] |
| Drawing them | Shredder bolts (`g_bolts`: each carries its weapon, damage and skin) | [tested] |

Limits: 256 bolts, and about 64 beams in a frame before the drawing buffer is full. About 8 to 12 hanging shots per player is safe. [guess]

**Echo Gun** (a ghost gun repeats your last seconds of shooting)
- **Record:** `shot_create`'s hook (0x821FC9B8) gives every shot's start and direction. Only our own gun's shots need recording. [tested hook]
- **Replay:** the owner's PC sends one message {place, list of (time, direction)}, and every PC plays it on its own clock. 200 bytes a
  message are proven, about 24 shots at 7 bytes each. Only the owner's PC deals damage. [code]
- **Draw:** the gun alone, floating. A second body is not needed.

**Why they fit together:** both leave something of yours in the air that fires later. The simplest shared rule: the 1st function hangs
shots, the 2nd leaves an echo that repeats your last volley. An echo of a hanging volley also makes hanging shots, so it needs a limit.

**To decide with the user:** does an echo fire in the direction it was fired, or at the current crosshair? The first is a trap you
set up; the second is a second gun.

## 3. Hijack

**Done: the CI Rogue** (`docs/plans/hijack.md`).

### 1st function: enemy devices

**Game objects** (Laptop sentry, mines). Every PC has a copy, and two fields say whose it is: [tested] for the sentry (section 8)

| Field | Meaning |
|---|---|
| obj+64, top 4 bits | the owner's player number **on that PC** (each PC calls its own player 0) |
| obj+91, bit 0x80 | set on every PC but the owner's: this copy only follows orders and never explodes by itself |

So a theft is one message with the thief's gamertag, and every PC then rewrites both fields. A sentry also needs ammo (+169), a cleared
target (+164), and the new owner's teams (+168). Its aim and firing go out from whichever PC has 0x80 clear, so they should follow by themselves.

Traps:
- A thrown sentry lives in a slot of its **first** owner. If they throw another one, the stolen one blows up. A fair way to answer a theft.
- Sentries land 200-300 units apart on different PCs [tested], so send the place with the theft.
- An owner number of 4 or more never sends its aim (0x822078C0, 0x82207B40), so a **simulant can't steal a sentry** without more work.

**Our own devices** (Drone, Pulsar orbs, Arclight emitters) are named by owner + number, and only the owner's PC decides for them.
A theft renames the device and hands it over with its exact state:

| Device | Work |
|---|---|
| Pulsar orb | Small: change `owner`, send the place |
| Arclight emitter | Small. Beams re-pair by themselves, since they join emitters of one owner |
| Swap Mine, Demolition Bow bolt | Medium: a game object **and** our own list |
| Drone | Medium: a sentry inside, and its brain must start on the new PC |

### 2nd function: the enemy's gun

| Effect | How | |
|---|---|---|
| Jam a player | The trigger at 0x820F4190 (r3) = 0, on the victim's PC | [tested] |
| Fire by itself | The same place, r3 = 1 now and then. The shots are the victim's own: they cost ammo and reach every PC | [tested] (section 8) |
| Jam a simulant | `chr_set_hand_firing` in its tick, 0x820C88A8, r5 = 0 (on the host) | [tested] (section 8) |
| A simulant firing by itself | The same place, r5 = 1. It aims where it looks | [guess] |

Our custom guns with a trigger of their own (PSG, Scorpion, Pulsar, Hydra...) take the trigger after this point, so both effects work on
them too. "Fire by itself" can't fully charge a charging gun.

**Suggestion:** one function for both. What you hit decides: a device changes sides, a player's gun goes haywire. It explains itself, and
leaves the 2nd function free.

## 4. Flammable gas

**Done: the Toxious N5** (`docs/plans/gas.md`).

| Part | How | |
|---|---|---|
| Hide players | The game's smoke, `smoke_create_simple` (sub_821601C0): type 6 hides a player, type 10 lasts 15 s | [tested] |
| Hide name tags, blind simulants | Section 1 | [tested] (section 8) |
| Poison | Each PC hurts its own player inside a zone; the host does it for simulants | [tested] for players |
| Ignite | Test every shot's line against the cloud: `shot_create`'s hook for players, 0x82130288 for simulants. Explosions: the hook at 0x8214A0A0 | [tested] hooks |
| Burn | Explosions, but the game holds only **six** at once. Better one or two real ones, plus our own damage and flames (as the Scorpion does) | [tested] |

- The smoke can't be coloured for one cloud alone: the colour belongs to the type (table 0x825CD3E8, bytes +12). An unused type could be
  ours. Which ones are unused is not checked.
- The cloud must be the same on every PC: send its place and start time, and let the rules work out its size.
- Any shot ignites it, the victim's too. So people inside must choose between shooting and staying alive: that is the mechanic.

## 5. Don't look (the spider)

**Who is looking:** a player's PC knows its own eye (`player+7128`) and view direction (`player+7140`). It decides for its own player, and
nobody else has to guess. For a simulant the host uses the direction it faces (aibot+176). Conditions: the spider is inside a cone (20 degrees or so),
in range, and not behind a wall (`PdSwapLineClear`). [code; each part is used today]

**1st function, shoots whoever looks:** a trap stuck to a surface, as the Arclight's emitters, with a beam as the Drone's or the Charge Dart Rifle's coil. All parts exist.

**2nd function, runs at whoever looks and explodes:** a point of ours that follows the floor (`TestFindGround`), with legs we animate ourselves.
- Easy: open floor, slopes, one room to the next.
- Hard: finding a way round corners. The simulants' waypoints could guide it, but simpler is better: it runs straight at you while you
  look, and stops when you look away or a wall is between. That is also the rule that explains itself.
- It can be shot, as a Pulsar orb.

**Fairness:** you must be able to notice it without looking straight at it. A sound that grows (`sub_82242028` follows a place) and a glow at the
edge of the view.

## 6. Blackout

**Works** [tested]: a zone that switches off the lights of the rooms it touches, on every PC (`room_set_lights_on` sub_821524B0). Near black.
Simulants don't care about light today; section 1 fixes that.

**What to pair it with.** The best candidate:

> **Flash.** The gun *drinks* the light of a room (1st function), and *throws it back* (2nd): a burst that blinds whoever looks at it.
> The more rooms you drank, the stronger the flash.

- One idea, two halves, and each explains the other. It has a rhythm: steal the light, hunt in the dark, spend the light.
- Parts: the white-out overlay and the look test of section 5. The room itself can light up with `room_flash_lighting` (sub_821548A8, room, start, limit),
  the N-Bomb's flash. [code]
- For simulants the flash is the game's dizziness, or a few seconds of not seeing anybody (section 1).

Two others: **night eyes** (while it is dark, only you see enemies glow; it can also simply be part of the 1st function), or giving the Blackout to the
spider as its 1st function's mood. Weaker: in the dark nobody looks at a spider.

## 7. More weapons and more ammo types (2026-12-28)

**Both can grow.** All of this is [code]: read, not run. The next five weapons need none of the big steps.

### Weapon numbers

A weapon is a number, and the game's table of them, `g_Weapons` (0x825D32C0), has 0x5E places (0x00-0x5D). Ours use 0x42-0x52, all taken.

**Step 1, when a new weapon needs it: numbers of solo-only items.** The same trick as today, no new code. The solo item stops working in solo missions.

| Numbers | State |
|---|---|
| 0x39, 0x3A, 0x3B, 0x3D, 0x3E (Door Decoder, AutoSurgeon, Explosives, Comms Rider, Tracer Bug) | **The best five.** No function that reads the held weapon compares it with these. Some others compare something with them (0x3D and 0x3E in the pickup code: `sub_8220C5A8`, `sub_8220C698`, `sub_8221D290`): look at those first |
| 0x33, 0x37, 0x38, 0x3F-0x41, 0x59, 0x5A | Possible: one or more checks to sort out |
| 0x2D-0x32, 0x34-0x36, 0x3C | Avoid: devices, or special cases in the gun code |

**Step 2, when those run out: a bigger table.** Our notes said the table can't grow. In place it can't, as other data follows it. But it can be copied to new memory:

| What | Work |
|---|---|
| The table's address | 38 functions make it, each in one kind of instruction (`addi rX,rY,12992`): a hook there puts ours in |
| "Is the number below 94?" | About 30 checks in 25 functions must let the new numbers through |
| The simulants' table (0x825C0B50) | The same, 6 functions |
| Everything else (names, third-person model, function bit, network) | Handled as for today's weapons |

It ends at **0x7F**: the held weapon is kept in a signed byte. That is 34 more numbers. The network sends 0x52 today, so it has room for 7 bits,
which is 0x7F too. The risk is a check that was missed: it would read past a table, and crash or pick the wrong gun.

### Ammo types

33 types (0x00-0x20). Ours use 0x10, 0x11 and 0x18-0x1F.

**Since 2027-01-01** several weapons share a type (`src/pd_ammo.h`), which freed six: 0x10, 0x16, 0x18, 0x19, 0x1E and 0x20. The table below was written before that.

| Step | Gives | Work |
|---|---|---|
| **A. The unused ones** | **3 types.** 0x17 is used by no weapon at all; 0x16 (Psychosis Gun) and 0x20 (ECM Mine) by solo ones only | None: as today. Crates as for the others above 19 (`kCrateAsPickup`) |
| **B. Types given out per match** | **No limit on how many weapons exist.** A match has at most 16 weapons, so only those need a type | Medium. 13 types are ours to give (0x10, 0x11, 0x16-0x20); after that, those of vanilla guns not in the match. Every PC knows the match's weapons, so all come to the same answer. `kAmmoType` becomes a variable in 10 weapon headers and `main.cpp` |
| **C. More than 33 types** | Real new types | Large. The table is easy to move (5 functions). A player's spare ammo is not: it is an array inside the player (+6096, 33 places) with other fields right behind it, read in about 12 functions. A simulant's has 36 places |

**B beats C:** less work, and no function of the game changes. C is only worth it if one match must hold more types than B can give.

Sharing a vanilla gun's ammo stays the free option. It suits a gun that fires bullets, and its crates already exist.

### What to do

| Weapons to add | Numbers | Ammo |
|---|---|---|
| 1 to 5 | Step 1 | Step A for three of them; the others share ammo, or step B |
| More | Step 2 | Step B |

Not limits: function bits (the shared one takes any number), message channels (18 and up).
Not counted yet: how many model numbers, file numbers and texture slots are still free. Each new gun takes some.

## 8. In-game checks (TEMP_PROBE)

`pd_weapon_probes.h` and the scenario `weapon-probes`, now in `tools/debug-bank/` (2 copies and 1 simulant on Felicity). Run twice on 2026-12-28, **all five pass**. The first run gave B and C; A looked at a wall and D and E had nothing to compare with, so the scenario was corrected. The table is the second run (host log 1273), except B's clip, read in the first.

| | Check | Result |
|---|---|---|
| A | A cloud hides a name tag | **Yes.** The tag is there, gone with an (invisible) cloud between the two, and back without it |
| B | A gun fires by itself | **Yes.** Nobody on the trigger, 2 s: the Falcon's clip went from 8 to 4 |
| C | A sentry changes sides | **Yes.** Owner and copy swap on both PCs, and it **kills** the client, who threw it, in under 0.6 s. It then fired on at the body, about 2 s more |
| D | A simulant can't fire | **Yes.** It wanted to fire 5 to 11 times a second and fired 0 |
| E | A cloud blinds a simulant | **Yes.** It stopped wanting to fire within a second, for as long as the cloud was there |
| F | Control for D and E: neither | It fired every time it wanted to, and the host's health went from 1.00 to 0.18 |

For the designs:

- Hijack: a stolen sentry kills almost at once when its old owner is in its sight. Give a warning, or a delay before it fires.
- The stolen sentry was given a full 200 rounds: the count on the other PCs was 0 before, so the real number has to be sent along.

Not covered: how a **player's** gun jams (the same hook as B, with the trigger held at 0), who gets the points for a stolen sentry's kill, more than two PCs, looks, sounds and feel, the spider's walk, and stealing mines or our own devices.
