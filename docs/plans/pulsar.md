# The Pulsar DD-4E, an orb launcher

**Status:** finished on 2026-12-26, after three hands-on rounds. The user named it after the marking on its side ("DD-4E"), and keeps some refinements of the model for a later PR. The code calls it Pulsar.

## Context

You want a launcher whose orb flies like a grenade, then floats, then goes off with a small blast and laser shrapnel in every direction. Like the Scorpion, it is an area-of-effect weapon.

Your decisions: the body is the **RC-P120's**; an orb that hits someone in flight **bounces off**; Proximity orbs are **limited to 3 per player, with no time limit**, and orbs **can be shot**; you choose the **name after the hands-on**.

## How it plays

| | 1st function: Timed (yellow) | 2nd function: Proximity (green) |
|---|---|---|
| Goes off | 2.5 s after the shot | When an enemy or its owner comes within 200 units, once it floats |
| Best at | Bouncing round a corner into a room | Holding a place, in the open air |

**One orb's life**
1. **Flight:** it falls and bounces like a grenade. Someone it hits takes a little damage and it bounces off them.
2. **Float:** after 1 s gravity fades out, it slows down and hovers. If it is lying on the floor it rises to about chest height, so half the shrapnel isn't lost in the floor.
3. **Warning:** its light pulses faster as a Timed orb runs out. A Proximity orb flashes for 0.3 s once it is triggered.
4. **Burst:** a small, weak explosion and 16 shards, spread evenly in every direction.

**Rules**
- **The shards are the Shredder's:** same speed, damage, loss per bounce, sparks, sound and wave on the wall. They can hurt you too, as the Shredder's do.
- **Any shot sets an orb off,** in both functions, whether it is yours or an enemy's. Kills always count for whoever fired the orb. Shards don't set off other orbs.
- **At most 3 Proximity orbs per player.** A 4th sets off the oldest. They have no time limit: an orb floats until somebody near it, a shot or a 4th orb sets it off.
- The owner triggers the sensor too, as with a proximity mine (user, first hands-on). Teammates don't.
- If the owner dies, their orbs stay and still go off. If they leave the match, the orbs vanish.
- **Simulants** use Timed only.

**Starting values,** all `[host]` settings (`pd_pulsar_*`, also in F8):

| Setting | Start | Setting | Start |
|---|---|---|---|
| Launch speed | 1500 units a second | Shards | 16 |
| Floats after | 1 s | Shard damage / loss / bounces | 1.0 / 35% / 3 (the Shredder's has 5 bounces; full health = 8) |
| Timed fuse | 2.5 s | Blast damage / reach | about 1 / 150 |
| Sensor reach / delay | 200 / 0.3 s | Damage of a bounce off someone | 0.5 |
| Proximity orbs per player | 3 | Clip / carried / per pickup | 4 / 12 / 4 |
| Can be shot | On | Time between shots | 0.8 s |

## How it works

**The orb is a point of our own, not a game object,** as the PSG's orb is.
- Every PC moves its own copy by the same rules, in fixed steps of 1/60 s, so the frame rate doesn't change the path.
- The owner's PC (the host for simulants) decides bounces, the sensor and the burst. It sends *fired*, *bounced* and *floating* with the exact position and speed, so differences never add up, then *burst* with the position and a seed.
- When someone shoots an orb, their PC tells the owner's PC, which sets it off.

**The shards go through the Shredder's own code.** Its bolts read their damage, weapon and texture from the Shredder's rules today. I move those values into each `Bolt`, so both weapons share the same movement, hits, waves and drawing. The Shredder must play exactly as before; its old tests check that.

**The colours need their own textures.** A tint can't turn the blue comet yellow, so there is a yellow and a green comet, and a yellow and a green ring.

**The blast is a real game explosion** with its own row in the explosion table, as the Detonator's has. The game allows six at once: if none is free, the shards still fly and only the blast is skipped.

**Reused** (`src/main.cpp` unless named):

| For | Code |
|---|---|
| Shards | `ShredNextSurface`, `ShredMove`, `ShredContact`, `ShredDamage`, `PdShredRender` |
| Orb: aim, walls, bodies, enemies | `PdPlayerAim`, `RicoFindWallVisible`, `RicoFindWall`, `PsgAway`, `SimsEnemies` |
| Being shot | `PdDroneShotHit`, `PdFenceNoteShot` as patterns |
| Blast | `PdPhantomExplode`; own row as `kOwnType` in `src/pd_crossbow.h` |
| Weapon, ammo, rules blob, messages | `InstallFunctions`, `InstallAmmo`, `AddAmmoName`, `EachValue` in `src/pd_psg.h`; `src/pd_net_msg.h` |
| Drawing the orb | `FenceNodeShape`, `DartBillboard` |

**Files**

| File | Change |
|---|---|
| `src/pd_pulsar.h` (new, header-only) | Rules, flight, float, sensor, shard directions, messages |
| `src/pd_shredder.h`, `src/main.cpp` | Values per bolt; the new weapon's glue |
| `src/pd_custom_weapons.h` | Row in `kList` before the Wraith Hands, shared function bit, `BotAs`, `BotPrimaryOnly` |
| `src/pd_weapon_settings.h`, `src/pd_weapon_tuning.h` | F8 rows, clip and fire rate |
| `src/perfect_dark_hooks.cpp`, `perfect_dark_config.toml` | Only if step 1 finds a check that lacks our number |
| `tools/models/make_pulsar.py`, `tools/models/blender/pulsar_model.py` (new), `packaging/modpack.txt` | Model and textures |
| `docs/plans/pulsar.md`, `docs/handoff.md`, `docs/research/custom-weapons.md` | Plan, IDs, findings |

## Keeping clear of the Scorpion (session 7a997830)

Its plan is written and leaves numbers for this weapon. I take them, except the texts:

| | Scorpion | This weapon |
|---|---|---|
| Checkout, monitor | Main clone, 1 | Worktree, 2 |
| Weapon number | 0x4C | 0x4E |
| Files | 0x2B0-0x2B3 | 0x2B4-0x2B7 |
| Texture slots | 0xD92-0xD97 | 0xD98-0xD9F |
| Message channel | 14 | 15 |
| Explosion row | 19 | 15 |
| Ammo type | 0x10 | 0x19 |
| Texts | 0x4CD0-0x4CD3 | **0x4CC4-0x4CC7** |
| Third-person model number | 0x1B0 | 0x1A7 (0x1BB and 0x1BC are past the end of the game's table) |
| Rules blob | SCRP | PLSR |

- **Why other texts:** it offered 0x4CD4-0x4CD7, but those are the labels "PROXY", "TIMED", "REMOTE" and "AUTOGUN", which the K7's threat detector shows. Mine are descriptions of solo gadgets.
- **First step after approval:** I send that session this table. Step 1 then checks that my numbers really are unused.
- The `game` folder is shared by both checkouts, so I only add files with my own numbers there.
- Both weapons add a row at the same place in `kList`. Whichever PR is merged second takes `dev` in and moves its menu index up by one. (The Scorpion was merged first, so the Pulsar is number 61.)
- I never touch the main clone, its clients or its copies.

## The model

**A compact dataDyne launcher on the RC-P120's skeleton.** Its centrepiece is an **open rack with four orbs** on top of the housing. It is the third layout: the first two had the orbs in a glass casing on the left.

- **It explains the weapon:** the orbs are yellow or green with the function, and there is one less after each shot. They lie still (user, second hands-on: turning orbs behind glass looked awkward).
- **Body:** the RC-P120's colours (user, first hands-on: no more worn metal). Clean near-black and polished silver without a scratch, a slotted silver shroud, two coil rings, a wide mouth, seams and screws, and the marking on both sides.
- **Reload** (every joint logged in the gun's coordinates): the hand puts a box magazine into the stock (joints 39 and 40), then closes its fingers at x 2 to 7, y 3 to 9, z 3 to 15 and pulls back. That is the RC-P120's bolt, joint 34, which slides 5.7. The casing was in that place, so the hand seemed to pull on it. Now a charging handle on joint 34 is there, and the orbs rise into the rack as it comes back. The old magazine is back in place while the hand still pushes the new one in, so the code hides it until then (`PulsarPoseGun`).
- **Lights:** a line along the housing's edge and an arc on each coil, in the function's colour.
- **What the game code draws on the gun** (orbs, lights: `PdPulsarGunRender`) **is never hidden by it.** So it may only be where nothing comes in front, and it lies flat on the metal: strips that turn to the camera slid over it as the gun swayed. It needs `ShredDrawQuads`'s finer steps (100 a unit): with 10, thin lights come out dashed.
- **In other players' hands** the orbs are part of the model, with pale seams: a third-person model can't change with the function.
- **The orb** is built like a naval mine (user, first hands-on): twelve pentagonal polished plates round a ball of energy in its function's colour, which shows through the gaps, and a stud on each plate. `PulsarBall` draws the shape; `kPlate...` and `kStud...` in `pd_pulsar.h` are its sizes.
- **Trap:** drawing with a texture doesn't load it. The first version never asked for the orb's skins (`ShredWantTextures`), so the orb showed whatever texture was used last.
- **Lessons from earlier guns:** shape first, checked from the player's view and in the reload's key frames; darker and simpler beats more detail; no flat colours; low shine.

## Steps

Branch `pulsar` from `dev`, in the worktree. Each step is committed and pushed after its scripted test passes.

| # | Step | Scripted test (copies) |
|---|---|---|
| 0 | Send the ID table; branch; plan to `docs/plans/pulsar.md` | Build |
| 1 | Weapon in the registry: RC-P120 body on the DY357's rules, own ammo and names, free numbers, the reload frame by frame | `pulsar-base` (2): fire, reload, pickup |
| 2 | Shredder: values per bolt, nothing else changes | `shred-bounce`, `shred-split` from the debug bank (2): same paths and damage as before |
| 3 | The orb: flight, bounces, float | `pulsar-fly` (3): same path on every PC; floor, wall, slope, stairs, low ceiling, off a player |
| 4 | Timed burst: blast and shards | `pulsar-burst` (3): same shards everywhere, damage, kill credit, hurting yourself |
| 5 | Proximity: sensor, limit, being shot | `pulsar-prox` (3): enemy, teammate, owner; a 4th orb; still there after 2 minutes; shot by each side; owner dies |
| 6 | Orb, colours, waves, sounds, muzzle flash; settings in F8 | `pulsar-look` (2), screenshots; `pulsar-rules` (2): the host's settings arrive |
| 7 | Model: shape, reload, orbs in the rack, then texture rounds | Blender renders; `pulsar-model` (2): both functions, 4 to 0 orbs, reload, other player's view, on the floor |
| 8 | Simulants | `pulsar-sims` (2, plus 2 NormalSims: needed here) |
| 9 | `pulsar-handson`, run once by me, then **your hands-on** | |
| 10 | Your changes and the name; cleanup (`TEMP_*` and scenarios to `tools/debug-bank/`); docs; PR to `dev` | Build, `pulsar-burst` and `pulsar-prox` again |

**Frame time is the main risk.** 30 Shredder bolts cost up to 3.3 ms a frame, and three orbs at once make 48. Step 4 measures that case. If it is too slow, I first spread the wall searches over a few frames, then lower the number of shards.

**If something fails**
- **Step 1:** I use the SuperDragon's body, and tell you.
- **Step 3:** if the copies don't agree between PCs, the owner's PC sends the position several times a second.
- **Otherwise** I stop and tell you.

**Debug code (`TEMP_PULSAR`)**, now in `tools/debug-bank/pulsar.cpp`; its scenarios are in `tools/debug-bank/pulsar-scenarios/`
- `pd_temp_pulsar_log`: every state, bounce, trigger, burst and hit, on every PC.
- `pd_temp_pulsar_hold`: orbs that never go off, for screenshots.
- `pd_temp_pulsar_slow`: slow shards, for screenshots.
- `pd_temp_pulsar_at`: an orb placed at a given point, for exact distances.

## Testing

- I start and stop the worktree's copies myself (monitor 2, muted). Before each run I list the `perfect_dark` processes. If a worktree copy is open that I didn't start, I ask you first. I close only my own, by process id.
- Example: `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario pulsar-burst -ExtraArgs pd_file_override`
- **Results:** the orbs' paths, the places they burst at and their shards are the same on three PCs. Up to 60 shards at once take 1 to 2 ms a frame.
- **Not tested:** teammates and the sensor (that needs a team game).
- **Left as it is on purpose** (user): where an orb comes to rest is hard to foresee.
- My tests can't judge the sounds (muted copies), the HUD text (not in screenshots) or the feel.

**Your hands-on, at the end:** `"tools\Build and Test.bat" -Copies 3 -Mute -Scenario pulsar-handson -ExtraArgs pd_file_override`

It needs 3 copies, but you can do it alone: the other two stand as targets. Felicity, no simulants, no Shields; every custom slot is this weapon, with a Falcon 2 and a CMP150 as regular weapons.

1. **Without reading anything,** fire both functions. Do the colours and the pulsing explain them?
2. Does the change from falling to floating look natural, and does the orb stop about where you expect?
3. Timed: is 2.5 s right for bouncing one round a corner?
4. Proximity: is an orb easy to see in time, and does shooting one feel fair and useful?
5. The burst: do the shards read as the Shredder's, is it dangerous but fair, and how often do you hurt yourself?
6. The model: the orbs in the rack, the reload, in another player's hands, on the floor. Does it read as dataDyne?
7. The sounds, and smoothness with several bursts at once.
8. The name.
