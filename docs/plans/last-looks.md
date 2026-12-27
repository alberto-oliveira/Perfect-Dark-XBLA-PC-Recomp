# New looks: Demolition Bow (the Detonator Crossbow), Swap Mine, Drone, Longshot

## Context

These are the last four custom weapons that still show a game gun with new paint or small add-ons. The others have models made from scratch in Blender with baked textures. This brings the four to that level. You wrote "three weapons" but listed four: all four are in.

**How they play doesn't change.** Colours stay, with a few refinements below. The Detonator Crossbow is renamed **Demolition Bow**.

**Your choices:** Demolition bow, Two locked halves, Hunter, Heavy precision rifle.

## The designs

### Swap Mine: two locked halves
- Two hooked halves curl into each other round a small core, like two arrows chasing each other. Short feet, so it sits on a wall.
- **The metal carries it, not the colour.** Both halves are gunmetal, one a little darker than the other, so the shape reads without any paint. Cyan and magenta are only accents: one thin inlaid light along each hook, cyan on one and magenta on the other, and a small pale core. About a tenth of the surface, no painted faces, chevrons or stripes, and both colours slightly deeper than today's neon.
- I compare it in the game with the remote mine and the Hydra. If it still looks like a toy, the colour goes down further, not up.
- Same size as now, so the hand still holds it and it still lies flat.
- **Refinement:** today placed mines get a strong cyan pulse (up to 60%, and 90% on the next one), which would paint the whole mine cyan again. I lower it to about 15%, and 40% on the next one: enough to find it, and the metal still shows.

### Drone: Hunter, and a new launcher
Two models from scratch: the drone that flies, and the weapon you hold.
- **The drone:** a narrow armoured body in light steel, one big red-orange eye in front, two short swept wings with a glowing thruster each, a small gun under the chin. Same size, so it is as hard to hit as now.
- **The weapon:** nothing of the Slayer's shape stays, only its skeleton and animations.
  - A compact launcher in dark gunmetal, built round an open cradle: two arms hold the folded drone from the sides, its eye looking forward, so you see what you are about to launch.
  - Behind the cradle a short, heavy body with a launch rail that runs back into it, a small red-orange status window on the side you see, and vents at the back.
  - Light steel only on the parts that touch the drone, so weapon and drone look like one set.
  - The reload brings in a folded drone, which slides along the rail into the arms.
  - Own first-person model, and one for other players' hands and the floor. It keeps the smaller size you asked for in the third hands-on.

### Demolition Bow (was the Detonator Crossbow)
- **The new name shows everywhere a player sees it:** weapon name, pickup message, weapon menus, the F8 panel, the setting descriptions, the README of the friends release and its `mod_settings.toml`. As with the Stalker and the Warden, the code, the `pd_xbow_*` settings and the scenario names keep the old name, so saved settings still work.
- A thick slotted graphite body with real orange paint, short swept limbs with a pulley at each tip, and the bolt in an open channel on top with its red charge in sight.
- **Its own bolt**, also in flight and stuck in a wall: a short charge with a red lamp in the tip. It still blinks red. The normal crossbow keeps its bolt.
- **Refinement:** the orange tint over the whole gun goes, because the orange is now paint. The setting stays, renamed `pd_xbow_gun_tint` and off by default (saved settings would keep the old orange).

### Longshot: heavy precision rifle
- A long fluted graphite barrel floating free of a slim arctic white body, a large angular scope with amber glass, a skeleton stock and a wide muzzle brake.
- The magazine stays behind the grip, where the reload takes it.

### The detonator in the left hand
Three of the four hold the remote mine's detonator. It gets **one new shape in three colour schemes**: gunmetal with small lights in cyan and magenta, in red-orange, and in orange.

## What the reloads need

| Weapon | Moving parts (joints) | Rule for the new model |
|---|---|---|
| Crossbow | Limbs 34 and 39, loaded bolt 44, the hand's bolt 45, string 38. Bolts go in one by one | Channel open from above and the left; limbs and string bend with the game's joints |
| Drone launcher | The rocket, 35 | The cradle leaves the rocket's path free; the folded drone fits its space |
| Longshot | Magazine 40, the hand's magazine 41. Joints 36-39 are four curved pieces round the scope, not the rounds our script calls them | The well stays at the same place. I log what 36-39 do before shaping the scope |
| Swap Mine | None: mine 33, detonator 34 | The fingers' places stay free |

I log each animation first, then check the new shape in its key frames before any texture work.

## How it works

| Piece | How | Status |
|---|---|---|
| Models and textures | One Blender script a weapon on `gun_kit.py`, then `gun_build.py`, as `make_hydra.py`. 1024x1024 | Proven |
| Swap Mine and detonator | Two groups in one mesh, as the game's file. The thrown mine already uses the pickup's model | Proven |
| Flying drone | `glb2xbla.py` relinks only gun nodes; the CamSpy's are type 0x18. `relink_n64` already takes that, so the tool gets an option | Small change |
| Crossbow's detonator | The `left_own_file` field, as the Drone | Proven |
| Crossbow's bolt | The game reads the bolt's model from the function's definition (+0x40), also when it replays another player's shot (0x821715DC). The Detonator gets its own copy with our model number | Read in the code, **not tried** |
| Muzzle | `move_part_node` moves part 50 to the new muzzle | Proven |

**If the bolt fails:** it keeps the game's model with the red blink, and I tell you.

**Numbers**

| Weapon | Files | Textures |
|---|---|---|
| Swap Mine | 0x287-0x28A (its own) | 0xD0D; 0xD0F becomes free |
| Drone | 0x271-0x276, 0x299-0x29A (its own) | 0xD18, 0xD19, 0xD1C; 0xD1A and 0xD1B become free |
| Longshot | 0x28B-0x28E (its own) | 0xD11; 0xD12 becomes free |
| Crossbow, new | 0x310-0x317: gun, held and pickup, detonator, bolt | 0xD95, 0xD96 |

The crossbow also needs two model numbers for its pickup and its bolt. I start from 0x1AF and 0x1AC and check them against every arena we offer.

## Files

- **New:** `tools/models/blender/` `swapmine_model.py`, `detonator_model.py` (shared), `drone_model.py`, `crossbow_model.py`, `longshot_model.py`; `tools/models/make_crossbow.py`; `docs/plans/last-looks.md`; the scenarios below.
- **Rewritten:** `make_swapmine.py`, `make_drone.py`, `make_sniper.py`. The old versions go to `tools/debug-bank/`.
- **Changed:** `glb2xbla.py`, `gun_build.py`; `src/pd_custom_weapons.h` (the crossbow's row and name), `src/pd_crossbow.h`, `src/pd_swap.h`, `src/main.cpp`, `src/pd_weapon_settings.h`; `packaging/modpack.txt`, `README.txt`, `mod_settings.toml`; `tools/models/README.md`, `docs/handoff.md`, `docs/research/custom-weapons.md`, `TODO.md`.
- No new hooks expected.

## Steps

Branch `last-looks` from `dev`, in the main clone. Each step is committed and pushed once its scripted test passes.

| # | Step | Scripted test (2 copies) |
|---|---|---|
| 0 | Branch, plan into `docs/plans/`. **Back up the override files** to `F:\Workspace\pd-models\backup-last-looks\`. Pictures of the four as they are now | `looks-before`: in hand and through each reload, with joints logged |
| 1 | Swap Mine and the shared detonator | `looks-swap`: in hand, throw, on floor, wall and ceiling, detonator press |
| 2a | The flying drone | `looks-drone`: flying, from the front, side and below, against a dark wall; shot down |
| 2b | The Drone's launcher with the folded drone, and its detonator | `looks-launcher`: in hand, launch, key frames of the reload, empty, held by the other player, on the floor |
| 3 | Crossbow's bolt, first with a simple shape: the only new mechanism | `looks-bolt`: the bolt on both PCs, stuck in a wall and a player, detonated; the normal crossbow's bolt unchanged |
| 4 | Demolition Bow: model, bolt, detonator and the new name | `looks-xbow`: the name in hand and in the pickup message, in hand, shot, reload of one and of five bolts, detonate |
| 5 | Longshot | `looks-snipe`: in hand, shot, all three zooms, Thermal, reload |
| 6 | All four beside a Falcon 2, the Hydra and the Scorpion; second texture round | `looks-all`: in hand, held by the other player, on the floor |
| 7 | They still play the same | `detonator`, `swap-rules`, `snipe-rules`, `basic`; the Drone in `looks-drone` and `looks-launcher` |
| 8 | `looks-handson`, run once by me, then **your hands-on** | |
| 9 | Your changes; `TEMP_LOOKS` and scenarios to `tools/debug-bank/`; docs; PR to `dev` | Build, step 6 again |

**For each model:** shape first, from the player's eye and in the reload; then at least two texture rounds, judged in the game and not in Blender. Dark base, a few sharp highlights, few lights: that is what you liked in the last ones.

**Debug code (`TEMP_LOOKS`):** `pd_temp_looks_log` (reload frame, joints and which parts show; the model number of each bolt made).

## Working rules

- As in the last mods: I start and close the main clone's copies myself, muted, on monitor 1, and go through the steps without waiting. Approving this plan approves that. I list the `perfect_dark` processes before each run, and ask if a main-clone copy is open that I didn't start.
- **The other session's fixes** (branch `free-play-fixes`) touch the Drone, the Swap Mine and `main.cpp`. I don't touch those bugs, and I bring `dev` into this branch before the PR. Until its fix is in `dev`, a second Drone crashes joined PCs, so my tests deploy one a match.
- The `game` folder is shared with the worktree: the new models show there too, as soon as I install them.
- `examples/`, `models.json`, `docs/research/mods-platform.md` and the submodules stay out of my commits. Model files aren't in git.

## Verification

Example: `"tools\Build and Test.bat" -Copies 2 -MuteAll -Scenario looks-xbow`

I read both PCs' logs and the screenshots. I can't judge how the models look in motion, or the sounds.

**Your hands-on, at the end:** `"tools\Build and Test.bat" -Copies 2 -Mute -Scenario looks-handson`

2 copies, but you can do it alone. Felicity, no simulants, no Shields; all four weapons lie around, with a Falcon 2 and a CMP150. With it I send a summary of the files changed and why.

1. **Demolition Bow:** is the new name right everywhere (HUD, pickup, weapon menu, F8)? Does it read as a crossbow with explosives? Is the reload clean, and is the bolt easy to see in a wall?
2. **Swap Mine:** does the shape say "exchange"? Is the amount of cyan and magenta right, or still too much? Is your next mine still easy to tell?
3. **Drone:** can you see where it is looking? Does it stand out against dark walls? **The launcher:** does it look like its own weapon, and does the folded drone sit well in it, also in the reload?
4. **Longshot:** in hand, the scope and the reload.
5. **The detonator** in the left hand, in all three colours.
6. All four on the floor and in the other player's hands.

## After the first hands-on (2026-12-27)

The Swap Mine and the flying drone are done as they are. The rest:

| Weapon | You said | Done |
|---|---|---|
| Demolition Bow | The bolt stays in the bow when launching and reloading | It leaves with the shot, the next one rises from the channel's floor, and in a reload it is there once the hand has put it down (`XbowPoseBolt`) |
| | Smaller bolt, a pulsing red light at its tail instead of the red glow | A thinner, shorter bolt; the light is drawn at its tail, also in a wall or in someone (`PdXbowRender`) |
| | First function: very little damage, no blur, another name | "Charge Bolt": a fifth of the hit (5% of a full health in the chest), not dizzy (`PdXbowDizzy`) |
| Longshot | A round metal nozzle with holes; sleek metal without wear; glass like glass | Done in the model (`longshot_model.py`) |
| | "Cloak Snipe", thermal visor only while aiming, no footprints | "Cloak Snipe" and "Thermal Visor"; `pd_sniper_trails`, off, brings the footprints back |
| Drone | It appears from under the launcher | It starts at the rail's front end and flies the way its owner looks (`PdDroneLeaveRail`) |
| | The reload discards something that isn't there | A propulsor behind the drone: it stays after the shot, the hand throws it away and brings a new pair |
| | Launcher: new metal, orange parts like lights | Clean metal, brighter lights, and a glow drawn over them (`PdDroneGunRender`) |
| | A marker for your drone while you hold the weapon | Four corners round it and its distance, through walls (`DrawDroneMarker`) |

## After the second hands-on (2026-12-27)

Swap Mine, Drone and Longshot are done. The Demolition Bow's bolt:

| You said | Done |
|---|---|
| It blinks in and out of place, not aligned with the shot or the reload | The cause: `XbowPoseBolt` also ran in the other player's turn and forgot everything there, every second frame. And the crossbow's animation lets the string go 10 frames after the real bolt is made |
| Not clear that it re-enters the chamber | The shot: string and limbs go in the frame the real bolt is made, and the bow's bolt is gone then (at first it flew out for three frames more, and was seen as a second bolt: third hands-on). The next one rises from a slot in the channel's floor, 6 units ahead, while the string comes back; the string catches it and draws it into place (25 frames) |
| Not clear in the reload | The channel's bolt takes over exactly where the hand held it (its joint's place and turn) and slides onto the string in 9 frames; it sinks into the slot when the hand comes with the next one |
| Bolt too big, not a nice design, lamp too large | A slim dart: 15 units long (was 18), canister of dark clean metal 0.43 thick (was 0.76) with one orange band, small dark fins with an orange edge, a lamp of 0.15 (was 0.40). The blinking glow is as it was |

## After the third hands-on (2026-12-27)

The second bolt is gone, and the bow is approved. The bow's blast now has the user's weaker strength as its default (damage radius 220, damage 0.3; it was 230 and 1.5), which so far only the friends release's settings had. Settings saved before keep the old numbers.

Cleanup: `TEMP_LOOKS` is in `tools/debug-bank/last-looks.cpp`, the scenarios in `tools/debug-bank/last-looks-scenarios/`; `looks-handson` stays.

Merged into `dev` as PR #64. Tested after it: `drone-replace` with 3 copies and the new launcher. Three Drones deployed, the second and the third each blew up the one before, and no copy crashed.
