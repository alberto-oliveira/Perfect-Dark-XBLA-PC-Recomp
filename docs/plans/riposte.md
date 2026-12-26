# The Riposte ("Warden" in the game)

The players see "Warden" (the user's pick, 2026-12-26), with the functions Pulse Shot and Barrier;
the code, settings and files keep "riposte".

Claude's own mod (2026-12-25; the user left the choice open: something that lasts, not a gimmick).

## Why this one

What the game and the mods already have, by what a weapon lets you *do*:

| Verb | Weapons |
|---|---|
| Hurt, from near or far | nearly all, the Shredder, the Longshot |
| Control the victim | Chronos, the Charge Dart Rifle, the Tranquilizer |
| Hide, see, spy | the Chameleon, the FarSight, the Drone |
| Move, trade places | the Swap Mine |
| Tie players together | Gemini, the Phantom |
| **Defend** | **nothing**: a shield is something you pick up, not something you do |

Ideas weighed (from `docs/research/mechanics-probes.md` and a look at other shooters):

| Idea | Verdict |
|---|---|
| A barrier that catches fire and sends it back | **Chosen.** It answers every other weapon, so it stays interesting as the roster grows. Both sides have decisions to make |
| Push Gun (knockback, launches) | Good, but few arenas have drops to push people into |
| Smoke / darkness | Simulants see through both; name tags show through smoke |
| Homing bolts | Less skill for the shooter, nothing to do for the target |
| Movement mod (dash, slide) | Changes every fight and arena at once: a decision for the user |

Shooters that catch bullets (Titanfall's Vortex Shield) keep it fair with a cap, an energy pool and
a cooldown. The Riposte has all three, and a way to beat it: break it, and what it caught is lost.

## How it plays

**1st function, Pulse Shot:** a steady single shot a click, accurate, a little weaker than its rivals. Uses the K7's ammo.

**2nd function, Riposte:** hold the trigger and an energy barrier stands in front of you.
- It stops what comes from the front (60 degrees each way). You walk slower and can't shoot.
- What it stops is **stored**. Let go, and it all leaves as one lance of light, where you aim.
- **Perfect catch:** a hit in the first 0.3 s costs no rounds and stores half as much again.
- The barrier lives on the **rounds in the clip**: hits and time use them up.
- **Broken** (no rounds left): what was stored is gone, and the gun has to be reloaded.

| Against it | |
|---|---|
| Stop shooting | the barrier drains by itself, and there is nothing to send back |
| Go round it | the sides and the back are open |
| Punch | melee goes through |
| Explosives | half of a blast gets through |
| Concentrate fire | it breaks, and the stored energy is lost |
| Another Riposte | catches the lance, and sends it back again |

## Rules (host settings, `pd_riposte_*`)

| Rule | Default |
|---|---|
| Pulse Shot damage (full health = 8) / clip | 1.4 / 20 |
| Pulse Shot: fire rate | 100% = 4.3 shots a second |
| Barrier: damage a round stops / rounds a second while up | 1.2 (a full clip: 24; a K7 does about 3 a hit) / 1.5 |
| Arc, each side | 60 degrees |
| Perfect catch: window / bonus / cooldown | 0.3 s / 50% / 0.5 s |
| Stored: the most / how much goes back | 16 / 60% (so at most 9.6: enough for full health, not for a shield on top) |
| Blasts stopped | 50% |
| Walking with it up | 60% |
| Simulants raise it | 40% of the hits they see coming |

## How it works

| Piece | How |
|---|---|
| Stopping a gun's hit | Every hit reaches the victim's own PC through sub_821274A0. The hook at its entry returns at once: no damage, push, blur or disarm. The victim's PC decides, so what the defender saw is what counts |
| Melee, poison | The hit message names no weapon (and its flag in r9 is 0 for plain shots too). A punch: the attacker's weapon, which every PC knows, can only punch; or it can punch too (a pistol whip) and they are within 120 units. Poison is worked out on the victim's own PC: such hits are noted at `chr_damage`'s entry |
| Hits worked out on the victim's own PC (any on a simulant; a simulant's on the host's player) | The game takes the health inside `chr_damage` itself, never through sub_821274A0 (only other PCs' shots arrive there). So the hook at `chr_damage`'s entry stops those (`PdRiposteStopsHere`) |
| Blasts | `chr_damage_by_explosion` sub_8212DF58 (r7 = where it went off) runs on the PC of whoever set it off. Against a raised barrier, the damage goes as our own `kBlast` message, and the victim's PC splits it |
| Hold and release | The trigger is held back at 0x820F4190, as the Charge Dart Rifle's |
| The lance's damage | A message names the victim and the amount; the victim's PC deals it, shield first |
| The clip as energy | `ri::Sync`: the barrier keeps the fraction of a round, the game only whole ones; when the game changes the clip (a shot, a reload), its number counts |
| Slower walk | `PdSlowMoveClock`, as the Slow Gun's |
| Barrier seen by all | Up / down / broken / hit messages; every PC draws it |

Numbers: weapon 0x49, menu index 57 (the Wraith Hands move to 58), files 0x2C4-0x2C7, model 0x1B9
(in no level's setup), textures 0xD88-0xD89, channel 11, rules key "RIPO".

**The look:** a compact Institute carbine on the K7 Avenger's skeleton: brushed pale metal shells over
gunmetal, four short emitter blades round the muzzle. The barrier is a curved wall of hexagons, teal when
empty, amber as it fills; the gun's cells show the same colour.

## Steps

| # | Step | Test (2 copies) |
|---|---|---|
| 1 | The weapon, its functions, the barrier's rules, stopping hits (**go/no-go**) | `riposte-block`: front, side, back, melee, blast |
| 2 | Storing, the lance, perfect catch, breaking, refill | `riposte-return` |
| 3 | Drawing: barrier, hits, lance, HUD | `riposte-look`, screenshots |
| 4 | Model and texture | renders, then `riposte-look` |
| 5 | Simulants | `riposte-sims` |
| 6 | Settings reach the other PC | `riposte-rules` |
| 7 | `riposte-handson`, then the user's hands-on, cleanup, PR | |

Debug code: removed at the cleanup, kept in `tools/debug-bank/riposte.cpp`, with the scenarios (all but
`riposte-handson`) in `tools/debug-bank/riposte-scenarios/`.

## Results (2026-12-25)

Steps 1-6 pass by script, with 2 copies. The user's hands-on: OK (2026-12-26).

| Scenario | Seen |
|---|---|
| `riposte-block` | 3 of 3 shots from the front stopped; side, back and punches get through |
| `riposte-blast` | at 50%, a rocket of 13.15 is split 6.58 / 6.58; from behind it hurts in full |
| `riposte-return` | store and send back, perfect catches, break and recovery, a lance caught and sent back |
| `riposte-look`, `riposte-model` | screenshots: barrier from both sides, lance, reload, third person, pickup |
| `riposte-sims` | 4 simulants stop, catch, lance, and catch each other's lances |
| `riposte-rules` | every setting reaches the client, in the lobby and in the match |

Not checked by script: the HUD bars (they aren't in the screenshots), the sounds, the feel and the balance.

## Second round (2026-12-26), after the user's first hands-on

| Asked | Done |
|---|---|
| Shorter blades round the barrel | About half as long; the barrel's tip shows past them. Four instead of five: one for each corner of the barrier |
| A metal shine on the body | The shells are brushed pale metal instead of ceramic paint (`pale_metal`), and mirror three times as strongly |
| Energy lines from the blades to the barrier's corners | `RiposteDrawLines`: in the player's own hands and on others |
| The barrier uses bullets instead of its own bar | The clip is its energy. The HUD only shows what is stored, "PERFECT" and "BROKEN" |
| Adjust the Pulse Shot's fire rate | F8, in steps of 5%. At 100% it had no limit but the player's clicks; now 100% is 4.3 shots a second, and every step counts |
| Another name | Warden. Its 2nd function is called Barrier |

Also: the lance others see starts at the muzzle they see.

Found by the user (2026-12-26): the barrier stopped nothing a simulant fired at the HOST's player. Both
run on the same PC, and there the game takes the health inside chr_damage without calling the
player-hit function the hook was on. `PdRiposteStopsHere`, at chr_damage's entry, now decides for
every fighter this PC runs, not only for simulants. Test: `riposte-simfire`.
