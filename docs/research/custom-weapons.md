# Custom weapons research

Research for four planned custom weapons, in priority order: **Ricochet Laser >
Remote Turret > Push Gun > Slow Gun**. Nothing here is implemented: this
document records what each weapon needs, what the game already does online,
and which hooks a weapon's implementation will use.

How the answers were found:

- **Statically:** from the game's code, using `tools/re` and the N64 decomp.
- **At runtime:** from test rounds T0–T7 on 2–3 game copies, driven by the test
  pipe scenarios `research-*`, now in `tools/debug-bank/weapon-research-scenarios/`
  (they need the probes back to run).
- **Probes:** the logging and experiment code (`TEMP_RESEARCH`) is in
  `tools/debug-bank/weapon-research.cpp`.

Each address below is marked **(verified)** when the game's code or a test showed
it, or **(guess)** otherwise.

## What all four weapons share

**Who decides a hit online.** Gunfire is decided on the shooter's PC:

- `chr_damage` (sub_82128200) runs there only.
- For a player victim it calls the player-hit function **sub_821274A0**, which
  applies the hit (health, knockback) and sends it.
- On the victim's PC (and every other PC) the network handlers sub_822AE858 /
  sub_822AEA98 call the same sub_821274A0 with the message's values (verified,
  T1/T2).

**What a hit message carries.** The message has:

- the two players (XUIDs at +112/+120, mapped to player numbers);
- two floats (+128/+132; for a Laser hit 0.1/0.25 on the shooter's PC, 0.094/0.25
  on the victim's);
- four bytes (+136..+139; zero for Laser and punch).

There is **no weapon number** in it (verified). sub_821274A0 works out the knockback
direction itself and adds `bondshotspeed += direction * 0.75` to the current
player (0x821277D4).

**Melee is different.** A punch runs `chr_damage` again on the victim's PC (with
the attacker's gset), so Unarmed's Disarm (FUNCFLAG_DISARM -> `bgun_disarm`
sub_8217FED0) works online (verified, T2: the victim ended up unarmed).

**Every PC recomputes a remote player's gunfire.** `shot_create` (sub_821FC8C0)
runs on every PC for every player's shot. XBLA builds a remote shot from the
hand's position (`sub_8217C1E0`) and the replicated view angles, so it is about
30 units and up to a degree off the shooter's own shot. Only the shooter's PC
applies damage (verified, T0/T3).

**The prop hit test only sees props on the current player's screen.**
`shot_calculate_hits` loops over `g_Vars.onscreenprops`
(N64 prop.c ~730; verified by the code). A shot (or a bounce) cannot hit a player
the shooter can't see.

**A direct hit works anywhere.** `chr_damage_by_laser` sub_8212DDE0(chr r3,
damage f1, vector r5, gset r6, attacker prop r7; shield on, hit part 200)
called on the shooter's PC:

- reaches the victim's PC;
- kills it there;
- gives the shooter the frag, even when the victim is off screen and 8500 units
  away (verified, T3: "Killed Zqclient2" on the shooter's HUD).

**Player numbers.** Each PC puts its own player first (players[0]), and the
others follow the join order, so the same number means different players on
different PCs. Test scripts name players by gamertag instead.

**ABI note.** A float argument takes a GPR slot: in `chr_damage(chr, f1 damage,
vector, ...)` the vector is in r5, not r4 (verified).

## Ricochet Laser (highest priority)

**Design:**

- Laser shots bounce off walls a configurable number of times.
- Each bounce raises the damage, and a hit after N bounces kills outright.
- The beam has its own colour.
- The secondary is the Stream, also bouncing.

### Findings

| Question | Answer |
|---|---|
| Where to bounce | `shot_create` sub_821FC8C0 right after its `shot_calculate_hits` call (0x821FC9B8): gunpos3d at 144(r1), gundir3d at 112(r1), hand in r31 (verified, probe A3). |
| Wall point and normal | `cd_test_los_oobok_findclosest_autoflags` sub_820E4E88 + `cd_get_obstacle_pos` sub_820DDDC0 + `cd_get_obstacle_normal` sub_820E7070 (as the Detonator's scorch fix). Floor normal came back (0, 1, 0) (verified). |
| Re-firing through the game | A second `shot_calculate_hits` sub_821FBAA8 (r3 hand, r4 1, r5/r6 camera-space pos/dir, r7/r8 world pos/dir, r9 0, f1 4294836224, stack 84 cheap) **hit the on-screen victim** with the bounce direction as its vector, and the knockback reached the victim's PC (verified, T2/T4). Camera-space copies: `sub_8214B718` (world->camera matrix, player+5992), `sub_822431A8` (transform point), `sub_822430C0` (rotate vector) (verified). It moves the hand's hit position (`bgun_set_hit_pos` sub_821776F0: player+3004 / +4960), so save and restore it. |
| Bounces at off-screen players | Not possible through `shot_calculate_hits` (on-screen props only). Use our own segment-vs-player test + `chr_damage_by_laser` (verified kill and credit, T3). |
| Damage per bounce, one-hit kill | `chr_damage`'s damage (f1) can be scaled for tagged hits (probe, verified); `chr_damage_by_laser` takes the damage directly; damage 100 killed (verified). N64 note: a shield absorbs a whole hit (any shield hit sets damage 0), so a "kill after N bounces" against a shielded player needs two hits or a no-shield call (`chr_damage_by_dizziness` sub_8212DD90 skips the shield) (guess, not tested). |
| Other PCs' view | Each PC recomputes the shooter's shot (above), so each PC can bounce it and draw the bounce itself; positions differ by ~30–50 units (verified, T3). Damage only on the shooter's PC. |
| Bounce tracer | Crossbow-bolt trail pool `g_BoltBeams` 0x8262E958 (8 × 48 B: +0 owner, -1 = free; +5 tick mode, 1 = automatic; +20 head; +32 tail; +44 speed), drawn by `boltbeams_render` sub_821844F0 with the laser texture; a slot set to automatic shrinks and frees itself (verified in code). **Seen by eye, but unreliable** (user hands-on check, 2026-11-25): the bounce shows on the shooter's screen and on the other PC, but it is thinner than the Laser beam and vanishes from some viewpoints. Walking changes it even at the same view angles. Likely cause (guess): the bolt trail is a flat, narrow strip made for crossbow bolts, not a strip that turns to face the camera like the Laser beam, so seen edge-on it disappears. For the weapon, draw bounces as real Laser beams instead: a beam from the multiplayer fireslot pool (`g_Fireslots`, N64 bondgun.c `bgun_allocate_fireslot`) or our own `beam_render` call per segment. The bolt trail stays as a fallback (two crossed strips, or a wider one). |
| Colour | `beam_render` sub_82182A30: RGBA written at 0x82182BB4 (r25), branches join at 0x82182C90 (r29 = beam, weapon at +1: 29 Laser, -2 Stream); setting the RGB there **turns the Laser beam green** (verified, T8 screenshot of the Stream). The bolt trail's colours are r7/r10 at 0x82184554 (0xAFAFFF00/0xAFAFFF7F) (verified in code). Every PC draws every player's beams through it, so a tint shows everywhere. |
| Stream | Same path, range 300 (constant 300.0 at 0x82000B08), many shots per second: each needs its own bounce test. |

### Implementation outline

1. **Registry entry.** Add the Ricochet Laser to `pd_custom_weapons.h` (base 29,
   a borrowed number such as 0x52). `AsBase` at the Laser checks in
   `beam_render` and in `shot_calculate_hits` (the `laserstream` test).
2. **Settings (host blob, like 'XBOW'):** bounce count, damage growth, kill-after-N.
3. **Hook at 0x821FC9B8, for every PC.** If the shot is this weapon's:
   - walk up to N bounces with the line test;
   - draw each segment as a Laser beam (fireslot beam or our own `beam_render` call; the bolt trail is too thin, see Bounce tracer);
   - only on the shooter's PC (players[0] fired), test each segment against
     every player and apply `chr_damage_by_laser` with the bounce's damage;
   - the first segment is the game's own shot, so let the game damage it.
4. **Tint:** hook 0x82182C90 (beam) and 0x82184554 (bounce trails), keyed by
   the custom weapon number.

**Feasibility: high. Difficulty: ★★★☆☆** (lower than estimated: no network
code is needed).

### Implementation notes (branch ricochet-laser, 2026-11-25): the Carom LX

The weapon is named the **Carom LX** (a carom: a shot that rebounds, in billiards).

Findings from the user's hands-on checks, after the first build:

- **Walls must be found as bullets find them.** The collision geometry (`cd_*`)
  stops below high walls and ceilings nobody can reach: shots there made sparks
  but no bounce (54 of ~200 pulses in one session). Bullets test each room's
  VISIBLE triangles: `portal_find_rooms` sub_820DC1A8(from, to, fromrooms,
  finalrooms, crossed, 30) for the rooms the line crosses, then
  `bg_test_hit_in_room` sub_820D4DC8(from, to, room, &hitthing) (hitthing +0 the
  point, +0x0C the surface normal). Each bounce now uses that test, starting in
  the room of the wall it left; the collision test is only a fallback.
  `RicoFindWallVisible` in main.cpp.
- **The first bounce starts at the game's own hit point**, the hand's hit
  position (hand +1372: player+3004 / +4960), where the beam ends and the sparks
  are.
- **Hits are tested as the streak travels, not when the shot is fired.** A third
  bounce arrives ~0.25 s after the shot, so a player walking into it was visibly
  hit for nothing. Each frame (from the player input step) the stretch a pulse's
  streak newly covered is tested against the players where they are then; a hit
  ends the streak there and drops the shot's later bounces. The Stream (whole
  beams for 2 frames) is still tested at once.
- **Sparks at each bounce**: `sparks_create` sub_8215CD58(room, prop 0, position,
  direction, normal, type 0), when the streak reaches the wall.
- **The red beam looked thin**: the Laser texture's glow is blue, which the red
  takes out, leaving the core. The game's other beam textures were thinner
  still. The beams are drawn wider instead (`pd_rico_beam_width`, default 200%;
  f29 at 0x82182C90 is the width).
- **The muzzle flash** is a part of the gun model drawn in the OPAQUE list as
  texture x vertex colour (combine `FC121824 FF33FFFF`); XBLA's texture 0x0296 is
  green. Neither the render colour, a translucent-pass split nor changing the
  vertex colour at draw time reaches it (XBLA prepares the model when it loads).
  What works: the gun loader hook 0x82170524 (right after file_load_to_addr; r30
  = the file, r31 = the player) sets the flash's vertex colour in this equip's
  own copy of the file, found by the pattern {0xFEFEFEFF, 0, 0x05xxxxxx} (the
  loaded file's layout differs from the dump of 0x379). A real Mauler loads its
  file again and stays green. Other players see the Carom's flash green (the
  third-person model is shared with real Maulers).

Earlier notes:

Built as planned (`src/pd_ricochet.h`, toml section "Ricochet Laser"), with these
findings on the way:

- **Look:** weapon 0x52 is a Laser that looks like the Mauler. Its definition takes
  from the Mauler's the model files, equip animations, position and part visibility
  (+0x00..+0x13, +0x28..+0x43). The MP entry takes the Mauler's pickup model
  (+6..+9), and the third-person model hook sees 6 (verified).
  (A first version dropped the Mauler model's green flash with copied function
  definitions with `FUNCFLAG_NOMUZZLEFLASH`, 0x2000 at +0x10; it is now drawn
  red instead, see above.)
- **Laser checks mapped (verified):**
  - `bgun_create_fx` 0x82174E70 (r26);
  - hit sounds 0x82176C64 (r7) and 0x821772AC (r11);
  - `gset_populate` 0x821863D4 (r8);
  - `shot_calculate_hits` 0x821FBC0C (r10) and 0x821FC268 (r11);
  - `obj_hit` 0x82222608 (r11);
  - pickup sound 0x8220C614 (r4);
  - `beam_create_for_hand` 0x82182428 (r11).

  `bgun_update_laser` (0x82175810) is left out, because it moves the Laser model's
  own parts.
- **Beams:** a beam is 44 bytes. `beam_tick` = sub_82183688. `g_Fireslots` =
  0x8262E560 (48 B; beam at +4; chr+380 = fireslot). The Laser's `beam_create`
  values:
  - length capped at 10000, minimum 500;
  - speed 0.25 × length (4 frames to cross);
  - streak 0.6 × length (at most 3000);
  - `dist` starts negative.

  Bounce beams come from a pool of our own, drawn after `boltbeams_render` in the
  player render (0x820FC7A4, r3 = display list) with `beam_render(gdl, beam, 0, 0)`.
  This works on every PC, from any angle (verified).
- **Bug found and fixed, in all custom weapons:** four primary/secondary bit hooks
  ran after the game had already computed the bit's mask (`clrlwi` before
  `srawi`). As a result, a remote player's choice set the wrong bit on the other
  PCs, so the Stream replayed as pulses. They now run on the `clrlwi`
  (0x82107044, 0x82180BA0, 0x8217D2C0, 0x8217D49C). Remote PCs keep only the
  current weapon's bit of a remote player (vanilla).
- **Hits:** a player's health and shield are applied on that player's own PC. The
  shooter's copy of a remote chr does not change. Two `chr_damage_by_laser` calls
  kill through a shield (verified, test R3). Self-hits kill (verified).
- **Cost:** about 15–25 µs per shot (verified, test R4).
- **Arena note:** the stage 50 corridors have no ceiling collision, so floor
  bounces fly to the sky.

**Tests it will need:**

- 2–3 copies: bounces visible on every PC, from any angle (the bolt-trail tracer failed this);
- hits on and off screen;
- frag credit;
- damage growth and the kill-after-N rule;
- the Stream's cost per frame;
- `tp`/`face` scenarios like `research-ricochet2`.

## Remote Turret

**Design:**

- The primary throws a turret (like the Laptop sentry).
- The secondary switches the view to it, to aim and fire.
- Leaving the turret makes it explode.

### Findings

| Question | Answer |
|---|---|
| Deploy | `laptop_deploy` sub_8221E5C8 (returns the obj, r31 at 0x8221E934); callers: local throw sub_8217EEA8, replay of a remote throw sub_82170F28, bots sub_820CD218 (verified). Autogun fields as N64: yzero +96, ymaxleft/right +100/+104, yrot +108, xzero +116, xrot +120, maxspeed +128, firing +94, beam +156, target +164, ammo +169 (verified). |
| Online | Every PC makes its own copy; only the owner's copy has ammo and a target and does damage (RCP45, weapon 43). The other copies follow the owner's aim and firing (verified, T4). Landing spots differ by 200–300 units per PC (thrown physics are not synced). |
| Aim sync | `autogun_tick` = **sub_82206E58** (the object tick sub_82227B30 calls it for type 13 objects, 0x82228534) (verified). Online it computes goal angles on its stack (84(r1), 88(r1)); the owner SENDS them with the firing flag (sub_82290770 at 0x82207B6C), the copies RECEIVE them (sub_8228DBF0 at 0x822078E4); r18 != 0 = a receiving copy (verified). |
| Steering | Overriding the goals at 0x822078E8 and firing at 0x82207B08 on the owner: the owner's sentry turned and fired where told, **and the other PC's copy followed** (verified, T7). Goal 88(r1) lands in the +120 field, 84(r1) in +108. Skipping `autogun_tick` instead (T6) turned only the owner's copy.  User hands-on check (2026-11-25): the steered sentry turned to the set angle as soon as it stuck to the wall, and it fired at once, because the probe forces the firing flag every tick while steering is on. In the weapon, firing follows the controlling player's trigger. The sentry was also tinted: the tint probes colour every bolt trail, not only the Laser's, so a weapon's tint must check whose trail or beam it is. |
| Slayer view | `player_launch_slayer_rocket` = sub_820F9138: player+620 rocket, +16 vision mode (2), clears the vision devices at +196 (verified). The fly-by-wire rocket follows the same path on every PC (verified, T4). The Slayer branch steers a *projectile*, so a sentry needs its own camera hook (the call that places the camera at the rocket, `player_move_camera_from_pos_rooms` in N64 player_tick; XBLA address not found yet). |
| Explode on leaving | `prop_explode` sub_82205A18 on the owner's PC, as the Detonator does (verified in the crossbow mod). |

### Implementation outline

1. **Registry entry:** base 14 (Laptop Gun); primary = the deploy function.
2. **Secondary = "control":**
   - set a per-player state;
   - each tick, map the player's view angles to the sentry's goal angles
     (0x822078E8) and the trigger to its firing flag (0x82207B08);
   - the game syncs both.
3. **Camera:** a hook in the player's camera placement while controlling (the
   body stands still, as with the Slayer).
4. **Leaving:** `prop_explode` on the sentry.

**Feasibility: medium-high** (was low-medium). The sync works with no network code
of ours; the camera is the remaining unknown. **Difficulty: ★★★★☆.**

**Tests it will need:**

- the camera hook (by eye);
- angle mapping (the goals are relative to the sentry's `yzero`);
- remote copies following;
- the explosion on exit;
- what happens when the owner dies while controlling.

## Push Gun

**Design:**

- Shotgun-like, with a long wind-up.
- Little damage, strong knockback.
- The victim also becomes dizzy and drops its weapon.

### Findings

| Question | Answer |
|---|---|
| Knockback online | Arrives on the victim's own PC through sub_821274A0 (verified, T0: 0.75 for a Laser hit, capped at 1.5 for three Shotgun pellets; ~70 and ~250 units of slide). |
| Strength | Multiplying the 0.75 on the victim's PC (f0 at 0x821277D4) ×4 and raising the cap in `bmove_dampen_shotspeed` sub_820F2098 (f12 = 1.5 at 0x820F20CC) to 6: **~1000 units of slide** instead of ~80, even up a slope (verified, T5). The movement is horizontal only (no vertical launch). |
| Telling a Push Gun hit apart on the victim's PC | The message has no weapon number. Options: a damage value no other weapon uses (f1/f2 reach the victim scaled, e.g. 0.094/0.25 for a Laser hit); or make the Push Gun's shots melee-type, which replay `chr_damage` on the victim's PC with the gset (guess, not tested). |
| Drop the weapon | Vanilla Disarm works online for melee hits (verified, T2). For gunfire, `bgun_disarm` runs only on the shooter's PC (on the victim's copy, verified T2), so the victim's PC must do it, from the hit (same identification problem as above). `gset_has_function_flags` = sub_821866B8(gset, flag) (verified). |
| Dizziness | `gset_get_blur_amount` sub_82116010: 1000 online (250 offline); weapon 28 Tranquilizer 2000, 86 bolt 5000, 31 N-Bomb 100; only `chr_damage` calls it (verified). The crossbow's dizzy bolt reaches victims online (crossbow mod). |
| Recoil Jump secondary | Our own `bondshotspeed` (player+388/+396) on our own PC: nothing to sync (verified knockback moves the player). |
| Fall deaths | No fall damage; deaths from `GEOFLAG_DIE` floors or falling for 4 s (N64 bondwalk.c). Which arenas have such drops is still open. |

### Implementation outline

1. **Registry entry:** base 19 (Shotgun) or a melee-type function.
2. **Wind-up:** the Reaper's spin-up or the Mauler's charge (N64 `gs_barrelspeedfrac`
   / Mauler charge; XBLA addresses not looked up yet).
3. **On the victim's PC (hook in sub_821274A0)**, when the hit is a Push Gun hit:
   - scale the knockback and raise the cap for a moment;
   - drop the weapon (`bgun_disarm`);
   - add the dizziness.
4. **The open design choice:** how the victim's PC recognises the hit (a damage
   signature, or melee-type shots). This needs one test round.

**Feasibility: high. Difficulty: ★★★☆☆.**

**Tests it will need:**

- recognising the hit;
- slide distances;
- the drop;
- the dizziness;
- the Recoil Jump;
- pushes into the arenas' drops.

## Slow Gun

**Design:** the player who is hit is slowed for a long time, and it lasts through
death.

### Findings

| Question | Answer |
|---|---|
| Combat boost online | Per player on XBLA: player+7324 time left, +7328 on; `bgun_add_boost` sub_82178668 (cap 18000). The boosted player's move tick sub_820F4D40 doubles lvupdate240/60 (g_Vars+52/+56) and scales lvupdate60freal (+76) for that player only, putting them back at 0x820F56C4 (verified). Boost works online and the flag is visible on other PCs (verified, T2). |
| Hidden speed value | The walk speed functions sub_821030C0 / sub_821031C0 read the player config's u16 at +0x1C, speed × (v + 25) / 100, default 75 (verified). Poking 0 into the local config slowed walking to ~20–25 % (verified, T2). Each PC is config 0 for itself: 0x8264196C. |
| Slow clock | Scaling the local player's clock ×0.5 in the move tick (0x820F4DB0) halved walking (verified, T5) but **not the fire rate** (Reaper 19 vs 18 shots/s): the gun's timing uses something else, still to find. |
| Hit signal | Same as the Push Gun (no weapon number in the hit message). |
| Lasting through death | A timer of our own on the victim's PC; the respawn (sub_820FDA68) only clears poison and blur. |

### Implementation outline

1. **On the victim's PC**, when hit: set its own config +0x1C (walk speed), and/or
   scale its move-tick clock, for N seconds.
2. **Show it:** combat boost's screen effect, or a HUD timer.
3. **Fire rate (optional):** find the gun's clock.

**Feasibility: high. Difficulty: ★★☆☆☆** (walking); ★★★ with fire rate.

### Slow Gun: static research (branch slow-gun, 2026-11-28)

The weapon is built as **weapon 0x44** (name text 0x4CE3). It works like the **Mauler**
(base 6) and looks like the **DY357 Magnum** (look 8). Its secondary is the Mauler's
charge, which drains the whole clip. Everything below comes from the generated code and
the N64 decomp; none of it has been tested in game yet.

**Hit signal: the blur code.**
- At the end of `chr_damage` (0x8212A500-0x8212A558), the game works out a "blur code"
  for weapons with the dizzy function flag (512): Tranquilizer → 1, bolt (86) → 2,
  N-Bomb → 3.
- It passes the code as **r10** to **sub_822ABD68**, the network send of the hit
  (`bl` at 0x8212A598; r3 = r28, r4 = r26, f1/f2 = the damage values, gset in r22).
- On each receiving PC the code reaches the player-hit function sub_821274A0 as its
  stack byte. It is read at **0x821278C0** (`lbz r10,375(r1)`): values 1/2/3 add blur
  to chr+728 (r28 = the chr), any other value adds nothing.
- The shooter's own call (0x8212A760) passes r24 (= 0) there instead.
- **Plan A:** at 0x8212A598, a Slow Gun gset gets r10 = `0x40 | charge byte`. The
  charge byte is gset+2 (`maulercharge`, the charge × 10, 0-50). At 0x821278C4 the
  receivers read the marker and turn it back to 0.
- **Probe P1 (verified, 3 copies; logs host 274-275, client 231-232, client2 053-054):**
  - **The message keeps only 2 bits of the blur code.** 0x40 arrived as 0, 0x72 as 2,
    0x6B as 3.
  - **Only the victim's PC replays the hit.** A third PC logged nothing for hits on the
    other client.
  - The send's **r9** is the disarm flag (`gset_has_function_flags(gset, 0x400)`,
    FUNCFLAG_DISARM, at 0x8212A4FC). It travels too.
  - The game never sends disarm + a blur code, since only weapons 28/31/86 have blur
    codes. So the Slow Gun sends **disarm = 1 + blur code = its tier** (1 shot,
    2 part-charged, 3 full charge).
  - The victim's PC catches the pair at the **entry of sub_821274A0** (r10 = disarm,
    the blur code at 87(r1), r3/r4 = attacker/victim in its own numbering) and clears
    both before the game disarms or blurs anyone.
  - Result: all 5 marked hits arrived with the right tier on the right PC, and the
    Tranquilizer's code 1 arrived unchanged.

**Mauler checks (`cmplwi rX,6`).** Each one needs AsBase for 0x44 unless noted:

| Function | Site | Register | What it does |
|---|---|---|---|
| `gset_populate` sub_82186358 | 0x82186370 | r8 | Stores the charge × 10 in gset+2. r8 is also the Laser test at 0x821863D4. |
| `gset_get_damage` sub_821864A8 | 0x82186540 | r9 | Damage × (gset+2 / 3 + 1). |
| `bgun_tick_gameplay2` sub_8217CD40 | 0x8217CED0 | r11 | Calls `bgun_tick_mauler_charge` sub_82175F98. |
| sub_82179A40 (can fire again) | 0x82179C60 | r10 | Resets the charge after the shot. |
| sub_82179620 (shot sound) | 0x821799B4 | r10 | Lower pitch when charged (cosmetic). Check that r10 is dead. |
| `beam_create_for_hand` sub_821823A8 | 0x8218245C (r11), 0x821825F8 (r6) | | Beam type −3 − charge (green tracer textures). |
| `bgun_create_fx` sub_82174CC0 | **0x82174E38** | r26 | The switch that makes the tracer. The existing AsBase at 0x82174E70 sees only numbers above 28, so a Mauler-based weapon needs this earlier site. |
| gun renderer sub_821761F8 | | | Blends the gun's colour towards 0xFF00007F by charge × 50 (hand+572). The Slow Gun's tint goes here. |

**Charge (`bgun_tick_mauler_charge` sub_82175F98).**
- The loop runs per hand, with r31 = hand+572 (`mm_maulercharge`, a float that shares
  its place with `mm_lasertype`).
- loadedammo[0] = hand+544. Charging needs more than 1 round loaded.
- Each frame adds 0.05 × lvupdate60freal (f24), capped at 5.0 (f25).
- On each whole-number step, `loadedammo[0]--` runs at **0x821760A4**. The whole-clip
  drain goes there: keep the 0-5 scale and take ceil((loaded − 1) / (6 − level)) rounds
  per step, so that 20 rounds = 4 + 4 + 4 + 4 + 3 and the shot uses the last one.
- With the primary selected, the charge wears off at 0.005 per frame.

**Clocks.**
- The move tick sub_820F4D40 scales g_Vars+52/+56/+76 for a boosted player around the
  input step (`bl 0x820f2988` at 0x820F4DB0) and restores them at 0x820F56C4.
  Movement and stick look run inside that window.
- **The gun ticks elsewhere.** The per-hand tick sub_82174EC8 is called only from
  `bgun_tick_gameplay2` sub_8217CD40. That function is called only from the
  per-player function sub_820FC6E0 at **0x820FC798**, which also draws the bolt
  beams and the gun.
- So the fire-rate slow = scale the clock before 0x820FC798 and restore it at
  0x820FC79C. This covers firing, charging and the gun animations.
- Automatic fire uses lvupdate60freal (rpm × freal / 60); the recovery times count
  `stateframes`.

**Mouse look.**
- Online, the mouse turns through the port's own `OnMouseLookDelta`
  (src/perfect_dark_app.h). There, `net_look_theta_` / `net_look_verta_` add up
  dx/dy × step and are sent with the input.
- Slowing the mouse aim = scale `step` for the local player. No guest hook.

**Models.**
- DY357 Magnum first person: hi 0x37A, lo 0x4BD. The lo file links mesh **0x9DA**
  (texture 0x14BE, 7 groups: frame + 6 rounds); part 0 (link 0xFFFF) is the muzzle
  flash, drawn from the N64 display list.
- Third person: model 0xF8, file 0x34B, linking mesh 0x83C (textures include the
  flash 0x970).
- Borrowed model for the Slow Gun: **0x1A1** (MODEL_CHRDOORDECODER, scale 409). No
  weapon's third-person model and no MP pickup uses it; only the solo setups of
  dataDyne Extraction and the Institute place it.
- 0x13 (data uplink) is ruled out: Hack That Mac uses it.

### Slow Gun: implementation notes (branch slow-gun, 2026-11-28)

Built as planned: `src/pd_slow.h`, the toml section "The Slow Gun", and
`tools/models/make_slowgun.py`. All of this was verified in scripted tests R1-R4 and
C1-C3, except where noted.

**The weapon.**
- Weapon 0x44 works as the Mauler (base 6) and looks like the DY357 Magnum (look 8).
- Its two functions are copies of the Mauler's with `unk27 = -1` and `recoverytime60 =
  60`, so it fires once per ~1.25 s (with `unk27 >= 0` a new press fires after only
  `unk24 + unk25` frames), at half the damage.
- The Mauler checks listed above get AsBase, except `gset_get_damage`: a full Mauler
  charge multiplies the damage by about 18 and killed outright. A Slow Gun charge buys
  duration and blur instead.
- The charge drains the whole clip: each of the 5 steps takes its share at 0x821760A4,
  local hands only, since every PC also ticks its copies of the other players' guns.

**Tracers.**
- A Mauler shot's beams take the gun's weapon number. An unknown number gets
  `beam_render`'s orange texture, and a violet colour on orange came out pinkish red.
- So the Slow Gun's beams are noted at `beam_create` (the Carom LX's hooks) and get the
  Cyclone's number (11, the blue texture).
- They are drawn violet, opaque, and (1 + charge) times as wide.

**The hit.** Disarm + blur code, as found in P1 above, on the victim's PC only.

**The slow** (the victim's own PC):
- movement and stick aim: the move tick's clock, scaled at 0x820F4DB0;
- the gun: the clock is scaled around `bgun_tick_gameplay2` (0x820FC798 / 0x820FC79C);
- mouse aim: the port's mouse-look step;
- blur: chr+728 topped up.

The integer clocks keep their remainder from frame to frame, so a 50% clock alternates
1, 0, 1… Measured: walking 715 → 322 units, stick turning 156° → 78°, Reaper ~29 → ≤14
rounds/s. Mouse aim was not testable by script.

**Death.**
- The timer runs only while the player is alive (`player+224`), so a slow carries into
  the next life.
- Death ends the poison.

**Poison.**
- One tick a second: `chr_damage_by_dizziness` (sub_8212DD90), called from the player's
  input-step hook with the attacker's prop.
- 0.3 damage ≈ 3.75% of health; full health is about 8 damage units (`bondhealth`,
  player+228).
- A poison kill credits the shooter ("Killed Zqclient" on the shooter's HUD).
- The poison's own `chr_damage` sends a hit too; a flag keeps it from being marked as a
  new Slow Gun hit.

**Host rules.**
- Host blob "SLOW": 9 u16s (duration, full-charge factor, move/aim/fire %, two blur
  levels, poison seconds and damage).
- Joined PCs use the host's rules (R4: the host's 20 s over a client's own 5).

**The tint.**
- Only the victim's PC gets the hit, so each PC marks a slowed player itself from its
  replay of every shot.
- At 0x821FC9B8, r3 is **not** the prop hit (it was 0 for a hit). The mark comes from
  a capsule test from the shot's start (144(r1)) to the game's hit point (hand+1372),
  skipping the shooter.
- The overlay is added in the prop colour hook (0x821E1900) for player props (type 6).
- All three PCs marked the right player.

**Model.**
- The Magnum's first-person cylinder is the vertices of bone 34 (the hammer is bone 38).
- The third-person mesh is rigid: x along the barrel (muzzle at -120), y the width,
  z the height.
- The first-person flash names its texture in its display list (`C0580004` + number):
  the Magnum's 0x39B becomes the Mauler's green 0x85E. The third-person `chrgunfire`
  texconfig becomes 0x96F.
- The Magnum's grip panels are grey in the texture, so a rectangle of the atlas is
  recoloured.
- A pistol's muzzle flash lasts too short for the scripted screenshots, the real
  Magnum's too, so the flash colour was not seen in a test.

**Polish (user's hands-on #1 and #2): a Magnum underneath, named Chronos.**
- Base 8 (the Magnum's animations, ammo and behaviour). The Mauler checks that drive the
  charge see it as a Mauler (`PdHookSlowAsMauler`).
- The tracer is a Laser beam (number 29: the Laser's texture and streak) in violet,
  200% wide.
- The shot starts at the model's MODELPART_GUN_MUZZLEPOS, part 50, which moves with the
  longer barrel. On the Magnum, part 55 is HOLDPOS, the frame's bone.
- Violet flash textures in slots 0xD09/0xD0A.
- Dizziness:
  - blur 3000/5000;
  - `bondbreathing` held up (player+416, verified by reading it back);
  - a sway through the port's mouse-look path (`PerfectDarkApp::AddLookTurn`).
- The Magnum shot fires about 200 ms after the trigger (its hammer animation).

**Temporal effects (round 3; slow-chronos, 3 copies, all verified in logs):**
- **Time debt:** a hit while slowed adds its time (up to 60 s) and a stack; each stack
  takes 10% more speed (floor 15%). Logged 15 → 28.6 → 42.3 s, stacks 1-3.
- **Time's up:** the 3rd stack kills through `chr_damage_by_dizziness` (damage 100,
  attacker's prop). "Killed Zqclient" on the shooter's HUD.
- **Aged clip:** both hands' `loadedammo` → 0 on the victim's PC, so the gun reloads from
  its reserve.
- **Rewind:** the victim's PC remembers its own positions every frame (up to 10 s; a death
  clears the history). A full charge teleports it 3 s back with the test tools'
  `TestTeleport`, plus one frame of static (visionmode 3). The landing spot matched the
  victim's own track 180 frames earlier.
- **Stolen time:** the shooter's PC calls `bgun_add_boost` sub_82178668(60ths) from its
  own player tick: 3 s per hit, 8 s per full charge. It works on `g_Vars.currentplayer`;
  online it also takes a network path (`g_Vars+1340`). The host's boost was on, as seen
  in `pos`.

**Balance and polish (round 4; the user's hands-on #3 and #4):**
- **Time's up removed:** a slowed victim was too easy to finish off.
- **Stacks capped at 3:** a hit at the cap changes nothing (no time, poison, aged clip
  or rewind). A full charge counts as 2 stacks and slows 3x as long as a shot (45 s), so
  charging pays more than stacking plain shots.
- **Its own ammo:** a copy of the Magnum's ammodef with `AMMOTYPE_DART` (17, used by no
  weapon). `g_AmmoTypes[17]`'s capacity is set every frame to the most ammo less a clip
  (30 - 6 = 24), so the Magnum's reserve is untouched. `weapon_get_pickup_ammo_qty`
  gives unknown types 1 round, so a hook at its exit (0x8220CD60, r3 = rounds, r31 = the
  weapon object, 0 on its error path) gives a Chronos pickup one clip.
- **Rewind 10 s:** the position history keeps 15 s (900 frames).
- **Countdown:** an ImGui box at the top of the picture on the victim's PC
  (`PerfectDarkApp::DrawChronosCountdown`): seconds left, `xN` stacks, `(waiting)` while
  dead. Test screenshots are the game's frame only and do not show it.
- **The cure:** a slowed player who hits someone else with Chronos is freed of every
  effect, the blur included (`slow::Cure`, from the hit send on the shooter's PC). The
  blur (chr+728) and breathing are zeroed at once. The sway stops where it is, as when a
  slow runs out. Every PC drops the shooter's tint when it replays the shot.
- Host blob v4: 20 values.

**Test scripts.**
- Signals sent by several clients need names with `{copy}` (`armed-{copy}`).
- `tp near` can put two players on the same spot, or out of each other's sight (on
  Felicity, from round 4 on).
- At the 15% gun speed floor (many stacks), a weapon switch takes about 9 s.

## Engine findings from the Remote Turret work (branch remote-turret, 2026-11-27)

The Remote Turret is on hold on its own branch (`remote-turret`): its implementation
notes are there. These findings apply to any custom weapon. All were verified in tests
unless marked otherwise.

**Player struct offsets (XBLA vs N64).**
- No shift up to +0xC8: `visionmode` +16 (u16), `devicesactive` +196, `badrockettime` +200.
- +8 from about +0xD0 on: `isdead` +224, `speedsideways` +368, `speedstrafe` +372,
  `speedforwards` +376, `vv_theta` +332, `vv_verta` +348.
- +0x28 in the gun-control area: `ammoheldarr` (reserve ammo by type, s32) +6096.
- A hand (player +1632, 1956 bytes each): +3 `gset.weaponfunc`, +12 `triggeron`,
  +544 `loadedammo[2]`, +1540 state.
- Hand +1708 is the N64 `attacktype` (guess).
- `bondactivateorreload` +208 is NOT set by this port's Reload button.

**Ammo.**
- Multiplayer ammo crates have slots only for ammo types 1-19 (`setup.c`:
  `priammotype < 20`). A custom ammo type for crates must be below 20.
  `AMMOTYPE_DART` (0x11) is used by no weapon.
- `weapon_get_pickup_ammo_qty` (sub_8220CB10) knows only the game's own types and gives
  1 round for any other. Its exit is 0x8220CD60 (r3 = the rounds, r31 = the weapon
  object).
- `g_AmmoTypes` is at 0x825CDAA8: 12 bytes per type, s32 capacity = the reserve's maximum.
- ammodef: +0 type, +4 casing, +8 s16 clip, +0x0C reload animation, +0x10 flags.
  `AMMOFLAG_NORESERVE` (1) makes every gain go into the clip. With it,
  `bgun_set_ammo_quantity` ADDS to the clip instead of setting.
- `bgun_get_ammo_qty_for_weapon` sub_82177A50 / by type sub_821778A8 = clip + reserve.
- The MP weapon entry: +1 primary ammo type, +2 quantity (crates).
- Reload reaches the gun through `bgun_reload_if_possible` sub_8217CCA8 (hand in r3),
  called by the level tick sub_8218AB68.

**Throwing.**
- A throw without `FUNCFLAG_DISCARDWEAPON` goes through the ordinary throw, which does
  `loadedammo[ammoindex]--`: a throw function needs ammoindex >= 0.
- The thrown-projectile maker is sub_821709E8 (local throws, the replay of remote ones,
  bots).
- A special function (`INVENTORYFUNCTYPE_SPECIAL`) with an unknown special number fires
  with no ammo and does nothing: a clean "function the mod handles itself".

**The trigger.** `bmove_process_input` passes the local player's trigger to
`bgun_tick_gameplay` at 0x820F4190 (r3). Holding it at 0 there stops the gun firing.
- The input step that toggles the function reads the trigger as off for one step.
- 0x82180B60 (XBLA's input exchange) handles the other players' triggers.

**Camera, view and body.**
- `player_tick`'s normal branch places the camera at 0x821005E0: r3 = the position (a
  stack copy), r6/r7 = the position and rooms it is checked from. The look and up stay
  the player's.
- The walk call `bwalk_apply_move_data` is at 0x820F4498 (its `addi r3` at 0x820F4494; skip from there to 0x820F449C to freeze
  the body; the view still turns).
- The first-person gun renderer sub_821761F8 is called once a frame with &gdl. It draws
  the hands at 0x821769A8..0x821769EC. The gun's place in the view comes from weapondef
  +0x2C/+0x30/+0x34 (posx/posy/posz), read every frame.
- A player's own body is drawn only for the eyespy (camera mode 2) or the Slayer view:
  `player_tick_third_person` sub_820FD4A8 reads the camera mode at 0x820FD6C4 (r11; r30 =
  the player).
- The Slayer rocket's "monitor" picture: the level render checks `visionmode == 2` at
  0x8218BA40 (sub_8218AB68), and its sounds are checked per player at 0x8218A4B8.
  Visionmode 3 draws one frame of static and resets itself.
- A player's held gun in third person: before its `model_render` at 0x8210A0A8 (r31 = the
  prop, r28 = the chr; jump to 0x8210A0B0 to skip it).
- `OBJFLAG2_INVISIBLE` (flags2 +12, 0x80000) hides an object on this PC only.

**Cloak.**
- The cloaking device = `devicesactive` |= 0x40, plus cloak ammo (type 0x14,
  `ammoheldarr`, in 1/60 s).
- Granted by code on the owner's PC, every PC sees the player cloaked
  (`CHRHFLAG_CLOAKED` 0x20000000 at chr +0x14).
- Throwing or firing pauses it (vanilla).

**Laptop sentries (autoguns) online.**
- The owner bits (obj +64 >> 28) are the thrown-laptop slot, which is the owner's player
  number ON THAT PC (corrected 2026-12-20, mechanics-probes "Drone": the host's sentry is
  slot 0 on the host and slot 1 on a client), so they cannot name a sentry across PCs.
- The goal angles are world angles, 84(r1) = yrot and 88(r1) = xrot (`apply_rotation` at
  0x822078F4). The shot runs along (cos x · sin y, sin x, cos x · cos y).
- `autogun_tick_shoot` sub_82207DC0 shoots from the barrel tips only when the sentry is
  on screen, otherwise from its centre. Its shot start (168(r1)) is known on both paths
  at 0x82208058 (r28 = the object).
- The sentry's model turns its gun about the wrong axis on a sloping surface: the
  barrel comes off its body.
- An explosion's network message names the source prop by its sync id (prop +44;
  negative ids are skipped). For a sentry the receivers set `OBJFLAG_DEACTIVATED`
  instead of deleting it.
- Using one's own thrown sentry (sub_822211E8) gives back a Laptop and its rounds as SMG
  ammo.

**Models.**
- XBLA mesh texture coordinates run v up (texel row = (1 - v) × height). Triangles are
  clockwise seen from the front.
- New parts can be added to a mesh directly in Python (`xbla_format.py`): append
  vertices rigid on one bone and triangles to a group's last sub-mesh.
- Borrowed model numbers have their own scale: model 0x19F's is 4096, ten times a gun's
  409. `pd::custom::Install` now gives a borrowed number the replaced model's scale.
- Model 0x19F (MODEL_CHRLUMPHAMMER2) is free in multiplayer: no pickup, no
  third-person model.
- Laptop Gun files: first person 0x385/0x4C7 -> mesh 0xA22 (texture 0x1591); third
  person model 0x105 = file 0x358 -> mesh 0x855 (texture 0x0FC4).
- Free archive ids so far: 0x271/0x272 and 0x27F upward; 0x27B-0x27E are used by
  `remote-turret`.

**Test scripts.** A script cannot "use" an object with `btn x`: X is Reload in this
port.

## Chameleon (branch chameleon, 2026-11-29)

A stealth gun (weapon 0x4F, base the silenced Falcon 2, weapon 3): while it is held the
player is cloaked and sees in X-ray, and its shots go through walls; its secondary, the
Sonar Pulse, marks every other player on the holder's screen for a few seconds. Code:
`src/pd_chameleon.h` (its header comment explains each part), hooks in
`perfect_dark_config.toml` "Chameleon".

### Static research (XBLA addresses)

| What | Where | Notes |
|---|---|---|
| Farsight wall skip | shot_calculate_hits sub_821FBAA8, `cmplwi r10,22` at 0x821FBD6C (weapon from 328(r1)), then `visionmode == 1` | jump to 0x821FBF34 skips the whole wall loop; with no wall hit the later wall code (shot shortened 0x821FBF04, bullet holes 0x821FC278, sparks switch 0x821FC48C) is skipped too |
| View mode | bgun_tick_gameplay2 sub_8217CD40: X-ray scanner branch 0x8217CE00 (r9 = 0, r29 = 2), scanner off at 0x8217CE50, Farsight 0x8217CE5C, join 0x8217CECC | player+16 u16 visionmode, +604 erasertime, ecol +601..603, epcol +632..634, gunsightoff +6092 |
| X-ray range | level renderer sub_820D9270: `stfs f8,36(r29)` eraserpropdist at 0x820D93A4, `stfs f1,40(r29)` eraserbgdist at 0x820D9400 | from the stage's s16 +0x2E; Felicity: 400 |
| RCP120 cloak | bgun_tick_gameplay2: devices check 0x8217CF08..0x8217CF28, `cmplwi r11,13` 0x8217CF2C, ammo drain to 0x8217D014, "not RCP120: clear 0x80" 0x8217D018, end 0x8217D0D4 | devicesactive player+196, DEVICE_CLOAKRCP120 0x80 |
| chr cloak tick | sub_82108BD0, `cmplwi r9,13` at 0x8210904C | r9 dead after |
| chr_uncloak_temporarily | sub_82108B90 (`li r11,120; sth r11,730(r31)` at 0x82108BB4) | chr_uncloak sub_82108AE8; cloakpause chr+730 |
| chr_get_cloak_alpha | sub_821092E8, every path ends at 0x82109394 (r3) | chr+737: bit 0 cloakfadefinished, bits 1-7 cloakfadefrac |
| hand attack switch | hand_tick_attack sub_821FC9D8 at 0x821FCB00 (r26 attack type, r27 weapon, r31 hand) | the switch knows types 1-12 |
| gun not drawn in X-ray | gun renderer sub_821761F8, `cmplwi r6,1` at 0x8217627C | jump to 0x821762C0 draws it |

XBLA difference: the RCP120's secondary (definition +0x18) is an automatic shot (type
0x101) with the Cloak's name (0x4C74), not a special function as on the N64. A copy of it
used as a special crashed the hand tick (sub_82174EC8 reads a shot function's +0x14 as
its recoil settings).

### Test results

- R1 (2 copies, `cham-r1`, logs host 320-323): every click fires (8 of 8); the cloak comes
  on, firing uncloaks for 120 frames; the X-ray view draws (purple/red, the walls pile up
  close by). With the X-ray range at 2000, the game's own test still hit nothing through a
  wall at 1180 units (it only tests players it counts as on screen), so the shooter's PC
  tests the line itself (PdChamShotHit): 4 of 4 hits through the wall, the victim's PC got
  the knockback. Sonar Pulse: started, refused on its cooldown, marker x 0 when facing
  the client, -1.0 after a 30 degree turn. The client saw the host's name tag: the host had
  just fired, so it was shown (the game hides a cloaked player's name, lv.c ~1212).
- R2 (3 copies, `cham-r2`, logs host 324-326): on both bystanders' PCs the holder is
  cloaked while it holds the gun, shown for 120 frames after firing (the radar shows it then
  too), cloaked again after; the clip stays full (no cloak ammo); switching to the Falcon 2
  shows it, switching back cloaks it; no cloak while dead; after the respawn the Chameleon
  cloaks again. Stillness: standing still it is not drawn at all, walking it shimmers
  (screenshots). Mutual sight: a bystander holding a Chameleon sees the host (in its X-ray
  view), one without does not. In X-ray the game draws the holder's own gun in X-ray shading
  (a pale ghost), whatever its texture.
- Model (`cham-skin`, 2 copies, `-ExtraArgs pd_file_override`; the TEMP_CHAM settings turn
  the cloak and X-ray off for it): `tools/models/make_chameleon.py`. Weapon 4 is the Falcon 2
  with the SCOPE (the first runs used it by mistake); the silenced one is 3. Silenced
  Falcon: first person 0x39C (mesh 0x9E5: sub-mesh 7 = the silencer, z 18.5..35.5; bone 40 =
  the slide), third person model 0xFB = file 0x34E (mesh 0x844: one rigid group along -x,
  the silencer x -105..-273), textures 0x14D1 / 0xF93. Files 0x283-0x286, slots
  0xD0B/0xD0C, model 0x19E (MODEL_XRAYSPECS, one solo stage). The sub-meshes' env-map
  strength (60) washed the scales out to silver: lowered to 20.
- R3/R4 (3 copies, `cham-r3`, logs host 330, clients 287/078): the host's rules (reveal
  3000 ms, sonar 6 s) reach both clients ("CHAM" blob) and a client's reveal follows them
  (180 frames); the Sonar Pulse marks both clients for 6 s (one behind the view), costs 2
  rounds (clip 8 -> 6), a second press on its cooldown is refused, and the radar shows the
  cloaked client only during the pulse (its cloak check, `rlwinm r9,r10,0,2,2` at
  0x821F5FB8 in the radar sub_821F5D10, hooked at 0x821F5FBC).

## Fixes and tunings after the playtest (branch weapon-fixes, 2026-11-30)

The friends' playtest of the Carom LX, Chronos and the Chameleon found these problems.
Each fix was checked with a scenario (fix-carom, fix-chronos, fix-chronos-death, cham-dmg,
cham-dmg2, cham-dmg3; now in `tools/debug-bank/weapon-fixes-scenarios/` with their debug
code, `tools/debug-bank/weapon-fixes.cpp`).

| Problem | Cause | Fix |
|---|---|---|
| Chronos slowed **everyone** | "Stolen time" gave the shooter a combat boost (`bgun_add_boost` sub_82178668). The boost tick sub_821787E0 turns on the **global** slow motion (g_Vars+1684 / +1676, N64 `speedpillon` / `speedpilltime`) while any player is boosted, on every PC. | A haste of our own: the shooter's move and gun clocks run at `pd_chronos_haste` % (150) at the slow's own sites (`slow::ClockFactor`). Nothing is sent. g_Vars+1684 stayed 0 on all 3 PCs. |
| Carom beams seen through walls | `PdRicoRenderBeams` called `beam_render(gdl, beam, 0, 0)`. The third argument is passed on to `tex_select` as the z-buffer flag (r5 → r6 in XBLA sub_82182A30), so 0 means no depth test. That is right for the gun renderer's own beam, drawn over everything, but wrong in the world. | Pass 1, as the game does for the other players' beams (`props_render_beams`). |
| Carom direct hits did 2.5× damage | At 0x821FC9B8 r3 is 0 even when the game's shot hit a player (it is not the prop hit), so a direct hit also bounced off the wall behind the victim and hit it again at ×1.5. | Before the bounces, a body capsule test (`SlowFirstPlayer`) along the game's segment, a little past where it ended: if it ended on a player, no bounce. |
| The Carom's Stream was too short | `shot_calculate_hits` loads the Stream's range (300.0, 0x82000B08) into f27 at 0x821FBC6C; f27 is its length and its two later distance checks (0x821FC048, 0x821FC6E0). | A hook on the Stream-only path (0x821FBC74) puts `pd_rico_stream_range` (900) in f27 for a Carom LX; the bounces use the same range. Measured 900 in the open. |
| A slowed death took too long to respawn | The move and gun clocks were scaled while dead, and the death screen runs on them. | No scaling (and normal aim) while dead: respawn 6.18 s slowed vs 6.09 s unslowed. |

Tunings: Chronos `pd_chronos_recovery` 90 (~2 s a shot with the trigger held, the Magnum's
hammer included), clip 3, and a full-charge hit gives the shooter a shield of
`pd_chronos_shield` 4 (a full one is 8) through `chr_set_shield` sub_821169C0 (r3 chr,
f1 amount; it also shows the health bar). With 3 rounds the charge drain had to change:
the game only charges while 2+ rounds are loaded (bondgun.c), so the rounds are now taken
by the LAST steps (0, 0, 0, 1, 1). The Chameleon's shot copy gets unk27 = -1, so mashing
no longer fires after the 8-frame recoil; `pd_cham_recovery` 22 gives 2 shots a second
(measured 0.53 s). New host blobs: RICO v2, SLOW v5, CHAM v2.

"A Chameleon holder dies to one shot": not reproduced. Falcon 2, Magnum, Chameleon (300
and 1500 units) and Carom hits on a cloaked holder took the same health as on anyone
else. The only extra damage found was the Carom's double hit above (on anyone), and the
hands-on found no one-shot either. Two things the probe (TEMP_CHAM_DMG, now in the debug
bank) showed:
- A player hit's health loss is damage × 0.125 (the hit message's f2), × 2 for hitpart
  15 (the head); the other hit parts made no difference.
- `HookContext()` is the guest thread's context, not the `PPCContext` copy our code passes
  to a game function. A hook reached inside such a call (chr_damage from a Carom bounce)
  sees the outer registers there: the first probe crashed on chr = 1. Such hooks take their
  registers as arguments.

### Power, fire rate and clip for every custom weapon (2026-11-30)

Each custom weapon has three host settings (`src/pd_weapon_tuning.h`), sent with its own
host blob (XBOW v2, RICO v3, SLOW v6, CHAM v3):

| Gun | Power % | Fire rate % | Clip | Max ammo |
|---|---|---|---|---|
| Detonator Crossbow | `pd_xbow_power`: its bolts' own hit (the blast stays `pd_xbow_explosion`) | `pd_xbow_fire_rate` | `pd_xbow_clip` (5) | shares crossbow bolts |
| Carom LX | `pd_rico_power` (bounces included) | `pd_rico_fire_rate` (the pulse; the Stream fires every frame) | none: the Laser has no ammo | none |
| Chronos | `pd_chronos_power` (not the poison) | `pd_chronos_fire_rate` | `pd_chronos_clip` (3) | `pd_chronos_max_ammo` |
| Chameleon | `pd_cham_power` (% of `pd_cham_damage`) | `pd_cham_fire_rate` | `pd_cham_clip` (8) | shares pistol rounds |

- **Own definitions:** a custom weapon's definition is a copy of its base weapon's, but its
  function and ammo definitions were still the base weapon's. `OwnFunction` / `OwnAmmo`
  give it copies, at install, so changing them leaves the Laser, the crossbow and the
  Falcon 2 alone. The ammo type stays the base's, so ammo crates keep working. Max ammo is
  a limit per ammo type: the free types are all 20 or above, and multiplayer crates only
  carry types 1-19 (`crate->slots[19]`, setup.c). So only Chronos, which already has its
  own type (17), has a max ammo.
- **Fire rate:** after a shot the recoil runs unk24 + unk25 frames. If unk27 >= 0 a new
  press fires then; with unk27 = -1 every shot also waits recoverytime60. 100% keeps the
  timings as made. Any other rate sets unk27 = -1 and the recovery that makes the shortest
  time between shots 100 / rate as long; if even the recoil is too long, the recoil is
  shortened too. As made: Detonator 3+12 (unk27 0), Carom 6+18 (unk27 -1, recovery 0),
  Chronos 8+16 + 90, Chameleon 3+5 + 22.
- **Power:** a hook at chr_damage's entry (0x82128200; registers as arguments) multiplies
  f1 by the power of the gset's weapon. chr_damage runs on the shooter's PC; the victim's
  PC only replays the hit, so each hit is scaled once. An explosion has no gset
  (`chr_damage_by_explosion`), so the Detonator's blast is not scaled. A bolt's hit
  carries the bolt object's own gset (weapon 86, at obj+92), so a bolt in
  `g_detonator_bolts` takes the Detonator's power.
- Scenario `tuning` (2 copies, now in the debug bank): Detonator bolt 1 -> 3 at 300%, shots 0.15 s apart at 200%,
  clip 3; Carom 1 -> 2 at 200%, 0.8 s apart at 50% (as made 0.4 s); Chronos 0.6 -> 1.2,
  ~1.1 s apart at 200%, clip 5; Chameleon 1.1 -> 0.55 at 50%, 1.0 s apart at 50%, clip 4.
  The client received every host value.

## Simulants and player behaviour (branch custom-weapons-behaviour, 2026-11-30)

Static research (generated code + N64 decomp, `bot.c`/`botinv.c`/`botact.c`/`chraction.c`).
[V] = verified by a debug string or a close structural match; [G] = guess.

### Player behaviour

- **Disarm**: `bgun_disarm` sub_8217FED0 (XBLA takes a 2nd byte argument: non-zero =
  remove without dropping). It reads the right hand's gset weapon (`lbz r29,1632(player)`)
  and returns for anything above 43 (RCP45): **0x8217FF10 `cmpwi cr6,r29,43` /
  0x8217FF14 `bgt 0x82180214`** [V] (N64 `weaponnum <= WEAPON_RCP45`). This is why a custom
  weapon cannot be disarmed. The rest is the same as N64: an UNDROPPABLE flag check
  (sub_82186078, flag 0x08000000), coop critical items, then the model from sub_821F4C68 (our
  AsLook hook gives the custom model), `weapon_create` sub_8221EC48 (no weapon-number checks),
  `obj_set_dropped`, `obj_drop`, network replication, `inv_remove_item_by_num` sub_82107298, re-equip.
- **Death drop**: `player_die_by_shooter` sub_820FD1F0 -> `current_player_drop_all_items`
  sub_82221C10 [V] loops weapons 1-93 and skips model < 0, items not in the inventory
  (sub_82105A78), and UNDROPPABLE weapons -> `weapon_create_for_player_drop` sub_8221FE78.
  No gun-line cutoff, so custom weapons should drop (to verify).
- **Sweep**: every function that reads the player's weapon (`lbz 5544`, `lbz 1632`,
  `bl bgun_get_weapon_num`, `lbz 5546`) and compares with 35/36/43-47/93/94 is already
  hooked, except bgun_disarm. The other hits are table bounds (94) or explicit weapon
  lists (e.g. sub_82183890: 36/37/2/5/20).

### Simulants: choosing and fetching weapons

- `g_BotWeaponConfigs` **0x825C0B50**, 16 B x 94 (weapons 0x00-0x5D) [V]: u8 score1, u8 score2,
  u8 ..., u16 flags (bit 17/18 of the word read at +0 by `lhzx`: haspriammogoal /
  hassecammogoal), dist config, ammo targets, reload delay. The rows of the borrowed numbers
  (0x825C0F70 0x42, 0x825C0F90 0x44, 0x825C1040 0x4F, 0x825C1050 0x50, 0x825C1070 0x52) are
  empty: both scores 0 and no ammo goal.
- `botinv_tick` 0x820CC318 [V] skips a weapon with no ammo goal at **0x820CC6AC** -> a
  simulant never equips a custom weapon, even one it picked up. Other functions:
  botinv_score_weapon 0x820CB318 (no bounds; switch on weapon-1 up to 30, default for the
  others), botinv_switch_to_weapon 0x820CBC58, botinv_drop 0x820CBEF0 (model must be > 0),
  botinv_get_dist_config 0x820CBBD0, botinv_allows_weapon 0x820CBBF8.
- Walking over a weapon picks it up whatever its number (bot_test_prop_for_pickup 0x820C2E50,
  bot_pickup_prop 0x820C2A28). Going to FETCH one is only done for the setup's 6 slots:
  `botinv_score_all_weapons` **sub_820CC178** and `mp_get_weapon_slot_by_weapon_num`
  **sub_820CB2B8** read `g_MpWeapons[g_MpSetup.weapons[i]]` directly (`lbzx` at 0x820CC1EC
  and 0x820CB2E8). A custom weapon's virtual index (47+) reads past the table, so these need
  `pd::weapons::WeaponNumber`. The extra slots (pd_mp_weapons) are not seen by bots (the
  aibot per-slot stats are [6][2]).
- bot_disarm 0x820C3DF0 [V]: no upper bound (only unarmed and briefcase 87).

### Simulants: firing

Bots do not use the player's gun code: `bot_tick` **sub_820C9150** [V] (called twice by
sub_821FAC50, the props tick) -> `bot_tick_unpaused` sub_820C6268 sets the hands firing, and
`chr_shoot` **sub_8212EEF0** [V] makes the shot. The gset there is the held weapon object's
(obj+92 -> 144(r1) weapon, 147(r1) function). Weapon checks (all `cmplwi`/`cmpwi` on a
register that is reloaded afterwards, so AsBase-style hooks are safe):

| Address | Check | Meaning |
|---|---|---|
| 0x820C6514 | aibot+32 == 29 | Laser: loadedammo = 999 (no reload) |
| 0x820C65EC | aibot+32 == 13 | RCP120 cloak (secondary) |
| 0x820C85D0 | aibot+32 == 6 | Mauler: charge the secondary |
| 0x820C8708 / 0x820C8728 | 11 / 20 | Cyclone discharge / Reaper spin |
| 0x8212EFE0 | aibot+32 == 20 | Reaper (chr_shoot) |
| 0x8212F0AC | gset == 29 | Laser: always draws a beam (220(r1) = 1) |
| 0x8212F3A0 | gset == 22 | Farsight: `botact_shoot_farsight` sub_820CCE78 (which checks aibot+32 == 22 again at 0x820CCEB0): 30 % chance to hit the target through walls |
| 0x8212F538..0x8212F590 | 24, 25, 18+secondary, 23, 27, 52, 6 | projectile launchers (-> 0x8212F5D8) and the Mauler charge (0x8212F5A0) |
| 0x8212F658..0x8212F6D4 | 24, 52, 25 / 27 / 23 / 18 | which projectile: rocket 83/84, BOLT 86 (made at 0x8212F68C, result r3 at 0x8212F690), grenade round 85; anything else -> sub_8221E980 with the CURRENT PLAYER's chr |
| 0x82130220..0x821302E8 | 2-18, 20-22, 28-29, 36-43 | beam whitelist -> beam_create via sub_82118C70 |

Custom numbers fail every one of them, so a simulant with a custom weapon would draw no beam,
fire the Detonator through the wrong projectile path, and get no Laser ammo/charge/Farsight
behaviour.

### Simulants: clock

bot_tick runs the whole bot (AI, timers, movement through chr_tick) on the global
`g_Vars.lvupdate*` (+52 lvupdate240, +56 lvupdate60, +76 lvupdate60freal). Scaling them around
the two `bl 0x820C9150` calls in sub_821FAC50 (0x821FB0C4, returns to 0x821FB0C8;
0x821FB27C, returns to 0x821FB280; r3 = r31 = the bot's prop) for one bot gives that bot alone a slower or
faster clock: the same idea as the player's move clock (0x820F4DB0), used for Chronos on bots.

### Implementation notes (branch custom-weapons-behaviour)

- **Disarm**: `PdHookCustomPass` at 0x8217FF10 (-> 0x8217FF18). Scenario `disarm-p`: each
  custom weapon is disarmed from the client, dropped with its own model and picked up by
  the host ("Picked up a Carom LX."); the Detonator's left hand goes with it.
- **Simulants choose them**: `pd::custom::Install` copies the base weapon's 16-byte
  `g_BotWeaponConfigs` row (u16 at +4: ammo goals 0x8000 primary, 0x4000 secondary; the
  Detonator and the Chameleon lose the secondary). `PdHookBotSlotWeapon` fixes the slot reads
  (0x820CC1F0, 0x820CB2EC, 0x820CB294).
- **Simulants fire them**: `PdHookBotAs` at the 8 checks of the table above
  (`pd::custom::BotAs`: Carom -> Laser 29, Chronos -> Mauler 6, Chameleon -> Farsight 22,
  Detonator -> crossbow 27). A simulant's Detonator bolt is one since 2026-12-27 (`PdHookXbowBoltMadeSim`; before, plain, gset 86;
  simulants never Detonate).
- **Multiplayer numbers**: the player-hit send/replay (r3/r4) number players 0-7 (each PC
  its own as 0) and simulants 8 + their config slot; the chr is found through
  g_MpAllChrConfigPtrs 0x82642030 (`pd::chr::ChrOfMpNumber`). Hits between simulants go
  through the same send. Simulant lists differ in order between PCs.
- **Hit tests**: `FirstChr` (main.cpp) tests players and simulants; a simulant's body is
  chr+0xB8 ground up to chr+0x28 height (`pd::chr::BotBody`).
- **Chronos on simulants** (host only): `pd::slow::BotState` per simulant; clock scaled
  around bot_tick (0x821FB0C4/0x821FB27C, put back after); rewind with chr_move_to_pos
  sub_8211E9D8 (r3 chr, r4 pos, r5 rooms, f1 angle, r7 force; as bot_spawn 0x820C2970);
  shield chr_set_shield; poison chr_damage_by_dizziness credited to the attacker's prop.
  Scenario `bots-b3`: slowed x0.50, blur 3000, poison damage rising, full charge x2 + rewind;
  a Chronos simulant hasted x1.50 and the client slowed by it.
- **Simulants' shots**: hook before chr_create_fireslot (sub_82118C70 at 0x82130288; frame:
  gset 144(r1), gun position 152(r1), end 200(r1)) runs on every PC: Carom bounces (the host
  deals the hits), and chr_uncloak_temporarily for a Chameleon holder. Simulant cloak = the
  aibot's cloak-device bit (aibot+0x4C, 0x02) + AMMOTYPE_CLOAK 0x14 kept full; it shows on
  the joined PCs too (`bots-b4`).
- The game calls botinv_switch_to_weapon ~30 times a second for every simulant, vanilla
  weapons too (`bots-switch`).
- **Room lists (client crash, 2026-11-30)**: portal_find_rooms sub_820DC1A8 copies only the
  first 8 entries (16 bytes) of its start room list and then walks it to the -1; it stamps
  each portal it passes in an array at 0x82629990 (+ portal × 2; the stamp counter byte is
  0x825C1170). On a joined PC a simulant's room list could be longer than 7 rooms, so the
  copy had no -1: garbage rooms, negative portal numbers, and stamps over the visible-room
  count 0x82629910 (max 60; read by the room renderer sub_820D9EA0) and the prop list. Found
  with a hardware write watch on that count. `RicoSafeRooms` now gives the game only real
  rooms (0 to g_Vars+1244), at most 7 and a -1, everywhere the bounce code passes rooms.
- The scenarios above (`disarm-p`, `bots-r1`, `bots-b1`, `bots-b3`, `bots-b4`,
  `bots-switch`, `bots-crash`) need the debug code back (`botgive`, `botfreeze`, the logs):
  both are in the debug bank (`tools/debug-bank/custom-weapons-behaviour.cpp`,
  `tools/debug-bank/custom-weapons-behaviour-scenarios/`).
- **To-do (future): simulants detonating Detonator bolts.** Vanilla simulants never detonate
  remote mines: botact_throw sets BOTFLAG_THREWREMOTEMINE, which nothing reads, and only the
  player's input calls player_activate_remote_mine_detonator. Taking the Detonator as the
  mine would also make them throw it (botact_is_weapon_throwable). Idea: tag a simulant's
  Detonator bolts where chr_shoot makes them (result r3 at 0x8212F690, gset 144(r1)), and
  have the host detonate a simulant's lodged bolts once an enemy is within the blast radius,
  after an arming delay (both host settings); check who gets the frag.

## Swap Mine (branch swap-gun, 2026-12-03 to 2026-12-05)

A sticky throwable mine (weapon 0x50). The primary throws it onto a wall, a floor or a
player; up to `pd_swap_max_mines` stay placed, and one more blows up the oldest. The
secondary (or E+R) teleports you to your oldest mine after a short charge; a small
explosion goes off where you stood. A player near the landing spot swaps places with you:
they land on that explosion, unarmed, turned around and blurred, and you get a shield. The
design is described at the top of `src/pd_swap.h`.

It began as a swap gun (a crossbow bolt "tags" a player, the secondary swaps after a
countdown; in git history at 2a67f23); after a hands-on it was redesigned as the mine. The
research below was done for the gun; most of it carries over.

### Static research (XBLA addresses)

**The hit message's flags** (verified by reading the code). chr_damage sends a player hit
with sub_822ABD68 (call at 0x8212A598). Its arguments:

| Argument | Message byte | Bits sent | What it is |
|---|---|---|---|
| f1 | +128 | 8 (quantised) | the damage |
| f2 | +132 | 8 (quantised) | f19 at the call (scaled for simulants) |
| r7 | +136 | 1 | r27 at the call (unknown flag) |
| r8 | +137 | 1 | `788(r1) != 0` (unknown flag) |
| r9 | +138 | 1 | disarm (FUNCFLAG_DISARM) |
| r10 | +139 | 2 | blur code |

- The serialiser (sub_822AE650) writes each byte with the bit counts above; the receiver
  passes them to sub_821274A0 in r7, r9, r10 and the stack byte 87(r1).
- Blur codes, set just before the call (0x8212A530-0x8212A558): weapon 28
  (Tranquilizer) = 1, 86 (a crossbow bolt) = 2, 31 (N-Bomb) = 3, anything else 0.
- Every combination of disarm and blur code is taken: (0, any) vanilla hits, (1, 0) an
  Unarmed disarm punch, (1, 1-3) Chronos's tiers. The swap tag is sent as (1, 0), and the
  target's PC tells it from a punch by the attacker's weapon: the attacker holds (or held
  in the last 3 s) the swap gun.

**The Detonate press.** sub_8220D220(player) sets the player's bit in
g_PlayersDetonatingMines (0x82643AE0) and plays a sound. Two callers (verified):
- `bmove_process_input` sub_820F2988 at 0x820F4A70: the local press (and the E+R
  shortcut, 0x820F3DE8).
- The hand's fire dispatch sub_821FC9D8 at 0x821FCC74 (player = g_Vars.currentplayernum),
  which every PC runs for every player's gun: the replay of a remote press.
- Hook site: `or r11,r7,r11` at 0x8220D24C (r7 = the player's bit, r31 = the player). Zero
  r7 and the bit is not set.

**Kill credit** (verified by reading the code).
- `player_die` = sub_820FE100: the shooter is chr+236 (s16 `lastshooter`) when chr+238
  (s16 `timeshooter`) > 0, else the player itself. The chr offsets are the N64's. The game
  only sets these in chr init (sub_821115D0: -1 and 0). Simulants falling to their death
  read the same fields (sub_821102F8).
- `player_die_by_shooter` = sub_820FD1F0 (r3 = the shooter, the dying player is
  g_Vars.currentplayer): it records the death (sub_82181D88(shooter, player), the N64
  mpstats_record_death, which writes "Killed ..." / "Killed by ...") and sends it online
  (sub_822ABF30). It runs on the dying player's own PC. A hook at 0x820FD200
  (`mr r28,r3`) can give the death to someone else.

**Disarm.** `bgun_disarm` sub_8217FED0(r3 = the attacker's prop, r4 = 0 to drop the gun)
works on g_Vars.currentplayer. It does nothing while a weapon switch is under way (N64:
`switchtoweaponnum != -1`).

**The Callisto NTG** is weapon 12 (0x0C); 11 is its index in the multiplayer weapon list.
First-person files hi 0x383, lo 0x4C6 (`gunindex.py`).

### Implementation notes: the mine (branch swap-gun)

All verified in scripted tests (the scenarios and their TEMP_SWAP logs are now in
`tools/debug-bank/swap-mine-scenarios/` and `tools/debug-bank/swap-mine.cpp`).

**The thrown mine (swap-mines, 3 copies).**
- The weapon is based on the remote mine (34). Its primary is our own copy of the remote
  mine's throw function (0x825D0F3C) with FUNCFLAG_STICKTOWALL, named "Throw" (0x4C8C);
  the secondary a copy of its Detonate named "Teleport" (0x4C8D). The press goes through
  sub_8220D220 (hook 0x8220D24C, the mine bit cleared), so real remote mines are never set
  off, and the E+R shortcut works.
- A thrown mine is a weapon object (weapon 0x50) made by sub_821709E8; a hook at its end
  (0x82170CE8, r30 = the object) sees every mine on every PC. Each PC makes its own copy, at
  the same address, and the game gives it the same sync id (prop+44, 0x400 and up) after
  our hook. Its owner bits (obj+64 >> 28) are the thrower's chr index
  (`mp_chr_to_chrindex`: this PC's players first, then the simulants).
- Thrown weapon objects can be picked up by walking over them: a placed mine is flagged
  OBJFLAG_UNCOLLECTABLE (obj+8 0x00100000).
- Landing spots were the same on every PC in most runs; now and then a copy lands
  somewhere else (stuck in a player on one PC, on the floor on another). The teleport is
  decided by the thrower's PC only, so this affects only what the others see.
- One mine too many: the owner's PC explodes the oldest (`prop_explode` sub_82205A18); the
  explosion message names the mine's sync id, and every other PC deletes its copy.
- The first trigger pull during the mine's equip animation throws nothing.

**Ammo.** Its own ammo type 0x1F (g_AmmoTypes 0x825CDAA8, 12 bytes each; capacity 10), so
real remote mines and crates don't give Swap Mines. A weapon pickup gives
`pd_swap_pickup_mines` through weapon_get_pickup_ammo_qty's exit (0x8220CD60).
The pickup lies on the floor only because the entry gets the give-weapon bit: the
multiplayer table entry's byte 5, bit 0x80. The weapon spawn (sub_821FE370, reading it at
0x821FE530) makes the weapon object only when it is set. Guns have it, but the remote mine,
the grenades and the other mines don't: their slots only fill ammo crates.

**The teleport (swap-tele).** The charge (0.5 s) runs on the thrower's PC; it fizzles if
the thrower dies. The landing spot (the feet): a mine in a player or simulant (the parent
prop's type is 3 or 6) = where they stand; any other parent (a door, an object) or none is a
surface: on a floor (up axis up) on the mine; on a ceiling 175 under it (the head just
below); on a wall 45 out along its horizontal normal with the eyes at the mine's height. A
mine lying upside down below the hand it left is a floor (simulants' throws land that way).
Before the fix, a mine on a door used the door's own position (its centre, inside it).
The feet are then lifted onto the floor under the spot when that floor is higher (the floor
search `cd_find_ground_at_cyl_ctfril`, from the mine's height: `TestFindGround`): a wall mine
low over the floor put the feet under it before, and every spot near it failed the safeguard
(hands-on 4: most BLOCKED teleports). A mine in a player uses the floor under that player (a
player's prop is at its eyes). The thrower is moved with `TestTeleport`; with
`pd_swap_airborne` it keeps the spot's height (`air_feet`: no floor needed, bdeltapos.y +128
zeroed). vv_manground (player +116) must be set to the feet, not the floor: with it at the
floor the next frame stood the player on the floor at once (the first version: 427 units in
under 6 frames); with it at the feet the game's own fall runs (swap-air: a ceiling teleport
fell from eye y 62 to -328 over about 60 frames). After
`pd_swap_blast_delay`, `explosion_create_complex` (sub_8214A048: prop, pos, rooms, type,
owner, 0, source sync id, 0 = local and sent on) goes off where the thrower stood; on a
mine's last use the mine is its source, so every PC deletes its copy. The owner argument is
a chr index too.

**The safeguard (swap-stuck).** Line tests with `cd_test_los_oobok_findclosest_autoflags`
(sub_820E4E88; flags CDTYPE_BG 0x20 | DOORS 0x02 | OBJS 0x01), from the Carom's room helpers:
a spot has room for a player when 8 rays of 32 units at the chest (feet + 60) and at the
head (feet + 150), and the middle line from the knees to over the head, meet nothing; and it
must be reachable from the mine (a line from 8 units off its surface to the chest, BG and
DOORS). The nearest such spot (the spot, then rings of 8 at 30/60/90/120 units, level and
+-40) is used; with none the teleport is refused ("BLOCKED") and that mine blows up (as one
too many), so the next teleport goes to the next mine. The same check runs once when a mine
sticks (on its owner's PC, after it hasn't moved for 6 frames; not for mines in a player):
with no room near it, it blows up then (swap-low). For 2 s after landing a guard
(the same test at 24 units, or the stick pushed 1 s without moving 10 units while not
falling) moves the player to the nearest spot with room, else back where it started (the
explosion due there moved to where it was stuck). Facts: the player's prop y is at the eyes
(feet + 159 standing); vv_manground (player +116) is the feet, also while falling.

**Shooting mines (swap-shoot).** shot_create's hook (0x821FC9B8, PdRicoShot) gives the
shot's start (144(r1)) and where the hand's shot ended (hand +1372). On the shooter's PC a
line passing within 20 units of another player's placed mine (not one in a player) marks
it; the player tick then sets its owner bits to the shooter (so a kill is the shooter's) and
calls `prop_explode`: the explosion message removes it on every PC.

**The give-up key (swap-low).** For the spots the safeguard misses: holding `pd_giveup_key`
(a letter or digit, K by default, a PC setting) for 1.5 s in a match kills this PC's player
with `player_die_by_shooter` (sub_820FD1F0, the player itself as the shooter, forced: as a
fall). The app polls the key (window focus), the game thread counts; "GIVING UP" on the HUD.

**The detonator hand.** The equip loads a mine into the left hand too (vanilla's remote mine
doesn't; the check that keeps it out wasn't found): that mine was never thrown, and with 1
mine left the right hand stayed empty (only the detonator showed). Emptying the left hand's
clip (hand +544) every frame made it reload again and again (the detonator's animation
looping), so it keeps its mine until the right hand's clip and the reserve (player +6096 +
4 x type) are both empty, and then that mine goes into the right hand's clip.

**The pickup message.** A mine pickup is named by its ammo type: sub_8220C778 looks it up in
the ammo-name table 0x825E2880 (16-byte rows {u32 type, u16 singular text, u16 plural text,
u8 determiners[5]}, ending in a 0 row with the weapon-name table right after). Type 0x1F had
no row (an empty name); a copy with one (the remote mines' row, texts 0x4CE2 "Swap Mine" and
0x4CE0 "Swap Mines", weapon 0x3F's name borrowed) is handed to the lookup (hook 0x8220C830, r8).

**Phantom mines.** A freed mine's object slot can be reused by a dropped Swap Mine (a
disarmed holder's), which passed the old live test. A placed mine must still carry the
uncollectable flag, and a mine owned by this PC's player is taken only from its own throw
(hook at the local throw sub_8217EEA8, 0x8217EEB8).

**The swap.** The partner is whoever the mine is stuck in, else the closest live player or
simulant within `pd_swap_radius` of the landing spot. Its PC hears through the gun's marked
hit (a 0.001 `chr_damage_by_laser` sent as disarm 1 + blur code 0, from a Swap Mine
holder); the thrower moves 3 frames later. The partner's PC disarms it, moves it to the
thrower's old place (the last place it saw the thrower before the jump), turns it around
and blurs it; the blast then hurts it. The thrower gets `pd_swap_shield` % of a full shield
(8 = full, chr+0x180, `chr_set_shield` sub_821169C0). The host moves a simulant partner
itself, and a partner it owns (its player or a simulant) is queued directly: a hit the host
deals never comes back to it through the hit entry.

**Simulants (swap-bots).**
- They throw the mine like a remote mine: a BotAs hook at the start of
  `botact_is_weapon_throwable` (sub_820CD0C0, r3 = the weapon).
- `bot_check_pickups` (sub_820C3400) skips thrown mines by weapon number (0x820C353C):
  a placed Swap Mine is made to look like a remote mine there, or its thrower walks over it
  and takes it back. Swap Mine pickups stay collectable.
- The host teleports a simulant to its oldest mine (placed at least 2 s) when an enemy is
  within the radius of its landing spot, with a 4 s cooldown (`pd_swap_bot_teleport`).
- The game's shooter in `player_die_by_shooter` is a chr index: the swap credit to a
  simulant must be turned back into one (8 crashed a client).
- A simulant waiting to respawn is parked at y -99899: not a teleport target.
- Known limitation: a simulant's mine that hits a player head-on is freed about 22 frames
  after the throw, on every PC at the same frame (swap-watch: 30 units from the player; not a
  pickup: the uncollectable flag stays and the simulants' pickup check never sees it). A
  player's mine on a player sticks. A simulant's mines on floors and walls stay, and it
  teleports to them. Earlier client-only losses were probably the same, where the client's
  copy flew into a player.

**Host settings.** The "SWAP" blob v3 (15 values, with `pd_swap_airborne` and
`pd_swap_shootable`) carries every `pd_swap_*` setting to the clients (swap-rules: a client
logged all 15 host values).

**The model (swap-skin).** `tools/models/make_swapmine.py` (see its header): the "swap puck",
the remote mine repainted (its face split cyan/magenta with opposed chevrons and a lit lens,
a gunmetal rim, magenta legs) with a ring around the lens and two prongs on the rim added.
The remote mine's first-person file 0x393 holds the mine (group 0, bone 33) and the
detonator (group 1, bone 34) in one mesh, 0xA26; its thrown and pickup model is 0x115
(file 0x368, mesh 0x858). Both atlases (0x15A0, 0xFC7) share one 512x512 layout. The
custom weapon's left hand draws from its own first-person file (`LeftModelFile`), and the
throw function's projectile model (+0x14) is set to the pickup's model number 0x111, so a
thrown mine is the puck too. The new parts' colours are solid spots painted into texels no
triangle uses. The gun's model script, `make_swapgun.py`, is in the debug bank
(`tools/debug-bank/swap-gun/`). Two findings for
any model with new parts:
- The game reads a mesh's texture v upwards: PNG row = (1 - v) x height, for the PNGs
  `textures.py` writes. Blender shows the same coordinates the other way up, because
  `xblamesh.py glb` passes v unchanged.
- A new part should use one texture coordinate for all its vertices (a spot of solid
  colour). Coordinates that ran across a small painted patch made the game sample a tiny mip
  level, where the patch faded into black.
The Callisto's third-person model points along -x (its rounded shell is the front, the
long dotted tail the back), as the other guns do.

## Sniper (branch sniper, 2026-12-06)

A better Sniper Rifle (weapon 0x42, working name Longshot, base the vanilla sniper 21):
slow and strong, Magnum sound pitched down, pierces glass and one player, huge spread
from the hip, discrete zoom 10x/30x/50x, secondary "Thermal Imager" (the IR scanner),
hit punch for the victim, a partial camo while scoped (double damage taken).

### Static research (XBLA addresses)

- **Sniper data:** weapondef 0x825D1A30. Primary 0x825D19C8 (recovery 16, damage 1.2,
  spread 0, sound +0x3A = 0x8058, penetration +0x3C = 1, NOMUZZLEFLASH); secondary
  0x825D1A08 = the Crouch special (HANDATTACKTYPE_CROUCH); aimsettings 0x825D19A8 (flags
  +0x1C = 5: MANUALZOOM | ACCURATESINGLESHOT). Magnum def 0x825CF0B0 (sound 0x8066).
- **Zoom:** `gunzoomfovs[3]` at player+5916 (0 = sniper, 1 = Farsight, 2 = Horizon
  Scanner; starts at 15), `zoominfovy` (the view's fov) at player+6256.
  `gset_get_gun_zoom_fov` sub_82185DD0, `gset_zoom_out` sub_82185E98, `gset_zoom_in`
  sub_82185F88 (clamp 2..60), called in `bmove_process_input` sub_820F2988 at 0x820F4248
  (out) / 0x820F425C (in); the final fov goes to `player_tween_fov_y` at 0x820F4450.
  Zoom = 60 / fov: 10x/30x/50x = fov 6/2/1.2.
- **Aim mode:** `insightaimmode` = player+296 (hold mode stores it at 0x820F33DC, toggle at
  0x820F3450, the Horizon Scanner forces it at 0x820F349C). Shot spread: final f31 at
  0x8217C064 in `bgun_calculate_player_shot_spread` sub_8217BF88.
- **Hit parts:** chr_damage (r8) multiplies head = **8** by 4 and torso = **15** by 2
  (200/201 count as torso, 100/110 do nothing); the earlier note that 15 is the head was
  wrong. chr_test_hit sub_82113B98, hit_create sub_821F8078, chr_hit sub_8210BB58.
- **Glass:** shot_calculate_hits lets shots through breakable glass already (it does not
  slow the bullet); obj_attachment_test_hit sub_8220B618 (bulletproof / slows-bullet),
  obj_hit sub_822222B0, obj_damage sub_82220930 (glass branch 0x82220CBC), glass_destroy
  sub_8220B388; hit loop 0x821FC030..0x821FC194 (hits[] at r1+364, 104 B; penetration
  360(r1)).
- **Shot sound:** getter sub_82186628 (funcdef +0x3A); played at 0x82179998 (snd_start
  sub_82242028, handle in r3); the Mauler's pitch right after: sub_8224E368(handle, 16,
  f32 pitch bits), loc_821799AC (r31 = the gset). Same pattern in sub_82120120
  (0x821203B0).
- **IR scanner:** device bit 0x08 in player+196 (devicesinhibit +7292). Lens in the HUD
  render sub_820FC6E0 (IR branch 0x820FC928), players red in chr_render sub_821130D8
  (0x82113500), cloak skipped under IR (0x8211331C). Function name text: L_GUN_138
  0x4C8A "Thermal Imager" (solo only).

### Probe P1 (TEMP_SNIPE, scenario snipe-probe, 2 copies; logs host 616, client 567)

- Hit parts verified: a scoped shot at the client's eyes = hit part 8, 40 units lower = 15.
- Health is a float at player+228 (full = 1.0); a hit takes damage x part multiplier x
  0.125: head 1.0 -> 0.402 (1.2 x 4 x 0.125), chest 0.402 -> 0.105 (1.2 x 2 x 0.125).
- Writing gunzoomfovs[0] = 6 / 2 / 1.2 while aiming tweens the view to that fov (about 2
  degrees a frame); 1.2 (below the game's own clamp) draws fine and the HUD reads 50.00X.
- The other player's shot sounds on the client went through the LOCAL path too
  (0x821799AC): one hook pitches every PC's copy of the shot. sub_8224E368 with pitch 0.7
  ran without trouble (the sound itself is for the ear).
- IR (device 0x08 kept on by a test switch) draws on Plume: binocular lens, red scanlines,
  the client solid red.
- Marker for the victim's PC: (disarm 1, blur 0) as the Swap Mine's, told apart from an
  Unarmed punch by the attacker holding the sniper (a sniper holder cannot punch).

### Implementation notes (steps 2-9, 2026-12-06)

All code is in `src/pd_sniper.h` (header comments per mechanism), wired from `src/main.cpp`
(`PdSnipe*`) and `src/perfect_dark_hooks.cpp`; one scenario per step in `tools/test-scripts/snipe-*`.

- **Weapon (R1):** registry entry 0x42 (base and look 21). The primary is a copy of the
  rifle's shot: unk27 = -1 and recovery 59 (one shot every 75 frames), the Magnum's sound
  and noise, a muzzle flash, penetration 2. The secondary is the same shot named "Thermal
  Imager" (it replaces the Crouch special).
- **Damage (R1):** at chr_damage's entry on the shooter's PC: head (part 8) kills, body
  (torso 15, pelvis 7, 200/201; the head too when head_kill is off) takes body_pct of a full
  health, limbs limb_pct.
  A head kill through a shield needs the victim's PC too: its replay sub_821274A0 spends the
  whole hit on its own shield at 0x821276EC, so a marked hit (disarm 1 + blur 0 from a
  sniper holder, the Swap Mine's pair) with a full health amount jumps to 0x82127730.
- **Hip spread (R1):** networked shots are built by sub_8217C1E0 (spread f30 at 0x8217C358);
  offline 0x8217C064 (f31). A holder who is not aiming gets hip_spread.
- **Sound (R1):** pitched at 0x821799AC (every player's shot on every PC) and 0x821203B0.
- **Zoom (R2):** the zoom input is the **left stick Y while aiming**: the pad reader
  sub_8225D9F8 turns stick Y > 10000 into pad bit 0x00800000 (zoom in) and < -10000 into
  0x00400000 (out); bmove_process_input reads them at 0x820F3B58 into the movedata's zoom
  speeds 244(r1) / 240(r1). A hook at 0x820F4238 jumps past the continuous zoom (to
  0x820F4260) and steps one level per push. The gset zoom functions take 0x42 as the rifle
  (AsBase at 0x82185DE4 / 0x82185EBC / 0x82185FAC).
- **Glass (R3):** obj_damage gets the weapon as 0x42 in r6 (r30 later). At its glass check
  0x82220CF0 (pane damage s16 obj+76, its most obj+78) the damage is raised to the most:
  every pane the shot crosses breaks; the game sends each break to the other PCs.
  Penetration 2 gives collateral (one shot hit two players in line). Bulletproof glass is
  not handled (no arena with it). **A pane on a map with no portals crashes the game when
  it breaks** (its tick calls the portal function, sub_820E8BD0, for portal 0): test maps
  need two rooms and a connection.
- **Hit punch (R4):** at the replay's shield check (0x821276EC) on the victim's PC: the push
  vector at 88/96(r1) is added (knockback - 1) more times x the game's 0.75 (f32 at
  0x82002214) to player+388 / +396; blur on chr+728; a view kick through the app's look
  path; a red ImGui flash (not in F12 screenshots). The game's own damage display timer is
  player+252 (sub_820F8058, a per-damage-type table at 0x825C3CC0, 28 B a row).
- **Thermal (R5):** IR device bit 0x08 every frame while the sniper is held with the second
  function. **The selected function is a bit in the player config's gunfuncs (cfg+199,
  bit = weapon - 1, under the custom weapon's FuncBitWeapon)**; player+5547 is a flags byte,
  not the function.
- **Camo (R6):** the Chameleon's three RCP120 cloak hooks (0x8217CF08, 0x8217CF2C,
  0x8210904C) also serve the sniper while it is scoped with the first function. **The gun
  tick at 0x8217CF08 runs for every player on a PC**, so the camo flag is set per tick and
  only the local player can want it. The cloak alpha (0x82109394) of a sniper holder is
  raised to (100 - camo_pct)% + the shimmer; a hit on a cloaked holder does camo_damage
  times the damage (chr_damage's entry, shooter's PC). Like any cloak it hides the player
  from the radar and its name tag.
- **Crouch while scoped:** bmove_process_input reads the crouch keys while aiming only for
  weapons 21 and 22 (`cmpwi r3,21` at 0x820F3BC0, loc_820F3BB0); a PdHookCustomAsBase there
  lets the sniper crouch. Each press goes one height down (stand, duck, squat).
- **Thermal colours:** the IR scanner tints chrs (255, 0, 0, 128) in chr_render
  (stored at 96..108(r1), branch at 0x8211352C) and the first-person hands 0xFF000080
  (sub_821761F8, r28 at 0x82176768). Its lens sub_8215A388 (N64 bview_draw_ir_lens) redraws
  each row in up to three spans of a 640-wide space, multiplied by a colour (r4 at the
  sub_822501E8 calls): a flickering (v, 0, 0) at 0x8215A6CC, and 0xEE0000FF at 0x8215A778
  for a band [320, 320 + w(row)]. Under Thermal the tints become orange and both lens colours
  let green and blue through in one ratio (a multiply can't keep the rooms red and the bodies
  orange: the rooms carry green), so the picture is a heat palette: dim amber rooms, solid
  orange bodies.
- **Heat sources (Thermal):** placed mines, Laptop sentries, thrown Dragons and landed Detonator bolts are drawn
  in the bodies' solid heat orange (render colour 0xFFAA3CFF). Where: obj_render sub_82219F50 builds the object's
  colour, calls scenario_highlight_prop (0x8221A450), THEN rewrites it for the vision modes (visionmode player+16
  == 1 uses epcol player+632..634; under IR, objects with obj+64 bit 0x01000000 or obj+16 bit 0x40000000 get
  (0,0,0,70)) and packs it into the render data (184(r1) = renderdata+0x38, 0x8221A67C): a colour set in the
  highlight hook is lost under IR. The model draw sub_82219A70(prop, renderdata, xlupass) calls model_render at
  0x82219E0C (r25 prop, r27 renderdata) and then itself for each child (prop+28, next +32) with the SAME render
  data: the hook goes around that call (set, then restore at 0x82219E10). A thrown Dragon (self destruct):
  weapon 15, gunfunc obj+95 = 1, timer240 counts down from ~900 to 0 and stays 0 (armed); armed, it killed a
  player 200 units away. The first version drew screen-space points instead (5925ccb). Props: the active list
  g_Vars+1376 and the paused list g_Vars+1400 (both linked by prop+32; +1384 is the FREE
  list), and each prop's children (first at prop+28, then +32): a mine that lands against a
  crate becomes the crate's child. Held guns are children of their chr/player prop. A
  deployed sentry is an object prop (type 1) of object type 13 (OBJTYPE_AUTOGUN); `hidden`
  0x90 while it flies, 0x00020010 once stuck. A placed mine: weapon prop (type 4), its
  timer240 (obj+98) counting; a dropped mine (a pickup) has timer -1 and `hidden` 0x00100000
  (owner in bits 28-31).
  A Detonator bolt: weapon prop, weapon 86 (the bolt object), in pd::crossbow::g_detonator_bolts
  (every PC tags each Detonator shot, its own or replayed), timer240 -1 while flying, 0 once
  landed. A bolt in the floor turned up as another prop's child; one stuck in a player hangs
  from the player prop, so chr/player children are searched for bolts only.
- **Heat trails (step 11):** every PC records each other chr's feet (chr+0xB8 ground, prop
  x/z) every 10 level frames, alternating left/right, for trail_seconds. While Thermal is on
  they are drawn as ImGui dots, projected with the view's real fov (zoominfovy, player+6256;
  cham::MarkerAt takes a fov now). Each on-screen footprint gets a line test from the camera
  (sub_820E4E88, walls and doors) every 6 frames, so walls hide them.
- **Rules and simulants (R7):** host blob "SNIP" (version 2 since the heat trails, 20 u16s). Simulants fire it as
  the rifle (BotAs 21, primary only); their hits are marked too (HeldRecently knows
  simulants, or a simulant's hit would arrive as a real disarm). botact_get_shoot_interval60
  sub_820CD540 gives a simulant only the shot's recoil (unk24 + unk25) between shots: a hook
  at 0x820CD5A8 adds the sniper's recovery.
- **Model:** `tools/models/make_sniper.py` (files 0x28B-0x28E, slots 0xD11/0xD12, model
  0x19F). The rifle's high-detail first-person file 0x38C links mesh 0xA32 (low detail
  0x4CD -> 0xA31); its third-person model is 268 (0x10C) = file 0x35F -> mesh 0x85E
  (third-person file = model number + 0x253). Both atlases share one layout (1024 px).

## Cuckoo (branch claude-weapon, 2026-12-15 to 2026-12-16)

*Replaced by the Phantom (next section), reworked in place on the same branch: the Cuckoo's
code, plan, scenarios and make_cuckoo.py are in the history at b82488c. Its findings stand.*

The Cuckoo (0x43, Devastator base) throws eggs that "cuckoo" a player: they carry a clock bomb
(the Cuckoo Clock, 0x45, a Combat Knife copy) that they pass on with a punch. Plan and design:
`docs/plans/cuckoo.md`; code: `src/pd_cuckoo.h`, main.cpp "The Cuckoo".

**Online.**
- An explosion damages players only on the PC whose player owns it (the other PCs draw it and
  hurt only objects). A blast meant to hit everyone must be owned by a player whose PC is
  willing to send the hits; the Cuckoo's strike is owned by the carrier, and the player-hit
  messages its PC sends in the next 1.5 s are rewritten to name the giver as the attacker
  (hook at 0x8212A598, r3 = attacker).
- The explosion's source prop "none" must be -2, not -1: sub_821FA840 doesn't skip -1.
- A melee hit runs chr_damage on both the attacker's PC and the victim's PC (gset weapon =
  the held weapon): either PC can act on a punch landing, with the same facts.
- A thrown weapon's sync id is -1 when it is made; it gets one (1024 and up) a few frames
  later.
- Simulants' thrown eggs don't stick: the projectile tick (sub_82223548) breaks them on
  impact (sub_82214800).

**Game functions.** inv_give_single_weapon sub_82107108, bgun_equip_weapon sub_82172258,
inv_remove_item_by_num sub_82107298, chr_damage_by_dizziness sub_8212DD90 (a kill with a
credited shooter), explosion_create_complex sub_8214A048 (r10 = 0: it sends the network
message itself through explosion_create sub_821476E8). Simulants: botinv_give_single_weapon
sub_820CB078 (chr, weapon), botinv_switch_to_weapon sub_820CBC58 (chr, weapon, func),
botinv_remove_item sub_820CAF98 (chr, weapon), botinv_tick sub_820CC318 (hooked to keep a
simulant on the Clock). The death drop loop: 0x82221C94 (r31 = the weapon; jump to 0x82221D50
skips it).

**Models** (`tools/models/make_cuckoo.py`).
- Devastator: first person file 0x389 -> mesh 0x9DD (atlas 0x14A6, 1024², skinned; bone 33 the
  body, 35 the barrel, 37-39 the rounds), third person model 0x109 = file 0x35C -> mesh 0x836
  (atlas 0xF77, the same layout). Third person = first person x 10, the gun along -x, z up,
  y = minus first person's x.
- Combat Knife: first person file 0x38F -> mesh 0xA12 (atlas 0x154D), third person model 0x10F
  = file 0x362 -> mesh 0x849 (atlas 0xFA7); third person = first person x 7.5, the blade along
  -z. **The game draws the knife from a low mip level**: new parts textured from small solid
  spots (16 px) came out as the spots' average. Its new parts take their colour from the
  vertex colours over a large white square instead.
- Remote mine thrown/pickup: model 0x115 = file 0x368 -> mesh 0x858 (atlas 0xFC7). A throw's
  projectile model is funcdef_throw +0x14.
- Model numbers 0x195, 0x197 and 0x198 are weapons' third-person models (sub_821F4C68's table),
  not free. Taken here: 0x1A2, 0x1A4, 0x1A6 (solo-only objects of scale 409, in neither that
  table nor the MP pickups). Files 0x28F-0x298 and texture slots 0xD13-0xD17 taken.

## Phantom (branch claude-weapon, 2026-12-16 to 2026-12-19)

The Phantom (0x43, Rocket Launcher base) fires a slow cyan orb (Haunt): whoever it hits becomes
THE GHOST (one at a time), a melee hunter with the Wraith Hands (0x45, a Combat Knife copy) on
a clock, who must gather souls (kills) to be cured; the last soul is the next ghost. Exorcise,
its second function, harms only the ghost. Plan, design and every hands-on round:
`docs/plans/phantom.md`; code: `src/pd_phantom.h`, main.cpp "The Phantom"; models and the
cyan fire: `tools/models/make_phantom.py`; debug code: `tools/debug-bank/phantom.cpp`.

**Thrown orbs.**
- bgun_create_thrown_projectile sub_8217EEA8 works out the velocity into 112(r1) from the aim
  (96(r1)); the throw's network message takes it from f29-f31 (0x8217F328: both are set). The
  object is launched to the muzzle (the copy at 144(r1)) on its first tick.
- POWERED projectiles (flag 0x10, powerlimit -1, no accel) fly straight with no gravity.
- A thrown object turns each tick by its projectile's spin matrix (realrot = realrot x
  projectile->mtx, obj+0x1C x proj+0x20): an identity matrix stops the spin; realrot's rows set
  which way the model points.
- The object tick sub_82227B30 runs the projectile tick sub_82223548 (call at 0x822284B0, r26 =
  the object), then the weapon's own tick, and the frame is drawn after both. On a wall or the
  floor the projectile tick turns a sticky object to the surface, and bounces one meeting the
  floor at a shallow angle (its vertical speed flipped); a wall stick takes the projectile away
  (obj+0x48 = 0). A hook right after it sees all of this before anything is drawn.

**Moving through things.** bwalk_try_delta_nopush's r7 = the CDTYPE_* a move is tested
against (OBJS 1, DOORS 2, PLAYERS 4, CHRS 8, PATHBLOCKER 0x10, BG 0x20): the ghost's moves
leave out doors and objects. Wall phasing worked (probe P2) but broke maps, so it was dropped.

**Views.** The Slayer rocket's interlace view (visionmode 2, the check at 0x8218BA40, colours
before gDPSetEnvColor at 0x82156A60) works on Plume; the ghost uses the Chameleon's X-ray
instead, with its own range. Textured see-through walls were a NO-GO (probe P3).

**Explosions.**
- g_ExplosionTypes 0x825CBC70 (44 B a type): type 2 (the CamSpy's self-destruct, unused in
  multiplayer) made harmless (damage, damage radius and push radius 0) is the orb's burst.
- explosion_render sub_8214A1A8: colour word stored at 0x8214A48C (r11, r23 = the explosion,
  type at +980); the flames come from 50 frames, the table of texture pairs at *0x826499A4
  (textures 0xE1F-0xE50, the same one twice a frame), loaded at 0x8214A500 and 0x8214A51C and
  set with the XBLA gfx command 0xA5 (sub_82250250: 0xA5010000 | tile<<17 | number).
- bgun_create_fx's tracer switch (0x82174E38) knows only some weapons: the Phantom answers as
  the Falcon there for Exorcise's tracer.

**Textures.**
- The fire frames are resident (loaded at start-up). A streamed texture is loaded only when
  asked for with tex_request sub_82263688(manager 0x82655BE0, number): state 0 -> 2 and the
  streamer sub_82263470 loads it; ageing ones (4-6) go back to 3 (sub_82262AE8 ages them 3 -> 4
  -> 5 -> 6 -> 0 when unused). Drawing a texture doesn't ask for it. sub_8224B5F0 and its
  siblings (B618, B670, B7A0, B7C0) only mark a byte table at *0x8264A344: the remaster's
  texture-use recorder (sub_8224B8E8 reads and writes it as a file), not a loader.
- The renderer scales an N64 texture's coordinates by its record's N64 size (+12 width, +16
  height): a taken-over slot drawn with N64 coordinates must take its donor's, or it tiles.
- Resident textures from 0xD00 up (can't be taken over): 0xD42, 0xD72, 0xD74, 0xDA0-0xDA5,
  0xDB7-0xE9C.

**Models** (`tools/models/make_phantom.py`). Rocket Launcher: first person file 0x388 -> mesh
0x9E0 (atlas 0x14C3; sub-mesh 2 the loaded rocket, bone 37), third person model 0x108 = file
0x35B -> mesh 0x83E (atlas 0xF7E); the rocket model 0x11F = file 0x372 -> mesh 0x83F (atlas
0xF7E). Taken: files 0x28F-0x298, model numbers 0x1A2/0x1A4/0x1A6, texture slots 0xD13-0xD17
and 0xD50-0xD83 (without 0xD72, 0xD74).

## New looks: Chronos, the Chameleon, the Phantom (branch weapon-visuals, 2026-12-26)

Plan: `docs/plans/weapon-visuals.md`. Scripts: `tools/models/blender/{gun_kit,chronos_model,
chameleon_model,phantom_model}.py`, `tools/models/gun_build.py` and each gun's `make_*.py`.

| What | Found |
|---|---|
| Groups are not sub-meshes | An object's `g<N>` is the N64 file's display-list group. Falcon (mesh 0x9E5): 0 gun (bone 33, slide 37), 1 magazine (38), 2 the one in the left hand (41), 3 the scope (40, shown only by the scoped Falcon), 4 the silencer (33, its sub-mesh is number 7). Magnum (0x9DA): 0 gun (33, hammer 38, drum 34), 1-6 the loose rounds (46). Rocket Launcher (0x9E0): 0 gun (33, chamber sides 34/36), 1 the rocket (37). |
| Slide and silencer | The Falcon's reload racks the slide with the barrel, but the silencer stays: a tube on bone 33 must run back into the slide, or the silencer floats. |
| The Rocket Launcher's reload | Script 0x825D0900 shows part 0x28 (the rocket) at frame 24 and hides it at 76. The Phantom has its own copy of the ammo definition and script without the hide (`pd::phantom::InstallAmmo`); `PhantomSeatCapsule` moves the part from the hand to the chamber until the shot. |
| The chamber's sides | Joints 34/36 turn round the capsule's axis: shut = 45 degrees up from the bind pose, open = 45 down. |
| The shot | Thrown at 1800 or 3000 units a second it still stops at walls, doors and players. The object is hidden; every PC draws a spirit along its path (ribbons 0xD8A, head 0xD8B). |
| Ribbons | One draw has one colour, so a fade needs many small pieces in 24 steps, on a curve. A texture that wraps bleeds at t = 0 and 1: stay 3% clear of its ends. |
| Shine | The game's shine makes dark metal light grey: about 12-14 for dark metal, not 26-30; 16-20 when its texture is as dark as the Skedar guns' (sRGB about 40, 53, 59). |
| Thin lines | Engraved lines break into dashes when baked at 1024. Baking at 2048 and shrinking (`fine` in `gun_kit.make`) keeps them whole. |

## Drone (branch drone, 2026-12-20)

Plan: docs/plans/drone.md. Built on the mechanics probes' flying sentry
(docs/research/mechanics-probes.md, "Drone"). Weapon 0x46, base the Laptop Gun (14).

| Question | Answer |
|---|---|
| Look | The Laptop throw's funcdef_throw +0x14 (projectilemodelnum) = 0x1A0 (MODEL_CHREYESPY): laptop_deploy (sub_8221E5C8) builds the sentry with the CamSpy's model on every PC. A drone = an autogun (type 13) with modelnum 0x1A0. autogun_init_matrices reads the sentry's parts unchecked: obj_init_matrices (sub_82219560) at its `cmplwi r11,13` (0x822195DC, r31 obj) gets r11 = 0 for a drone, so the generic model_set_matrices draws it. Upright with our own rotation rows (realrot +0x1C, scale 1.5). |
| The weapon | Single use, held as an N-Bomb (gun look 0x1F): two throw functions copied from the Laptop's secondary, DISCARDWEAPON (0x00040000) kept, so the throw takes it from the hand. The thrown-projectile maker sub_821709E8's Laptop check (0x82170B28, r11) takes 0x46 as 14. The hand's function (hand +3) flips as the Drone leaves it: the mode is latched at the throw. A new throw while a drone is out: laptop_deploy frees the old sentry, and the new one often gets the same object (a flight on it again = a new throw); the old one's Laptop explosion follows just after. |
| Flight | The owner's PC flies it (eased velocity, hover 120 over the floor, a 5-unit bob) and sends {point 6 frames ahead, speed, yaw} every 6 frames on net channel 7; every PC moves its copy with obj_onmoved (sub_822123D0) and turns it. The throw's own flight is ended on the first move (record \|= 0x80000000, obj+0x48 = 0, hidden &= ~0x80). Patrol points: floor within 150 of the deploy floor (TestFindGround), a random height 60-240 over it, clear line + 40 past, room above. Every step is line-tested (25 past it) and stopped when blocked. |
| Sight | RicoFindWallVisible (the Carom's visible-geometry test, rooms from the drone's prop) let it see and fly through walls and doors. The game's collision test does it right: cd_test_los_oobok_findclosest_autoflags (sub_820E4E88) via PdSwapLineClear, rooms looked up from the start point, flags 0x22 (walls and doors; objects left out, as the drone is one). |
| Targets | Our own, on the owner's PC: the nearest chr in sight and range for which chr_compare_teams (sub_8211DB50, 2 = enemies) says enemy. The sentry's own bullets stay off (0x82207B08). A player's chr has no dying action: a player is down when player+224 (isdead) is set. Guard follows the owner along a trail of their positions (jumps back past 1500 or after 3 s with none in sight). |
| Attacks | Damage on the owner's PC with chr_damage_by_laser (sub_8212DDE0) and the owner's prop as attacker, gset {0x46, 0, 0, func}: it reaches the victim's PC (players and simulants) and the kill is the owner's on every PC (config +36 counts). A player's health is player+228 (bondhealth, 1 = full), NOT chr+256 (stays 0 for players). Every PC draws the beams from its own copies (beam_render after the Phantom's rays, colour join 0x82182C90). The target is sent by name (gamertag; a simulant "#" and its multiplayer number): players' multiplayer numbers differ per PC (each puts its own player first). The Laser's glow texture is blue: an amber tint gave green edges; red-orange 0xFF5A1E. Guard's blasts hit at `pd_drone_blast_accuracy` %; a miss is drawn past the target (side from a seed byte, the same on every PC). |
| Sounds | ps_create (sub_8222B0E8) at a point. The Laser's blast is SFXMAP_8043 (funcdef +0x3A); its stream has none: the gun loops SFXNUM_0065_LASER_STREAM by a handle (N64 bgun_update_laser). The drone repeats 0x8043 for the stream. |
| Shot | The game registers no shot on a flying sentry (mechanics probe). The shooter's PC tests its shots in shot_create's hook (PdRicoShot) against a 28-unit sphere at each other player's drone, for the shot function's damage (funcdef +0x1C), and sends the hit to the owner. |
| Explosions | They don't touch the object's damage (+0x4C). A hook in explosion_create_complex (sub_8214A048) after its prologue (0x8214A0A0: r31 source prop or 0, r30 position, r29 type, r26 the type's g_ExplosionTypes entry: +0x18 damageradius, +0x28 damage) sees every explosion on every PC; the owner's PC takes damage x4 with distance falloff. |
| Destroyed | prop_explode (sub_82205A18) on an autogun makes the explosion but leaves the object. Instead: the Laptop's explosion (type 3) credited to the owner, then every PC frees its copy with obj_free_permanently (sub_822129C8: obj, 1, 0), as laptop_deploy frees the old sentry. The sentry slot is reused fine by the next deploy. |
| Leavers | A player who leaves keeps their player slot (and config) on the other PCs, so their drone would stay: every PC frees a drone whose owner has sent no move for 5 s. |
| Respawn | A respawn takes the Drone from the inventory; the drone itself stays out. |
| Drawn in other rooms (2nd hands-on) | A prop is drawn only when one of its registered rooms is on screen, and a moved object keeps its old rooms: obj_onmoved (sub_822123D0) lagged behind the flying drone. PdDronePlace re-registers it (prop_deregister_rooms sub_821FA2F8, the list at prop+58 (s16, -1 ends it), prop_register_rooms sub_821FA350) when a room at its spot (RicoRoomsAt) is missing. |
| The weapon (2nd rework) | Base the Slayer (25): Deploy = a copy of the Laptop's secondary throw (ammo index 0, the Slayer primary's noise +8 and fire animation +0x0C, DISCARDWEAPON cleared, NoMuzzleFlash 0x2000 set); Change Mode = a 0x20-byte copy of the remote mine's Detonate. The Detonate press (sub_8220D220, PdHookSwapPress) toggles the mode for a Drone holder and clears the mine bit (no remote mine goes off). Ammo type 0x1D (no weapon uses it), capacity 3, no crate; the weapon pickup gives 1 (PdHookPickupAmount). Empty, the game keeps the 2nd function selected (hand +3 = 1) and refuses the toggle, as for the remote mines. The left hand (the detonator) gets a drone in its clip too (hand 1 +544). |
| A new drone over an old one | The game's own replacement: one Laptop explosion where the old drone hovers (not at the new one), on every PC; the new drone ignores Laptop explosions in its first second. |
| Launch | The owner's brain ends the throw's flight in its first frame, so "hidden in flight" hides nothing: every PC hides a new drone (obj +0x0C \|= 0x80000, OBJFLAG2_INVISIBLE) for 0.5 s and puts smoke_create_simple (sub_821601C0, type 3) and the Slayer shot's sound (funcdef +0x3A) where it was launched. |
| Cloak | chr+20 & 0x20000000 (pd_chameleon.h kChrHiddenCloaked): with `pd_drone_sees_cloaked` off, such a chr is never a target and a locked one is lost. |
| Models | make_drone.py: the CamSpy (file 0x771, its mesh 0x841 linked by a 0x18 node, atlas 0xF82) -> 0x299/0x29A, slot 0xD18; the Slayer first person 0x38A (mesh 0xA2F, atlas 0x15D8; the rocket is its second sub-mesh, bone 35) -> 0x271/0x272, slots 0xD19 (gun) and 0xD1A (rocket); third person model 0x10A = file 0x35D (mesh 0x85D, atlas 0xFE2) -> 0x273/0x274 as model 0x1B1 (solo-only, scale 409, in neither the third-person table nor the MP pickups); the remote mine's first person 0x393 (mesh 0xA26, atlas 0x15A0) -> 0x275/0x276, slot 0xD1C, drawn in the left hand through the Weapon field left_own_file. |

## Scorpion (branch scorpion, 2026-12-26)

Plan and results: `docs/plans/scorpion.md`. Code: `src/pd_scorpion.h` and "The Scorpion" in
`src/main.cpp`. Weapon 0x4C, the Rocket Launcher's body on the DY357's rules, as the PSG has the
Reaper's.

| What | Found |
|---|---|
| Missiles | Points of our own, not the game's homing rocket: that is one networked object a shot, takes its target from aim mode, and simulants fire it through another path. Every PC flies its own copy; the shooter's PC says where they are about 10 times a second. Copies were at most 45 units off. |
| Room for explosions | The game holds six at once, so two salvos can fill it. Without room, a burst of our own: damage worked out by each victim's PC, a ball of light, sound 0x809F. |
| Whom to seek | `PdDroneCloakHides` answers by the Drone's own setting `pd_drone_sees_cloaked` (on), so it let cloaked players be sought. Read the flag itself: `chr + pd::cham::kChrHidden & kChrHiddenCloaked`. |
| A sound that follows something | `sub_82242028` (snd_start) with a handle and a position in guest memory of our own: rewrite the position every frame. `sub_8224E3B8` = still playing?, `sub_8224E310` = stop. The engine is 0x1B4, the hoverbike's: it loops until stopped. |
| Textures | A texture that is drawn but was never asked for (`ShredWantTextures`) shows as another one. |
| The prongs | The first model, a barrel in two halves, lost what makes the Scorpion: three prongs in a star. `ScorpProng` gives each one's mouth in the hands, so that missile and flash leave it. |

## Pulsar DD-4E (branch pulsar, 2026-12-26)

Plan: docs/plans/pulsar.md. Weapon 0x4E on the DY357's rules, with the RC-P120's body and animations.

| Question | Answer |
|---|---|
| Same path on every PC | Each PC moves the orb itself, in whole steps of 1/60 s whatever the frame rate (`g_part60` keeps the rest). The owner's PC sends place and speed at each bounce and when it starts to float, so small differences don't add up. |
| Another weapon's shots with the Shredder's bolts | `pd::shredder::Bolt` carries its own weapon, damage, loss, number of bounces and `skin`: fill one in and add it to `g_bolts`. |
| Explosion strength | The game does up to four times the table's damage at once, and goes on hurting while the fire burns. An eighth of the damage wanted, in the table, takes about that much in all from someone 70 units away (`InstallBlast` in `pd_pulsar.h`). |
| Textures of our own | Drawing with a texture doesn't load it: ask for it first (`ShredWantTextures`), or the thing shows whichever texture was used last. |
| Drawing on the gun in hand | `ShredDrawQuads` rounds corners to a tenth of a unit, which breaks thin lines into dashes this near to the camera: pass `steps` = 100. The gun never hides what is drawn so. Put it only where nothing comes in front, flat on the metal, not turned to the camera. |
| The RC-P120's joints | 34 = the bolt, pulled back 5.7 units in the reload; 39 and 40 = the magazine. While it pulls, the hand is at x 2 to 7, y 3 to 9, z 3 to 15. A part of a new model that is there but not on joint 34 looks as if the hand passed through it. |
| Third-person model numbers | The table ends before 0x1BB. |

## Hydra (branch hydra, 2026-12-27)

Plan: docs/plans/hydra.md. Weapon 0x4D on the DY357's rules, with the Callisto's body, animations and weapon flags.

| Question | Answer |
|---|---|
| The trigger while the function changes | The game lets go of the trigger for a frame as it switches functions. A gun that fires on release would fire then, with the other function: fire one frame after the release, and drop the charge if the function has changed (`PdHydraTrigger`). |
| Whom a shot hit, also through a barrier | Read at `chr_damage`'s entry (`PdHydraTouch`), before the Warden's barrier takes the damage away. |
| The Callisto's files | First person lo 0x4C6 with mesh 0xA1C (hi 0x383 with 0xA1A); third person 0x356 with 0x84F. Joint 33 is the body, 40 the orb. |
| The Callisto's reload | The orb comes from the lower left and goes into the belly from below: its middle passes (2, -9, 15), (0, -4.5, 12) and is gone at (-1, 4, 10), in the mesh's units. Nothing else may be under z 8 to 18. |
| The Callisto's joints (first person) | 33 body; 35, 36 the shell's sides; 37, 38 the belly's sides; 39 the back; 40, 41, 42 the orb. In a reload 37 and 38 move up to 4 units and turn 20 to 32 degrees, 35 up to 3 units; 36 and 39 stay. A new mesh can be skinned to them (`gun_kit.py` `skeleton`), and the game code can swell them by growing a joint's axes just before the gun is drawn (`HydraNoteGun`). |
| Faces seen from behind | The game doesn't draw them. A strip that glows under a plate has to face outwards. |
| A light in a pit | What is drawn on the gun in hand is never hidden by it: draw the light flat in the pit's opening, moved to where the eye sees the floor through it. |
| `ShredWantTextures` with a list | It wants all three textures. A missing one is address 0, and the game crashes. |
| Small raised details in a bake | The bake looks from 0.3 above the game's mesh: a detail higher than that comes out black in the middle (eyes, pores). Keep them under 0.22. |
| Many effects at once | The frame's drawing buffers can run full, and the game doesn't check: about 64 beams crashed it. `ShredDrawQuads` now leaves out what doesn't fit (`DrawRoomFor`; one `[draw] no room left` line in the log). |

## The Toxious N5, the gas weapon (branch gas-weapon, 2026-12-28)

Plan: docs/plans/gas.md. Weapon 0x39 (the Door Decoder's number, used only in solo missions) on the DY357's rules,
with the SuperDragon's body, both its ammos and both its reloads.

| Question | Answer |
|---|---|
| Two ammos on a custom weapon | They work: copy both of the SuperDragon's `ammodef`s (weapondef + 0x1C and + 0x20) under other types. A hand holds the loaded rounds of each at + 544 and + 548. The game itself plays each one's reload. A pickup gives only the first: the second is added where the SuperDragon's is, at 0x8221D020 (`PdGasPickedUp`). |
| Which reload is which | Rounds: the hand brings part 0x28 (joint 42) to the rear well, part 0x2A (joint 39). Launcher: part 0x29 (joint 41) to the front one, part 0x2B (joint 40). In rest 0x2A and 0x2B show. |
| Swapping the two functions of a gun | Its two scripts for the change (weapondef + 0x0C and + 0x10) have to swap too. |
| The SuperDragon's files | First person lo 0x4C1 with mesh 0x9E2, third person 0x354 with 0x82C. Joint 33 is the body; the hands close round z 24 to 32 (grip) and z 65 to 72 (front grip), in the mesh's units. |
| Hiding people | `chr_has_los_to_chr` answers at 0x821184E8 (r31 looks at r29, r27 = seen): asked for each name tag and by the simulants. The crosshair asks someone else: player + 5708 is whom it is on, ready at 0x8218B460. |
| Pictures that face the camera, next to a wall | The wall cuts them in a straight line. Each puff is moved away from what is close to it and made as small as the place asks. |
| Model numbers | 0x1B7 is taken by it; 0x1A1 looked free but is the Chronos's. |

## The Argos R1, the spider launcher (branch argos, 2026-12-29)

Plan: docs/plans/argos.md; research: docs/research/argos.md. Weapon 0x3A (the AutoSurgeon's number, used only in solo missions)
on the DY357's rules, with the Tranquilizer's body.

| Question | Answer |
|---|---|
| Solid things drawn by our code | `ShredDrawQuads(..., solid)`: the N64 mode G_RM_AA_ZB_OPA_SURF, set again after `tex_select` (0x82196E58), which puts its own see-through one. Faces that look away are left out by us, or thin parts flicker. |
| Where a texture lands | The game reads it half a texel further on, counted in the N64's small picture: 16 pixels on ours of 1024. On a mapped model each face then shows a strip of its neighbour. `solid` takes it off; the glows and beams keep it, they were made with it. The picture's height counts from the top, Blender's from the bottom. |
| Who is looking | Each PC knows only its own player's view (the host the simulants'), and says when it begins and ends. |
| Something that runs after a player | The PC of whoever it chases moves it (their crosshair is exact only there) and sends 10 places a second; without news for 1.5 s the owner's PC takes it back. The floor: `TestFindGround`, step by step, 45 up and 120 down at most. |
| An explosion that hurts nobody | It spreads from the first room in its list. Where rooms overlap that can be the wrong one: `ExplodeAt` puts the room whose floor is below first. Used by the Argos, Pulsar, Toxious and Scorpion. |
| The Tranquilizer's joints | 33 body, rests at (0, -2.5, 0); 35 the capsule thrown out, 36 the one in the gun, 38 the hand's; 37 turns with the hinge and has no part. Reload: 1 the old one flies out, 39 the new one is in. The hand is closed round a grip 1.0 to one side, up to 1.7 at its top. |
| Our own room light | `ArgosLight`: the spider's metal follows its room's brightness. |

## The CI Rogue, "Hijack" in the code (branch hijack, 2026-12-29)

Plan: docs/plans/hijack.md; what was read in the code before: docs/research/hijack.md. Weapon 0x3B (the Explosives' number,
used only in solo missions) on the DY357's rules, with the Cyclone's body and reload.

| Question | Answer |
|---|---|
| A gun that hangs in the air | A free weapon object: `sub_8221E980(model, gset, chr)`, then `obj_place` `sub_82212470` with its place, rotation and rooms every frame, and the "uncollectable" flag. The game can reuse such an object: check its number, prop and flag before each use, and make it again. Its shots are ours. |
| Throwing a mine or a sentry without having it | The thief's PC calls the maker `sub_821709E8`, the others the replay `sub_82170F28` with the same sync id. Where it stuck is sent once it rests, and the copies move there. |
| Another owner for a device | obj + 64 (top 4 bits) is the owner, obj + 91 bit 0x80 marks a copy. Enough for a sentry. A mine gets the proximity mine's number too, and never asks whose it is. |
| Taking a player's gun | `bgun_disarm` with r4 = 1 only takes it out of the inventory: the hands go on showing it. The hands' flags and the rocket view are reset by us, then the fists are equipped. It does nothing during a change of weapon: try again for a few frames. |
| A gun that fires by itself | The trigger at 0x820F4190: r3 = 1 holds it down for an automatic gun; any other one needs it let go between two shots. The same random numbers on every PC (`dart::Noise`) keep the glitches at the same moments without a message for each. |
| Two colours of lights on one gun | Two textures; `PdHookMeshTexture` changes the number for the gun in hand only. Ask for the second one before it is needed. |

## The Hunter, "Beetle" in the code (branch beetle, 2026-12-31)

Plan: docs/plans/beetle.md; what was read in the code before: docs/research/beetle.md. Weapon 0x3E (the Tracer Bug's number,
used only in solo missions) on the DY357's rules, with the Mauler's body.

| Question | Answer |
|---|---|
| A supply without an ammo type | The ammo definition says type 0 and "no reserve" (flag 1). The game then never reloads the gun, never takes it for empty and always lets it be picked up again; the count is ours, written into the hand's clip every frame. A full player leaves the gun on the floor: 0x8221D498. |
| Weapon numbers 0x3D-0x3F | The player's tick takes them out of the inventory when their ammo type is empty (the list at 0x821808E0). `PdHookCustomGunStays` keeps ours. |
| The aim button for something else | 0x820F34A0: every way of working out "aims" (player + 296) has met there. `sub_821DBBC8(pad)` = the setting, 0 when aiming is held. The hook hides the aim from the game as long as a beetle is out, and until the button is let go after it is home. |
| The view from any place | 0x821005E0, the camera's place and rooms: give both, or walls are missing. No gun in that view: 0x821761F8. One's own body: 0x820FD6C4. The walk's input is emptied at 0x820F4498. Afterwards the old angles are put back. |
| A model right before the camera | Drawn by our code in the picture's own axes (the camera's look and up), nearer than any wall can come, with `DartDraw` at 100 steps, or it shakes. |
| Steering like the Guided Salvo without coming back | The point it flies to is never nearer than the beetle itself. |
| Going back the way it came | `Trail` in `src/pd_cityblock.h` keeps the way as corners and drops those that aren't needed. |
| Walls that only show (high ones, ceilings) | Their triangles (`g_Rooms` room + 68) exist only while the room is loaded (room + 2, u16), and the game loads rooms its player sees. `RicoLoadsRooms` lets the wall test load them. Found by the autopilot: beetles left the level. |
| The Mauler's joints | 33 body; 34, 37 and 38 are free for our code: the wing cases and the beetle hang there (`BeetlePoseGun`). |

## The Plasma Rifle (branch plasma-rifle, 2027-01-01)

Plan: docs/plans/plasma-rifle.md; what was read in the code before: docs/research/plasma-rifle.md. Weapon 0x3F (the Target
Amplifier's number, used only in solo missions) on the DY357's rules, with the AR34's body.

| Question | Answer |
|---|---|
| A scope that is open by itself | The Hunter's hook at 0x820F34A0 writes 1 to player + 296. With the "toggle" setting each press turns round what stood there, so a press is seen as a 0. |
| Why a scope may blink | Between two things that the gun does (a change of function, then a reload) the hand is idle for a frame or two. Open only after 0.1 s of it (`plasma::Wanted`). |
| A zoom of our own | Each frame the game reads the angle from the weapon's aim settings (definition + 0x24, first float; 60 degrees = no zoom). The gun has a copy of its own, and the scope writes there. |
| Walking while aiming | The walk's input (0x820F4498) is empty then, but it still has the stick's place at + 112 and + 148. Scaled into + 168 (strafe, full at 36) and + 172 (walk, full at 51). |
| No sight of the game's | player + 6092 holds the reasons for none, as bits; 0x4000 is ours. |
| A beam that doesn't swing | Its line must not change after the shot. Tied to the gun at one end and to its target at the other, it turns like a stick when its shooter does. |
| The game's own beams, larger | `beam_create` + `beam_render` on a beam of our own, type -2 (the Laser's Stream). Type 29 (the Laser) has a round flare at its near end, which at this size hides the target. Colour and width: `PdHookBeamColour`, by the beam's address; the width is in tenths of a unit. |
| An explosion without smoke | Byte + 0x24 of its row = 0. |
| Sharing an ammo type | The gun's ammo definition names the other gun's type; the name of the ammo and the most one carries are set at that gun. |
| An interface of our own over the picture | A list of shapes, worked out on the game's side and drawn by the app (`pd_plasma_visor.h`, `DrawPlasma`). The test pipe's `shot` leaves it out. |

## Last looks: the Demolition Bow, the Swap Mine, the Drone, the Longshot (branch last-looks, 2026-12-27)

Plan: docs/plans/last-looks.md. Models from scratch for the four that still looked like the game's guns
(tools/models/README.md); the versions painted over the game's are in `tools/debug-bank/last-looks/`,
the joint log in `tools/debug-bank/last-looks.cpp`. Measures are in the
first-person mesh's units (x = left, y = up, z = forward); the third person's are ten times as large, its muzzle to -x, up +z.

| Question | Answer |
|---|---|
| A bolt model of its own | The crossbow's shot 0x825D15E0 (secondary 0x825D1568) holds the thrown model's number at +0x40 (0x121 = file 0x374, mesh 0x832, no skeleton, tip to +z, 220 long). Local shots and replayed ones (0x821715DC) both read it there. The Detonator's own copy of the shot gets 0x1AC, whose g_ModelStates row loads file 0x316 at scale 409 (`pd::crossbow::InstallBolt`). Checked: 0x1AC on both PCs, 0x121 for the normal crossbow. |
| Free model numbers | No solo-only number of a gun's scale (409) is left; 0x1AC and 0x1AF have 4096, so the scale is set too. They are in the setups of stages 0x34 and 0x27 only, which the Arena menu doesn't offer. |
| Crossbow joints (0x38D, mesh 0x9D2) | 33 body; 34 LEFT limb, root (4.6, .9, -2.6); 39 RIGHT limb; 38 and 43 pull the string's middle, half each (rest z -13.2, ready about -22); 44 the bolt in the channel (nock z -13.7, axis y 1.25; ready: 7.8 further back); 45 (group 1) the hand's bolt, along x; group 2 the handle. The string slides at y 1.35. It is worn on the forearm, which passes under the body. |
| Sniper Rifle joints (0x38C, mesh 0xA32) | Its middle is x 5.5. 33 the rifle; 40 (group 1) the magazine, z -41.8..-31; 41 (group 2) the hand's; 36-39 are four curved pieces round the scope, not rounds as thought before: left out. The muzzle (part 50) is at (5.5, 6.23, 71.7). |
| Slayer joints (0x38A, mesh 0xA2F) | 35 is the whole rear pod, which the reload pushes in from behind: so the Drone sits at the back of its launcher. (Now the propulsor hangs there, see below.) The game never moves it on a shot: `DronePoseLauncher` (main.cpp) runs it down the rail, hides it while the launcher is empty and lets the hand bring the next. With a spare drone the clip refills at once, without the reload animation. |
| The CamSpy's model | Its mesh hangs on node type 0x18, as a head's: `glb2xbla.py --node-type 18`. |
| The game's blur from a bolt | It belongs to the bolt (weapon 86), not to the bow, so clearing the shot's flag 0x200 is not enough. `chr_damage` decides it at 0x8212852C (r20) for this PC, and again in the hit it sends (0x8212A598, r10): both are cleared for a Demolition Bow's bolt. |
| A bolt stuck in a character | Its prop keeps no place of its own; `chr_tick_child` poses it at 0x821088A0 (as a held gun), where its matrix is good. |
| Crossbow states | 4 = the shot: the string (joint 38) is let go about 10 frames after the real bolt is made (our bow lets it go at once: `kLoose` in pd_crossbow.h). Part 0x29 shows the hand's bolt: it goes off each time one is put down. |
| `PdRenderBeams` | It also runs in the turn of the other players in the match. What a weapon notes about the gun in our own hands must stay as it is then (return, don't reset). |
| The launcher's two parts | 35 is the propulsor now; the drone hangs on 34, which the Slayer never moves (100.2 ahead of 35), so the code can keep it on the propulsor, hide it, or run it down the rail. |
| Unused texts | L_GUN_145-148 (0x4C91-0x4C94, gun attachments) belong to no weapon: 4C91 and 4C92 are taken now. |
| Placed Swap Mines | The cyan pulse over a placed mine is weaker (38, and 100 on your next one, of 255), so the metal still shows. |

## Test tools added (branch weapon-research)

The pipe commands `give`, `equip`, `look`, `face <player|gamertag> [verta]`,
`tp`, `tp near`, `pos`, `track` and `watchplayer` (`src/pd_player.h`) are
described in `tools/test-scripts/README.md`. The research scenarios are
`research-tools`, `-hits`, `-ricochet`, `-ricochet2`, `-turret`, `-push`,
`-sentry`, `-tint` and `-handson`. They and the probes they switch on are in the
debug bank (`tools/debug-bank/weapon-research-scenarios/`,
`tools/debug-bank/weapon-research.cpp`); to run one again, restore the probes and
copy its folder back to `tools/test-scripts/`.
