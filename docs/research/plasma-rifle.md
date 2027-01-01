# Plasma Rifle: code research (branch `plasma-rifle`, 2027-01-01)

A guest weapon after Turok 2's Plasma Rifle. 1st function: a slow, heavy, light green shot that explodes. 2nd: a plasma sniper that scopes by itself.
This is reading only; nothing was run. What was built differs in places (the ammo, the shape of the blast): `docs/plans/plasma-rifle.md`, and for what
turned out about the engine `custom-weapons.md`, "The Plasma Rifle".

**How sure each claim is:** **[tested]** = proven in a match by an earlier mod; **[code]** = read in the game's or our code; **[guess]** = not checked.

## The user's choices
- **Afterglow:** the heavy blast coats enemies in plasma; for some seconds they glow in the scope, even behind walls.
- **Plasma residue:** the sniper ball leaves a glowing blob where it lands, on a wall or a person; a heavy blast that reaches it makes it burst too.
- **Tracking visor:** a dark green picture, with a mark ahead of each moving enemy in sight.
- **Scope:** on as long as the 2nd function is selected. One walks slowly in it, and the aim button steps through the zoom levels.
- **The ball** is fast but visible, so moving targets must be led. Its burst is only for show.

## Questions and answers
| # | Question | Answer | |
|---|---|---|---|
| 1 | Can the 2nd function hold the scope open, with walking and the aim button as zoom? | Yes, with hooks that exist already | [code] |
| 2 | Can an enemy glow through walls, for one player only, while scoped? | Yes: `ShredDrawQuads` has a mode without walls | [code] |
| 3 | Can the picture be dark green? | Yes: the Longshot's thermal picture with other colours | [tested] parts |
| 4 | Can a flying ball tell a head from a body? | Not with today's test; a small addition to it | [guess] |
| 5 | The heavy shot, its green explosion, the residue | Parts of the Scorpion, Phantom and Arclight | [tested] parts |
| 6 | Which skeleton? | The AR34's | [code] |
| 7 | Ammo, with no free type left? | The FarSight's orbs, shared | [code] |
| 8 | Free numbers | Enough, weapon 0x3F included | [code] |

## 1. The scope
The player's input step is `sub_820F2988`.

| Need | How | |
|---|---|---|
| Scoped without the button | At 0x820F34A0 the game has just worked out `player+296` (1 = aiming). `PdHookBeetleAim` is there already, for the Hunter: the same hook notes the button for us and stores 1 | [tested] for 0, [code] for 1 |
| The button as zoom | The noted value, one step a press. With the game's "toggle" aiming the field flips at each press: a change counts as a press. `be::TakeAim` handles both | [tested] |
| Our own zoom | At 0x820F4410 an aiming player's view comes from `gset_get_gun_zoom_fov` (`sub_82185DD0`), which for a gun without manual zoom reads the zoom fov (+0) of its aim settings (weapon definition +0x24). Ours gets a copy of its own, written at each step | [code] |
| No clash with the zoom keys | Only guns with the "manual zoom" flag read the forward and back keys as zoom, so ours doesn't have it | [code] |
| Walking | The walk input is read whether one aims or not. At 0x820F4498 our hooks already change it (Charge Dart, Hunter): scaled, it gives a slow walk | [tested] for 0, [guess] for a share |
| The mouse | `pd_aim_sens.h` reads `player+296` and the view's fov, so aim sensitivity and zoom matching work by themselves | [code] |

Two cautions:
- While aiming, the game also lets the stick move the crosshair about the screen. With a mouse the Longshot shows no such problem; with a gamepad it is as for any scope.
- The scope must close by itself: in a reload, on death, when disarmed, when a menu opens, when the weapon or function changes.

**The sight:** `gset_get_sight` gives an unknown weapon number the plain sight. The scope's picture is therefore ours, drawn as the Hunter's view is.

## 2. Afterglow
- **Who is coated** is decided by the shooter's PC when the blast goes off, and sent to everyone in one message: names and a duration. Each PC shows the drips on the coated one; only a scoped Plasma Rifle sees the glow through walls.
- **Drawing it:** `ShredDrawQuads(..., walls = false)` draws through everything [code]. A few soft glows along the body (`PsgBody`: feet and head) make a figure. It is no exact outline of the body; that would need the game to draw the character a second time.
- **Fairness:** the coated player sees green at the edge of their screen and a short countdown.
- It should show a cloaked enemy too: plasma sticks to a cloak. That is a rule to confirm with the user.

## 3. The Tracking visor
- **Picture:** the Longshot turns the IR scanner's red lens into an amber one (hooks at 0x8215A6CC and 0x8215A778, body tint at 0x8211352C) [tested]. Dark green is the same with other numbers, and its body tint can be weak so that people aren't solid shapes.
- **The mark:** each frame this PC notes where every enemy is. From the last quarter second comes their speed, and from the ball's speed the time it needs. The mark is where they will be then. `MarkerAt` puts a point of the world on the screen for any fov [tested].
- Only for enemies in sight: `PdDroneSees` tests walls and glass [tested]. Not for teammates or the cloaked (unless coated). Slower than about 60 units a second: no mark.
- Other players' places arrive over the network and glide, so their speed is a little uneven: smooth it [guess].

## 4. The ball and the head shot
- The ball is a point of ours that every PC flies, as the Hydra's mark orb and the Scorpion's missiles [tested]. The shooter's PC decides what it hits and sends it. At 9000 units a second it covers Felicity's longest corridor in about a third of a second.
- It moves 150 units a frame, so the whole step is tested as a line: `FirstChr` does that [tested].
- `FirstChr` sees a body as one upright capsule. For a head shot, take the point where the line passes closest to the capsule's axis: a head shot if it is in the top 30 units and within about 20 units of the axis. Crouching is covered, as the top follows the eyes [guess; to be measured].
- Damage goes through `PdRiposteHurt`, as in the last guns: shield first, kill credited [tested]. So a head shot is high damage rather than the Longshot's "through the shield".

## 5. The heavy shot and the residue
| Part | From | |
|---|---|---|
| The bolt: thick, short, 3500 units a second | the Scorpion's flight, the Shredder's bolts for the look | [tested] |
| Explosion | `ExplodeAt` with a row of our own in the explosion table; it also hurts the shooter | [tested] |
| Green fire | the Phantom's cyan fire (its 50 pictures are in the override files; `PdPhantomWantFire` loads them) times a green colour: explosions have a colour word each, `PdPhantomBlastColour` | [tested] parts, the green is a [guess] |
| Kick | view kick (`AddLookTurn`), the gun's own recoil numbers | [tested] |
| A residue on a wall | a point of ours, as an Arclight emitter, named by owner and number | [tested] |
| A residue on a person | the same, kept at a fixed offset from them, turning with them | [code] |
| A residue on a door or lift | the Argos has this bug open: it hangs in the air when the door leaves. Simplest: it goes out when nothing is behind it any more | [guess] |
| Its burst | damage of our own, as the Arclight's Overload, with a drawn burst. Real explosions are limited to six at once, so only the heavy shot uses one | [tested] |

Explosions hurt through doorways as the game works it out. A residue's burst uses a plain line test.

## 6. The skeleton: the AR34's
| Body | Hands and reload | Fits? |
|---|---|---|
| **AR34** (0x11) | Two hands, the left one under the front; old magazine gone at frame 21, new one in hand at 50, seated at 72 | **Best.** The Plasma Rifle is held just so, and none of our guns uses it |
| Dragon (0x0F) | Two hands; magazine taken at 17, back at 41 | The fallback |

- In the picture two cylinders hang side by side between grip and foregrip. They are the magazine: the left hand swaps both as one.
- You once passed on the AR34 as "too boring". That was about its look; here it only lends the hands and the reload.
- Files: first person 0x37E and 0x4B7, third-person model and meshes to be read in step 1. Rules underneath: the DY357's, as in our last guns, with the AR34's weapon flags.
- Where the left hand really sits, against the slanted foregrip of the picture, is the first thing to measure.

## 7. Ammo
All 33 types are taken. The FarSight's orbs (type 6) suit it: glowing, rare, and with a slot of their own in the ammo crates, so crates work without new code. Carried: 100 at most; the FarSight's pickups give 10.
- A heavy shot costs 2 and a ball 1. Clip 10.
- With a FarSight in the same match, both guns eat from one supply.
- The alternative, ammo types given out per match (`next-weapons.md`, section 7, step B), would change ten weapons.

## 8. Numbers
| What | Number |
|---|---|
| Weapon | 0x3F (the Target Amplifier, solo only). In every gun and pickup function that compares with it, 0x3D or 0x3E is compared too, and the Shrike and the Hunter use those. Six of the functions were read: all treat the numbers alike, but for one that calls 0x3D and 0x3F the same and leaves 0x3E out (`sub_821694E0`), which the Shrike passes. `PdHookCustomGunStays` covers it already |
| Menu index | 67 at the earliest; the Wraith Hands move up by one. The Shrike's branch also adds a row, so whichever is merged second moves |
| Files | 0x328-0x32B (empty places of unused characters, as the Hunter's) |
| Textures | 0xFA1 (gun), 0xFA2 (spare): free by `slot_users.py` |
| Texts | 0x4CD9 ("Big King Rocket", used by nothing) for the name; 0x4CBA, 0x4CBB and 0x4CF1 (descriptions of vanilla items, seen only in the solo inventory) for the functions |
| Third-person model | 0x1AD, half a hangar door of one solo mission that is no arena of ours; its scale of 4096 must be set to 409 |
| Explosion row | 24: in the N64 source only one solo cutscene uses it |
| Message channel | 24 |
| Rules key | "PLSM" |
| Function bit | the shared one |

## 9. Simulants
- **As users:** the heavy shot only, aimed as the Pulsar's `PdPulsarBotShot`. Scope and balls are for players.
- **As victims:** they can be coated and carry residue. They don't react to either.

## Probes: the first steps of the plan
| | Probe | If it fails |
|---|---|---|
| A | The scope held open by code: walking slowly, three zoom levels, and out of it cleanly in every case | Standing still, as the Longshot |
| B | The glow through a wall in a zoomed view | A marker on the screen, as the CI Rogue's brackets |
| C | Head or body, from a flying ball, on a running player on another PC | One damage for every hit, and a smaller body |
| D | Green fire | A green flash and ring of our own over a plain explosion |

## What the design should take from this
1. Nothing breaks it. All four choices stay as the user made them.
2. Afterglow is a glowing figure, not a sharp outline.
3. The gun shares the FarSight's ammo.
4. A head shot is strong damage; it doesn't ignore a shield.
