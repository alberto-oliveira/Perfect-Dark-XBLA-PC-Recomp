# Gemini: a weapon that ties two lives together

> **Reworked 2026-12-28** (`gemini-rework.md`): marks instead of the cord, and Bind and Self-Bind are one function; the second one is Sever. Where the two documents differ, the new one is right.

## Context

You asked me to try designing a custom weapon again, with guidelines: interesting but not silly, concept first, at home in Perfect Dark's universe, preferably an untested mechanic, and a real answer to "why not just kill them?". Its model and textures are to be made from scratch. The Cuckoo failed on theme and because its joke was the mechanic, so this one starts from a tactical problem.

## The concept

**Problem it solves:** the enemy you can't beat (full shield, better gun, better player) stands next to one you can.

**Mechanic: a shared life.** Gemini binds two players. While bound, half the damage one takes is also dealt to the other, *from any weapon and any attacker*. If one dies, a shock runs down the cord and hits the other.

**Why use it instead of killing?** You don't have to beat the strongest player, only whoever you tied them to.
- One gunfight can pay twice: the second kill is yours, even if someone else shot the first player.
- Two enemies fighting each other hurt themselves with every hit.
- It does little damage itself, so you still need another gun, or other people's fights.

**Theme.** A Maian field-surgery instrument: healers used it to let a healthy Maian carry a wounded one's injuries. dataDyne recovered one and saw the other use. The name follows the game's Maian weapons (Phoenix, Callisto): the Gemini twins of the myth shared one life between them.

### How it plays

> **Defaults since 2026-12-27** (the user's own values): mark 30 s, bond 45 s, Self-Bind 45 s, direct hit 0.25. The table has the first ones.

| | Rule | Default (host setting) |
|---|---|---|
| **1st function: Bind** | The 1st hit marks enemy A; a 2nd hit on another enemy B closes the bond | 12 s to find B |
| **2nd function: Self-Bind** | One hit binds the enemy to **you**, both ways. The answer for 1v1: with more health or shield you win the trade; losing, you can take them with you | |
| Shared damage | Echoes never echo again | 50% |
| Death shock | Travels down the cord in 0.6 s, visibly | 3 damage (full health = 8) |
| Length | One bond per owner, one per player | 15 s |
| **Counterplay** | The bond **snaps** when the two are far enough apart: either can run | 4000 units |
| Direct hit | Barely hurts | 0.5 damage |
| Ammo | A clip of 2 (one twin cell = one bond), its own ammo type | 3 cells carried |

- **Why shock 3:** killing a full-health A puts 4 on B, plus 3 = 7 of 8. An unhurt partner just survives and a hurt one dies. An automatic double kill would repeat the Chronos "Time's up" problem you had me remove.
- **Credit:** echo and shock kills go to Gemini's owner. If you die from your own Self-Bind echo, your partner gets the kill.
- **What you see:** a twisting amber/cyan cord between the two, visible to everyone (it gives both away); amber and cyan tints on them; a small box for the bound ("BOUND TO name", seconds, distance); the owner sees both names.
- **Simulants:** can be bound (the host runs their side). They fire Bind only.

## What is proven and what is new

| Piece | Status |
|---|---|
| Message to every PC (`src/pd_net_msg.h`), credited damage, player tint, beams on every PC, countdown box, own ammo type | Proven: Drone, Chronos, mechanics probes |
| Sharing damage between two players, whatever its source | **New** |
| A cord between two moving players; a delayed shock along it | **New** |
| A gun modelled from scratch and baked in Blender | **New** (so far: edits of game guns, and a box-shaped Test Gun) |

## How it works (code)

New `src/pd_gemini.h` (rules, bond state, messages, commented for reading), ticks and rendering in `src/main.cpp`.

- **Hit:** the shooter's PC sees it in `PdSlowHitSend` (chained like `PdSwapHitSend`), decides mark or bond, and sends it on a new `pd_net_msg.h` channel (8). Players are named by gamertag and simulants as the Drone names them.
- **Echo:** each bound player's own PC compares health (player+228) and shield (chr+0x180) with the last frame. A drop is the damage taken, so every weapon, explosion and poison counts with no hook per source. Damage that came *from* an echo is subtracted first. The host does this for simulants (chr+0x100).
- **Applying it:** `PdDamageOwnPlayer`, brought back from `tools/debug-bank/mechanics-probes/`. Packets carry a sequence number because one may arrive twice.
- **End:** the owner's PC decides time-out and snap. Every PC also has its own time-out, in case the owner leaves.
- **Cord:** short beam segments drawn like `PdDroneRenderBeams`, with a sag and a twist.
- **Weapon entry** in `src/pd_custom_weapons.h`: number 0x47 (a solo key card), base and skeleton the **Phoenix** (7), function bit of weapon 45 (free).
- **Settings** `pd_gemini_*` in `src/pd_weapon_settings.h` (so also in F8) and the release's `mod_settings.toml`; host values sent as a blob, as the other weapons do.

## After the first hands-on (2026-12-23)

The user's notes on the first version, and what came of them. Every rule is a host setting (F8).

| Note | Now |
|---|---|
| Two bound enemies should be immune to each other, so they band together | `pd_gemini_pair_immune` (on): neither can hurt the other while bound |
| Self-Bind harms its user too much | It is its own kind of bond. The partner can't hurt the owner (`pd_gemini_self_immune`, on), hurting the partner gives the owner a shield (`pd_gemini_self_leech`, 50% of the damage), and the partner's damage and death don't reach the owner (`pd_gemini_self_echo` 0%, `pd_gemini_self_shock` 0). What hurts the owner still reaches the partner. It lasts `pd_gemini_self_seconds` (10), and running still snaps it |
| The body sags where the barrel starts | The shell and the horns now run level |
| The shot looks like any gun's | Two sparks, amber and cyan, wind round each other, leave a trail, and open into a ring where they hit |
| The cord hides too much | Thinner, tighter, see-through (`pd_gemini_cord`, 45%, each PC's own), and it starts below the bound player's own view |
| The shock couldn't be seen | A bright surge through walls, the picture's edges light up, and a note in the HUD. An echo is a bead running down the cord. (It also had rings bursting out where it started and landed; removed after the 2nd hands-on, 2026-12-24) |

The first Self-Bind comes back with: immunity off, shield 0, their damage 50%, their shock 3.

## The model

**Nothing to install.** Blender 5.2, already here, does modelling, baking and renders headless.

**Design:** a one-handed Maian instrument. A smooth, shell-like body in pearl mauve-grey splits into **two horns** that curve forward and nearly meet, one with an amber crystal, one cyan. Between them sits the twin cell. No screws, rails or straight edges: it should look grown, next to the Phoenix.

**Pipeline** (`tools/models/make_gemini.py` + `tools/models/blender/gemini_model.py`):
1. Script a detailed version (curves, subdivision) and a game version of about 2000 triangles (the Phoenix has 1128), around the Phoenix's grip so the hand fits.
2. Unwrap and paint procedurally. The engine has no normal maps, so Cycles **bakes** the fine relief, shadowing and edge wear into the colour texture.
3. Export through `glb2xbla.py` and `texpack.py`: first person, and a lighter third-person/pickup version.
4. Render turntables next to the Phoenix. I refine from these and show them to you; I keep working meanwhile, and you can redirect the look at any time.

**Numbers checked today:** files 0x29B-0x29E are empty in the archive. Texture slots 0xD1D-0xD1E are unused by our tools, with donor 0x1573 (the Phoenix's 512x512). Still to confirm in step 1: those slots never load in a match, a free name text, and a free third-person model number.

**Limit:** gun surfaces can't truly emit light. The crystals get bright texels, as on the Drone and Phantom, so they dim in dark rooms.

## Animations: feasible later

**For this version** Gemini uses the Phoenix's animations. They suit it: its reload has the left hand insert an orb (model part 40), which becomes our twin cell.

**What I found today:**
- The skeleton is in the gun's file: right hand joints 1-16, left hand 17-32, gun parts 33-39. Our mesh can be weighted to any of them.
- All 1207 animations sit in two packed files: frames in 0x7E3 and the table in 0x7E4 (12 bytes each: frames, bytes per frame, offset...). The table's end matches the size of 0x7E3 exactly. Our override already replaces packed files.
- The format is documented in the N64 decomp (`src/lib/anim.c`), and short *gun scripts* time the sounds and the showing or hiding of parts.

**What it would take:**

| Step | Effort |
|---|---|
| Import game animations into Blender on the hands + gun rig | Medium |
| Write Blender keyframes back in the game's bit-packed format | Medium: the main work |
| Add new ones (a longer table), or take over solo-only ones if the game won't accept that | Small; needs an in-game probe |
| Our own gun script per weapon | Small |

**Prepared now:** each horn and the cell get their own gun joint, so they can open, turn or pulse later without remodelling.

## Steps

Branch `gemini` from `dev`, in the worktree `F:\Workspace\git\pd-wt` (the main clone stays on `friends-release-5`). Each step is committed once its scripted test passes.

| # | Step | Test (scenario, copies) |
|---|---|---|
| 0a | **First thing after approval:** schedule a one-time message in this session for 2026-12-23 23:56 (2 hours after you asked, at 21:56): "continue from where you left of; if there is no more work to be done, you can stop". If approval comes after 23:56, ask you for a new time | The scheduled job is listed |
| 0b | In `pd-wt`: branch `gemini` from `origin/dev` (09d3a41; the worktree is on the merged `pre-release-fixes`). Your untracked `tools/maps/mockups/` and `tools/test-scripts/tower-dev/` stay untouched and out of my commits (files are added by explicit path). Plan to `docs/plans/gemini.md`, CLAUDE.md section (with the working rules below) | |
| 1 | **Go/no-go: shared damage.** Debug command binds two players. Also confirm the free numbers | `gemini-echo` (3): bullets, explosion, poison and punch each echo 50% once, no loops |
| 2 | **Go/no-go: model path.** A rough Gemini shape on the Phoenix skeleton | `gemini-model` (2): held, reload, other player's view, pickup |
| 3 | The weapon: Bind, Self-Bind, ammo, settings, host rules | `gemini-bind` (3): mark, bond, expiry, 2nd function |
| 4 | Death shock, snap, credit, respawn, leavers | `gemini-rules` (3): kills on every PC, snap by teleport, a copy closed mid-bond |
| 5 | Cord, pulse, tints, sounds, boxes | `gemini-look` (3): screenshots (boxes don't show in them: logs) |
| 6 | Final model and textures | Blender renders, then `gemini-model` again |
| 7 | Simulants: bound, and using Bind | `gemini-sims` (2, MeatSims: strictly needed here) |
| 8 | `gemini-handson`, then **your hands-on** | |
| 9 | Fixes, cleanup to `tools/debug-bank/gemini.cpp`, docs, `packaging/modpack.txt`, PR to `dev` | |

If probe 1 or 2 fails, I stop and report.

**Debug planned (`TEMP_GEMINI`):** `pd_temp_gemini_bind` (bind two named players), `pd_temp_gemini_log` (every drop, echo, shock and end), `pd_temp_gemini_hurt` (a set damage to a player). Removed in the cleanup (2026-12-24): the code is in `tools/debug-bank/gemini.cpp`, the scenarios in `tools/debug-bank/gemini-scenarios/`.

**Working rules (your instructions, 2026-12-23):**
- **All work happens in the worktree `F:\Workspace\git\pd-wt`** (host `pd-wt\out\build\win-amd64-release`, clients `pd-wt-client` and `pd-wt-client-2`, always given with `-Clients`). The main clone is in use for the friends release v5: I don't switch its branch, edit, build or commit there.
- The two share one `game` folder (a junction), so Gemini's model files land in the main clone's `override` folder too. I only add new files there (0x29B-0x29E and its own texture slots) and never change existing ones. The release packs only what `packaging/modpack.txt` lists, so v5 doesn't pick them up.
- I do all the development and testing myself, step after step, without waiting for you.
- I start and stop test copies without asking. Before a run I check the `perfect_dark` processes and their start times, and close only my own copies (you may be playing).
- Every test that needs you is left to the end (step 8). The Blender renders are shown along the way, but nothing waits for your answer.

## Verification

Scripted, as above, in this form: `"tools\Build and Test.bat" -Copies 3 -Monitors 2,3,3 -MuteAll -Clients F:\Workspace\pd-clients\pd-wt-client,F:\Workspace\pd-clients\pd-wt-client-2 -Scenario gemini-rules`

**Your hands-on** (3 copies, no simulants, `gemini-handson`):
1. The look: in hand, held by others, as a pickup, beside a real Phoenix.
2. Bind two players and shoot one: is it clear to all three what is happening?
3. Kill one: does the shock read, and does it feel fair to the survivor?
4. Self-Bind in 1v1: is it a tense choice, or a nuisance?
5. Run apart: is 4000 units the right escape?

## Where your taste matters most

I went with these; change any of them now or after the hands-on:
- **Shock not deadly at full health** (3). At 4 or more, killing one unshielded player always kills an unshielded partner.
- **Escape by distance.** The alternative is that the two must *meet* to break the bond: more dramatic, but it would undo binding two people already fighting close by.
- **The cord is visible to everyone**, not only to those involved.
- **The name** Gemini, and pearl/mauve with amber and cyan.
