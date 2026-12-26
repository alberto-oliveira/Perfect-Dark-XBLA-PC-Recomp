# Two weapons: the PSG and the Thunder Fence

## Context

We designed these two together (2026-12-26), from your concepts (Black Hole, Chain, Lightning Rod), your hold-to-send orb and my Arc Fence. Both have to pass the three checks from our talk:
1. The first shot of each function shows what it does, on the shooter's own screen.
2. Anything not obvious is a bonus, never a requirement.
3. It lets you do something no other weapon does.

**Your choices:** gyroscope look, Tesla launcher look, the fence stops enemies only, and the names **PSG** (Portable Singularity Generator, after Turok 3's) and **Thunder Fence**.

**Order: the PSG first.** It uses mostly proven parts. The fence has the riskiest new piece (a wall that stops players online).

---

> **Done 2026-12-27:** both hands-ons OK, cleaned up. The table below has the final numbers of the PSG.
>
> Changed after the second hands-on (2026-12-27): the two prongs turn round the black hole on a hub (slowly at
> rest, fast with the orb out, wildly in a collapse, still when empty), and the burst kills everyone in its
> radius, its owner too.
>
> Changed after the first hands-on (2026-12-26): the PSG's gyroscope is now two prongs with the black hole
> between them, and the flying orb leaves a trail; for the fence see `thunder-fence.md`.

## Weapon 1: the PSG

| | Rule | Default (host setting) |
|---|---|---|
| **1st: Orb** | Hold: a dark orb flies straight where you aimed. Let go, or it meets a wall: it stops there. Press again: it comes back | 900 units a second, 3000 at most |
| Touching it | Hurts an enemy once on the way out and once on the way back | 2 (full health = 8) |
| **2nd: Collapse** | The orb drags everyone near it in, **its owner too**, then bursts | pull 1.2 s, radius 500 |
| The burst | Kills everyone in its radius, shield or not (changed 2026-12-27; it was 6 at the centre, nothing at the edge) | 8, radius 250 |
| Escape | Near the edge you can run out of the pull; close to the centre you can't. A wall between you and the orb protects you | speed 700 at the centre, 150 at the edge |
| Ammo | An orb costs 1 cell. **Calling it back returns the cell**; a collapse uses it up | clip 3, 9 carried |

- **One orb out per player.** Left alone for 20 s, it comes back by itself. It vanishes if its owner dies.
- **On its way back it passes through walls,** so it never gets stuck in a small arena. It still hurts whoever it touches.
- **Collapse with no orb out:** hold to send one, let go and it collapses there. So the 2nd function works from its first press.
- **Function button plus trigger**, as with the Detonator, also collapses it without switching.
- **Why it explains itself:** a quick tap makes the orb stop right in front of you, which shows that holding matters.

**The look:** a dataDyne prototype, in black metal and white ceramic. Three open rings turn, each on its own axis, round an empty centre where the orb forms.
- **Idle:** slow turning. **Orb out:** fast, the centre empty. **Collapse:** the rings snap into line and flash.
- **Reload:** the rings slow down and stop, the spent core comes out, the new one (a glass canister with a tiny black hole) goes in, and the rings start one after the other.
- **The orb:** a black sphere with a thin bright rim, a tilted glowing disc and motes spiralling in. Collapse: streaks rush inwards, the disc spins up, then a white burst and a ring.

**Skeleton: the Reaper's.** It has a hub and three barrels on joints of their own (34; 35, 38, 41), so each ring gets a joint. The canister is a separate part (44, and 47 in the hand). Its reload (0x401) takes the old one off at frame 70, shows the new one at 90 and seats it at 134.

## Weapon 2: the Thunder Fence

| | Rule | Default (host setting) |
|---|---|---|
| **1st: Node** | Fires a spike that sticks to a wall, floor or ceiling. Nodes close enough, with nothing between them, join into a crackling fence | reach 600 units, 4 nodes out |
| The fence | **Stops enemies' bodies** and shocks them back. You and your team walk through. Shots pass both ways | 1.5 a touch, at most one in 0.75 s |
| Its shape | A curtain between two nodes, down to the floor and 200 up from it | |
| **2nd: Overload** | Lightning runs along every fence, hits enemies beside it, then jumps from enemy to enemy. The nodes burn out | 5, within 150; up to 3 jumps of 400, each -35% |
| Counterplay | Nodes can be shot by anyone; losing one drops its fences. They also burn out with time | 3 hits, 45 s |
| Ammo | One node a shot | clip 8, 24 carried |

- **Two nodes in a doorway close it.** One more than 4 burns out the oldest.
- **Overload with no nodes out:** fires a node that discharges where it lands, so the 2nd function also works from its first press.
- **No node sticks to a door or a moving object:** it fizzles, and you keep the round.
- **Nobody gets stuck:** the fence stops you from *crossing* it, so appearing next to or inside one never traps you.

**The look:** a Tesla launcher. Stacked dark-red ceramic insulators, brass caps and a two-pronged fork with a small arc jumping across it. The magazine is a **clear drum with the eight nodes in it, one fewer after each shot**.
- **Reload:** the empty drum drops out, a full one goes in, and an arc runs from the drum along the insulators to the fork.
- **Node:** a steel spike, an insulator, a glowing tip.
- **Fence:** three or four jagged arcs that keep changing, over a very faint blue curtain, so you see through it but not miss it. Overload flares white, with bolts jumping between victims.

**Skeleton: the Devastator's.** Its eight rounds are separate parts (groups 3-10), next to the magazine (39) and its copy in the hand (37). Its reload (0x3F8) takes the old one out at frame 22, shows the new one at 36 and seats it at 47.

---

## How they work (code)

| Piece | How | Status |
|---|---|---|
| Hold, release, press again | The trigger is held back at 0x820F4190, as in `PdDartTrigger` / `PdRiposteTrigger` | Proven |
| The orb | Our own moving point, not a game object. The owner's PC finds walls (`PdSwapLineClear`) and contacts (`FirstChr`); messages say sent / stopped / coming back / collapsing | Proven parts (Shredder, Phantom) |
| Damage and credit | The victim's PC deals it, credited to the owner (`PdDartHit`, `PdRiposteHurt`) | Proven |
| **The pull** | Each PC pulls its own player with the knockback velocity (player+388, as `pd_motion.h` in the debug bank) | **New: probe** |
| Pulling simulants | The host steers them at 0x820C9A2C, as `PdSimsMove` does | **New: probe** |
| Rings, a part's own movement | Our code sets the joint after the gun is posed, as `PhantomSeatCapsule` | Proven, new use |
| A node | A thrown object with its own model that sticks, as the Swap Mine's; the owner's PC sends where it ended up, so every PC has the same fence | Proven parts |
| **Stopping a body** | At bwalk_try_delta_nopush's entry (0x82102520, a hook is there already) the part of the move that goes into the fence is taken out, so you slide along it | **New: probe** |
| **Stopping simulants** | The host does the same to their movement. One that stays blocked shoots a node | **New: probe** |
| Chain | `PdDartHits`' search for the next enemy (reach, no wall, enemies only), several jumps | Proven, one jump |
| Drawing | `ShredDrawQuads`, `DartBeams`, `DartBillboard`, `DartLightning` | Proven |
| Rules, F8 rows, ammo, messages | As `src/pd_riposte.h` and `src/pd_dart.h` | Proven |
| **Room for a second weapon** | Only one function bit is free. Both new weapons share it, with `PdSharedBitTick` from `tools/debug-bank/mechanics-probes/` | Proven there |

**If a probe fails:** weaker pull through the walk speed instead of the knockback; for simulants, the burst alone. If the fence can't stop players cleanly, it throws them back hard. If that fails too, I stop that weapon and report.

**Files**
- **New:** `src/pd_psg.h`, `src/pd_fence.h`, `tools/models/make_psg.py`, `make_fence.py`, `tools/models/blender/psg_model.py`, `fence_model.py`, scenarios, `docs/plans/psg.md`, `docs/plans/thunder-fence.md`.
- **Changed:** `src/main.cpp`, `src/perfect_dark_hooks.cpp`, `perfect_dark_config.toml`, `src/pd_custom_weapons.h`, `src/pd_weapon_settings.h`, `src/pd_net_msg.h` (channel list), `src/perfect_dark_app.h` (small HUD text), `packaging/modpack.txt`, `packaging/mod_settings.toml`, `CLAUDE.md`, `docs/handoff.md` (also its outdated Warden row), `docs/research/`.

**Numbers, confirmed free in each step 1:** weapons 0x4A and 0x4B, files 0x2C8-0x2CF for the guns and two more for the node, textures from 0xD8C, channels 12 and 13, ammo types 0x1B and 0x1E, rules keys "PSGN" and "FENC". Models and texts are picked there.

## The models

Made from scratch in Blender with `gun_kit.py`, 1024x1024 textures baked at double size, as the last ones. For each gun:
1. **Shape first,** judged from the player's view and in the reload's key frames, before any texture.
2. **At least two texture rounds,** compared with the Shredder, the Warden and the game's own guns, in renders and then in the game.
3. **Checked** idle, firing, through the reload, held by the other player and as a pickup. The PSG also with its rings at several angles, the fence gun with 8, 4 and 0 nodes in the drum.

They must not look alike: the PSG is black, white and open; the fence gun is dark red, brass and stacked.

## Steps

In the main clone `D:\Workspace\git\pd`. Branch `psg` from `dev`, then `thunder-fence` from `psg`, because both change the same tables. Each step is committed and pushed once its scripted test passes.

| # | Step | Test (2 copies) |
|---|---|---|
| 0 | **First: schedule the message** (below). Branch, plans into `docs/plans/`, CLAUDE.md sections, handoff row | Build |
| **PSG** | | |
| 1 | The weapon on the Reaper's body, shared function bit, own ammo, free numbers; the reload frame by frame | `psg-base` |
| 2 | The orb: send, stop, wall, return, contact damage, cells | `psg-orb`: same path on both PCs |
| 3 | **Probe:** the pull on a player, its owner and a simulant; then the burst | `psg-pull`: distances, walls protect, escape at the edge, kill credit |
| 4 | Orb and collapse drawn, sounds | `psg-look`, screenshots |
| 5 | Model, rings, reload | Renders, then `psg-model` |
| 6 | Simulants use it; settings reach the other PC | `psg-sims`, `psg-rules` |
| **Fence** | | |
| 7 | The weapon on the Devastator's body; nodes that stick, join and break | `fence-nodes`: same nodes and fences on both PCs |
| 8 | **Probe:** the fence stops an enemy player and a simulant, lets its owner and shots through | `fence-block`: walking straight and at an angle, both sides, a doorway |
| 9 | Overload and its jumps | `fence-overload` (with 2 MeatSims) |
| 10 | Fence, bolts, node drawn; sounds | `fence-look`, screenshots |
| 11 | Model, node, drum, reload | Renders, then `fence-model` |
| 12 | Simulants use it and break it; settings reach the other PC | `fence-sims`, `fence-rules` |
| **End** | | |
| 13 | Both together: a fence near a collapse, both on one player, old weapons still keep their function | `duo-check`, `basic` |
| 14 | `psg-handson` and `fence-handson`, run once by me, then **your hands-on** | |
| 15 | Fixes; debug code to `tools/debug-bank/`; docs; two PRs to `dev`, the PSG's first | Build, `psg-pull` and `fence-block` again |

**Debug code** (`TEMP_PSG`, `TEMP_FENCE`): logs of every orb state, pull, node, block and jump; a frozen orb and a held fence for screenshots; a scripted walk into a point, because the test script's `stick` doesn't walk a client.

## Working rules

- **Scheduled message:** today at 16:52, five hours after you asked, in this chat: "Continue from where you left off; if no work is pending, you can stop". I couldn't set it while planning, so it is the first thing I do once you approve. It only works while this session stays open. If you approve after 16:52, I set it five hours from then.
- I build, run and close my own test copies without asking, go through the steps without waiting, and leave everything that needs you to step 14. Approving this plan approves that.
- Before each run I check for `perfect_dark` processes and never close one I didn't start.
- **6 GB of RAM:** 2 copies, 3 build jobs, no build or bake while copies run.
- If one weapon gets stuck, I write down why and go on with the other.
- `perfect_dark_manifest.toml`, `docs/research/mods-platform.md` and the submodules stay out of my commits. Model files aren't in git, so the main PC will need them copied.

## Verification

Example: `"tools\Build and Test.bat" -Copies 2 -MuteAll -Scenario psg-pull -ExtraArgs pd_file_override`

I read both PCs' logs and the screenshots. Not covered by my tests: the sounds (copies are muted), the HUD text (not in screenshots), and a third PC watching.

**Your hands-on** (2 copies, both weapons):
1. **Without reading anything:** do both functions of each weapon make sense from the first shot?
2. PSG: is stopping the orb where you want satisfying? Is the pull strong but fair, for you too? Is it worth calling back?
3. Fence: do you see it in time as an enemy? Does being stopped feel solid, not jerky? Is a closed doorway too strong?
4. Overload: do the jumps read well, and is it worth losing the nodes?
5. The models: in hand, rings and drum, reloads, held by others, as pickups.
6. The sounds.

## Findings (written 2026-12-26, from the sessions, their logs and the code)

The Arclight MKII's are in `thunder-fence.md`.

**The pull**
- **Players** (`PdPsgPull`): each PC pulls only its own player, so no message is needed. Every tick of the collapse it overwrites the knockback velocity (player+388), horizontally only. One unit of it moves a player about 2.1 units per 60th of a second.
- The speed falls in a straight line from the centre to the edge, and is never more than half the distance left, so nobody shoots past the hole. A wall between chest and hole stops it. The owner and teammates are pulled too; the burst spares teammates, not the owner.
- **Simulants** (`PdPsgDragsBot`, on the host, from `PdSimsMove` at 0x820C9A2C): it turns the simulant to the hole and writes its forward speed. It returns before the fence check, so a fence doesn't hold a dragged simulant, while it does hold a player.
- It reckons with 8 units per 60th at speed 1. Logs show simulants at 14, so they are probably dragged faster than the settings say (not measured).

**The same orb on every PC**
- Every PC runs the same `Move()`. Only the owner's PC (the host for a simulant) decides about walls, touches and coming home. Each state message carries the exact position, so drift never adds up; the sender handles its own message through the same inbox.
- Each PC counts down to the burst itself: once the victim's PC burst about a second after the host's.
- The trigger's hook (0x820F4190) can't call the game: `Press` leaves an order, and the tick carries it out.

**The turning prongs** (`PsgPoseGun`)
- The joint matrices (hand+912, 64 bytes a joint) are rewritten before the gun is drawn; afterwards they are in the GPU's format. The prongs are the Reaper's joint 35, turned with the body joint 33's axes.
- The reload is lifted 9 view units (`kReloadLift`), or the canister changes below the screen.

**What went wrong on the way**
- The gun was invisible at rest: the DY357's weapon flag 0x4000 skips the equip animation. It takes all the Reaper's flags now.
- A simulant dragged itself into its own hole: it now collapses only when it is clear of the pull.
- Two billboards in the same plane made the burst's first frame a flat star: one is moved 8 units nearer.
- Lights drawn over the gun ignore depth and shine through its body: they are faded by hand.

**Never tested:** a third PC watching; the gun on the floor; a running player escaping at the edge; the kill's credit on the scoreboard.
