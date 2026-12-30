# Gemini rework: marks instead of the cord, and one rule instead of two

## Context

Gemini is switched off in `0.9.1-mods.6` for two reasons:
- **Frame rate:** 60 fps with one bond out, 49 with two, 39 with three (three copies on one PC). The likely cause is the cord: up to 160 beams a bond, each its own call of the game's `beam_render`. Not proven yet.
- **Clarity:** the cord is intrusive, and by your own ranking the weapon "must be read and memorized".

Goal: hold 60 fps with four bonds out, put less on the screen, and make the gun explain itself through use. Then it can ship again.

**Your decisions (2026-12-28):** marks, plus a short cord flash, plus the partner's mark through walls; "one rule + Sever"; one small HUD line instead of the box.

## How it plays

**1st function, Bind: whoever you hit is tied**
1. Hit an enemy: they are tied to **you**. This is today's Self-Bind.
2. Hit a second enemy: your end jumps to them, and **those two** are tied. This is today's Bind.
3. Hit a third: a new bond starts with you, and the old one ends (as today, one bond per owner).

**2nd function, Sever: cut your bond now**
- The cord flashes, bursts in the middle, and shocks whoever is on it, never you.
- It works at any distance while you hold the gun, and costs no ammo.
- The function button does it at once while your bond is out, like the Demolition Bow's detonation. There is no switching of function first.

| Rule | Value |
|---|---|
| Sever's shock (**new** `pd_gemini_sever`) | 2 to each enemy on the bond (full health = 8) |
| Shared damage 50%, death shock 3, snap 4000, 45 s for both kinds, immunities, shield gain | As now, same settings |
| Second enemy found | The time starts again at 45 s |
| Mark time (`pd_gemini_mark_seconds`), cord opacity (`pd_gemini_cord`) | Removed: nothing uses them any more |
| Enemy already in someone's bond, or you are held by someone else's | Only the direct hit counts, and the HUD line says why |
| Simulants | Bind only, as now; they never sever |

**Balance to judge in the hands-on:** one hit + Sever does 2.25, so a whole clip does 4.5 in a duel. That should stay weaker than a normal gun.

## How it looks

| Moment | Now | New |
|---|---|---|
| Bound | Twisting cord, always | A small diamond over each head, one orange and one blue. The first enemy stays blue; the orange end is you, then the second enemy |
| Bond forms | Sound only | The cord flashes for 0.5 s and fades |
| Damage shared | A bead runs down the cord | The receiver's mark swells and brightens |
| One dies, or Sever | Shock along the cord | The same shock, 0.6 s, redrawn in batches |
| About to snap | Bar in the box | The HUD line blinks |
| Shot | Two winding sparks and a ring | Same look, redrawn in batches |

- **Marks** face the camera, stay readable from afar, and hide behind walls. Only the two bound players see each other's through walls. A cloaked fighter shows no mark, so the Stalker keeps its use. Size is each player's own setting (`pd_gemini_mark_size`).
- **HUD line by the ammo**, where the Charge Dart and the Hydra have theirs:
  - gun in hand, no bond: `Hit an enemy`
  - tied to you: `Tied to NAME 41s - hit another`
  - two enemies tied: `NAME = NAME 41s`
  - bound by someone else: `Bound to NAME 20s`, whatever gun you hold
- **Kept:** body tints (weaker if the screenshots look too busy), the glow at the screen's edges when an echo or shock hits you, sounds, and the gun's model.
- **One small addition:** when the immunity stops a shot, a small spark shows on the target, so it doesn't look like a bug.

## Code

| File | Change |
|---|---|
| `src/pd_gemini.h` | Rules and blob version 3; the `Mark` struct and `kMark` message go; new `kSever` message; the beam pool goes; HUD line state; header comment rewritten |
| `src/main.cpp`, "Gemini" | `PdGeminiHits` (one rule), `PdGeminiHandle` and `PdGeminiTick` (sever), `PdGeminiShow` (HUD line), `PdGeminiRender` (rewritten), cvars, function button |
| `src/perfect_dark_app.h` | `DrawGemini`: the line replaces the box |
| `src/pd_weapon_settings.h` | F8 rows |
| `src/pd_custom_weapons.h` | 0x47 out of `kSwitchedOff` |
| `src/pd_autopilot_weapons.h` | Playbook: bind two, sever |

**Reused from `src/main.cpp`:**
- `DartBeams`, `DartDraw`, `DartBillboard`, `DartTexturesFor`: batched drawing, no new textures.
- `ScorpDrawBracket`: how it keeps its size on the screen; `PsgBody`: where the head is; `PdDroneCloakHides`: cloak.
- The PSG's and Arclight's function-button orders (`g_trigger.order`): the model for Sever.
- `DrawHydra` / `DrawDartCharge`: text by the ammo.

**New and unproven: drawing through walls.** `ShredDrawQuads` always tests depth, so it needs an option for that. `beam_render` can already do it, so the fallback is a diamond made of four of its beams.

No new hooks expected. Names, IDs, message channel 8 and the ammo type stay.

## Steps

Branch `gemini-rework` from `origin/dev` (28b7433) in `F:\Workspace\git\pd-wt`. The untracked files and submodule changes there stay out of my commits, and I don't touch the main clone.

| # | Step | Test |
|---|---|---|
| 1 | Branch, this plan as `docs/plans/gemini-rework.md`, Gemini switched on, debug code back from `tools/debug-bank/gemini.cpp`. **Go/no-go: is it the cord?** The same stress match with the cord and with it hidden (`pd_temp_gemini_nocord`) | Free play, two matches |
| 2 | Marks, flash, shock and shot in batches; through walls | `gemini-look`: screenshots from outside, from a bound player, and through a wall |
| 3 | One rule and Sever, settings, messages | `gemini-bind`, `gemini-rules`, `gemini-immune`, `gemini-echo`, `gemini-ammo`, updated, plus new `gemini-sever` |
| 4 | HUD line, stopped-shot spark | Logs (the HUD isn't in game screenshots) |
| 5 | Simulants, playbook, stress match, one mixed session with lag | `gemini-sims`, free play |
| 6 | Update `gemini-handson`, then **your hands-on** | You |
| 7 | Your fixes; debug code to the debug bank; `TODO.md`, `docs/handoff.md`, `docs/plans/gemini.md`, findings 11, `packaging/README.txt`; PR to `dev` | |

- I commit and push each step once its scripted test passes. The PR waits for your hands-on.
- If hiding the cord in step 1 doesn't bring back 60 fps, I look for the real cause before going on, and tell you.
- The friends' guide page gets Gemini back with the next release, not in this PR.

**Debug code (`TEMP_GEMINI`):** the old `bind`, `hurt`, `shield`, `kills` and `quit` commands, plus `nocord` and `sever`.

## Verification

**By me**, as you allowed: 3 copies, always muted. I check the running `perfect_dark` processes first and close only the ones I started.
- **Scenario:** `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario gemini-rules -ExtraArgs pd_file_override`
- **Stress:** `python tools/freeplay/run.py --stress --weapons 0x47 --seconds 300`

Passes when:
- the stress match holds a median of 60 fps with up to four bonds out;
- all three PCs agree on every bond, sever, shock and kill credit, also when a player dies, leaves or respawns mid-bond, and with lag;
- a message that arrives twice severs and shocks only once;
- nothing is left over in the next match, and nothing crashes.

**Your hands-on** (3 players, no simulants, Felicity):
`"tools\Build and Test.bat" -Copies 3 -Mute -Scenario gemini-handson -ExtraArgs pd_file_override`
1. Without reading anything: is it clear what the first hit did, and what the second did?
2. Marks: size, height, colours, and your partner's through a wall. Too much, or too little?
3. Cord flash and death shock: do they explain the bond in that short time?
4. Sever: does it feel rewarding, and is 2 the right damage? Try hit + Sever in a duel.
5. HUD line: enough to follow, without getting in the way?
6. As someone bound by another player: do you understand what is happening to you?

## Results before the hands-on (2026-12-28)

- **Was it the cord?** Yes: the same stress match with and without it gave 50 against 60 fps with two bonds, 39 against 60 with three.
- **Stress match now:** median 60 fps with up to four bonds out, the slowest 5% also at 60.
- **With lag** (60 ms, 4% loss, 6 simulants, three matches): all 67 bond events the same on the three PCs. Nothing was left over in a next match, and nothing crashed.
- **Two bugs found and fixed on the way:**
  - A player who left the match kept their bond until its time ran out, because their body stays on the other PCs. Each bound player now sends a sign of life every second; 5 s of silence ends the bond.
  - With lag, an older bond's message could arrive after a newer one's and replace it. Older ones are now ignored, and a message that overtakes its bond's own waits for it.
- **Different from the plan:** the body tint is gone (it was so weak that nobody could have seen it), Sever's shock takes 0.4 s instead of 0.6, and the Detonate press (E+R, pad A+X) severs too.

## First hands-on (2026-12-28), and what changed after it

Everything worked. Asked for:
- **Marks as 3D objects** instead of flat diamonds: a small see-through pyramid, tip down, that turns slowly (`GeminiMark`). Its far faces show through the near ones, and each face has its own shade. Still 60 fps with four bonds.
- **The gun swallows its cell**, as the Hydra does: a swelling runs from the cell over the shell and out along the horns (`GeminiPoseGun`). The mesh hangs on four joints for it (35, 36, 38, 39; `gemini_model.py` `swelling`) that the code places every frame. The new mesh (file 0x29C) needs this code, and the texture is unchanged.
- **Joanna's man's voice**, a bug from the photo-face voice fix and not from Gemini: whoever wore a face heard its voice from every other player. The face was looked up through the player's own +112 instead of their statistics' (`pd_perfect_heads.h` `CurrentPlayerFace`).

## Second hands-on (2026-12-28)

The pyramids, the reload and Joanna's voice are approved, and so is the Hydra's reload, which now shares its timing code with Gemini. The user sets the marks a bit smaller in F8 (`pd_gemini_mark_size`, each player's own). Added to the same PR:

- **Demolition Bow: the host's bolts stayed on the other PCs after the explosion.** Cause: the shortcut (E+R, pad A+X) sets the Detonate bit on the owner's PC only, while the trigger's Detonate is replayed everywhere. The owner's PC now sends a message (channel 19) that it set its bolts off, and how many it has left, so that a copy left over by lag goes too. Checked with `bow-detonate` (3 PCs, trigger, shortcut, right after a shot, in a player), also with 60 ms of lag and 5% loss.
- **Scorpion: blue in the Guided function,** as the Pulsar changes its colour: the cells, the muzzle flash, the missiles' lights and noses, and the gun's painted panels and lines. The panels are a second texture (slot 0xD02, made from the first by `make_scorpion.py`), which `PdScorpGunTexture` puts in place of the green one for the gun in this player's hands. In other players' hands it stays green, as the Pulsar's lights do not change there either. Setting: `pd_scorp_guided_colour`.
- **Scorpion: the missiles flew through glass.** The game keeps panes of glass as a collision type of their own (0x10), which the missiles' search for walls left out. Now they burst on it, and the sight's line ends there. Checked with 3 PCs: Felicity's bulletproof panes hold; a breakable pane in the Atrium breaks at the second salvo, on every PC, also when a client fires. Glass that lies flat (Grid's floor) needed a second step: such a pane is marked as a floor and not as a wall, and the game's usual line search only asks for walls (`RicoFindWall`'s `floors`). Two salvos break one of Grid's panes. The Seeker still locks on to enemies behind glass, as one sees them.

Cleanup: `TEMP_GEMINI` is in `tools/debug-bank/gemini.cpp`, its scenarios in `tools/debug-bank/gemini-scenarios/`; `gemini-handson` stays.
