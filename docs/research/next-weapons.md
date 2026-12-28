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

`sub_821183F0(viewer chr, target chr, room*)` is the N64's `chr_has_los_to_chr`. It is called from three places: [code]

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

### 1st function: enemy devices

**Game objects** (Laptop sentry, mines). Every PC has a copy, and two fields say whose it is: [code]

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
| Fire by itself | The same place, r3 = 1 now and then. The shots are the victim's own: they cost ammo and reach every PC | [code] |
| Jam a simulant | `chr_set_hand_firing` in its tick, 0x820C88A8, r5 = 0 (on the host) | [code] |
| A simulant firing by itself | The same place, r5 = 1. It aims where it looks | [guess] |

Our custom guns with a trigger of their own (PSG, Scorpion, Pulsar, Hydra...) take the trigger after this point, so both effects work on
them too. "Fire by itself" can't fully charge a charging gun.

**Suggestion:** one function for both. What you hit decides: a device changes sides, a player's gun goes haywire. It explains itself, and
leaves the 2nd function free.

## 4. Flammable gas

| Part | How | |
|---|---|---|
| Hide players | The game's smoke, `smoke_create_simple` (sub_821601C0): type 6 hides a player, type 10 lasts 15 s | [tested] |
| Hide name tags, blind simulants | Section 1 | [code] |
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

## 7. Room for four or five more weapons

| What | State |
|---|---|
| Weapon numbers | **0x42-0x52 are all taken.** Solo-only items below them are candidates: 0x38-0x41 (President Scanner, Door Decoder, AutoSurgeon, Explosives, Skedar Bomb, Comms Rider, Tracer Bug, Target Amplifier, two Disguises). The N64 code hardly mentions them; not tried in a match yet |
| Ammo types | About three left: 0x16 (Psychosis), 0x17 (Bomb Case), 0x20 (ECM Mine). Their rows exist on XBLA (table 0x825CDAA8); not used in a match yet. A fourth weapon shares another gun's ammo |
| Function bits | The shared bit takes any number of weapons |
| Message channels | 18 and up |

## 8. In-game checks (TEMP_PROBE)

`src/pd_weapon_probes.h`, scenario `weapon-probes` (2 copies and 1 simulant). **Built, not run yet**, so its code is not committed. It checks what is only [code] above and matters most:

| | Check | Passes when |
|---|---|---|
| A | A cloud hides a name tag | the tag is in `probe-tag-seen` and `-back`, not in `-hidden` |
| B | A gun fires by itself | the clip goes down between `probe-misfire-before` and `-after` |
| C | A sentry changes sides | owner and copy swap in both logs, and it shoots the client, who threw it |
| D | A simulant can't fire | `[probe] jam` lines, and the host is not hurt |
| E | A cloud blinds a simulant | `[probe] cloud: 8 doesn't see`, and it loses its target |

Not covered: looks, sounds and feel, the spider's walk, and stealing mines or our own devices.
