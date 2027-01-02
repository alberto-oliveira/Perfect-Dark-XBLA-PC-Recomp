# Plasma Rifle: a heavy plasma gun and a plasma sniper that feed each other

**Status:** COMPLETE, 2027-01-01 (branch `plasma-rifle`). "Looks perfect now." Where the plan and the last sections differ, the last sections count.

## Context
You want Turok 2's Plasma Rifle as a guest weapon: a slow, heavy shot that is satisfying to fire, and a sniper as the 2nd function. Its frame should follow your pictures closely, with textures closer to Perfect Dark's.
On its own the sniper would be near the Longshot, and the two functions wouldn't need each other. The two twists you picked solve both.

**Your decisions**
- 1st function: heavy, light green, explodes, slow and strong.
- 2nd function: scoped by itself, a few zoom levels, a small dark green ball whose burst is only for show.
- Twists: **Afterglow** and **Plasma residue**. Visor: **Tracking visor**.
- In the scope you walk slowly, and the aim button zooms.
- The ball is fast but visible.
- It shares the FarSight's ammo. With both guns in a match, they eat from one supply. (Since round 2: the Charge Dart Rifle's.)
- A visor of our own design, its interface included: the **Containment ring**.

**My additions, which you can strike out**
1. A residue's burst sets off other residues near it.
2. Coated enemies glow in your scope even when they are cloaked.

## How it plays
| | 1st function: Plasma Blast | 2nd function: Plasma Sniper |
|---|---|---|
| Does | A thick, light green bolt that explodes on whatever it meets | A small, dark green ball; only a direct hit hurts |
| Aim | As any gun; the aim button zooms a little | Always scoped. The aim button steps 3x, 6x, 12x, and back to 3x |
| Leaves behind | **Afterglow** on every enemy its blast reaches | **Residue** where the ball lands, on a wall or on a person |
| Ammo | 2 | 1 |
| Best at | Close and middle range, corners, groups | Long range, finishing those who run, preparing a doorway |

**How the two work together**
- **Blast, then snipe:** whoever the blast reaches drips plasma for 5 s. In your scope they glow, behind walls too, so you know where they will come out. The ball itself doesn't go through walls.
- **Snipe, then blast:** the ball leaves a glowing blob for 8 s. A heavy blast that reaches it makes it burst as well, for more damage and a wider area. On a person, the blob goes where they go.

**The scope**
- It opens when you choose the 2nd function, and closes for a reload, a menu, death, a disarm, another weapon or the 1st function. After a reload it opens again at the zoom you had.
- You walk at 40% speed. The function button is the way out.

**The Tracking visor:** each moving enemy you can see has a small mark ahead of them: put the sight on the mark and the ball meets them. Someone who stands still, is behind a wall or is cloaked has no mark. Its look is the next section.

## The visor: the Containment ring
A ring of plasma held by three clamps, as in the gun's canister. Every part says something, and the middle stays clear.

```
              ___[####]___          (radar)
          .-'              '-.
        /                      \        <>   <- aim here
       |           |            |       :
       |         --o--          |       :
       |           |            |      [o]   <- a moving enemy
        \                      /
       [##]                  [##]
          '-._  ||||||||..  _.-'
    6x          rounds left           412
```

| Part | What it tells |
|---|---|
| **The ring** | The recharge. A shot breaks it open at the top; the two ends run round and meet again. Closed and bright: you can fire |
| **The three clamps** | The zoom. They move inwards with each step and lock with a small overshoot; the number stands at the lower left |
| **Cells along the lower edge** | The rounds in the clip, one cell each. The last three turn pale and blink |
| **The sight** | A dot and four short lines, with a dark outline so that it shows on any background. It brightens on an enemy |
| **Mark ahead** | A small diamond, joined by a dotted line to brackets round the enemy. It fills when your sight is on it |
| **Coated enemy** | The glowing figure, with a small arc beside it that runs out with the 5 s |
| **Your residues** | A small ring on each, also behind walls |
| **Distance** | At the lower right, to whatever is under the sight |

- **Picture:** dark green, darker outside the ring, with soft corners. Dim, but never so dark that you lose people near you.
- **Opening:** the clamps come in from the edges and the ring ignites between them, in a quarter of a second. Closing is the reverse, faster. You can fire as soon as the ring closes.
- **A hit** sends a ripple round the ring; a head shot a brighter one.
- **Colours:** dark green glass, light green for what matters, white only for the sight and "ready". No other colour.
- **Left free:** the radar, messages, and the game's own ammo display, where the spare rounds stand. The game's own sight is off for this function.
- **For everybody:** shape and position say the same as the colours do, so it works without seeing green well. It scales with the resolution. F8 has its brightness and a switch for the ring's movement, for this PC only.

**Rules**
- The heavy blast hurts you too, as a rocket does. Residue hurts nobody until a heavy blast reaches it. Then it hurts enemies and you, never teammates.
- Teammates are never coated and carry no residue. The balls pass through them.
- Only heavy blasts of this gun set residue off, anyone's. The kill goes to whoever fired that blast.
- At most 3 residues a player; a 4th puts out the oldest.
- Walls, closed doors and glass stop both shots. A raised Warden barrier stops them too, and its holder isn't coated.
- A head shot does high damage, but a shield still absorbs it.
- If the shooter dies, residue and glow stay until their time is up. If the shooter leaves, they go.
- Simulants use only the 1st function. They can be coated and carry residue, but don't react to it.

**What people see**
- **Shooter:** a strong kick and a bright flash; the coils flare white-green and cool down over the second until the next shot.
- **Victim:** green at the edge of the screen and a short countdown while coated; a glowing blob on them that others can see.
- **Everyone:** the bolt with its trail, a green explosion, the ball's thin trail that leads back to the sniper.

**Counterplay:** keep away from walls with the bolt coming. Once coated, don't run in a straight line, and wait the 5 s out. Change direction often under the sniper: the mark assumes you go on as you are. A scoped player is slow and sees little around them.
**Alone against one enemy:** everything works. Both combinations need only one target.

**Starting values** (today's: the last section): all `[host]` settings `pd_plasma_*`, also in F8 (full health = 8)
| Setting | Start | Setting | Start |
|---|---|---|---|
| Blast: direct hit | 5 | Afterglow | 5 s |
| Blast: explosion, at most / reach | 2.5 / 220 units | Residue: lasts / most | 8 s / 3 |
| Blast: speed | 3500 units a second | Residue: burst damage / reach | 2.5 / 180 units |
| Blast: time between shots | 1.1 s | Residue: sets off others | On |
| Ball: body / head | 3.5 / 9 | Zoom levels | 3x, 6x, 12x |
| Ball: speed | 9000 units a second | Walking speed in the scope | 40% |
| Ball: time between shots | 0.9 s | Tracking marks | On |
| Ammo: a blast / a ball | 2 / 1 | Clip / in a pickup | 10 / 20 |

A direct hit by the bolt adds the explosion at the same spot, so about 7.5 in all: nearly a kill, but not quite.

## The skeleton and the placeholder
**The AR34's skeleton**, which none of our guns uses: two hands, the left one at the front, and a reload that takes the magazine out and brings a new one. The DY357's rules underneath, as in our last guns. You passed on the AR34 before because its look was boring; here it only lends hands and movements.
**Placeholder:** the AR34's own model, until ours is ready.
**Depends on the model:** where shots start, the coil lights, the recoil slide.
**Fallback:** the Dragon's skeleton, if the left hand can't be made to fit the foregrip.

## The model
**Guest**, after your two pictures, built from scratch: no file or texture of Turok's is used.

| Part | From your pictures |
|---|---|
| **The signature:** the frame | Open skeleton stock with its slanted strut, and a carry bar that runs from the front collar back over the gun |
| Ribbed canister | Large, lying on top at the back, between the collar's bar and the tall rear block |
| Front collar | Angular, with cut corners; a thick ringed barrel above and a thin one below |
| Side plates | Broad, slanted edges, round rivets, small slots, the dark inset panel |
| Under it | Two cylinders side by side as the magazine, and the slanted foregrip |

- **Textures:** Perfect Dark's clean, dark polished gunmetal, with sharp slanting highlights and thin bright edges. No rust and no brown grime. Two metals only.
- **Light:** green between the ribs of the canister and in the side panel. It shows the state: bright when ready, flaring on a shot, then cooling; light green in the 1st function, dark green in the 2nd. The magazine's cylinders have a glowing window.
- **Movement:** the barrel slides back with the heavy shot. No other moving parts.
- **Reload:** the left hand swaps both cylinders as one piece.

## How it works
The shooter's PC (the host for simulants) decides launches, hits, who is coated and where residue lands, and sends each as one numbered message with the exact place. Every PC flies and draws the shots by the same rules. Scope, visor, marks and the glow exist only on the PC of whoever is scoped.

| For | Reused code |
|---|---|
| Trigger, ammo, orders, rules blob | `src/pd_pulsar.h`, `src/pd_psg.h` |
| Flight, walls, hits | `PdScorpHits`, `ShredNextSurface`, `FirstChr`, with a head test added |
| Explosion of our own row | `ExplodeAt` (`src/main.cpp`) |
| Green fire | the Phantom's `PdPhantomFireTable` and `PdPhantomBlastColour`, with another colour |
| Damage, shield, kill, barrier | `PdRiposteHurt`, `PdRiposteStopsMessage` |
| Residue on walls and people | the Arclight's emitters (`src/pd_fence.h`), `PsgBody` |
| Scope held open, button as zoom | `PdHookBeetleAim` (0x820F34A0) and `be::TakeAim`, shared with the Hunter |
| Slow walk | the walk step at 0x820F4498, as `PdDartWalk` and `PdBeetleWalk` |
| Visor colours | the Longshot's lens hooks (0x8215A6CC, 0x8215A778, 0x8211352C) |
| The visor's interface | the overlay (`ImDrawList` in `src/perfect_dark_app.h`), as `DrawHijackMark`; its shapes in a header of their own |
| Marks, and in sight or not | `cham::MarkerAt`, `PdDroneSees` |
| Glow through walls | `ShredDrawQuads` with `walls = false` |
| Kick | `AddLookTurn`, the gun's recoil numbers |

**New files:** `src/pd_plasma.h`, `src/pd_plasma_visor.h`, `tools/visor_preview.py`, `tools/models/make_plasma.py`, `tools/models/blender/plasma_model.py`, scenarios `tools/test-scripts/plasma-*`, `docs/plans/plasma-rifle-autopilot.md`.
**Changed files:** `src/main.cpp`, `src/pd_custom_weapons.h`, `src/pd_weapon_settings.h`, `src/pd_net_msg.h`, `src/perfect_dark_app.h`, `src/perfect_dark_hooks.cpp`, `packaging/modpack.txt`. One new hook, to switch off the game's own sight (`gset_get_sight`, its XBLA address to be found in step 1).
**Numbers:** weapon 0x3F, menu index 67 (the Wraith Hands move up), files 0x328-0x32B, textures 0xFA1-0xFA2, texts 0x4CD9, 0x4CBA, 0x4CBB and 0x4CF1, model 0x1AD, explosion row 24, ammo type 0x1A (the Charge Dart Rifle's), channel 24, rules key "PLSM", the shared function bit. All are confirmed in step 1.
The paused Shrike branch also adds a menu row; whichever is merged second moves up by one.

## Proven and new
From `docs/research/plasma-rifle.md`.
| Piece | How sure |
|---|---|
| Bolt, explosion, residue on walls, messages, visor colours, marks on screen | tested in earlier weapons |
| Scope held open by code, zoom by button, sharing the FarSight's ammo, no sight of the game's | read in the code |
| A ring, clamps and cells drawn and animated over the picture | the overlay is tested, this much of it at once is not |
| Walking at a share of the speed, glow through walls in a zoomed view | read in the code, needs a probe |
| Head or body from a flying ball, green fire, smooth marks over the network | guess, needs a probe |

## Steps
**Mechanics, on the placeholder**
| # | Step | Scripted test (copies) |
|---|---|---|
| 1 | Save this plan. The weapon: draw, fire, reload, change function, pickup, crates, all numbers confirmed | `plasma-base` (2) |
| 2 | Probes: A scope and walking, B glow through a wall, C head or body on a runner, D green fire | `plasma-probes` (2) |
| 3 | Plasma Blast: bolt, direct hit, explosion, damage to oneself, walls, glass, Warden | `plasma-blast` (3) |
| 4 | The scope: three levels, walking, and out of it in every listed case | `plasma-scope` (2) |
| 5 | The ball: flight, head, body, teammates | `plasma-ball` (3) |
| 6 | Afterglow: coated or not, through walls, time, cloaked, teammates | `plasma-glow` (3) |
| 7 | Residue: on a wall, on a runner, on a door; set off or not; the 4th; chain | `plasma-residue` (3) |
| 8 | The visor: dark green picture, marks; standing, behind a wall | `plasma-visor` (2) |
| 8b | The Containment ring: every part, opening and closing, at three resolutions | `plasma-visor`, and my preview pictures |
| 9 | Kick, flash, sounds, trails, the victim's screen | pictures and logs |
| 10 | Simulants using it and hit by it, also shooting the host's player | `plasma-sims` (2 + simulants) |
| 11 | The host's settings reach the others; the shooter dies or leaves | `plasma-rules` (3) |

**Model, in parallel**
| # | Step | Checked by |
|---|---|---|
| M1 | Measure the AR34: both hands, the magazine's path | my renders |
| M2 | Shape beside your pictures, and beside the AR34's outline | my renders |
| M3 | Textures, compared with a gun that is already in the game | my renders |
| M4 | Into the game: muzzle, coil lights, slide; first person, third person, floor, reload | script |

**How I check the visor:** the game's screenshots leave the overlay out, and I don't capture your desktop. So the visor's code makes a plain list of shapes, which the game draws; a debug switch also writes that list to a file, and `tools/visor_preview.py` paints it over the game's own screenshot. I can judge the layout that way. Movement and brightness are for your eyes.

**Both done:** `plasma-handson`, your changes, cleanup, docs, and the PR to `dev`. Each step is committed once its test passes.

**Main risks**
| Risk | Settled in | Fallback |
|---|---|---|
| The scope stays open when it shouldn't | 2, 4 | Standing still while scoped, as the Longshot |
| The glow doesn't draw through walls when zoomed | 2 | A bracket on the screen, as the CI Rogue's |
| Head shots feel unfair over the network | 2, 5 | One damage for every hit |
| Green fire looks wrong | 2 | A green flash and ring of our own |
| The visor gets in the way or looks busy | 8b, hands-on | Parts go one by one: distance, dotted lines, ripple |
| Marks jump about | 8 | Smoothed more, or hidden below a higher speed |
| The left hand misses the foregrip | M1 | Move the foregrip to the hand, or the Dragon's skeleton |

**Debug code (`TEMP_PLASMA`):** logs of every launch, hit part, coating, residue and scope change; switches to force the scope, a coating or a residue, and to keep effects on for pictures.

## Verification
**Scripted:** `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario plasma-<step> -ExtraArgs pd_file_override`, from the worktree. I read the logs of every copy and the game's own pictures. Scripts can't judge feel, sounds, texts on the screen, or whether the marks help.

**Your hands-on, once, at the end:** `"tools\Build and Test.bat" -Copies 3 -Mute -Scenario plasma-handson -ExtraArgs pd_file_override`. You can do it alone: the two other copies are targets, one standing and one running. Felicity's main corridor; no simulants, no Shields; every custom slot is this gun, with a Falcon 2 and a CMP150. A second scenario on Villa gives the sniper some distance. The model opens in Blender at the same time.
1. First person: place, size, hands. Does the frame match your pictures?
2. Third person and on the floor.
3. Draw, both shots, reload, change of function.
4. Is the heavy shot satisfying: kick, sound, explosion, time between shots?
5. The scope: walking, zoom steps, getting out.
6. The visor: is the recharge clear without an explanation? Is anything too much, too bright or too small? Do the marks help?
7. Without reading anything: would you discover the glow and the residue by yourself?
8. Is it fair to the victim? Which F8 values feel right?
9. The name.

**Left for the autopilot:** `docs/plans/plasma-rifle-autopilot.md`, filled in while building.

## As built (before the first hands-on)
| Planned | Built | Why |
|---|---|---|
| The game's explosion does the blast's damage | It only shows, and breaks glass and objects. Each PC hurts the people it runs, once: bolt and explosion together | The game's hurts for as long as its fire burns: 1.4 in all for a setting of 0.2 |
| (nothing) | The blast pushes whoever it hurts a little (`kPush`) | The game's own push went with its damage |
| (nothing) | The blast has no smoke | The rocket's hid the coated enemy for seconds |
| A hook to switch the game's sight off | The player's field +6092, which the game's own `sub_82178918` uses | No new hook is needed |
| Visor colours by the lens hooks | The glass is drawn by the overlay | Its edges can be soft, and it opens with the ring |
| Walking: the input scaled | Aiming, the game leaves the walk empty, so it is filled in from the sticks (movedata 112 and 148 into 168 and 172, with 20 on) | Scaled, one stood still |
| The gun in the scope: not said | Hidden while the visor is open | It filled the zoomed view |
| (nothing) | The shot that empties the clip is paid for 0.4 s later | The reload cut the recoil short |
| The glow in the scope | Weak on somebody in plain sight, strong through a wall | It hid the one to aim at |

**Checked by script, on every PC:** both shots, damage by distance, head and body, teammates, coats, residue on walls and people, setting it off and the chain, the fourth one, walking and zoom in the scope, out of it for a reload, a menu, another weapon and death, balls at the mark ahead of a runner, the Warden's barrier, the host's settings, simulants shooting it.
**Never tested:** residue on a door that opens, a cloaked enemy, the scope when the gun is taken or knocked away, the sounds and texts.

## Hands-on, round 1 (2027-01-01)
| You asked for | Done |
|---|---|
| A leaner gun: the stock almost half of it, a longer barrel | Measured on the side picture and built again: the stock 38% of the length, the barrel a quarter, a slimmer body, a smaller canister. It sits a little further aside, and a shot throws it back less, so that its rear doesn't fill the corner |
| The grip and the magazine as in the picture | The grip leans forward. The magazine is flat and rectangular: a dark cartridge with a longer one on each side, and a blue strip down the edge |
| The 1st shot a ray, and lighter | A thick straight ray from the muzzle, 1500 units long, nearly white with a light green glow. It flies twice as fast (3500 to 7000 units a second), or it would still look like something thrown |
| A smaller explosion | Its fire is half as large; its reach went from 220 to 180 units |
| The 2nd shot smaller and darker | The ball is three quarters as large and a darker green, as are its trail and its flash |
| A more beam-like sound for the 1st shot | The Laser's, deep and doubled. F8 has three more to compare, for this PC only: "Blast: sound" |

Left alone, as you liked them: the scope and the visor.

## Hands-on, round 2 (2027-01-01)
"Looks almost perfect now."

| You asked for | Done |
|---|---|
| Something on the gun that says it has a scope, such as a small monitor | A slim scope on the carry bar: a green lens in front, and a monitor at the back that shows the visor's ring, clamps, sight and cells. One sees it in first person |
| The ray bends if one shoots while moving | It ran from the muzzle onto the line of the sight, a bend that only shows from the side. Now it is one straight line from the muzzle to where it will end, and its start stays at the muzzle while it is still coming out |
| The scope blinked while it was being opened | Between two things that the gun does, such as the change of function and a reload, it is idle for a frame or two, and the scope opened just then (in your match's log: open for 2 frames). It now waits 0.1 s. Closing it with the aim button held also dropped the aim for one frame |
| Another sound for the 2nd shot | Both shots had the Laser's. The ball now has a short, high crack (the FarSight's and the Mauler's, higher). F8 has three more: "Sniper: sound", for this PC only |
| Ammo from another gun than the FarSight's orbs | The Charge Dart Rifle's Energy Cells: the other gun after Turok 2's, and the name suits both. A pickup or crate of this gun still gives 20. How many one carries is the Dart Rifle's setting (48) |

## Hands-on, round 3

| You asked for | Done |
|---|---|
| The monitor turned a little to the side, as one would hold the gun | On the scope's left side, where the head of whoever holds it is, still facing straight back: your own placing in `plasma_textures_v4.blend`, to the hundredth. (First I had turned it 25 degrees, which wasn't what you meant.) A hinge holds it, and the scope's rear end has an eyepiece |
| Your values as the defaults | The table below. What isn't in it stays as it was |
| The blast's ray bends if one turns while shooting: use one of the game's beams | It is now the game's own beam, that of the Laser's Stream (`beam_create`, `beam_render`; the 1st function's has a round flare that hid the target), drawn three times over, larger and green. Its line is fixed in the world when it is fired, as the Laser's: before, its start stayed on the gun and its end on the target, so it swung between them. The streak is shorter too (700 units, it was 1500), so it is out of the barrel in a tenth of a second. The faint line that stayed behind it is gone |

| Setting | Was | Now |
|---|---|---|
| Blast: direct hit / explosion at most | 5 / 2.5 | 4 / 1.5 |
| Ball: body (the head stays at 9) | 3.5 | 3 |
| Afterglow | 5 s | 7 s |
| Residue: lasts / most / burst damage | 8 s / 3 / 2.5 | 5 s / 2 / 2 |
| Clip | 10 | 8 |
| Blast: sound | `beam` | `beam_heavy` |

## Hands-on, round 4

"The beam looks great now", and no more blinking.

| You asked for | Done |
|---|---|
| The monitor where you put it in `plasma_textures_v5.blend`, so that it doesn't hide the barrel, and the scope made to fit | The monitor is exactly there. The scope ends a little earlier, with a closed, tapered back, and no eyepiece, which the monitor would cover. A short neck with a tilt pivot holds the monitor from behind, in place of the hinge. The light on the scope's side moved forward, out from under the neck |

## Glass (2027-01-01, branch `friends-release-8`)

You saw that the blast didn't break Grid's glass floor. The blast left it to the game's explosion, which measures to the middle of a pane (a large one is too far away even when hit) and hurts it by the blast's damage, which is small here.
Now a blast, and a residue that it sets off, breaks every pane within 60% of its reach (the size of its fire) that no wall covers: `PlasmaBreaksGlass`. The shooter's PC does it, and the game tells the others.
Tested by script with 2 PCs (`plasma-glass`), the host and then the joined player shooting: Grid's floor and Atrium's panes break on both, and grow back. Felicity's windows never break, for any weapon: the game marks them so (object flag 0x20000).
The sniper's ball still breaks nothing; it leaves its residue on the glass.

## The final numbers

| Plasma Blast | | Plasma Sniper | |
|---|---|---|---|
| Hit / explosion at most / reach | 4 / 1.5 / 180 units | Body / head | 3 / 9 |
| Speed, time between, cost | 7000, 1.1 s, 2 rounds | Speed, time between, cost | 9000, 0.9 s, 1 round |
| Afterglow | 7 s | Residue: lasts / most | 5 s / 2 a player |
| | | Residue: burst / reach / sets off others | 2 / 180 units / yes |

Clip 8; 20 Energy Cells in a pickup or crate, from the supply it shares with the Charge Dart Rifle. Zoom 3x, 6x, 12x; 40% walking speed in the scope.

## Never tested
- A residue on a door that opens, coated enemies who cloak, and the gun being taken away while its user is scoped.
- What the scripts can't reach is in [the autopilot document](plasma-rifle-autopilot.md).

The debug code and the development scenarios are in `tools/debug-bank/` (`plasma.cpp`, `plasma-scenarios/`).
