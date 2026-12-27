# Hydra: a Maian gun whose laser chains between enemies

**Status (2026-12-27):** COMPLETE. The user approved the second version ("Second version" below), and will tune the mark's cells while playing. The debug code is in `tools/debug-bank/hydra.cpp`. The plan below is the first version's: where the two differ, "Second version" is right.

## Context

You want the "chaining" weapon, the next area-of-effect gun after the Scorpion and the Pulsar. The Arclight's Overload already jumps between enemies, but all at once and only as an extra. Here the chain is the weapon: you watch it hop.

**Your choices:** 1st function Bounce, 2nd function Mark; a mark's chain hurts both people; obsidian and magenta; the name **Hydra**. It has the Callisto's body, with a model made from scratch.

"Maian" is the game's own spelling, so I use it in the code and docs.

## How it plays

| | 1st: Chain Shot | 2nd: Hydra Mark |
|---|---|---|
| A tap | Hits an enemy, then hops 2 times between enemies near each other | Hits an enemy and marks them: they emit 2 chains |
| Hold to charge | +2 hops a step | +1 chain a step |
| Best at | A group, or two enemies fighting | Sending someone back into a crowd |

**Chain Shot**
- It goes to the nearest enemy it hasn't hit yet. When all have been hit, it goes back to the nearest one, never the one it is on. With two enemies and 3 hops: A, B, A, B.
- **You see each hop:** one every 0.12 s, with a brighter flash and a higher note each time.
- **With one enemy alone** there is nowhere to hop: the bolt fizzles into the floor. So that charging isn't wasted in a duel, each step also strengthens the first hit.

**Hydra Mark**
- When another enemy of yours comes near the marked one, with no wall between, a chain strikes. The one who came close takes the full hit, the marked one a smaller one.
- At most one mark on a player. The first stays until it is used up, times out or its bearer dies; the same shooter can renew it. Another player's shot then only does damage.
- You can mark several enemies. Your marks stay if you die.
- Everyone sees the mark: small magenta motes circle the bearer, **one per chain left**. The marked player also gets a small text.

**Both:** kills are yours, also "stolen" ones. You and your teammates are never hit. Walls stop a hop. Cloaked players are never chosen. A Warden's barrier stops the hop that meets it, and the chain goes on.

**Charging explains itself** with the Charge Dart's text by the ammo ("Hold to Charge", then "4 hops", "6 hops"), and the gun lights up one more pore on its back, and the eyes of one more head, a step.

**Starting values,** all `[host]` settings (`pd_hydra_*`, also in F8; full health = 8):

| Setting | Start | Setting | Start |
|---|---|---|---|
| First hit | 2, +0.5 a step | Mark: hit | 1 |
| Each hop | 1.5 | Mark: chain, to the comer / the bearer | 2 / 1 |
| Hops | 2, +2 a step | Mark: chains | 2, +1 a step |
| Hop reach | 500 units | Mark: reach / time between chains | 400 / 1 s |
| Time between hops | 0.12 s | Mark: lasts | 20 s |
| Charge steps | 3, 0.6 s each | Clip / carried / pickup | 12 / 48 / 24 |
| Cells | 1, +1 a step | Time between shots | 0.4 s |

A full charge into two enemies side by side is 8 hops: 9.5 on the first, 6 on the second. That kills an unshielded first target, for 1.8 s of charging and 4 cells. Alone, the same shot does 3.5.

## How it works

- **The weapon:** the Callisto's look on the DY357's rules, as the PSG has the Reaper's. It takes the Callisto's weapon flags too, because the DY357's 0x4000 flag once made the PSG invisible. One gun, never a pair.
- **The trigger** is held back at 0x820F4190, and the gun fires one ordinary shot on release. The charge lives in a small copy of the Dart's logic, so the Dart itself isn't touched.
- **The chain** is run by the shooter's PC (the host for simulants). It picks each target when the hop happens, so people can run out of reach, and sends one message a hop: from, to, whom, damage, number. The victim's PC deals the damage.
- **The mark** is started by a message. The shooter's PC checks who is near and sends each strike; the other PCs only draw it. If the shooter leaves, every PC drops the mark after its time.

| For | Existing code (`src/main.cpp` unless named) |
|---|---|
| Charge, press, text by the ammo | `ChargeTrigger`, `LevelOf` (`src/pd_dart.h`), `PdDartTrigger`, `PdDartChargeHud`, `DrawDartCharge` (`src/perfect_dark_app.h`) |
| Whom it hit | `PdDartHitSend`, `PdDartHits`, `PdDartShot` |
| Next target | The jump loop in `PdFenceOverload`; `PdDartWall`, `SimsEnemies`, `PdGeminiChest`, `PdPhantomAlive`; the cloak flag read as the Scorpion does |
| Damage, credit, barrier | `PdRiposteHurt`, `PdRiposteStopsMessage` |
| Weapon, ammo, rules blob | `InstallFunctions`, `InstallAmmo`, `AddAmmoName`, `EachValue` (`src/pd_psg.h`) |
| Drawing, sound | `DartBeams`, `DartBillboard`, `ShredDrawQuads`, `ShredWantTextures`, `PdPlaySoundAt` |

**Files**

| File | Change |
|---|---|
| `src/pd_hydra.h` (new, header-only) | Rules, charge, choice of target, marks, messages |
| `src/main.cpp`, `src/perfect_dark_app.h` | Glue: tick, hits, drawing, simulants; the two texts |
| `src/pd_custom_weapons.h` | Row in `kList` before the Wraith Hands, shared function bit, `BotAs`, `BotPrimaryOnly` |
| `src/pd_weapon_settings.h`, `src/pd_weapon_tuning.h` | F8 rows, clip and fire rate |
| `src/perfect_dark_hooks.cpp`, `perfect_dark_config.toml` | Only if step 1 finds a check that lacks our number |
| `tools/models/make_hydra.py`, `tools/models/blender/hydra_model.py` (new), `packaging/modpack.txt` | Model and textures |
| `docs/plans/hydra.md`, `docs/handoff.md`, `docs/research/custom-weapons.md` | Plan, IDs, findings |

**Numbers I intend to use, checked in step 1:** weapon 0x4D (the Suitcase, solo only), menu index 62, files 0x2B8-0x2BB, textures 0xD94-0xD97 (kept for the Scorpion, never used) and 0xD9D, channel 16, ammo type 0x18, rules key "HYDR". The third-person model number and four texts are picked there.

## The model

**Grown, not built, and dark.** A black glass shell with a violet sheen along its edges, split down the back like a beetle's, over near-black ribbed flesh. The Callisto's rounded nose becomes **three short heads round one mouth**, each with a magenta eye that lights with the charge.

- **Colours:** hot magenta, clearly pinker than the PSG's violet, and only in the eyes, a few pores and a thin line under the shell. Fine engraved scrolls and pores as on the Callisto, but dark on dark. No cyan, no green, no bone.
- **Reload:** the hand presses a glowing orb into the gun (part 0x28, shown at frame 30, gone at 79). I first log the hand and the orb frame by frame and look at the vanilla gun. Then I build a soft opening where the orb goes in, and keep everything else out of the hand's path. The orb becomes a magenta one.
- The Callisto plays the same animation when you draw it, so that is checked too.
- **Order:** shape first, from the player's view and in the reload's key frames; then at least two texture rounds, compared in the game with the Callisto and the Phoenix. Tools: `gun_kit.py`, and the grown shapes of `gemini_model.py`. 1024x1024, baked at double size.
- Few, sharp highlights: black glass turns to grey plastic if it shines everywhere.

## Steps

Branch `hydra` from `dev`, in the main clone. Each step is committed and pushed once its scripted test passes.

| # | Step | Scripted test (copies) |
|---|---|---|
| 0 | **First: schedule your message** (below). Branch; plan to `docs/plans/hydra.md` | Build |
| 1 | The weapon on the Callisto's body, own ammo and names, free numbers; log the reload | `hydra-base` (2): draw, fire, reload, pickup |
| 2 | Charge, cells, cancelling (switch, reload, death) | `hydra-charge` (2) |
| 3 | The chain: targets, order, damage, credit | `hydra-chain` (3): two enemies side by side, one alone, one behind a wall, one out of reach, one cloaked. `hydra-chain4` (3, plus 1 MeatSim): three targets |
| 4 | The mark: start, strikes, one per player, renewal, end | `hydra-mark` (3): bearer walks up to another, a wall between, time-out, bearer dies, a second shooter |
| 5 | Beams, flashes, motes, rising notes, muzzle, texts | `hydra-look` (2), screenshots; frame time with several chains |
| 6 | Model: shape, reload, then textures | Blender renders; `hydra-model` (2): in hand, charged, reload, other player's view, on the floor |
| 7 | Simulants: Chain Shot only, at a random charge | `hydra-sims` (2, plus 2 NormalSims: needed here), also shooting the host's player with a Warden |
| 8 | The host's settings reach the others; old weapons keep their function | `hydra-rules` (2), `basic` |
| 9 | `hydra-handson`, run once by me, then **your hands-on** | |
| 10 | Your changes; `TEMP_*` and scenarios to `tools/debug-bank/`; docs; PR to `dev` | Build, `hydra-chain` and `hydra-mark` again |

**If something fails:** in step 1, I use the Phoenix's body (Gemini's, proven) and tell you. If the hops look wrong between PCs, the whole chain goes out in one message. Otherwise I stop and tell you.

**Debug code (`TEMP_HYDRA`, now in `tools/debug-bank/hydra.cpp`, its scenarios in `hydra-scenarios/`):**
- `pd_temp_hydra_log`: charge, each hop and why it was chosen, marks, strikes, damage, on every PC.
- `pd_temp_hydra_level`: every shot at a fixed charge.
- `pd_temp_hydra_hold`: beams and marks that stay, for screenshots.

## Second version: the user's changes after the first hands-on

The mechanics stay, and so do the colour of the shot and the points round a marked player.

| Asked for | Done |
|---|---|
| A model less like the Callisto | A new one: a serpent with three heads, coiled over the gun, with overlapping plates on its back |
| A lighter and a darker part, as Maian guns have | Lavender shell, dark plum flesh. The first scheme (obsidian and magenta) is kept for another weapon, in `F:\Workspace\pd-models\hydra-v1-obsidian` (not in git) |
| The outline shiny, without an effect | Glowing bands under the edge of each plate, painted in the texture |
| Charge lights sunk in | Three pits in the eyes of the scrolls, on the side the player sees. The light is drawn at the bottom and shifts against the rim (`PdHydraGunRender`) |
| No hard streaks as highlights | They were painted into the shell's and the flesh's materials; gone. The shine now comes from the baked light only |
| The scrolls cut into the shell | Real grooves with raised lips |
| A livelier reload | The skin follows the joints that the Callisto's animation moves, and when the cell is in, a swelling runs from the belly over the sides to the coil (`HydraNoteGun`) |
| No electricity | One straight laser |
| The mark's ammo adjustable | `pd_hydra_mark_cells`, `pd_hydra_mark_step_cells` (and `pd_hydra_cells` for a tap of Chain Shot). With too few cells the text by the ammo says how many it needs, and a press reloads |
| The mark's shot different | An orb with a tail that flies at `pd_hydra_mark_speed`; damage and mark come when it lands. What it hits is still decided when it is fired |
| The mark strikes its own shooter | When they come near and nobody nearer is in reach. `pd_hydra_mark_owner` turns it off. |

All of them are `[host]` settings, also in F8.

## Results of the scripted tests

| Test | Result |
|---|---|
| Charge | 1, 2, 3 or 4 cells; with two cells left it stops at step 1. A reload, another gun or the other function loses it |
| Chain | Two enemies: to and fro, a hop every 0.12 s. Three: all of them before anyone twice. Nobody out of reach, behind a floor or cloaked. Every PC applies each message once |
| Mark | Strikes 1 s apart, both people hurt. A second shooter's mark doesn't take, the same shooter's renews it. It ends when used up, after its time, or when its bearer dies |
| Warden | Its barrier stops the hit or the mark that comes from the front, and the chain goes on. A hop from the side gets past it |
| The mark and its shooter | Strikes them once a second while they are near; never with the switch off |
| Settings | All reach the joined PCs, also when changed during the match |
| Cost | 24 beams at once: 60 frames a second. 64 crashed the game: see `DrawRoomFor` in `src/main.cpp` |

Not tested: teammates, and a simulant that shoots at a raised Warden barrier (`docs/pending-tests.md`).

## Working rules

- **Scheduled message:** today at 03:05, two hours after you asked, in this chat: "Continue from where you left of; if there is not work pending, you can stop". Planning doesn't allow it, so it is the first thing I do after you approve. If you approve after 03:05, I set it two hours from then. It only works while this session stays open.
- As you said, I start and stop the main clone's copies myself, muted, on monitor 1. Before each run I list the `perfect_dark` processes; if a main-clone copy is open that I didn't start, I ask you first. I close only my own, by process id.
- I go through the steps without waiting, and leave everything that needs you to step 9.
- `examples/`, `models.json`, `docs/research/mods-platform.md` and the submodules stay out of my commits. Model files aren't in git.

## Verification

Example: `"tools\Build and Test.bat" -Copies 3 -MuteAll -Scenario hydra-chain -ExtraArgs pd_file_override`

I read the logs of every PC and the screenshots. My tests can't judge the sounds, the on-screen texts (not in screenshots) or the feel.

**Your hands-on, at the end:** `"tools\Build and Test.bat" -Copies 3 -Mute -Scenario hydra-handson -ExtraArgs pd_file_override`

It needs 3 copies, but you can do it alone: the other two stand close together as targets. Felicity, no simulants, no Shields; every custom slot is the Hydra, with a Falcon 2 and a CMP150 as regular weapons. With it I send a summary of the files changed and why.

The second hands-on's questions:

1. Hydra Mark's new shot, an orb that flies: does it read as a different shot from the Chain Shot? Is it easy to hit with (`pd_hydra_mark_speed`)?
2. The mark now strikes its own shooter too. Place one and walk up to the marked player: is it a fair price, and do you see why you were hit?
3. The mark's cells (F8: "Mark: cells" and "Mark: cells a step"): which numbers feel right?
4. The model: is it its own thing now, beside the Callisto? The light shell on the dark body, the glowing bands, the carved scrolls.
5. The three lights of the charge: do they shine from inside the body?
6. The reload: does the body swallow the cell? More or less of it?
7. The laser without the electricity: still as good?
8. The sounds and the texts by the ammo.
