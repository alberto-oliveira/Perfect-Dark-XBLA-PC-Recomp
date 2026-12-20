# Mechanics probes: static research (2026-12-19)

Four mechanics that would open up new custom weapons, researched from the code
only (generated asm, the XEX image, the N64 decomp, the SDK). Nothing here has
been tried in game yet: every "open" item needs an in-game probe later.

Order of the research: 1 custom network message, 5 more second-function slots,
2 vertical motion and per-player gravity, 3 zones each player applies to itself.

**2026-12-20:** every mechanic below was then probed in game (the "In-game result"
sections). The probe code was moved to `tools/debug-bank/mechanics-probes/` and its
scenarios to `tools/debug-bank/mechanics-probes-scenarios/` (last in place at 129e86c):
`src/...` paths and scenario names below refer to it there.

---

## 1. A custom network message

**Why:** today a client can only reach other PCs through something the game
already sends (a hit's few flag bits, a detonate press, a throw). Effects that
are not tied to a hit (zones, buffs, "I teleported", "start a storm here") have
no channel. The host can send settings (host blobs), but nothing goes the other
way.

### What the game's messages are

XBLA's network code is C++. A message is a heap object: a 112-byte base
(constructor sub_822D7A88) plus the message's own fields, with a vtable. The
game's own messages are types 27-46; the names are in the image:

| Type | Name | Create function | Size |
|---|---|---|---|
| 27 | Kill Message | 0x82297DA8 | |
| 28 | Tracer Message | 0x82296268 | |
| 29 | Explosion Message | 0x822962E0 | |
| 30 | Projectile Message | 0x82296350 | |
| 31 | Damage Message (to the victim's machine) | 0x822963C8 | 144 |
| 32 | Damage Reacion Message (to everyone else) | 0x82296440 | 136 |
| 33 | Door Activation Message | 0x822964C0 | 120 |
| 34-40 | Prop pickup / Drop / Destroy / Request pickup / Allow / Deny / Fade Prop | | |
| 41 | Player Input msg | 0x82296630 | |
| 42 | StateCRC msg | 0x822966A0 | 128 |
| 43 | ExplodeRocket msg | 0x82296708 | |
| 44 | Bot command Message | 0x82296750 | 136 |
| 45 | Kick Player msg | 0x822967D0 | |
| 46 | Lift call msg | 0x82296848 | 120 |

- The table comes from sub_82297FC0, slot 13 of the game's network-object vtable
  (0x8201B440): for a type number in r5 it fills a 28-byte descriptor
  {type, create function, flag, byte, name}. Types below 27 belong to the network
  library itself.
- Message vtable slots (seen on the Damage Message, vtable 0x8201B644): 1 = type
  number (`li r3,31`), 20 = write, 21 = read, 25 = handle. Damage: write
  sub_822AEB48, read sub_822AE650, handle sub_822AE858.
- Fields are BIT-PACKED. Write = sub_823246E8(stream, value, bits) (returns 0 when
  the buffer is full), read = sub_82324910(stream, bits) (value in r3).
  Stream = {u32 bit position +0, u32 byte position +4, u8* buffer +8,
  u32 capacity in bytes +12}; sub_823246D8 = capacity in bits, sub_823246C0 = bits
  used. Every read checks the bits left first, so a message knows its own end.

### How a message is sent (Lift call, sub_822931C8; Damage, sub_822ABD68)

```
net = *(u32*)0x826646D4
if sub_82283D20(net):                         // networked
  for each node in the peer list (net+636 .. net+660; the Damage send walks net+668 .. net+692):
    peer = node+16
    if peer->vtable[5](peer):                 // peer usable
      msg = sub_82531038(size)                // operator new
      ctor(msg, fields...)                    // Lift: sub_822B03C8(msg, byte)
      sub_822C7EB0(msg, 300, -1)              // delivery options (Damage uses 500)
      id = sub_8234E510(peer)
      sub_822D81F0(net, msg, id, 0 or 1)      // send; the r6 flag is unknown
    advance: sub_822ABA78(&iterator)
```

The Damage send puts a type-31 message on the victim's machine and a type-32
on every other machine itself. So the shooter's PC sends to bystanders
directly, which suggests every PC is connected to every other PC (a mesh), not
a host-only star (open).

### Design: ride on the Lift call message (46)

The Lift call carries two bytes: +112 (a flag, written as 8 bits, read back as
0/1) and +113 (the lift number).

- Write sub_822B04C8: writes +112 (8 bits) then +113 (8 bits).
- Read sub_822B0418: reads both (stores +112 as a bool).
- Handle sub_822B0368: looks the lift up from +113 (sub_82292DB8 / sub_82292E60)
  and calls it (sub_82215A28) when found.

Plan:
1. **Send** (native, same loop as above): build a real Lift call message with
   +112 = a magic byte (e.g. 0x5A; vanilla only sends 0/1, to verify) and
   +113 = a ticket number in our own outgoing table (256 entries, a ring), which
   holds the payload.
2. **Write hook** at sub_822B04C8's entry (return_on_true): for the magic, write
   the magic, the ticket and then the payload's bytes through sub_823246E8. The
   payload stays in the ring for some seconds, because a message may be sent again.
3. **Read hook** at sub_822B0418's entry (return_on_true): peek at the next
   8 bits in the stream (native copy of sub_82324910's logic, without moving
   on). For the magic, read the whole payload into a native inbox, mark the
   message as ours and return. Otherwise let the game read it.
4. **Handle hook** at sub_822B0368's entry (return_on_true): for our message,
   return 1 without touching any lift.
5. The inbox is drained on the game thread (PdTestPlayerTick), with a mutex.

Payload: {u8 channel (which mod), u8 sender MP number, u16 sequence, up to
~48 bytes of data}. Each mod gets a channel, the same way host blobs get keys.
Keep each message small: we don't know the buffer's capacity yet.

Cost: 3 hooks + one header (`pd_net_msg.h`), similar in size to the host-blob
helpers.

### The fallback: an SDK channel

`rexglue-sdk/src/kernel/xam/xam_netplay.cpp` already answers "PDBQ" blob
queries on UDP 3076 (or through the relay). Clients poll every 500 ms, and the
host only ever replies. We could add "post" packets (any PC to the host, which
forwards them to every PC that has polled recently). It is independent of the
game, but it is an SDK patch with a hop through the host, and it is not tied to
the game's frames. Use it only if the game-message route fails.

### In-game result (2026-12-20): WORKS (`src/pd_net_msg.h`, scenario `netmsg-probe`)

3 copies, each sent 8, 48 and 200 bytes in turn:

- **Mesh:** every PC has 2 usable peers, so a client sends straight to the other client.
  (Each PC's peer map also holds one entry that is not usable, its own or the
  session's, with another vtable; the usable check skips it.)
- Every packet arrived **once**, bytes intact ("pattern ok"), 200 bytes with no trouble
  (the game grows the buffer: sub_821D27B0 before each write). The game writes each
  message twice (once to measure it, then for real), so `written` counts double `sent`.
- No vanilla lift was touched (Felicity has none; vanilla lift calls only carry small
  stop numbers, never 0x5A).
- **Trap found:** a send made from our code runs the message's write (our hook) at
  once, inside the call. A hook takes the thread's own context, so calling guest
  functions on a COPY of the context (our usual `PPCContext call = ctx`) leaves the real
  one with a stale stack pointer, and the hook's calls overwrote the live frames (a
  crash in sub_822D8140). `Send` therefore calls on the thread's own context and puts
  every register back at the end. **Rule for any native call chain that can reach one
  of our hooks: call on the real context, not a copy.**

Still open: what the r6 flag of sub_822D81F0 and the (300, -1) of sub_822C7EB0 mean
(we copy the lift's). Ordering between packets looked right in this test.

### Open (from the static research)

- Does a client's peer list hold the other clients (mesh), or only the host?
  (Log the number of peers on each PC in a 3-copy match.)
- What does vanilla put in Lift +112 (sent from sub_82215A28's call with r5)?
  Is 0x5A safe?
- What do the r6 flag of sub_822D81F0 and the (300/500, -1) of sub_822C7EB0
  mean (reliable/ordered, timeout)? Can a message arrive twice or out of order?
- How many payload bytes fit before sub_823246E8 returns 0?
- Do Lift call messages flow during a match on maps with no lift? (The handler
  should never see ours anyway.)

---

## 5. More second-function slots

**Today:** each custom weapon takes one spare bit of gunfuncs (player config
+199, 6 bytes, bit = weapon − 1, weapons 36-48). The registry has 8 custom
weapons (bits 36-43), so **5 are left** (`static_assert` in
`src/pd_custom_weapons.h`). The bytes after +205 are the handicap, so the
array can't grow. Every vanilla weapon 1-35 has a second function (checked in
g_Weapons), so no vanilla bit is free.

### Finding: only the HELD weapon's bit is ever read

Each function-bit site we hook (the PdHookCustomFuncBit sites in
perfect_dark_config.toml) works out its bit from **player+5544, the held
weapon**:

- input/toggle sub_820F2988, sub_8217D148, sub_8217E4E0, sub_821775F0;
- the gun tick and its network send sub_821807A0 (it sends `held weapon | 0x80`);
- the weapon wheel sub_82197AD8 / sub_82197E98.

The one exception is inv_remove_item sub_82106FE8 (0x82107044), which clears
the bit of the weapon being removed. Keep-gun-function already skips that clear.

On other PCs only the held weapon's function matters: the receiver writes the
sent function into its copy of the held weapon's bit (PdHookGunFuncSyncWeapon,
0x82180B68).

### Design: one shared bit, with each weapon's choice kept natively

- All NEW custom weapons share one spare bit (e.g. bit 44). The existing 8 keep
  their own, so nothing changes for them.
- A native table remembers each local player's choice for each custom weapon.
- When the held weapon changes, the choice of the weapon being put away goes
  into the table, and the choice of the new one goes into the shared bit. The
  hook point is the equip: bgun_equip_weapon sub_82172258, or where player+5544
  is written.
- Keep-gun-function's rules carry over: the table is kept through deaths and
  cleared at lv_init, as the bits are.

This gives as many custom weapons as we want for the cost of one bit.

### In-game result (2026-12-20): WORKS (scenario `sharedbit-probe`)

`pd_custom_weapons.h` (g_on_shared_bit, g_shared_choice; FuncBitWeapon answers weapon
48's bit for weapons on it) and main.cpp PdSharedBitTick (at the start of the local
player's input step: when the held weapon changes, the old one's choice is saved from
the bit and the new one's loaded). With Chronos and the Chameleon on the shared bit
(byte 5 of gunfuncs, 0x80), the host's choices stayed separate through every switch
(2nd, other weapon 1st, back = 2nd, ...), and the client's copy of the host's bits
matched each time. To put a new weapon on it: set its g_on_shared_bit entry.

Left for the real use: inv_remove_item's clear (0x82107044) would clear the HELD
weapon's choice when a different shared weapon is removed (only with
pd_keep_gun_function off, which skips that clear).

### Open

- Whether any game code reads the bit in the frame the held weapon changes,
  before our equip hook runs (one frame with the wrong function at worst).
- Simulants keep their functions elsewhere (bot code), so they are not
  affected.

Other limits on the number of custom weapons, unchanged: weapon numbers (plenty
of solo-only items left), names (any text, OverrideText), model numbers and
texture slots (ledger in custom-weapons.md), and ammo (crates only carry types
1-19; Dart 0x11 is the only unused one).

---

## 2. Vertical motion and per-player gravity

### The fall code (walk tick sub_821032A0, N64 bwalk; current player in r11 = g_Vars+1188)

Player fields: +116 feet (vv_manground), +120 ground under the player
(vv_ground), +128 **vertical speed** (units per 60th of a second, **positive =
up**), +48/+52 = falling flag and start frame.

```
0x82103970  if ground(+120) >= feet(+116): skip                      // standing: no fall code
0x82103980  v = +128
0x82103984  gravity = 0.2778 (f32 0x82002C7C, loaded at 0x821039BC)
            or 1.3889 (0x82002C80, at 0x821039B0) when *(0x82665504) != 0
            and player+7060 == player+7068 == 0                        // unknown special case
0x821039C8  v' = v - dt * gravity                                     // dt = g_Vars+76
            y' = feet + (v + v') * dt * 0.5
            if y' < ground: land (y' = ground, landing speed from 0.5556)
0x82103A1C  sub_821023B0(y' - feet) tries the move:
            ok      -> feet = y' (0x82103A2C), +128 = v' (0x82103A34);
                       falling more than 240 frames -> player_die (0x82103A68 -> 0x82103B44)
            blocked -> +128 = 0 (0x82103B1C): a ceiling stops the rise;
                       a GEOFLAG_DIE floor kills (0x82103AE0..0x82103B0C)
```

### What this gives

- **Launch upward:** on the player's own PC, lift the feet a little above the
  ground (+116 = ground + ~30) and set +128 = the speed. The fall code then
  makes the arc itself. The Swap Mine's mid-air teleports already showed that
  feet above the ground make a fall start the next frame. Rough numbers: speed
  v gives a peak of about v²/(2 × 0.2778); v = 10 gives about 180 units (a
  bit more than eye height), and v = 20 about 720 units.
- **Per-player gravity:** a midasm hook at 0x821039C0 (f13 = gravity, r11 =
  the player) can scale f13 per player: low gravity (floaty), heavy (fast fall).
  Float registers work in our hooks (the Stream range hook uses f27).
- **Hovering or slow falls:** a gravity of ~0 stops the fall. The 240-frame fall
  death must then be held off: refresh +52 (the fall start frame) while the
  effect lasts, or a hook at 0x82103A68.
- **Push with a vertical part:** the player-hit replay on the victim's PC
  (sub_821274A0, where the knockback is already scaled for the Push Gun idea) can
  also set +128. Today's knockback (+388/+396) is horizontal only.
- **Online:** movement is computed on the player's own PC and the position is
  synced, so other PCs see the arc (smoothed). Nothing extra to send.

### In-game result (2026-12-20): launching ANOTHER player WORKS (`src/pd_motion.h`, scenario `launch-probe`)

Already proven before this probe: the custom maps' jump pads and gravity zones
(`pd_map_mechanics.h`, hook PdHookMapGravity at 0x821039C0) launch the local player and
scale its gravity. New here:

- **A launch of another player** is a packet (pd_net_msg.h channel 2, the target named
  by gamertag, since player numbers differ between PCs) that the target's own PC applies
  (pd_motion.h Tick: feet 1 unit up, +128 = vy, knockback +388 held for the push). The
  host launched the client: peak 260 for vy 12 (formula 259), 406 for vy 15 (405); the
  host saw the client rise (its synced position).
- **Lost floor, trap 1:** the game finds the floor only in the player's rooms. Rising
  into the room above (Felicity room 15 -> 13) left the ground at "none" (-30000) and
  the player fell out of the level on the way down. Fix: while the ground reads none in
  a flight, TestFindGround (as `tp`) finds the room with a floor under the player and
  the prop is moved into it.
- **Out of the level, trap 2:** a launch with a push went over Felicity's outer wall
  (~335 units up). Fix, the edge guard: the point ahead (15 frames of push + 140) must
  have a floor in some room; if not, the push stops and the player is HELD over the
  point where the guard fired. The game keeps ~130 units of sideways drift after a
  push ends, in no field we found (not +124/+132, nor 352-420), so the hold steers
  back with a small knockback each frame.
- Not checked: simulants (they fall with the chr code, a separate probe).

### Open

- Whether the step-down snap (0x821036E8..0x82103754, which moves the feet down
  a small step while walking) pulls a launched player back to the floor before
  the fall code runs. Starting ~30 units up should avoid it.
- The special gravity case (0x82665504, player+7060/+7068) is unknown; check it
  never applies in multiplayer.
- Simulants fall with the character code (chr tick), not this walk tick:
  launching or changing gravity for them needs its own research.

---

## 3. Zones each player applies to itself

**Idea:** a zone is a position, a radius, a type, an owner and a lifetime. Every
PC checks its OWN player against every zone each frame and applies the effect
to itself. The host does the same for the simulants it runs. The victim's PC is
the authority on "am I inside", so only the zone itself has to be synced, never
the effect.

### Already proven

- Effects applied on one's own PC: slow move/aim/fire (Chronos clocks), haste,
  shield, cloak on/off (chr_uncloak_temporarily sub_82108B90), blur, X-ray, damage
  over time WITH kill credit (chr_damage_by_dizziness sub_8212DD90 from
  PdTestPlayerTick, as Chronos' poison).
- The same effects on simulants from the host (Chronos parity on bots).
- Line of sight for "not through walls": sub_820E4E88 (flags 0x23), as the Swap
  Mine's safety check. Rooms: bg_find_rooms_by_pos sub_820D56C8.

### How a zone gets to every PC

1. **The custom message (probe 1):** the owner sends {type, position, radius,
   frames left}. This is the most general way.
2. **A sticky thrown object:** thrown weapon objects land at identical spots with
   identical sync ids on every PC (Swap Mine). The zone follows the object and
   ends when it is destroyed. This works today, with no new channel.
3. **The vanilla N-Bomb storm** (next section).

### A vanilla zone: the N-Bomb (found for this probe)

The N-Bomb is a complete zone the game already has:

- g_Nbombs 0x8262E358: 6 entries of 44 bytes, age240 at +12 (-1 = free);
  g_NbombsActive 0x8262E460.
- nbomb_create_storm = sub_82162B28(pos r3, ownerprop r4). It has two callers:
  the weapon tick sub_82214A40 (a landed bomb) and **the Explosion message
  receiver sub_822AFA30**, so a storm already reaches every PC through the game's
  own explosion message.
- Tick chain: nbombs_tick sub_82162898 (from sub_8218C580) -> nbomb_tick
  sub_821626E8 -> nbomb_inflict_damage sub_82162408.
- nbomb_inflict_damage (N64 nbomb.c): it lists the rooms touched by the dome's
  box, flashes their lights (sub_821548A8), walks the props in them
  (sub_821FA528), and hits every character closer than the radius with
  chr_damage_by_dizziness (owner credited) and uncloaks it.
- Dome render: player render sub_820FC6E0 -> sub_82162DA8. Level init
  sub_821623C0, level tick sub_82162AB8.
- Lifetime: age240 grows by about 1 per 60th of a second; the radius grows to
  500 over 80, and the storm ends at 370 (about 6 s).

So a custom zone could **borrow the N-Bomb storm as its visual and its sync**:
create it with sub_82162B28 (owner = the zone's owner), mark that g_Nbombs entry
as ours, and replace the damage pass (hook at sub_82162408's entry) with our
own effect for our entries. The radius and lifetime can be changed by writing
the entry. The dome, the light flash and the rumble sound come for free.

### Visuals for zones without the N-Bomb

- Our own world beams (the Carom's pool, drawn on every PC): a ring on the floor
  or a column.
- Smoke: N64 smoke_create(pos, rooms, type), 22 types (SMOKETYPE_* in
  constants.h); its XBLA address hasn't been looked up yet.
- Harmless explosions (type 2, as the Phantom's burst) for start and end.
- ImGui markers (the sonar's code) for a HUD outline.

### In-game result (2026-12-20): zones WORK (`src/pd_zones.h`, scenario `zone-probe`)

A zone {type, floor position, radius, height, lifetime, strength, owner} is placed once
(kept by its maker, sent on pd_net_msg.h channel 3); every PC ages it and applies it to
its own player each frame (main.cpp PdZonesTick, after PdMapMechanicsTick resets the
factors). Tested with the host placing zones on the client:

- **slow x0.4:** the client's move clock (g_Vars+76 inside the input step) read 0.400
  against a real 1.000 (the same clock scaling as Chronos and the maps' speed zones).
- **gravity x0.3:** a vy 8 launch peaked at 326 (normal: 115); it left the zone's
  300-unit height near the top, where gravity is normal again.
- **hurt 0.1/s:** chr_damage_by_dizziness every quarter second, the owner as attacker
  (as Chronos' poison, whose kills are credited); 0.1 damage took 0.0034 health.
- **Trap:** timers of a slowed player must use the UNSCALED clock (main.cpp
  PdRealFrame60): on the scaled one a 7 s slow zone lasted 17.5 s for the player inside.
- **Test pipe:** a scripted `stick` does not walk a client (no x/z change; the view
  drops a little), and afterwards a launch was blocked at once (the vertical move test
  failed every frame). Don't use `stick` on clients in these scenarios.
- Not done: simulants (the host would apply zones to the chrs it runs), visuals.

### Open

- **N-Bomb damage online:** every PC runs nbomb_inflict_damage for every
  character in the dome. Does a remote player get hit once (by its own PC) or
  several times (once from each PC, like the old poison bug)? This needs a
  probe before relying on it; for our own effects the damage pass is replaced
  anyway.
- What decides whether the Explosion message carries a storm (sub_822AFA30's
  branch to sub_82162B28).
- Whether nbomb_create_storm can be called from our code at any time (sound
  handles, room lists).
- Smoke's XBLA address and whether it syncs (probably not: draw it per PC).

---

## What the four probes add up to

| Probe | Result | Needs to work | Cost |
|---|---|---|---|
| 1 Custom message | Feasible: ride on the Lift call message, 3 hooks | in-game probe: topology, magic, size | small-medium |
| 5 Function slots | Feasible: one shared bit + a native table | one equip hook | small |
| 2 Vertical/gravity | Feasible: +128 speed and a gravity hook at 0x821039C0 | launch probe (snap), fall-death timer | small |
| 3 Zones | Feasible: self-applied effects already proven; sync via 1, sticky objects or the N-Bomb storm | N-Bomb online probe | medium (depends on 1) |

A good order for the in-game probes when the PC is free: 1 (one message each
way, logged on 3 copies), then 2 (a launch and a gravity change), then the
N-Bomb probe for 3. Probe 5 needs no probe of its own: it is tested with the
first new custom weapon.

---

## Status effects: control of the victim (14) and health links (15)

### In-game result (2026-12-20): WORKS (`src/pd_status.h`, scenario `status-probe`)

An effect on a player is a packet (pd_net_msg.h channel 4, the target by gamertag) that
the target's own PC applies; its timers run on the unscaled clock.

| Effect | How | Result |
|---|---|---|
| Invert | the mouse look step's degrees per count times -1 (perfect_dark_app.h) | the same `mouse 100 0` turned -8° inverted, +8° after |
| Jam | hook at 0x820F4190 (the input step's call to bgun_tick_gameplay, r3 = the trigger): r3 = 0. That call also sends the shots to the other PCs, so none go out | the clip stayed 8 with the trigger held; after the jam a pull fired (8 -> 7) |
| Blind | a white overlay over the picture (DrawStatusBlind), full for the first half, then fading | on/off on time in the log; `shot` captures only the game's picture, so its look is for the hands-on |
| Shield | chr_set_shield (as Chronos' stolen time); life steal = this sent to the shooter's PC | 0 -> 2 |

Not covered: a gamepad's stick look (Invert is the mouse only), simulants.

---

## Player size (9)

### In-game result (2026-12-20): WORKS (pd_status.h kSize, scenarios `size-probe`, `size-hit`)

A size is a status packet that EVERY PC applies (main.cpp PdSizeTick): each scales that
player's model (chr+0x20 = the model, model+0x14 = its scale, 0.1 for a normal player),
re-set every frame from the normal scale captured when the model appears (a respawn
gives a new model); the player's own PC also scales its eye height (player+6636, 159).

- Seen from the host: the client drawn at half and 1.5 times its size, standing on the
  floor (screenshots size-small / size-big).
- **The hitbox follows the model:** a level shot at a normal player's head height hit
  at normal size and MISSED the half-size client; a shot at the small model's chest hit.
- **The synced position does not:** other PCs keep a shrunk player's prop at the normal
  eye height (the eye height is local to its own PC), so anything that aims at the prop
  (simulants, auto-aim, `aimat`) aims over a small player's head, and the name tag stays
  at the normal height.

## Light and darkness (10)

### In-game result (2026-12-20): a blackout zone WORKS (pd_zones.h kDark, scenario `dark-probe`)

`room_set_lights_on(room, on)` is **sub_821524B0** (N64 dlights.c; found by its two
markers, the 34-byte light records and `ori 0x2000`). It sets each healthy light of the
room on or off, sets or clears ROOMFLAG_LIGHTSOFF (0x2000) and sets
ROOMFLAG_LIGHTS_DIRTY (0x100). It is a leaf function, safe to call from a tick.

The rooms are `g_Rooms` (pointer at 0x82629620), 140 bytes each. The layout was read in
game and differs from the N64 struct room:

| Offset | Field |
|---|---|
| +0 | flags (u16) |
| +8 | light count (s8) |
| +10 | first light (s16; -1 when the room has none) |
| +0x18 | bbmin (f32 x y z) |
| +0x24 | bbmax (f32 x y z) |
| +0x30 | centre (f32 x y z) |

The lights are the 34-byte records at the pointer 0x82629610. The room count is
g_Vars+1244.

A dark zone is a zone of type 4 (zones already reach every PC and age on real time).
Every PC, every frame (PdDarkZonesTick), switches off the rooms whose box the zone's
circle touches (and whose height overlaps the zone's), and switches back on only the
rooms IT switched off, once no dark zone touches them. A room that was already dark
(from a light switch or shot lights) stays dark.

- **Felicity, radius 300 around room 15:** rooms 12-15 went dark on both PCs at the same
  moment and came back 6 s later. Screenshots dark-before / dark-during / dark-after:
  near black during, identical to before afterwards.
- **Darker than a light switch:** pd_dark_room_visibility (0.37) leaves a switched-off
  room dim but visible, yet the blackout is close to pure black (only the name tag, the
  crosshair and the HUD show). Room 15 has no lights of its own (count 0). The floor
  hook is in lights_set_for_room (0x821519EC), and those rooms may not go through it.
  To look at in the hands-on: is pure black wanted for a weapon? If not, a dim floor of
  its own.

### Open

- Flicker (room_set_lights_faulty) and the flash (room_flash_lighting, likely
  sub_821548A8, which the N-Bomb uses) are not tried yet.
- Night vision and IR in a blacked-out room: not tried. The thermal (Longshot) view should
  still see players.

## Chain hits (8)

### In-game result (2026-12-20): WORKS (pd_status.h kDamage, main.cpp PdChainHit, scenario `chain-probe`)

A chain hit is built on a new status type, **kDamage**: `amount` damage at once on the
target's own PC, credited to the `owner` gamertag the packet now carries (an optional
field after the target, so the older packets still decode).

PdChainHit(first, radius, damage, jumps) starts from the player that was hit. It jumps
to the closest other living player within `radius`, then from that player to the next,
up to `jumps` times. It never jumps to the shooter or back into the chain. Each jump
does 0.7 of the one before it.

The damage goes through **PdDamageOwnPlayer**, now shared with the zones' hurt. It calls
chr_damage_by_dizziness on the thread's REAL context with the stack pointer moved
under scratch memory (a death runs our hooks).

| Case | Result |
|---|---|
| Host 300 from the client, radius 500, damage 1 | one jump; the client's PC: health 1.000 -> 0.875 (**1 damage = 1/8 of full health**) |
| Radius 100 | no jump |
| Damage 50 | the client dies; both PCs count the kill for Zqhost (config +36 kill counts); no crash |

### Open

- No visual yet: the arc between the players. The Carom LX's beams are drawn per PC, so
  the chain's points would go in the packet (or every PC works out the same chain).
- Simulants in the chain (the host runs them): not done.

## Sounds at a point (12)

### In-game result (2026-12-20): WORKS in the log (`src/pd_sound.h`, main.cpp PdPlaySoundAt, scenario `sound-probe`); the sound itself is for the hands-on

`ps_create` is **sub_8222B0E8** (N64 propsnd.c, 91 callers). It takes 15 arguments:

- r3 handle, r4 prop, r5 sound, r6/r7 -1, r8/r9 flags, r10 type;
- on the stack: pos at 84(r1), vol in f1, rooms at 100(r1), room at 108(r1);
- distances in f2-f4 (-1 for the sound's own).

It returns the sound slot's id (s16; -1 = none). The entries are 120 bytes at
*0x82643B68, 30 or 40 of them. A bullet's impact (sub_821F8A50) plays its ricochet with
prop 0, a point and its rooms. sub_8222A4C8 picks one of the ricochets 0x80B0-0x80B5.

A sound for every PC is a packet on channel 5, {u16 sound, f32 x y z}. Each PC finds the
point's rooms (RicoRoomsAt) and calls ps_create on the real context.

- Three ricochets at the client, at a point 200 to its side, and at the host: both PCs
  played each one (slot id 8, reused once a sound ended) at the same point.
- **Hands-on:** do they fade with distance, come from the right side, and sound muffled
  through walls? (Scripted copies are muted.)

### Open

- A table of useful sound numbers (footsteps, gunshots, a reload) for decoys (13).
- Sounds that follow a prop (r4 = the prop, no pos) for something moving.

## Smoke (11)

### In-game result (2026-12-20): WORKS (`src/pd_smoke.h`, main.cpp PdSmokeAt, scenario `smoke-probe`)

`smoke_create_simple(pos, rooms, type)` is **sub_821601C0** (a jump to smoke_create
sub_8215FC78; explosion_create calls it with prop+8, prop+58 and the explosion type's
smoke byte). Smoke is only drawn, and each PC makes its own. Smoke for every PC is a
packet on channel 6, {u8 type, f32 x y z}. Each PC finds the point's rooms and calls it
on the real context.

The tables:

- 60 smokes of 1612 bytes (count at 0x8262E2C8, the array's pointer at 0x8262E2CC);
- the smoke types: 36-byte rows at 0x825CD3E8.

In a type's row, u16 +0 looks like the lifetime in 60ths, and the bytes at +12 are the
colour (RGBA). From the table and the screenshots (smoke-NN, 150 in front of the host):

| Type | Lifetime | Colour | Look |
|---|---|---|---|
| 1, 2 | 220 | dark / mid grey | small puffs |
| 3 | 280 | light grey | a pale plume rising from the point |
| 4, 5, 6 | 280-380 | dark grey | bigger and bigger: **6 fills a corridor** (players hidden) |
| 10 | 900 (15 s) | dark grey | the longest: a haze over the whole corridor |
| 7-9, 11-19 | 12-60 | white, yellow, fire colours | short sparks and impact puffs |
| 20-22 | 180-220 | | not looked at closely |

- Both PCs made every type at the same point. In the client's view of type 6 the host
  is hidden; **the name tag shows through the smoke**.

### Open

- Name tags: a smoke weapon needs them hidden while the line of sight crosses the smoke.
- Simulants and auto-aim: does smoke block their sight? Probably not (the game's smoke
  is only drawn).
- Looked at in the hands-on: types 5/6/10 as a smoke screen, and how long they last.

## Doors (17)

### In-game result (2026-12-20): a seal zone WORKS (pd_zones.h kSeal, main.cpp PdSealZonesTick, scenario `seal-probe`)

A door is its setup object, used in place. The setup list's pointer is 0x82643838; the
walk uses setup_get_cmd_length sub_821FD198, and door entries are 0xDC bytes apart, as on
the N64. The fields, checked in game:

| Offset | Field |
|---|---|
| +3 | type (1 = door) |
| +0x14 | the prop (pos at prop+8) |
| +0x40 | flags: 0x4000 appeared when Use met a locked door, 0x200 when it opened |
| +0x70 | doorflags (u16) |
| +0x74 | keyflags |
| +0x7C | frac (0 shut, rising as it opens) |
| +0x84 | **mode** (s8, 1 = opening, back to 0 once fully open at frac 100; one byte before the N64 struct's) |
| +0xC0 | the time it was opened |
| +0xC8 | a frame counter |

Felicity has 19 doors; some pairs stand open at frac 0, others are shut Use doors.

A seal zone (zone type 5) locks the doors within its radius on every PC: it gives them a
key no one holds (keyflags | 0x80000000). When the zone ends, each PC puts back the keys
the doors had.

- Felicity's double door at x -1431, z 294, Use from 114 in front:
  - **sealed**: Use left it shut (screenshot seal-1);
  - **after the zone**: Use opened it (seal-2). Mode 0 -> 1 and frac rising **on both
    PCs at the same moment: the game syncs a door's opening**.

### Open

- An open door is not closed by a seal. Closing it needs door_activate (not found yet),
  and closing must also sync.
- Automatic doors (doorflags 0x84 on Felicity) and simulants opening doors: not tried
  with a seal.
- Forcing a door open from afar ("breach"): door_activate again.

## Decoys (13): radar blips

### In-game result (2026-12-20): WORKS (pd_zones.h kBlip, main.cpp PdRadarDecoys, hook PdHookRadarDecoys, scenario `blip-probe`)

The radar is **sub_821F5D10**. It draws each dot with **radar_draw_dot sub_821F5A20**:

- r3 gdl, r4 the prop or 0, r5 the dot's offset from this PC's player, r6 the colour,
  r7 3;
- it returns the gdl.

A player's dot without teams is 0x00FF0000; with teams it is the team's colour. The
radar's last call draws this PC's own dot. A hook just after it (**0x821F6314**, r3 = the
gdl, the radar's frame still in place) adds one dot per decoy zone (zone type 6), on the
real context.

- The host placed a blip zone where the client stood, then the client moved away. While
  the zone lasted, both PCs' radars showed an extra dot at the old spot. When it ended,
  the dot went away (enlarged crops of blip-0..3 and client-blip-1/3).

### Open

- A decoy body (a character model drawn with no character behind it) is still open,
  and is the same problem as an afterimage for echoes (16).
- A blip that moves: zones stand still. A moving decoy would update its position (a
  new packet) or follow a path.

## Homing (7)

### In-game result (2026-12-20): WORKS on crossbow bolts (main.cpp PdHomingSteer, TEMP_HOMING, scenario `homing-probe`)

Every PC simulates its own copy of every bolt, at the same prop and object addresses.
So every PC can steer its copy with the same rule toward the same player, and no
message is needed once the PCs agree on the target.

A flying bolt is a weapon prop (prop list g_Vars+1376, next +32) with no parent whose
object is weapon 86. While it flies, **obj+0x48 points to its projectile record**, with
the **velocity at +4/+8/+0xC** in units a frame (about 100 for a crossbow bolt; +0
holds 5, +0x10 0x80000000). The pointer is 0 once the bolt is stuck.

PdHomingSteer turns the velocity toward the target's chest by at most `turn` degrees a
frame (a step along the great circle), at a set speed.

The test was in Felicity's room 15 corridor: the host 217 from the client, aiming 20°
to the side.

| Case | Result |
|---|---|
| No homing | the bolt passed 85 from the client and stuck in the wall beyond; health 1.0 |
| Homing, 8°/frame, speed 30 | the bolt turned onto the client, **on both PCs along the same path (within a unit)**; the client's health 1.0 -> 0.75 |

- **The shooter's PC decides the hit:** the damage reached the client while its own copy
  of the bolt was still 85 away.
- Placement matters: a bounding box is not an open room. In room 13 a wall stood between
  the two, and the bolt hit it next to the host.

- **Seen from the target's PC (mechanics-handson, the host as the target):** the hit
  still came from the shooter's PC (a 30-unit knockback), but on the target's own PC
  the bolt turned sharply about 55 from the player, flew on behind and stuck in a wall.
  A homing bolt weapon would hide this, e.g. by removing the bolt on the target's PC
  once it is close.

### The game's own homing rocket (TEMP_ROCKET, scenario `rocket-probe`, 2026-12-20)

The Rocket Launcher's 2nd function already homes (N64 propobj.c "Handle homing
rockets"): the fired object is weapon 0x54 (plain rockets 0x53), and its projectile
record keeps the target at **+0xE8 (targetprop)**, set at firing from the shooter's lock
(trackedprops[0]). Each frame the rocket's velocity AND its model turn toward the
target's prop position (a smooth controller), but only for weapon object 0x54.

- **The lock needs aim mode:** sight.c copies the looked-at prop into the lock only
  while the sight is on (the aim button held). Facing the client without aiming fired
  a 0x54 rocket with no target, which flew straight.
- Locked (aim held 2.5 s, then fired 15° to the side), in Felicity's corridor at 217:

| PC | Target at +0xE8 | Path |
|---|---|---|
| host (shooter) | the client's prop | curved onto the client, passed it at 52, turned back; exploded ~95 from it |
| client (target) | **0 (none)** | **the same curve**, within 5-15 units, while its velocity field stayed at the launch value |

- **Rockets are not simulated on each PC, unlike bolts:** the other PCs' copy is moved
  by the shooter's updates (its own velocity never changes). So steering a rocket on
  the shooter's PC alone is enough, and the target sees the true path: no swerve.
- The client died from the blast, the kill credited to the host on its PC; the host
  lost about 0.39 health from its own blast (~300 away).

What this gives a custom weapon: a homing projectile can be a rocket (0x54 with +0xE8
set on the shooter's PC, the lock from aim mode, or set by our code), flown by the
game and seen right everywhere. Bolts still need PdHomingSteer on every PC.

### Open

- Other powered projectiles (grenade launcher, Devastator, Slayer): network-moved like
  rockets, or simulated like bolts? The same probe with a different weapon object.
- Whether our code can set +0xE8 on a plain rocket (0x53) or another object and have it
  home: the steering checks weapon number 0x54, so that needs a hook on the check.
- How the slow homing bolt looks: hands-on.

---

## Drone (a weapon idea, 2026-12-20): a flying Laptop sentry (TEMP_DRONE, `src/pd_drone.h`, scenarios `drone-probe`, `drone-hit`)

The idea, from the user: a drone that patrols by zipping between points, locks onto a
player who comes close, follows them (slower than a running player) firing a weak laser,
patrols again where it lost them, can be shot down (tough), one per player; maybe a 2nd
function where it follows its owner and attacks others.

### The carrier: the Laptop Gun's sentry

The sentry (an autogun object, type 13, `OBJFLAG_THROWNLAPTOP` 0x00080000) already has
most of a drone: one per player (laptop_deploy blows up the old one), its own targeting and
aim (only the owner's copy picks a target; the other copies follow its aim and firing), a
lock range (`aimdist` +0x84) and damage (+0x4C, destroyed at maxdamage +0x4E, 1000 from
laptop_deploy). Levels place their own autoguns (Felicity has three): a drone is a thrown
one.

### Results

| Question | Answer |
|---|---|
| Move it | Set prop->pos, then `obj_onmoved(obj, 1, 1)` = **sub_822123D0** (found by its (1,1)/(0,1) callers; it calls obj_detect_rooms sub_821FD838, which finds the rooms from the position). On the real context. Works on every PC; rooms follow. |
| Sync | The owner's PC sends each move {owner gamertag, point, speed, snap} (pd_net_msg.h channel 7); every PC moves its copy in a straight line at that speed. Both PCs' copies were at the same points within a unit, firing state included. |
| Naming | **The owner bits (obj+0x40 >> 28) are the owner's player number ON THAT PC** (the host's sentry: slot 0 on the host, 1 on the client). The Remote Turret note "the same on every PC" was wrong. A drone is named by its owner's gamertag. |
| Thrown physics | Not synced: the client's sentry landed at once on its PC, while the host's copy kept flying, fell through the floor and out of the level. Fix: on the first move, end the copy's flight as obj_free_projectile does (record flags \|= 0x80000000 PROJECTILEFLAG_FREE, obj+0x48 = 0, hidden &= ~0x80). |
| Patrol zips | Random points within a radius, kept only if RicoFindWallVisible finds no wall on the line (and 40 past it): every zip stayed in the corridor. |
| Lock | The game's targeting, with `aimdist` as the lock range. **XBLA skips the range test once the sentry has seen a target (flag 0x20000000) or been damaged (0x40000000), unless 0x80000000 (4J's) is set**: without it the lock is never lost; clearing "seen" instead keeps the gun asleep (it locked only after ~6 s). With 0x80000000 \| 0x08000000 (3DRANGE) set every frame: locked at once at 105 away (range 500), lost when the target died or was moved ~1300 away. |
| Its own bullets | Deadly: they killed a player with shield 8 in ~0.2 s. Switched off by a hook at **0x82207B08** (autogun_tick, before the owner sends aim + firing; r31 = the object): firing = 0 on the owner, and the copies stay quiet too. The lock still works. The drone's weak laser is then ours (Carom LX beams between two points on every PC + pd_status kDamage credited to the owner: both proven, not tried on the drone yet). |
| Chase | At 4 units a frame, 150 from the target, 40 above its eyes. A running player covers ~6 a frame (180 in half a second, `track`), so outrunning works; Felicity's corridor ended before the gap opened, so the lock was lost by the teleport. |
| Shot down | On the floor: each Falcon hit = **1 damage, on the shooter's copy only** (the owner's copy stayed 0: not synced), so maxdamage 1000 is ~1000 Falcon hits; +0x4E sets it. **In the air: no shot registered** (32 shots, aims swept 0-75 above the position). Open. |
| Look | The model is drawn ~18-58 above the prop position (the position is under it) and looks spread out seen from below. With the landed rotation or an identity one the picture was the same. |

### Open / for the implementation

- Hits on a flying sentry: unconfirmed. Without them, the drone's toughness can be ours: on
  the shooter's PC each shot (Carom's fire-time ray) tested against a sphere at the drone,
  hits sent to the owner, who keeps the hit points and destroys it (prop_explode) for
  everyone.
- The laser: a Carom-style beam from the drone to its target on every PC, damage with
  kDamage (owner credited) at a slow rate, only with a clear line (RicoFindWallVisible).
- The 2nd function (follow the owner, attack others): the same moves with the owner as
  the goal; the sentry's `targetteam` (+0xA8) already excludes the owner.
- A drone model (the sentry's looks like a laptop on a pole), and whether the remote
  copies' gun turns right in the air.
